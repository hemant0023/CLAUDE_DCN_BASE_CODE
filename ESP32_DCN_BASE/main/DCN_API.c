/*
 * DCN_API.c - see DCN_API.h
 */
#include "DCN_API.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "GLOBAL_VARIABLE.h"
#include "HEAP_DEBUG.h"
#include "UPDATE_QUEUE.h"
#include "USERS_AUTH_API.h"

#define MAX_ROUTES 120
#if BOARD_HAS_PSRAM
#define BODY_MAX (32 * 1024) // a large logic program
#else
#define BODY_MAX (12 * 1024)
#endif
#define FILE_THROW_AWAY (8 * 1024 * 1024) // same for a file of a user with the right
#define BODY_THROW_AWAY (64 * 1024) // a larger body is not read, the connection closes
#define JSON_DEPTH_MAX 24           // cJSON calls itself for each level, and the stack is small. 24: setup menu, 5 steps deep
#define QUERY_MAX 420

static const char *TAG = "DCN_API";
static const DCN_ROUTE_t *ROUTES[MAX_ROUTES];
static int ROUTE_COUNT;
static const AUTH_CONTEXT_t *REMOTE; // the user of a cloud request, NULL: a browser. Web server task only
static uint32_t CHANGES; // see DCN_API_CHANGES

/* The request that the web server task works on. */
typedef struct {
    const DCN_ROUTE_t *ROUTE;
    AUTH_CONTEXT_t USER;
} REQUEST_t;

/* ==================== status and error names ==================== */
static const struct {
    int STATUS;
    const char *LINE;
    const char *CODE;
} CODES[] = {
    {200, "200 OK", ""},
    {201, "201 Created", ""},
    {202, "202 Accepted", ""},
    {400, "400 Bad Request", "INVALID_REQUEST"},
    {401, "401 Unauthorized", "NO_LOGIN"},
    {403, "403 Forbidden", "NOT_ALLOWED"},
    {404, "404 Not Found", "NOT_FOUND"},
    {405, "405 Method Not Allowed", "METHOD_NOT_ALLOWED"},
    {409, "409 Conflict", "CONFLICT"},
    {413, "413 Payload Too Large", "TOO_LARGE"},
    {429, "429 Too Many Requests", "TOO_MANY_TRIES"},
    {500, "500 Internal Server Error", "INTERNAL_ERROR"},
    {501, "501 Not Implemented", "NOT_FITTED"},
    {503, "503 Service Unavailable", "NO_MEMORY"},
};
#define CODE_COUNT (sizeof(CODES) / sizeof(CODES[0]))

static size_t CODE_INDEX(int STATUS) {
    size_t OTHER = 0;
    for (size_t i = 0; i < CODE_COUNT; i++) {
        if (CODES[i].STATUS == STATUS) {
            return i;
        }
        if (CODES[i].STATUS == 500) {
            OTHER = i;
        }
    }
    return OTHER;
}

int DCN_API_STATUS(esp_err_t e) {
    switch (e) {
    case ESP_OK:
        return 200;
    case ESP_ERR_INVALID_ARG:
    case ESP_ERR_INVALID_SIZE:
        return 400;
    case ESP_ERR_NOT_FOUND:
        return 404;
    case ESP_ERR_INVALID_STATE:
    case ESP_ERR_TIMEOUT:
        return 409;
    case ESP_ERR_NOT_SUPPORTED:
        return 501;
    case ESP_ERR_NO_MEM:
        return 503;
    default:
        return 500;
    }
}

/* ==================== answers ==================== */
/*
 * Takes the field and what is allowed out of a reason such as
 *   DEVICE_1: SLAVE_ID MUST BE A WHOLE NUMBER FROM 1 TO 99
 * JSON_HELPER.h lists the forms of these sentences. Nothing is found in other texts.
 */
static void REASON_PARTS(const char *TEXT, char *FIELD, size_t FN, const char **REASON, char *ALLOWED, size_t AN) {
    static const struct {
        const char *WORDS;
        bool ALLOWED; // the rest of the sentence says what is allowed
    } FORMS[] = {
        {" MUST BE A WHOLE NUMBER FROM ", true},
        {" MUST BE FROM ", true},
        {" MUST BE ", true},
        {" MAY ONLY HAVE ", true},
        {" IS TOO LONG, ", true},
        {" MUST NOT BE ", false},
        {" IS MISSING", false},
        {" IS EMPTY", false},
        {" IS NOT A SETTING OF ", false},
    };
    FIELD[0] = '\0';
    ALLOWED[0] = '\0';
    *REASON = TEXT;
    const char *S = strstr(TEXT, ": ");
    S = S != NULL ? S + 2 : TEXT;
    size_t N = strcspn(S, " ");
    for (size_t i = 0; i < sizeof(FORMS) / sizeof(FORMS[0]); i++) {
        size_t LENGTH = strlen(FORMS[i].WORDS);
        if (strncmp(S + N, FORMS[i].WORDS, LENGTH) != 0 || N >= FN) {
            continue;
        }
        memcpy(FIELD, S, N);
        FIELD[N] = '\0';
        *REASON = S + N + 1;
        if (FORMS[i].ALLOWED) {
            strlcpy(ALLOWED, S + N + LENGTH, AN);
        }
        return;
    }
}

static void ERROR_JSON(cJSON *R, int STATUS, const char *CODE, const char *PLACE, const char *TEXT) {
    char FIELD[48];
    char ALLOWED[160];
    const char *REASON = TEXT;
    REASON_PARTS(STATUS == 400 ? TEXT : "", FIELD, sizeof(FIELD), &REASON, ALLOWED, sizeof(ALLOWED));
    if (STATUS != 400) {
        REASON = TEXT;
    }
    if (CODE == NULL) {
        CODE = FIELD[0] != '\0' ? "INVALID_VALUE" : CODES[CODE_INDEX(STATUS)].CODE;
    }
    cJSON *E = cJSON_AddObjectToObject(R, "ERROR");
    cJSON_AddStringToObject(E, "CODE", CODE);
    cJSON_AddStringToObject(E, "PLACE", PLACE != NULL ? PLACE : "");
    cJSON_AddStringToObject(E, "FIELD", FIELD);
    cJSON_AddStringToObject(E, "REASON", REASON);
    cJSON_AddStringToObject(E, "ALLOWED", ALLOWED);
}

cJSON *DCN_API_ANSWER_JSON(DCN_ANSWER_t *A) {
    cJSON *R = cJSON_CreateObject();
    bool BAD = A->STATUS >= 400;
    cJSON_AddStringToObject(R, "STATUS", BAD ? "ERROR" : "OK");
    if (BAD) {
        ERROR_JSON(R, A->STATUS, NULL, A->PLACE, A->TEXT);
        cJSON_Delete(A->DATA);
    } else {
        cJSON_AddStringToObject(R, "MESSAGE", A->TEXT);
        cJSON_AddBoolToObject(R, "SAVED", A->STATUS != 202);
        cJSON_AddBoolToObject(R, "RESTART", A->RESTART);
        cJSON *DATA = A->DATA != NULL ? A->DATA : cJSON_CreateObject();
        if (!cJSON_AddItemToObject(R, "DATA", DATA)) {
            cJSON_Delete(DATA);
        }
    }
    A->DATA = NULL;
    return R;
}

static void HEADERS(httpd_req_t *req) {
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
}

/* Only the task of the web server writes these. */
static DCN_API_COUNT_t COUNTS;
static uint64_t ALL_MS;

void DCN_API_COUNT(DCN_API_COUNT_t *OUT) {
    *OUT = COUNTS;
    OUT->AVERAGE_MS = COUNTS.ALL > 0 ? ALL_MS / COUNTS.ALL : 0;
}

/* Sends and deletes ROOT. */
static esp_err_t SEND(httpd_req_t *req, int STATUS, cJSON *ROOT) {
    char *TEXT = ROOT != NULL ? cJSON_PrintUnformatted(ROOT) : NULL;
    cJSON_Delete(ROOT);
    HEADERS(req);
    if (STATUS >= 500 || TEXT == NULL) {
        COUNTS.FAILED++;
    } else if (STATUS >= 400) {
        COUNTS.REFUSED++;
    }
    if (TEXT == NULL) {
        ESP_LOGE(TAG, "%s: not enough memory for the answer", req->uri);
        httpd_resp_set_status(req, CODES[CODE_INDEX(503)].LINE);
        return httpd_resp_sendstr(
            req, "{\"STATUS\":\"ERROR\",\"ERROR\":{\"CODE\":\"NO_MEMORY\",\"PLACE\":\"\",\"FIELD\":\"\","
                 "\"REASON\":\"NOT ENOUGH MEMORY\",\"ALLOWED\":\"\"}}");
    }
    httpd_resp_set_status(req, CODES[CODE_INDEX(STATUS)].LINE);
    esp_err_t r = httpd_resp_sendstr(req, TEXT);
    cJSON_free(TEXT);
    return r;
}

static esp_err_t SEND_ERROR(httpd_req_t *req, int STATUS, const char *CODE, const char *PLACE, const char *TEXT) {
    cJSON *R = cJSON_CreateObject();
    cJSON_AddStringToObject(R, "STATUS", "ERROR");
    ERROR_JSON(R, STATUS, CODE, PLACE, TEXT);
    return SEND(req, STATUS, R);
}

const DCN_ROUTE_t *DCN_API_ROUTE(httpd_req_t *req) {
    return ((REQUEST_t *)req->user_ctx)->ROUTE;
}

const AUTH_CONTEXT_t *DCN_API_USER(httpd_req_t *req) {
    return &((REQUEST_t *)req->user_ctx)->USER;
}

esp_err_t DCN_API_REPLY(httpd_req_t *req, int STATUS, const char *TEXT) {
    if (STATUS >= 400) {
        return SEND_ERROR(req, STATUS, NULL, DCN_API_ROUTE(req)->PLACE, TEXT);
    }
    DCN_ANSWER_t A = {.STATUS = STATUS};
    strlcpy(A.TEXT, TEXT, sizeof(A.TEXT));
    return SEND(req, STATUS, DCN_API_ANSWER_JSON(&A));
}

esp_err_t DCN_API_SETTINGS(httpd_req_t *req, cJSON *DATA, cJSON *STATE, bool SAVED) {
    cJSON *R = cJSON_CreateObject();
    if (DATA == NULL || R == NULL) {
        cJSON_Delete(DATA);
        cJSON_Delete(STATE);
        cJSON_Delete(R);
        return SEND(req, 503, NULL);
    }
    cJSON_AddStringToObject(R, "STATUS", "OK");
    cJSON_AddStringToObject(R, "MESSAGE", "");
    cJSON_AddBoolToObject(R, "SAVED", SAVED);
    cJSON_AddBoolToObject(R, "RESTART", false);
    cJSON_AddItemToObject(R, "DATA", DATA);
    if (STATE != NULL) {
        cJSON_AddItemToObject(R, "STATE", STATE);
    }
    return SEND(req, 200, R);
}

esp_err_t DCN_API_DATA(httpd_req_t *req, cJSON *DATA) {
    return DCN_API_SETTINGS(req, DATA, NULL, true);
}

void DCN_REFUSE(DCN_ANSWER_t *A, int STATUS, const char *FORMAT, ...) {
    va_list L;
    va_start(L, FORMAT);
    vsnprintf(A->TEXT, sizeof(A->TEXT), FORMAT, L);
    va_end(L);
    A->STATUS = STATUS;
}

void DCN_SAY(DCN_ANSWER_t *A, const char *FORMAT, ...) {
    va_list L;
    va_start(L, FORMAT);
    vsnprintf(A->TEXT, sizeof(A->TEXT), FORMAT, L);
    va_end(L);
}

/* ==================== address line ==================== */
static int HEX_VALUE(char C) {
    if (C >= '0' && C <= '9') {
        return C - '0';
    }
    C |= 0x20;
    return C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1;
}

bool DCN_API_QUERY(const char *QUERY, const char *KEY, char *OUT, size_t SIZE) {
    OUT[0] = '\0';
    if (QUERY == NULL || httpd_query_key_value(QUERY, KEY, OUT, SIZE) != ESP_OK) {
        OUT[0] = '\0';
        return false;
    }
    char *W = OUT;
    for (const char *R = OUT; *R != '\0'; W++) { // %20 and +
        if (*R == '%' && HEX_VALUE(R[1]) >= 0 && HEX_VALUE(R[2]) >= 0) {
            *W = (char)(HEX_VALUE(R[1]) * 16 + HEX_VALUE(R[2]));
            R += 3;
        } else {
            *W = *R == '+' ? ' ' : *R;
            R++;
        }
    }
    *W = '\0';
    return true;
}

bool DCN_API_QUERY_IS(httpd_req_t *req, const char *KEY) {
    char QUERY[96] = "";
    char V[6];
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    return DCN_API_QUERY(QUERY, KEY, V, sizeof(V)) && (strcmp(V, "1") == 0 || strcasecmp(V, "TRUE") == 0);
}

static bool PAGE_NUMBER(httpd_req_t *req, const char *QUERY, const char *KEY, uint32_t LOW, uint32_t HIGH,
                        uint32_t *OUT) {
    char V[12];
    char WHY[80];
    char *END = V;
    if (!DCN_API_QUERY(QUERY, KEY, V, sizeof(V))) {
        return true;
    }
    unsigned long N = strtoul(V, &END, 10);
    if (V[0] < '0' || V[0] > '9' || *END != '\0' || N < LOW || N > HIGH) {
        snprintf(WHY, sizeof(WHY), "%s MUST BE A WHOLE NUMBER FROM %lu TO %lu", KEY, (unsigned long)LOW,
                 (unsigned long)HIGH);
        DCN_API_REPLY(req, 400, WHY);
        return false;
    }
    *OUT = N;
    return true;
}

bool DCN_API_PAGE(httpd_req_t *req, uint32_t MAX_LIMIT, uint32_t *LIMIT, uint32_t *OFFSET) {
    char QUERY[QUERY_MAX] = "";
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    return PAGE_NUMBER(req, QUERY, "LIMIT", 1, MAX_LIMIT, LIMIT) &&
           PAGE_NUMBER(req, QUERY, "OFFSET", 0, 100000, OFFSET);
}

/* ==================== body ==================== */
/* Counts the open brackets outside of texts. */
static bool DEPTH_OK(const char *T) {
    int DEPTH = 0;
    bool IN_TEXT = false;
    for (; *T != '\0'; T++) {
        if (IN_TEXT) {
            if (*T == '\\' && T[1] != '\0') {
                T++;
            } else if (*T == '"') {
                IN_TEXT = false;
            }
        } else if (*T == '"') {
            IN_TEXT = true;
        } else if (*T == '{' || *T == '[') {
            if (++DEPTH > JSON_DEPTH_MAX) {
                return false;
            }
        } else if (*T == '}' || *T == ']') {
            DEPTH--;
        }
    }
    return true;
}

bool DCN_API_PARSE(const char *TEXT, cJSON **OUT, JSON_WHY_t *WHY) {
    *OUT = NULL;
    TEXT += strspn(TEXT, " \t\r\n");
    if (TEXT[0] == '\0') {
        return true;
    }
    if (!DEPTH_OK(TEXT)) {
        strlcpy(WHY->TEXT, "THE REQUEST HAS TOO MANY LEVELS", sizeof(WHY->TEXT));
        return false;
    }
    *OUT = cJSON_ParseWithOpts(TEXT, NULL, true);
    if (!cJSON_IsObject(*OUT)) {
        cJSON_Delete(*OUT);
        *OUT = NULL;
        strlcpy(WHY->TEXT, "THE REQUEST IS NOT A VALID JSON OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    return true;
}

/* An unread body would be taken for the next request, so it is read and thrown away. ESP_FAIL closes the connection. */
static esp_err_t THROW_AWAY(httpd_req_t *req) {
    char B[128];
    size_t LEFT = req->content_len;
    if (LEFT > BODY_THROW_AWAY) {
        return ESP_FAIL;
    }
    while (LEFT > 0) {
        int N = httpd_req_recv(req, B, LEFT < sizeof(B) ? LEFT : sizeof(B));
        if (N <= 0) {
            return ESP_FAIL;
        }
        LEFT -= N;
    }
    return ESP_OK;
}

/* The whole body as text, to be freed. NULL: STATUS and WHY say why. */
static char *BODY_READ(httpd_req_t *req, int *STATUS, const char **WHY) {
    size_t N = req->content_len;
    size_t GOT = 0;
    *STATUS = 413;
    *WHY = "THE REQUEST IS TOO LARGE";
    if (N > BODY_MAX) {
        return NULL;
    }
    char *B = MEMORY_GET(N + 1);
    *STATUS = 503;
    *WHY = "NOT ENOUGH MEMORY";
    if (B == NULL) {
        return NULL;
    }
    for (int TRY = 0; GOT < N;) {
        int r = httpd_req_recv(req, B + GOT, N - GOT);
        if (r > 0) {
            GOT += r;
        } else if (r != HTTPD_SOCK_ERR_TIMEOUT || ++TRY >= 2) {
            free(B);
            *STATUS = 400;
            *WHY = "THE REQUEST IS NOT COMPLETE";
            return NULL;
        }
    }
    B[N] = '\0';
    return B;
}

/* ==================== routes ==================== */
void DCN_API_REGISTER(const DCN_ROUTE_t *LIST, size_t COUNT) {
    for (size_t i = 0; i < COUNT; i++) {
        bool THERE = false;
        for (int k = 0; k < ROUTE_COUNT; k++) {
            THERE = THERE || ROUTES[k] == &LIST[i];
        }
        if (THERE) {
            continue;
        }
        if (ROUTE_COUNT >= MAX_ROUTES) {
            ESP_LOGE(TAG, "too many routes: %s", LIST[i].URI);
            return;
        }
        ROUTES[ROUTE_COUNT++] = &LIST[i];
    }
}

/* PATH may end with a query. An exact address goes before one with a star. */
const DCN_ROUTE_t *DCN_API_FIND(const char *PATH) {
    size_t N = strcspn(PATH, "?");
    const DCN_ROUTE_t *STAR = NULL;
    for (int i = 0; i < ROUTE_COUNT; i++) {
        size_t L = strlen(ROUTES[i]->URI);
        if (L == N && strncmp(ROUTES[i]->URI, PATH, N) == 0) {
            return ROUTES[i];
        }
        if (ROUTES[i]->URI[L - 1] == '*' && N >= L && strncmp(ROUTES[i]->URI, PATH, L - 1) == 0) {
            STAR = ROUTES[i];
        }
    }
    return STAR;
}

static void LOG_CHANGE(const DCN_CHANGE_t *C, const DCN_ANSWER_t *A) {
    const char *USER = C->USER->USER_ID[0] != '\0' ? C->USER->USER_ID : "NOBODY";
    char TEXT[224]; // the log cuts it to its own length
    /* Never the values: they may be a password or a key. */
    snprintf(TEXT, sizeof(TEXT), "%s %s%s%.60s: %d %.60s (%s)", C->METHOD, C->ROUTE->PLACE,
             A->FIELDS[0] != '\0' ? " " : "", A->FIELDS, A->STATUS, A->TEXT, C->USER->ROLE_NAME);
    for (char *P = TEXT; *P != '\0'; P++) {
        if ((unsigned char)*P < ' ') {
            *P = '?';
        }
    }
    ACTIVITY_LOG(A->STATUS < 400 ? "CONFIG_CHANGE" : "REFUSED", USER, TEXT);
}

void DCN_API_RUN(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    A->STATUS = 200;
    C->ROUTE->APPLY(C, A);
    if (A->PLACE == NULL) {
        A->PLACE = C->ROUTE->PLACE;
    }
    if (A->TEXT[0] == '\0') {
        strlcpy(A->TEXT, A->STATUS < 400 ? "DONE" : "NOT POSSIBLE", sizeof(A->TEXT));
    }
    if (!C->ROUTE->OWN_LOG) {
        LOG_CHANGE(C, A);
    }
    if (A->STATUS < 400 && C->ROUTE->ACCESS == ACCESS_RIGHT && C->ROUTE->RIGHT == 0) { // a setting, not a command
        __atomic_add_fetch(&CHANGES, 1, __ATOMIC_RELAXED);                             // jobs come here too
    }
}

uint32_t DCN_API_CHANGES(void) {
    return __atomic_load_n(&CHANGES, __ATOMIC_RELAXED);
}

/* A web page of another address must not use the login of the browser. */
bool DCN_API_ORIGIN_OK(httpd_req_t *req) {
    char ORIGIN[96];
    char HOST[80];
    if (httpd_req_get_hdr_value_len(req, "Origin") == 0) {
        return true; // not a browser, or a plain read of the own page
    }
    if (httpd_req_get_hdr_value_str(req, "Origin", ORIGIN, sizeof(ORIGIN)) != ESP_OK ||
        httpd_req_get_hdr_value_str(req, "Host", HOST, sizeof(HOST)) != ESP_OK) {
        return false;
    }
    const char *NAME = strstr(ORIGIN, "://");
    return NAME != NULL && strcasecmp(NAME + 3, HOST) == 0;
}

esp_err_t DCN_API_REFUSE_FILE(httpd_req_t *req, size_t LEFT, void *B, size_t SIZE, int STATUS, const char *TEXT) {
    char SMALL[128];
    char *TO = B != NULL ? B : SMALL;
    if (B == NULL) {
        SIZE = sizeof(SMALL);
    }
    if (LEFT > FILE_THROW_AWAY) {
        LEFT = 0; // the connection is closed
    }
    for (int TRY = 0; LEFT > 0 && TRY < 4;) {
        int N = httpd_req_recv(req, TO, LEFT < SIZE ? LEFT : SIZE);
        if (N > 0) {
            LEFT -= N;
            TRY = 0;
        } else if (N == HTTPD_SOCK_ERR_TIMEOUT) {
            TRY++;
        } else {
            break;
        }
    }
    return DCN_API_REPLY(req, STATUS, TEXT);
}

static uint8_t METHOD_BIT(int METHOD) {
    switch (METHOD) {
    case HTTP_POST:
        return DCN_POST;
    case HTTP_PUT:
        return DCN_PUT;
    case HTTP_DELETE:
        return DCN_DELETE;
    default:
        return 0;
    }
}

static const char *METHOD_NAME(int METHOD) {
    return METHOD == HTTP_POST ? "POST" : METHOD == HTTP_PUT ? "PUT" : METHOD == HTTP_DELETE ? "DELETE" : "GET";
}

/* Login and right. false: the answer was sent. */
static bool ALLOWED(httpd_req_t *req, REQUEST_t *Q) {
    const DCN_ROUTE_t *R = Q->ROUTE;
    if (R->ACCESS == ACCESS_PUBLIC || (R->ACCESS == ACCESS_PUBLIC_READ && req->method == HTTP_GET)) {
        return true;
    }
    bool EXPIRED = false;
    if (REMOTE != NULL) {
        Q->USER = *REMOTE;
    } else if (!AUTH_CHECK(req, &Q->USER, &EXPIRED)) {
        THROW_AWAY(req);
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Bearer");
        SEND_ERROR(req, 401, EXPIRED ? "LOGIN_EXPIRED" : "NO_LOGIN", R->PLACE,
                   EXPIRED ? "THE LOGIN IS OVER" : "LOGIN NEEDED");
        return false;
    }
    uint8_t RIGHT = req->method == HTTP_GET ? RIGHT_VIEW : R->RIGHT != 0 ? R->RIGHT : RIGHT_CONFIGURE;
    bool MAY = USER_MAY(&Q->USER, R->MODULE, RIGHT);
    for (size_t i = 0; !MAY && req->method == HTTP_GET && i < sizeof(R->ALSO); i++) {
        MAY = R->ALSO[i] != 0 && USER_MAY(&Q->USER, R->ALSO[i], RIGHT_VIEW);
    }
    if (R->ACCESS == ACCESS_LOGIN || (R->ACCESS == ACCESS_LOGIN_READ && req->method == HTTP_GET) ||
        MAY) {
        return true;
    }
    THROW_AWAY(req);
    ACTIVITY_LOGF("REFUSED", Q->USER.USER_ID, "%s %s: 403 no right (%s)", METHOD_NAME(req->method), R->PLACE,
                  Q->USER.ROLE_NAME);
    char WHY[80];
    snprintf(WHY, sizeof(WHY), "YOU NEED THE RIGHT %s FOR %s", RIGHT_NAME(RIGHT), MODULE_NAME(R->MODULE));
    SEND_ERROR(req, 403, NULL, R->PLACE, WHY);
    return false;
}

static esp_err_t CHANGE(httpd_req_t *req, const REQUEST_t *Q, const char *PATH) {
    const DCN_ROUTE_t *R = Q->ROUTE;
    int STATUS;
    const char *BAD;
    char *TEXT = BODY_READ(req, &STATUS, &BAD);
    if (TEXT == NULL) {
        esp_err_t r = STATUS == 413 ? THROW_AWAY(req) : ESP_OK;
        SEND_ERROR(req, STATUS, NULL, R->PLACE, BAD);
        return r;
    }
    cJSON *BODY = NULL;
    JSON_WHY_t WHY;
    bool OK = DCN_API_PARSE(TEXT, &BODY, &WHY);
    memset(TEXT, 0, req->content_len); // it may hold a password
    free(TEXT);
    if (!OK) {
        return SEND_ERROR(req, 400, NULL, R->PLACE, WHY.TEXT);
    }
    char QUERY[QUERY_MAX] = "";
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    DCN_CHANGE_t C = {.ROUTE = R,
                      .METHOD = METHOD_NAME(req->method),
                      .PATH = PATH,
                      .QUERY = QUERY,
                      .BODY = BODY,
                      .USER = &Q->USER,
                      .REQ = req};
    DCN_ANSWER_t A = {0};
    if (R->JOB) {
        UPDATE_QUEUE_ADD(&C, &A);
    } else {
        DCN_API_RUN(&C, &A);
    }
    cJSON_Delete(BODY);
    if (A.PLACE == NULL) {
        A.PLACE = R->PLACE;
    }
    char WAIT[8]; // must live until the answer is sent
    if (A.STATUS == 429) {
        snprintf(WAIT, sizeof(WAIT), "%u", A.RETRY_AFTER_S);
        httpd_resp_set_hdr(req, "Retry-After", WAIT);
    }
    STATUS = A.STATUS;
    return SEND(req, STATUS, DCN_API_ANSWER_JSON(&A));
}

static esp_err_t WRONG_METHOD(httpd_req_t *req, const DCN_ROUTE_t *R) {
    char ALLOW[32];
    snprintf(ALLOW, sizeof(ALLOW), "%s%s%s%s", R->GET != NULL ? ", GET" : "", R->METHODS & DCN_POST ? ", POST" : "",
             R->METHODS & DCN_PUT ? ", PUT" : "", R->METHODS & DCN_DELETE ? ", DELETE" : "");
    esp_err_t r = THROW_AWAY(req);
    httpd_resp_set_hdr(req, "Allow", ALLOW + 2);
    SEND_ERROR(req, 405, NULL, R->PLACE, "THIS ADDRESS DOES NOT HAVE THIS METHOD");
    return r;
}

static esp_err_t HANDLE(httpd_req_t *req) {
    REQUEST_t Q = {0};
    char PATH[64];
    const char *FROM = req->uri + strlen(DCN_API_BASE);
    if (HTTP_SERVER_DEBUG) {
        ESP_LOGI(TAG, "%s %.*s, %u bytes", METHOD_NAME(req->method), (int)strcspn(req->uri, "?"), req->uri,
                 (unsigned)req->content_len);
    }
    if (!DCN_API_ORIGIN_OK(req)) {
        esp_err_t r = THROW_AWAY(req);
        SEND_ERROR(req, 403, NULL, "", "REQUESTS ARE ONLY ACCEPTED FROM THE PAGES OF THIS DEVICE");
        return r;
    }
    Q.ROUTE = DCN_API_FIND(FROM);
    size_t N = strcspn(FROM, "?");
    if (Q.ROUTE == NULL || N >= sizeof(PATH)) {
        esp_err_t r = THROW_AWAY(req);
        SEND_ERROR(req, 404, NULL, "", "THIS ADDRESS DOES NOT EXIST");
        return r;
    }
    memcpy(PATH, FROM, N);
    PATH[N] = '\0';
    req->user_ctx = &Q;
    bool READ = req->method == HTTP_GET;
    if (READ ? Q.ROUTE->GET == NULL : (Q.ROUTE->METHODS & METHOD_BIT(req->method)) == 0) {
        return WRONG_METHOD(req, Q.ROUTE);
    }
    if (REMOTE != NULL && (Q.ROUTE->ACCESS == ACCESS_PUBLIC || (!READ && Q.ROUTE->RAW != NULL))) {
        return SEND_ERROR(req, 403, NULL, Q.ROUTE->PLACE, "NOT POSSIBLE OVER THE CLOUD SERVER");
    }
    if (!ALLOWED(req, &Q)) {
        return req->content_len > BODY_THROW_AWAY ? ESP_FAIL : ESP_OK;
    }
    if (READ) {
        return Q.ROUTE->GET(req);
    }
    if (Q.ROUTE->RAW == NULL) {
        return CHANGE(req, &Q, PATH);
    }
    esp_err_t r = Q.ROUTE->RAW(req);
    ACTIVITY_LOGF("CONFIG_CHANGE", Q.USER.USER_ID, "%s %s %s (%s)", METHOD_NAME(req->method), Q.ROUTE->PLACE,
                  r == ESP_OK ? "handled" : "failed", Q.USER.ROLE_NAME);
    return r;
}

/* CHANGE 2026-12-29: requests are counted and timed.
 * REASON: Czarai: the dashboard shows the performance of the DCN. */
esp_err_t DCN_API_HANDLE(httpd_req_t *req) {
    int64_t FROM = esp_timer_get_time();
    esp_err_t r = HANDLE(req);
    uint32_t MS = (esp_timer_get_time() - FROM) / 1000;
    COUNTS.ALL++;
    ALL_MS += MS;
    COUNTS.LONGEST_MS = MS > COUNTS.LONGEST_MS ? MS : COUNTS.LONGEST_MS;
    return r;
}

esp_err_t DCN_API_REMOTE(httpd_req_t *req, const AUTH_CONTEXT_t *USER) {
    REMOTE = USER;
    esp_err_t r = DCN_API_HANDLE(req);
    REMOTE = NULL;
    return r;
}

esp_err_t DCN_API_START(httpd_handle_t SERVER) {
    httpd_uri_t U = {.uri = DCN_API_BASE "/*", .method = HTTP_ANY, .handler = DCN_API_HANDLE};
    esp_err_t r = httpd_register_uri_handler(SERVER, &U);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "not started: %s", esp_err_to_name(r));
    } else {
        ESP_LOGI(TAG, "%d addresses below %s", ROUTE_COUNT, DCN_API_BASE);
    }
    return r;
}
