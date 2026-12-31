/*
 * CLOUD_SERVER.c - see CLOUD_SERVER.h
 *
 * The task of CLOUD_HTTP.c does the times, the tries and the stored data. Here are the form of the messages, the way
 * over MQTTS, and the requests of the server. LINK and WEB belong to the sender task, a test makes a connection of its
 * own. Over MQTTS the MQTT task runs the requests, over HTTPS the sender task.
 */
#include "CLOUD_SERVER.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <esp_rom_crc.h>
#include <esp_timer.h>
#include "cJSON.h"
#include "mqtt_client.h"
#include "BOARD_CONFIG.h"
#include "CLOUD_REMOTE.h"
#include "DCN_API.h"
#include "HEAP_DEBUG.h"
#include "MQTT.h"

#define TAG "CLOUD_SERVER"

#define DONE_IDS 8
#define TRY_AGAIN_FIRST_S 5 // doubles after each failed try
#define TRY_AGAIN_LONGEST_S 300
#define REQUEST_MAX (40 * 1024) // the largest body of the web API with its frame
#if BOARD_HAS_PSRAM
#define OUTBOX_MAX (160 * 1024)
#else
#define OUTBOX_MAX (32 * 1024)
#endif
#define ROUNDS_MAX 8 // HTTPS: so often the server may give more requests before the measured values go on

typedef struct {
    esp_mqtt_client_handle_t CLIENT;
    char *CA;
    uint32_t CRC;             // of the settings it was opened with
    SemaphoreHandle_t NEWS;   // given at each event below
    volatile bool CONNECTED;
    volatile bool FAILED;
    volatile int DONE[DONE_IDS]; // numbers of the last messages that the server has confirmed
    int DONE_NEXT;
    char WHY[80];
    bool TEST;                // only the test message, no state and no requests
    char TOPIC[124];          // BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID
    char HEAD[128];           // "client":"...","node":"...", for the messages of the MQTT task
    char REMOTE_USER[16];
    struct {
        char *DATA; // a long request comes in pieces. MQTT task only
        int GOT, TOTAL;
    } IN;
} LINK_t;

/* ==================== messages ==================== */
/* {"type":"TYPE","client":"...","node":"...",BODY}. BODY is text with or without { }. "device/3" is the type device.
 * The caller frees it. */
static char *MESSAGE(const char *TYPE, const char *HEAD, const char *BODY) {
    size_t LENGTH = strlen(BODY);
    if (LENGTH > 1 && BODY[0] == '{') {
        BODY++;
        LENGTH -= 2;
    }
    size_t N = LENGTH + strlen(HEAD) + 40;
    char *T = MEMORY_GET(N);
    if (T != NULL) {
        snprintf(T, N, "{\"type\":\"%.*s\",%s%s%.*s}", (int)strcspn(TYPE, "/"), TYPE, HEAD, LENGTH > 0 ? "," : "", (int)LENGTH, BODY);
    }
    return T;
}

static void HEAD_MAKE(const HTTP_SETTINGS_t *S, char *OUT, size_t N) {
    snprintf(OUT, N, "\"client\":\"%s\",\"node\":\"%s\"", S->CLIENT_ID, S->DEVICE_ID); // RULE_HOST: no quotes in them
}

/* CLOUD_ROUTER.h: a message with measured values begins with the group */
static const char *TYPE_OF(const char *DATA) {
    return strncmp(DATA, "{\"group\":", 9) == 0 ? "data" : "live";
}

/* ==================== MQTTS ==================== */
static void SAY(LINK_t *L, esp_mqtt_client_handle_t CLIENT, const char *TYPE, const char *BODY, bool RETAIN) {
    char TOPIC[140];
    char *T = MESSAGE(TYPE, L->HEAD, BODY);
    snprintf(TOPIC, sizeof(TOPIC), "%s/%s", L->TOPIC, TYPE);
    if (T == NULL || esp_mqtt_client_publish(CLIENT, TOPIC, T, 0, 1, RETAIN) < 0) {
        ESP_LOGE(TAG, "%s not sent", TYPE);
    }
    free(T);
}

static void REQUEST_RUN(LINK_t *L, esp_mqtt_client_handle_t CLIENT, const char *TEXT) {
    cJSON *R = cJSON_Parse(TEXT);
    char *A = CLOUD_REMOTE_RUN(R, L->REMOTE_USER);
    if (A != NULL) {
        SAY(L, CLIENT, "answer", A, false);
    }
    free(A);
    cJSON_Delete(R);
}

static void IN_FORGET(LINK_t *L) {
    if (L->IN.DATA != NULL) {
        memset(L->IN.DATA, 0, L->IN.TOTAL); // it may hold a password
    }
    free(L->IN.DATA);
    L->IN.DATA = NULL;
}

/* Only one topic is subscribed, so every message is a request. */
static void ON_DATA(LINK_t *L, const esp_mqtt_event_t *E) {
    if (E->current_data_offset == 0) {
        IN_FORGET(L);
        if (E->retain || E->total_data_len <= 0 || E->total_data_len > REQUEST_MAX) {
            ESP_LOGE(TAG, "request ignored: %s, %d bytes", E->retain ? "it is a stored (retained) one" : "wrong length",
                     E->total_data_len);
            return;
        }
        L->IN.TOTAL = E->total_data_len;
        L->IN.GOT = 0;
        L->IN.DATA = MEMORY_GET(L->IN.TOTAL + 1);
    }
    if (L->IN.DATA == NULL) {
        return;
    }
    if (E->current_data_offset != L->IN.GOT || L->IN.GOT + E->data_len > L->IN.TOTAL) {
        IN_FORGET(L);
        return;
    }
    memcpy(L->IN.DATA + L->IN.GOT, E->data, E->data_len);
    L->IN.GOT += E->data_len;
    if (L->IN.GOT == L->IN.TOTAL) {
        REQUEST_RUN(L, E->client, L->IN.DATA);
        IN_FORGET(L);
    }
}

static void ON_CONNECTED(LINK_t *L, const esp_mqtt_event_t *E) {
    char TOPIC[140];
    if (!L->TEST) {
        snprintf(TOPIC, sizeof(TOPIC), "%s/request", L->TOPIC);
        if (esp_mqtt_client_subscribe_single(E->client, TOPIC, 1) < 0) {
            ESP_LOGE(TAG, "not subscribed: %s", TOPIC);
        }
        SAY(L, E->client, "status", "\"state\":\"ONLINE\"", true);
    }
    L->CONNECTED = true;
}

static void EVENT(void *ARG, esp_event_base_t BASE, int32_t ID, void *DATA) {
    LINK_t *L = ARG;
    const esp_mqtt_event_t *E = DATA;
    (void)BASE;
    switch ((esp_mqtt_event_id_t)ID) {
    case MQTT_EVENT_CONNECTED:
        ON_CONNECTED(L, E);
        break;
    case MQTT_EVENT_PUBLISHED:
        L->DONE[L->DONE_NEXT] = E->msg_id;
        L->DONE_NEXT = (L->DONE_NEXT + 1) % DONE_IDS;
        break;
    case MQTT_EVENT_DATA:
        ON_DATA(L, E);
        return;
    case MQTT_EVENT_ERROR:
        MQTT_ERROR_TEXT(E->error_handle, L->WHY, sizeof(L->WHY));
        return; // MQTT_EVENT_DISCONNECTED follows
    case MQTT_EVENT_DISCONNECTED:
        L->FAILED = true;
        break;
    default:
        return;
    }
    xSemaphoreGive(L->NEWS);
}

static void CLOSE(LINK_t *L) {
    if (L->CLIENT != NULL) {
        if (L->CONNECTED && !L->FAILED && !L->TEST) { // the server sends the last will only when the connection is lost
            SAY(L, L->CLIENT, "status", "\"state\":\"OFFLINE\"", true);
        }
        esp_mqtt_client_stop(L->CLIENT);
        esp_mqtt_client_destroy(L->CLIENT); // after this no event uses L
        ESP_LOGI(TAG, "MQTTS connection closed");
    }
    if (L->NEWS != NULL) {
        vSemaphoreDelete(L->NEWS);
    }
    IN_FORGET(L);
    free(L->CA);
    memset(L, 0, sizeof(*L));
}

/* CHANGE 2026-12-30: the topics have the customer and the node, the server knows whether the node is there, and it can
 * send requests.
 * REASON: Czarai: many nodes on one server, each user sees the nodes of one customer and handles them from there. */
static bool OPEN(LINK_t *L, const HTTP_SETTINGS_t *S, uint32_t CRC) {
    char WILL_TOPIC[140];
    char CLIENT_ID[46];
    snprintf(CLIENT_ID, sizeof(CLIENT_ID), "%s%s", S->DEVICE_ID, L->TEST ? "-test" : ""); // else the running one ends
    L->CRC = CRC;
    memset((void *)L->DONE, 0xFF, sizeof(L->DONE));
    HEAD_MAKE(S, L->HEAD, sizeof(L->HEAD));
    snprintf(L->TOPIC, sizeof(L->TOPIC), "%s/%s/%s", S->BASE_TOPIC, S->CLIENT_ID, S->DEVICE_ID);
    snprintf(WILL_TOPIC, sizeof(WILL_TOPIC), "%s/status", L->TOPIC);
    strlcpy(L->REMOTE_USER, S->REMOTE_USER, sizeof(L->REMOTE_USER));
    char *WILL = MESSAGE("status", L->HEAD, "\"state\":\"OFFLINE\"");
    L->CA = FCC_CERT_LOAD(CERT_CLOUD_CA);
    L->NEWS = xSemaphoreCreateBinary();
    strlcpy(L->WHY, "NO ANSWER FROM THE SERVER", sizeof(L->WHY));
    esp_mqtt_client_config_t C = {
        .broker.address = {.hostname = S->SERVER_URL, .port = S->PORT, .transport = MQTT_TRANSPORT_OVER_SSL},
        .broker.verification = {.certificate = L->CA,
                                .crt_bundle_attach = L->CA == NULL ? esp_crt_bundle_attach : NULL,
                                .skip_cert_common_name_check = !S->VERIFY_SERVER},
        .credentials = {.client_id = CLIENT_ID,
                        .username = S->USER_NAME[0] != '\0' ? S->USER_NAME : NULL,
                        .authentication.password = S->SECRET[0] != '\0' ? S->SECRET : NULL},
        .session.keepalive = S->KEEP_ALIVE_S,
        .network = {.disable_auto_reconnect = true, .timeout_ms = S->TIMEOUT_MS},
        .outbox.limit = OUTBOX_MAX,
    };
    if (!L->TEST) {
        C.session.last_will = (struct last_will_t){.topic = WILL_TOPIC, .msg = WILL, .qos = 1, .retain = true};
    }
    L->CLIENT = L->NEWS != NULL && WILL != NULL ? esp_mqtt_client_init(&C) : NULL; // copies the texts
    free(WILL);
    if (L->CLIENT == NULL || esp_mqtt_client_register_event(L->CLIENT, ESP_EVENT_ANY_ID, EVENT, L) != ESP_OK ||
        esp_mqtt_client_start(L->CLIENT) != ESP_OK) {
        strlcpy(L->WHY, "NOT ENOUGH MEMORY", sizeof(L->WHY));
        return false;
    }
    TickType_t START = xTaskGetTickCount();
    TickType_t LONGEST = pdMS_TO_TICKS(S->TIMEOUT_MS);
    while (!L->CONNECTED && !L->FAILED && xTaskGetTickCount() - START < LONGEST) {
        xSemaphoreTake(L->NEWS, pdMS_TO_TICKS(500));
    }
    return L->CONNECTED && !L->FAILED;
}

static bool IS_DONE(const LINK_t *L, int ID) {
    for (int i = 0; i < DONE_IDS; i++) {
        if (L->DONE[i] == ID) {
            return true;
        }
    }
    return false;
}

/* Closes a connection that is lost or has old settings, and opens a new one. */
static bool READY(LINK_t *L, const HTTP_SETTINGS_t *S) {
    uint32_t CRC = esp_rom_crc32_le(0, (const uint8_t *)S, sizeof(*S));
    bool TEST = L->TEST;
    if (L->CLIENT != NULL && (L->FAILED || L->CRC != CRC)) {
        CLOSE(L);
        L->TEST = TEST;
    }
    return L->CLIENT != NULL || OPEN(L, S, CRC);
}

/* NULL when the server has confirmed the message. After an error the connection is closed, the next try opens it. */
static const char *PUBLISH(LINK_t *L, const HTTP_SETTINGS_t *S, const char *TYPE, const char *BODY, char *WHY, size_t N) {
    char TOPIC[140];
    bool OK = READY(L, S);
    if (OK) {
        char *T = MESSAGE(TYPE, L->HEAD, BODY);
        snprintf(TOPIC, sizeof(TOPIC), "%s/%s", L->TOPIC, TYPE);
        strlcpy(L->WHY, T != NULL ? "THE SERVER DID NOT CONFIRM THE DATA" : "NOT ENOUGH MEMORY", sizeof(L->WHY));
        bool RETAIN = strcmp(TYPE, "node") == 0 || strncmp(TYPE, "device/", 7) == 0; // a new server gets them at once
        int ID = T != NULL ? esp_mqtt_client_publish(L->CLIENT, TOPIC, T, 0, 1, RETAIN) : -1;
        free(T);
        TickType_t START = xTaskGetTickCount();
        TickType_t LONGEST = pdMS_TO_TICKS(S->TIMEOUT_MS);
        while (ID >= 0 && !IS_DONE(L, ID) && !L->FAILED && xTaskGetTickCount() - START < LONGEST) {
            xSemaphoreTake(L->NEWS, pdMS_TO_TICKS(500));
        }
        OK = ID >= 0 && IS_DONE(L, ID);
    }
    if (!OK) {
        strlcpy(WHY, L->WHY, N);
        CLOSE(L);
    }
    return OK ? NULL : WHY;
}

/* ==================== HTTPS ==================== */
static LINK_t LINK;     // of the sender task, like the next ones
static HTTP_LINK_t WEB = {.WANTED = true};
static int64_t WEB_USED_US;

static const char *POST(const HTTP_SETTINGS_t *S, const char *TYPE, const char *BODY, char *WHY, size_t N) {
    char HEAD[128];
    HEAD_MAKE(S, HEAD, sizeof(HEAD));
    char *T = MESSAGE(TYPE, HEAD, BODY);
    if (T == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    const char *BAD = HTTP_SEND_ON(&WEB, S, T, WHY, N);
    WEB_USED_US = esp_timer_get_time();
    free(T);
    return BAD;
}

/* The answer of the server to a message can have "requests":[...]. Each one gets a message "answer", then "poll" asks
 * for more. The answers of the server to "answer" are not read. */
static const char *REQUESTS(const HTTP_SETTINGS_t *S, char *WHY, size_t N) {
    const char *BAD = NULL;
    for (int i = 0; BAD == NULL && i < ROUNDS_MAX && WEB.ANSWER != NULL && !WEB.TOO_LONG; i++) {
        cJSON *IN = cJSON_Parse(WEB.ANSWER);
        const cJSON *LIST = cJSON_GetObjectItemCaseSensitive(IN, "requests");
        const cJSON *R;
        int COUNT = cJSON_IsArray(LIST) ? cJSON_GetArraySize(LIST) : 0;
        cJSON_ArrayForEach(R, LIST) {
            char *A = BAD == NULL ? CLOUD_REMOTE_RUN(R, S->REMOTE_USER) : NULL;
            BAD = A != NULL ? POST(S, "answer", A, WHY, N) : BAD;
            free(A);
        }
        cJSON_Delete(IN);
        if (COUNT == 0) {
            break;
        }
        BAD = BAD == NULL ? POST(S, "poll", "", WHY, N) : BAD;
    }
    return BAD;
}

static const char *DELIVER(const HTTP_SETTINGS_t *S, const char *TYPE, const char *BODY, char *WHY, size_t N) {
    if (S->MQTTS) {
        HTTP_CLOSE(&WEB);
        return PUBLISH(&LINK, S, TYPE, BODY, WHY, N);
    }
    CLOSE(&LINK);
    const char *BAD = POST(S, TYPE, BODY, WHY, N);
    if (BAD == NULL) {
        char REQUEST_WHY[80]; // the message itself has arrived
        const char *REQUEST_BAD = REQUESTS(S, REQUEST_WHY, sizeof(REQUEST_WHY));
        if (REQUEST_BAD != NULL) {
            ESP_LOGE(TAG, "answers not sent: %s", REQUEST_BAD);
        }
    }
    return BAD;
}

static const char *SEND(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N) {
    return DELIVER(S, TYPE_OF(DATA), DATA, WHY, N);
}

/* ==================== configuration of the node ==================== */
/* "node": the device and its slaves. Then "device" for each slave, with names, units and limits of its values. */
static const char *NODE_SEND(const HTTP_SETTINGS_t *S, char *WHY, size_t N) {
    static const char FRAME[] = "\"about\":%s,\"devices\":%s";
    char *ABOUT = CLOUD_REMOTE_READ("/about");
    char *DEVICES = CLOUD_REMOTE_READ("/devices");
    size_t SIZE = ABOUT != NULL && DEVICES != NULL ? strlen(ABOUT) + strlen(DEVICES) + sizeof(FRAME) : 0;
    char *T = SIZE > 0 ? MEMORY_GET(SIZE) : NULL;
    const char *BAD = "THE CONFIGURATION OF THE NODE CANNOT BE READ NOW";
    if (T != NULL) {
        snprintf(T, SIZE, FRAME, ABOUT, DEVICES);
        BAD = DELIVER(S, "node", T, WHY, N);
    }
    free(T);
    free(ABOUT);
    cJSON *D = BAD == NULL ? cJSON_Parse(DEVICES) : NULL;
    free(DEVICES);
    const cJSON *I;
    cJSON_ArrayForEach(I, cJSON_GetObjectItemCaseSensitive(D, "ITEMS")) {
        char PATH[40];
        char TYPE[16];
        const cJSON *NUMBER = cJSON_GetObjectItemCaseSensitive(I, "NUMBER");
        snprintf(PATH, sizeof(PATH), "/devices/live?DEVICE=%d", cJSON_IsNumber(NUMBER) ? NUMBER->valueint : 0);
        snprintf(TYPE, sizeof(TYPE), "device/%d", cJSON_IsNumber(NUMBER) ? NUMBER->valueint : 0);
        char *ONE = BAD == NULL ? CLOUD_REMOTE_READ(PATH) : NULL;
        BAD = ONE != NULL ? DELIVER(S, TYPE, ONE, WHY, N) : BAD;
        free(ONE);
    }
    cJSON_Delete(D);
    return BAD;
}

/* Called each second. Keeps the connection open for the requests, and sends the configuration when it is new. */
static const char *IDLE(const HTTP_SETTINGS_t *S, char *WHY, size_t N) {
    static uint32_t NODE_CRC, NODE_CHANGES, CHANGES; // of the last sent configuration, and those seen a second ago
    static int64_t NEXT_US;
    static uint32_t WAIT_S = TRY_AGAIN_FIRST_S;
    int64_t NOW = esp_timer_get_time();
    uint32_t CRC = esp_rom_crc32_le(0, (const uint8_t *)S, sizeof(*S));
    if (!S->MQTTS && WEB.CLIENT != NULL && NOW - WEB_USED_US > S->KEEP_ALIVE_S * 1000000LL) {
        HTTP_CLOSE(&WEB);
    }
    bool OPENED = S->MQTTS && (LINK.CLIENT == NULL || LINK.FAILED || LINK.CRC != CRC);
    bool STILL = CHANGES == DCN_API_CHANGES(); // several changes one after the other give one message
    CHANGES = DCN_API_CHANGES();
    bool NEW = CRC != NODE_CRC || (STILL && CHANGES != NODE_CHANGES);
    if ((!OPENED && !NEW) || (NOW < NEXT_US && CRC == NODE_CRC)) {
        return NULL;
    }
    const char *BAD = NULL;
    if (OPENED && !READY(&LINK, S)) {
        strlcpy(WHY, LINK.WHY, N);
        BAD = WHY;
        CLOSE(&LINK);
    }
    BAD = BAD == NULL ? NODE_SEND(S, WHY, N) : BAD;
    NODE_CRC = CRC;
    if (BAD == NULL) {
        NODE_CHANGES = CHANGES;
        WAIT_S = TRY_AGAIN_FIRST_S;
        return NULL;
    }
    NODE_CHANGES = CHANGES - 1; // again
    NEXT_US = esp_timer_get_time() + WAIT_S * 1000000LL;
    WAIT_S = WAIT_S * 2 < TRY_AGAIN_LONGEST_S ? WAIT_S * 2 : TRY_AGAIN_LONGEST_S;
    return BAD;
}

/* The test button: a connection of its own, and nothing else than one message. */
static const char *TRY(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N) {
    char HEAD[128];
    if (!S->MQTTS) {
        HEAD_MAKE(S, HEAD, sizeof(HEAD));
        char *M = MESSAGE("live", HEAD, DATA);
        const char *BAD = M != NULL ? HTTP_SEND(S, M, WHY, N) : "NOT ENOUGH MEMORY";
        free(M);
        return BAD;
    }
    LINK_t *L = MEMORY_GET(sizeof(*L));
    if (L == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    L->TEST = true;
    const char *BAD = PUBLISH(L, S, "live", DATA, WHY, N);
    CLOSE(L);
    free(L);
    return BAD;
}

static void OFF(void) {
    CLOSE(&LINK);
    HTTP_CLOSE(&WEB);
}

static SENDER_t CLOUD = {.NAME = "Cloud server",
                         .TASK_NAME = "CLOUD_SERVER",
                         .LIST = STORE_CLOUD,
                         .LOAD = CLOUD_SETTINGS,
                         .SEND = SEND,
                         .TRY = TRY,
                         .IDLE = IDLE,
                         .OFF = OFF};

esp_err_t CLOUD_SERVER_START(void) {
    ESP_LOGI(TAG, "start");
    return SENDER_START(&CLOUD);
}

void CLOUD_SERVER_DATA(const char *JSON) {
    SENDER_DATA(&CLOUD, JSON);
}

bool CLOUD_SERVER_TEST(char *TEXT, size_t N) {
    return SENDER_TEST(&CLOUD, TEXT, N);
}

void CLOUD_SERVER_STATUS(SENDER_STATUS_t *OUT) {
    SENDER_STATUS(&CLOUD, OUT);
}
