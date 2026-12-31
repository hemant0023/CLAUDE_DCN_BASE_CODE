/*
 * REMOTE_DEBUG.c - see REMOTE_DEBUG.h
 */
#include "REMOTE_DEBUG.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "FCC_API.h"
#include "JSON_HELPER.h"

#define DATA_MAX 200
#define LINES_PER_REPLY 80

typedef struct {
    uint32_t SEQ, MS;
    char     KIND;              // 'L' log, 'T' sent, 'R' received
    char     LEVEL;             // E W I D V
    char     PORT[10];
    uint16_t LENGTH, FULL;      // bytes kept, bytes on the line
    uint8_t  DATA[DATA_MAX];
} LINE_t;

static LINE_t *RING;
static uint32_t RING_SIZE, NEXT_SEQ = 1;
static portMUX_TYPE MUX = portMUX_INITIALIZER_UNLOCKED;
static volatile struct { bool ENABLED; char LEVEL; } SET = {false, 'I'};
static vprintf_like_t OLD_PRINT;

static const char LEVELS[] = "EWIDV";
static const char *const NAMES[] = {"ERROR", "WARN", "INFO", "DEBUG", "VERBOSE"};
static int LEVEL_NO(char C){ const char *P = C ? strchr(LEVELS, C) : NULL; return P ? P - LEVELS : 2; }

static void PUT(char KIND, char LEVEL, const char *PORT, const void *DATA, int LENGTH){
    if (!RING || LENGTH <= 0) return;
    int KEEP = LENGTH < DATA_MAX ? LENGTH : DATA_MAX;
    uint32_t MS = esp_timer_get_time() / 1000;
    portENTER_CRITICAL_SAFE(&MUX);
    LINE_t *L = &RING[NEXT_SEQ % RING_SIZE];
    L->SEQ = NEXT_SEQ++;
    L->MS = MS; L->KIND = KIND; L->LEVEL = LEVEL; L->LENGTH = KEEP; L->FULL = LENGTH;
    strlcpy(L->PORT, PORT, sizeof(L->PORT));
    memcpy(L->DATA, DATA, KEEP);
    portEXIT_CRITICAL_SAFE(&MUX);
}

static bool SECRET(const char *T){
    static const char *const WORDS[] = {"passw", "pswd", "token", "secret", "bearer", "authorization:", "jwt", "private key", "credential", "\"key", "otp"};
    for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++) if (strcasestr(T, WORDS[i])) return true;
    return false;
}

/* Every ESP_LOGx of the firmware passes here, in the task that logs. */
static int PRINT_HOOK(const char *F, va_list A){
    if (SET.ENABLED && !xPortInIsrContext()){
        char T[DATA_MAX];
        va_list B; va_copy(B, A);
        int n = vsnprintf(T, sizeof(T), F, B);
        va_end(B);
        char *P = T;
        if (n > 0){
            if (*P == '\033'){ char *M = strchr(P, 'm'); if (M) P = M + 1; }                 // colour code
            char *E = strpbrk(P, "\033\r\n"); if (E) *E = '\0';
            char L = *P && P[1] == ' ' && strchr(LEVELS, *P) ? *P : 'I';
            if (*P && LEVEL_NO(L) <= LEVEL_NO(SET.LEVEL) && !SECRET(P)) PUT('L', L, "", P, strlen(P));
        }
    }
    return OLD_PRINT ? OLD_PRINT(F, A) : vprintf(F, A);
}

/* 0x5C sets a dispenser password: only their head is kept. */
static bool SECRET_FRAME(const uint8_t *D, int N){ return N > 4 && D[0] == 0x2A && D[3] == 0x5C; }

void REMOTE_DEBUG_BUS(const char *PORT, bool TX, const uint8_t *DATA, int LENGTH){
    if (!SET.ENABLED || !DATA) return;
    if (SECRET_FRAME(DATA, LENGTH)) LENGTH = 4;
    PUT(TX ? 'T' : 'R', 'I', PORT, DATA, LENGTH);
}

typedef struct { uint8_t ENABLED; char LEVEL; } SAVED_t;
static const SAVED_t STANDARD = {false, 'I'};                        // until something is saved

esp_err_t REMOTE_DEBUG_INIT(void){
    if (RING) return ESP_OK;
    RING_SIZE = 400;
    RING = heap_caps_calloc(RING_SIZE, sizeof(LINE_t), MALLOC_CAP_SPIRAM);
    if (!RING){ RING_SIZE = 24; RING = calloc(RING_SIZE, sizeof(LINE_t)); }        // no PSRAM
    if (!RING) return ESP_ERR_NO_MEM;
    SAVED_t S = {0};
    if (READ_BLOB_TO_NVS("SYS_NVS", "REMOTE_DEBUG", &S, sizeof(S)) == ESP_OK){ SET.ENABLED = S.ENABLED == 1; SET.LEVEL = LEVELS[LEVEL_NO(S.LEVEL)]; }
    OLD_PRINT = esp_log_set_vprintf(PRINT_HOOK);
    return ESP_OK;
}

/* ---- web ------------------------------------------------------------------ */
static int ADD_TEXT(char *O, int N, int SIZE, const char *T, int LEN){
    for (int i = 0; i < LEN && N < SIZE - 8; i++){
        uint8_t C = T[i];
        if (C == '"' || C == '\\'){ O[N++] = '\\'; O[N++] = C; }
        else O[N++] = C >= 32 && C < 127 ? C : '?';
    }
    return N;
}

static esp_err_t GET(httpd_req_t *req){
    char Q[40] = "", V[12];
    httpd_req_get_url_query_str(req, Q, sizeof(Q));
    uint32_t AFTER = FCC_API_QUERY(Q, "AFTER", V, sizeof(V)) ? strtoul(V, NULL, 10) : 0;
    enum { SIZE = DATA_MAX * 3 + 200 };
    char *O = malloc(SIZE);
    LINE_t *L = malloc(sizeof(LINE_t));
    if (!O || !L || !RING){ free(O); free(L); return FCC_API_REPLY(req, 503, "NOT ENOUGH MEMORY"); }
    portENTER_CRITICAL(&MUX);
    uint32_t END = NEXT_SEQ;
    portEXIT_CRITICAL(&MUX);
    if (AFTER >= END) AFTER = 0;                                                   // the device restarted
    uint32_t FIRST = END > RING_SIZE ? END - RING_SIZE : 1, FROM = AFTER + 1, LOST = 0;
    if (FROM < FIRST){ LOST = AFTER ? FIRST - FROM : 0; FROM = FIRST; }
    uint32_t TO = END - FROM > LINES_PER_REPLY ? FROM + LINES_PER_REPLY : END;
    const bool DEFAULTS = FCC_API_DEFAULTS(req);
    const SAVED_t V_ = DEFAULTS ? STANDARD : (SAVED_t){SET.ENABLED, SET.LEVEL};
    httpd_resp_set_type(req, "application/json");
    snprintf(O, SIZE, "{\"SAVED\":%s,\"REMOTE_DEBUG\":{\"ENABLED\":%s,\"LEVEL\":\"%s\",\"NEXT\":%lu,\"LOST\":%lu,\"LINES\":[", !DEFAULTS && NVS_SAVED("SYS_NVS", "REMOTE_DEBUG") ? "true" : "false", V_.ENABLED ? "true" : "false", NAMES[LEVEL_NO(V_.LEVEL)], (unsigned long)(TO - 1), (unsigned long)LOST);
    esp_err_t r = httpd_resp_sendstr_chunk(req, O);
    bool ANY = false;
    for (uint32_t s = FROM; s < TO && r == ESP_OK; s++){
        portENTER_CRITICAL(&MUX);
        *L = RING[s % RING_SIZE];
        portEXIT_CRITICAL(&MUX);
        if (L->SEQ != s) continue;                                                 // overwritten meanwhile
        int n = snprintf(O, SIZE, "%s{\"SEQ\":%lu,\"MS\":%lu,\"KIND\":\"%s\",\"LEVEL\":\"%s\"", ANY ? "," : "", (unsigned long)s, (unsigned long)L->MS, L->KIND == 'L' ? "LOG" : "BUS", NAMES[LEVEL_NO(L->LEVEL)]);
        ANY = true;
        if (L->KIND == 'L'){
            /* "I (1234) TAG: text" */
            char *T = (char *)L->DATA; T[L->LENGTH < DATA_MAX ? L->LENGTH : DATA_MAX - 1] = '\0';
            char *TAG = strstr(T, ") "), *TXT = TAG ? strstr(TAG, ": ") : NULL;
            if (T[1] == ' ' && T[2] == '(' && TXT){
                n += snprintf(O + n, SIZE - n, ",\"TAG\":\"");
                n = ADD_TEXT(O, n, SIZE, TAG + 2, TXT - TAG - 2);
                n += snprintf(O + n, SIZE - n, "\"");
                T = TXT + 2;
            }
            n += snprintf(O + n, SIZE - n, ",\"TEXT\":\"");
            n = ADD_TEXT(O, n, SIZE, T, strlen(T));
        } else {
            n += snprintf(O + n, SIZE - n, ",\"PORT\":\"%s\",\"DIR\":\"%s\",\"BYTES\":%u,\"HEX\":\"", L->PORT, L->KIND == 'T' ? "TX" : "RX", L->FULL);
            for (int i = 0; i < L->LENGTH; i++) n += snprintf(O + n, SIZE - n, i ? " %02X" : "%02X", L->DATA[i]);
        }
        snprintf(O + n, SIZE - n, "\"}");
        r = httpd_resp_sendstr_chunk(req, O);
    }
    if (r == ESP_OK) r = httpd_resp_sendstr_chunk(req, "]}}");
    if (r == ESP_OK) r = httpd_resp_sendstr_chunk(req, NULL);
    free(O); free(L);
    return r;
}

static esp_err_t APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    cJSON *R = cJSON_Parse(C->BODY), *O = cJSON_GetObjectItem(R, "REMOTE_DEBUG");
    int K = -1;
    JSON_WHY_t WHY;
    SAVED_t S = {SET.ENABLED, SET.LEVEL};
    bool ON = S.ENABLED;
    if (!cJSON_IsObject(O)) strlcpy(WHY.TEXT, R ? "REMOTE_DEBUG IS MISSING" : "THE REQUEST IS NOT VALID JSON", sizeof(WHY.TEXT));
    bool OK = cJSON_IsObject(O) && JSON_FIELD_BOOL(O, "ENABLED", &ON, &WHY) && JSON_FIELD_CHOICE(O, "LEVEL", NAMES, 5, &K, &WHY);
    if (OK && K >= 0) S.LEVEL = LEVELS[K];
    S.ENABLED = ON;
    cJSON_Delete(R);
    if (!OK){ strlcpy(MSG, WHY.TEXT, N); return ESP_ERR_INVALID_ARG; }
    SET.LEVEL = S.LEVEL; SET.ENABLED = S.ENABLED;
    esp_err_t r = STORE_BLOB_TO_NVS("SYS_NVS", "REMOTE_DEBUG", &S, sizeof(S));
    snprintf(MSG, N, "REMOTE DEBUG %s", S.ENABLED ? "ON" : "OFF");
    return r;
}

void REMOTE_DEBUG_HTTP_REGISTER(httpd_handle_t server){
    static const FCC_ROUTE_t R[] = {{.URI = "/REMOTE_DEBUG", .GET = GET, .APPLY = APPLY, .METHODS = FCC_POST, .PERMISSION = PERM_SYSTEM_CONFIGURATION, .ADMIN_GET = true}};
    FCC_API_REGISTER(server, R, 1);
}
