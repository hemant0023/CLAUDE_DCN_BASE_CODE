/*
 * PUMP_ULTRASONIC.c
 *
 * Water controller: level from an ultrasonic sensor JSN-SR04T above the water. A pulse on TRIG_PIN starts it, the
 * length of the pulse on ECHO_PIN is the time of the sound. The interrupt takes the times, the task does the rest.
 *
 * CHANGE 2026-12-29: from the old project, pins and values from the settings, the filter is in PUMP_LOGIC.c.
 * REASON: every value can be changed on the web page.
 */
#include <math.h>
#include <driver/gpio.h>
#include <esp_attr.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "PUMP_PRIVATE.h"

static const char *TAG = "ULTRASONIC";
static portMUX_TYPE ECHO_LOCK = portMUX_INITIALIZER_UNLOCKED;
static bool CAPTURE;
static int64_t RISE_US, PULSE_US;

static void IRAM_ATTR ECHO_ISR(void *ARG) {
    int64_t NOW = esp_timer_get_time();
    bool HIGH = gpio_get_level((gpio_num_t)(intptr_t)ARG);
    portENTER_CRITICAL_ISR(&ECHO_LOCK);
    if (CAPTURE) {
        if (HIGH && RISE_US == 0) {
            RISE_US = NOW;
        } else if (!HIGH && RISE_US > 0) {
            PULSE_US = NOW - RISE_US;
            CAPTURE = false;
        }
    }
    portEXIT_CRITICAL_ISR(&ECHO_LOCK);
}

static void CAPTURE_SET(bool ON) {
    portENTER_CRITICAL(&ECHO_LOCK);
    if (ON) {
        RISE_US = PULSE_US = 0;
    }
    CAPTURE = ON;
    portEXIT_CRITICAL(&ECHO_LOCK);
}

static bool READ_DISTANCE(float *CM) {
    if (gpio_get_level(PUMP_SET.ECHO_PIN)) {
        return false; // busy, or the wire is broken
    }
    CAPTURE_SET(true);
    if (gpio_set_level(PUMP_SET.TRIG_PIN, 1) != ESP_OK) {
        CAPTURE_SET(false);
        return false;
    }
    esp_rom_delay_us(12);
    gpio_set_level(PUMP_SET.TRIG_PIN, 0);
    int64_t END = esp_timer_get_time() + PUMP_ECHO_WAIT_MS * 1000;
    int64_t PULSE = 0;
    while (PULSE == 0 && esp_timer_get_time() < END) {
        vTaskDelay(1);
        portENTER_CRITICAL(&ECHO_LOCK);
        PULSE = PULSE_US;
        portEXIT_CRITICAL(&ECHO_LOCK);
    }
    CAPTURE_SET(false);
    return PUMP_PulseToDistance(&PUMP_SET, PULSE, CM);
}

static void TASK(void *ARG) {
    (void)ARG;
    float SAMPLES[PUMP_SAMPLES_MAX];
    bool WAS_VALID = true;
    for (;;) {
        unsigned N = 0;
        for (int i = 0; i < PUMP_SET.SAMPLE_COUNT; i++) {
            float CM = 0;
            if (READ_DISTANCE(&CM)) {
                SAMPLES[N++] = CM;
            }
            vTaskDelay(pdMS_TO_TICKS(PUMP_SAMPLE_EVERY_MS) + 1);
        }
        float CM = NAN;
        int32_t LEVEL = 0;
        bool VALID = PUMP_FilterSamples(&PUMP_SET, SAMPLES, N, &CM) && PUMP_DistanceToLevel(&PUMP_SET, CM, &LEVEL);
        PUMP_LevelUpdate(LEVEL, CM, PUMP_Now(), VALID);
        if (VALID != WAS_VALID) {
            ESP_LOGW(TAG, "%s, %u of %d samples, %.1f cm", VALID ? "level good" : "no level", N, PUMP_SET.SAMPLE_COUNT,
                     CM);
        }
        WAS_VALID = VALID;
    }
}

esp_err_t PUMP_ULTRASONIC_Start(void) {
    const int T = PUMP_SET.TRIG_PIN, E = PUMP_SET.ECHO_PIN;
    const gpio_config_t TRIG = {.pin_bit_mask = 1ULL << T, .mode = GPIO_MODE_OUTPUT};
    const gpio_config_t ECHO = {.pin_bit_mask = 1ULL << E, .mode = GPIO_MODE_INPUT, .intr_type = GPIO_INTR_ANYEDGE};
    esp_err_t r = gpio_config(&TRIG);
    if (r == ESP_OK) {
        r = gpio_set_level(T, 0);
    }
    if (r == ESP_OK) {
        r = gpio_config(&ECHO);
    }
    if (r == ESP_OK) {
        r = gpio_install_isr_service(0);
        r = r == ESP_ERR_INVALID_STATE ? ESP_OK : r; // another part installed it
    }
    if (r == ESP_OK) {
        r = gpio_isr_handler_add(E, ECHO_ISR, (void *)(intptr_t)E);
    }
    if (r == ESP_OK && xTaskCreate(TASK, "PUMP_LEVEL", 4096, NULL, 4, NULL) != pdPASS) {
        gpio_isr_handler_remove(E);
        r = ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "trigger GPIO %d, echo GPIO %d, height %.2f ft: %s", T, E, PUMP_SET.SENSOR_HEIGHT / 100.0,
             esp_err_to_name(r));
    return r;
}
