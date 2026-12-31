/*
 * CLOUD_REMOTE.c - see CLOUD_REMOTE.h
 *
 * The API functions want the request of the ESP-IDF web server. This file makes one without a socket: reading gives the
 * body of the cloud request, and what is sent goes into a text. It needs the private header of the web server, so check
 * it when ESP-IDF is changed (written for 5.3.1).
 */
#include "CLOUD_REMOTE.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_log.h>
#include "esp_httpd_priv.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "DCN_API.h"
#include "HEAP_DEBUG.h"
#include "HTTP_SERVER.h"

#undef TAG
#define TAG "CLOUD_REMOTE"
#define WAIT_MS 15000
#define LOCK_MS 20000
#define LATE_MS 180000
#define IDS 16 // changes that are not run again when they come twice
#define ID_MAX 40
#define OUT_FIRST 2048
#if BOARD_HAS_PSRAM
#define OUT_MAX (64 * 1024)
#else
#define OUT_MAX (12 * 1024)
#endif

typedef struct {
    httpd_handle_t SERVER;
    int METHOD;
    char URI[HTTPD_MAX_URI_LEN + 1];
    char *BODY; // NULL: none
    size_t BODY_LEN, BODY_AT;
    AUTH_CONTEXT_t USER;
    char *OUT; // the whole answer with its head
    size_t GOT, SIZE;
    bool TOO_LONG;
    volatile bool STOP; // nobody waits any more: do not start
    SemaphoreHandle_t DONE;
} JOB_t;
typedef struct {
    httpd_req_t REQ;
    struct httpd_req_aux AUX;
    struct sock_db SOCKET;
} PARTS_t;

static SemaphoreHandle_t LOCK; // protects all below
static JOB_t *LATE;            // the web server still has it
static TickType_t LATE_SINCE;
static char SEEN[IDS][ID_MAX + 1];
static int SEEN_NEXT;
static JOB_t *NOW; // web server task only

/* ==================== in the task of the web server ==================== */
static int ON_SEND(httpd_handle_t SERVER, int FD, const char *DATA, size_t N, int FLAGS) {
    (void)SERVER;
    (void)FD;
    (void)FLAGS;
    if (NOW->GOT + N + 1 > NOW->SIZE) {
        size_t SIZE = NOW->SIZE == 0 ? OUT_FIRST : NOW->SIZE;
        while (SIZE < NOW->GOT + N + 1) {
            SIZE *= 2;
        }
        char *T = SIZE <= OUT_MAX ? MEMORY_GET(SIZE) : NULL;
        if (T == NULL) {
            NOW->TOO_LONG = true;
            return HTTPD_SOCK_ERR_FAIL;
        }
        if (NOW->OUT != NULL) {
            memcpy(T, NOW->OUT, NOW->GOT);
            free(NOW->OUT);
        }
        NOW->OUT = T;
        NOW->SIZE = SIZE;
    }
    memcpy(NOW->OUT + NOW->GOT, DATA, N);
    NOW->GOT += N;
    NOW->OUT[NOW->GOT] = '\0';
    return N;
}

static int ON_RECEIVE(httpd_handle_t SERVER, int FD, char *TO, size_t N, int FLAGS) {
    (void)SERVER;
    (void)FD;
    (void)FLAGS;
    size_t LEFT = NOW->BODY_LEN - NOW->BODY_AT;
    N = N < LEFT ? N : LEFT;
    if (N > 0) {
        memcpy(TO, NOW->BODY + NOW->BODY_AT, N);
        NOW->BODY_AT += N;
    }
    return N;
}

static void HANDLE(JOB_t *J) {
    const struct httpd_data *H = J->SERVER;
    PARTS_t *P = MEMORY_GET(sizeof(*P));
    struct resp_hdr *HEADERS = calloc(H->config.max_resp_headers, sizeof(*HEADERS));
    if (P != NULL && HEADERS != NULL) {
        const char *QUERY = strchr(J->URI, '?');
        P->SOCKET = (struct sock_db){.fd = -1, .handle = J->SERVER, .send_fn = ON_SEND, .recv_fn = ON_RECEIVE};
        P->AUX.sd = &P->SOCKET;
        P->AUX.remaining_len = J->BODY_LEN;
        P->AUX.status = (char *)HTTPD_200;
        P->AUX.content_type = (char *)HTTPD_TYPE_TEXT;
        P->AUX.resp_hdrs = HEADERS;
        if (QUERY != NULL) {
            P->AUX.url_parse_res.field_set = 1 << UF_QUERY;
            P->AUX.url_parse_res.field_data[UF_QUERY].off = QUERY + 1 - J->URI;
            P->AUX.url_parse_res.field_data[UF_QUERY].len = strlen(QUERY + 1);
        }
        P->REQ.handle = J->SERVER;
        P->REQ.method = J->METHOD;
        P->REQ.content_len = J->BODY_LEN;
        P->REQ.aux = &P->AUX;
        memcpy((char *)P->REQ.uri, J->URI, sizeof(J->URI));
        NOW = J;
        DCN_API_REMOTE(&P->REQ, &J->USER);
        NOW = NULL;
    }
    free(HEADERS);
    free(P);
}

static void WORK(void *ARG) {
    JOB_t *J = ARG;
    if (!J->STOP) {
        HANDLE(J);
    }
    xSemaphoreGive(J->DONE);
}

/* ==================== in the task that asks ==================== */
static void JOB_FREE(JOB_t *J) {
    if (J == NULL) {
        return;
    }
    if (J->BODY != NULL) {
        memset(J->BODY, 0, J->BODY_LEN); // it may hold a password
        cJSON_free(J->BODY);
    }
    if (J->DONE != NULL) {
        vSemaphoreDelete(J->DONE);
    }
    free(J->OUT);
    free(J);
}

/* LOCK is taken. false: an old request still waits in the web server. */
static bool LATE_DONE(void) {
    if (LATE != NULL && xSemaphoreTake(LATE->DONE, 0) != pdTRUE) {
        if (xTaskGetTickCount() - LATE_SINCE < pdMS_TO_TICKS(LATE_MS)) {
            return false;
        }
        ESP_LOGE(TAG, "the web server never answered, its request is given up"); // it was started again meanwhile
        LATE = NULL; // not freed, because it could still come
    }
    JOB_FREE(LATE);
    LATE = NULL;
    return true;
}

/* LOCK is taken. NULL: J has its answer. Else the reason, and J belongs to nobody here any more. */
static const char *RUN(JOB_t *J, int *STATUS) {
    *STATUS = 503;
    J->SERVER = server;
    J->DONE = xSemaphoreCreateBinary();
    if (!LATE_DONE()) {
        JOB_FREE(J);
        return "BUSY, TRY AGAIN";
    }
    if (J->SERVER == NULL || J->DONE == NULL || httpd_queue_work(J->SERVER, WORK, J) != ESP_OK) {
        JOB_FREE(J);
        return "THE WEB SERVER OF THE DEVICE IS NOT READY";
    }
    if (xSemaphoreTake(J->DONE, pdMS_TO_TICKS(WAIT_MS)) != pdTRUE) {
        J->STOP = true;
        LATE = J;
        LATE_SINCE = xTaskGetTickCount();
        *STATUS = 504;
        return "NO ANSWER IN TIME. READ THE STATE BEFORE YOU TRY AGAIN";
    }
    if (J->TOO_LONG || J->OUT == NULL) {
        *STATUS = J->TOO_LONG ? 413 : 503;
        const char *WHY = J->TOO_LONG ? "THE ANSWER IS TOO LONG FOR THE CLOUD, READ IT IN PARTS" : "NOT ENOUGH MEMORY";
        JOB_FREE(J);
        return WHY;
    }
    return NULL;
}

/* Joins the parts of a "chunked" answer in place. */
static void JOIN(char *BODY) {
    char *TO = BODY, *END;
    for (const char *P = BODY;; P += 2) {
        size_t N = strtoul(P, &END, 16);
        if (N == 0 || strncmp(END, "\r\n", 2) != 0 || strlen(END + 2) < N) {
            break;
        }
        P = END + 2;
        memmove(TO, P, N);
        TO += N;
        P += N;
    }
    *TO = '\0';
}

/* Status, kind and body of the answer in OUT. NULL: not an answer. */
static char *ANSWER_PARTS(char *OUT, int *STATUS, bool *JSON) {
    char *BODY = strstr(OUT, "\r\n\r\n");
    if (BODY == NULL || sscanf(OUT, "HTTP/1.1 %d", STATUS) != 1) {
        return NULL;
    }
    BODY[2] = '\0'; // the head ends here
    BODY += 4;
    *JSON = strstr(OUT, "Content-Type: application/json") != NULL;
    if (strstr(OUT, "Transfer-Encoding: chunked") != NULL) {
        JOIN(BODY);
    }
    return BODY;
}

static bool TAKE(void) {
    static StaticSemaphore_t PLACE;
    static portMUX_TYPE FIRST = portMUX_INITIALIZER_UNLOCKED;
    taskENTER_CRITICAL(&FIRST);
    if (LOCK == NULL) {
        LOCK = xSemaphoreCreateMutexStatic(&PLACE);
    }
    taskEXIT_CRITICAL(&FIRST);
    return xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_MS)) == pdTRUE;
}

char *CLOUD_REMOTE_READ(const char *PATH) {
    JOB_t *J = MEMORY_GET(sizeof(*J));
    char *T = NULL;
    int STATUS;
    bool IS_JSON;
    if (J == NULL) {
        return NULL;
    }
    J->METHOD = HTTP_GET;
    snprintf(J->URI, sizeof(J->URI), "%s%s", DCN_API_BASE, PATH);
    strlcpy(J->USER.USER_ID, "CLOUD", sizeof(J->USER.USER_ID));
    memset(J->USER.RIGHTS, RIGHT_VIEW, sizeof(J->USER.RIGHTS));
    if (!TAKE()) {
        JOB_FREE(J);
        return NULL;
    }
    const char *BAD = RUN(J, &STATUS);
    if (BAD == NULL) {
        const char *BODY = ANSWER_PARTS(J->OUT, &STATUS, &IS_JSON);
        cJSON *A = BODY != NULL && STATUS == 200 ? cJSON_Parse(BODY) : NULL;
        const cJSON *DATA = cJSON_GetObjectItemCaseSensitive(A, "DATA");
        T = DATA != NULL ? cJSON_PrintUnformatted(DATA) : NULL;
        cJSON_Delete(A);
        JOB_FREE(J);
    } else {
        ESP_LOGW(TAG, "%s not read: %s", PATH, BAD);
    }
    xSemaphoreGive(LOCK);
    return T;
}

static bool ID_OK(const char *ID) {
    size_t N = strlen(ID);
    for (size_t i = 0; i < N; i++) {
        if (!isalnum((uint8_t)ID[i]) && strchr("_-.:", ID[i]) == NULL) {
            return false;
        }
    }
    return N >= 1 && N <= ID_MAX;
}

static char *ANSWER(const char *ID, int STATUS, const char *BODY, bool IS_JSON) {
    char *TEXT = NULL;
    char *T = NULL;
    if (!IS_JSON) {
        cJSON *S = cJSON_CreateString(BODY);
        TEXT = cJSON_PrintUnformatted(S);
        cJSON_Delete(S);
        BODY = TEXT;
    }
    size_t N = BODY != NULL ? strlen(BODY) + ID_MAX + 48 : 0;
    T = N > 0 ? MEMORY_GET(N) : NULL;
    if (T != NULL) {
        snprintf(T, N, "\"id\":\"%s\",\"status\":%d,\"body\":%s", ID, STATUS, BODY[0] != '\0' ? BODY : "null");
    }
    cJSON_free(TEXT);
    return T;
}

static char *REFUSED(const char *ID, int STATUS, const char *WHY) {
    char T[200];
    snprintf(T, sizeof(T), "{\"STATUS\":\"ERROR\",\"ERROR\":{\"CODE\":\"CLOUD\",\"REASON\":\"%s\"}}", WHY);
    ESP_LOGW(TAG, "request %s refused: %d %s", ID, STATUS, WHY);
    return ANSWER(ID, STATUS, T, true);
}

/* LOCK is taken. true: this change was here already. */
static bool TWICE(const char *ID) {
    for (int i = 0; i < IDS; i++) {
        if (strcmp(SEEN[i], ID) == 0) {
            return true;
        }
    }
    strlcpy(SEEN[SEEN_NEXT], ID, sizeof(SEEN[0]));
    SEEN_NEXT = (SEEN_NEXT + 1) % IDS;
    return false;
}

static int METHOD_OF(const char *NAME) {
    static const struct {
        const char *NAME;
        int METHOD;
    } ALL[] = {{"GET", HTTP_GET}, {"POST", HTTP_POST}, {"PUT", HTTP_PUT}, {"DELETE", HTTP_DELETE}};
    for (size_t i = 0; i < sizeof(ALL) / sizeof(ALL[0]); i++) {
        if (strcmp(ALL[i].NAME, NAME) == 0) {
            return ALL[i].METHOD;
        }
    }
    return -1;
}

static const char *TEXT_OF(const cJSON *O, const char *KEY) {
    const cJSON *I = cJSON_GetObjectItemCaseSensitive(O, KEY);
    return cJSON_IsString(I) ? I->valuestring : "";
}

/* LOCK is taken. J is given away. */
static char *RUN_ANSWER(JOB_t *J, const char *ID, const char *END_USER) {
    int STATUS;
    bool IS_JSON = false;
    char WHO[sizeof(J->USER.USER_ID)];
    char WHAT[80];
    strlcpy(WHO, J->USER.USER_ID, sizeof(WHO));
    snprintf(WHAT, sizeof(WHAT), "%s %.*s", http_method_str(J->METHOD),
             (int)strcspn(J->URI + strlen(DCN_API_BASE), "?"), J->URI + strlen(DCN_API_BASE));
    bool CHANGE = J->METHOD != HTTP_GET;
    const char *BAD = RUN(J, &STATUS);
    char *BODY = BAD == NULL ? ANSWER_PARTS(J->OUT, &STATUS, &IS_JSON) : NULL;
    char *T = BAD != NULL    ? REFUSED(ID, STATUS, BAD)
              : BODY != NULL ? ANSWER(ID, STATUS, BODY, IS_JSON)
                             : REFUSED(ID, 500, "NO ANSWER");
    if (BAD == NULL) {
        JOB_FREE(J);
    }
    if (CHANGE) {
        ACTIVITY_LOGF("CLOUD_REQUEST", WHO, "%s: %d, for %.40s", WHAT, STATUS, END_USER[0] != '\0' ? END_USER : "-");
    }
    return T;
}

char *CLOUD_REMOTE_RUN(const cJSON *R, const char *REMOTE_USER) {
    const char *ID = TEXT_OF(R, "id");
    const char *PATH = TEXT_OF(R, "path");
    const cJSON *BODY = cJSON_GetObjectItemCaseSensitive(R, "body");
    int METHOD = METHOD_OF(TEXT_OF(R, "method"));
    if (!ID_OK(ID)) {
        return REFUSED("", 400, "id MUST HAVE 1 TO 40 LETTERS, DIGITS OR _ - . :");
    }
    if (METHOD < 0 || PATH[0] != '/' || strpbrk(PATH, " \r\n") != NULL ||
        strlen(PATH) + sizeof(DCN_API_BASE) > HTTPD_MAX_URI_LEN) {
        return REFUSED(ID, 400, "method OR path IS WRONG");
    }
    JOB_t *J = MEMORY_GET(sizeof(*J));
    if (J == NULL) {
        return REFUSED(ID, 503, "NOT ENOUGH MEMORY");
    }
    if (REMOTE_USER[0] == '\0' || !USERS_REMOTE(REMOTE_USER, &J->USER)) {
        JOB_FREE(J);
        return REFUSED(ID, 403, REMOTE_USER[0] == '\0' ? "REMOTE ACCESS IS SWITCHED OFF ON THE DEVICE"
                                                       : "REMOTE_USER OF THE DEVICE CANNOT LOG IN");
    }
    J->METHOD = METHOD;
    snprintf(J->URI, sizeof(J->URI), "%s%s", DCN_API_BASE, PATH);
    J->BODY = BODY != NULL && !cJSON_IsNull(BODY) ? cJSON_PrintUnformatted(BODY) : NULL;
    J->BODY_LEN = J->BODY != NULL ? strlen(J->BODY) : 0;
    if (!TAKE()) {
        JOB_FREE(J);
        return REFUSED(ID, 503, "BUSY, TRY AGAIN");
    }
    char *T;
    if (METHOD != HTTP_GET && TWICE(ID)) {
        JOB_FREE(J);
        T = REFUSED(ID, 409, "A REQUEST WITH THIS id WAS HERE ALREADY, IT IS NOT RUN AGAIN");
    } else {
        T = RUN_ANSWER(J, ID, TEXT_OF(R, "user"));
    }
    xSemaphoreGive(LOCK);
    return T;
}
