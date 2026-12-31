/*
 * COMM_LORA.c - see COMM_LORA.h
 *
 * Sends the state of pumps, nozzles and tanks every SEND_INTERVAL_S and takes price commands from the gateway.
 * After each frame the device is silent for 99 times its duration, so it uses the frequency 1 % of the time.
 */
#include "COMM_LORA.h"

#include <math.h>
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
#include "CLOUD_ROUTER.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DISPENSER_FCC.h"
#include "FCC_SYSTEM.h"
#include "FCC_TANK_MANAGER.h"
#include "LORA_PAYLOAD.h"

#define SILENCE 100                                      // 1 % of the time
#define ID_TEXT "LORA-"                                  // message_id of a command that came over LoRa
static const char *TAG = "LORA";
const char *const LORA_RANGE_NAMES[LORA_RANGES] = {"NEAR", "MEDIUM", "FAR", "CUSTOM"};
const LORA_SETTINGS_t LORA_STANDARD = {.RANGE = LORA_MEDIUM, .SPREADING_FACTOR = 9, .CODING_RATE = 5, .BANDWIDTH_KHZ = 125, .POWER_DBM = 14, .NETWORK_ID = 1, .DEVICE_ID = 1, .GATEWAY_ID = 1000, .SEND_INTERVAL_S = 300, .FREQUENCY_KHZ = 865403};

__attribute__((weak)) const LORA_RADIO_t *LORA_RADIO(void){ return NULL; }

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
static uint32_t U(double V, double SCALE, uint32_t MAX_V){ V *= SCALE; return !(V > 0) ? 0 : V > MAX_V ? MAX_V : (uint32_t)lround(V); }

static bool ADD_DEVICE(LORA_RECORDS_t *R){
    uint8_t B[16]; size_t N = 0;
    int TANKS = 0;
    FCC_TANK_VIEW_t *V = malloc(sizeof(*V));
    while (V && FCC_HAS_ATG() && FCC_TANK_VIEW(TANKS, V)) TANKS++;
    free(V);
    LORA_PUT(B, &N, DISPENSER_1.DISPENSER_SERIAL_NUMBER, 4); LORA_PUT(B, &N, time(NULL), 4);
    LORA_PUT(B, &N, FCC_HAS_DISPENSER() ? DISPENSER_1.DISPLAY_COUNT : 0, 1); LORA_PUT(B, &N, TANKS, 1);
    return LORA_ADD(R, LORA_R_DEVICE, B, N);
}

static bool ADD_PUMP(LORA_RECORDS_t *R, const DISPLAY_INFO *D){
    uint8_t B[8]; size_t N = 0;
    LORA_PUT(B, &N, D->DISPLAY_POS_ID, 1); LORA_PUT(B, &N, (D->SIDE[0] == 'B' ? 2 : 0) + (D->SIDE[1] == '2'), 1);
    LORA_PUT(B, &N, D->DU_TRANSACTION_STATUS, 1); LORA_PUT(B, &N, D->DISPLAY_SERIAL_NUMBER, 4);
    return LORA_ADD(R, LORA_R_PUMP, B, N);
}

static bool ADD_NOZZLE(LORA_RECORDS_t *R, const DISPLAY_INFO *D, const NOZZLE *X){
    uint8_t B[24]; size_t N = 0;
    LORA_PUT(B, &N, D->DISPLAY_POS_ID, 1); LORA_PUT(B, &N, X->NOZZLE_POS_ID, 1); LORA_PUT(B, &N, X->NOZZLE_TANK_PRODUCT_ID > 0 ? X->NOZZLE_TANK_PRODUCT_ID : 0, 1);
    LORA_PUT(B, &N, X->NOZZLE_OLD_PRODUCT_RATE, 4); LORA_PUT(B, &N, X->NOZZLE_PRODUCT_DENSITY_OLD, 2);
    LORA_PUT(B, &N, X->NOZZLE_VOL_TOTAL_LTR, 4); LORA_PUT(B, &N, X->NOZZLE_VOL_TOTAL_ML, 2); LORA_PUT(B, &N, X->NOZZLE_AMT_TOT_RS, 4); LORA_PUT(B, &N, X->NOZZLE_AMT_TOT_PS, 2);
    return LORA_ADD(R, LORA_R_NOZZLE, B, N);
}

static bool ADD_TANK(LORA_RECORDS_t *R, const FCC_TANK_VIEW_t *V){
    const FCC_TANK_LIVE *L = &V->LIVE;
    uint8_t B[28]; size_t N = 0;
    double T = L->TEMPERATURE_VALID && fabs(L->TEMPERATURE_C) < 1000 ? L->TEMPERATURE_C : 0;
    LORA_PUT(B, &N, V->TANK_ID, 1); LORA_PUT(B, &N, V->PRODUCT_ID, 1);
    LORA_PUT(B, &N, V->COMM_OK | L->PRODUCT_VALID << 1 | L->NET_VALID << 2 | L->TEMPERATURE_VALID << 3, 1);
    LORA_PUT(B, &N, U(L->PRODUCT_LEVEL_MM, 10, UINT32_MAX), 4); LORA_PUT(B, &N, U(L->WATER_LEVEL_MM, 10, UINT16_MAX), 2); LORA_PUT(B, &N, (uint16_t)(int16_t)lround(T * 10), 2);
    LORA_PUT(B, &N, U(L->NET_FUEL_L, 10, UINT32_MAX), 4); LORA_PUT(B, &N, U(L->FUEL_PERCENT, 100, UINT16_MAX), 2); LORA_PUT(B, &N, V->ALARM.ACTIVE, 4);
    return LORA_ADD(R, LORA_R_TANK, B, N);
}

/* Record number I of a round: device, then each pump with its nozzles, then the tanks. False: it does not fit. *END: there are no more. */
static bool ADD_RECORD(LORA_RECORDS_t *R, int I, bool *END){
    if (I == 0) return ADD_DEVICE(R);
    I--;
    for (int d = 0; FCC_HAS_DISPENSER() && d < DISPENSER_1.DISPLAY_COUNT && d < 4; d++){
        const DISPLAY_INFO *D = &DISPENSER_1.DISPLAY_NO[d];
        int NOZZLES = D->TOTAL_ACTIVE_NOZZLE > 4 ? 4 : D->TOTAL_ACTIVE_NOZZLE;
        if (I == 0) return ADD_PUMP(R, D);
        if (I <= NOZZLES) return ADD_NOZZLE(R, D, &D->NOZZLE_N[I - 1]);
        I -= 1 + NOZZLES;
    }
    FCC_TANK_VIEW_t *V = malloc(sizeof(*V));
    bool OK = true;
    if (V && FCC_HAS_ATG() && FCC_TANK_VIEW(I, V)) OK = ADD_TANK(R, V); else *END = true;
    free(V);
    return OK;
}

/* ==================== the link ==================== */
typedef struct { uint32_t ID; uint8_t STATUS; } ANSWER_t;
static QueueHandle_t ANSWERS;
static volatile bool WANTED, STOPPED = true;
static TaskHandle_t TASK_HANDLE;
static int64_t MS(void){ return esp_timer_get_time() / 1000; }

/* Topics and message as they come from MQTT, so every rule for prices is the same. */
static void PRICE_COMMAND(const uint8_t *D, uint8_t N){
    char CODE[25], MINE[100], TOPIC[170], DATA[90], PUMP[8] = "all", NOZZLE[8] = "all";
    if (N < 11 || N - 10 >= (int)sizeof(CODE)) return;
    memcpy(CODE, D + 10, N - 10); CODE[N - 10] = '\0';
    if (strpbrk(CODE, "/+#\"\\") || !CLOUD_TOPIC(1, MINE, sizeof(MINE))) return;
    char *E = strstr(MINE, "/dcn_all/");                 // BASE/mac/dcn_all/+/set-price
    if (!E) return;
    *E = '\0';
    if (D[4]) snprintf(PUMP, sizeof(PUMP), "%u", D[4]);
    if (D[5]) snprintf(NOZZLE, sizeof(NOZZLE), "%u", D[5]);
    uint32_t PRICE = LORA_GET(D + 6, 4);
    snprintf(TOPIC, sizeof(TOPIC), "%s/%lu/%s/%s/%s/set-price", MINE, (unsigned long)DISPENSER_1.DISPENSER_SERIAL_NUMBER, PUMP, NOZZLE, CODE);
    snprintf(DATA, sizeof(DATA), "{\"message_id\":\"" ID_TEXT "%lu\",\"price\":\"%lu.%02lu\"}", (unsigned long)LORA_GET(D, 4), (unsigned long)(PRICE / 100), (unsigned long)(PRICE % 100));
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
    while (LORA_NEXT(B, L, &AT, &TYPE, &D, &LEN)) if (TYPE == LORA_R_SET_PRICE) PRICE_COMMAND(D, LEN);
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
        const LORA_RADIO_t *RADIO = LORA_RADIO();
        esp_err_t r = RADIO->START(&C.LORA);
        if (r == ESP_OK){
            COMM_LINK_STATE(COMM_LORA, true, false, "SENDING, GATEWAY NOT HEARD YET");
            WORK(RADIO, &C.LORA);
            RADIO->STOP();
        } else COMM_LINK_STATE(COMM_LORA, false, true, "MODULE GIVES NO ANSWER");
        for (int i = 0; i < 150 && WANTED; i++) vTaskDelay(pdMS_TO_TICKS(200));                // 30 s until the next try
    }
}

static esp_err_t START(void){
    COMM_SETTINGS_t C; COMM_SETTINGS(&C);
    const char *BAD = !LORA_RADIO() ? "MODULE NOT ADDED YET" : !C.LORA.KEY_SET ? "KEY MISSING" : NULL;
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
const COMM_DRIVER_t COMM_DRIVER_LORA = {START, STOP, SEND, 4096};
