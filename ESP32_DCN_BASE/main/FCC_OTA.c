/*
 * FCC_OTA.c - see FCC_OTA.h
 *
 * A web page file goes to the spare program slot first. Only after the checksum is right it is
 * copied over the running pages, so a broken upload cannot destroy them.
 *
 * CHANGE 2026-12-30: the device looks for a new version on a server, and installs it when somebody presses the button.
 * REASON: Czarai: "IN OTA UPDATE ADD FOR AUTO SEARCH", with the address of the server and its certificate.
 */
#include "HEAP_DEBUG.h"
#include "FCC_OTA.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <esp_app_desc.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_spiffs.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "mbedtls/sha256.h"
#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
#include "ETHERNET_CONFIGURATION.h"
#include "FCC_NETWORK.h"
#include "HTTP_SERVER.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "SETTINGS_TOPICS.h"

#define BLOCK 4096
typedef enum { O_IDLE, O_RECEIVING, O_VERIFYING, O_READY, O_REBOOTING, O_FAILED } STATE_t;
static const char *const NAMES[] = {"IDLE", "RECEIVING", "VERIFYING", "READY", "REBOOTING", "FAILED"};
static struct { STATE_t STATE; int PROGRESS; char MESSAGE[100]; } ST;
static volatile bool FACTS_OLD = true; // the flash must be read again for GET /update
static void SET(STATE_t S, int P, const char *T){ FACTS_OLD = true; ST.STATE = S; ST.PROGRESS = P; strlcpy(ST.MESSAGE, T, sizeof(ST.MESSAGE)); }

/* CHANGE 2026-12-28: a new firmware is confirmed only when its web server runs, otherwise at the next start the old
 * one comes back.
 * REASON: without web pages nobody could load another firmware. */
#define CONFIRM_AFTER_S 60
#define CONFIRM_TRIES 10

static void CONFIRM(void *arg) {
    static int TRIES;
    esp_timer_handle_t *T = arg;
    if (server == NULL && ++TRIES < CONFIRM_TRIES) {
        return; // looked at again after another minute
    }
    esp_timer_stop(*T);
    if (server == NULL) {
        ACTIVITY_LOG("ERROR", "SYSTEM", "The new firmware has no web server, back to the older one");
        ACTIVITY_LOG_RESTART_SOON("Back to the older firmware");
    } else if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        FACTS_OLD = true;
        ACTIVITY_LOG("SYSTEM", "SYSTEM", "This firmware is confirmed as working");
    }
}

static bool NOT_CONFIRMED(void) {
    esp_ota_img_states_t S;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &S) == ESP_OK &&
           S == ESP_OTA_IMG_PENDING_VERIFY;
}

void FCC_OTA_CONFIRM_LATER(void) {
    static esp_timer_handle_t T;
    const esp_timer_create_args_t A = {.callback = CONFIRM, .arg = &T, .name = "OTA_OK"};
    if (!NOT_CONFIRMED()) {
        return;
    }
    ESP_LOGW("UPDATE", "first start of this firmware, it is confirmed after %d s", CONFIRM_AFTER_S);
    if (esp_timer_create(&A, &T) != ESP_OK || esp_timer_start_periodic(T, CONFIRM_AFTER_S * 1000000ULL) != ESP_OK) {
        esp_ota_mark_app_valid_cancel_rollback();
    }
}

static const esp_partition_t *PAGES(void){ return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL); }

/* CHANGE 2026-12-29: what is read from the flash is kept until something changes.
 * REASON: the page asks every 5 s, and each reading of the update data stops both processors for a moment. */
static struct {
    bool CONFIRMED;
    const esp_partition_t *NEXT;
} FACTS;

static void FACTS_READ(void) {
    if (!FACTS_OLD) {
        return;
    }
    FACTS_OLD = false;
    FACTS.CONFIRMED = !NOT_CONFIRMED();
    FACTS.NEXT = esp_ota_get_next_update_partition(NULL);
}

/* What the last search found, see SEARCH. */
typedef enum { S_NEVER, S_NONE, S_NEWER, S_FAILED } SEARCH_STATE_t;
static struct {
    SEARCH_STATE_t STATE;
    int64_t AT;       // seconds since 1970, 0: the clock was not set
    char VERSION[24]; // the newest one of the server
    char NOTES[200];
    char WHY[80];
} FOUND;

static cJSON *FOUND_JSON(void) {
    static const char *const STATES[] = {"NEVER", "UP_TO_DATE", "NEWER", "FAILED"};
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "STATE", STATES[FOUND.STATE]);
    cJSON_AddNumberToObject(O, "AT", FOUND.AT);
    cJSON_AddStringToObject(O, "VERSION", FOUND.VERSION);
    cJSON_AddStringToObject(O, "NOTES", FOUND.NOTES);
    cJSON_AddStringToObject(O, "WHY", FOUND.WHY);
    return O;
}

const char *FCC_OTA_NEWER(void) {
    return FOUND.STATE == S_NEWER ? FOUND.VERSION : "";
}

static esp_err_t GET(httpd_req_t *req){
    FACTS_READ();
    const esp_partition_t *RUN = esp_ota_get_running_partition(), *NEXT = FACTS.NEXT;
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "STATE", NAMES[ST.STATE]);
    cJSON_AddNumberToObject(O, "PROGRESS", ST.PROGRESS);
    cJSON_AddStringToObject(O, "RUNNING_VERSION", esp_app_get_description()->version);
    cJSON_AddStringToObject(O, "RUNNING_PARTITION", RUN ? RUN->label : "");
    cJSON_AddBoolToObject(O, "CONFIRMED", FACTS.CONFIRMED);
    cJSON_AddStringToObject(O, "PROJECT", esp_app_get_description()->project_name); // a firmware file must have it too
    cJSON_AddNumberToObject(O, "WEB_SIZE", PAGES() != NULL ? PAGES()->size : 0);     // a web page file has this size
    cJSON_AddStringToObject(O, "NEXT_PARTITION", NEXT ? NEXT->label : "");
    cJSON_AddNumberToObject(O, "MAX_SIZE", NEXT ? NEXT->size : 0);
    cJSON_AddStringToObject(O, "MESSAGE", ST.MESSAGE);
    cJSON_AddItemToObject(O, "SEARCH", FOUND_JSON());
    return DCN_API_DATA(req, O);
}

/* The checked file is in FROM; now it replaces the pages. */
static esp_err_t COPY(const esp_partition_t *FROM, const esp_partition_t *TO, size_t N, uint8_t *B){
    esp_vfs_spiffs_unregister(NULL);
    esp_err_t r = esp_partition_erase_range(TO, 0, TO->size);
    for (size_t i = 0; r == ESP_OK && i < N; i += BLOCK){
        size_t L = N - i < BLOCK ? N - i : BLOCK;
        r = esp_partition_read(FROM, i, B, L);
        if (r == ESP_OK) r = esp_partition_write(TO, i, B, L);
        ST.PROGRESS = 50 + 50 * i / N;
        vTaskDelay(1);
    }
    /* CHANGE 2026-12-29: the new pages are opened at once.
     * REASON: until the restart a browser got the rescue page in place of the web pages. */
    INIT_SPIFFS();
    return r;
}

/* CHANGE 2026-12-30: writing a file is a function of its own.
 * REASON: a file comes from the browser or from the server with the updates, and both are checked the same way. */
typedef struct {
    bool FW; // false: web pages
    size_t SIZE;
    const char *HASH;                           // SHA-256, 64 characters
    int (*READ)(void *FROM, char *B, size_t N); // like httpd_req_recv
    void *FROM;
    const char *USER; // for the activity log
    size_t GOT;
} FILE_JOB_t;

/* NULL: there is a place for this file. STATUS: for the answer. */
static const char *PLACE_REFUSED(const FILE_JOB_t *F, int *STATUS) {
    const esp_partition_t *P = esp_ota_get_next_update_partition(NULL), *WEB = PAGES();
    *STATUS = 409;
    if (ST.STATE == O_RECEIVING || ST.STATE == O_VERIFYING || ST.STATE == O_REBOOTING) {
        return "ANOTHER UPDATE IS RUNNING";
    }
    if (NOT_CONFIRMED()) {
        return "THE NEW FIRMWARE IS NOT CONFIRMED YET, WAIT A MINUTE";
    }
    *STATUS = 501;
    if (P == NULL || WEB == NULL) {
        return "NO PLACE FOR AN UPDATE IN THE FLASH LAYOUT";
    }
    *STATUS = 413;
    if (F->SIZE == 0 || F->SIZE > P->size || (!F->FW && F->SIZE > WEB->size)) {
        return "FILE EMPTY OR TOO LARGE";
    }
    *STATUS = 400;
    return !F->FW && F->SIZE != WEB->size ? "NOT A storage.bin OF THIS DEVICE" : NULL; // it always fills the partition
}

/* Whole blocks, so a flash sector is erased once. */
static bool BLOCK_READ(FILE_JOB_t *F, uint8_t *B, size_t WANT) {
    size_t L = 0;
    for (int TRY = 0; L < WANT;) {
        int n = F->READ(F->FROM, (char *)B + L, WANT - L);
        if (n > 0) {
            L += n;
            TRY = 0;
        } else if (n != HTTPD_SOCK_ERR_TIMEOUT || ++TRY >= 4) {
            return false;
        }
    }
    return true;
}

static bool HASH_FITS(mbedtls_sha256_context *C, const char *HASH) {
    uint8_t SHA[32];
    char T[65];
    mbedtls_sha256_finish(C, SHA);
    for (int i = 0; i < 32; i++) {
        snprintf(T + 2 * i, 3, "%02x", SHA[i]);
    }
    return strcasecmp(T, HASH) == 0;
}

static const char *FIRMWARE_USE(const esp_partition_t *P) {
    esp_app_desc_t D;
    if (esp_ota_get_partition_description(P, &D) != ESP_OK ||
        strcmp(D.project_name, esp_app_get_description()->project_name) != 0) {
        return "FIRMWARE OF ANOTHER PROJECT";
    }
    esp_err_t r = esp_ota_set_boot_partition(P);
    return r != ESP_OK ? esp_err_to_name(r) : NULL;
}

/* B: BLOCK bytes. NULL: installed. Call PLACE_REFUSED before. */
static const char *FILE_WRITE(FILE_JOB_t *F, uint8_t *B) {
    const char *TYPE = F->FW ? "FIRMWARE" : "WEB_UI", *BAD = NULL;
    const esp_partition_t *P = esp_ota_get_next_update_partition(NULL);
    esp_ota_handle_t H = 0;
    esp_err_t r = ESP_OK;
    mbedtls_sha256_context C;
    mbedtls_sha256_init(&C);
    mbedtls_sha256_starts(&C, 0);
    SET(O_RECEIVING, 0, TYPE);
    if (F->FW) {
        r = esp_ota_begin(P, OTA_WITH_SEQUENTIAL_WRITES, &H);
    }
    while (r == ESP_OK && F->GOT < F->SIZE) {
        size_t L = F->SIZE - F->GOT < BLOCK ? F->SIZE - F->GOT : BLOCK;
        if (!BLOCK_READ(F, B, L)) {
            BAD = "UPLOAD INTERRUPTED";
            r = ESP_ERR_INVALID_SIZE;
            break;
        }
        mbedtls_sha256_update(&C, B, L);
        if (F->FW) {
            r = esp_ota_write(H, B, L);
        } else {
            r = esp_partition_erase_range(P, F->GOT, BLOCK);
            r = r == ESP_OK ? esp_partition_write(P, F->GOT, B, L) : r;
        }
        F->GOT += L;
        ST.PROGRESS = (int)((uint64_t)F->GOT * (F->FW ? 99 : 50) / F->SIZE);
    }
    if (r == ESP_OK) {
        SET(O_VERIFYING, ST.PROGRESS, "CHECKING THE FILE");
        if (!HASH_FITS(&C, F->HASH)) {
            BAD = "CHECKSUM WRONG";
            r = ESP_ERR_INVALID_CRC;
        }
    }
    mbedtls_sha256_free(&C);
    if (H != 0 && r != ESP_OK) {
        esp_ota_abort(H);
    } else if (H != 0) {
        BAD = esp_ota_end(H) != ESP_OK ? "NOT A FIRMWARE FOR THIS DEVICE" : FIRMWARE_USE(P);
    } else if (r == ESP_OK && COPY(P, PAGES(), F->SIZE, B) != ESP_OK) {
        BAD = "WEB PAGES NOT WRITTEN, UPLOAD THEM AGAIN";
    }
    if (BAD == NULL && r != ESP_OK) {
        BAD = r == ESP_ERR_OTA_VALIDATE_FAILED ? "NOT A FIRMWARE FOR THIS DEVICE" : esp_err_to_name(r);
    }
    ACTIVITY_LOGF(BAD ? "ERROR" : "CONFIG_CHANGE", F->USER, "Update %s, %u bytes: %s", TYPE, (unsigned)F->SIZE,
                  BAD ? BAD : F->FW ? "ready, restart needed" : "ready");
    if (BAD != NULL && F->FW) {
        esp_partition_erase_range(P, 0, BLOCK); // half a file must not look like a firmware
    }
    SET(BAD ? O_FAILED : O_READY, BAD ? 0 : 100,
        BAD ? BAD : F->FW ? "RESTART TO USE THE NEW FIRMWARE" : "THE NEW WEB PAGES ARE INSTALLED");
    return BAD;
}

static int FROM_BROWSER(void *FROM, char *B, size_t N) {
    return httpd_req_recv(FROM, B, N);
}

static esp_err_t UPLOAD(httpd_req_t *req){
    /* CHANGE 2026-12-28: one address for each kind of file, the user is in the activity log.
     * REASON: PROMPT.md part 5. */
    char HASH[65] = "";
    int STATUS = 400;
    FILE_JOB_t F = {.FW = strcmp(DCN_API_ROUTE(req)->MORE, "FIRMWARE") == 0,
                    .SIZE = req->content_len,
                    .HASH = HASH,
                    .READ = FROM_BROWSER,
                    .FROM = req,
                    .USER = DCN_API_USER(req)->USER_ID};
    bool NO_HASH = httpd_req_get_hdr_value_str(req, "X-File-SHA256", HASH, sizeof(HASH)) != ESP_OK || strlen(HASH) != 64;
    const char *BAD = NO_HASH ? "CHECKSUM X-File-SHA256 MISSING" : PLACE_REFUSED(&F, &STATUS);
    uint8_t *B = BAD == NULL ? MEMORY_GET(BLOCK) : NULL;
    if (BAD == NULL && B == NULL) {
        BAD = "NOT ENOUGH MEMORY";
        STATUS = 503;
    }
    if (BAD == NULL) {
        BAD = FILE_WRITE(&F, B);
        STATUS = 400;
    }
    esp_err_t r = BAD != NULL ? DCN_API_REFUSE_FILE(req, F.SIZE - F.GOT, B, B != NULL ? BLOCK : 0, STATUS, BAD)
                              : DCN_API_REPLY(req, 200, ST.MESSAGE);
    free(B);
    B = NULL;
    return r;
}

/* ==================== the server with the updates ==================== */
#define DESCRIPTION_MAX 2048
#define ADDRESS_MAX 256
#define WAIT_MS 15000
#define FIRST_SEARCH_S 120 // after the start, then the network is there
#define AFTER_FAIL_S 3600

typedef struct {
    esp_http_client_handle_t H;
    char *CA;
    int FLAGS; // what was wrong with the certificate of the server
} SERVER_t;

static void SERVER_CLOSE(SERVER_t *S) {
    if (S->H != NULL) {
        esp_http_client_close(S->H);
        esp_http_client_cleanup(S->H);
    }
    free(S->CA);
    memset(S, 0, sizeof(*S));
}

/* Keeps what was wrong with the certificate of the server, the result of the request does not say it. */
static esp_err_t ON_SERVER(esp_http_client_event_t *E) {
    int FLAGS = 0;
    if ((E->event_id == HTTP_EVENT_ERROR || E->event_id == HTTP_EVENT_DISCONNECTED) && E->data != NULL) {
        esp_tls_get_and_clear_last_error(E->data, NULL, &FLAGS);
        if (FLAGS != 0) {
            *(int *)E->user_data = FLAGS;
        }
    }
    return ESP_OK;
}

/* Opens URL. The length of the file, or -1 with the reason in WHY. SERVER_CLOSE in every case. */
static int64_t SERVER_OPEN(SERVER_t *S, const char *URL, char *WHY, size_t N) {
    S->CA = FCC_CERT_LOAD(CERT_UPDATE_CA);
    const esp_http_client_config_t C = {.url = URL,
                                        .event_handler = ON_SERVER,
                                        .user_data = &S->FLAGS,
                                        .timeout_ms = WAIT_MS,
                                        .buffer_size = 1024,
                                        .buffer_size_tx = 512,
                                        .disable_auto_redirect = true,
                                        .cert_pem = S->CA,
                                        .crt_bundle_attach = S->CA == NULL ? esp_crt_bundle_attach : NULL};
    S->H = esp_http_client_init(&C);
    if (S->H == NULL) {
        strlcpy(WHY, "ADDRESS NOT VALID OR NO MEMORY", N);
        return -1;
    }
    esp_err_t r = esp_http_client_open(S->H, 0);
    if (r != ESP_OK) {
        if (S->FLAGS != 0) {
            snprintf(WHY, N, "SERVER CERTIFICATE NOT ACCEPTED (0x%x)", (unsigned)S->FLAGS);
        } else {
            snprintf(WHY, N, "SERVER NOT REACHED: %s", esp_err_to_name(r));
        }
        return -1;
    }
    int64_t SIZE = esp_http_client_fetch_headers(S->H);
    int CODE = esp_http_client_get_status_code(S->H);
    if (CODE != 200) {
        snprintf(WHY, N, "SERVER ANSWERED %d", CODE);
        return -1;
    }
    return SIZE < 0 ? 0 : SIZE;
}

/* The description of the newest version, as in FCC_OTA.h. NULL: the reason is in WHY. */
static cJSON *DESCRIPTION_READ(const char *URL, char *WHY, size_t N) {
    SERVER_t S = {0};
    cJSON *D = NULL;
    char *T = NULL;
    int64_t SIZE = SERVER_OPEN(&S, URL, WHY, N);
    if (SIZE == 0 || SIZE > DESCRIPTION_MAX) {
        snprintf(WHY, N, "THE FILE OF THE SERVER MUST HAVE 1 TO %d BYTES", DESCRIPTION_MAX);
    } else if (SIZE > 0 && (T = MEMORY_GET(SIZE + 1)) == NULL) {
        strlcpy(WHY, "NOT ENOUGH MEMORY", N);
    } else if (SIZE > 0) {
        int GOT = esp_http_client_read_response(S.H, T, SIZE);
        D = GOT == SIZE ? cJSON_Parse(T) : NULL;
        if (D == NULL) {
            strlcpy(WHY, GOT == SIZE ? "THE FILE OF THE SERVER IS NOT JSON" : "SERVER STOPPED SENDING", N);
        }
    }
    SERVER_CLOSE(&S);
    free(T);
    return D;
}

/* "1.4.0" is higher than "1.3.12". Three numbers count, a letter in front does not. */
static bool HIGHER(const char *A, const char *B) {
    for (int i = 0; i < 3; i++) {
        char *END;
        A += strcspn(A, "0123456789");
        B += strcspn(B, "0123456789");
        unsigned long X = strtoul(A, &END, 10);
        A = END;
        unsigned long Y = strtoul(B, &END, 10);
        B = END;
        if (X != Y) {
            return X > Y;
        }
    }
    return false;
}

/* The description when the server has a newer version, else NULL. The result is in FOUND. */
static cJSON *SEARCH(void) {
    UPDATE_SET_t S;
    char WHY[sizeof(FOUND.WHY)] = "";
    cJSON *D = NULL;
    SETTINGS_GET(SET_UPDATE, &S);
    if (S.SERVER_URL[0] == '\0') {
        strlcpy(WHY, "SERVER_URL IS EMPTY", sizeof(WHY));
    } else if (!NETWORK_UP()) {
        strlcpy(WHY, "NO NETWORK", sizeof(WHY));
    } else {
        D = DESCRIPTION_READ(S.SERVER_URL, WHY, sizeof(WHY));
    }
    const char *VERSION = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(D, "VERSION"));
    const char *PROJECT = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(D, "PROJECT"));
    const char *NOTES = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(D, "NOTES"));
    if (D != NULL && (VERSION == NULL || PROJECT == NULL)) {
        strlcpy(WHY, "PROJECT OR VERSION IS MISSING IN THE FILE OF THE SERVER", sizeof(WHY));
    } else if (D != NULL && strcmp(PROJECT, esp_app_get_description()->project_name) != 0) {
        strlcpy(WHY, "THE SERVER HAS ANOTHER PROJECT", sizeof(WHY));
    }
    bool BAD = WHY[0] != '\0';
    bool NEWER = !BAD && HIGHER(VERSION, esp_app_get_description()->version);
    bool IS_NEW = NEWER && strcmp(VERSION, FOUND.VERSION) != 0;
    if (!BAD) { // after a failure the last answer stays
        strlcpy(FOUND.VERSION, VERSION, sizeof(FOUND.VERSION));
        strlcpy(FOUND.NOTES, NOTES != NULL ? NOTES : "", sizeof(FOUND.NOTES));
    }
    strlcpy(FOUND.WHY, WHY, sizeof(FOUND.WHY));
    FOUND.STATE = BAD ? S_FAILED : NEWER ? S_NEWER : S_NONE;
    FOUND.AT = CLOCK_VALID(time(NULL)) ? time(NULL) : 0;
    ESP_LOGI("UPDATE", "search: %s", BAD ? WHY : NEWER ? VERSION : "nothing newer");
    if (IS_NEW) {
        ACTIVITY_LOGF("SYSTEM", "SYSTEM", "Version %s is ready to install", VERSION);
    }
    if (!NEWER) {
        cJSON_Delete(D);
        D = NULL;
    }
    return D;
}

void FCC_OTA_SEARCH_WORK(void) {
    static uint32_t NEXT_S = FIRST_SEARCH_S;
    uint32_t NOW = esp_timer_get_time() / 1000000;
    UPDATE_SET_t S;
    if (NOW < NEXT_S) {
        return;
    }
    SETTINGS_GET(SET_UPDATE, &S);
    if (!S.AUTO_SEARCH || S.SERVER_URL[0] == '\0' || !NETWORK_UP()) {
        NEXT_S = NOW + 60; // only the settings are looked at again
        return;
    }
    cJSON_Delete(SEARCH());
    NEXT_S = NOW + (FOUND.STATE == S_FAILED ? AFTER_FAIL_S : S.SEARCH_HOURS * 3600);
}

static void SEARCH_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    (void)C;
    cJSON_Delete(SEARCH());
    if (FOUND.STATE == S_FAILED) {
        DCN_REFUSE(A, 409, "%s", FOUND.WHY);
        return;
    }
    DCN_SAY(A, FOUND.STATE == S_NEWER ? "VERSION %s IS READY TO INSTALL" : "THIS DEVICE HAS THE NEWEST VERSION",
            FOUND.VERSION);
    A->DATA = FOUND_JSON();
}

static int FROM_SERVER(void *FROM, char *B, size_t N) {
    int n = esp_http_client_read(FROM, B, N);
    return n == -ESP_ERR_HTTP_EAGAIN ? HTTPD_SOCK_ERR_TIMEOUT : n;
}

/* The address of a file: a full one, or a name beside the description. */
static bool ADDRESS_OF(const char *BASE, const char *NAME, char OUT[ADDRESS_MAX]) {
    if (strncmp(NAME, "https://", 8) == 0) {
        return strlcpy(OUT, NAME, ADDRESS_MAX) < ADDRESS_MAX;
    }
    const char *END = strrchr(BASE + 8, '/');
    int N = END != NULL ? END - BASE + 1 : (int)strlen(BASE);
    return strstr(NAME, "://") == NULL &&
           snprintf(OUT, ADDRESS_MAX, "%.*s%s%s", N, BASE, END != NULL ? "" : "/", NAME) < ADDRESS_MAX;
}

/* One file of the description: {"URL","SHA256","SIZE"}. true: installed, else the reason is in A. */
static bool FILE_GET(const cJSON *O, bool FW, const char *USER, DCN_ANSWER_t *A) {
    const char *NAME = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "URL"));
    const char *HASH = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "SHA256"));
    char URL[ADDRESS_MAX], WHY[80] = "";
    UPDATE_SET_t SET_NOW;
    SERVER_t S = {0};
    int STATUS = 409;
    SETTINGS_GET(SET_UPDATE, &SET_NOW);
    if (NAME == NULL || HASH == NULL || strlen(HASH) != 64 || !ADDRESS_OF(SET_NOW.SERVER_URL, NAME, URL)) {
        DCN_REFUSE(A, 409, "URL OR SHA256 IS MISSING OR WRONG IN THE FILE OF THE SERVER");
        return false;
    }
    int64_t SIZE = SERVER_OPEN(&S, URL, WHY, sizeof(WHY));
    FILE_JOB_t F = {.FW = FW, .SIZE = SIZE > 0 ? SIZE : 0, .HASH = HASH, .READ = FROM_SERVER, .FROM = S.H, .USER = USER};
    const char *BAD = SIZE < 0 ? WHY : PLACE_REFUSED(&F, &STATUS);
    uint8_t *B = BAD == NULL ? MEMORY_GET(BLOCK) : NULL;
    if (BAD == NULL) {
        BAD = B != NULL ? FILE_WRITE(&F, B) : "NOT ENOUGH MEMORY";
    }
    free(B);
    SERVER_CLOSE(&S);
    if (BAD != NULL) {
        DCN_REFUSE(A, STATUS, "%s: %s", FW ? "FIRMWARE" : "WEB PAGES", BAD);
    }
    return BAD == NULL;
}

/* The pages go first: they need the free program slot, and the firmware stays there afterwards. */
static void INSTALL_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    cJSON *D = SEARCH();
    if (D == NULL) {
        DCN_REFUSE(A, 409, "%s", FOUND.STATE == S_FAILED ? FOUND.WHY : "THIS DEVICE HAS THE NEWEST VERSION");
        return;
    }
    const cJSON *FW = cJSON_GetObjectItemCaseSensitive(D, "FIRMWARE");
    const cJSON *WEB = cJSON_GetObjectItemCaseSensitive(D, "WEB");
    if (FW == NULL) {
        DCN_REFUSE(A, 409, "FIRMWARE IS MISSING IN THE FILE OF THE SERVER");
    } else if ((WEB == NULL || FILE_GET(WEB, false, C->USER->USER_ID, A)) &&
               FILE_GET(FW, true, C->USER->USER_ID, A)) {
        A->RESTART = true;
        DCN_SAY(A, "VERSION %s IS INSTALLED, RESTART TO USE IT", FOUND.VERSION);
    }
    cJSON_Delete(D);
}

static void RESTART(DCN_ANSWER_t *A, const char *WHY) {
    if (ST.STATE != O_REBOOTING) {
        SET(O_REBOOTING, 100, "RESTARTING");
        ACTIVITY_LOG_RESTART_SOON(WHY);
    }
    DCN_SAY(A, "RESTARTING");
}

static void RESTART_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    (void)C;
    RESTART(A, "Restart from the web page");
}

void FCC_OTA_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/update", .PLACE = "UPDATE", .GET = GET, .MODULE = MODULE_UPDATE},
        {.URI = "/update/firmware", .PLACE = "UPDATE", .RAW = UPLOAD, .METHODS = DCN_POST, .MODULE = MODULE_UPDATE, .MORE = "FIRMWARE"},
        {.URI = "/update/web", .PLACE = "UPDATE", .RAW = UPLOAD, .METHODS = DCN_POST, .MODULE = MODULE_UPDATE, .MORE = "WEB_UI"},
        {.URI = "/update/search",
         .PLACE = "UPDATE",
         .APPLY = SEARCH_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_UPDATE,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
        {.URI = "/update/install",
         .PLACE = "UPDATE",
         .APPLY = INSTALL_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_UPDATE,
         .JOB = true},
        {.URI = "/device/restart", .PLACE = "DEVICE", .APPLY = RESTART_APPLY, .METHODS = DCN_POST, .MODULE = MODULE_DEVICE,
         .RIGHT = RIGHT_CONTROL},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
