#include "PUMP_PRIVATE.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <sys/stat.h>
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "SD_CARD.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
ULTRASONIC_CONFIG_t ULTRASONIC;
void PUMP_ULTRASONIC_Defaults(void) {

    ULTRASONIC = (ULTRASONIC_CONFIG_t) {
        .LEVEL_FEET = {2.0f, 3.0f, 4.0f, 5.0f},
        .MOTOR_OFF_FEET = {3.0f, 3.5f, 4.5f},
        .HIGH_FEET = 6.0f,
        .CRITICAL_FEET = 7.0f,
        .MAX_FEET = 8.0f,
        .MISMATCH_FEET = 0.35f,

        .ULTRASONIC_VALID = false,
        .ULTRASONIC_FEET = 0,
        .ULTRASONIC_MS = 0,
        .ULTRASONIC_TIMEOUT_MS = 3000,
        .SAMPLE_COUNT = 5,
        .MIN_VALID_SAMPLES = 3,

        .ULTRASONIC_DISTANCE_CM = NAN,
        .SENSOR_HEIGHT_FEET = 0,      // Must calibrate at site
        .MIN_DISTANCE_CM = 25.0f,     // Conservative blind-zone allowance
        .MAX_DISTANCE_CM = 600.0f,
        .OUTLIER_CM = 5.0f,
        .SOUND_SPEED_MPS = 343.0f,    // Approx. 20 C
        .SAMPLE_INTERVAL_MS = 80,
        .ECHO_TIMEOUT_MS = 65,
        .TRIG_GPIO = -1,              // Must assign unused ESP32 GPIO
        .ECHO_GPIO = -1
    };
    for (int i=0; i<PUMP_CONFIG.SENSOR_COUNT && i<PUMP_MAX_SENSORS; i++)
        ULTRASONIC.LEVEL_FEET[i]=PUMP_CONFIG.SENSOR[i].LEVEL_FEET;
    for (int i=0; i<PUMP_CONFIG.MOTOR_COUNT && i<PUMP_MAX_MOTORS; i++)
        ULTRASONIC.MOTOR_OFF_FEET[i]=PUMP_CONFIG.MOTOR[i].OFF_FEET;
}

static bool JSN_FilterSamples(float samples[], unsigned count, float *average_cm) {
    if (count < ULTRASONIC.MIN_VALID_SAMPLES || count > JSN_MAX_SAMPLES) return PUMP_FAIL("Insufficient valid echo samples");

    // Insertion sort (maximum 15 samples, no dynamic allocation).
    for (unsigned i = 1; i < count; i++) {
        float v = samples[i];
        unsigned j = i;
        while (j > 0 && samples[j - 1] > v) {
            samples[j] = samples[j - 1];
            j--;
        }
        samples[j] = v;
    }

    float median = (count % 2) ? samples[count / 2] :
                   (samples[count / 2 - 1] + samples[count / 2]) / 2.0f;
    float sum = 0;
    unsigned retained = 0;

    for (unsigned i = 0; i < count; i++) {
        if (isfinite(samples[i]) && samples[i] >= ULTRASONIC.MIN_DISTANCE_CM &&
            samples[i] <= ULTRASONIC.MAX_DISTANCE_CM &&
            fabsf(samples[i] - median) <= ULTRASONIC.OUTLIER_CM) {
            sum += samples[i];
            retained++;
        }
    }

    if (retained < ULTRASONIC.MIN_VALID_SAMPLES) return PUMP_FAIL("Echo samples rejected by median filter");
    *average_cm = sum / retained;
    return true;
}

/* Convert one measured ECHO high time (microseconds) into distance. */
static bool JSN_PulseToDistance(int64_t pulse_us, float *distance_cm) {
    if (pulse_us <= 0) return PUMP_FAIL("Invalid echo pulse");
    // m/s to cm/us; divide by 2 for the acoustic round trip.
    float cm = (float)pulse_us * ULTRASONIC.SOUND_SPEED_MPS / 20000.0f;
    if (cm < ULTRASONIC.MIN_DISTANCE_CM || cm > ULTRASONIC.MAX_DISTANCE_CM) {
        return PUMP_FAIL("Echo distance outside configured range");
    }
    *distance_cm = cm;
    return true;
}

static bool JSN_DistanceToLevel(float distance_cm, float sensor_height_ft, float *feet) {
    // Height from zero-water datum minus the air gap measured by the sensor.
    float level = sensor_height_ft - distance_cm / 30.48f;
    if (!isfinite(level) || !isfinite(distance_cm) ||
        distance_cm < ULTRASONIC.MIN_DISTANCE_CM || distance_cm > ULTRASONIC.MAX_DISTANCE_CM ||
        level < 0 || level > ULTRASONIC.MAX_FEET) return PUMP_FAIL("Calculated water depth outside configured range");

    *feet = level;
    return true;
}
static portMUX_TYPE JSN_ECHO_LOCK = portMUX_INITIALIZER_UNLOCKED;
bool JSN_STARTED;
static bool JSN_CAPTURE;
static int64_t JSN_RISE_US, JSN_PULSE_US;

/* Capture one pulse in the GPIO ISR; never perform I2C, logging or delay here.
 * Shared timestamps are protected against concurrent ISR/task access.
 */
static void IRAM_ATTR JSN_EchoISR(void *arg) {
    int64_t now = esp_timer_get_time();
    bool high = gpio_get_level((gpio_num_t)(intptr_t)arg);
    portENTER_CRITICAL_ISR(&JSN_ECHO_LOCK);
    if (JSN_CAPTURE) {
        if (high && JSN_RISE_US == 0) {
            JSN_RISE_US = now;
        } else if (!high && JSN_RISE_US > 0) {
            JSN_PULSE_US = now - JSN_RISE_US;
            JSN_CAPTURE = false;
        }
    }
    portEXIT_CRITICAL_ISR(&JSN_ECHO_LOCK);
}

static bool JSN_SR04T_ReadDistance(float *distance_cm) {
    // A high ECHO before triggering indicates a busy/stuck sensor.
    if (gpio_get_level(ULTRASONIC.ECHO_GPIO)) return PUMP_FAIL("ECHO stuck high");

    portENTER_CRITICAL(&JSN_ECHO_LOCK);
    JSN_RISE_US = 0;
    JSN_PULSE_US = 0;
    JSN_CAPTURE = true;
    portEXIT_CRITICAL(&JSN_ECHO_LOCK);

    // TRIG pulse >= 10 microseconds (12 us here).
    esp_err_t ret = gpio_set_level(ULTRASONIC.TRIG_GPIO, 1);
    if (ret == ESP_OK) {
        esp_rom_delay_us(12);
        ret = gpio_set_level(ULTRASONIC.TRIG_GPIO, 0);
    }

    // The ISR records the exact pulse width. The task only waits for it,
    // yielding to the scheduler instead of busy-waiting on the GPIO.
    int64_t deadline = esp_timer_get_time() + (int64_t)ULTRASONIC.ECHO_TIMEOUT_MS * 1000;
    int64_t pulse_us = 0;

    while (ret == ESP_OK && esp_timer_get_time() < deadline) {
        portENTER_CRITICAL(&JSN_ECHO_LOCK);
        pulse_us = JSN_PULSE_US;
        portEXIT_CRITICAL(&JSN_ECHO_LOCK);
        if (pulse_us > 0) break;
        vTaskDelay(1);
    }

    portENTER_CRITICAL(&JSN_ECHO_LOCK);
    JSN_CAPTURE = false;
    portEXIT_CRITICAL(&JSN_ECHO_LOCK);
    if (ret != ESP_OK || pulse_us <= 0) return PUMP_FAIL("TRIG write failed or ECHO timeout");

    return JSN_PulseToDistance(pulse_us, distance_cm);
}

/* Store a fresh valid batch, or explicitly invalidate after a failed batch.
 * Only last VALID sample timestamp is updated on success.
 */
static void PUMP_PublishUltrasonic(float feet, float distance_cm, bool valid) {
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    ULTRASONIC.ULTRASONIC_VALID = valid && isfinite(feet) && feet >= 0 &&
                                 feet <= ULTRASONIC.MAX_FEET;
    if (ULTRASONIC.ULTRASONIC_VALID) {
        ULTRASONIC.ULTRASONIC_FEET = feet;
        ULTRASONIC.ULTRASONIC_DISTANCE_CM = distance_cm;
        ULTRASONIC.ULTRASONIC_MS = PUMP_Now();
    }
    xSemaphoreGive(PUMP_LOCK);
}

static void JSN_SR04T_Task(void *arg) {
    (void)arg;
    float samples[JSN_MAX_SAMPLES];

    while (1) {
        uint8_t valid_count = 0;
        for (uint8_t i = 0; i < ULTRASONIC.SAMPLE_COUNT; i++) {
            float cm =0.0f;
            if (JSN_SR04T_ReadDistance(&cm)) {
                samples[valid_count++] = cm;
            }
            // At least 80 ms between measurements, including failed echoes.
            vTaskDelay(pdMS_TO_TICKS(ULTRASONIC.SAMPLE_INTERVAL_MS) + 1);
        }

        float distance = 0, feet = 0;
        bool valid = JSN_FilterSamples(samples, valid_count, &distance) &&
                     JSN_DistanceToLevel(distance, ULTRASONIC.SENSOR_HEIGHT_FEET, &feet);

        PUMP_PublishUltrasonic(feet, distance, valid);
    }
}

/* Call once AFTER PUMP_SYSTEM_Start; use actual available GPIO numbers.
 * Example only: sensor_height_feet = 9.0 if physically measured as 9 ft
 * above the same zero datum used by LEVEL_FEET[]. No pins are assumed.
 */
esp_err_t JSN_SR04T_Start(int trig_gpio, int echo_gpio, float sensor_height_feet) {

    if (!PUMP_STARTED || JSN_STARTED) PUMP_RETURN_ERROR(ESP_ERR_INVALID_STATE,"Ultrasonic startup state invalid");
    if (trig_gpio < 0 || echo_gpio < 0 || trig_gpio >= GPIO_NUM_MAX ||
        echo_gpio >= GPIO_NUM_MAX || trig_gpio == echo_gpio ||
        !GPIO_IS_VALID_OUTPUT_GPIO(trig_gpio) || !GPIO_IS_VALID_GPIO(echo_gpio) || !isfinite(sensor_height_feet) ||
        // At maximum water level remain outside the sensor's blind zone.
        (sensor_height_feet - ULTRASONIC.MAX_FEET) * 30.48f < ULTRASONIC.MIN_DISTANCE_CM ||
        sensor_height_feet * 30.48f > ULTRASONIC.MAX_DISTANCE_CM) {
        PUMP_RETURN_ERROR(ESP_ERR_INVALID_ARG,"Invalid ultrasonic GPIO or mounting height");
    }

    ULTRASONIC.TRIG_GPIO = trig_gpio;
    ULTRASONIC.ECHO_GPIO = echo_gpio;
    ULTRASONIC.SENSOR_HEIGHT_FEET = sensor_height_feet;

    gpio_config_t trig = {
        .pin_bit_mask = 1ULL << trig_gpio,
        .mode = GPIO_MODE_OUTPUT,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config_t echo = {
        .pin_bit_mask = 1ULL << echo_gpio,
        .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    esp_err_t ret = gpio_config(&trig);
    if (ret != ESP_OK) PUMP_RETURN_ERROR(ret,esp_err_to_name(ret));
    ret = gpio_set_level(trig_gpio, 0);
    if (ret != ESP_OK) PUMP_RETURN_ERROR(ret,esp_err_to_name(ret));
    ret = gpio_config(&echo);
    if (ret != ESP_OK) PUMP_RETURN_ERROR(ret,esp_err_to_name(ret));

    // Existing DCN/TCA driver may have already installed the GPIO ISR service.
    ret = gpio_install_isr_service(0);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) PUMP_RETURN_ERROR(ret,esp_err_to_name(ret));
    ret = gpio_isr_handler_add(echo_gpio, JSN_EchoISR, (void *)(intptr_t)echo_gpio);
    if (ret != ESP_OK) PUMP_RETURN_ERROR(ret,esp_err_to_name(ret));

    // Invalidate a previous external measurement before starting the JSN task.
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    JSN_STARTED = true;
    ULTRASONIC.ULTRASONIC_VALID = false;
    xSemaphoreGive(PUMP_LOCK);

    if (xTaskCreate(JSN_SR04T_Task, "JSN_SR04T", 3072, NULL, 4, NULL) != pdPASS) {
        xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
        JSN_STARTED = false;
        xSemaphoreGive(PUMP_LOCK);
        gpio_isr_handler_remove(echo_gpio);
        PUMP_RETURN_ERROR(ESP_ERR_NO_MEM,"Ultrasonic task creation failed");
    }
    return ESP_OK;
}
void PUMP_SYSTEM_LevelUpdate(float feet, bool valid){
    
    if (!PUMP_STARTED) { PUMP_FAIL("External level update before initialization"); return; }
    xSemaphoreTake(PUMP_LOCK, portMAX_DELAY);
    if (!JSN_STARTED) {
        ULTRASONIC.ULTRASONIC_VALID = valid && isfinite(feet) &&
                                     feet >= 0 && feet <= ULTRASONIC.MAX_FEET;
        if (ULTRASONIC.ULTRASONIC_VALID) {
            ULTRASONIC.ULTRASONIC_FEET = feet;
            ULTRASONIC.ULTRASONIC_DISTANCE_CM = NAN; // External depth, no raw distance
            ULTRASONIC.ULTRASONIC_MS = PUMP_Now();
        }
    }
    bool rejected=JSN_STARTED || !ULTRASONIC.ULTRASONIC_VALID;
    xSemaphoreGive(PUMP_LOCK);
    if(rejected) PUMP_FAIL("External level update invalid or JSN active");
}

bool PUMP_ULTRASONIC_Validate(void) {
    if (!(ULTRASONIC.SAMPLE_COUNT >= 3 && ULTRASONIC.SAMPLE_COUNT <= JSN_MAX_SAMPLES &&
           ULTRASONIC.MIN_VALID_SAMPLES > ULTRASONIC.SAMPLE_COUNT / 2 &&
           ULTRASONIC.MIN_VALID_SAMPLES <= ULTRASONIC.SAMPLE_COUNT &&
           ULTRASONIC.SAMPLE_INTERVAL_MS >= 80 && ULTRASONIC.SAMPLE_INTERVAL_MS <= 500 &&
           ULTRASONIC.ECHO_TIMEOUT_MS >= 60 && ULTRASONIC.ECHO_TIMEOUT_MS <= 100 &&
           ULTRASONIC.ULTRASONIC_TIMEOUT_MS >
               ULTRASONIC.SAMPLE_COUNT * (ULTRASONIC.SAMPLE_INTERVAL_MS + ULTRASONIC.ECHO_TIMEOUT_MS) &&
           isfinite(ULTRASONIC.MIN_DISTANCE_CM) && ULTRASONIC.MIN_DISTANCE_CM >= 25 &&
           isfinite(ULTRASONIC.MAX_DISTANCE_CM) && ULTRASONIC.MAX_DISTANCE_CM <= 600 &&
           ULTRASONIC.MAX_DISTANCE_CM > ULTRASONIC.MIN_DISTANCE_CM &&
           isfinite(ULTRASONIC.OUTLIER_CM) && ULTRASONIC.OUTLIER_CM > 0 &&
           isfinite(ULTRASONIC.SOUND_SPEED_MPS) && ULTRASONIC.SOUND_SPEED_MPS >= 300 &&
           ULTRASONIC.SOUND_SPEED_MPS <= 380)) return PUMP_FAIL("Invalid ultrasonic sampling configuration");
    return true;
}
