#include "ACTIVITY_LOG.h"
/*
 * GPIO_CONFIGURATION.c
 *
 *  Created on: 21-Aug-2026
 *      Author: Acer
 */

#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_log.h>
#include <esp_err.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"

#include "CUSTUM_EVENT.h"
#include <RTC_CONFIGURATION.h>
#include <GPIO_CONFIGURATION.h>
bool WIFI_RESET_BUTTON_DIASBLE_FLAG  =  true;
///GPIO///////
#include "hal/gpio_types.h"
#include "driver/gpio.h"

#include "esp_timer.h"
#include <time.h>
#include <sys/time.h>


static const char *TAG = "PINS";
static const char *const PART_NAMES[PINS_PART_COUNT] = {
    "NOBODY", "RS485",        "I2C", "SD CARD", "TCA9555",  "BUTTON",           "LED",
    "RS232",  "RS485 SELECT", "GSM", "LORA",    "ETHERNET", "WATER CONTROLLER", "LOGIC",
};
#define PINS_OF(...) (const int8_t[]){__VA_ARGS__}, sizeof((const int8_t[]){__VA_ARGS__})
static const struct {
    const int8_t *PINS;
    size_t COUNT;
} FIXED[PINS_FIXED_COUNT] = {
    [PINS_RS485] = {PINS_OF(RS485_TXD_PIN, RS485_RXD_PIN, RS485_DE_PIN, RS485_RE_PIN)},
    [PINS_I2C] = {PINS_OF(I2C_MASTER_SDA, I2C_MASTER_SCL)},
    [PINS_SD_CARD] = {PINS_OF(PIN_NUM_MISO, PIN_NUM_MOSI, PIN_NUM_CLK, PIN_NUM_CS)},
    [PINS_TCA9555] = {PINS_OF(TCA9555_FEEDBACK_GPIO)},
    [PINS_BUTTON] = {PINS_OF(IN_PIN_1)},
    [PINS_LED] = {PINS_OF(LED_OUTPUT_BOOT)},
    [PINS_RS232] = {PINS_OF(RS232_TXD_PIN, RS232_RXD_PIN, RS232_DTR_PIN)},
};

static uint8_t OWNER[BOARD_PIN_COUNT];          // PIN_PART_t
static bool PART_OK[PINS_PART_COUNT];
static portMUX_TYPE PINS_LOCK = portMUX_INITIALIZER_UNLOCKED;

/* The bus must be free until the RS485 port starts. The receiver stays on. */
void RS485_SEND_OFF(void) {
    gpio_set_level(RS485_DE_PIN, 0);
    gpio_set_level(RS485_RE_PIN, 0);
    gpio_set_direction(RS485_DE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(RS485_RE_PIN, GPIO_MODE_OUTPUT);
}

esp_err_t PINS_TAKE(PIN_PART_t PART, const int8_t *PINS, size_t COUNT) {
    int BAD_PIN = -1;
    uint8_t OTHER = PINS_NOBODY;
    if (PART <= PINS_NOBODY || PART >= PINS_PART_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    portENTER_CRITICAL(&PINS_LOCK);
    for (size_t i = 0; i < COUNT && BAD_PIN < 0; i++) {
        if (PINS[i] < 0) {
            continue;
        }
        if (PINS[i] >= BOARD_PIN_COUNT || (OWNER[PINS[i]] != PINS_NOBODY && OWNER[PINS[i]] != PART)) {
            BAD_PIN = PINS[i];
            OTHER = BAD_PIN < BOARD_PIN_COUNT ? OWNER[BAD_PIN] : PINS_NOBODY;
        }
        for (size_t k = 0; k < i && BAD_PIN < 0; k++) {
            if (PINS[k] == PINS[i]) {
                BAD_PIN = PINS[i];
                OTHER = PART;
            }
        }
    }
    for (size_t i = 0; i < COUNT && BAD_PIN < 0; i++) {
        if (PINS[i] >= 0) {
            OWNER[PINS[i]] = PART;
        }
    }
    PART_OK[PART] = BAD_PIN < 0;
    portEXIT_CRITICAL(&PINS_LOCK);
    if (BAD_PIN >= 0) {
        ESP_LOGE(TAG, "GPIO %d of %s is used by %s. %s is not started", BAD_PIN, PART_NAMES[PART], PART_NAMES[OTHER], PART_NAMES[PART]);
        return ESP_ERR_INVALID_STATE;
    }
    return ESP_OK;
}

void PINS_GIVE(PIN_PART_t PART) {
    portENTER_CRITICAL(&PINS_LOCK);
    for (int i = 0; i < BOARD_PIN_COUNT; i++) {
        if (OWNER[i] == PART) {
            OWNER[i] = PINS_NOBODY;
        }
    }
    PART_OK[PART] = false;
    portEXIT_CRITICAL(&PINS_LOCK);
}

const char *PIN_OWNER_NAME(int PIN) {
    uint8_t PART = PIN >= 0 && PIN < BOARD_PIN_COUNT ? OWNER[PIN] : PINS_NOBODY;
    return PART != PINS_NOBODY ? PART_NAMES[PART] : NULL;
}

bool PINS_OK(PIN_PART_t PART) {
    return PART < PINS_PART_COUNT && PART_OK[PART];
}

void PINS_CHECK(void) {
    int GOOD = 0;
    for (int i = PINS_NOBODY + 1; i < PINS_FIXED_COUNT; i++) {
        GOOD += PINS_TAKE(i, FIXED[i].PINS, FIXED[i].COUNT) == ESP_OK;
    }
    ESP_LOGI(TAG, "%s: %d of %d parts have their own pins", BOARD_NAME, GOOD, PINS_FIXED_COUNT - 1);
}

bool PIN_SELECTABLE(int PIN, bool IS_OUTPUT) {
    if (PIN < 0 || PIN >= BOARD_PIN_COUNT || (BOARD_PINS_RESERVED >> PIN & 1) || (IS_OUTPUT && (BOARD_PINS_INPUT_ONLY >> PIN & 1))) {
        return false;
    }
    for (int i = PINS_NOBODY + 1; i < PINS_FIXED_COUNT; i++) {
        for (size_t k = 0; k < FIXED[i].COUNT; k++) {
            if (FIXED[i].PINS[k] == PIN) {
                return false;
            }
        }
    }
    return true;
}

 int GPIO_READ_LEVEL_PIN(gpio_num_t GPIO_PIN){

    return gpio_get_level(GPIO_PIN);


}


/* CHANGE 2026-12-28: only the LED is set here.
 * REASON: DTR belongs to the RS232 port, which sets it when it starts. */
void GPIO_PIN_INIT(void) {
    if (!PINS_OK(PINS_LED)) {
        return;
    }
    const gpio_config_t io_conf_out = {
        .pin_bit_mask = 1ULL << LED_OUTPUT_BOOT,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t ret = gpio_config(&io_conf_out);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LED pin not set: %s", esp_err_to_name(ret));
        return;
    }
    gpio_set_level(LED_OUTPUT_BOOT, 0);
}

 void GPIO_OUTPUT(gpio_num_t GPIO_NO , uint32_t level ){

       gpio_set_level(GPIO_NO, level);

 }

   
   void IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(int current_state)
{
    static uint64_t press_start_time = 0;
    static bool button_prev_state = false;

    uint64_t now = esp_timer_get_time();
 
   
    // Detect press
    if (current_state && !button_prev_state)
    {
        press_start_time = now;
        ESP_LOGW("BUTTON", "Pressed");
    }

    // While holding (optional debug)
    if (current_state && button_prev_state)
    {
        uint64_t duration = now - press_start_time;
        if (duration > 15000000){
			press_start_time  = 0;
			button_prev_state  = false;
	        ESP_LOGW("BUTTON", "State: %d Prev: %d", current_state, button_prev_state);
	        ESP_LOGE("BUTTON", "Holding ERROR  %llu ms", duration / 1000);
	        WIFI_RESET_BUTTON_DIASBLE_FLAG = true;
		 }
         
        ESP_LOGW("BUTTON", "Holding: %llu ms", duration / 1000);
    }
    

    // Detect release
    if (!current_state && button_prev_state)
    {
        uint64_t press_duration = now - press_start_time;

        ESP_LOGE("BUTTON", "Released: %llu ms", press_duration / 1000);

        if (press_duration >= 5000000)
        {
            ESP_LOGE("BUTTON", "Long Press  WiFi fallback");

            esp_event_post_to(
                main_event_handle,
                MAIN_EVENT_BASE,
                AP_STA_WIFI_FALLBACK,
                NULL,
                0,
                portMAX_DELAY
            );
        }
        else if (press_duration > 100000) // 100ms debounce
        {
            ESP_LOGE("BUTTON", "Short Press → Restart");

             ACTIVITY_LOG("RESET_REQUEST","LOCAL","Physical reset button");
             vTaskDelay(pdMS_TO_TICKS(300));
             (void)ACTIVITY_LOG_FLUSH(1500);
             esp_restart();
        }
    }

    button_prev_state = current_state;
    

}


