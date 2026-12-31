/*
 * COMM_LORA.c - see COMM_LORA.h
 *
 * Sends the state of the device every SEND_INTERVAL_S and takes commands from the gateway.
 * After each frame the device is silent for 99 times its duration, so it uses the frequency 1 % of the time.
 */
#include "COMM_LORA.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "CLOUD_ROUTER.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "LORA_PAYLOAD.h"

#define SILENCE 100                                      // 1 % of the time
#define ID_TEXT "LORA-"                                  // message_id of a command that came over LoRa
static const char *TAG = "LORA";
const char *const LORA_RANGE_NAMES[LORA_RANGES] = {"NEAR", "MEDIUM", "FAR", "CUSTOM"};

const LORA_RADIO_t *LORA_RADIO(uint8_t CONNECTION) {
    if (CONNECTION == LORA_ON_UART) {
        return &LORA_RADIO_UART;
    }
    return LORA_CS_PIN >= 0 && LORA_BUSY_PIN >= 0 ? &LORA_RADIO_SX1262 : NULL;
}

static const char *START_TEXT(esp_err_t r) {
    switch (r) {
    case ESP_ERR_NOT_SUPPORTED:
        return "SETTINGS OR PINS NOT ACCEPTED";
    case ESP_ERR_INVALID_STATE:
        return "PORT OR PIN IS USED BY ANOTHER PART";
    case ESP_ERR_NOT_FINISHED:
        return "MODULE FOUND, BUT ITS CLOCK DOES NOT START";
    default:
        return "MODULE GIVES NO ANSWER";
    }
}

/* ==================== settings ==================== */
void LORA_RANGE_USE(LORA_SETTINGS_t *S){
    static const uint8_t SF[] = {7, 9, 12}, CR[] = {5, 5, 8};
    if (S->RANGE >= LORA_CUSTOM) return;
    S->SPREADING_FACTOR = SF[S->RANGE]; S->CODING_RATE = CR[S->RANGE]; S->BANDWIDTH_KHZ = 125;
}
size_t LORA_FRAME_SIZE(const LORA_SETTINGS_t *S){ return S->SPREADING_FACTOR >= 11 ? 64 : S->SPREADING_FACTOR >= 9 ? 128 : 222; }
uint32_t LORA_FRAME_MS(const LORA_SETTINGS_t *S){ return LORA_AIR_TIME(LORA_FRAME_SIZE(S), S->SPREADING_FACTOR, S->BANDWIDTH_KHZ, S->CODING_RATE); }

/* ==================== counters ==================== */
/* TX_LIMIT is stored before the numbers below it are used, so no counter is used twice after a restart. */
static struct { uint32_t TX_LIMIT, RX_LAST; } SAVED;
static uint32_t TX;
static bool SAVE(void){ return STORE_BLOB_TO_NVS("FCC_NET", "LORA_CNT", &SAVED, sizeof(SAVED)) == ESP_OK; }

/* ==================== records ==================== */
/* CHANGE 2026-12-28: only the record of the device itself is left.
 * REASON: the pump, nozzle and tank records are gone. Step 10 adds the records of the devices here. */
static bool ADD_DEVICE(LORA_RECORDS_t *R){
    uint8_t B[8];
    size_t N = 0;
    LORA_PUT(B, &N, time(NULL), 4); LORA_PUT(B, &N, esp_timer_get_time() / 1000000, 4);
    return LORA_ADD(R, LORA_R_DEVICE, B, N);
}

/* Record number I of a round. False: it does not fit. *END: there are no more. */
static bool ADD_RECORD(LORA_RECORDS_t *R, int I, bool *END){
    if (I == 0) return ADD_DEVICE(R);
    *END = true;
    return true;
}

/* ==================== the link ==================== */
typedef struct { uint32_t ID; uint8_t STATUS; } ANSWER_t;
static QueueHandle_t ANSWERS;
static volatile bool WANTED, STOPPED = true;
static TaskHandle_t TASK_HANDLE;
static int64_t MS(void){ return esp_timer_get_time() / 1000; }

/* Topic and message as they come from MQTT, so a command is handled the same on every way. */
static void COMMAND(const uint8_t *D, uint8_t N){
    char TEXT[64], TOPIC[100], DATA[140];
    if (N < 5 || N - 4 >= (int)sizeof(TEXT)) return;
    memcpy(TEXT, D + 4, N - 4); TEXT[N - 4] = '\0';
    if (strpbrk(TEXT, "\"\\") || !CLOUD_TOPIC(1, TOPIC, sizeof(TOPIC))) return;       // 1: the command topic
    snprintf(DATA, sizeof(DATA), "{\"message_id\":\"" ID_TEXT "%lu\",\"command\":\"%s\"}", (unsigned long)LORA_GET(D, 4), TEXT);
    CLOUD_MESSAGE(TOPIC, DATA, false);
}

static void RECEIVED(const LORA_SETTINGS_t *S, const uint8_t *F, size_t N, int RSSI){
    uint8_t B[LORA_FRAME_MAX], TYPE, LEN;
    const uint8_t *D;
    LORA_ADDRESS_t A;
    size_t AT = 0, L = LORA_OPEN(S->KEY, F, N, &A, B);
    if (!L || A.NETWORK != S->NETWORK_ID || A.FROM != S->GATEWAY_ID || A.TO != S->DEVICE_ID) return;      // another network, or a wrong key
    if (A.COUNTER <= SAVED.RX_LAST){ ACTIVITY_LOGF("ERROR", "LORA", "Old frame %lu ignored", (unsigned long)A.COUNTER); return; }
    uint32_t OLD = SAVED.RX_LAST;
    SAVED.RX_LAST = A.COUNTER;
    if (!SAVE()){ SAVED.RX_LAST = OLD; ACTIVITY_LOG("ERROR", "LORA", "Command not run: the frame counter could not be saved"); return; }
    char T[64];
    snprintf(T, sizeof(T), "GATEWAY HEARD, %d dBm", RSSI);
    COMM_LINK_STATE(COMM_LORA, true, false, T);
    while (LORA_NEXT(B, L, &AT, &TYPE, &D, &LEN)) if (TYPE == LORA_R_COMMAND) COMMAND(D, LEN);
}

static bool TRANSMIT(const LORA_RADIO_t *RADIO, const LORA_SETTINGS_t *S, const LORA_RECORDS_t *R, int64_t *NEXT){
    uint8_t F[LORA_FRAME_MAX];
    if (TX >= SAVED.TX_LIMIT){
        SAVED.TX_LIMIT = TX + 100;
        if (!SAVE()){ SAVED.TX_LIMIT = TX; return false; }
    }
    LORA_ADDRESS_t A = {.NETWORK = S->NETWORK_ID, .FROM = S->DEVICE_ID, .TO = S->GATEWAY_ID, .COUNTER = ++TX};
    size_t N = LORA_CLOSE(S->KEY, &A, R, F);
    if (!N) return false;
    bool OK = RADIO->SEND(F, N);
    *NEXT = MS() + (int64_t)LORA_AIR_TIME(N, S->SPREADING_FACTOR, S->BANDWIDTH_KHZ, S->CODING_RATE) * SILENCE;
    if (!OK) ESP_LOGW(TAG, "frame not sent");
    return OK;
}

static void WORK(const LORA_RADIO_t *RADIO, const LORA_SETTINGS_t *S){
    int64_t NEXT = 0, ROUND = 0;                         // earliest next frame, start of the next round
    int RECORD = -1;                                     // -1: no round is running
    while (WANTED){
        uint8_t F[LORA_FRAME_MAX];
        int RSSI = 0, N = RADIO->RECEIVE(F, sizeof(F), 200, &RSSI);
        if (N > 0) RECEIVED(S, F, N, RSSI);
        if (MS() < NEXT) continue;
        LORA_RECORDS_t R = {.LIMIT = LORA_FRAME_SIZE(S) - LORA_HEADER - LORA_TAG};
        ANSWER_t A;
        if (xQueueReceive(ANSWERS, &A, 0) == pdTRUE){    // answers go first
            uint8_t B[5]; size_t L = 0;
            LORA_PUT(B, &L, A.ID, 4); LORA_PUT(B, &L, A.STATUS, 1);
            LORA_ADD(&R, LORA_R_ANSWER, B, L);
        } else {
            if (RECORD < 0){
                if (MS() < ROUND) continue;
                ROUND = MS() + S->SEND_INTERVAL_S * 1000LL;
                RECORD = 0;
            }
            bool END = false;
            while (!END && ADD_RECORD(&R, RECORD, &END)) if (!END) RECORD++;
            if (END) RECORD = -1;
        }
        if (R.N) TRANSMIT(RADIO, S, &R, &NEXT);
    }
}

static void TASK(void *arg){
    (void)arg;
    for (;;){
        while (!WANTED){ STOPPED = true; vTaskDelay(pdMS_TO_TICKS(200)); }
        STOPPED = false;
        COMM_SETTINGS_t C; COMM_SETTINGS(&C);
        const LORA_RADIO_t *RADIO = LORA_RADIO(C.LORA_CONNECTION);
        esp_err_t r = RADIO->START(&C.LORA);
        if (r == ESP_OK){
            COMM_LINK_STATE(COMM_LORA, true, false, "SENDING, GATEWAY NOT HEARD YET");
            WORK(RADIO, &C.LORA);
            RADIO->STOP();
        } else
            COMM_LINK_STATE(COMM_LORA, false, true, START_TEXT(r));
        for (int i = 0; i < 150 && WANTED; i++) vTaskDelay(pdMS_TO_TICKS(200));                // 30 s until the next try
    }
}

static esp_err_t START(void){
    COMM_SETTINGS_t C; COMM_SETTINGS(&C);
    const char *BAD = LORA_RADIO(C.LORA_CONNECTION) == NULL ? "THIS BOARD HAS NO PINS FOR A LORA MODULE ON SPI"
                      : !C.LORA.KEY_SET                     ? "KEY MISSING"
                                                            : NULL;
    if (BAD){ COMM_LINK_STATE(COMM_LORA, false, false, BAD); return ESP_ERR_NOT_SUPPORTED; }
    if (!ANSWERS){
        if (READ_BLOB_TO_NVS("FCC_NET", "LORA_CNT", &SAVED, sizeof(SAVED)) != ESP_OK) memset(&SAVED, 0, sizeof(SAVED));
        TX = SAVED.TX_LIMIT;
        ANSWERS = xQueueCreate(8, sizeof(ANSWER_t));
    }
    if (!ANSWERS) return ESP_ERR_NO_MEM;
    WANTED = true;
    if (!TASK_HANDLE && xTaskCreate(TASK, "LORA", 6144, NULL, tskIDLE_PRIORITY + 3, &TASK_HANDLE) != pdPASS){ WANTED = false; return ESP_ERR_NO_MEM; }
    return ESP_OK;
}

static void STOP(void){
    WANTED = false;
    for (int i = 0; i < 100 && !STOPPED; i++) vTaskDelay(pdMS_TO_TICKS(100));
}

/* Only the answers to LoRa commands come this way. The live values are read directly, see ADD_RECORD. */
static bool SEND(const char *TOPIC, const char *DATA, int QOS, bool RETAIN){
    static const char *const STATUS[] = {"", "RECEIVED", "PROCESSING", "SUCCESS", "FAILED", "TIMEOUT"};
    (void)TOPIC; (void)QOS; (void)RETAIN;
    cJSON *J = cJSON_Parse(DATA);
    const cJSON *I = cJSON_GetObjectItem(J, "message_id"), *T = cJSON_GetObjectItem(J, "status");
    ANSWER_t A = {0};
    if (cJSON_IsString(I) && cJSON_IsString(T) && strncmp(I->valuestring, ID_TEXT, strlen(ID_TEXT)) == 0){
        A.ID = strtoul(I->valuestring + strlen(ID_TEXT), NULL, 10);
        for (int i = 1; i <= 5; i++) if (strcmp(T->valuestring, STATUS[i]) == 0) A.STATUS = i;
    }
    cJSON_Delete(J);
    return A.STATUS && ANSWERS && xQueueSend(ANSWERS, &A, 0) == pdTRUE;
}
const COMM_DRIVER_t COMM_DRIVER_LORA = {START, STOP, SEND, NULL, 4096};
