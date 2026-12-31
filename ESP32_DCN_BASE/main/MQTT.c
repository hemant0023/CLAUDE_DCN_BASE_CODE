/*
 * MQTT.c
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 *
 * MQTT over Ethernet and WiFi - see MQTT.h. Rewritten: the broker, user and password are no longer in the
 * code, and sending never waits, so a lost connection cannot stop another task.
 */
#include "HEAP_DEBUG.h"
#include "MQTT.h"

#include <stdlib.h>
#include <string.h>
#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mqtt_client.h"
#include "CLOUD_ROUTER.h"
#include "COMM_MANAGER.h"
#include "DCN_CONFIGURATION.h"
#include "ETHERNET_CONFIGURATION.h"
#include "FCC_NETWORK.h"
#include "HTTP_SERVER.h"

#define OUTBOX_MAX  (48 * 1024)
#define MESSAGE_MAX (8 * 1024)                     // largest received message
static const char *TAG = "MQTT";

bool    MQTT_CONNECTED_FLAG = false;
int16_t MQTT_MESSAGE_ID = 0;
char    MQTT_TOPIC_KEY[80];

static SemaphoreHandle_t LOCK;                     // CLIENT must not go away while it is used
typedef struct {
    char *CA, *CERT, *KEY;
} CERTS_t; // the client keeps only pointers to them
#define TRY_AGAIN_FIRST_S 5 // doubles after each failed try
#define TRY_AGAIN_LONGEST_S 300
#define TEST_TIME_MS 20000
#define SURE_TIME_MS 15000
#define CLIENT_LOCK_MS 20000

/* CHANGE 2026-12-28: one connection for Ethernet and one for WiFi, each bound to its own network interface.
 * REASON: COMM_MANAGER.c can try the better way while the other one still works. */
#define DONE_IDS 8
typedef struct {
    const COMM_TYPE_t LINK;
    const char *const IF_KEY;
    esp_mqtt_client_handle_t CLIENT;
    CERTS_t CERTS;
    struct ifreq IF_NAME;
    esp_timer_handle_t TIMER;
    uint32_t TRY_AGAIN_S;
    volatile bool CONNECTED;
    volatile int DONE[DONE_IDS]; // the last messages that the broker has confirmed
    int DONE_NEXT;
    char WILL_TOPIC[80], WILL[80]; // OFFLINE, see CLOUD_STATUS_MESSAGE. Empty: switched off
    /* A long message comes in pieces; the topic is only in the first one. MQTT task only. */
    struct {
        char TOPIC[128], *DATA;
        int GOT, TOTAL;
        bool RETAINED;
    } IN;
} LINK_t;
static LINK_t ETHERNET = {.LINK = COMM_ETHERNET, .IF_KEY = "ETH_DEF"};
static LINK_t WIFI = {.LINK = COMM_WIFI, .IF_KEY = "WIFI_STA_DEF"};

static void ON_DATA(LINK_t *L, const esp_mqtt_event_t *e) {
    if (e->current_data_offset == 0){
        free(L->IN.DATA);
        L->IN.DATA = NULL;
        if (e->topic_len <= 0 || e->topic_len >= (int)sizeof(L->IN.TOPIC) || e->total_data_len > MESSAGE_MAX) {
            ESP_LOGE(TAG, "message too long, %d bytes", e->total_data_len);
            return;
        }
        memcpy(L->IN.TOPIC, e->topic, e->topic_len);
        L->IN.TOPIC[e->topic_len] = '\0';
        L->IN.TOTAL = e->total_data_len;
        L->IN.GOT = 0;
        L->IN.RETAINED = e->retain;
        L->IN.DATA = MEMORY_GET(L->IN.TOTAL + 1);
    }
    if (!L->IN.DATA) return;
    if (e->current_data_offset != L->IN.GOT || L->IN.GOT + e->data_len > L->IN.TOTAL) {
        free(L->IN.DATA);
        L->IN.DATA = NULL;
        return;
    }
    memcpy(L->IN.DATA + L->IN.GOT, e->data, e->data_len);
    L->IN.GOT += e->data_len;
    if (L->IN.GOT < L->IN.TOTAL) return;
    L->IN.DATA[L->IN.TOTAL] = '\0';
    CLOUD_MESSAGE(L->IN.TOPIC, L->IN.DATA, L->IN.RETAINED);
    free(L->IN.DATA);
    L->IN.DATA = NULL;
}

void MQTT_ERROR_TEXT(const esp_mqtt_error_codes_t *E, char *T, size_t N) {
    static const char *const REFUSED[] = {"", "WRONG PROTOCOL VERSION", "CLIENT ID REFUSED", "BROKER NOT AVAILABLE", "WRONG USER NAME OR PASSWORD", "NOT ALLOWED"};
    if (!E)
        snprintf(T, N, "ERROR");
    else if (E->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED)
        snprintf(T, N, "%s",
                 E->connect_return_code >= 1 && E->connect_return_code <= 5 ? REFUSED[E->connect_return_code]
                                                                            : "REFUSED BY THE BROKER");
    else if (E->esp_tls_cert_verify_flags)
        snprintf(T, N, "SERVER CERTIFICATE NOT ACCEPTED (0x%x)", (unsigned)E->esp_tls_cert_verify_flags);
    else if (E->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT)
        snprintf(T, N, "BROKER NOT REACHED (TLS 0x%x, SOCKET %d)", (unsigned)E->esp_tls_last_esp_err,
                 E->esp_transport_sock_errno);
    else
        snprintf(T, N, "ERROR TYPE %d", E->error_type);
}

/* ==================== new tries ==================== */
/* CHANGE 2026-12-28: the wait between two tries grows from 5 seconds to 5 minutes.
 * REASON: it was always 10 seconds, so many devices together would load a broker that starts again. */
static void TRY_AGAIN(void *ARG) {
    LINK_t *L = ARG;
    if (LOCK == NULL || xSemaphoreTake(LOCK, 0) != pdTRUE) {
        esp_timer_start_once(L->TIMER, 1000000);
        return;
    }
    if (L->CLIENT != NULL && !L->CONNECTED) {
        esp_mqtt_client_reconnect(L->CLIENT); // only sets a bit for the MQTT task
    }
    xSemaphoreGive(LOCK);
}

static void TRY_AGAIN_LATER(LINK_t *L) {
    esp_timer_stop(L->TIMER); // an error only says that it was not running
    esp_err_t r = esp_timer_start_once(L->TIMER, L->TRY_AGAIN_S * 1000000ULL);
    ESP_LOGI(TAG, "%s: next try in %lu s: %s", L->IF_KEY, (unsigned long)L->TRY_AGAIN_S, esp_err_to_name(r));
    L->TRY_AGAIN_S = L->TRY_AGAIN_S * 2 < TRY_AGAIN_LONGEST_S ? L->TRY_AGAIN_S * 2 : TRY_AGAIN_LONGEST_S;
}

void MQTT_TRY_NOW(void) {
    LINK_t *const ALL[] = {&ETHERNET, &WIFI};
    for (int i = 0; i < 2; i++) {
        ALL[i]->TRY_AGAIN_S = TRY_AGAIN_FIRST_S;
        if (ALL[i]->TIMER != NULL) {
            esp_timer_stop(ALL[i]->TIMER);
            esp_timer_start_once(ALL[i]->TIMER, 100000);
        }
    }
}

static void CONNECTED_SET(LINK_t *L, bool ON) {
    L->CONNECTED = ON;
    MQTT_CONNECTED_FLAG = ETHERNET.CONNECTED || WIFI.CONNECTED;
}

static void EVENT(void *arg, esp_event_base_t base, int32_t id, void *data){
    (void)base;
    LINK_t *L = arg;
    esp_mqtt_event_handle_t e = data;
    switch ((esp_mqtt_event_id_t)id){
        case MQTT_EVENT_CONNECTED: {
            char T[128];
            for (int i = 0; CLOUD_TOPIC(i, T, sizeof(T)); i++) if (esp_mqtt_client_subscribe_single(e->client, T, 1) < 0) ESP_LOGE(TAG, "not subscribed: %s", T);
            if (L->WILL[0] != '\0') {
                char DATA[80];
                CLOUD_STATUS_MESSAGE(true, T, DATA);
                esp_mqtt_client_enqueue(e->client, T, DATA, 0, 1, true, true);
            }
            CONNECTED_SET(L, true);
            L->TRY_AGAIN_S = TRY_AGAIN_FIRST_S;
            COMM_LINK_STATE(L->LINK, true, false, "CONNECTED");
            break;
        }
        case MQTT_EVENT_DISCONNECTED:
            if (L->CONNECTED) COMM_LINK_STATE(L->LINK, false, false, "CONNECTION LOST, TRYING AGAIN");
            CONNECTED_SET(L, false);
            TRY_AGAIN_LATER(L);
            break;
        case MQTT_EVENT_ERROR: {
            char T[64];
            MQTT_ERROR_TEXT(e->error_handle, T, sizeof(T));
            COMM_LINK_STATE(L->LINK, false, true, T);
            break;
        }
        case MQTT_EVENT_DATA:
            ON_DATA(L, e);
            break;
        case MQTT_EVENT_PUBLISHED: // only messages with QoS 1 or 2
            L->DONE[L->DONE_NEXT] = e->msg_id;
            L->DONE_NEXT = (L->DONE_NEXT + 1) % DONE_IDS;
            break;
        default: break;
    }
}

static void CERTS_FREE(CERTS_t *X) {
    if (X->KEY) memset(X->KEY, 0, strlen(X->KEY));
    free(X->CA);
    free(X->CERT);
    free(X->KEY);
    *X = (CERTS_t){0};
}

static void CLEAR(LINK_t *L) {
    CERTS_FREE(&L->CERTS);
    free(L->IN.DATA);
    L->IN.DATA = NULL;
}

/* CHANGE 2026-12-28: one function fills the configuration for the connection and for the test button.
 * REASON: a test must use exactly the same values.
 * S must stay until esp_mqtt_client_init, X until the client is gone. false: no broker address. */
static bool CONFIG_FILL(MQTT_SETTINGS_t *S, CERTS_t *X, esp_mqtt_client_config_t *C) {
    static const esp_mqtt_transport_t WAYS[] = {[MQTT_TCP] = MQTT_TRANSPORT_OVER_TCP,
                                                [MQTT_TLS] = MQTT_TRANSPORT_OVER_SSL,
                                                [MQTT_WS] = MQTT_TRANSPORT_OVER_WS,
                                                [MQTT_WSS] = MQTT_TRANSPORT_OVER_WSS};
    bool LOCAL = S->HOST[0] == '\0',
         TLS = S->TRANSPORT == MQTT_TLS || S->TRANSPORT == MQTT_WSS; // no address: the local server found by mDNS
    if (LOCAL) strlcpy(S->HOST, SBC_IP, sizeof(S->HOST));
    if (!S->HOST[0]) return false;
    *C = (esp_mqtt_client_config_t){
        .broker.address = {.hostname = S->HOST,
                           .port = S->PORT,
                           .transport = WAYS[S->TRANSPORT & 3],
                           .path = S->TRANSPORT == MQTT_WS || S->TRANSPORT == MQTT_WSS ? S->WS_PATH : NULL},
        .credentials = {.client_id = S->CLIENT_ID,
                        .username = S->USER_NAME[0] ? S->USER_NAME : NULL,
                        .authentication.password = S->SECRET[0] ? S->SECRET : NULL},
        .session = {.protocol_ver = MQTT_PROTOCOL_V_3_1_1,
                    .keepalive = S->KEEP_ALIVE_S,
                    .disable_clean_session = !S->CLEAN_SESSION},
        .network = {.disable_auto_reconnect = true, .timeout_ms = S->TIMEOUT_MS},
        .buffer = {.size = S->BUFFER_BYTES, .out_size = S->BUFFER_BYTES},
        .task = {.priority = tskIDLE_PRIORITY + 4, .stack_size = 7168},
        .outbox.limit = OUTBOX_MAX,
    };
    if (!TLS) return true;
    *X = (CERTS_t){.CA = FCC_CERT_LOAD(CERT_CLIENT_CA),
                   .CERT = FCC_CERT_LOAD(CERT_DCN),
                   .KEY = FCC_CERT_LOAD(CERT_DCN_KEY)};
    /* CHANGE 2026-12-28: the local server is checked with the stored CLIENT_CA too.
     * REASON: its certificate was linked into the program. TODO: CONFIRM the name "sensewell.local". */
    if (LOCAL) C->broker.verification.common_name = "sensewell.local";
    if (X->CA)
        C->broker.verification.certificate = X->CA;
    else
        C->broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    /* Switched off: only the name is not compared, for a broker that is addressed by its IP. The certificate must still
     * fit. */
    C->broker.verification.skip_cert_common_name_check = !S->VERIFY_SERVER;
    if (X->CERT && X->KEY) {
        C->credentials.authentication.certificate = X->CERT;
        C->credentials.authentication.key = X->KEY;
    }
    return true;
}

/* false: somebody still uses the old one. */
static bool CLIENT_SET(LINK_t *L, esp_mqtt_client_handle_t H) {
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(CLIENT_LOCK_MS)) != pdTRUE) {
        ESP_LOGE(TAG, "%s: the lock is busy", L->IF_KEY);
        return false;
    }
    L->CLIENT = H;
    xSemaphoreGive(LOCK);
    return true;
}

static void STOP(LINK_t *L);
static int SEND(LINK_t *L, const char *TOPIC, const char *DATA, int QOS, bool RETAIN, bool NOW);

static esp_err_t START(LINK_t *L) {
    MQTT_SETTINGS_t S;
    esp_mqtt_client_config_t C;
    const esp_timer_create_args_t T = {.callback = TRY_AGAIN, .arg = L, .name = "MQTT_TRY"};
    esp_netif_t *N = esp_netif_get_handle_from_ifkey(L->IF_KEY);
    if (LOCK == NULL) {
        LOCK = xSemaphoreCreateMutex();
    }
    if (LOCK == NULL || (L->TIMER == NULL && esp_timer_create(&T, &L->TIMER) != ESP_OK)) {
        return ESP_ERR_NO_MEM;
    }
    if (L->CLIENT != NULL) {
        STOP(L);
    }
    memset(&L->IF_NAME, 0, sizeof(L->IF_NAME));
    if (N == NULL || esp_netif_get_netif_impl_name(N, L->IF_NAME.ifr_name) != ESP_OK) {
        return ESP_ERR_INVALID_STATE; // this network is not started
    }
    L->TRY_AGAIN_S = TRY_AGAIN_FIRST_S;
    MQTT_SETTINGS(&S);
    if (!CONFIG_FILL(&S, &L->CERTS, &C)) {
        COMM_LINK_STATE(L->LINK, false, true, "BROKER ADDRESS MISSING");
        return ESP_ERR_INVALID_STATE;
    }
    C.network.if_name = &L->IF_NAME;
    L->WILL[0] = '\0';
    if (S.ONLINE_STATE) {
        CLOUD_STATUS_MESSAGE(false, L->WILL_TOPIC, L->WILL);
        C.session.last_will = (struct last_will_t){.topic = L->WILL_TOPIC, .msg = L->WILL, .qos = 1, .retain = true};
    }
    COMM_LINK_STATE(L->LINK, false, false, "CONNECTING");
    esp_mqtt_client_handle_t H = esp_mqtt_client_init(&C);
    memset(&S, 0, sizeof(S));
    esp_err_t r = H != NULL ? esp_mqtt_client_register_event(H, ESP_EVENT_ANY_ID, EVENT, L) : ESP_ERR_NO_MEM;
    if (r == ESP_OK) {
        r = CLIENT_SET(L, H) ? esp_mqtt_client_start(H) : ESP_ERR_TIMEOUT;
    }
    if (r != ESP_OK) {
        if (H != NULL && CLIENT_SET(L, NULL)) {
            esp_mqtt_client_destroy(H);
        }
        CLEAR(L);
        COMM_LINK_STATE(L->LINK, false, true, esp_err_to_name(r));
    }
    return r;
}

/* ==================== test button ==================== */
typedef struct {
    SemaphoreHandle_t DONE;
    bool OK;
    char TEXT[80];
} TEST_t;

static void TEST_EVENT(void *arg, esp_event_base_t base, int32_t id, void *data) {
    TEST_t *T = arg;
    (void)base;
    if (id == MQTT_EVENT_CONNECTED)
        T->OK = true;
    else if (id == MQTT_EVENT_ERROR)
        MQTT_ERROR_TEXT(((esp_mqtt_event_handle_t)data)->error_handle, T->TEXT, sizeof(T->TEXT));
    if (id == MQTT_EVENT_CONNECTED || id == MQTT_EVENT_DISCONNECTED) xSemaphoreGive(T->DONE);
}

bool MQTT_TEST(char *TEXT, size_t N) {
    MQTT_SETTINGS_t S;
    esp_mqtt_client_config_t C;
    CERTS_t X = {0};
    TEST_t T = {.TEXT = "NO ANSWER FROM THE BROKER"};
    if (!NETWORK_UP()) {
        strlcpy(TEXT, "NO NETWORK", N);
        return false;
    }
    MQTT_SETTINGS(&S);
    strlcpy(S.CLIENT_ID + (strlen(S.CLIENT_ID) < 34 ? strlen(S.CLIENT_ID) : 34), "-test",
            6); // else the broker ends the running connection
    if (!CONFIG_FILL(&S, &X, &C)) {
        strlcpy(TEXT, "BROKER ADDRESS MISSING", N);
        return false;
    }
    C.session.disable_clean_session = false;
    T.DONE = xSemaphoreCreateBinary();
    esp_mqtt_client_handle_t H = T.DONE ? esp_mqtt_client_init(&C) : NULL;
    memset(&S, 0, sizeof(S));
    if (!H || esp_mqtt_client_register_event(H, ESP_EVENT_ANY_ID, TEST_EVENT, &T) != ESP_OK ||
        esp_mqtt_client_start(H) != ESP_OK)
        strlcpy(T.TEXT, "NOT ENOUGH MEMORY", sizeof(T.TEXT));
    else {
        xSemaphoreTake(T.DONE, pdMS_TO_TICKS(TEST_TIME_MS));
        esp_mqtt_client_stop(H);
    }
    if (H) esp_mqtt_client_destroy(H); // after this no event uses T
    if (T.DONE) vSemaphoreDelete(T.DONE);
    CERTS_FREE(&X);
    strlcpy(TEXT, T.OK ? "CONNECTED TO THE BROKER" : T.TEXT, N);
    return T.OK;
}

/* Called by the COMM task, never by the MQTT task itself. */
static void STOP(LINK_t *L) {
    if (LOCK == NULL) {
        return;
    }
    esp_mqtt_client_handle_t H = L->CLIENT;
    const LINK_t *OTHER = L == &ETHERNET ? &WIFI : &ETHERNET;
    if (L->WILL[0] != '\0' && !OTHER->CONNECTED) { // the broker sends the last will only when the connection is lost
        SEND(L, L->WILL_TOPIC, L->WILL, 1, true, true);
    }
    if (!CLIENT_SET(L, NULL)) {
        return; // tried again before the next start
    }
    if (L->TIMER != NULL) {
        esp_timer_stop(L->TIMER);
    }
    if (H != NULL) {
        esp_mqtt_client_stop(H);
        esp_mqtt_client_destroy(H);
    }
    CONNECTED_SET(L, false);
    CLEAR(L);
}

/* The number of the message, or -1. NOW: sent by the task that calls, which may wait for the network. Else the MQTT
 * task sends it within a second. */
static int SEND(LINK_t *L, const char *TOPIC, const char *DATA, int QOS, bool RETAIN, bool NOW) {
    int ID = -1;
    if (LOCK == NULL || xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return -1;
    }
    if (L->CLIENT != NULL && L->CONNECTED) {
        ID = NOW ? esp_mqtt_client_publish(L->CLIENT, TOPIC, DATA, 0, QOS, RETAIN)
                 : esp_mqtt_client_enqueue(L->CLIENT, TOPIC, DATA, 0, QOS, RETAIN, true);
    }
    xSemaphoreGive(LOCK);
    return ID;
}

/* For stored data: true only when the broker has confirmed the message. One task only. */
static bool SEND_SURE(LINK_t *L, const char *TOPIC, const char *DATA, bool RETAIN) {
    for (int i = 0; i < DONE_IDS; i++) {
        L->DONE[i] = -1;
    }
    int ID = SEND(L, TOPIC, DATA, 1, RETAIN, true);
    for (int t = 0; ID >= 0 && L->CONNECTED && t < SURE_TIME_MS; t += 20) {
        for (int i = 0; i < DONE_IDS; i++) {
            if (L->DONE[i] == ID) {
                return true;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return false;
}

#define DRIVER(LINK, NAME)                                                                                             \
    static esp_err_t LINK##_START(void) {                                                                              \
        return START(&LINK);                                                                                           \
    }                                                                                                                  \
    static void LINK##_STOP(void) {                                                                                    \
        STOP(&LINK);                                                                                                   \
    }                                                                                                                  \
    static bool LINK##_SEND(const char *TOPIC, const char *DATA, int QOS, bool RETAIN) {                               \
        return SEND(&LINK, TOPIC, DATA, QOS, RETAIN, false) >= 0;                                                      \
    }                                                                                                                  \
    static bool LINK##_SURE(const char *TOPIC, const char *DATA, bool RETAIN) {                                        \
        return SEND_SURE(&LINK, TOPIC, DATA, RETAIN);                                                                  \
    }                                                                                                                  \
    const COMM_DRIVER_t NAME = {LINK##_START, LINK##_STOP, LINK##_SEND, LINK##_SURE, 16 * 1024}
DRIVER(ETHERNET, COMM_DRIVER_ETHERNET);
DRIVER(WIFI, COMM_DRIVER_WIFI);

int16_t PUBLISH_MQTT_DATA(const char *topic, const char *data, uint8_t QOS){
     return COMM_PUBLISH(topic, data, QOS, false) ? 254 : -1; }

void MQTT_RESPONSE_SEND(const char *response_data){
    char T[60];
    snprintf(T, sizeof(T), "dcn-response/%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    if (!COMM_PUBLISH(T, response_data, 1, false)) ESP_LOGW(TAG, "response not sent, no connection");
}
