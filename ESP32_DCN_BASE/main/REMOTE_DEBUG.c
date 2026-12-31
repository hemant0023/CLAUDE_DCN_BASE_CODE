/*
 * REMOTE_DEBUG.c - see REMOTE_DEBUG.h
 */
#include "HEAP_DEBUG.h"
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
#include "DCN_API.h"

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
static const char *const NAMES[] = {"ERROR", "WARNING", "INFO", "DEBUG", "VERBOSE"};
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

/* CHANGE 2026-12-28: no frames are shortened any more.
 * REASON: the filter was for the password frame of a dispenser and would cut Modbus frames of slave 42. */
void REMOTE_DEBUG_BUS(const char *PORT, bool TX, const uint8_t *DATA, int LENGTH){
    if (!SET.ENABLED || !DATA) return;
    PUT(TX ? 'T' : 'R', 'I', PORT, DATA, LENGTH);
}

/* CHANGE 2026-12-28: the values come from the settings topic DEBUG.
 * REASON: one settings table, see SETTINGS_API.c. */
void REMOTE_DEBUG_SET(bool ENABLED, char LEVEL){
    SET.LEVEL = LEVEL;
    SET.ENABLED = ENABLED;
}

esp_err_t REMOTE_DEBUG_INIT(void){
    if (RING) return ESP_OK;
    RING_SIZE = 400;
    RING = heap_caps_calloc(RING_SIZE, sizeof(LINE_t), MALLOC_CAP_SPIRAM);
    if (!RING){ RING_SIZE = 24; RING = MEMORY_GET((size_t)(RING_SIZE) * (sizeof(LINE_t))); }        // no PSRAM
    if (!RING) return ESP_ERR_NO_MEM;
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

/* CHANGE 2026-12-28: filter by port, level and text, and all lines as a file.
 * REASON: SETTINGS.md, FILTER. */
typedef struct {
    uint32_t AFTER;
    int LEVEL;
    char PORT[10];
    char TEXT[40];
} FILTER_t;

/* false: the reason was sent. */
static bool FILTER_READ(httpd_req_t *req, FILTER_t *F) {
    char Q[200] = "";
    char V[12];
    memset(F, 0, sizeof(*F));
    httpd_req_get_url_query_str(req, Q, sizeof(Q));
    F->AFTER = DCN_API_QUERY(Q, "AFTER", V, sizeof(V)) ? strtoul(V, NULL, 10) : 0;
    F->LEVEL = sizeof(LEVELS) - 2;
    DCN_API_QUERY(Q, "PORT", F->PORT, sizeof(F->PORT));
    DCN_API_QUERY(Q, "TEXT", F->TEXT, sizeof(F->TEXT));
    if (!DCN_API_QUERY(Q, "LEVEL", V, sizeof(V)) || V[0] == '\0') {
        return true;
    }
    for (int i = 0; i < (int)(sizeof(NAMES) / sizeof(NAMES[0])); i++) {
        if (strcmp(NAMES[i], V) == 0) {
            F->LEVEL = i;
            return true;
        }
    }
    DCN_API_REPLY(req, 400, "LEVEL MUST BE ERROR, WARNING, INFO, DEBUG OR VERBOSE");
    return false;
}

/* The bytes of L as text: a log line as it is, bytes of a port as "01 03 ...". O has room for 3 * DATA_MAX. */
static void DATA_TEXT(const LINE_t *L, char *O, size_t SIZE) {
    int N = 0;
    O[0] = '\0';
    if (L->KIND == 'L') {
        snprintf(O, SIZE, "%.*s", L->LENGTH, (const char *)L->DATA);
        return;
    }
    for (int i = 0; i < L->LENGTH && N < (int)SIZE - 4; i++) {
        N += snprintf(O + N, SIZE - N, i > 0 ? " %02X" : "%02X", L->DATA[i]);
    }
}

static bool FILTER_FITS(const FILTER_t *F, const LINE_t *L, const char *TEXT) {
    bool PORT = F->PORT[0] == '\0' || strcasecmp(F->PORT, L->KIND == 'L' ? "LOG" : L->PORT) == 0;
    return PORT && LEVEL_NO(L->LEVEL) <= F->LEVEL && (F->TEXT[0] == '\0' || strcasestr(TEXT, F->TEXT) != NULL);
}

/* false: the line is not there any more. */
static bool LINE_COPY(uint32_t SEQ, LINE_t *L) {
    portENTER_CRITICAL(&MUX);
    *L = RING[SEQ % RING_SIZE];
    portEXIT_CRITICAL(&MUX);
    return L->SEQ == SEQ;
}

/* The numbers of the lines that are there: from OUT[0] to before OUT[1]. */
static void LINES_THERE(uint32_t OUT[2]) {
    portENTER_CRITICAL(&MUX);
    OUT[1] = NEXT_SEQ;
    portEXIT_CRITICAL(&MUX);
    OUT[0] = OUT[1] > RING_SIZE ? OUT[1] - RING_SIZE : 1;
}

typedef struct {
    LINE_t LINE;
    char TEXT[DATA_MAX * 3 + 4];
    char OUT[DATA_MAX * 3 + 200];
} WORK_t;

/* One line as a JSON object in W->OUT. */
static void LINE_JSON(WORK_t *W, bool COMMA) {
    const LINE_t *L = &W->LINE;
    const int SIZE = sizeof(W->OUT);
    char *O = W->OUT;
    bool LOG = L->KIND == 'L';
    int N = snprintf(O, SIZE, "%s{\"SEQ\":%lu,\"MS\":%lu,\"KIND\":\"%s\",\"LEVEL\":\"%s\"", COMMA ? "," : "",
                     (unsigned long)L->SEQ, (unsigned long)L->MS, LOG ? "LOG" : "BUS", NAMES[LEVEL_NO(L->LEVEL)]);
    if (LOG) {
        /* "I (1234) TAG: text" */
        const char *T = W->TEXT;
        const char *NAME = strstr(T, ") ");
        const char *REST = NAME != NULL ? strstr(NAME, ": ") : NULL;
        if (T[0] != '\0' && T[1] == ' ' && T[2] == '(' && REST != NULL) {
            N += snprintf(O + N, SIZE - N, ",\"TAG\":\"");
            N = ADD_TEXT(O, N, SIZE, NAME + 2, REST - NAME - 2);
            N += snprintf(O + N, SIZE - N, "\"");
            T = REST + 2;
        }
        N += snprintf(O + N, SIZE - N, ",\"TEXT\":\"");
        N = ADD_TEXT(O, N, SIZE, T, strlen(T));
    } else {
        N += snprintf(O + N, SIZE - N, ",\"PORT\":\"%s\",\"DIR\":\"%s\",\"BYTES\":%u,\"HEX\":\"%s", L->PORT,
                      L->KIND == 'T' ? "TX" : "RX", L->FULL, W->TEXT);
    }
    snprintf(O + N, SIZE - N, "\"}");
}

static esp_err_t GET(httpd_req_t *req) {
    FILTER_t F;
    uint32_t THERE[2];
    if (!FILTER_READ(req, &F)) {
        return ESP_OK;
    }
    WORK_t *W = MEMORY_GET(sizeof(*W));
    if (W == NULL || RING == NULL) {
        free(W);
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    LINES_THERE(THERE);
    uint32_t AFTER = F.AFTER >= THERE[1] ? 0 : F.AFTER; // the device restarted
    uint32_t SEQ = AFTER + 1 > THERE[0] ? AFTER + 1 : THERE[0];
    uint32_t LOST = AFTER > 0 ? SEQ - AFTER - 1 : 0;
    int SENT = 0;
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t r = httpd_resp_sendstr_chunk(
        req, "{\"STATUS\":\"OK\",\"MESSAGE\":\"\",\"SAVED\":true,\"RESTART\":false,\"DATA\":{\"LINES\":[");
    for (; SEQ < THERE[1] && SENT < LINES_PER_REPLY && r == ESP_OK; SEQ++) {
        if (!LINE_COPY(SEQ, &W->LINE)) {
            continue; // overwritten meanwhile
        }
        DATA_TEXT(&W->LINE, W->TEXT, sizeof(W->TEXT));
        if (FILTER_FITS(&F, &W->LINE, W->TEXT)) {
            LINE_JSON(W, SENT++ > 0);
            r = httpd_resp_sendstr_chunk(req, W->OUT);
        }
    }
    snprintf(W->OUT, sizeof(W->OUT), "],\"ENABLED\":%s,\"LEVEL\":\"%s\",\"NEXT\":%lu,\"LOST\":%lu}}",
             SET.ENABLED ? "true" : "false", NAMES[LEVEL_NO(SET.LEVEL)], (unsigned long)(SEQ - 1), (unsigned long)LOST);
    r = r == ESP_OK ? httpd_resp_sendstr_chunk(req, W->OUT) : r;
    r = r == ESP_OK ? httpd_resp_sendstr_chunk(req, NULL) : r;
    free(W);
    return r;
}

static esp_err_t FILE_GET(httpd_req_t *req) {
    FILTER_t F;
    uint32_t THERE[2];
    esp_err_t r = ESP_OK;
    if (!FILTER_READ(req, &F)) {
        return ESP_OK;
    }
    WORK_t *W = MEMORY_GET(sizeof(*W));
    if (W == NULL || RING == NULL) {
        free(W);
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    LINES_THERE(THERE);
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=DEBUG.txt");
    for (uint32_t SEQ = THERE[0]; SEQ < THERE[1] && r == ESP_OK; SEQ++) {
        const LINE_t *L = &W->LINE;
        if (!LINE_COPY(SEQ, &W->LINE)) {
            continue;
        }
        DATA_TEXT(L, W->TEXT, sizeof(W->TEXT));
        if (!FILTER_FITS(&F, L, W->TEXT)) {
            continue;
        }
        if (L->KIND == 'L') {
            snprintf(W->OUT, sizeof(W->OUT), "%10lu ms  %s\r\n", (unsigned long)L->MS, W->TEXT);
        } else {
            snprintf(W->OUT, sizeof(W->OUT), "%10lu ms  %s %s %u bytes: %s\r\n", (unsigned long)L->MS, L->PORT,
                     L->KIND == 'T' ? "TX" : "RX", L->FULL, W->TEXT);
        }
        r = httpd_resp_sendstr_chunk(req, W->OUT);
    }
    r = r == ESP_OK ? httpd_resp_sendstr_chunk(req, NULL) : r;
    free(W);
    return r;
}

void REMOTE_DEBUG_HTTP_REGISTER(void){
    static const DCN_ROUTE_t R[] = {
        {.URI = "/debug/lines", .PLACE = "DEBUG", .GET = GET, .MODULE = MODULE_DEBUG},
        {.URI = "/debug/file", .PLACE = "DEBUG", .GET = FILE_GET, .MODULE = MODULE_DEBUG},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
