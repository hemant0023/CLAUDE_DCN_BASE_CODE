/*
 * FCC_NETWORK.c - see FCC_NETWORK.h
 */
#include "FCC_NETWORK.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_random.h>
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"
#include "cJSON.h"
#include "CERT_FILES.h"
#include "CLOUD_HTTP.h"
#include "CLOUD_SERVER.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_EVENT.h"
#include "DCN_API.h"
#include "DEVICE_IDENTITY.h"
#include "HTTP_SERVER.h"
#include "MQTT.h"
#include "SETTINGS_TABLE.h"

#define CERT_MIN 50
#define CERT_MAX 6000

static const char *const CERT_NAMES[CERT_COUNT] = {
    "DCN_CERT",
    "DCN_KEY",
    "DCN_CA",
    "CLIENT_CA",
    "CLOUD_CA",
    "UPDATE_CA",
};
/* The files of those that are stored alone. */
static const char *const CERT_PLACES[CERT_COUNT] = {
    [CERT_DCN_CA] = CERT_FILE_DCN_CA,
    [CERT_CLIENT_CA] = CERT_FILE_CLIENT_CA,
    [CERT_CLOUD_CA] = CERT_FILE_CLOUD_CA,
    [CERT_UPDATE_CA] = CERT_FILE_UPDATE_CA,
};

/* ==================== settings for the modules ==================== */
static void LORA_FILL(const LORA_SET_t *S, LORA_SETTINGS_t *L) {
    memset(L, 0, sizeof(*L));
    L->RANGE = S->LORA_RANGE;
    L->SPREADING_FACTOR = S->LORA_SPREADING_FACTOR;
    L->CODING_RATE = S->LORA_CODING_RATE;
    L->POWER_DBM = S->LORA_POWER_DBM;
    L->BANDWIDTH_KHZ = S->LORA_BANDWIDTH_KHZ;
    L->NETWORK_ID = S->LORA_NETWORK_ID;
    L->DEVICE_ID = S->LORA_DEVICE_ID;
    L->GATEWAY_ID = S->LORA_GATEWAY_ID;
    L->SEND_INTERVAL_S = S->LORA_SEND_INTERVAL_S;
    L->FREQUENCY_KHZ = S->LORA_FREQUENCY_KHZ;
    L->KEY_SET = strlen(S->LORA_KEY) == 2 * sizeof(L->KEY);
    for (size_t i = 0; L->KEY_SET && i < sizeof(L->KEY); i++) {
        char BYTE[3] = {S->LORA_KEY[2 * i], S->LORA_KEY[2 * i + 1], '\0'};
        L->KEY[i] = (uint8_t)strtoul(BYTE, NULL, 16);
    }
    LORA_RANGE_USE(L);
}

void COMM_SETTINGS(COMM_SETTINGS_t *O) {
    COMMUNICATION_SET_t C;
    GSM_SET_t G;
    LORA_SET_t L;
    SETTINGS_GET(SET_COMMUNICATION, &C);
    SETTINGS_GET(SET_GSM, &G);
    SETTINGS_GET(SET_LORA, &L);
    memset(O, 0, sizeof(*O));
    O->TYPE = C.TYPE;
    O->FALLBACK_AFTER_S = C.FALLBACK_AFTER_S;
    O->UART2_USE = C.UART2_USE;
    O->ETHERNET_IN_AUTO = C.ETHERNET_IN_AUTO;
    O->STORE_AND_SEND = C.STORE_AND_SEND;
    O->GSM_ENABLED = G.GSM_ENABLED;
    strlcpy(O->GSM_APN, G.GSM_APN, sizeof(O->GSM_APN));
    strlcpy(O->GSM_USER, G.GSM_USER, sizeof(O->GSM_USER));
    strlcpy(O->GSM_SECRET, G.GSM_SECRET, sizeof(O->GSM_SECRET));
    strlcpy(O->GSM_PIN, G.GSM_PIN, sizeof(O->GSM_PIN));
    O->GSM_BAUD_RATE = G.GSM_BAUD_RATE;
    O->GSM_TX_PIN = G.GSM_TX_PIN;
    O->GSM_RX_PIN = G.GSM_RX_PIN;
    O->GSM_POWER_PIN = G.GSM_POWER_PIN;
    O->GSM_RESET_PIN = G.GSM_RESET_PIN;
    O->LORA_ENABLED = L.LORA_ENABLED;
    O->LORA_BAUD_RATE = L.LORA_BAUD_RATE;
    O->LORA_CONNECTION = L.LORA_CONNECTION;
    LORA_FILL(&L, &O->LORA);
    O->LORA.BAUD_RATE = L.LORA_BAUD_RATE;
    O->LORA.TX_PIN = G.GSM_TX_PIN; // the pins of UART2 are the same for both modules
    O->LORA.RX_PIN = G.GSM_RX_PIN;
}

void MQTT_SETTINGS(MQTT_SETTINGS_t *O) {
    MQTT_SET_t S;
    SETTINGS_GET(SET_MQTT, &S);
    memset(O, 0, sizeof(*O));
    O->ENABLED = S.ENABLED;
    O->RETAIN = S.RETAIN;
    O->CLEAN_SESSION = S.CLEAN_SESSION;
    O->VERIFY_SERVER = S.VERIFY_SERVER;
    O->TRANSPORT = S.TRANSPORT;
    O->QOS = S.QOS;
    O->PORT = S.PORT;
    O->KEEP_ALIVE_S = S.KEEP_ALIVE_S;
    O->PUBLISH_INTERVAL_S = S.PUBLISH_INTERVAL_S;
    O->ONLINE_STATE = S.ONLINE_STATE;
    O->TIMEOUT_MS = S.TIMEOUT_MS;
    O->BUFFER_BYTES = S.BUFFER_BYTES;
    strlcpy(O->WS_PATH, S.WS_PATH, sizeof(O->WS_PATH));
    strlcpy(O->HOST, S.HOST, sizeof(O->HOST));
    strlcpy(O->CLIENT_ID, S.CLIENT_ID, sizeof(O->CLIENT_ID));
    strlcpy(O->USER_NAME, S.USER_NAME, sizeof(O->USER_NAME));
    strlcpy(O->SECRET, S.SECRET, sizeof(O->SECRET));
    strlcpy(O->BASE_TOPIC, S.BASE_TOPIC, sizeof(O->BASE_TOPIC));
}

void HTTP_SETTINGS(HTTP_SETTINGS_t *O) {
    HTTP_SET_t S;
    SETTINGS_GET(SET_HTTP, &S);
    memset(O, 0, sizeof(*O));
    O->ENABLED = S.SERVER_URL[0] != '\0';
    O->VERIFY_SERVER = S.VERIFY_SERVER;
    O->AUTH_TYPE = S.AUTH_TYPE;
    O->MAX_RETRY = S.MAX_RETRY;
    O->TIMEOUT_MS = S.TIMEOUT_MS;
    O->SYNC_INTERVAL_S = S.SYNC_INTERVAL_S;
    O->KEEP_ALIVE = S.KEEP_ALIVE;
    O->HEADER_BYTES = S.HEADER_BYTES;
    strlcpy(O->METHOD, S.METHOD == 1 ? "PUT" : "POST", sizeof(O->METHOD));
    strlcpy(O->SERVER_URL, S.SERVER_URL, sizeof(O->SERVER_URL));
    strlcpy(O->USER_NAME, S.USER_NAME, sizeof(O->USER_NAME));
    strlcpy(O->SECRET, S.SECRET, sizeof(O->SECRET));
}

/* A user name means Basic, only a secret means Bearer. */
void CLOUD_SETTINGS(HTTP_SETTINGS_t *O) {
    CLOUD_SET_t S;
    SETTINGS_GET(SET_CLOUD, &S);
    const char *AT = strstr(S.SERVER_URL, "://");
    const char *NAME = AT != NULL ? AT + 3 : S.SERVER_URL;
    int HOST = strcspn(NAME, "/");
    memset(O, 0, sizeof(*O));
    O->ENABLED = S.ENABLED;
    O->CLOUD = true;
    O->MQTTS = S.PROTOCOL == CLOUD_MQTTS;
    O->PORT = S.PORT;
    O->VERIFY_SERVER = S.VERIFY_SERVER;
    O->AUTH_TYPE = S.USER_NAME[0] != '\0' ? 1 : S.SECRET[0] != '\0' ? 2 : 0;
    O->MAX_RETRY = S.MAX_RETRY;
    O->TIMEOUT_MS = S.TIMEOUT_MS;
    O->SYNC_INTERVAL_S = S.SYNC_INTERVAL_S;
    strlcpy(O->METHOD, "POST", sizeof(O->METHOD));
    if (O->MQTTS || HOST == 0) {
        strlcpy(O->SERVER_URL, NAME, sizeof(O->SERVER_URL));
    } else {
        snprintf(O->SERVER_URL, sizeof(O->SERVER_URL), "https://%.*s:%u%s", HOST, NAME, S.PORT, NAME + HOST);
    }
    O->KEEP_ALIVE = true;
    O->KEEP_ALIVE_S = S.KEEP_ALIVE_S;
    O->HEADER_BYTES = 1024;
    strlcpy(O->CLIENT_ID, S.CLIENT_ID, sizeof(O->CLIENT_ID));
    strlcpy(O->REMOTE_USER, S.REMOTE_USER, sizeof(O->REMOTE_USER));
    strlcpy(O->DEVICE_ID, S.CLOUD_DEVICE_ID, sizeof(O->DEVICE_ID));
    strlcpy(O->BASE_TOPIC, S.BASE_TOPIC, sizeof(O->BASE_TOPIC));
    strlcpy(O->USER_NAME, S.USER_NAME, sizeof(O->USER_NAME));
    strlcpy(O->SECRET, S.SECRET, sizeof(O->SECRET));
    memset(&S, 0, sizeof(S));
}

/* ==================== certificates ==================== */
/* CHANGE 2026-12-29: one certificate with its key for the web server, MQTT and HTTP, and one that checks the other side.
 * They are files in SPIFFS, see CERT_FILES.h. The eight separate ones in NVS are gone.
 * REASON: Czarai wants one certificate for both, and a second one for the verification. */
char *FCC_CERT_LOAD(FCC_CERT_t W) {
    return CERT_PLACES[W] != NULL ? CERT_FILE_READ(CERT_PLACES[W])
           : W == CERT_DCN_KEY    ? DEVICE_DCN_CERT_READ(true)
                                  : DEVICE_DCN_CHAIN_READ();
}

static bool IS_KEY(int W) {
    return W == CERT_DCN_KEY;
}

static int CERT_FROM(const char *NAME) {
    for (int i = 0; i < CERT_COUNT; i++) {
        if (strcmp(NAME, CERT_NAMES[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static int RANDOM(void *C, unsigned char *O, size_t N) {
    (void)C;
    esp_fill_random(O, N);
    return 0;
}

/* CHANGE 2026-12-28: the end date is counted in UTC.
 * REASON: 19800 s for India was added in the code, wrong in every other time zone. */
static time_t TIME_FROM_UTC(struct tm *M) {
    struct tm G;
    M->tm_isdst = 0;
    time_t L = mktime(M);
    gmtime_r(&L, &G);
    G.tm_isdst = 0;
    return L + (L - mktime(&G));
}

static cJSON *CERT_JSON(int W) {
    char *P = FCC_CERT_LOAD(W);
    bool SELF_MADE = P == NULL && CERT_PLACES[W] == NULL;
    if (SELF_MADE && W == CERT_DCN && DEVICE_WEB_CERT() != NULL) {
        P = strdup(DEVICE_WEB_CERT());
    }
    cJSON *O = cJSON_CreateObject();
    char SUBJECT[160] = "";
    mbedtls_x509_crt X;
    cJSON_AddStringToObject(O, "NAME", CERT_NAMES[W]);
    cJSON_AddBoolToObject(O, "SET", P != NULL || (SELF_MADE && DEVICE_WEB_KEY() != NULL));
    cJSON_AddBoolToObject(O, "SELF_MADE", SELF_MADE); // by the device. The web server uses it, MQTT and HTTP do not
    cJSON_AddNumberToObject(O, "SIZE", P != NULL ? strlen(P) : 0);
    mbedtls_x509_crt_init(&X);
    if (P != NULL && !IS_KEY(W) && mbedtls_x509_crt_parse(&X, (const uint8_t *)P, strlen(P) + 1) == 0) {
        struct tm M = {
            .tm_year = X.valid_to.year - 1900,
            .tm_mon = X.valid_to.mon - 1,
            .tm_mday = X.valid_to.day,
            .tm_hour = X.valid_to.hour,
            .tm_min = X.valid_to.min,
            .tm_sec = X.valid_to.sec,
        };
        if (mbedtls_x509_dn_gets(SUBJECT, sizeof(SUBJECT), &X.subject) < 0) {
            SUBJECT[0] = '\0';
        }
        cJSON_AddNumberToObject(O, "EXPIRES", (double)TIME_FROM_UTC(&M));
    } else {
        cJSON_AddNullToObject(O, "EXPIRES");
    }
    cJSON_AddStringToObject(O, "SUBJECT", SUBJECT);
    mbedtls_x509_crt_free(&X);
    if (P != NULL && IS_KEY(W)) {
        memset(P, 0, strlen(P));
    }
    free(P);
    return O;
}

/* CHANGE 2026-12-30: the certificates of the cloud server and of the update have addresses of their own, with the right
 * of their page. .MORE of the address is the only name that it takes.
 * REASON: Czarai: an Admin may set the certificate for the update, but not the others. */
static bool IS_HERE(const DCN_ROUTE_t *R, int W) {
    return R->MORE != NULL ? strcmp(R->MORE, CERT_NAMES[W]) == 0 : W != CERT_CLOUD_CA && W != CERT_UPDATE_CA;
}

static esp_err_t CERT_GET(httpd_req_t *req) {
    cJSON *R = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(R, "CERTIFICATES");
    for (int i = 0; i < CERT_COUNT; i++) {
        if (IS_HERE(DCN_API_ROUTE(req), i)) {
            cJSON_AddItemToArray(A, CERT_JSON(i));
        }
    }
    return DCN_API_DATA(req, R);
}

/* The web server starts again with the new pair, after the answer. */
static void WEB_CERT_USE(void) {
    if (esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, WEB_CERT_CHANGED, NULL, 0, pdMS_TO_TICKS(1000)) !=
        ESP_OK) {
        ESP_LOGE("CERTIFICATES", "the new web certificate is used after the next restart");
    }
}

static void CERT_DELETE(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char V[24];
    int W = DCN_API_QUERY(C->QUERY, "NAME", V, sizeof(V)) ? CERT_FROM(V) : -1;
    if (W < 0 || !IS_HERE(C->ROUTE, W)) {
        DCN_REFUSE(A, 400, "NAME MUST BE %s",
                   C->ROUTE->MORE != NULL ? (const char *)C->ROUTE->MORE : "DCN_CERT, DCN_CA OR CLIENT_CA");
        return;
    }
    bool ALONE = CERT_PLACES[W] != NULL;
    esp_err_t r = ALONE ? CERT_FILE_DELETE(CERT_PLACES[W]) : DEVICE_DCN_CERT_DELETE();
    if (r == ESP_ERR_NOT_FOUND) {
        DCN_REFUSE(A, 404, "%s IS NOT STORED", CERT_NAMES[W]);
        return;
    }
    if (r != ESP_OK) {
        DCN_REFUSE(A, 500, "NOT DELETED: %s", esp_err_to_name(r));
        return;
    }
    strlcpy(A->FIELDS, ALONE ? CERT_NAMES[W] : "DCN_CERT, DCN_KEY, DCN_CA", sizeof(A->FIELDS));
    bool OPENED = W == CERT_CLIENT_CA && WEB_CHECK_OFF("CLIENT_CA was deleted");
    DCN_SAY(A, "%s",
            OPENED  ? "DELETED. CLIENT_CHECK IS OFF NOW, OPEN THE PAGE AGAIN"
            : ALONE ? "DELETED"
                    : "DELETED. THE DEVICE USES THE CERTIFICATE THAT IT MADE ITSELF");
    COMM_RELOAD();
    if (!ALONE || W == CERT_DCN_CA) {
        WEB_CERT_USE();
    }
}

static bool PEM_OK(int W, const char *TEXT) {
    size_t N = strlen(TEXT) + 1;
    int e;
    if (IS_KEY(W)) {
        mbedtls_pk_context P;
        mbedtls_pk_init(&P);
        e = mbedtls_pk_parse_key(&P, (const uint8_t *)TEXT, N, NULL, 0, RANDOM, NULL);
        mbedtls_pk_free(&P);
    } else {
        mbedtls_x509_crt X;
        mbedtls_x509_crt_init(&X);
        e = mbedtls_x509_crt_parse(&X, (const uint8_t *)TEXT, N);
        mbedtls_x509_crt_free(&X);
    }
    return e == 0;
}

/* false: the reason is in A. */
static bool CERT_CHECK(const DCN_ROUTE_t *R, const cJSON *V, DCN_ANSWER_t *A) {
    int W = CERT_FROM(V->string);
    if (W < 0 || !IS_HERE(R, W)) {
        DCN_REFUSE(A, 400, "%.40s IS NOT A CERTIFICATE OF THIS PAGE", V->string);
    } else if (!cJSON_IsString(V) || strlen(V->valuestring) < CERT_MIN || strlen(V->valuestring) > CERT_MAX) {
        DCN_REFUSE(A, 400, "%s MUST BE A TEXT WITH %d TO %d CHARACTERS", V->string, CERT_MIN, CERT_MAX);
    } else if (!PEM_OK(W, V->valuestring)) {
        DCN_REFUSE(A, 400, "%s MUST BE A PEM %s", V->string,
                   IS_KEY(W) ? "PRIVATE KEY WITHOUT PASSWORD" : "CERTIFICATE");
    }
    return A->STATUS < 400;
}

/* DCN_CERT and DCN_KEY come together, because one without the other would lock the web page. */
static bool PAIR_OK(const cJSON *C, const cJSON *K, DCN_ANSWER_t *A) {
    if (C == NULL && K == NULL) {
        return true;
    }
    if (C == NULL || K == NULL) {
        DCN_REFUSE(A, 400, "DCN_CERT AND DCN_KEY MUST BE SENT TOGETHER");
    } else if (!DEVICE_WEB_CERT_FITS(C->valuestring, K->valuestring)) {
        DCN_REFUSE(A, 400, "DCN_KEY DOES NOT BELONG TO DCN_CERT");
    }
    return A->STATUS < 400;
}

/* DCN_CA must have signed DCN_CERT. CERT: the new one or NULL, then the stored one counts. The dates are not looked at,
 * the clock may not be set yet. */
static bool ABOVE_OK(const cJSON *CA, const cJSON *CERT, DCN_ANSWER_t *A) {
    if (CA == NULL) {
        return true;
    }
    char *STORED = CERT == NULL ? DEVICE_DCN_CERT_READ(false) : NULL;
    const char *OWN = CERT != NULL ? CERT->valuestring : STORED;
    if (OWN == NULL) {
        DCN_REFUSE(A, 409, "DCN_CA NEEDS DCN_CERT AND DCN_KEY, STORE THEM FIRST OR TOGETHER");
        return false;
    }
    mbedtls_x509_crt X;
    mbedtls_x509_crt Y;
    uint32_t FLAGS = 0;
    mbedtls_x509_crt_init(&X);
    mbedtls_x509_crt_init(&Y);
    bool OK = mbedtls_x509_crt_parse(&X, (const uint8_t *)OWN, strlen(OWN) + 1) == 0 &&
              mbedtls_x509_crt_parse(&Y, (const uint8_t *)CA->valuestring, strlen(CA->valuestring) + 1) == 0;
    if (OK) {
        mbedtls_x509_crt_verify(&X, &Y, NULL, NULL, &FLAGS, NULL, NULL);
        OK = (FLAGS & MBEDTLS_X509_BADCERT_NOT_TRUSTED) == 0;
    }
    mbedtls_x509_crt_free(&X);
    mbedtls_x509_crt_free(&Y);
    free(STORED);
    if (!OK) {
        DCN_REFUSE(A, 400, "DCN_CA DID NOT SIGN DCN_CERT");
    }
    return OK;
}

/* POST /certificates/new-dcn: a new self-signed certificate of this device, in place of an uploaded one. */
static void CERT_NEW_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    (void)C;
    esp_err_t r = DEVICE_WEB_CERT_NEW();
    if (r == ESP_OK) {
        r = DEVICE_DCN_CERT_DELETE();
        r = r == ESP_ERR_NOT_FOUND ? ESP_OK : r;
    }
    if (r != ESP_OK) {
        DCN_REFUSE(A, 500, "NOT MADE: %s", esp_err_to_name(r));
        return;
    }
    A->STATUS = 201;
    strlcpy(A->FIELDS, "DCN_CERT, DCN_KEY", sizeof(A->FIELDS));
    DCN_SAY(A, "NEW CERTIFICATE MADE, OPEN THE PAGE AGAIN");
    COMM_RELOAD();
    WEB_CERT_USE();
}

static void CERT_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const cJSON *V;
    esp_err_t r = ESP_OK;
    if (C->METHOD[0] == 'D') {
        CERT_DELETE(C, A);
        return;
    }
    if (C->BODY == NULL || C->BODY->child == NULL) {
        DCN_REFUSE(A, 400, "THE CERTIFICATE IS MISSING IN THE REQUEST");
        return;
    }
    cJSON_ArrayForEach(V, C->BODY) { // all of them before the first is stored
        if (!CERT_CHECK(C->ROUTE, V, A)) {
            return;
        }
    }
    const cJSON *CERT = cJSON_GetObjectItemCaseSensitive(C->BODY, "DCN_CERT");
    const cJSON *KEY = cJSON_GetObjectItemCaseSensitive(C->BODY, "DCN_KEY");
    const cJSON *CA = cJSON_GetObjectItemCaseSensitive(C->BODY, "CLIENT_CA");
    const cJSON *ABOVE = cJSON_GetObjectItemCaseSensitive(C->BODY, "DCN_CA");
    const cJSON *OTHER = C->ROUTE->MORE != NULL ? C->BODY->child : NULL; // the only one of its page
    if (!PAIR_OK(CERT, KEY, A) || !ABOVE_OK(ABOVE, CERT, A)) {
        return;
    }
    if (CA != NULL) {
        r = CERT_FILE_WRITE(CERT_FILE_CLIENT_CA, CA->valuestring);
    }
    if (r == ESP_OK && OTHER != NULL) {
        r = CERT_FILE_WRITE(CERT_PLACES[CERT_FROM(OTHER->string)], OTHER->valuestring);
    }
    if (r == ESP_OK && CERT != NULL) {
        CERT_FILE_DELETE(CERT_FILE_DCN_CA); // it belongs to the old one
        r = DEVICE_DCN_CERT_SAVE(CERT->valuestring, KEY->valuestring);
    }
    if (r == ESP_OK && ABOVE != NULL) {
        r = CERT_FILE_WRITE(CERT_FILE_DCN_CA, ABOVE->valuestring);
    }
    if (r != ESP_OK) {
        DCN_REFUSE(A, 500, "NOT SAVED: %s", esp_err_to_name(r));
        return;
    }
    cJSON_ArrayForEach(V, C->BODY) {
        strlcat(A->FIELDS, A->FIELDS[0] != '\0' ? ", " : "", sizeof(A->FIELDS));
        strlcat(A->FIELDS, V->string, sizeof(A->FIELDS));
    }
    bool AGAIN = CERT != NULL || ABOVE != NULL || (CA != NULL && WEB_CHECK_ON());
    A->STATUS = 201;
    DCN_SAY(A, "%s", AGAIN ? "SAVED, OPEN THE PAGE AGAIN" : "SAVED");
    COMM_RELOAD();
    if (AGAIN) {
        WEB_CERT_USE();
    }
}

/* ==================== test buttons ==================== */
/* They use the saved settings, also while the topic is switched off, and run in the task of the jobs. */
static void TEST_ANSWER(DCN_ANSWER_t *A, bool OK, const char *TEXT) {
    if (OK) {
        DCN_SAY(A, "%s", TEXT);
    } else {
        DCN_REFUSE(A, 409, "%s", TEXT);
    }
}

static void MQTT_TEST_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char TEXT[80];
    (void)C;
    bool OK = MQTT_TEST(TEXT, sizeof(TEXT));
    TEST_ANSWER(A, OK, TEXT);
}

static void HTTP_TEST_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char TEXT[80];
    (void)C;
    bool OK = CLOUD_HTTP_TEST(TEXT, sizeof(TEXT));
    TEST_ANSWER(A, OK, TEXT);
}

static void CLOUD_TEST_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char TEXT[80];
    (void)C;
    bool OK = CLOUD_SERVER_TEST(TEXT, sizeof(TEXT));
    TEST_ANSWER(A, OK, TEXT);
}

void FCC_NETWORK_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/certificates",
         .PLACE = "CERTIFICATES",
         .GET = CERT_GET,
         .APPLY = CERT_APPLY,
         .METHODS = DCN_POST | DCN_DELETE,
         .MODULE = MODULE_CERTIFICATES},
        {.URI = "/cloud-server/certificate",
         .PLACE = "CLOUD_SERVER",
         .GET = CERT_GET,
         .APPLY = CERT_APPLY,
         .METHODS = DCN_POST | DCN_DELETE,
         .MODULE = MODULE_CLOUD_SERVER,
         .MORE = "CLOUD_CA"},
        {.URI = "/update/certificate",
         .PLACE = "UPDATE",
         .GET = CERT_GET,
         .APPLY = CERT_APPLY,
         .METHODS = DCN_POST | DCN_DELETE,
         .MODULE = MODULE_UPDATE,
         .MORE = "UPDATE_CA"},
        {.URI = "/certificates/new-dcn",
         .PLACE = "CERTIFICATES",
         .APPLY = CERT_NEW_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_CERTIFICATES},
        {.URI = "/mqtt/test",
         .PLACE = "MQTT",
         .APPLY = MQTT_TEST_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_MQTT,
         .JOB = true},
        {.URI = "/cloud-server/test",
         .PLACE = "CLOUD_SERVER",
         .APPLY = CLOUD_TEST_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_CLOUD_SERVER,
         .JOB = true},
        {.URI = "/http/test",
         .PLACE = "HTTP",
         .APPLY = HTTP_TEST_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_HTTP,
         .JOB = true},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
