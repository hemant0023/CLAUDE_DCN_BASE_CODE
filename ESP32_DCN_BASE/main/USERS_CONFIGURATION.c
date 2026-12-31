/*
 * USERS_CONFIGURATION.c - see USERS_CONFIGURATION.h
 */
#include "USERS_CONFIGURATION.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <esp_log.h>
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DCN_API.h"
#include "DEVICE_IDENTITY.h"
#include "HEAP_DEBUG.h"
#include "JSON_HELPER.h"
#include "JWT_AUTH.h"
#include "SETTINGS_TABLE.h"

#define NVS_SPACE "DCN_USERS"
#define OLD_NVS_SPACE "USER_NVS" // passwords as plain text, from the old program
#define DATA_VERSION 2
#define OLD_VERSION 1 // up to 2026-12-30, see RIGHTS_FROM_OLD
#define OLD_PLACES 32
#define LOCK_WAIT_MS 500
#define SALT_LEN 16
#define HASH_LEN 32
#define HASH_ROUNDS 10000 // saved with each password, so it can be raised later
#define HASH_ROUNDS_MAX 200000

static const char *TAG = "USERS";

typedef struct {
    char USER_ID[USER_ID_MAX_LEN + 1]; // empty: free place
    char USER_NAME[USER_NAME_MAX_LEN + 1];
    char USER_DESIGNATION[USER_DESIGNATION_MAX_LEN + 1];
    uint8_t USER_ROLE;
    bool USER_ACTIVE;
    uint8_t SALT[SALT_LEN];
    uint8_t HASH[HASH_LEN];
    uint32_t ROUNDS;
    uint32_t LOGIN_NUMBER; // random, new with each password: old logins end
    uint8_t EXTRA[MODULE_PLACES];
} USER_t;

typedef struct {
    uint32_t VERSION;
    USER_t USER[MAX_USERS];
} USERS_t;

typedef struct {
    char ROLE_NAME[ROLE_NAME_MAX_LEN + 1]; // empty: free place
    uint8_t RIGHTS[MODULE_PLACES];
} ROLE_t;

typedef struct {
    uint32_t VERSION;
    ROLE_t ROLE[MAX_ROLES];
} ROLES_t;

static USERS_t USERS;
static ROLES_t ROLES;
static SemaphoreHandle_t LOCK;
static bool OLD_LISTS; // taken over from the older program and not saved yet

/* ==================== modules and rights ==================== */
static const char *const MODULES[MODULE_COUNT] = {
    "DEVICE",       "LOGGING", "CLOCK",         "WIFI",          "RS232",         "DASHBOARD",    "MQTT",
    "BRANDING",     "USERS",   "ROLES",         "ACTIVITY_LOG",  "DEBUG",         "UPDATE",       "ALARMS",
    "FILES",        "DEVICES", "TEMPLATES",     "WATER",         "BACKUP",        "BATCHES",      "ENERGY",
    "PID",          "REPORT",  "CONFIGURATION", "ETHERNET",      "GSM",           "LORA",         "COMMUNICATION",
    "RS485",        "HTTP",    "CERTIFICATES",  "CLOUD_SERVER",  "REPORT_HEADER", "PORT_TEST",
};
static const char *const RIGHTS[] = {"VIEW", "CONTROL", "CONFIGURE"};
#define RIGHT_COUNT 3

#define V RIGHT_VIEW
#define VC (RIGHT_VIEW | RIGHT_CONTROL)
#define VS (RIGHT_VIEW | RIGHT_CONFIGURE)
#define ALL RIGHTS_ALL
/* The rights that a page has at all.
 * CHANGE 2026-12-30: the master admin can give every page to every role.
 * REASON: Czarai: "IN ROLE AND ACCESS KEEP OPTION FOR ALL", in place of the fixed split of 2026-12-29. */
static const uint8_t RIGHTS_MOST[MODULE_PLACES] = {
    [MODULE_DEVICE] = ALL,         // CONTROL: restart
    [MODULE_LOGGING] = VS,
    [MODULE_CLOCK] = ALL,          // CONTROL: set the time
    [MODULE_WIFI] = ALL,           // CONTROL: scan
    [MODULE_RS232] = VS,
    [MODULE_DASHBOARD] = V,
    [MODULE_MQTT] = VS,
    [MODULE_BRANDING] = VS,
    [MODULE_USERS] = VC,           // CONTROL: make and change users below the own role, see MAY_GIVE
    [MODULE_ROLES] = VS,
    [MODULE_ACTIVITY_LOG] = VS,
    [MODULE_DEBUG] = VS,
    [MODULE_UPDATE] = ALL,         // CONTROL: search now
    [MODULE_ALARMS] = ALL,         // CONTROL: test message
    [MODULE_FILES] = VS,           // CONFIGURE: delete
    [MODULE_DEVICES] = VC,         // CONTROL: commands, hooter
    [MODULE_TEMPLATES] = VS,
    [MODULE_WATER] = ALL,
    [MODULE_BACKUP] = VS,
    [MODULE_BATCHES] = VC,
    [MODULE_ENERGY] = V,
    [MODULE_PID] = ALL,            // CONTROL: start and stop a profile
    [MODULE_REPORT] = V,
    [MODULE_CONFIGURATION] = VS,
    [MODULE_ETHERNET] = VS,
    [MODULE_GSM] = VS,
    [MODULE_LORA] = VS,
    [MODULE_COMMUNICATION] = VS,
    [MODULE_RS485] = VS,
    [MODULE_HTTP] = VS,
    [MODULE_CERTIFICATES] = VS,
    [MODULE_CLOUD_SERVER] = VS,
    [MODULE_REPORT_HEADER] = VS,
    [MODULE_PORT_TEST] = VC,
};
/* What the standard roles may do besides the pages About and Support. The master admin has RIGHTS_MOST. */
static const uint8_t ADMIN_RIGHTS[MODULE_PLACES] = {
    [MODULE_DEVICES] = VC,     [MODULE_DASHBOARD] = V,     [MODULE_ENERGY] = V,  [MODULE_BATCHES] = VC,
    [MODULE_REPORT] = V,       [MODULE_PID] = VC,          [MODULE_WATER] = VC,  [MODULE_DEVICE] = ALL,
    [MODULE_WIFI] = ALL,       [MODULE_ETHERNET] = VS,     [MODULE_RS232] = VS,  [MODULE_RS485] = VS,
    [MODULE_CLOCK] = ALL,      [MODULE_BACKUP] = VS,       [MODULE_UPDATE] = ALL, [MODULE_USERS] = VC,
    [MODULE_ACTIVITY_LOG] = V, [MODULE_ALARMS] = VC,
};
static const uint8_t OPERATOR_RIGHTS[MODULE_PLACES] = { // all of an Admin, and the ports
    [MODULE_DEVICES] = VC,     [MODULE_DASHBOARD] = V,     [MODULE_ENERGY] = V,  [MODULE_BATCHES] = VC,
    [MODULE_REPORT] = V,       [MODULE_PID] = VC,          [MODULE_WATER] = VC,  [MODULE_DEVICE] = ALL,
    [MODULE_WIFI] = ALL,       [MODULE_ETHERNET] = VS,     [MODULE_RS232] = VS,  [MODULE_RS485] = VS,
    [MODULE_CLOCK] = ALL,      [MODULE_BACKUP] = VS,       [MODULE_UPDATE] = ALL, [MODULE_USERS] = VC,
    [MODULE_ACTIVITY_LOG] = V, [MODULE_ALARMS] = VC,       [MODULE_DEBUG] = VS,  [MODULE_PORT_TEST] = VC,
};
static const uint8_t VIEWER_RIGHTS[MODULE_PLACES] = {
    [MODULE_DEVICES] = V,      [MODULE_DASHBOARD] = V,     [MODULE_ENERGY] = V,  [MODULE_BATCHES] = V,
    [MODULE_REPORT] = V,       [MODULE_PID] = V,           [MODULE_WATER] = V,   [MODULE_DEVICE] = V,
    [MODULE_WIFI] = V,         [MODULE_ETHERNET] = V,      [MODULE_CLOCK] = V,   [MODULE_UPDATE] = V,
    [MODULE_ACTIVITY_LOG] = V, [MODULE_ALARMS] = V,        [MODULE_USERS] = V,
};
/* TODO: CONFIRM the pages of the role User. */
static const uint8_t USER_RIGHTS[MODULE_PLACES] = {
    [MODULE_DEVICES] = VC,     [MODULE_ENERGY] = V,        [MODULE_BATCHES] = V, [MODULE_REPORT] = V,
    [MODULE_PID] = V,          [MODULE_WATER] = V,         [MODULE_ALARMS] = V,
};
/* A master admin can change the rights of all of them except the first. The place is saved with each user.
 * RANK: Czarai, 2026-12-30: "MASTER ADMIN->OPERATOR->ADMIN->USER", and Viewer below them. */
#define ROLE_ADMIN 1
#define ROLE_OPERATOR 2
#define ROLE_USER 4
static const struct {
    const char *NAME;
    const uint8_t *RIGHTS;
    uint8_t RANK;
} STANDARD_ROLES[] = {
    {"Master admin", RIGHTS_MOST, 0}, {"Admin", ADMIN_RIGHTS, 2}, {"Operator", OPERATOR_RIGHTS, 1},
    {"Viewer", VIEWER_RIGHTS, 4},     {"User", USER_RIGHTS, 3},
};
#undef V
#undef VC
#undef VS
#undef ALL
#define STANDARD_COUNT (sizeof(STANDARD_ROLES) / sizeof(STANDARD_ROLES[0]))

const char *MODULE_NAME(uint8_t MODULE) {
    return MODULE < MODULE_COUNT ? MODULES[MODULE] : "";
}

const char *RIGHT_NAME(uint8_t RIGHT) {
    return RIGHT & RIGHT_CONFIGURE ? RIGHTS[2] : RIGHT & RIGHT_CONTROL ? RIGHTS[1] : RIGHTS[0];
}

bool USER_MAY(const AUTH_CONTEXT_t *U, uint8_t MODULE, uint8_t RIGHT) {
    return MODULE < MODULE_COUNT && (U->RIGHTS[MODULE] & RIGHT) == RIGHT;
}

cJSON *RIGHTS_JSON(const uint8_t R[MODULE_PLACES]) {
    cJSON *O = cJSON_CreateObject();
    bool OK = O != NULL;
    for (int m = 0; OK && m < MODULE_COUNT; m++) {
        cJSON *A = cJSON_AddArrayToObject(O, MODULES[m]);
        OK = A != NULL;
        for (int i = 0; OK && i < RIGHT_COUNT; i++) {
            if (R[m] & (1 << i)) {
                OK = cJSON_AddItemToArray(A, cJSON_CreateString(RIGHTS[i]));
            }
        }
    }
    if (!OK) {
        cJSON_Delete(O);
        O = NULL;
    }
    return O;
}

static int NAME_PLACE(const char *const *LIST, int COUNT, const char *NAME) {
    for (int i = 0; i < COUNT; i++) {
        if (NAME != NULL && strcmp(LIST[i], NAME) == 0) {
            return i;
        }
    }
    return -1;
}

/* The names in a backup of the program before 2026-12-30. -1: not one of them. */
static int OLD_NAME_PLACE(const char *NAME) {
    static const char *const OLD[] = {"NETWORK", "SERIAL", "DISPLAY", "SERVER"};
    int i = NAME_PLACE(OLD, 4, NAME);
    return i < 0 ? -1 : MODULE_WIFI + i;
}

/* Modules that are not in O keep their rights. CONTROL and CONFIGURE need VIEW, so it is added. */
static bool RIGHTS_READ(const cJSON *O, const char *KEY, uint8_t OUT[MODULE_PLACES], JSON_WHY_t *WHY) {
    const cJSON *M;
    const cJSON *N;
    if (!cJSON_IsObject(O)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A LIST OF MODULES", KEY);
        return false;
    }
    cJSON_ArrayForEach(M, O) {
        int m = NAME_PLACE(MODULES, MODULE_COUNT, M->string);
        m = m < 0 ? OLD_NAME_PLACE(M->string) : m;
        uint8_t R = 0;
        if (m < 0 || !cJSON_IsArray(M)) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A MODULE WITH A LIST OF RIGHTS, NOT %.30s", KEY,
                     M->string);
            return false;
        }
        cJSON_ArrayForEach(N, M) {
            int i = NAME_PLACE(RIGHTS, RIGHT_COUNT, cJSON_GetStringValue(N));
            if (i < 0) {
                snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE VIEW, CONTROL OR CONFIGURE", KEY);
                return false;
            }
            R |= 1 << i;
        }
        OUT[m] = R != 0 ? R | RIGHT_VIEW : 0;
    }
    return true;
}

/* false: R has a right that the page does not have. The reason is in WHY. */
static bool RIGHTS_ALLOWED(const uint8_t R[MODULE_PLACES], JSON_WHY_t *WHY) {
    for (int m = 0; m < MODULE_COUNT; m++) {
        uint8_t OVER = R[m] & ~RIGHTS_MOST[m];
        if (OVER != 0) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s HAS NO RIGHT %s", MODULES[m], RIGHT_NAME(OVER & -OVER));
            return false;
        }
    }
    return true;
}

static void RIGHTS_CUT(uint8_t R[MODULE_PLACES]) {
    for (int m = 0; m < MODULE_COUNT; m++) {
        R[m] &= RIGHTS_MOST[m];
    }
}

/* Has U every right of R? */
static bool COVERS(const AUTH_CONTEXT_t *U, const uint8_t R[MODULE_PLACES]) {
    for (int m = 0; m < MODULE_COUNT; m++) {
        if (R[m] & ~U->RIGHTS[m]) {
            return false;
        }
    }
    return true;
}

/* ==================== storage ==================== */
/* NVS first, then the list in use. */
static esp_err_t KEEP(const char *KEY, void *LIVE, const void *NEW, size_t SIZE) {
    if (OLD_LISTS) { // both belong together
        esp_err_t e = STORE_BLOB_TO_NVS(NVS_SPACE, "ROLES", &ROLES, sizeof(ROLES));
        e = e == ESP_OK ? STORE_BLOB_TO_NVS(NVS_SPACE, "USERS", &USERS, sizeof(USERS)) : e;
        if (e != ESP_OK) {
            return e;
        }
        OLD_LISTS = false;
    }
    esp_err_t r = STORE_BLOB_TO_NVS(NVS_SPACE, KEY, NEW, SIZE);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "%s not saved, the old list stays: %s", KEY, esp_err_to_name(r));
        return r;
    }
    /* The flash has the new list already, so this take has no other way out than to wait. Readers only copy. */
    while (xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_WAIT_MS)) != pdTRUE) {
        ESP_LOGW(TAG, "waiting for the user list");
    }
    memcpy(LIVE, NEW, SIZE);
    xSemaphoreGive(LOCK);
    return ESP_OK;
}

static bool ENDS(const char *T, size_t SIZE) {
    return memchr(T, '\0', SIZE) != NULL;
}

/* ---------- lists of the program before 2026-12-30, with one module for several pages ---------- */
typedef struct {
    uint32_t VERSION;
    struct {
        char ROLE_NAME[ROLE_NAME_MAX_LEN + 1];
        uint8_t RIGHTS[OLD_PLACES];
    } ROLE[MAX_ROLES];
} OLD_ROLES_t;

typedef struct {
    uint32_t VERSION;
    struct {
        char TEXTS[offsetof(USER_t, EXTRA)]; // the same as in USER_t
        uint8_t EXTRA[OLD_PLACES];
    } __attribute__((aligned(4))) USER[MAX_USERS];
} OLD_USERS_t;
_Static_assert(sizeof(((OLD_USERS_t *)0)->USER[0]) == offsetof(USER_t, EXTRA) + OLD_PLACES, "not as it was saved");

/* The pages of a role stay as they were. Pages that were only for the master admin stay so until rights are given. */
static void RIGHTS_FROM_OLD(const uint8_t OLD[OLD_PLACES], uint8_t R[MODULE_PLACES]) {
    memcpy(R, OLD, MODULE_BATCHES);
    R[MODULE_DASHBOARD] = OLD[MODULE_DEVICE] & RIGHT_VIEW;
    R[MODULE_BATCHES] = OLD[MODULE_DEVICES];
    R[MODULE_ENERGY] = OLD[MODULE_DEVICES];
    R[MODULE_PID] = OLD[MODULE_DEVICES];
    R[MODULE_REPORT] = OLD[MODULE_FILES] & RIGHT_VIEW;
    R[MODULE_ETHERNET] = OLD[MODULE_WIFI];
    R[MODULE_RS485] = OLD[MODULE_RS232];
    R[MODULE_PORT_TEST] = OLD[MODULE_DEBUG];
    R[MODULE_FILES] = 0;
    R[MODULE_TEMPLATES] = 0;
    RIGHTS_CUT(R);
}

static void ROLE_STANDARD(int i) {
    strlcpy(ROLES.ROLE[i].ROLE_NAME, STANDARD_ROLES[i].NAME, sizeof(ROLES.ROLE[i].ROLE_NAME));
    memcpy(ROLES.ROLE[i].RIGHTS, STANDARD_ROLES[i].RIGHTS, sizeof(ROLES.ROLE[i].RIGHTS));
}

static uint8_t MOVED_TO = ROLE_USER; // see ROLES_LOAD_OLD

/* The new list is saved with the next change. Until then the older program could still work with its own. */
static bool ROLES_LOAD_OLD(void) {
    OLD_ROLES_t *O = NVS_BLOB_SIZE(NVS_SPACE, "ROLES") == sizeof(*O) ? MEMORY_GET(sizeof(*O)) : NULL;
    bool OK = O != NULL && READ_BLOB_TO_NVS(NVS_SPACE, "ROLES", O, sizeof(*O)) == ESP_OK && O->VERSION == OLD_VERSION;
    for (int i = 0; OK && i < MAX_ROLES; i++) {
        memcpy(ROLES.ROLE[i].ROLE_NAME, O->ROLE[i].ROLE_NAME, sizeof(ROLES.ROLE[i].ROLE_NAME));
        RIGHTS_FROM_OLD(O->ROLE[i].RIGHTS, ROLES.ROLE[i].RIGHTS);
    }
    free(O);
    if (OK) {
        ROLES.VERSION = DATA_VERSION;
        ROLES.ROLE[ROLE_ADMIN].RIGHTS[MODULE_USERS] = ADMIN_RIGHTS[MODULE_USERS]; // they make users now
        ROLES.ROLE[ROLE_OPERATOR].RIGHTS[MODULE_USERS] = OPERATOR_RIGHTS[MODULE_USERS];
        for (int m = 0; m < MODULE_COUNT; m++) { // an Operator stands above an Admin now
            ROLES.ROLE[ROLE_OPERATOR].RIGHTS[m] |= ROLES.ROLE[ROLE_ADMIN].RIGHTS[m];
        }
        for (int i = MAX_ROLES - 1; i > ROLE_USER && ROLES.ROLE[ROLE_USER].ROLE_NAME[0] != '\0'; i--) {
            if (ROLES.ROLE[i].ROLE_NAME[0] == '\0') { // an own role had the place of the new role User
                ROLES.ROLE[i] = ROLES.ROLE[ROLE_USER];
                ROLES.ROLE[ROLE_USER].ROLE_NAME[0] = '\0';
                MOVED_TO = i;
            }
        }
        if (ROLES.ROLE[ROLE_USER].ROLE_NAME[0] == '\0') {
            ROLE_STANDARD(ROLE_USER);
        }
        OLD_LISTS = true;
        ESP_LOGI(TAG, "roles of the older program taken over");
    }
    return OK;
}

static bool USERS_LOAD_OLD(void) {
    OLD_USERS_t *O = NVS_BLOB_SIZE(NVS_SPACE, "USERS") == sizeof(*O) ? MEMORY_GET(sizeof(*O)) : NULL;
    bool OK = O != NULL && READ_BLOB_TO_NVS(NVS_SPACE, "USERS", O, sizeof(*O)) == ESP_OK && O->VERSION == OLD_VERSION;
    for (int i = 0; OK && i < MAX_USERS; i++) {
        memcpy(&USERS.USER[i], O->USER[i].TEXTS, sizeof(O->USER[i].TEXTS));
        RIGHTS_FROM_OLD(O->USER[i].EXTRA, USERS.USER[i].EXTRA);
        if (USERS.USER[i].USER_ROLE == ROLE_USER) {
            USERS.USER[i].USER_ROLE = MOVED_TO;
        }
    }
    if (O != NULL) {
        mbedtls_platform_zeroize(O, sizeof(*O));
    }
    free(O);
    if (OK) {
        USERS.VERSION = DATA_VERSION;
        OLD_LISTS = true;
        ESP_LOGI(TAG, "users of the older program taken over");
    }
    return OK;
}

static void ROLES_LOAD(void) {
    bool OK = ROLES_LOAD_OLD() || (READ_BLOB_TO_NVS(NVS_SPACE, "ROLES", &ROLES, sizeof(ROLES)) == ESP_OK &&
                                   ROLES.VERSION == DATA_VERSION);
    for (int i = 0; OK && i < MAX_ROLES; i++) {
        OK = ENDS(ROLES.ROLE[i].ROLE_NAME, sizeof(ROLES.ROLE[i].ROLE_NAME));
    }
    if (!OK) {
        memset(&ROLES, 0, sizeof(ROLES));
        ROLES.VERSION = DATA_VERSION;
        for (size_t i = 0; i < STANDARD_COUNT; i++) {
            ROLE_STANDARD(i);
        }
    }
    for (int i = 0; i < MAX_ROLES; i++) {
        RIGHTS_CUT(ROLES.ROLE[i].RIGHTS);
    }
    ROLE_STANDARD(ROLE_MASTER_ADMIN);
}

static void USERS_LOAD(void) {
    bool OK = USERS_LOAD_OLD() || (READ_BLOB_TO_NVS(NVS_SPACE, "USERS", &USERS, sizeof(USERS)) == ESP_OK &&
                                   USERS.VERSION == DATA_VERSION);
    for (int i = 0; OK && i < MAX_USERS; i++) {
        USER_t *U = &USERS.USER[i];
        OK = ENDS(U->USER_ID, sizeof(U->USER_ID)) && ENDS(U->USER_NAME, sizeof(U->USER_NAME)) &&
             ENDS(U->USER_DESIGNATION, sizeof(U->USER_DESIGNATION)) && U->USER_ROLE < MAX_ROLES &&
             U->ROUNDS <= HASH_ROUNDS_MAX;
        RIGHTS_CUT(U->EXTRA);
    }
    if (!OK) {
        memset(&USERS, 0, sizeof(USERS));
        USERS.VERSION = DATA_VERSION;
    }
}

/* LOCK is taken, or only the web server task calls it. */
static bool ADMIN_IN(const USERS_t *L) {
    for (int i = 0; i < MAX_USERS; i++) {
        if (L->USER[i].USER_ID[0] != '\0' && L->USER[i].USER_ACTIVE && L->USER[i].USER_ROLE == ROLE_MASTER_ADMIN) {
            return true;
        }
    }
    return false;
}

bool USERS_ADMIN_EXISTS(void) {
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_WAIT_MS)) != pdTRUE) {
        return true; // the safe answer: no setup
    }
    bool YES = ADMIN_IN(&USERS);
    xSemaphoreGive(LOCK);
    return YES;
}

static int USER_FIND(const USERS_t *L, const char *USER_ID) {
    for (int i = 0; i < MAX_USERS; i++) {
        if (USER_ID[0] != '\0' && strcmp(L->USER[i].USER_ID, USER_ID) == 0) {
            return i;
        }
    }
    return -1;
}

static void RIGHTS_OF(const USER_t *U, uint8_t OUT[MODULE_PLACES]) {
    for (int m = 0; m < MODULE_COUNT; m++) {
        OUT[m] = ROLES.ROLE[U->USER_ROLE].RIGHTS[m] | U->EXTRA[m];
    }
}

static bool USER_COPY(const char *USER_ID, USER_t *OUT, AUTH_CONTEXT_t *C) {
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_WAIT_MS)) != pdTRUE) {
        return false;
    }
    int i = USER_FIND(&USERS, USER_ID);
    if (i >= 0) {
        const USER_t *U = &USERS.USER[i];
        *OUT = *U;
        strlcpy(C->USER_ID, U->USER_ID, sizeof(C->USER_ID));
        strlcpy(C->USER_NAME, U->USER_NAME, sizeof(C->USER_NAME));
        strlcpy(C->ROLE_NAME, ROLES.ROLE[U->USER_ROLE].ROLE_NAME, sizeof(C->ROLE_NAME));
        C->ROLE = U->USER_ROLE;
        C->LOGIN_NUMBER = U->LOGIN_NUMBER;
        RIGHTS_OF(U, C->RIGHTS);
    }
    xSemaphoreGive(LOCK);
    return i >= 0;
}

bool USERS_CONTEXT(const char *USER_ID, uint32_t LOGIN_NUMBER, AUTH_CONTEXT_t *OUT) {
    USER_t U;
    AUTH_CONTEXT_t C = {0};
    bool OK = USER_COPY(USER_ID, &U, &C) && U.USER_ACTIVE && U.LOGIN_NUMBER == LOGIN_NUMBER;
    mbedtls_platform_zeroize(&U, sizeof(U));
    if (OK) {
        *OUT = C;
    }
    return OK;
}

bool USERS_REMOTE(const char *USER_ID, AUTH_CONTEXT_t *OUT) {
    USER_t U;
    AUTH_CONTEXT_t C = {0};
    bool OK = USER_COPY(USER_ID, &U, &C) && U.USER_ACTIVE;
    mbedtls_platform_zeroize(&U, sizeof(U));
    if (OK) {
        *OUT = C;
    }
    return OK;
}

/* ==================== passwords ==================== */
static bool HASH(const char *PASSWORD, const uint8_t SALT[SALT_LEN], uint32_t ROUNDS, uint8_t OUT[HASH_LEN]) {
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const unsigned char *)PASSWORD, strlen(PASSWORD), SALT,
                                         SALT_LEN, ROUNDS, HASH_LEN, OUT) == 0;
}

bool USERS_LOGIN(const char *USER_ID, const char *PASSWORD, AUTH_CONTEXT_t *OUT) {
    USER_t U = {.ROUNDS = HASH_ROUNDS};
    AUTH_CONTEXT_t C = {0};
    uint8_t H[HASH_LEN];
    bool THERE = USER_COPY(USER_ID, &U, &C);
    bool OK = HASH(PASSWORD, U.SALT, U.ROUNDS, H) && JWT_CONSTANT_TIME_EQUAL(H, U.HASH, HASH_LEN);
    OK = OK && THERE && U.USER_ACTIVE;
    mbedtls_platform_zeroize(H, sizeof(H));
    mbedtls_platform_zeroize(&U, sizeof(U));
    if (OK) {
        *OUT = C;
    }
    return OK;
}

static bool PASSWORD_SET(USER_t *U, const char *PASSWORD, JSON_WHY_t *WHY) {
    LOGIN_SET_t S;
    SETTINGS_GET(SET_LOGIN, &S);
    size_t N = strlen(PASSWORD);
    if (N < S.MIN_PASSWORD_LEN || N > USER_PASSWORD_MAX_LEN) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "USER_PASSWORD MUST BE %u TO %d CHARACTERS", S.MIN_PASSWORD_LEN,
                 USER_PASSWORD_MAX_LEN);
        return false;
    }
    if (strcmp(PASSWORD, U->USER_ID) == 0) {
        strlcpy(WHY->TEXT, "USER_PASSWORD MUST NOT BE THE USER ID", sizeof(WHY->TEXT));
        return false;
    }
    esp_fill_random(U->SALT, sizeof(U->SALT));
    U->ROUNDS = HASH_ROUNDS;
    U->LOGIN_NUMBER = esp_random();
    if (!HASH(PASSWORD, U->SALT, U->ROUNDS, U->HASH)) {
        strlcpy(WHY->TEXT, "THE PASSWORD COULD NOT BE SAVED", sizeof(WHY->TEXT));
        return false;
    }
    return true;
}

/* ==================== users: read ==================== */
static bool MAY_GIVE(const AUTH_CONTEXT_t *U, const USER_t *T);

static cJSON *USER_JSON(const USER_t *U) {
    cJSON *O = cJSON_CreateObject();
    JSON_STR(O, "USER_ID", U->USER_ID);
    JSON_STR(O, "USER_NAME", U->USER_NAME);
    JSON_STR(O, "USER_DESIGNATION", U->USER_DESIGNATION);
    JSON_NUM(O, "USER_ROLE", U->USER_ROLE);
    JSON_STR(O, "ROLE_NAME", ROLES.ROLE[U->USER_ROLE].ROLE_NAME);
    cJSON_AddBoolToObject(O, "USER_ACTIVE", U->USER_ACTIVE);
    cJSON_AddBoolToObject(O, "USER_PASSWORD_SET", U->ROUNDS != 0);
    cJSON_AddItemToObject(O, "EXTRA_PERMISSIONS", RIGHTS_JSON(U->EXTRA));
    return O;
}

/* The answer of a list: {"ITEMS":[],"TOTAL":n,"LIMIT":n,"OFFSET":n} */
static cJSON *LIST_START(cJSON **ITEMS, uint32_t LIMIT, uint32_t OFFSET) {
    cJSON *D = cJSON_CreateObject();
    JSON_NUM(D, "LIMIT", LIMIT);
    JSON_NUM(D, "OFFSET", OFFSET);
    *ITEMS = cJSON_AddArrayToObject(D, "ITEMS");
    return D;
}

/* One line of a schema, in the form of SETTINGS_SCHEMA(). */
static cJSON *SCHEMA_FIELD(cJSON *LIST, const char *NAME, const char *TYPE) {
    cJSON *F = cJSON_CreateObject();
    JSON_STR(F, "NAME", NAME);
    JSON_STR(F, "TYPE", TYPE);
    cJSON_AddItemToArray(LIST, F);
    return F;
}

static void SCHEMA_TEXT(cJSON *LIST, const char *NAME, int MIN, int MAX, JSON_RULE_t RULE, bool SECRET) {
    cJSON *F = SCHEMA_FIELD(LIST, NAME, "TEXT");
    JSON_NUM(F, "MIN_LENGTH", MIN);
    JSON_NUM(F, "MAX_LENGTH", MAX);
    JSON_STR(F, "CHARACTERS", JSON_RULE_NAME(RULE));
    if (SECRET) {
        cJSON_AddBoolToObject(F, "SECRET", true);
    }
}

static void SCHEMA_RIGHTS(cJSON *LIST, const char *NAME) {
    cJSON *F = SCHEMA_FIELD(LIST, NAME, "PERMISSIONS");
    cJSON_AddItemToObject(F, "MODULES", cJSON_CreateStringArray(MODULES, MODULE_COUNT));
    cJSON_AddItemToObject(F, "RIGHTS", cJSON_CreateStringArray(RIGHTS, RIGHT_COUNT));
    cJSON_AddItemToObject(F, "MOST", RIGHTS_JSON(RIGHTS_MOST)); // the rights that each page has
}

/* CHANGE 2026-12-31: the lists follow the rank. REASON: Czarai's order Master admin, Operator, Admin, User, Viewer.
 * PLACE is the place in a list. Own roles come after the standard ones. */
static int ROLE_AT(int PLACE) {
    for (int i = 0; i < (int)STANDARD_COUNT; i++) {
        if (STANDARD_ROLES[i].RANK == PLACE) {
            return i;
        }
    }
    return PLACE;
}

/* The roles that this user may give, so the page offers no other one. */
static cJSON *ROLES_TO_GIVE(const AUTH_CONTEXT_t *U) {
    cJSON *L = cJSON_CreateArray();
    USER_t T = {0};
    for (int k = 0; k < MAX_ROLES; k++) {
        int i = ROLE_AT(k);
        T.USER_ROLE = i;
        if (ROLES.ROLE[i].ROLE_NAME[0] != '\0' && MAY_GIVE(U, &T)) {
            cJSON *O = cJSON_CreateObject();
            JSON_NUM(O, "ROLE", i);
            JSON_STR(O, "ROLE_NAME", ROLES.ROLE[i].ROLE_NAME);
            cJSON_AddItemToObject(O, "PERMISSIONS", RIGHTS_JSON(ROLES.ROLE[i].RIGHTS));
            cJSON_AddItemToArray(L, O);
        }
    }
    return L;
}

static esp_err_t USERS_SCHEMA(httpd_req_t *req) {
    LOGIN_SET_t S;
    cJSON *D = cJSON_CreateObject();
    cJSON *L = cJSON_AddArrayToObject(D, "FIELDS");
    SETTINGS_GET(SET_LOGIN, &S);
    SCHEMA_TEXT(L, "USER_ID", 3, USER_ID_MAX_LEN, RULE_CODE, false);
    SCHEMA_TEXT(L, "USER_NAME", 0, USER_NAME_MAX_LEN, RULE_NAME, false);
    SCHEMA_TEXT(L, "USER_DESIGNATION", 0, USER_DESIGNATION_MAX_LEN, RULE_NAME, false);
    cJSON *F = SCHEMA_FIELD(L, "USER_ROLE", "NUMBER");
    JSON_NUM(F, "MIN", 0);
    JSON_NUM(F, "MAX", MAX_ROLES - 1);
    SCHEMA_TEXT(L, "USER_PASSWORD", S.MIN_PASSWORD_LEN, USER_PASSWORD_MAX_LEN, RULE_ANY, true);
    F = SCHEMA_FIELD(L, "USER_ACTIVE", "BOOL");
    cJSON_AddBoolToObject(F, "DEFAULT", true);
    SCHEMA_RIGHTS(L, "EXTRA_PERMISSIONS");
    cJSON_AddItemToObject(D, "ROLES", ROLES_TO_GIVE(DCN_API_USER(req)));
    JSON_NUM(D, "MAX_ITEMS", MAX_USERS);
    return DCN_API_DATA(req, D);
}

/* The web server task is the only writer, so it reads without the lock. */
static esp_err_t USERS_GET(httpd_req_t *req) {
    uint32_t LIMIT = MAX_USERS;
    uint32_t OFFSET = 0;
    uint32_t TOTAL = 0;
    cJSON *ITEMS;
    if (DCN_API_QUERY_IS(req, "SCHEMA")) {
        return USERS_SCHEMA(req);
    }
    if (!DCN_API_PAGE(req, MAX_USERS, &LIMIT, &OFFSET)) {
        return ESP_OK;
    }
    cJSON *D = LIST_START(&ITEMS, LIMIT, OFFSET);
    for (int i = 0; i < MAX_USERS; i++) {
        if (USERS.USER[i].USER_ID[0] == '\0') {
            continue;
        }
        if (TOTAL >= OFFSET && TOTAL < OFFSET + LIMIT) {
            cJSON *O = USER_JSON(&USERS.USER[i]);
            cJSON_AddBoolToObject(O, "MAY_CHANGE", MAY_GIVE(DCN_API_USER(req), &USERS.USER[i]));
            cJSON_AddItemToArray(ITEMS, O);
        }
        TOTAL++;
    }
    JSON_NUM(D, "TOTAL", TOTAL);
    return DCN_API_DATA(req, D);
}

/* ==================== users: change ==================== */
/* Adds the names of the sent fields to the answer, for the activity log. false: an unknown field. */
static bool FIELDS_KNOWN(const cJSON *B, const char *const *KNOWN, int COUNT, const char *WHAT, DCN_ANSWER_t *A) {
    const cJSON *V;
    if (B == NULL) {
        DCN_REFUSE(A, 400, "THE REQUEST HAS NO DATA");
        return false;
    }
    cJSON_ArrayForEach(V, B) {
        if (NAME_PLACE(KNOWN, COUNT, V->string) < 0) {
            DCN_REFUSE(A, 400, "%.40s IS NOT A SETTING OF %s", V->string, WHAT);
            return false;
        }
        if (A->FIELDS[0] != '\0') {
            strlcat(A->FIELDS, ", ", sizeof(A->FIELDS));
        }
        strlcat(A->FIELDS, V->string, sizeof(A->FIELDS));
    }
    return true;
}

static uint8_t LOWEST_ROLE(void) {
    uint8_t LAST = STANDARD_COUNT - 1;
    int BEST = 1000;
    for (int i = 0; i < MAX_ROLES; i++) {
        int SUM = 0;
        for (int m = 0; m < MODULE_COUNT; m++) {
            SUM += ROLES.ROLE[i].RIGHTS[m];
        }
        if (ROLES.ROLE[i].ROLE_NAME[0] != '\0' && SUM < BEST) {
            BEST = SUM;
            LAST = i;
        }
    }
    return LAST;
}

/* May U make, change or delete a user who is like T?
 * The master admin: everybody. Nobody else touches a master admin or gives extra rights that they do not have.
 * Standard roles: only a role below the own one. So an Operator makes Admin, User and Viewer, an Admin User and Viewer.
 * With another role on one side the rights decide: T must have fewer than U. */
static bool MAY_GIVE(const AUTH_CONTEXT_t *U, const USER_t *T) {
    uint8_t R[MODULE_PLACES];
    if (U->ROLE == ROLE_MASTER_ADMIN) {
        return true;
    }
    if (T->USER_ROLE == ROLE_MASTER_ADMIN || !COVERS(U, T->EXTRA)) {
        return false;
    }
    if (U->ROLE < STANDARD_COUNT && T->USER_ROLE < STANDARD_COUNT) {
        return STANDARD_ROLES[U->ROLE].RANK < STANDARD_ROLES[T->USER_ROLE].RANK;
    }
    RIGHTS_OF(T, R);
    return COVERS(U, R) && memcmp(U->RIGHTS, R, sizeof(R)) != 0;
}

static const char *const USER_FIELDS[] = {
    "USER_ID", "USER_NAME", "USER_DESIGNATION", "USER_ROLE", "USER_PASSWORD", "USER_ACTIVE", "EXTRA_PERMISSIONS",
};

/* All fields of a user except the ID. */
static bool USER_READ(const cJSON *B, USER_t *U, bool NEW, JSON_WHY_t *WHY) {
    int ROLE = U->USER_ROLE;
    bool ACTIVE = U->USER_ACTIVE;
    char PASSWORD[USER_PASSWORD_MAX_LEN + 1] = "";
    if (!JSON_FIELD_RULE(B, "USER_NAME", U->USER_NAME, sizeof(U->USER_NAME), false, RULE_NAME, WHY) ||
        !JSON_FIELD_RULE(B, "USER_DESIGNATION", U->USER_DESIGNATION, sizeof(U->USER_DESIGNATION), false, RULE_NAME,
                         WHY) ||
        !JSON_FIELD_INT(B, "USER_ROLE", 0, MAX_ROLES - 1, false, &ROLE, WHY) ||
        !JSON_FIELD_BOOL(B, "USER_ACTIVE", &ACTIVE, WHY) ||
        !JSON_FIELD_RULE(B, "USER_PASSWORD", PASSWORD, sizeof(PASSWORD), NEW, RULE_ANY, WHY)) {
        return false;
    }
    if (ROLES.ROLE[ROLE].ROLE_NAME[0] == '\0') {
        strlcpy(WHY->TEXT, "USER_ROLE MUST BE A ROLE OF THE LIST", sizeof(WHY->TEXT));
        return false;
    }
    const cJSON *X = cJSON_GetObjectItemCaseSensitive(B, "EXTRA_PERMISSIONS");
    if (X != NULL && !RIGHTS_READ(X, "EXTRA_PERMISSIONS", U->EXTRA, WHY)) {
        return false;
    }
    if (!RIGHTS_ALLOWED(U->EXTRA, WHY)) {
        return false;
    }
    if (U->USER_ACTIVE && !ACTIVE) {
        U->LOGIN_NUMBER = esp_random(); // active again later: the old logins stay out
    }
    U->USER_ROLE = ROLE;
    U->USER_ACTIVE = ACTIVE;
    bool OK = cJSON_GetObjectItemCaseSensitive(B, "USER_PASSWORD") == NULL || PASSWORD_SET(U, PASSWORD, WHY);
    mbedtls_platform_zeroize(PASSWORD, sizeof(PASSWORD));
    return OK;
}

/* Two user IDs that differ only in the size of the letters are easy to mix up. */
static bool ID_USED(const USERS_t *L, const char *ID) {
    for (int i = 0; i < MAX_USERS; i++) {
        if (strcasecmp(L->USER[i].USER_ID, ID) == 0) {
            return true;
        }
    }
    return false;
}

static bool ID_READ(const cJSON *B, char ID[USER_ID_MAX_LEN + 1], JSON_WHY_t *WHY) {
    if (!JSON_FIELD_RULE(B, "USER_ID", ID, USER_ID_MAX_LEN + 1, true, RULE_CODE, WHY)) {
        return false;
    }
    if (strlen(ID) < 3) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "USER_ID MUST BE 3 TO %d CHARACTERS", USER_ID_MAX_LEN);
        return false;
    }
    return true;
}

static void USER_NEW(const DCN_CHANGE_t *C, USERS_t *L, DCN_ANSWER_t *A) {
    JSON_WHY_t WHY;
    char ID[USER_ID_MAX_LEN + 1] = "";
    int PLACE = -1;
    if (!ID_READ(C->BODY, ID, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    for (int i = MAX_USERS - 1; i >= 0; i--) {
        PLACE = L->USER[i].USER_ID[0] == '\0' ? i : PLACE;
    }
    if (ID_USED(L, ID)) {
        DCN_REFUSE(A, 409, "THIS USER ID IS USED");
        return;
    }
    if (PLACE < 0) {
        DCN_REFUSE(A, 409, "THE LIST IS FULL, AT MOST %d USERS", MAX_USERS);
        return;
    }
    USER_t *U = &L->USER[PLACE];
    memset(U, 0, sizeof(*U));
    strlcpy(U->USER_ID, ID, sizeof(U->USER_ID));
    U->USER_ACTIVE = true;
    U->USER_ROLE = LOWEST_ROLE();
    if (!USER_READ(C->BODY, U, true, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (!MAY_GIVE(C->USER, U)) {
        DCN_REFUSE(A, 403, "YOU CANNOT GIVE THIS ROLE OR THESE RIGHTS");
        return;
    }
    A->STATUS = 201;
    DCN_SAY(A, "USER %s MADE", ID);
}

static void USER_EDIT(const DCN_CHANGE_t *C, USERS_t *L, DCN_ANSWER_t *A) {
    JSON_WHY_t WHY;
    char ID[USER_ID_MAX_LEN + 1];
    int i = DCN_API_QUERY(C->QUERY, "USER_ID", ID, sizeof(ID)) ? USER_FIND(L, ID) : -1;
    if (i < 0) {
        DCN_REFUSE(A, 404, "THIS USER DOES NOT EXIST");
        return;
    }
    USER_t *U = &L->USER[i];
    if (!MAY_GIVE(C->USER, U)) {
        DCN_REFUSE(A, 403, U->USER_ROLE == ROLE_MASTER_ADMIN ? "ONLY A MASTER ADMIN MAY CHANGE A MASTER ADMIN"
                                                             : "YOU MAY NOT CHANGE THIS USER");
        return;
    }
    if (C->METHOD[0] == 'D') {
        memset(U, 0, sizeof(*U));
        DCN_SAY(A, "USER %s DELETED", ID);
    } else {
        const cJSON *SENT = cJSON_GetObjectItemCaseSensitive(C->BODY, "USER_ID");
        if (SENT != NULL && (!cJSON_IsString(SENT) || strcmp(SENT->valuestring, ID) != 0)) {
            DCN_REFUSE(A, 400, "USER_ID MUST NOT BE CHANGED");
            return;
        }
        if (!USER_READ(C->BODY, U, false, &WHY)) {
            DCN_REFUSE(A, 400, "%s", WHY.TEXT);
            return;
        }
        if (!MAY_GIVE(C->USER, U)) {
            DCN_REFUSE(A, 403, "YOU CANNOT GIVE THIS ROLE OR THESE RIGHTS");
            return;
        }
        DCN_SAY(A, "USER %s SAVED", ID);
    }
    if (!ADMIN_IN(L)) {
        DCN_REFUSE(A, 409, "AT LEAST ONE ACTIVE MASTER ADMIN MUST STAY");
    }
}

static void USERS_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    if (C->METHOD[0] != 'D' &&
        !FIELDS_KNOWN(C->BODY, USER_FIELDS, sizeof(USER_FIELDS) / sizeof(USER_FIELDS[0]), "USERS", A)) {
        return;
    }
    USERS_t *L = MEMORY_GET(sizeof(*L));
    if (L == NULL) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    *L = USERS;
    if (C->METHOD[1] == 'O') { // POST
        USER_NEW(C, L, A);
    } else {
        USER_EDIT(C, L, A);
    }
    if (A->STATUS < 400) {
        esp_err_t r = KEEP("USERS", &USERS, L, sizeof(*L));
        if (r != ESP_OK) {
            DCN_REFUSE(A, 500, "NOT SAVED: %s", esp_err_to_name(r));
        }
    }
    mbedtls_platform_zeroize(L, sizeof(*L));
    free(L);
}

esp_err_t USERS_FIRST_ADMIN(const cJSON *IN, char *WHY_OUT, size_t SIZE) {
    JSON_WHY_t WHY = {""};
    USERS_t *L = MEMORY_GET(sizeof(*L));
    esp_err_t r = ESP_ERR_INVALID_ARG;
    if (L == NULL) {
        return ESP_ERR_NO_MEM;
    }
    *L = USERS;
    USER_t *U = &L->USER[0];
    memset(U, 0, sizeof(*U));
    U->USER_ACTIVE = true;
    U->USER_ROLE = ROLE_MASTER_ADMIN;
    if (ADMIN_IN(&USERS)) {
        r = ESP_ERR_INVALID_STATE;
    } else if (ID_READ(IN, U->USER_ID, &WHY) && USER_READ(IN, U, true, &WHY)) {
        U->USER_ROLE = ROLE_MASTER_ADMIN;
        r = KEEP("USERS", &USERS, L, sizeof(*L));
    }
    strlcpy(WHY_OUT, WHY.TEXT, SIZE);
    mbedtls_platform_zeroize(L, sizeof(*L));
    free(L);
    return r;
}

esp_err_t USERS_OWN_PASSWORD(const char *USER_ID, const char *PASSWORD, char *WHY_OUT, size_t SIZE) {
    JSON_WHY_t WHY = {""};
    USERS_t *L = MEMORY_GET(sizeof(*L));
    esp_err_t r = ESP_ERR_NOT_FOUND;
    if (L == NULL) {
        return ESP_ERR_NO_MEM;
    }
    *L = USERS;
    int i = USER_FIND(L, USER_ID);
    if (i >= 0) {
        r = PASSWORD_SET(&L->USER[i], PASSWORD, &WHY) ? KEEP("USERS", &USERS, L, sizeof(*L)) : ESP_ERR_INVALID_ARG;
    }
    strlcpy(WHY_OUT, WHY.TEXT, SIZE);
    mbedtls_platform_zeroize(L, sizeof(*L));
    free(L);
    return r;
}

/* ==================== roles ==================== */
static uint8_t ROLE_USERS(int ROLE) {
    uint8_t N = 0;
    for (int i = 0; i < MAX_USERS; i++) {
        N += USERS.USER[i].USER_ID[0] != '\0' && USERS.USER[i].USER_ROLE == ROLE;
    }
    return N;
}

static cJSON *ROLES_LIST(uint32_t LIMIT, uint32_t OFFSET) {
    cJSON *ITEMS;
    uint32_t TOTAL = 0;
    cJSON *D = LIST_START(&ITEMS, LIMIT, OFFSET);
    for (int k = 0; k < MAX_ROLES; k++) {
        int i = ROLE_AT(k);
        const ROLE_t *R = &ROLES.ROLE[i];
        if (R->ROLE_NAME[0] == '\0') {
            continue;
        }
        if (TOTAL >= OFFSET && TOTAL < OFFSET + LIMIT) {
            cJSON *O = cJSON_CreateObject();
            JSON_NUM(O, "ROLE", i);
            JSON_STR(O, "ROLE_NAME", R->ROLE_NAME);
            cJSON_AddBoolToObject(O, "FIXED", i == ROLE_MASTER_ADMIN);
            JSON_NUM(O, "USERS", ROLE_USERS(i));
            cJSON_AddItemToObject(O, "PERMISSIONS", RIGHTS_JSON(R->RIGHTS));
            cJSON_AddItemToArray(ITEMS, O);
        }
        TOTAL++;
    }
    JSON_NUM(D, "TOTAL", TOTAL);
    return D;
}

static bool ROLE_NAME_USED(const ROLES_t *L, int OWN, const char *NAME) {
    for (int i = 0; i < MAX_ROLES; i++) {
        if (i != OWN && strcasecmp(L->ROLE[i].ROLE_NAME, NAME) == 0) {
            return true;
        }
    }
    return false;
}

cJSON *ROLES_BACKUP(void) {
    cJSON *L = cJSON_CreateArray();
    for (int i = ROLE_MASTER_ADMIN + 1; i < MAX_ROLES; i++) {
        if (ROLES.ROLE[i].ROLE_NAME[0] == '\0') {
            continue;
        }
        cJSON *O = cJSON_CreateObject();
        JSON_NUM(O, "ROLE", i);
        JSON_STR(O, "ROLE_NAME", ROLES.ROLE[i].ROLE_NAME);
        cJSON_AddItemToObject(O, "PERMISSIONS", RIGHTS_JSON(ROLES.ROLE[i].RIGHTS));
        cJSON_AddItemToArray(L, O);
    }
    return L;
}

/* One role of the backup into the new list L. */
static bool ROLE_RESTORE(const cJSON *O, ROLES_t *L, JSON_WHY_t *WHY) {
    int i = 0;
    ROLE_t R = {0};
    if (!JSON_FIELD_INT(O, "ROLE", ROLE_MASTER_ADMIN + 1, MAX_ROLES - 1, true, &i, WHY) ||
        !JSON_FIELD_RULE(O, "ROLE_NAME", R.ROLE_NAME, sizeof(R.ROLE_NAME), true, RULE_NAME, WHY) ||
        !RIGHTS_READ(cJSON_GetObjectItemCaseSensitive(O, "PERMISSIONS"), "PERMISSIONS", R.RIGHTS, WHY)) {
        return false;
    }
    if (cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(O, "PERMISSIONS"), "NETWORK") != NULL) {
        uint8_t OLD[OLD_PLACES]; // a backup of the older program
        memcpy(OLD, R.RIGHTS, sizeof(OLD));
        memset(R.RIGHTS, 0, sizeof(R.RIGHTS));
        RIGHTS_FROM_OLD(OLD, R.RIGHTS);
    }
    RIGHTS_CUT(R.RIGHTS);
    L->ROLE[i] = R;
    return true;
}

const char *ROLES_RESTORE(const cJSON *IN) {
    static JSON_WHY_t WHY; // only the web server task comes here
    const cJSON *O;
    ROLES_t *L = MEMORY_GET(sizeof(*L));
    if (L == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    *L = ROLES;
    for (int i = ROLE_MASTER_ADMIN + 1; i < MAX_ROLES; i++) {
        if (ROLE_USERS(i) == 0) {
            memset(&L->ROLE[i], 0, sizeof(L->ROLE[i]));
        }
    }
    bool OK = cJSON_IsArray(IN);
    snprintf(WHY.TEXT, sizeof(WHY.TEXT), "ROLES MUST BE A LIST");
    cJSON_ArrayForEach(O, IN) {
        OK = OK && ROLE_RESTORE(O, L, &WHY);
    }
    for (int i = 0; OK && i < MAX_ROLES; i++) {
        if (L->ROLE[i].ROLE_NAME[0] != '\0' && ROLE_NAME_USED(L, i, L->ROLE[i].ROLE_NAME)) {
            snprintf(WHY.TEXT, sizeof(WHY.TEXT), "TWO ROLES HAVE THE NAME %s", L->ROLE[i].ROLE_NAME);
            OK = false;
        }
    }
    if (OK && KEEP("ROLES", &ROLES, L, sizeof(*L)) != ESP_OK) {
        snprintf(WHY.TEXT, sizeof(WHY.TEXT), "ROLES NOT SAVED");
        OK = false;
    }
    free(L);
    return OK ? NULL : WHY.TEXT;
}

/* SETTINGS.md puts the settings of the login on the page of the roles: GET shows both. */
static esp_err_t ROLES_GET(httpd_req_t *req) {
    uint32_t LIMIT = MAX_ROLES;
    uint32_t OFFSET = 0;
    LOGIN_SET_t S;
    if (DCN_API_QUERY_IS(req, "SCHEMA")) {
        cJSON *D = SETTINGS_SCHEMA(SET_LOGIN);
        cJSON *L = cJSON_AddArrayToObject(D, "ROLE_FIELDS");
        SCHEMA_TEXT(L, "ROLE_NAME", 1, ROLE_NAME_MAX_LEN, RULE_NAME, false);
        SCHEMA_RIGHTS(L, "PERMISSIONS");
        JSON_NUM(D, "MAX_ITEMS", MAX_ROLES);
        return DCN_API_DATA(req, D);
    }
    if (DCN_API_QUERY_IS(req, "DEFAULTS")) {
        SETTINGS_DEFAULTS(SET_LOGIN, &S);
        return DCN_API_DATA(req, SETTINGS_JSON(SET_LOGIN, &S));
    }
    if (!DCN_API_PAGE(req, MAX_ROLES, &LIMIT, &OFFSET)) {
        return ESP_OK;
    }
    cJSON *D = ROLES_LIST(LIMIT, OFFSET);
    SETTINGS_GET(SET_LOGIN, &S);
    cJSON_AddItemToObject(D, "LOGIN", SETTINGS_JSON(SET_LOGIN, &S));
    return DCN_API_DATA(req, D);
}

static void LOGIN_SETTINGS(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    SETTINGS_RESULT_t R;
    JSON_WHY_t WHY = {""};
    esp_err_t r = C->METHOD[0] == 'D' ? SETTINGS_RESET(SET_LOGIN, &R) : SETTINGS_CHANGE(SET_LOGIN, C->BODY, &R, &WHY);
    strlcpy(A->FIELDS, R.FIELDS, sizeof(A->FIELDS));
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "%s", WHY.TEXT[0] != '\0' ? WHY.TEXT : esp_err_to_name(r));
        return;
    }
    DCN_SAY(A, "SAVED");
}

/* R is the role before and after. */
static void ROLE_READ(const DCN_CHANGE_t *C, ROLES_t *L, int i, bool NEW, DCN_ANSWER_t *A) {
    static const char *const FIELDS[] = {"ROLE_NAME", "PERMISSIONS"};
    JSON_WHY_t WHY;
    ROLE_t *R = &L->ROLE[i];
    if (!FIELDS_KNOWN(C->BODY, FIELDS, 2, "ROLES", A)) {
        return;
    }
    const cJSON *P = cJSON_GetObjectItemCaseSensitive(C->BODY, "PERMISSIONS");
    if (!JSON_FIELD_RULE(C->BODY, "ROLE_NAME", R->ROLE_NAME, sizeof(R->ROLE_NAME), NEW, RULE_NAME, &WHY) ||
        (P != NULL && !RIGHTS_READ(P, "PERMISSIONS", R->RIGHTS, &WHY))) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (R->ROLE_NAME[0] == '\0') {
        DCN_REFUSE(A, 400, "ROLE_NAME IS EMPTY");
        return;
    }
    if (ROLE_NAME_USED(L, i, R->ROLE_NAME)) {
        DCN_REFUSE(A, 409, "THIS ROLE NAME IS USED");
        return;
    }
    if (!COVERS(C->USER, R->RIGHTS)) {
        DCN_REFUSE(A, 403, "YOU CANNOT GIVE RIGHTS THAT YOU DO NOT HAVE");
        return;
    }
    if (!RIGHTS_ALLOWED(R->RIGHTS, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    A->STATUS = NEW ? 201 : 200;
    DCN_SAY(A, "ROLE %d SAVED", i);
}

static void ROLE_EDIT(const DCN_CHANGE_t *C, ROLES_t *L, const char *NUMBER, DCN_ANSWER_t *A) {
    int i = NUMBER[0] >= '0' && NUMBER[0] < '0' + MAX_ROLES && NUMBER[1] == '\0' ? NUMBER[0] - '0' : -1;
    if (i < 0 || L->ROLE[i].ROLE_NAME[0] == '\0') {
        DCN_REFUSE(A, 404, "THIS ROLE DOES NOT EXIST");
    } else if (i == ROLE_MASTER_ADMIN) {
        DCN_REFUSE(A, 409, "THE MASTER ADMIN ALWAYS HAS EVERY RIGHT AND CANNOT BE CHANGED");
    } else if (!COVERS(C->USER, L->ROLE[i].RIGHTS)) {
        DCN_REFUSE(A, 403, "THIS ROLE HAS MORE RIGHTS THAN YOU");
    } else if (C->METHOD[0] != 'D') {
        ROLE_READ(C, L, i, false, A);
    } else if (ROLE_USERS(i) > 0) {
        DCN_REFUSE(A, 409, "%d USERS HAVE THIS ROLE", ROLE_USERS(i));
    } else {
        memset(&L->ROLE[i], 0, sizeof(L->ROLE[i]));
        DCN_SAY(A, "ROLE %d DELETED", i);
    }
}

static void ROLES_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char NUMBER[4] = "";
    char V[8];
    bool ONE = DCN_API_QUERY(C->QUERY, "ROLE", NUMBER, sizeof(NUMBER));
    bool POST = C->METHOD[1] == 'O';
    if (!ONE && C->METHOD[0] == 'P' && !POST) { // PUT without ?ROLE=
        LOGIN_SETTINGS(C, A);
        return;
    }
    if (!ONE && C->METHOD[0] == 'D') {
        if (DCN_API_QUERY(C->QUERY, "DEFAULTS", V, sizeof(V)) && strcmp(V, "1") == 0) {
            LOGIN_SETTINGS(C, A);
        } else {
            DCN_REFUSE(A, 400, "ROLE IS MISSING IN THE ADDRESS");
        }
        return;
    }
    ROLES_t *L = MEMORY_GET(sizeof(*L));
    if (L == NULL) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    *L = ROLES;
    if (POST) {
        int PLACE = -1;
        for (int i = MAX_ROLES - 1; i > ROLE_MASTER_ADMIN; i--) {
            PLACE = L->ROLE[i].ROLE_NAME[0] == '\0' ? i : PLACE;
        }
        if (PLACE < 0) {
            DCN_REFUSE(A, 409, "THE LIST IS FULL, AT MOST %d ROLES", MAX_ROLES);
        } else {
            memset(&L->ROLE[PLACE], 0, sizeof(L->ROLE[PLACE]));
            ROLE_READ(C, L, PLACE, true, A);
        }
    } else {
        ROLE_EDIT(C, L, NUMBER, A);
    }
    if (A->STATUS < 400) {
        esp_err_t r = KEEP("ROLES", &ROLES, L, sizeof(*L));
        if (r != ESP_OK) {
            DCN_REFUSE(A, 500, "NOT SAVED: %s", esp_err_to_name(r));
        }
    }
    free(L);
}

/* ==================== start ==================== */
void INIT_USER_MANAGER_URI(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/users",
         .PLACE = "USERS",
         .GET = USERS_GET,
         .APPLY = USERS_APPLY,
         .METHODS = DCN_POST | DCN_PUT | DCN_DELETE,
         .MODULE = MODULE_USERS,
         .RIGHT = RIGHT_CONTROL}, // MAY_GIVE looks at the rest
        {.URI = "/roles",
         .PLACE = "ROLES",
         .GET = ROLES_GET,
         .APPLY = ROLES_APPLY,
         .METHODS = DCN_POST | DCN_PUT | DCN_DELETE,
         .MODULE = MODULE_ROLES},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}

void INIT_USER_MANAGER(void) {
    LOCK = xSemaphoreCreateMutex();
    if (LOCK == NULL) {
        ESP_LOGE(TAG, "no memory for the lock");
        abort(); // without it nobody could be checked
    }
    ROLES_LOAD();
    USERS_LOAD();
    if (NVS_BLOB_SIZE(OLD_NVS_SPACE, "USER_META") > 0) {
        ESP_LOGW(TAG, "the user list of the old program is deleted, it has readable passwords");
        NVS_CLEAR_NAMESPACE(OLD_NVS_SPACE);
    }
    if (!ADMIN_IN(&USERS)) {
        ESP_LOGW(TAG, "no master admin yet: /api/v1/setup with the setup code of this device");
        DEVICE_SETUP_SHOW();
    }
}
