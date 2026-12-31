/*
 * USERS_AUTH_API.c - see USERS_AUTH_API.h
 */
#include "USERS_AUTH_API.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <lwip/sockets.h>
#include <mbedtls/platform_util.h>
#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
#include "DEVICE_IDENTITY.h"
#include "JSON_HELPER.h"
#include "JWT_AUTH.h"
#include "SETTINGS_TABLE.h"

#define BEARER_MAX (JWT_MAX_TOKEN_LEN + 16)
#define TRIES_MAX 16    // places in the list of wrong logins
#define LOCK_FIRST_S 60 // doubles with each wrong login after that
#define LOCK_LONGEST_S 900
#define FORGET_AFTER_S 3600
#define ADDRESS_FACTOR 4 // one address may try this many times more, over all user IDs
#define TICKETS_MAX 4
#define TICKET_TIME_S 30
#define TICKET_LEN 32

static const char *TAG = "LOGIN";

static uint32_t NOW_S(void) {
    return (uint32_t)(esp_timer_get_time() / 1000000);
}

/* ==================== lock after wrong logins ==================== */
/*
 * Counted for the user ID together with the address of the client, so nobody can lock out the admin from another
 * place, and for the address alone (NAME is empty), so one client cannot try many names.
 * TODO: this does not stop an attacker with many addresses.
 */
typedef struct {
    char NAME[USER_ID_MAX_LEN + 1];
    uint8_t ADDRESS[16];
    uint16_t WRONG; // 0: free place
    uint32_t LAST_S;
    uint32_t UNTIL_S;
} TRY_t;
static TRY_t TRIES[TRIES_MAX];

static void ADDRESS_OF(httpd_req_t *req, uint8_t OUT[16]) {
    struct sockaddr_storage S;
    socklen_t N = sizeof(S);
    memset(OUT, 0, 16);
    if (getpeername(httpd_req_to_sockfd(req), (struct sockaddr *)&S, &N) != 0) {
        return;
    }
    if (S.ss_family == AF_INET) {
        memcpy(OUT, &((struct sockaddr_in *)&S)->sin_addr, 4);
#if CONFIG_LWIP_IPV6
    } else {
        memcpy(OUT, &((struct sockaddr_in6 *)&S)->sin6_addr, 16);
#endif
    }
}

/* MAKE: takes a free place or the oldest one. */
static TRY_t *TRY_FIND(const char *NAME, const uint8_t ADDRESS[16], bool MAKE) {
    TRY_t *OLDEST = &TRIES[0];
    for (int i = 0; i < TRIES_MAX; i++) {
        TRY_t *T = &TRIES[i];
        if (T->WRONG > 0 && NOW_S() - T->LAST_S > FORGET_AFTER_S) {
            T->WRONG = 0;
        }
        if (T->WRONG > 0 && strcmp(T->NAME, NAME) == 0 && memcmp(T->ADDRESS, ADDRESS, 16) == 0) {
            return T;
        }
        if (OLDEST->WRONG > 0 && (T->WRONG == 0 || T->LAST_S < OLDEST->LAST_S)) {
            OLDEST = T;
        }
    }
    if (!MAKE) {
        return NULL;
    }
    memset(OLDEST, 0, sizeof(*OLDEST));
    strlcpy(OLDEST->NAME, NAME, sizeof(OLDEST->NAME));
    memcpy(OLDEST->ADDRESS, ADDRESS, 16);
    return OLDEST;
}

static uint32_t WAIT_OF(const TRY_t *T) {
    return T != NULL && T->UNTIL_S > NOW_S() ? T->UNTIL_S - NOW_S() : 0;
}

static void WRONG_ONE(const char *NAME, const uint8_t ADDRESS[16], unsigned LIMIT) {
    TRY_t *T = TRY_FIND(NAME, ADDRESS, true);
    T->WRONG += T->WRONG < UINT16_MAX;
    T->LAST_S = NOW_S();
    if (T->WRONG >= LIMIT) {
        unsigned OVER = T->WRONG - LIMIT;
        uint32_t WAIT = OVER < 4 ? LOCK_FIRST_S << OVER : LOCK_LONGEST_S;
        T->UNTIL_S = NOW_S() + (WAIT < LOCK_LONGEST_S ? WAIT : LOCK_LONGEST_S);
    }
}

/* true: the client has to wait, the answer is filled. */
static bool LOCKED(const DCN_CHANGE_t *C, const char *NAME, DCN_ANSWER_t *A) {
    uint8_t ADDRESS[16];
    ADDRESS_OF(C->REQ, ADDRESS);
    uint32_t W = WAIT_OF(TRY_FIND(NAME, ADDRESS, false));
    uint32_t W2 = WAIT_OF(TRY_FIND("", ADDRESS, false));
    W = W > W2 ? W : W2;
    if (W == 0) {
        return false;
    }
    A->RETRY_AFTER_S = W;
    DCN_REFUSE(A, 429, "TOO MANY WRONG TRIES, WAIT %lu SECONDS", (unsigned long)W);
    return true;
}

static void COUNT_WRONG(const DCN_CHANGE_t *C, const char *NAME) {
    uint8_t ADDRESS[16];
    LOGIN_SET_t S;
    SETTINGS_GET(SET_LOGIN, &S);
    ADDRESS_OF(C->REQ, ADDRESS);
    WRONG_ONE(NAME, ADDRESS, S.MAX_WRONG_LOGINS);
    WRONG_ONE("", ADDRESS, S.MAX_WRONG_LOGINS * ADDRESS_FACTOR);
}

static void COUNT_CLEAR(const DCN_CHANGE_t *C, const char *NAME) {
    uint8_t ADDRESS[16];
    ADDRESS_OF(C->REQ, ADDRESS);
    TRY_t *T = TRY_FIND(NAME, ADDRESS, false);
    if (T != NULL) {
        T->WRONG = 0;
    }
}

/* ==================== tokens ==================== */
static JWT_RESULT_t TOKEN_READ(httpd_req_t *req, JWT_TOKEN_TYPE_t TYPE, JWT_CLAIMS_t *CLAIMS) {
    char HEADER[BEARER_MAX];
    const char *TOKEN;
    if (httpd_req_get_hdr_value_str(req, "Authorization", HEADER, sizeof(HEADER)) != ESP_OK ||
        !JWT_EXTRACT_BEARER(HEADER, &TOKEN)) {
        return JWT_ERR_FORMAT;
    }
    return JWT_VERIFY(TOKEN, TYPE, CLAIMS);
}

bool AUTH_CHECK(httpd_req_t *req, AUTH_CONTEXT_t *OUT, bool *EXPIRED) {
    JWT_CLAIMS_t T;
    JWT_RESULT_t r = TOKEN_READ(req, JWT_TYPE_ACCESS, &T);
    *EXPIRED = r == JWT_ERR_EXPIRED;
    return r == JWT_OK && USERS_CONTEXT(T.sub, T.login, OUT);
}

static cJSON *USER_JSON(const AUTH_CONTEXT_t *U) {
    cJSON *O = cJSON_CreateObject();
    JSON_STR(O, "USER_ID", U->USER_ID);
    JSON_STR(O, "USER_NAME", U->USER_NAME);
    JSON_NUM(O, "USER_ROLE", U->ROLE);
    JSON_STR(O, "ROLE_NAME", U->ROLE_NAME);
    cJSON_AddItemToObject(O, "PERMISSIONS", RIGHTS_JSON(U->RIGHTS));
    return O;
}

/* Two tokens with the same ID, so logout ends both. */
static void TOKENS_GIVE(const AUTH_CONTEXT_t *U, DCN_ANSWER_t *A) {
    char TOKEN[JWT_MAX_TOKEN_LEN + 1];
    JWT_CLAIMS_t C;
    LOGIN_SET_t S;
    SETTINGS_GET(SET_LOGIN, &S);
    uint32_t IDLE_S = S.IDLE_LOGOUT_MIN * 60;
    uint32_t ACCESS_S = IDLE_S < JWT_ACCESS_TTL_SEC ? IDLE_S : JWT_ACCESS_TTL_SEC;
    cJSON *D = cJSON_CreateObject();
    JWT_RESULT_t r = JWT_CREATE(U->USER_ID, U->LOGIN_NUMBER, NULL, JWT_TYPE_ACCESS, ACCESS_S, TOKEN, sizeof(TOKEN), &C);
    JSON_STR(D, "ACCESS_TOKEN", TOKEN);
    if (r == JWT_OK) {
        r = JWT_CREATE(U->USER_ID, U->LOGIN_NUMBER, C.jti, JWT_TYPE_REFRESH, IDLE_S, TOKEN, sizeof(TOKEN), NULL);
    }
    JSON_STR(D, "REFRESH_TOKEN", TOKEN);
    JSON_STR(D, "TOKEN_TYPE", "Bearer");
    JSON_NUM(D, "EXPIRES_IN", ACCESS_S);
    JSON_NUM(D, "REFRESH_EXPIRES_IN", IDLE_S);
    cJSON_AddItemToObject(D, "USER", USER_JSON(U));
    mbedtls_platform_zeroize(TOKEN, sizeof(TOKEN));
    if (r != JWT_OK) {
        cJSON_Delete(D);
        ESP_LOGE(TAG, "no token: %s", JWT_RESULT_TO_STRING(r));
        DCN_REFUSE(A, 500, "THE LOGIN COULD NOT BE MADE");
        return;
    }
    A->DATA = D;
}

/* ==================== login ==================== */
static bool ONLY_FIELDS(const cJSON *B, const char *const *KNOWN, int COUNT, DCN_ANSWER_t *A) {
    const cJSON *V;
    cJSON_ArrayForEach(V, B) {
        bool THERE = false;
        for (int i = 0; i < COUNT; i++) {
            THERE = THERE || strcmp(KNOWN[i], V->string) == 0;
        }
        if (!THERE) {
            DCN_REFUSE(A, 400, "%.40s IS NOT A SETTING OF THIS REQUEST", V->string);
            return false;
        }
    }
    return true;
}

static void LOGIN_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const FIELDS[] = {"USER_ID", "USER_PASSWORD"};
    char ID[USER_ID_MAX_LEN + 1] = "";
    char PASSWORD[USER_PASSWORD_MAX_LEN + 1] = "";
    AUTH_CONTEXT_t U;
    JSON_WHY_t WHY;
    if (!ONLY_FIELDS(C->BODY, FIELDS, 2, A)) {
        return;
    }
    if (!JSON_FIELD_RULE(C->BODY, "USER_ID", ID, sizeof(ID), true, RULE_CODE, &WHY) ||
        !JSON_FIELD_TEXT(C->BODY, "USER_PASSWORD", PASSWORD, sizeof(PASSWORD), true, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (LOCKED(C, ID, A)) {
        ACTIVITY_LOGF("LOGIN", ID, "refused, too many wrong logins");
    } else if (!USERS_LOGIN(ID, PASSWORD, &U)) {
        COUNT_WRONG(C, ID);
        ACTIVITY_LOGF("LOGIN", ID, "wrong user ID or password");
        DCN_REFUSE(A, 401, "WRONG USER ID OR PASSWORD");
    } else {
        COUNT_CLEAR(C, ID);
        ACTIVITY_LOGF("LOGIN", ID, "logged in (%s)", U.ROLE_NAME);
        DCN_SAY(A, "LOGGED IN");
        TOKENS_GIVE(&U, A);
    }
    mbedtls_platform_zeroize(PASSWORD, sizeof(PASSWORD));
}

static void REFRESH_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    JWT_CLAIMS_t T;
    AUTH_CONTEXT_t U;
    JWT_RESULT_t r = TOKEN_READ(C->REQ, JWT_TYPE_REFRESH, &T);
    if (r != JWT_OK || !USERS_CONTEXT(T.sub, T.login, &U)) {
        DCN_REFUSE(A, 401, "THE LOGIN IS OVER");
        return;
    }
    JWT_REVOKE(T.jti, T.exp);
    TOKENS_GIVE(&U, A);
}

static void LOGOUT_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    JWT_CLAIMS_t T;
    LOGIN_SET_t S;
    SETTINGS_GET(SET_LOGIN, &S);
    if (TOKEN_READ(C->REQ, JWT_TYPE_ACCESS, &T) == JWT_OK) {
        uint32_t REFRESH_END = T.iat + S.IDLE_LOGOUT_MIN * 60;
        JWT_REVOKE(T.jti, REFRESH_END > T.exp ? REFRESH_END : T.exp);
    }
    ACTIVITY_LOGF("LOGIN", C->USER->USER_ID, "logged out");
    DCN_SAY(A, "LOGGED OUT");
}

/* ==================== first setup ==================== */
static esp_err_t SETUP_GET(httpd_req_t *req) {
    cJSON *D = cJSON_CreateObject();
    cJSON_AddBoolToObject(D, "NEEDED", !USERS_ADMIN_EXISTS());
    return DCN_API_DATA(req, D);
}

static bool SETUP_CODE_OK(const cJSON *B) {
    char CODE[24] = "";
    const char *GOOD = DEVICE_SETUP_CODE();
    size_t N = strlen(GOOD);
    if (!JSON_TEXT(B, "SETUP_CODE", CODE, sizeof(CODE))) {
        return false;
    }
    for (char *P = CODE; *P != '\0'; P++) {
        *P = toupper((unsigned char)*P);
    }
    bool OK = N >= 8 && strlen(CODE) == N && JWT_CONSTANT_TIME_EQUAL(CODE, GOOD, N);
    mbedtls_platform_zeroize(CODE, sizeof(CODE));
    return OK;
}

static void SETUP_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const FIELDS[] = {"SETUP_CODE", "USER_ID", "USER_NAME", "USER_PASSWORD"};
    char WHY[160];
    if (USERS_ADMIN_EXISTS()) {
        DCN_REFUSE(A, 409, "THIS DEVICE HAS A MASTER ADMIN ALREADY");
        return;
    }
    if (LOCKED(C, "SETUP", A) || !ONLY_FIELDS(C->BODY, FIELDS, 4, A)) {
        return;
    }
    if (!SETUP_CODE_OK(C->BODY)) {
        COUNT_WRONG(C, "SETUP");
        ACTIVITY_LOG("LOGIN", NULL, "first setup: wrong setup code");
        DCN_REFUSE(A, 401, "WRONG SETUP CODE");
        return;
    }
    esp_err_t r = USERS_FIRST_ADMIN(C->BODY, WHY, sizeof(WHY));
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "%s", WHY[0] != '\0' ? WHY : esp_err_to_name(r));
        return;
    }
    COUNT_CLEAR(C, "SETUP");
    ACTIVITY_LOG("LOGIN", NULL, "first setup: master admin made");
    A->STATUS = 201;
    DCN_SAY(A, "MASTER ADMIN MADE, LOG IN NOW");
}

/* ==================== own data ==================== */
static esp_err_t ME_GET(httpd_req_t *req) {
    LOGIN_SET_t S;
    SETTINGS_GET(SET_LOGIN, &S);
    cJSON *D = USER_JSON(DCN_API_USER(req));
    JSON_NUM(D, "IDLE_LOGOUT_MIN", S.IDLE_LOGOUT_MIN);
    JSON_NUM(D, "MIN_PASSWORD_LEN", S.MIN_PASSWORD_LEN);
    return DCN_API_DATA(req, D);
}

static void ME_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const FIELDS[] = {"OLD_PASSWORD", "USER_PASSWORD"};
    char OLD[USER_PASSWORD_MAX_LEN + 1] = "";
    char NEW[USER_PASSWORD_MAX_LEN + 1] = "";
    char TEXT[160] = "";
    const char *ID = C->USER->USER_ID;
    AUTH_CONTEXT_t U;
    JSON_WHY_t WHY;
    if (LOCKED(C, ID, A) || !ONLY_FIELDS(C->BODY, FIELDS, 2, A)) {
        return;
    }
    if (!JSON_FIELD_TEXT(C->BODY, "OLD_PASSWORD", OLD, sizeof(OLD), true, &WHY) ||
        !JSON_FIELD_RULE(C->BODY, "USER_PASSWORD", NEW, sizeof(NEW), true, RULE_ANY, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
    } else if (!USERS_LOGIN(ID, OLD, &U)) {
        COUNT_WRONG(C, ID);
        DCN_REFUSE(A, 403, "THE OLD PASSWORD IS WRONG");
    } else {
        esp_err_t r = USERS_OWN_PASSWORD(ID, NEW, TEXT, sizeof(TEXT));
        if (r != ESP_OK) {
            DCN_REFUSE(A, DCN_API_STATUS(r), "%s", TEXT[0] != '\0' ? TEXT : esp_err_to_name(r));
        } else if (USERS_LOGIN(ID, NEW, &U)) {
            strlcpy(A->FIELDS, "USER_PASSWORD", sizeof(A->FIELDS));
            DCN_SAY(A, "PASSWORD CHANGED, ALL OTHER LOGINS ARE OVER");
            TOKENS_GIVE(&U, A);
        }
    }
    mbedtls_platform_zeroize(OLD, sizeof(OLD));
    mbedtls_platform_zeroize(NEW, sizeof(NEW));
}

/* ==================== tickets for live data ==================== */
static struct {
    char TEXT[TICKET_LEN + 1]; // empty: free place
    char USER_ID[USER_ID_MAX_LEN + 1];
    uint32_t LOGIN_NUMBER;
    uint32_t UNTIL_S;
} TICKETS[TICKETS_MAX];

static void TICKET_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    uint8_t R[TICKET_LEN / 2];
    int N = 0;
    for (int i = 0; i < TICKETS_MAX; i++) { // a free place, else the oldest
        if (TICKETS[i].TEXT[0] == '\0' || (TICKETS[N].TEXT[0] != '\0' && TICKETS[i].UNTIL_S < TICKETS[N].UNTIL_S)) {
            N = i;
        }
    }
    esp_fill_random(R, sizeof(R));
    for (size_t i = 0; i < sizeof(R); i++) {
        snprintf(&TICKETS[N].TEXT[2 * i], 3, "%02x", R[i]);
    }
    strlcpy(TICKETS[N].USER_ID, C->USER->USER_ID, sizeof(TICKETS[N].USER_ID));
    TICKETS[N].LOGIN_NUMBER = C->USER->LOGIN_NUMBER;
    TICKETS[N].UNTIL_S = NOW_S() + TICKET_TIME_S;
    A->DATA = cJSON_CreateObject();
    JSON_STR(A->DATA, "TICKET", TICKETS[N].TEXT);
    JSON_NUM(A->DATA, "EXPIRES_IN", TICKET_TIME_S);
}

bool LIVE_TICKET_USE(const char *TICKET, AUTH_CONTEXT_t *OUT) {
    if (strlen(TICKET) != TICKET_LEN) {
        return false;
    }
    for (int i = 0; i < TICKETS_MAX; i++) {
        if (TICKETS[i].TEXT[0] == '\0' || !JWT_CONSTANT_TIME_EQUAL(TICKETS[i].TEXT, TICKET, TICKET_LEN)) {
            continue;
        }
        bool OK = NOW_S() <= TICKETS[i].UNTIL_S && USERS_CONTEXT(TICKETS[i].USER_ID, TICKETS[i].LOGIN_NUMBER, OUT);
        memset(&TICKETS[i], 0, sizeof(TICKETS[i]));
        return OK;
    }
    return false;
}

void INIT_USER_AUTH_URI(void) {
    esp_err_t r = JWT_INIT(); // without it every login is refused
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "login key: %s", esp_err_to_name(r));
    }
    static const DCN_ROUTE_t R[] = {
        {.URI = "/login",
         .PLACE = "LOGIN",
         .APPLY = LOGIN_APPLY,
         .METHODS = DCN_POST,
         .ACCESS = ACCESS_PUBLIC,
         .OWN_LOG = true},
        {.URI = "/refresh",
         .PLACE = "LOGIN",
         .APPLY = REFRESH_APPLY,
         .METHODS = DCN_POST,
         .ACCESS = ACCESS_PUBLIC,
         .OWN_LOG = true},
        {.URI = "/logout",
         .PLACE = "LOGIN",
         .APPLY = LOGOUT_APPLY,
         .METHODS = DCN_POST,
         .ACCESS = ACCESS_LOGIN,
         .OWN_LOG = true},
        {.URI = "/setup",
         .PLACE = "SETUP",
         .GET = SETUP_GET,
         .APPLY = SETUP_APPLY,
         .METHODS = DCN_POST,
         .ACCESS = ACCESS_PUBLIC,
         .OWN_LOG = true},
        {.URI = "/me", .PLACE = "ME", .GET = ME_GET, .APPLY = ME_APPLY, .METHODS = DCN_PUT, .ACCESS = ACCESS_LOGIN},
        {.URI = "/live-ticket",
         .PLACE = "LIVE",
         .APPLY = TICKET_APPLY,
         .METHODS = DCN_POST,
         .ACCESS = ACCESS_LOGIN,
         .OWN_LOG = true},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
