/*
 * FCC_DISPLAY.c
 *
 * Status screen, 20x4 LCD or 128x64 OLED, four lines of 20 characters each. The pages, their values and the change
 * time are the settings DISPLAY_PAGES and PAGE_TIME_S and work at once. Another screen type needs a restart.
 *
 * CHANGE 2026-12-28: pages, change time and brightness come from the settings. An OLED that was unplugged starts again.
 * REASON: there was one fixed page and a fixed time. The dispenser and tank pages are gone, no fuel parts.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "COMM_MANAGER.h"
#include "DCN_CONFIGURATION.h"
#include "ETHERNET_CONFIGURATION.h"
#include "FCC_SYSTEM.h"
#include "I2C_CONFIGURATION.h"
#include "LCD_DISPLAY.h"
#include "OLED_DISPLAY_SD1306.h"
#include "PUMP_CONTROL.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"
#include "SETTINGS_TABLE.h"

#define REFRESH_MS 500
#define OLED_AGAIN_MS 5000
typedef char LINES_t[DISPLAY_LINES][LCD_COLS + 1];

/* The same order as DISPLAY_VALUES in SETTINGS_TOPICS.c. New values only at the end. */
typedef enum {
    VALUE_EMPTY,
    VALUE_DEVICE_NAME,
    VALUE_SERIAL_NUMBER,
    VALUE_DATE_TIME,
    VALUE_IP_ADDRESS,
    VALUE_CONNECTION,
    VALUE_UPTIME,
    VALUE_SD_CARD,
    VALUE_FREE_MEMORY,
    VALUE_WATER_LEVEL,
    VALUE_WATER_FLOATS,
    VALUE_WATER_MOTORS,
    VALUE_WATER_STATUS,
} VALUE_t;

static bool STARTED;
static uint8_t PAGE_NOW;

/* ==================== text of a line ==================== */
static void SD_CARD_TEXT(char *OUT, size_t SIZE) {
    SD_CARD_STATE_t S;
    SD_CARD_STATE(&S);
    if (S.CONDITION == SD_CARD_READY) {
        snprintf(OUT, SIZE, "SD FREE %lu MB", (unsigned long)(S.FREE_BYTES >> 20));
    } else {
        snprintf(OUT, SIZE, "SD %s",
                 S.CONDITION == SD_CARD_NOT_READABLE ? "NOT READABLE" : SD_CARD_CONDITION_NAME(S.CONDITION));
    }
}

static void UPTIME_TEXT(char *OUT, size_t SIZE) {
    unsigned long S = esp_timer_get_time() / 1000000;
    snprintf(OUT, SIZE, "UP %lud %02lu:%02lu:%02lu", S / 86400, S / 3600 % 24, S / 60 % 60, S % 60);
}

static void VALUE_TEXT(VALUE_t VALUE, char *OUT, size_t SIZE) {
    char IP[16] = "";
    OUT[0] = '\0';
    switch (VALUE) {
    case VALUE_DEVICE_NAME:
        strlcpy(OUT, DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, SIZE);
        break;
    case VALUE_SERIAL_NUMBER:
        snprintf(OUT, SIZE, "SN %s", NVS_STORAGE.SERIAL_NUMBER_STRING);
        break;
    case VALUE_DATE_TIME:
        strlcpy(OUT, DATE_TIME_STR, SIZE);
        break;
    case VALUE_IP_ADDRESS:
        NETWORK_IP(IP, sizeof(IP));
        snprintf(OUT, SIZE, "IP %s", IP[0] != '\0' ? IP : "NO NETWORK");
        break;
    case VALUE_CONNECTION:
        snprintf(OUT, SIZE, "SERVER %s", COMM_ACTIVE() != COMM_AUTO ? COMM_NAME(COMM_ACTIVE()) : "OFFLINE");
        break;
    case VALUE_UPTIME:
        UPTIME_TEXT(OUT, SIZE);
        break;
    case VALUE_SD_CARD:
        SD_CARD_TEXT(OUT, SIZE);
        break;
    case VALUE_FREE_MEMORY:
        snprintf(OUT, SIZE, "MEMORY %u KB",
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) >> 10));
        break;
    case VALUE_WATER_LEVEL:
    case VALUE_WATER_FLOATS:
    case VALUE_WATER_MOTORS:
    case VALUE_WATER_STATUS:
        PUMP_DISPLAY_TEXT(VALUE - VALUE_WATER_LEVEL, OUT, SIZE);
        break;
    default:
        break;
    }
}

static bool PAGE_USED(const DISPLAY_SET_t *S, int PAGE) {
    for (int i = 0; i < DISPLAY_LINES; i++) {
        if (S->DISPLAY_PAGES[PAGE * DISPLAY_LINES + i] != VALUE_EMPTY) {
            return true;
        }
    }
    return false;
}

static void PAGE_TEXT(const DISPLAY_SET_t *S, int PAGE, LINES_t L) {
    for (int i = 0; i < DISPLAY_LINES; i++) {
        VALUE_TEXT(S->DISPLAY_PAGES[PAGE * DISPLAY_LINES + i], L[i], LCD_COLS + 1);
    }
}

/* The next page with values. The same one when there is no other. */
static uint8_t PAGE_NEXT(const DISPLAY_SET_t *S, uint8_t PAGE) {
    for (int i = 1; i <= DISPLAY_PAGES_MAX; i++) {
        if (PAGE_USED(S, (PAGE + i) % DISPLAY_PAGES_MAX)) {
            return (PAGE + i) % DISPLAY_PAGES_MAX;
        }
    }
    return PAGE;
}

/* ==================== the screens ==================== */
/* Only what changed is sent. Its font has no small letters. */
static void OLED_SHOW(LINES_t OLD, LINES_t L) {
    for (int i = 0; i < DISPLAY_LINES; i++) {
        for (int k = 0; k < LCD_COLS; k++) {
            if (OLD[i][k] != L[i][k]) {
                ssd1306_draw_char(k * 6, i * 2, toupper((uint8_t)L[i][k]));
            }
        }
    }
    memcpy(OLD, L, sizeof(LINES_t));
}

static void OLED_BEGIN(LINES_t OLD, uint8_t BRIGHTNESS) {
    ssd1306_init();
    ssd1306_set_contrast(BRIGHTNESS);
    ssd1306_clear();
    memset(OLD, ' ', sizeof(LINES_t));
}

static void OLED_LOOK(LINES_t OLD, uint8_t BRIGHTNESS, uint8_t *USED, TickType_t *TRIED) {
    if (ssd1306_lost() && xTaskGetTickCount() - *TRIED >= pdMS_TO_TICKS(OLED_AGAIN_MS)) {
        *TRIED = xTaskGetTickCount();
        OLED_BEGIN(OLD, BRIGHTNESS);
        *USED = BRIGHTNESS;
    } else if (*USED != BRIGHTNESS) {
        ssd1306_set_contrast(BRIGHTNESS);
        *USED = BRIGHTNESS;
    }
}

static void TASK(void *arg) {
    static LINES_t OLD;
    const bool OLED = (FCC_DISPLAY_TYPE_t)(uintptr_t)arg == FCC_DISPLAY_OLED;
    DISPLAY_SET_t S;
    TickType_t SINCE = xTaskGetTickCount();
    TickType_t TRIED = SINCE;
    SETTINGS_GET(SET_DISPLAY, &S);
    uint8_t BRIGHTNESS = S.OLED_BRIGHTNESS;
    if (OLED) {
        OLED_BEGIN(OLD, BRIGHTNESS);
    }
    for (;;) {
        LINES_t L;
        SETTINGS_GET(SET_DISPLAY, &S);
        if (!PAGE_USED(&S, PAGE_NOW) || xTaskGetTickCount() - SINCE >= pdMS_TO_TICKS(S.PAGE_TIME_S * 1000)) {
            PAGE_NOW = PAGE_NEXT(&S, PAGE_NOW);
            SINCE = xTaskGetTickCount();
        }
        PAGE_TEXT(&S, PAGE_NOW, L);
        for (int i = 0; i < DISPLAY_LINES; i++) {
            size_t N = strlen(L[i]);
            memset(L[i] + N, ' ', LCD_COLS - N);
            L[i][LCD_COLS] = '\0';
            if (!OLED) {
                lcd_write_line(i, L[i]); // sends only what changed
            }
        }
        if (OLED) {
            OLED_LOOK(OLD, S.OLED_BRIGHTNESS, &BRIGHTNESS, &TRIED);
            OLED_SHOW(OLD, L);
        } else {
            lcd_service(); // finds the LCD again after it was unplugged
        }
        vTaskDelay(pdMS_TO_TICKS(REFRESH_MS));
    }
}

esp_err_t FCC_DISPLAY_START(void) {
    uint8_t ADDRESS;
    FCC_DISPLAY_TYPE_t TYPE = FCC_DISPLAY_TYPE(&ADDRESS);
    if (TYPE == FCC_DISPLAY_NONE) {
        return ESP_OK;
    }
    if (!I2C_INIT_FLAG) {
        return ESP_ERR_INVALID_STATE;
    }
    if (TYPE == FCC_DISPLAY_LCD_20X4) {
        lcd_config_t C = LCD_DEFAULT_CONFIG();
        C.port = I2C_PORT;
        C.address = ADDRESS;
        C.bus_mutex = I2C_BusMutex();
        esp_err_t r = lcd_begin(&C);
        if (r == ESP_ERR_INVALID_ARG || r == ESP_ERR_NO_MEM) {
            return r; // not connected: lcd_service() keeps trying
        }
    } else {
        ssd1306_set_address(ADDRESS);
    }
    STARTED = xTaskCreatePinnedToCore(TASK, "FCC_DISPLAY", 4096, (void *)(uintptr_t)TYPE, tskIDLE_PRIORITY + 1, NULL,
                                      0) == pdPASS;
    return STARTED ? ESP_OK : ESP_ERR_NO_MEM;
}
