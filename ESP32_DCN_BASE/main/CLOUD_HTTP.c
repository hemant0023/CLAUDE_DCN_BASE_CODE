/*
 * CLOUD_HTTP.c - see CLOUD_HTTP.h
 */
#include "HEAP_DEBUG.h"
#include "CLOUD_HTTP.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_rom_crc.h>
#include <esp_timer.h>
#include <esp_tls.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "CLOUD_ROUTER.h"
#include "FCC_NETWORK.h"
#include "ETHERNET_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"

/* CHANGE 2026-12-29: the functions work for a SENDER_t in place of one server.
 * REASON: the cloud server sends the same data in the same way, see CLOUD_SERVER.c. */
void SENDER_STATUS(SENDER_t *X, SENDER_STATUS_t *O) {
    bool MINE = X->LOCK != NULL && xSemaphoreTake(X->LOCK, pdMS_TO_TICKS(1000)) == pdTRUE;
    *O = X->ST;
    if (MINE) {
        xSemaphoreGive(X->LOCK);
    }
    if (O->TEXT[0] == '\0') {
        strlcpy(O->TEXT, "OFF", sizeof(O->TEXT));
    }
}

static void SET(SENDER_t *X, const char *TEXT, const char *ERROR_TEXT) {
    if (xSemaphoreTake(X->LOCK, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return;
    }
    SENDER_STATUS_t *ST = &X->ST;
    bool NEW = strcmp(ST->TEXT, TEXT) != 0 && (ST->TEXT[0] != '\0' || strcmp(TEXT, "OFF") != 0);
    strlcpy(ST->TEXT, TEXT, sizeof(ST->TEXT));
    if (ERROR_TEXT != NULL) {
        strlcpy(ST->LAST_ERROR, ERROR_TEXT, sizeof(ST->LAST_ERROR));
    } else if (strcmp(TEXT, "OK") == 0) {
        ST->LAST_SYNC = time(NULL);
    }
    xSemaphoreGive(X->LOCK);
    if (NEW) {
        ACTIVITY_LOGF(ERROR_TEXT != NULL ? "ERROR" : "NETWORK_CHANGE", "SYSTEM", "%s: %s %s", X->NAME, TEXT,
                      ERROR_TEXT != NULL ? ERROR_TEXT : "");
    }
}

/* CHANGE 2026-12-28: the body is the live data of the device.
 * REASON: the dispenser and tank data are gone. */
static char *BODY(void){
    cJSON *O = CLOUD_LIVE();
    char *T = cJSON_PrintUnformatted(O);
    cJSON_Delete(O);
    return T;
}

#define DATA_WAITING_MAX (2 * DEVICES_MAX)

/* ==================== one server ==================== */
/* CHANGE 2026-12-30: HTTP_SEND in two parts, and the connection can stay open for the next message.
 * REASON: Czarai: keep alive and header length are settings, and the cloud server answers with requests. */
static void ANSWER_ADD(HTTP_LINK_t *L, const char *DATA, size_t N) {
    if (L->TOO_LONG || L->GOT + N > HTTP_ANSWER_MAX) {
        L->TOO_LONG = true;
        return;
    }
    char *T = MEMORY_GET(L->GOT + N + 1);
    if (T == NULL) {
        L->TOO_LONG = true;
        return;
    }
    if (L->ANSWER != NULL) {
        memcpy(T, L->ANSWER, L->GOT);
        free(L->ANSWER);
    }
    memcpy(T + L->GOT, DATA, N);
    L->GOT += N;
    L->ANSWER = T;
}

static void ANSWER_FORGET(HTTP_LINK_t *L) {
    free(L->ANSWER);
    L->ANSWER = NULL;
    L->GOT = 0;
    L->TOO_LONG = false;
}

/* Keeps the answer, and what was wrong with the certificate of the server: the result of the request does not say it. */
static esp_err_t ON_HTTP(esp_http_client_event_t *E) {
    HTTP_LINK_t *L = E->user_data;
    int FLAGS = 0;
    if (E->event_id == HTTP_EVENT_ON_DATA && L->WANTED && E->data_len > 0) {
        ANSWER_ADD(L, E->data, E->data_len);
    }
    if ((E->event_id == HTTP_EVENT_ERROR || E->event_id == HTTP_EVENT_DISCONNECTED) && E->data != NULL) {
        esp_tls_get_and_clear_last_error(E->data, NULL, &FLAGS);
        if (FLAGS != 0) {
            L->FLAGS = FLAGS;
        }
    }
    return ESP_OK;
}

void HTTP_CLOSE(HTTP_LINK_t *L) {
    if (L->CLIENT != NULL) {
        esp_http_client_cleanup(L->CLIENT);
    }
    if (L->KEY != NULL) {
        memset(L->KEY, 0, strlen(L->KEY));
    }
    ANSWER_FORGET(L);
    free(L->CA);
    free(L->CERT);
    free(L->KEY);
    *L = (HTTP_LINK_t){.WANTED = L->WANTED};
}

static bool HTTP_OPEN(HTTP_LINK_t *L, const HTTP_SETTINGS_t *S) {
    bool TLS = strncmp(S->SERVER_URL, "https://", 8) == 0;
    bool OWN = TLS && !S->CLOUD; // the certificate of the DCN is not for the cloud server
    char *TOKEN = NULL;
    L->CA = TLS ? FCC_CERT_LOAD(S->CLOUD ? CERT_CLOUD_CA : CERT_CLIENT_CA) : NULL;
    L->CERT = OWN ? FCC_CERT_LOAD(CERT_DCN) : NULL;
    L->KEY = OWN ? FCC_CERT_LOAD(CERT_DCN_KEY) : NULL;
    esp_http_client_config_t C = {.url = S->SERVER_URL,
                                  .event_handler = ON_HTTP,
                                  .user_data = L,
                                  .method = strcmp(S->METHOD, "PUT") == 0 ? HTTP_METHOD_PUT : HTTP_METHOD_POST,
                                  .timeout_ms = S->TIMEOUT_MS,
                                  .buffer_size_tx = S->HEADER_BYTES,
                                  .disable_auto_redirect = true,
                                  .cert_pem = L->CA,
                                  .crt_bundle_attach = TLS && L->CA == NULL ? esp_crt_bundle_attach : NULL,
                                  .skip_cert_common_name_check =
                                      !S->VERIFY_SERVER}; // only the name; the certificate must still fit
    if (L->CERT != NULL && L->KEY != NULL) {
        C.client_cert_pem = L->CERT;
        C.client_key_pem = L->KEY;
    }
    if (S->AUTH_TYPE == 1) {
        C.auth_type = HTTP_AUTH_TYPE_BASIC;
        C.username = S->USER_NAME;
        C.password = S->SECRET;
    }
    L->CLIENT = esp_http_client_init(&C);
    if (L->CLIENT == NULL) {
        return false;
    }
    esp_http_client_set_header(L->CLIENT, "Content-Type", "application/json");
    if (S->CLIENT_ID[0] != '\0') {
        esp_http_client_set_header(L->CLIENT, "X-Client-Id", S->CLIENT_ID);
    }
    if (S->DEVICE_ID[0] != '\0') {
        esp_http_client_set_header(L->CLIENT, "X-Device-Id", S->DEVICE_ID);
    }
    if (S->AUTH_TYPE == 2 && asprintf(&TOKEN, "Bearer %s", S->SECRET) > 0) {
        esp_http_client_set_header(L->CLIENT, "Authorization", TOKEN);
        free(TOKEN);
    }
    return true;
}

const char *HTTP_SEND_ON(HTTP_LINK_t *L, const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N) {
    uint32_t CRC = esp_rom_crc32_le(0, (const uint8_t *)S, sizeof(*S));
    if (L->CLIENT != NULL && L->CRC != CRC) {
        HTTP_CLOSE(L);
    }
    bool USED = L->CLIENT != NULL; // the server may have closed it meanwhile, then one more try with a new one
    for (;;) {
        ANSWER_FORGET(L);
        if (L->CLIENT == NULL && !HTTP_OPEN(L, S)) {
            strlcpy(WHY, "ADDRESS NOT VALID OR NO MEMORY", N);
            break;
        }
        L->CRC = CRC;
        esp_http_client_set_post_field(L->CLIENT, DATA, strlen(DATA));
        esp_err_t r = esp_http_client_perform(L->CLIENT);
        int CODE = esp_http_client_get_status_code(L->CLIENT);
        if (r == ESP_OK && CODE >= 200 && CODE <= 299) {
            return NULL;
        }
        if (L->FLAGS != 0) {
            snprintf(WHY, N, "SERVER CERTIFICATE NOT ACCEPTED (0x%x)", (unsigned)L->FLAGS);
        } else if (r != ESP_OK) {
            snprintf(WHY, N, "SERVER NOT REACHED: %s", esp_err_to_name(r));
        } else {
            snprintf(WHY, N, "SERVER ANSWERED %d", CODE);
        }
        if (!USED || r == ESP_OK) {
            break;
        }
        USED = false;
        HTTP_CLOSE(L);
    }
    HTTP_CLOSE(L);
    return WHY;
}

/* NULL when the server took it. */
const char *HTTP_SEND(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N) {
    HTTP_LINK_t L = {0};
    const char *BAD = HTTP_SEND_ON(&L, S, DATA, WHY, N);
    HTTP_CLOSE(&L);
    return BAD;
}

bool SENDER_TEST(SENDER_t *X, char *TEXT, size_t N) {
    HTTP_SETTINGS_t *S = MEMORY_GET(sizeof(*S));
    char *D = BODY();
    const char *BAD = "NOT ENOUGH MEMORY";
    if (S != NULL && D != NULL) {
        X->LOAD(S);
        BAD = S->SERVER_URL[0] == '\0' ? "SERVER ADDRESS MISSING"
              : !NETWORK_UP()          ? "NO NETWORK"
                                       : (X->TRY != NULL ? X->TRY : X->SEND)(S, D, TEXT, N);
    }
    if (S != NULL) {
        memset(S, 0, sizeof(*S)); // holds the password
    }
    free(S);
    free(D);
    if (BAD != TEXT) {
        strlcpy(TEXT, BAD != NULL ? BAD : "THE SERVER TOOK THE DATA", N);
    }
    return BAD == NULL;
}

/* Sends what is on the SD card, until the next live data are due. NULL: good. */
static const char *STORED_SEND(SENDER_t *X, const HTTP_SETTINGS_t *S, uint32_t UNTIL_S, char *WHY, size_t N) {
    const char *BAD = NULL;
    while (BAD == NULL && (int32_t)(UNTIL_S - (uint32_t)(esp_timer_get_time() / 1000000)) > 0) {
        char *T = STORE_FIRST(X->LIST);
        if (T == NULL) {
            break;
        }
        BAD = X->SEND(S, T, WHY, N);
        if (BAD == NULL) {
            STORE_NEXT(X->LIST);
        }
        free(T);
    }
    return BAD;
}

static bool KEEP(void) {
    COMMUNICATION_SET_t C;
    SETTINGS_GET(SET_COMMUNICATION, &C);
    return C.STORE_AND_SEND;
}

/* Measured values of DATA_LOG.c, one try for each. After an error the others wait for the next second. SENT: how many
 * the server took. */
static const char *DATA_SEND(SENDER_t *X, const HTTP_SETTINGS_t *S, int *SENT, char *WHY, size_t N) {
    char *T;
    const char *BAD = NULL;
    while (BAD == NULL && xQueueReceive(X->QUEUE, &T, 0) == pdTRUE) {
        BAD = NETWORK_UP() ? X->SEND(S, T, WHY, N) : "NO NETWORK";
        if (BAD != NULL && KEEP()) {
            CLOUD_KEEP(X->LIST, T);
        }
        *SENT += BAD == NULL;
        free(T);
    }
    return BAD;
}

void SENDER_DATA(SENDER_t *X, const char *JSON) {
    char *T = X->QUEUE != NULL ? strdup(JSON) : NULL;
    if (T == NULL || xQueueSend(X->QUEUE, &T, 0) != pdTRUE) {
        ESP_LOGW("SENDER", "%s: measured values not sent, too many at once", X->NAME);
        free(T);
    }
}

static void DATA_FORGET(SENDER_t *X) {
    char *T;
    while (xQueueReceive(X->QUEUE, &T, 0) == pdTRUE) {
        free(T);
    }
}

static void TASK(void *arg) {
    SENDER_t *X = arg;
    uint32_t LAST = 0, CRC = 0;
    bool FIRST = true;
    HTTP_SETTINGS_t *S = MEMORY_GET(sizeof(*S));
    for (;;){
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!S){ S = MEMORY_GET(sizeof(*S)); continue; }
        X->LOAD(S);
        uint32_t NEW_CRC = esp_rom_crc32_le(0, (const uint8_t *)S, sizeof(*S));
        FIRST = FIRST || NEW_CRC != CRC; // new settings are used at once
        CRC = NEW_CRC;
        uint32_t NOW = esp_timer_get_time() / 1000000;
        if (!S->ENABLED) {
            if (X->OFF != NULL) {
                X->OFF();
            }
            SET(X, "OFF", NULL);
            FIRST = true;
            DATA_FORGET(X);
            continue;
        }
        char DATA_WHY[80];
        int SENT = 0;
        const char *IDLE_BAD = X->IDLE != NULL && NETWORK_UP() ? X->IDLE(S, DATA_WHY, sizeof(DATA_WHY)) : NULL;
        if (IDLE_BAD != NULL) {
            SET(X, "ERROR", IDLE_BAD);
        }
        const char *DATA_BAD = DATA_SEND(X, S, &SENT, DATA_WHY, sizeof(DATA_WHY));
        if (DATA_BAD == NULL && SENT > 0) { // the server is there: also send what was kept
            DATA_BAD = STORED_SEND(X, S, NOW + 2, DATA_WHY, sizeof(DATA_WHY));
        }
        if (DATA_BAD != NULL || SENT > 0) {
            SET(X, DATA_BAD != NULL ? "ERROR" : "OK", DATA_BAD);
        }
        if (!FIRST && NOW - LAST < S->SYNC_INTERVAL_S) continue;
        if (!NETWORK_UP()) {
            SET(X, "NO NETWORK", NULL);
            char *T = KEEP() ? BODY() : NULL;
            if (T != NULL) {
                CLOUD_KEEP(X->LIST, T);
                free(T);
                FIRST = false;
                LAST = NOW;
            }
            continue;
        }
        FIRST = false; LAST = NOW;
        char WHY[80] = "NOT ENOUGH MEMORY", *D = BODY();
        const char *BAD = WHY;
        for (int i = 0; D && BAD && i <= S->MAX_RETRY; i++) {
            if (i) vTaskDelay(pdMS_TO_TICKS(i < 6 ? 1000 << i : 60000));
            BAD = X->SEND(S, D, WHY, sizeof(WHY));
        }
        if (BAD == NULL) {
            BAD = STORED_SEND(X, S, LAST + S->SYNC_INTERVAL_S, WHY, sizeof(WHY));
        } else if (D != NULL && KEEP()) {
            CLOUD_KEEP(X->LIST, D);
        }
        free(D);
        if (BAD) SET(X, "ERROR", BAD); else SET(X, "OK", NULL);
    }
}

esp_err_t SENDER_START(SENDER_t *X) {
    if (X->LOCK != NULL) {
        return ESP_OK;
    }
    X->LOCK = xSemaphoreCreateMutex();
    X->QUEUE = xQueueCreate(DATA_WAITING_MAX, sizeof(char *));
    if (X->LOCK == NULL || X->QUEUE == NULL) {
        return ESP_ERR_NO_MEM;
    }
    return xTaskCreate(TASK, X->TASK_NAME, 8192, X, tskIDLE_PRIORITY + 2, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

/* ==================== local server of the DCN ==================== */
static HTTP_LINK_t LOCAL_LINK; // of the sender task

static const char *LOCAL_SEND(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N) {
    if (S->KEEP_ALIVE) {
        return HTTP_SEND_ON(&LOCAL_LINK, S, DATA, WHY, N);
    }
    HTTP_CLOSE(&LOCAL_LINK);
    return HTTP_SEND(S, DATA, WHY, N);
}

static void LOCAL_OFF(void) {
    HTTP_CLOSE(&LOCAL_LINK);
}

static SENDER_t LOCAL = {.NAME = "Web service",
                         .TASK_NAME = "CLOUD_HTTP",
                         .LIST = STORE_HTTP,
                         .LOAD = HTTP_SETTINGS,
                         .SEND = LOCAL_SEND,
                         .TRY = HTTP_SEND,
                         .OFF = LOCAL_OFF};

esp_err_t CLOUD_HTTP_START(void) {
    return SENDER_START(&LOCAL);
}

void CLOUD_HTTP_DATA(const char *JSON) {
    SENDER_DATA(&LOCAL, JSON);
}

bool CLOUD_HTTP_TEST(char *TEXT, size_t N) {
    return SENDER_TEST(&LOCAL, TEXT, N);
}

void CLOUD_HTTP_STATUS(SENDER_STATUS_t *O) {
    SENDER_STATUS(&LOCAL, O);
}
