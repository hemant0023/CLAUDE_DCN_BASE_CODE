/*
 * SETTINGS_BACKUP.c - see SETTINGS_BACKUP.h
 */
#include "SETTINGS_BACKUP.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_app_desc.h>
#include <esp_random.h>
#include <esp_timer.h>
#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
#include "DCN_CONFIGURATION.h"
#include "DEVICE_IDENTITY.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_API.h"
#include "SETTINGS_TABLE.h"

#define BACKUP_NAME "ESP32_DCN_BASE"
#define BACKUP_FORMAT 1
#define CONFIRM_S 60

static bool MASTER(const AUTH_CONTEXT_t *U) {
    return U->USER_ID[0] != '\0' && U->ROLE == ROLE_MASTER_ADMIN;
}

/* ==================== backup ==================== */
/* CHANGE 2026-12-29: other users get and restore only the topics that they may see or change on the pages.
 * REASON: Czarai opened the backup for Admin and Operator. */
static char *BACKUP_TEXT(const AUTH_CONTEXT_t *U) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "BACKUP", BACKUP_NAME);
    cJSON_AddNumberToObject(O, "FORMAT", BACKUP_FORMAT);
    cJSON_AddStringToObject(O, "FIRMWARE_VERSION", esp_app_get_description()->version);
    cJSON_AddStringToObject(O, "DEVICE_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(O, "DATE_TIME", DATE_TIME_STR);
    cJSON *S = cJSON_AddObjectToObject(O, "SETTINGS");
    bool OK = S != NULL;
    for (int i = 0; OK && i < SETTINGS_COUNT; i++) {
        if (SETTINGS_TOPIC(i)->FIXED || !SETTINGS_API_MAY(U, i, RIGHT_VIEW)) {
            continue;
        }
        cJSON *T = SETTINGS_BACKUP_JSON(i);
        OK = T != NULL && cJSON_AddItemToObject(S, SETTINGS_TOPIC(i)->NAME, T);
    }
    if (MASTER(U)) {
        cJSON_AddItemToObject(O, "ROLES", ROLES_BACKUP());
    }
    char *TEXT = OK ? cJSON_PrintUnformatted(O) : NULL;
    cJSON_Delete(O);
    return TEXT;
}

static esp_err_t BACKUP_GET(httpd_req_t *req) {
    char NAME[80];
    char *TEXT = BACKUP_TEXT(DCN_API_USER(req));
    if (TEXT == NULL) {
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    snprintf(NAME, sizeof(NAME), "attachment; filename=BACKUP_%.40s.json", NVS_STORAGE.SERIAL_NUMBER_STRING);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "Content-Disposition", NAME);
    ACTIVITY_LOG("CONFIG_CHANGE", DCN_API_USER(req)->USER_ID, "Backup of the settings was downloaded");
    esp_err_t r = httpd_resp_sendstr(req, TEXT);
    cJSON_free(TEXT);
    return r;
}

/* ==================== restore ==================== */
static void NOTE(cJSON *LIST, const char *TOPIC, const char *REASON) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "TOPIC", TOPIC);
    cJSON_AddStringToObject(O, "REASON", REASON);
    cJSON_AddItemToArray(LIST, O);
}

/* A copy with the fields that this firmware knows. The serial number of a device is never taken over once it is set.
 * The others are listed in IGNORED. */
static cJSON *KNOWN_FIELDS(SETTINGS_ID_t ID, const cJSON *IN, cJSON *IGNORED) {
    const SETTINGS_TOPIC_t *T = SETTINGS_TOPIC(ID);
    const cJSON *V;
    cJSON *O = cJSON_CreateObject();
    DEVICE_SET_t D;
    SETTINGS_GET(SET_DEVICE, &D);
    cJSON_ArrayForEach(V, IN) {
        bool KNOWN = false;
        for (int i = 0; i < T->COUNT; i++) {
            const FIELD_t *F = &T->FIELDS[i];
            KNOWN = KNOWN || (strcmp(F->NAME, V->string) == 0 && !SETTINGS_FIXED(ID, i) &&
                              !(F->KEEP && D.SERIAL_NUMBER[0] != '\0'));
        }
        if (KNOWN) {
            cJSON_AddItemToObject(O, V->string, cJSON_Duplicate(V, true));
        } else {
            char TEXT[80];
            snprintf(TEXT, sizeof(TEXT), "%s.%.40s", T->NAME, V->string);
            cJSON_AddItemToArray(IGNORED, cJSON_CreateString(TEXT));
        }
    }
    return O;
}

typedef struct {
    const AUTH_CONTEXT_t *USER;
    cJSON *IGNORED;
    int GOOD;
    bool RESTART;
} RESTORE_t;

/* true: used, or nothing to do. */
static bool TOPIC_RESTORE(SETTINGS_ID_t ID, const cJSON *IN, RESTORE_t *R, cJSON *IGNORED, JSON_WHY_t *WHY) {
    SETTINGS_RESULT_t X;
    cJSON *O = KNOWN_FIELDS(ID, IN, IGNORED);
    esp_err_t r = O != NULL ? SETTINGS_RESTORE(ID, O, &X, WHY) : ESP_ERR_NO_MEM;
    cJSON_Delete(O);
    if (r != ESP_OK && WHY->TEXT[0] == '\0') {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s", esp_err_to_name(r));
    }
    if (r == ESP_OK) {
        R->GOOD++;
        R->RESTART = R->RESTART || X.RESTART;
    }
    return r == ESP_OK;
}

/* Some topics only fit when another one is changed first, so what failed is tried a second time. */
static void TOPICS_RESTORE(const cJSON *SETTINGS, RESTORE_t *R, cJSON *FAILED) {
    bool DONE[SETTINGS_COUNT] = {false};
    JSON_WHY_t WHY = {""};
    for (int ROUND = 0; ROUND < 2; ROUND++) {
        for (int i = 0; i < SETTINGS_COUNT; i++) {
            const char *NAME = SETTINGS_TOPIC(i)->NAME;
            const cJSON *IN = cJSON_GetObjectItemCaseSensitive(SETTINGS, NAME);
            if (IN == NULL || DONE[i]) {
                continue;
            }
            if (SETTINGS_TOPIC(i)->FIXED) { // from an older firmware
                DONE[i] = true;
                cJSON_AddItemToArray(R->IGNORED, cJSON_CreateString(NAME));
                continue;
            }
            if (!SETTINGS_API_MAY(R->USER, i, RIGHT_CONFIGURE)) {
                DONE[i] = true;
                NOTE(FAILED, NAME, "YOU MAY NOT CHANGE THIS TOPIC");
                continue;
            }
            cJSON *IGNORED = cJSON_CreateArray();
            WHY.TEXT[0] = '\0';
            DONE[i] = TOPIC_RESTORE(i, IN, R, IGNORED, &WHY);
            if (DONE[i] || ROUND == 1) {
                while (cJSON_GetArraySize(IGNORED) > 0) {
                    cJSON_AddItemToArray(R->IGNORED, cJSON_DetachItemFromArray(IGNORED, 0));
                }
            }
            if (!DONE[i] && ROUND == 1) {
                NOTE(FAILED, NAME, WHY.TEXT);
            }
            cJSON_Delete(IGNORED);
        }
    }
}

static void RESTORE_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const char *NAME = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "BACKUP"));
    const cJSON *SETTINGS = cJSON_GetObjectItemCaseSensitive(C->BODY, "SETTINGS");
    const cJSON *ROLES = cJSON_GetObjectItemCaseSensitive(C->BODY, "ROLES");
    if (NAME == NULL || strcmp(NAME, BACKUP_NAME) != 0 || !cJSON_IsObject(SETTINGS)) {
        DCN_REFUSE(A, 400, "THIS IS NOT A BACKUP FILE OF THIS DEVICE TYPE");
        return;
    }
    if (JSON_INT(C->BODY, "FORMAT", 0) != BACKUP_FORMAT) {
        DCN_REFUSE(A, 400, "THIS BACKUP FILE HAS ANOTHER FORMAT");
        return;
    }
    RESTORE_t R = {.USER = C->USER};
    A->DATA = cJSON_CreateObject();
    cJSON *FAILED = cJSON_AddArrayToObject(A->DATA, "NOT_RESTORED");
    R.IGNORED = cJSON_AddArrayToObject(A->DATA, "IGNORED");
    if (FAILED == NULL || R.IGNORED == NULL) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    TOPICS_RESTORE(SETTINGS, &R, FAILED);
    const char *WHY = ROLES == NULL ? NULL : MASTER(C->USER) ? ROLES_RESTORE(ROLES) : "ONLY A MASTER ADMIN MAY DO THIS";
    if (WHY != NULL) {
        NOTE(FAILED, "ROLES", WHY);
    }
    int BAD = cJSON_GetArraySize(FAILED);
    cJSON_AddNumberToObject(A->DATA, "RESTORED", R.GOOD);
    A->RESTART = R.RESTART;
    snprintf(A->FIELDS, sizeof(A->FIELDS), "backup, %d topics used, %d not", R.GOOD, BAD);
    if (BAD > 0) {
        DCN_SAY(A, "RESTORED, BUT %d TOPICS WERE NOT POSSIBLE. CHECK THE PASSWORDS, THEY ARE NOT IN THE BACKUP", BAD);
    } else {
        DCN_SAY(A, "RESTORED. CHECK THE PASSWORDS, THEY ARE NOT IN THE BACKUP");
    }
}

/* ==================== factory reset ==================== */
static struct {
    char CODE[7];
    char USER_ID[USER_ID_MAX_LEN + 1];
    int64_t UNTIL_US;
} CONFIRM;

static void CONFIRM_NEW(const AUTH_CONTEXT_t *U, DCN_ANSWER_t *A) {
    snprintf(CONFIRM.CODE, sizeof(CONFIRM.CODE), "%06lu", (unsigned long)(esp_random() % 1000000));
    strlcpy(CONFIRM.USER_ID, U->USER_ID, sizeof(CONFIRM.USER_ID));
    CONFIRM.UNTIL_US = esp_timer_get_time() + CONFIRM_S * 1000000LL;
    A->DATA = cJSON_CreateObject();
    cJSON_AddStringToObject(A->DATA, "CONFIRM_CODE", CONFIRM.CODE);
    cJSON_AddNumberToObject(A->DATA, "VALID_S", CONFIRM_S);
    DCN_SAY(A,
            "NOTHING IS DELETED YET. SEND THIS CODE AND YOUR PASSWORD TO DELETE ALL SETTINGS, USERS AND CERTIFICATES");
}

/* The code works once, also when the password was wrong. */
static bool CONFIRM_OK(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const char *CODE = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "CONFIRM_CODE"));
    const char *PASSWORD = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "USER_PASSWORD"));
    AUTH_CONTEXT_t U;
    bool OK = CODE != NULL && CONFIRM.CODE[0] != '\0' && strcmp(CODE, CONFIRM.CODE) == 0 &&
              strcmp(CONFIRM.USER_ID, C->USER->USER_ID) == 0 && esp_timer_get_time() < CONFIRM.UNTIL_US;
    memset(&CONFIRM, 0, sizeof(CONFIRM));
    if (!OK) {
        DCN_REFUSE(A, 409, "CONFIRM_CODE IS WRONG OR TOO OLD, START AGAIN");
        return false;
    }
    if (PASSWORD == NULL || !USERS_LOGIN(C->USER->USER_ID, PASSWORD, &U)) {
        DCN_REFUSE(A, 403, "USER_PASSWORD IS WRONG, START AGAIN");
        return false;
    }
    return true;
}

static void RESET_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    if (!MASTER(C->USER)) {
        DCN_REFUSE(A, 403, "ONLY A MASTER ADMIN MAY DO THIS");
        return;
    }
    if (cJSON_GetObjectItemCaseSensitive(C->BODY, "CONFIRM_CODE") == NULL) {
        CONFIRM_NEW(C->USER, A);
        return;
    }
    if (!CONFIRM_OK(C, A)) {
        return;
    }
    esp_err_t r = DEVICE_FACTORY_RESET_REQUEST();
    if (r != ESP_OK) {
        DCN_REFUSE(A, 500, "NOT POSSIBLE: %s", esp_err_to_name(r));
        return;
    }
    strlcpy(A->FIELDS, "factory reset", sizeof(A->FIELDS));
    DCN_SAY(A, "THE DEVICE RESTARTS WITH THE STANDARD SETTINGS. THE SETUP CODE IS NEEDED AGAIN");
    ACTIVITY_LOG_RESTART_SOON("Factory reset");
}

void SETTINGS_BACKUP_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/device/backup",
         .PLACE = "BACKUP",
         .GET = BACKUP_GET,
         .APPLY = RESTORE_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_BACKUP},
        {.URI = "/device/factory-reset",
         .PLACE = "FACTORY_RESET",
         .APPLY = RESET_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_DEVICE},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
