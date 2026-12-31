/*
 * CLOUD_ROUTER.c - see CLOUD_ROUTER.h
 */
#include "CLOUD_ROUTER.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "CLOUD_HTTP.h"
#include "CLOUD_SERVER.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_EVENT.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "FCC_NETWORK.h"
#include "GLOBAL_VARIABLE.h"
#include "HEAP_DEBUG.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "BOARD_CONFIG.h"

#define IDS         16
#define DATA_WAITING_MAX (2 * DEVICES_MAX)
static const char *TAG = "CLOUD";

typedef struct { char *TOPIC, *DATA; bool RETAINED; } MSG_t;
typedef enum { S_NONE, S_PROCESSING, S_SUCCESS, S_FAILED, S_TIMEOUT } STATE_t;
static const char *const STATE_NAMES[] = {"", "PROCESSING", "SUCCESS", "FAILED", "TIMEOUT"};
typedef struct { char ID[41]; uint8_t STATE; } SEEN_t;
static QueueHandle_t QUEUE;
static QueueHandle_t DATA_QUEUE;          // char *, measured values
static SEEN_t SEEN[IDS];                  // kept in flash, so a repeated command is not run again after a restart
static int SEEN_NEXT;
static uint32_t NOW(void){ return esp_timer_get_time() / 1000000; }

static const char *MAC(void){
    static char T[18];
    uint8_t M[6];
    if (!T[0] && esp_read_mac(M, ESP_MAC_WIFI_STA) == ESP_OK) snprintf(T, sizeof(T), "%02x:%02x:%02x:%02x:%02x:%02x", M[0], M[1], M[2], M[3], M[4], M[5]);
    return T;
}
static void BASE(char B[40]){ MQTT_SETTINGS_t S; MQTT_SETTINGS(&S); strlcpy(B, S.BASE_TOPIC, 40); }

/* CHANGE 2026-12-28: the price, probe and dispenser topics are gone, get-info and command are new.
 * REASON: this base has no fuel parts. */
bool CLOUD_TOPIC(int I, char *OUT, size_t N){
    char B[40];
    BASE(B);
    switch (I){
        case 0: snprintf(OUT, N, "%s/%s/get-info", B, MAC()); return true;
        case 1: snprintf(OUT, N, "%s/%s/command", B, MAC()); return true;
        case 2: snprintf(OUT, N, "topic/sbc-alive"); return true;                     // local server asks for the device information
        default: return false;
    }
}

void CLOUD_STATUS_MESSAGE(bool ONLINE, char TOPIC[80], char DATA[80]) {
    char B[40];
    BASE(B);
    snprintf(TOPIC, 80, "%s/%s/status", B, MAC());
    snprintf(DATA, 80, "{\"dcn_mac\":\"%s\",\"state\":\"%s\"}", MAC(), ONLINE ? "ONLINE" : "OFFLINE");
}

void CLOUD_MESSAGE(const char *TOPIC, const char *DATA, bool RETAINED){
    MSG_t M = {.TOPIC = strdup(TOPIC), .DATA = strdup(DATA), .RETAINED = RETAINED};
    if (QUEUE && M.TOPIC && M.DATA && xQueueSend(QUEUE, &M, 0) == pdTRUE) return;
    free(M.TOPIC); free(M.DATA);
    ACTIVITY_LOG("ERROR", "MQTT", "Command lost: too many at once");
}

/* ==================== answers ==================== */
void CLOUD_HEADER_ADD(cJSON *O) {
    cJSON_AddStringToObject(O, "dcn_mac", MAC());
    cJSON_AddNumberToObject(O, "time", (double)time(NULL));
    if (!CLOCK_VALID(time(NULL))) {
        cJSON_AddBoolToObject(O, "time_valid", false);
    }
}

cJSON *CLOUD_HEADER(void) {
    cJSON *O = cJSON_CreateObject();
    CLOUD_HEADER_ADD(O);
    return O;
}

static bool SEND(const char *TOPIC, const cJSON *O, int QOS, bool RETAIN){
    char *T = cJSON_PrintUnformatted(O);
    bool OK = T && COMM_PUBLISH(TOPIC, T, QOS, RETAIN);
    free(T);
    return OK;
}

/* EXTRA is deleted. */
static void ACK(const char *ID, const char *STATUS, const char *TEXT, cJSON *EXTRA){
    char B[40], T[100];
    BASE(B);
    int n = snprintf(T, sizeof(T), "%s/ack/", B);
    for (const char *P = ID; *P && n < (int)sizeof(T) - 1; P++) T[n++] = tolower((uint8_t)*P);
    T[n] = '\0';
    cJSON *O = CLOUD_HEADER();
    cJSON_AddStringToObject(O, "message_id", ID);
    cJSON_AddStringToObject(O, "status", STATUS);
    if (TEXT && TEXT[0]) cJSON_AddStringToObject(O, "message", TEXT);
    for (cJSON *C = EXTRA ? EXTRA->child : NULL, *NEXT; C; C = NEXT){ NEXT = C->next; cJSON_DetachItemViaPointer(EXTRA, C); cJSON_AddItemToObject(O, C->string, C); }
    cJSON_Delete(EXTRA);
    bool OK = SEND(T, O, 1, false);
    if (!OK && cJSON_GetObjectItem(O, "live")){ cJSON_DeleteItemFromObject(O, "live"); OK = SEND(T, O, 1, false); }      // GSM: 1500 bytes at most
    if (!OK) ESP_LOGW(TAG, "answer %s %s not sent", ID, STATUS);
    cJSON_Delete(O);
}

static SEEN_t *SEEN_FIND(const char *ID){ for (int i = 0; i < IDS; i++) if (SEEN[i].ID[0] && strcmp(SEEN[i].ID, ID) == 0) return &SEEN[i]; return NULL; }
static void SEEN_SET(const char *ID, STATE_t STATE){
    SEEN_t *X = SEEN_FIND(ID);
    if (!X){ X = &SEEN[SEEN_NEXT]; SEEN_NEXT = (SEEN_NEXT + 1) % IDS; }
    strlcpy(X->ID, ID, sizeof(X->ID)); X->STATE = STATE;
    if (STATE != S_PROCESSING) STORE_BLOB_TO_NVS("FCC_NET", "MQTT_IDS", SEEN, sizeof(SEEN));
}

static void FINISH(const char *ID, STATE_t STATE, const char *WHAT, const char *TEXT, cJSON *EXTRA){
    SEEN_SET(ID, STATE);
    ACTIVITY_LOGF(STATE == S_SUCCESS ? "CONFIG_CHANGE" : "ERROR", "MQTT", "%s %s: %s %s", ID, WHAT, STATE_NAMES[STATE], TEXT);
    ACK(ID, STATE_NAMES[STATE], TEXT, EXTRA);
}

/* ==================== incoming ==================== */
static void HANDLE(const MSG_t *M){
    char B[40], T[128], *PART[8] = {0}, *SAVE;
    int N = 0;
    if (strcmp(M->TOPIC, "topic/sbc-alive") == 0){ if (main_event_handle) esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, 0); return; }
    BASE(B);
    size_t L = strlen(B);
    if (strncmp(M->TOPIC, B, L) != 0 || M->TOPIC[L] != '/') return;
    strlcpy(T, M->TOPIC + L + 1, sizeof(T));
    for (char *P = strtok_r(T, "/", &SAVE); P && N < 8; P = strtok_r(NULL, "/", &SAVE)) PART[N++] = P;
    if (M->RETAINED){ ACTIVITY_LOGF("ERROR", "MQTT", "Stored (retained) command ignored: %s", M->TOPIC); return; }
    cJSON *IN = cJSON_Parse(M->DATA);
    const cJSON *I = cJSON_GetObjectItem(IN, "message_id");
    const char *ID = cJSON_IsString(I) ? I->valuestring : "";
    bool OK = ID[0] && strlen(ID) <= 40;
    for (const char *P = ID; *P; P++) if (!isalnum((uint8_t)*P) && !strchr("_-.:", *P)) OK = false;
    if (!OK){ ACTIVITY_LOGF("ERROR", "MQTT", "Command without valid message_id: %s", M->TOPIC); cJSON_Delete(IN); return; }
    const char *CMD = N ? PART[N - 1] : "";
    bool MINE = N == 2 && strcasecmp(PART[0], MAC()) == 0;
    if (MINE && strcmp(CMD, "get-info") == 0){
        cJSON *X = cJSON_CreateObject();
        cJSON_AddItemToObject(X, "live", CLOUD_LIVE());
        ACK(ID, "SUCCESS", "", X);
    } else if (MINE && strcmp(CMD, "command") == 0){
        const SEEN_t *OLD = SEEN_FIND(ID);
        if (OLD && OLD->STATE != S_NONE && OLD->STATE != S_TIMEOUT) ACK(ID, STATE_NAMES[OLD->STATE], "ALREADY RECEIVED", NULL);        // delivered twice: not run again
        else {
            ACK(ID, "RECEIVED", "", NULL);
            FINISH(ID, S_FAILED, "command", "COMMAND NOT KNOWN", NULL);     // the commands of the devices are added in step 10
        }
    }
    cJSON_Delete(IN);
}

/* ==================== live data ==================== */
cJSON *CLOUD_LIVE(void){
    cJSON *O = CLOUD_HEADER();
    char *T = LIVE_DATA_CONVERT_JSON() == ESP_OK ? LIVE_DATA_Copy() : NULL; // the text the web page gets too
    cJSON *L = T ? cJSON_Parse(T) : NULL;
    free(T);
    for (cJSON *C = L ? L->child : NULL, *NEXT; C; C = NEXT){ NEXT = C->next; cJSON_DetachItemViaPointer(L, C); cJSON_AddItemToObject(O, C->string, C); }
    cJSON_Delete(L);
    return O;
}

bool CLOUD_KEEP(STORE_LIST_t LIST, const char *JSON) {
    static const char MARK[] = ",\"stored\":true}";
    size_t N = strlen(JSON);
    char *T = N > 1 ? MEMORY_GET(N + sizeof(MARK)) : NULL;
    if (T == NULL) {
        return false;
    }
    memcpy(T, JSON, N - 1); // without the last }
    memcpy(T + N - 1, MARK, sizeof(MARK));
    bool OK = STORE_PUT(LIST, T);
    free(T);
    return OK;
}

/* CHANGE 2026-12-28: with STORE_AND_SEND a message counts as sent only when the broker has confirmed it. Else it
 * goes to the SD card. QOS and RETAIN are the settings.
 * REASON: nothing may get lost between the loss of the network and the moment it is noticed. */
static void SEND_OR_KEEP(const char *TOPIC, const char *T, const MQTT_SETTINGS_t *S, bool KEEP) {
    uint8_t LINK = COMM_ACTIVE();
    bool OK = LINK != 0 && LINK != COMM_LORA && // COMM_LORA.c sends the live values itself, as short records
              (KEEP ? COMM_PUBLISH_SURE(TOPIC, T, S->RETAIN) : COMM_PUBLISH(TOPIC, T, S->QOS, S->RETAIN));
    if (!OK && KEEP) {
        OK = CLOUD_KEEP(STORE_MQTT, T);
    }
    if (!OK && LINK != COMM_LORA) {
        ESP_LOGW(TAG, "data not sent");
    }
}

static void LIVE_SEND(const char *TOPIC, const MQTT_SETTINGS_t *S, bool KEEP) {
    cJSON *O = CLOUD_LIVE();
    char *T = cJSON_PrintUnformatted(O);
    cJSON_Delete(O);
    if (T == NULL) {
        ESP_LOGE(TAG, "no memory for the live data");
        return;
    }
    SEND_OR_KEEP(TOPIC, T, S, KEEP);
    free(T);
}

/* Messages of DATA_LOG.c that wait for this task. */
static void DATA_SEND(const char *TOPIC, const MQTT_SETTINGS_t *S, bool KEEP) {
    char *T;
    while (DATA_QUEUE != NULL && xQueueReceive(DATA_QUEUE, &T, 0) == pdTRUE) {
        if (S->ENABLED) {
            SEND_OR_KEEP(TOPIC, T, S, KEEP);
        }
        free(T);
    }
}

void CLOUD_DATA(const char *JSON) {
    char *T = DATA_QUEUE != NULL ? strdup(JSON) : NULL;
    if (T == NULL || xQueueSend(DATA_QUEUE, &T, 0) != pdTRUE) {
        ESP_LOGW(TAG, "measured values not sent, too many at once");
        free(T);
    }
}

/* The oldest message of the SD card. false: nothing was sent. */
static bool STORED_SEND(const char *LIVE_TOPIC, const char *DATA_TOPIC) {
    uint8_t LINK = COMM_ACTIVE();
    char *T = LINK != 0 && LINK != COMM_LORA ? STORE_FIRST(STORE_MQTT) : NULL;
    const char *TOPIC = T != NULL && strncmp(T, "{\"group\":", 9) == 0 ? DATA_TOPIC : LIVE_TOPIC;
    bool OK = T != NULL && COMM_PUBLISH_SURE(TOPIC, T, false);
    if (OK) {
        STORE_NEXT(STORE_MQTT);
    }
    free(T);
    return OK;
}

/* Live data and stored data. A task of its own, because it waits for the broker. */
static void DATA_TASK(void *arg) {
    MQTT_SETTINGS_t *S = arg;
    uint32_t LAST = 0;
    uint8_t LAST_LINK = 0;
    char B[40], T[128], DATA[128];
    for (;;) {
        COMMUNICATION_SET_t C;
        SETTINGS_GET(SET_COMMUNICATION, &C);
        MQTT_SETTINGS(S);
        BASE(B);
        snprintf(T, sizeof(T), "%s/%s/live_info", B, MAC());
        snprintf(DATA, sizeof(DATA), "%s/%s/data", B, MAC());
        uint8_t LINK = COMM_ACTIVE();
        bool KEEP = C.STORE_AND_SEND && S->ENABLED;
        uint32_t EVERY = S->PUBLISH_INTERVAL_S;
        if (LINK == COMM_GSM && EVERY < 60) {
            EVERY = 60; // mobile data costs money
        }
        /* After a change of the way the server gets the present values at once. */
        bool DUE = (LINK != 0 || KEEP) && (NOW() - LAST >= EVERY || (LINK != 0 && LINK != LAST_LINK));
        LAST_LINK = LINK;
        if (DUE) {
            LAST = NOW();
            LIVE_SEND(T, S, KEEP);
        }
        DATA_SEND(DATA, S, KEEP);
        memset(S->SECRET, 0, sizeof(S->SECRET));
        if (!STORED_SEND(T, DATA)) {
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
}

static void TASK(void *arg) {
    (void)arg;
    for (;;) {
        MSG_t M;
        if (xQueueReceive(QUEUE, &M, pdMS_TO_TICKS(1000)) == pdTRUE) {
            HANDLE(&M);
            free(M.TOPIC);
            free(M.DATA);
        }
    }
}

esp_err_t CLOUD_START(void){
    if (QUEUE) return ESP_OK;
    if (READ_BLOB_TO_NVS("FCC_NET", "MQTT_IDS", SEEN, sizeof(SEEN)) != ESP_OK) memset(SEEN, 0, sizeof(SEEN));
    for (int i = 0; i < IDS; i++){ SEEN[i].ID[40] = '\0'; if (SEEN[i].STATE > S_TIMEOUT || SEEN[i].STATE == S_PROCESSING) SEEN[i].STATE = S_TIMEOUT; }
    QUEUE = xQueueCreate(10, sizeof(MSG_t));
    if (!QUEUE || xTaskCreatePinnedToCore(TASK, "CLOUD", 8192, NULL, tskIDLE_PRIORITY + 3, NULL, 0) != pdPASS) return ESP_ERR_NO_MEM;
    MQTT_SETTINGS_t *S = MEMORY_GET(sizeof(*S));
    DATA_QUEUE = xQueueCreate(DATA_WAITING_MAX, sizeof(char *));
    if (S == NULL || DATA_QUEUE == NULL ||
        xTaskCreatePinnedToCore(DATA_TASK, "CLOUD_DATA", 8192, S, tskIDLE_PRIORITY + 2, NULL, 0) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t r = COMM_START();
    esp_err_t h = CLOUD_HTTP_START();
    esp_err_t c = CLOUD_SERVER_START();
    return r != ESP_OK ? r : h != ESP_OK ? h : c;
}
