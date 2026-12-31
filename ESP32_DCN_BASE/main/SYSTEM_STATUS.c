/*
 * SYSTEM_STATUS.c - see SYSTEM_STATUS.h
 */
#include "SYSTEM_STATUS.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <nvs.h>
#include <soc/soc_caps.h>
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#if SOC_TEMP_SENSOR_SUPPORTED
#include "driver/temperature_sensor.h"
#endif

#include "ACTIVITY_LOG.h"
#include "ALARMS.h"
#include "CLOUD_HTTP.h"
#include "CLOUD_SERVER.h"
#include "COMM_GSM.h"
#include "COMM_MANAGER.h"
#include "DCN_API.h"
#include "ETHERNET_CONFIGURATION.h"
#include "FCC_NETWORK.h"
#include "FCC_SYSTEM.h"
#include "LCD_DISPLAY.h"
#include "OLED_DISPLAY_SD1306.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"
#include "STORE_DATA.h"
#include "TCA9555_GPIO_EXT.h"
#include "UART_CONFIGURATION.h"
#include "WIFI_CONFIGURATION.h"

#define TAG "SYSTEM_STATUS"
#define EVERY_S 10
#define KEPT 60 // 10 minutes
#define CORES configNUMBER_OF_CORES
#define HEAP (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)

/* State of a part, also the text in the answer. OFF: not switched on. MISSING: not fitted or not found. */
#define GOOD "GOOD"
#define WARN "WARN"
#define BAD "BAD"
#define OFF "OFF"
#define MISSING "MISSING"

typedef struct {
    uint8_t LOAD[CORES]; // percent
    uint16_t FREE_KB;
} SAMPLE_t;

static SAMPLE_t LIST[KEPT];
static uint32_t TAKEN; // since the start
static portMUX_TYPE LOCK = portMUX_INITIALIZER_UNLOCKED;
#if SOC_TEMP_SENSOR_SUPPORTED
static temperature_sensor_handle_t CHIP_SENSOR;
#endif

/* ==================== measuring ==================== */
/* The time in which the idle task of a core ran is the time without work. */
static void MEASURE(void *ARG) {
    static uint32_t IDLE_BEFORE[CORES];
    static int64_t BEFORE;
    SAMPLE_t S = {.FREE_KB = heap_caps_get_free_size(HEAP) / 1024};
    int64_t NOW = esp_timer_get_time();
    int64_t PAST = NOW - BEFORE;
    for (int i = 0; i < CORES; i++) {
        uint32_t IDLE = ulTaskGetIdleRunTimeCounterForCore(i); // goes over its end, the difference stays right
        uint32_t FREE = IDLE - IDLE_BEFORE[i];
        IDLE_BEFORE[i] = IDLE;
        S.LOAD[i] = PAST > 0 && FREE < PAST ? 100 - (uint32_t)(FREE * 100ULL / PAST) : 0;
    }
    bool FIRST = BEFORE == 0;
    BEFORE = NOW;
    if (FIRST) {
        return;
    }
    portENTER_CRITICAL(&LOCK);
    LIST[TAKEN % KEPT] = S;
    TAKEN++;
    portEXIT_CRITICAL(&LOCK);
}

esp_err_t SYSTEM_STATUS_START(void) {
    esp_err_t r;
#if SOC_TEMP_SENSOR_SUPPORTED
    temperature_sensor_config_t T = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    if ((r = temperature_sensor_install(&T, &CHIP_SENSOR)) == ESP_OK) {
        r = temperature_sensor_enable(CHIP_SENSOR);
    }
    if (r != ESP_OK) {
        ESP_LOGW(TAG, "no temperature of the chip: %s", esp_err_to_name(r));
        CHIP_SENSOR = NULL;
    }
#endif
    static esp_timer_handle_t TIMER;
    if (TIMER != NULL) {
        return ESP_OK;
    }
    const esp_timer_create_args_t A = {.callback = MEASURE, .name = "SYSTEM_STATUS", .skip_unhandled_events = true};
    MEASURE(NULL);
    r = esp_timer_create(&A, &TIMER);
    if (r == ESP_OK) {
        r = esp_timer_start_periodic(TIMER, EVERY_S * 1000000ULL);
    }
    ESP_LOGI(TAG, "start: %s", esp_err_to_name(r));
    return r;
}

/* ==================== the answer ==================== */
static void PROCESSOR_JSON(cJSON *O, const SAMPLE_t *S, uint32_t N, uint32_t FIRST) {
    cJSON *P = cJSON_AddArrayToObject(O, "CPU");
    for (int c = 0; c < CORES; c++) {
        cJSON *LOAD = cJSON_CreateArray();
        for (uint32_t i = 0; i < N; i++) {
            cJSON_AddItemToArray(LOAD, cJSON_CreateNumber(S[(FIRST + i) % KEPT].LOAD[c]));
        }
        cJSON_AddItemToArray(P, LOAD);
    }
    cJSON *T = NULL;
#if SOC_TEMP_SENSOR_SUPPORTED
    float C;
    if (CHIP_SENSOR != NULL && temperature_sensor_get_celsius(CHIP_SENSOR, &C) == ESP_OK) {
        T = cJSON_CreateNumber((int)C);
    }
#endif
    cJSON_AddItemToObject(O, "CHIP_TEMPERATURE", T != NULL ? T : cJSON_CreateNull());
    cJSON_AddNumberToObject(O, "TASKS", uxTaskGetNumberOfTasks());
}

static void MEMORY_JSON(cJSON *O, const SAMPLE_t *S, uint32_t N, uint32_t FIRST) {
    cJSON *M = cJSON_AddObjectToObject(O, "MEMORY");
    cJSON_AddNumberToObject(M, "FREE", heap_caps_get_free_size(HEAP));
    cJSON_AddNumberToObject(M, "TOTAL", heap_caps_get_total_size(HEAP));
    cJSON_AddNumberToObject(M, "MIN_FREE", heap_caps_get_minimum_free_size(HEAP));
    cJSON_AddNumberToObject(M, "LARGEST", heap_caps_get_largest_free_block(HEAP));
    cJSON_AddNumberToObject(M, "PSRAM_FREE", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    cJSON_AddNumberToObject(M, "PSRAM_TOTAL", heap_caps_get_total_size(MALLOC_CAP_SPIRAM));
    cJSON *H = cJSON_AddArrayToObject(M, "HISTORY_KB");
    for (uint32_t i = 0; i < N; i++) {
        cJSON_AddItemToArray(H, cJSON_CreateNumber(S[(FIRST + i) % KEPT].FREE_KB));
    }
    nvs_stats_t V;
    if (nvs_get_stats(NULL, &V) == ESP_OK) {
        cJSON_AddNumberToObject(M, "SETTINGS_USED", V.used_entries);
        cJSON_AddNumberToObject(M, "SETTINGS_TOTAL", V.total_entries);
    }
}

static cJSON *PART(cJSON *A, const char *ID, const char *STATE, const char *TEXT) {
    cJSON *P = cJSON_CreateObject();
    cJSON_AddStringToObject(P, "ID", ID);
    cJSON_AddStringToObject(P, "STATE", STATE);
    cJSON_AddStringToObject(P, "TEXT", TEXT);
    cJSON_AddItemToArray(A, P);
    return P;
}

static void NETWORK_PARTS(cJSON *A) {
    const WIFI_CREDENTIAL_STRCT *W = &WIFI_CREDENTIAL;
    ETHERNET_STATE_t E;
    GSM_STATE_t G;
    COMM_STATUS_t T;
    MQTT_SETTINGS_t M;
    ETHERNET_STATE_GET(&E);
    GSM_STATE_GET(&G);
    COMM_STATUS(&T);
    MQTT_SETTINGS(&M);
    bool BROKER = M.HOST[0] != '\0';
    memset(&M, 0, sizeof(M)); // holds the password
    PART(A, "ETHERNET", !E.FITTED ? MISSING : strcmp(E.STATUS, "OFF") == 0 ? OFF : E.CONNECTED ? GOOD : WARN,
         E.FITTED ? E.STATUS : "NOT FITTED");
    if (WIFI_MODE == WIFI_MODE_NULL) {
        PART(A, "WIFI", OFF, "OFF");
    } else if (W->WIFI_CONNECTED_FLAG) {
        cJSON_AddNumberToObject(PART(A, "WIFI", W->RSSI_PER < 20 ? WARN : GOOD, "CONNECTED"), "PERCENT", W->RSSI_PER);
    } else {
        PART(A, "WIFI", WIFI_MODE == WIFI_MODE_AP ? GOOD : WARN, WIFI_MODE == WIFI_MODE_AP ? "HOTSPOT" : "NOT CONNECTED");
    }
    bool NO_GSM = strcmp(G.TEXT, "OFF") == 0;
    cJSON *P = PART(A, "GSM", NO_GSM ? OFF : G.REGISTERED ? GOOD : WARN, G.TEXT);
    if (G.REGISTERED && G.SIGNAL_DBM != 0) {
        cJSON_AddNumberToObject(P, "PERCENT", (G.SIGNAL_DBM + 113) * 100 / 62); // -113 dBm: none, -51 dBm: best
    }
    const COMM_LINK_t *L = &T.LINK[COMM_LORA];
    PART(A, "LORA", strcmp(L->TEXT, "OFF") == 0 ? OFF : L->CONNECTED ? GOOD : WARN, L->TEXT);
    PART(A, "MQTT", T.ACTIVE != COMM_AUTO ? GOOD : BROKER ? WARN : OFF,
         T.ACTIVE != COMM_AUTO ? "CONNECTED" : BROKER ? "NOT CONNECTED" : "OFF");
}

static void SENDER_PART(cJSON *A, const char *ID, void (*GET)(SENDER_STATUS_t *)) {
    SENDER_STATUS_t S;
    GET(&S);
    const char *STATE = strcmp(S.TEXT, "OFF") == 0 ? OFF : strcmp(S.TEXT, "OK") == 0 ? GOOD : WARN;
    PART(A, ID, strcmp(S.TEXT, "ERROR") == 0 ? BAD : STATE, S.TEXT);
}

static void BOARD_PARTS(cJSON *A) {
    SD_CARD_STATE_t SD;
    SD_CARD_STATE(&SD);
    const char *CARD = SD.CONDITION == SD_CARD_READY ? GOOD : SD.CONDITION == SD_CARD_MISSING ? MISSING : BAD;
    cJSON *P = PART(A, "SD_CARD", CARD, SD_CARD_CONDITION_NAME(SD.CONDITION));
    if (SD.TOTAL_BYTES > 0) {
        cJSON_AddNumberToObject(P, "PERCENT", (int)((SD.TOTAL_BYTES - SD.FREE_BYTES) * 100 / SD.TOTAL_BYTES));
    }
    PART(A, "CLOCK", CLOCK_VALID(time(NULL)) ? GOOD : WARN, CLOCK_VALID(time(NULL)) ? CLOCK_SOURCE() : "NOT SET");
    PART(A, "CLOCK_CHIP", mcp79410_RTC_INIT_FLAG ? GOOD : MISSING, mcp79410_RTC_INIT_FLAG ? "RUNNING" : "NOT FOUND");
    bool PINS = TCA.INITIALIZED && TCA.DEVICE_ONLINE;
    PART(A, "INPUT_OUTPUT_CHIP", PINS ? GOOD : TCA.INITIALIZED ? BAD : MISSING,
         PINS ? "RUNNING" : TCA.INITIALIZED ? "NO ANSWER" : "NOT FOUND");
    FCC_DISPLAY_TYPE_t D = FCC_DISPLAY_TYPE(NULL);
    lcd_status_t LCD = {0};
    bool SHOWS = D == FCC_DISPLAY_OLED ? !ssd1306_lost() : lcd_get_status(&LCD) == ESP_OK && LCD.online;
    PART(A, "DISPLAY", D == FCC_DISPLAY_NONE ? OFF : SHOWS ? GOOD : BAD,
         D == FCC_DISPLAY_NONE ? "OFF" : SHOWS ? "RUNNING" : "NO ANSWER");
}

static void SERIAL_PARTS(cJSON *A) {
    for (SERIAL_PORT_t i = 0; i < SERIAL_PORT_COUNT; i++) {
        const char *TEXT = UART_PORT_STATUS(i);
        if (strcmp(TEXT, "NOT FITTED") == 0) {
            continue; // the board has fewer ports
        }
        UART_COUNT_t C;
        UART_COUNT_GET(i, &C);
        const char *STATE = strcmp(TEXT, "RUNNING") == 0 ? GOOD : strcmp(TEXT, "OFF") == 0 ? OFF : BAD;
        cJSON *P = PART(A, UART_PORT_NAME(i), STATE, TEXT);
        cJSON_AddNumberToObject(P, "SENT", C.TX);
        cJSON_AddNumberToObject(P, "RECEIVED", C.RX);
        cJSON_AddNumberToObject(P, "ERRORS", C.ERRORS);
    }
}

static void COUNTS_JSON(cJSON *O) {
    DCN_API_COUNT_t W;
    DCN_API_COUNT(&W);
    cJSON *R = cJSON_AddObjectToObject(O, "REQUESTS");
    cJSON_AddNumberToObject(R, "ALL", W.ALL);
    cJSON_AddNumberToObject(R, "REFUSED", W.REFUSED);
    cJSON_AddNumberToObject(R, "FAILED", W.FAILED);
    cJSON_AddNumberToObject(R, "AVERAGE_MS", W.AVERAGE_MS);
    cJSON_AddNumberToObject(R, "LONGEST_MS", W.LONGEST_MS);
    cJSON_AddNumberToObject(O, "ERRORS", ACTIVITY_LOG_ERRORS());
    STORE_STATE_t S, SUM = {0};
    for (int i = 0; i < STORE_COUNT; i++) {
        STORE_STATE(i, &S);
        SUM.BYTES += S.BYTES;
        SUM.SENT += S.SENT;
        SUM.LOST += S.LOST;
    }
    cJSON *M = cJSON_AddObjectToObject(O, "MESSAGES"); // kept on the SD card without a network
    cJSON_AddNumberToObject(M, "WAITING_BYTES", SUM.BYTES);
    cJSON_AddNumberToObject(M, "SENT_LATER", SUM.SENT);
    cJSON_AddNumberToObject(M, "LOST", SUM.LOST);
}

static esp_err_t STATUS_GET(httpd_req_t *req) {
    SAMPLE_t S[KEPT];
    portENTER_CRITICAL(&LOCK);
    memcpy(S, LIST, sizeof(S));
    uint32_t ALL = TAKEN;
    portEXIT_CRITICAL(&LOCK);
    uint32_t N = ALL < KEPT ? ALL : KEPT;
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "EVERY_S", EVERY_S);
    PROCESSOR_JSON(O, S, N, ALL - N);
    MEMORY_JSON(O, S, N, ALL - N);
    COUNTS_JSON(O);
    cJSON_AddNumberToObject(O, "ALARMS", ALARMS_ACTIVE_COUNT());
    cJSON *A = cJSON_AddArrayToObject(O, "PARTS");
    NETWORK_PARTS(A);
    SENDER_PART(A, "LOCAL_SERVER", CLOUD_HTTP_STATUS);
    SENDER_PART(A, "CLOUD_SERVER", CLOUD_SERVER_STATUS);
    BOARD_PARTS(A);
    SERIAL_PARTS(A);
    return DCN_API_DATA(req, O);
}

void SYSTEM_STATUS_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/system-status", .PLACE = "SYSTEM_STATUS", .GET = STATUS_GET, .MODULE = MODULE_DASHBOARD},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
