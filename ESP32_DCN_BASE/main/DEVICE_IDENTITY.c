/*
 * DEVICE_IDENTITY.c
 *
 * See DEVICE_IDENTITY.h. DEVICE_IDENTITY_INIT() runs once in app_main, before the other tasks start.
 * After that the texts do not change, so the readers need no lock.
 */
#include "HEAP_DEBUG.h"
#include "DEVICE_IDENTITY.h"
#include "LOGO.h"
#include "APP_DEVICE.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <bootloader_random.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <nvs.h>

#include <mbedtls/ecp.h>
#include <mbedtls/pk.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/x509_crt.h>

#include <nvs.h>
#include <nvs_flash.h>

#include "CERT_FILES.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"

#define TAG           "DEVICE_IDENTITY"
#define NVS_SPACE     "DEVICE_ID"
#define PEM_SIZE      1200
#define VALID_FROM    "20260101000000"
#define VALID_TO      "20551231235959"            // the clock may be wrong at the first start, so fixed dates

static char SETUP_CODE[11];
static char HOTSPOT_PASSWORD[13];
static char *WEB_CERT;
static char *WEB_KEY;

static int RANDOM(void *CTX, unsigned char *OUT, size_t N){
    (void)CTX;
    esp_fill_random(OUT, N);
    return 0;
}

/* Text without signs that look alike (0 O 1 I L). */
static void RANDOM_TEXT(char *OUT, size_t SIZE){
    static const char SIGNS[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    for (size_t i = 0; i + 1 < SIZE; i++){
        OUT[i] = SIGNS[esp_random() % (sizeof(SIGNS) - 1)];
    }
    OUT[SIZE - 1] = '\0';
}

/* The saved text, or a new one that is saved. */
static esp_err_t TEXT_GET(const char *KEY, char *OUT, size_t SIZE){
    if (READ_BLOB_TO_NVS(NVS_SPACE, KEY, OUT, SIZE) == ESP_OK && memchr(OUT, '\0', SIZE) == OUT + SIZE - 1){
        return ESP_OK;
    }
    RANDOM_TEXT(OUT, SIZE);
    return STORE_BLOB_TO_NVS(NVS_SPACE, KEY, OUT, SIZE);
}

/* Self-signed certificate with a P-256 key. */
static int CERT_MAKE(char *CERT, char *KEY){
    mbedtls_pk_context PK;
    mbedtls_x509write_cert CRT;
    uint8_t MAC[6] = {0};
    uint8_t SERIAL[16];
    uint8_t IP[4] = {192, 168, 4, 1};
    char NAME[64];

    esp_efuse_mac_get_default(MAC);
    snprintf(NAME, sizeof(NAME), "CN=DCN-%02X%02X%02X%02X%02X%02X,O=DCN", MAC[0], MAC[1], MAC[2], MAC[3], MAC[4], MAC[5]);
    esp_fill_random(SERIAL, sizeof(SERIAL));
    SERIAL[0] = (SERIAL[0] & 0x7F) | 0x40;                                    // a positive number that is not 0

    mbedtls_x509_san_list ADDRESS = {
        .node = {.type = MBEDTLS_X509_SAN_IP_ADDRESS, .san.unstructured_name = {.p = IP, .len = sizeof(IP)}},
    };
    mbedtls_x509_san_list HOST = {
        .node = {.type = MBEDTLS_X509_SAN_DNS_NAME, .san.unstructured_name = {.p = (unsigned char *)"dcn.local", .len = 9}},
        .next = &ADDRESS,
    };

    mbedtls_pk_init(&PK);
    mbedtls_x509write_crt_init(&CRT);
    mbedtls_x509write_crt_set_version(&CRT, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&CRT, MBEDTLS_MD_SHA256);

    int r = mbedtls_pk_setup(&PK, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY));
    if (r == 0) r = mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(PK), RANDOM, NULL);
    if (r == 0) r = mbedtls_x509write_crt_set_subject_name(&CRT, NAME);
    if (r == 0) r = mbedtls_x509write_crt_set_issuer_name(&CRT, NAME);
    if (r == 0) r = mbedtls_x509write_crt_set_serial_raw(&CRT, SERIAL, sizeof(SERIAL));
    if (r == 0) r = mbedtls_x509write_crt_set_validity(&CRT, VALID_FROM, VALID_TO);
    if (r == 0) r = mbedtls_x509write_crt_set_basic_constraints(&CRT, 0, -1);
    if (r == 0) r = mbedtls_x509write_crt_set_subject_alternative_name(&CRT, &HOST);
    if (r == 0){
        mbedtls_x509write_crt_set_subject_key(&CRT, &PK);
        mbedtls_x509write_crt_set_issuer_key(&CRT, &PK);
        r = mbedtls_x509write_crt_pem(&CRT, (unsigned char *)CERT, PEM_SIZE, RANDOM, NULL);
    }
    if (r == 0) r = mbedtls_pk_write_key_pem(&PK, (unsigned char *)KEY, PEM_SIZE);

    mbedtls_x509write_crt_free(&CRT);
    mbedtls_pk_free(&PK);
    return r;
}

/* A saved text of any length. The caller frees it. NULL: nothing usable is saved. */
static char *PEM_READ(const char *KEY) {
    size_t N = NVS_BLOB_SIZE(NVS_SPACE, KEY);
    char *T = N > 1 ? MEMORY_GET(N) : NULL;
    if (T != NULL && (READ_BLOB_TO_NVS(NVS_SPACE, KEY, T, N) != ESP_OK || memchr(T, '\0', N) == NULL || T[0] == '\0')) {
        mbedtls_platform_zeroize(T, N);
        free(T);
        T = NULL;
    }
    return T;
}

static void PEM_FREE(char **T) {
    if (*T != NULL) {
        mbedtls_platform_zeroize(*T, strlen(*T));
        free(*T);
        *T = NULL;
    }
}

bool DEVICE_WEB_CERT_FITS(const char *CERT, const char *KEY) {
    mbedtls_x509_crt C;
    mbedtls_pk_context K;
    if (CERT == NULL || KEY == NULL) {
        return false;
    }
    mbedtls_x509_crt_init(&C);
    mbedtls_pk_init(&K);
    bool OK = mbedtls_x509_crt_parse(&C, (const uint8_t *)CERT, strlen(CERT) + 1) == 0 &&
              mbedtls_pk_parse_key(&K, (const uint8_t *)KEY, strlen(KEY) + 1, NULL, 0, RANDOM, NULL) == 0 &&
              mbedtls_pk_check_pair(&C.pk, &K, RANDOM, NULL) == 0;
    mbedtls_x509_crt_free(&C);
    mbedtls_pk_free(&K);
    return OK;
}

static esp_err_t SELF_MADE_SAVE(const char *CERT, const char *KEY) {
    esp_err_t e = STORE_BLOB_TO_NVS(NVS_SPACE, "WEB_CERT", CERT, strlen(CERT) + 1);
    return e == ESP_OK ? STORE_BLOB_TO_NVS(NVS_SPACE, "WEB_KEY", KEY, strlen(KEY) + 1) : e;
}

esp_err_t DEVICE_WEB_CERT_NEW(void) {
    char *CERT = MEMORY_GET(PEM_SIZE);
    char *KEY = MEMORY_GET(PEM_SIZE);
    esp_err_t e = ESP_ERR_NO_MEM;
    if (CERT != NULL && KEY != NULL) {
        int r = CERT_MAKE(CERT, KEY);
        if (r != 0) {
            ESP_LOGE(TAG, "certificate not made: -0x%04x", (unsigned)-r);
        }
        e = r == 0 ? SELF_MADE_SAVE(CERT, KEY) : ESP_FAIL;
    }
    free(CERT);
    PEM_FREE(&KEY);
    if (e == ESP_OK) {
        ESP_LOGI(TAG, "new web certificate made");
    }
    return e;
}

/* The file has the certificate, this line, and the key. One file, so they always belong together. */
#define KEY_LINE "\n#KEY\n"

esp_err_t DEVICE_DCN_CERT_SAVE(const char *CERT, const char *KEY) {
    size_t N = strlen(CERT) + strlen(KEY) + sizeof(KEY_LINE);
    char *T = MEMORY_GET(N);
    if (T == NULL) {
        return ESP_ERR_NO_MEM;
    }
    snprintf(T, N, "%s" KEY_LINE "%s", CERT, KEY);
    esp_err_t r = CERT_FILE_WRITE(CERT_FILE_DCN, T);
    PEM_FREE(&T);
    return r;
}

esp_err_t DEVICE_DCN_CERT_DELETE(void) {
    CERT_FILE_DELETE(CERT_FILE_DCN_CA); // belongs to it
    return CERT_FILE_DELETE(CERT_FILE_DCN);
}

char *DEVICE_DCN_CERT_READ(bool KEY) {
    char *T = CERT_FILE_READ(CERT_FILE_DCN);
    char *MIDDLE = T != NULL ? strstr(T, KEY_LINE) : NULL;
    char *OUT = NULL;
    if (MIDDLE != NULL) {
        *MIDDLE = '\0';
        const char *PART = KEY ? MIDDLE + sizeof(KEY_LINE) - 1 : T;
        size_t N = strlen(PART) + 1;
        OUT = MEMORY_GET(N);
        if (OUT != NULL) {
            memcpy(OUT, PART, N);
        }
        mbedtls_platform_zeroize(MIDDLE + 1, strlen(MIDDLE + 1));
    }
    free(T);
    return OUT;
}

char *DEVICE_DCN_CHAIN_READ(void) {
    char *CERT = DEVICE_DCN_CERT_READ(false);
    char *CA = CERT != NULL ? CERT_FILE_READ(CERT_FILE_DCN_CA) : NULL;
    if (CA == NULL) {
        return CERT;
    }
    size_t N = strlen(CERT) + strlen(CA) + 2;
    char *OUT = MEMORY_GET(N);
    if (OUT != NULL) {
        snprintf(OUT, N, "%s\n%s", CERT, CA);
        free(CERT);
    }
    free(CA);
    return OUT != NULL ? OUT : CERT;
}

/* CHANGE 2026-12-28: a pair of any length, and it must fit together.
 * REASON: own certificates can be uploaded. After a power cut between the two writes they may not fit. */
esp_err_t DEVICE_WEB_CERT_LOAD(void) {
    esp_err_t e = ESP_OK;
    PEM_FREE(&WEB_CERT);
    PEM_FREE(&WEB_KEY);
    WEB_CERT = DEVICE_DCN_CHAIN_READ();
    WEB_KEY = DEVICE_DCN_CERT_READ(true);
    if (DEVICE_WEB_CERT_FITS(WEB_CERT, WEB_KEY)) {
        ESP_LOGI(TAG, "the uploaded DCN certificate is used");
        return ESP_OK;
    }
    for (int i = 0; i < 2; i++) {
        PEM_FREE(&WEB_CERT);
        PEM_FREE(&WEB_KEY);
        WEB_CERT = PEM_READ("WEB_CERT");
        WEB_KEY = PEM_READ("WEB_KEY");
        if (DEVICE_WEB_CERT_FITS(WEB_CERT, WEB_KEY)) {
            return ESP_OK;
        }
        if (i == 0) {
            e = DEVICE_WEB_CERT_NEW();
        }
    }
    return e != ESP_OK ? e : ESP_FAIL;
}

esp_err_t DEVICE_LOGIN_KEY(uint8_t KEY[DEVICE_LOGIN_KEY_LEN], bool MAKE_NEW){
    if (!MAKE_NEW && READ_BLOB_TO_NVS(NVS_SPACE, "LOGIN_KEY", KEY, DEVICE_LOGIN_KEY_LEN) == ESP_OK){
        return ESP_OK;
    }
    esp_fill_random(KEY, DEVICE_LOGIN_KEY_LEN);
    return STORE_BLOB_TO_NVS(NVS_SPACE, "LOGIN_KEY", KEY, DEVICE_LOGIN_KEY_LEN);
}

esp_err_t DEVICE_IDENTITY_INIT(void){
    uint8_t KEY[DEVICE_LOGIN_KEY_LEN];

    bootloader_random_enable();                   // real random numbers while the radio is still off
    esp_err_t r = TEXT_GET("SETUP_CODE", SETUP_CODE, sizeof(SETUP_CODE));
    esp_err_t e = TEXT_GET("AP_PASSWORD", HOTSPOT_PASSWORD, sizeof(HOTSPOT_PASSWORD));
    if (r == ESP_OK) r = e;
    e = DEVICE_LOGIN_KEY(KEY, false);
    if (r == ESP_OK) r = e;
    e = DEVICE_WEB_CERT_LOAD();
    if (r == ESP_OK) r = e;
    bootloader_random_disable();

    mbedtls_platform_zeroize(KEY, sizeof(KEY));
    if (r != ESP_OK) ESP_LOGE(TAG, "device secrets not complete or not saved: %s", esp_err_to_name(r));
    return r;
}

const char *DEVICE_SETUP_CODE(void){
    return SETUP_CODE;
}

const char *DEVICE_HOTSPOT_PASSWORD(void){
    return HOTSPOT_PASSWORD;
}

const char *DEVICE_WEB_CERT(void){
    return WEB_CERT && WEB_CERT[0] ? WEB_CERT : NULL;
}

const char *DEVICE_WEB_KEY(void){
    return WEB_KEY && WEB_KEY[0] ? WEB_KEY : NULL;
}

/* TODO: CONFIRM how the first user gets these two texts. Here: on the USB port only, until an admin is saved.
 * printf and not ESP_LOG, because the web monitor and the log files copy everything that ESP_LOG writes. */
void DEVICE_SETUP_SHOW(void){
    printf("\n*** FIRST START: hotspot password %s, setup code %s ***\n\n", HOTSPOT_PASSWORD, SETUP_CODE);
}

/* ==================== factory reset ==================== */
#define RESET_KEY "RESET"
#define SERIAL_KEY "SERIAL"
#define SPACES_MAX 16

esp_err_t DEVICE_FACTORY_RESET_REQUEST(void) {
    const uint8_t MARK = 1;
    DEVICE_SET_t D;
    SETTINGS_GET(SET_DEVICE, &D);
    esp_err_t r = STORE_BLOB_TO_NVS(NVS_SPACE, SERIAL_KEY, D.SERIAL_NUMBER, sizeof(D.SERIAL_NUMBER));
    return r == ESP_OK ? STORE_BLOB_TO_NVS(NVS_SPACE, RESET_KEY, &MARK, sizeof(MARK)) : r;
}

/* The names of all parts of the NVS except the one of this file. */
static int SPACES(char LIST[SPACES_MAX][NVS_NS_NAME_MAX_SIZE]) {
    nvs_iterator_t I = NULL;
    int N = 0;
    for (esp_err_t r = nvs_entry_find(NVS_DEFAULT_PART_NAME, NULL, NVS_TYPE_ANY, &I); r == ESP_OK;
         r = nvs_entry_next(&I)) {
        nvs_entry_info_t E;
        bool KNOWN = nvs_entry_info(I, &E) != ESP_OK || strcmp(E.namespace_name, NVS_SPACE) == 0;
        for (int i = 0; i < N; i++) {
            KNOWN = KNOWN || strcmp(LIST[i], E.namespace_name) == 0;
        }
        if (!KNOWN && N < SPACES_MAX) {
            strlcpy(LIST[N++], E.namespace_name, NVS_NS_NAME_MAX_SIZE);
        }
    }
    nvs_release_iterator(I);
    return N;
}

void DEVICE_FACTORY_RESET_RUN(void) {
    static const char *const OWN[] = {"LOGIN_KEY", "WEB_CERT", "WEB_KEY"}; // new ones are made
    char LIST[SPACES_MAX][NVS_NS_NAME_MAX_SIZE];
    if (!NVS_SAVED(NVS_SPACE, RESET_KEY)) {
        return;
    }
    int N = SPACES(LIST);
    ESP_LOGW(TAG, "factory reset, %d parts of the storage are deleted", N);
    for (int i = 0; i < N; i++) {
        nvs_handle_t H;
        if (nvs_open(LIST[i], NVS_READWRITE, &H) != ESP_OK || nvs_erase_all(H) != ESP_OK || nvs_commit(H) != ESP_OK) {
            ESP_LOGE(TAG, "%s not deleted, tried again at the next start", LIST[i]);
            return;
        }
        nvs_close(H);
    }
    for (size_t i = 0; i < sizeof(OWN) / sizeof(OWN[0]); i++) {
        ERASE_KEY_FROM_NVS(NVS_SPACE, OWN[i]);
    }
    if (LOGO_DELETE_ALL() != ESP_OK || DEVICE_STORE_ERASE() != ESP_OK || CERT_FILES_ERASE() != ESP_OK) {
        ESP_LOGE(TAG, "logos, devices or certificates not deleted, tried again at the next start");
        return;
    }
    ERASE_KEY_FROM_NVS(NVS_SPACE, RESET_KEY);
}

void DEVICE_FACTORY_RESET_END(void) {
    char SERIAL[SERIAL_NUMBER_LEN + 1] = "";
    SETTINGS_RESULT_t R;
    JSON_WHY_t WHY;
    if (!NVS_SAVED(NVS_SPACE, SERIAL_KEY) || NVS_SAVED(NVS_SPACE, RESET_KEY)) {
        return;
    }
    READ_BLOB_TO_NVS(NVS_SPACE, SERIAL_KEY, SERIAL, sizeof(SERIAL));
    SERIAL[sizeof(SERIAL) - 1] = '\0';
    if (SERIAL[0] != '\0') {
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "SERIAL_NUMBER", SERIAL);
        esp_err_t r = SETTINGS_CHANGE(SET_DEVICE, O, &R, &WHY);
        cJSON_Delete(O);
        if (r != ESP_OK) {
            ESP_LOGE(TAG, "serial number not written back: %s", esp_err_to_name(r));
            return;
        }
    }
    ERASE_KEY_FROM_NVS(NVS_SPACE, SERIAL_KEY);
}
