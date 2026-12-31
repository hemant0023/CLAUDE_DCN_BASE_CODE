/*
 * SETTINGS_TABLE.c - see SETTINGS_TABLE.h
 */
#include "SETTINGS_TABLE.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_rom_crc.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "CUSTUM_EVENT.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "HEAP_DEBUG.h"

#define NVS_SPACE "SETTINGS"
#define MAGIC 0x5344
#define READ_WAIT_MS 1000
#define CHANGE_WAIT_MS 10000

static const char *TAG = "SETTINGS";
extern const SETTINGS_TOPIC_t SETTINGS_TOPICS[SETTINGS_COUNT]; // SETTINGS_TOPICS.c

/* Stored data: this head, then for each value RECORD_t and the bytes of the value. */
typedef struct __attribute__((packed)) {
    uint16_t MAGIC_NUMBER;
    uint16_t VERSION;
    uint32_t CRC; // of everything behind the head
    uint16_t LENGTH;
} HEAD_t;
typedef struct __attribute__((packed)) {
    uint32_t NAME_HASH;
    uint16_t LENGTH;
} RECORD_t;

static uint8_t *LIVE[SETTINGS_COUNT]; // the values in use
static bool IS_SAVED[SETTINGS_COUNT];
static SemaphoreHandle_t READ_LOCK;
static SemaphoreHandle_t CHANGE_LOCK;

/* ==================== one value ==================== */
static uint8_t *VALUE_AT(const FIELD_t *F, const void *S, int I) {
    return (uint8_t *)S + F->OFFSET + I * F->SIZE;
}

static int64_t NUMBER_GET(const FIELD_t *F, const void *S, int I) {
    const uint8_t *P = VALUE_AT(F, S, I);
    uint32_t V = 0;
    if (F->TYPE == FIELD_I8) {
        return *(const int8_t *)P;
    }
    memcpy(&V, P, F->SIZE);
    return V;
}

static void NUMBER_SET(const FIELD_t *F, void *S, int I, int64_t V) {
    uint32_t U = (uint32_t)V;
    memcpy(VALUE_AT(F, S, I), &U, F->SIZE);
}

static int CHOICE_FIND(const FIELD_t *F, const char *TEXT) {
    for (int i = 0; i < F->CHOICE_COUNT; i++) {
        if (strcmp(F->CHOICES[i], TEXT) == 0) {
            return i;
        }
    }
    return -1;
}

static void VALUE_DEFAULT(const FIELD_t *F, void *S, int I) {
    if (F->TYPE == FIELD_TEXT) {
        memset(VALUE_AT(F, S, I), 0, F->SIZE);
        strlcpy((char *)VALUE_AT(F, S, I), F->DEFAULT_TEXT != NULL ? F->DEFAULT_TEXT : "", F->SIZE);
    } else {
        NUMBER_SET(F, S, I, F->DEFAULT);
    }
}

/* Is a value that is already in the struct allowed? */
static bool VALUE_OK(const FIELD_t *F, const void *S, int I, JSON_WHY_t *WHY) {
    if (F->TYPE == FIELD_BOOL) {
        return *VALUE_AT(F, S, I) <= 1;
    }
    if (F->TYPE == FIELD_CHOICE) {
        return NUMBER_GET(F, S, I) < F->CHOICE_COUNT;
    }
    if (F->TYPE != FIELD_TEXT) {
        return NUMBER_GET(F, S, I) >= F->MIN && NUMBER_GET(F, S, I) <= F->MAX;
    }
    const char *T = (const char *)VALUE_AT(F, S, I);
    size_t N = strnlen(T, F->SIZE);
    if (N >= F->SIZE || !JSON_RULE_OK(F->NAME, T, F->RULE, WHY)) {
        return false;
    }
    if (F->CHOICES != NULL && CHOICE_FIND(F, T) < 0) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE ONE OF THE LIST", F->NAME);
        return false;
    }
    if (N > 0 && N < (size_t)F->MIN) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE %d TO %d CHARACTERS LONG", F->NAME, (int)F->MIN,
                 F->SIZE - 1);
        return false;
    }
    return true;
}

bool SETTINGS_FIXED(SETTINGS_ID_t ID, int FIELD) {
    return SETTINGS_TOPICS[ID].FIXED || SETTINGS_TOPICS[ID].FIELDS[FIELD].FIXED;
}

/* ==================== NVS ==================== */
static uint32_t HASH(const char *T) {
    uint32_t H = 2166136261u;
    for (; *T != '\0'; T++) {
        H = (H ^ (uint8_t)*T) * 16777619u;
    }
    return H;
}

static size_t STORED_MAX(const SETTINGS_TOPIC_t *T) {
    size_t N = sizeof(HEAD_t);
    for (int i = 0; i < T->COUNT; i++) {
        N += sizeof(RECORD_t) + (size_t)T->FIELDS[i].SIZE * T->FIELDS[i].REPEAT;
    }
    return N;
}

/* A number may have another size than before, for example uint16_t is now uint32_t. */
static bool RECORD_USE(const FIELD_t *F, void *S, const uint8_t *DATA, size_t LENGTH) {
    JSON_WHY_t WHY;
    bool OK = true;
    size_t ONE = LENGTH / F->REPEAT;
    if (LENGTH % F->REPEAT != 0 || ONE == 0 || (F->TYPE != FIELD_TEXT && ONE > sizeof(uint32_t))) {
        return false;
    }
    for (int i = 0; i < F->REPEAT; i++) {
        const uint8_t *P = DATA + i * ONE;
        if (F->TYPE == FIELD_TEXT) {
            size_t N = strnlen((const char *)P, ONE);
            if (N < F->SIZE) {
                memset(VALUE_AT(F, S, i), 0, F->SIZE);
                memcpy(VALUE_AT(F, S, i), P, N);
            } else {
                OK = false; // too long for this version
            }
        } else {
            uint32_t V = 0;
            memcpy(&V, P, ONE);
            if (F->TYPE == FIELD_I8 && ONE == 1) {
                NUMBER_SET(F, S, i, (int8_t)V);
            } else if (ONE > F->SIZE && V >> (8 * F->SIZE) != 0) {
                OK = false; // does not fit any more
            } else {
                NUMBER_SET(F, S, i, V);
            }
        }
        if (!VALUE_OK(F, S, i, &WHY)) {
            VALUE_DEFAULT(F, S, i);
            OK = false;
        }
    }
    return OK;
}

/* S has the defaults and gets the saved values. */
static esp_err_t LOAD(const SETTINGS_TOPIC_t *T, void *S) {
    size_t N = NVS_BLOB_SIZE(NVS_SPACE, T->KEY);
    if (N == 0) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    uint8_t *B = MEMORY_GET(N);
    if (B == NULL) {
        return ESP_ERR_NO_MEM;
    }
    HEAD_t H;
    int FOUND = 0, OPEN = 0;
    for (int i = 0; i < T->COUNT; i++) {
        OPEN += !T->FIELDS[i].FIXED;
    }
    esp_err_t r = READ_BLOB_TO_NVS(NVS_SPACE, T->KEY, B, N);
    if (r != ESP_OK) {
        goto done;
    }
    r = ESP_ERR_INVALID_CRC;
    if (N < sizeof(H)) {
        goto done;
    }
    memcpy(&H, B, sizeof(H));
    if (H.MAGIC_NUMBER != MAGIC || H.LENGTH != N - sizeof(H) || H.CRC != esp_rom_crc32_le(0, B + sizeof(H), H.LENGTH)) {
        goto done;
    }
    r = ESP_OK;
    for (size_t AT = sizeof(H); AT + sizeof(RECORD_t) <= N;) {
        RECORD_t R;
        memcpy(&R, B + AT, sizeof(R));
        AT += sizeof(R);
        if (R.LENGTH > N - AT) {
            break;
        }
        for (int i = 0; i < T->COUNT; i++) {
            if (T->FIELDS[i].FIXED || HASH(T->FIELDS[i].NAME) != R.NAME_HASH) {
                continue;
            }
            FOUND++;
            if (!RECORD_USE(&T->FIELDS[i], S, B + AT, R.LENGTH)) {
                ESP_LOGW(TAG, "%s: saved %s is not possible any more, default used", T->NAME, T->FIELDS[i].NAME);
            }
            break;
        }
        AT += R.LENGTH;
    }
    if (H.VERSION != T->VERSION || FOUND != OPEN) {
        ESP_LOGW(TAG, "%s: saved with version %u, now %u. %d of %d values taken, defaults for the rest", T->NAME,
                 H.VERSION, T->VERSION, FOUND, OPEN);
    }
done:
    free(B);
    return r;
}

static esp_err_t STORE(const SETTINGS_TOPIC_t *T, const void *S) {
    uint8_t *B = MEMORY_GET(STORED_MAX(T));
    if (B == NULL) {
        return ESP_ERR_NO_MEM;
    }
    size_t N = sizeof(HEAD_t);
    for (int i = 0; i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        size_t LENGTH = (size_t)F->SIZE * F->REPEAT;
        if (F->FIXED) {
            continue;
        }
        if (F->TYPE == FIELD_TEXT && F->REPEAT == 1) {
            LENGTH = strnlen((const char *)VALUE_AT(F, S, 0), F->SIZE - 1) + 1;
        }
        RECORD_t R = {.NAME_HASH = HASH(F->NAME), .LENGTH = LENGTH};
        memcpy(B + N, &R, sizeof(R));
        memcpy(B + N + sizeof(R), VALUE_AT(F, S, 0), LENGTH);
        N += sizeof(R) + LENGTH;
    }
    HEAD_t H = {.MAGIC_NUMBER = MAGIC, .VERSION = T->VERSION, .LENGTH = N - sizeof(HEAD_t)};
    H.CRC = esp_rom_crc32_le(0, B + sizeof(H), H.LENGTH);
    memcpy(B, &H, sizeof(H));
    esp_err_t r = STORE_BLOB_TO_NVS(NVS_SPACE, T->KEY, B, N);
    memset(B, 0, N); // it may hold a password
    free(B);
    return r;
}

/* ==================== values in use ==================== */
const SETTINGS_TOPIC_t *SETTINGS_TOPIC(SETTINGS_ID_t ID) {
    return ID < SETTINGS_COUNT ? &SETTINGS_TOPICS[ID] : NULL;
}

void SETTINGS_DEFAULTS(SETTINGS_ID_t ID, void *OUT) {
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    memset(OUT, 0, T->SIZE);
    for (int i = 0; i < T->COUNT; i++) {
        for (int k = 0; k < T->FIELDS[i].REPEAT; k++) {
            VALUE_DEFAULT(&T->FIELDS[i], OUT, k);
        }
    }
    if (T->DEFAULTS != NULL) {
        T->DEFAULTS(OUT);
    }
}

void SETTINGS_GET(SETTINGS_ID_t ID, void *OUT) {
    if (LIVE[ID] == NULL || xSemaphoreTake(READ_LOCK, pdMS_TO_TICKS(READ_WAIT_MS)) != pdTRUE) {
        ESP_LOGE(TAG, "%s: not ready, defaults used", SETTINGS_TOPICS[ID].NAME);
        SETTINGS_DEFAULTS(ID, OUT);
        return;
    }
    memcpy(OUT, LIVE[ID], SETTINGS_TOPICS[ID].SIZE);
    xSemaphoreGive(READ_LOCK);
}

bool SETTINGS_SAVED(SETTINGS_ID_t ID) {
    return IS_SAVED[ID];
}

/* Every table is checked at the start, so a wrong line is found at once. */
static bool TABLE_OK(const SETTINGS_TOPIC_t *T, const void *S) {
    JSON_WHY_t WHY = {""};
    bool OK = T->KEY != NULL && strlen(T->KEY) <= 15;
    for (int i = 0; i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        bool GOOD = F->REPEAT > 0 && F->OFFSET + F->SIZE * F->REPEAT <= T->SIZE;
        for (int k = 0; GOOD && k < F->REPEAT; k++) {
            GOOD = VALUE_OK(F, S, k, &WHY);
        }
        for (int k = 0; k < i; k++) {
            GOOD = GOOD && HASH(T->FIELDS[k].NAME) != HASH(F->NAME);
        }
        if (!GOOD) {
            ESP_LOGE(TAG, "%s: the table line of %s is wrong. %s", T->NAME, F->NAME, WHY.TEXT);
            OK = false;
        }
    }
    return OK;
}

esp_err_t SETTINGS_INIT(void) {
    size_t N = 0;
    int SAVED = 0;
    int BAD = 0;
    if (READ_LOCK != NULL) {
        return ESP_OK;
    }
    for (int i = 0; i < SETTINGS_COUNT; i++) {
        N += (SETTINGS_TOPICS[i].SIZE + 7) & ~7u;
    }
    uint8_t *B = MEMORY_GET(N);
    CHANGE_LOCK = xSemaphoreCreateMutex();
    READ_LOCK = xSemaphoreCreateMutex();
    if (B == NULL || CHANGE_LOCK == NULL || READ_LOCK == NULL) {
        ESP_LOGE(TAG, "no memory, the defaults are used and nothing can be saved");
        free(B);
        return ESP_ERR_NO_MEM;
    }
    for (int i = 0; i < SETTINGS_COUNT; i++) {
        const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[i];
        LIVE[i] = B;
        B += (T->SIZE + 7) & ~7u;
        SETTINGS_DEFAULTS(i, LIVE[i]);
        BAD += !TABLE_OK(T, LIVE[i]);
        esp_err_t r = T->FIXED ? ESP_ERR_NVS_NOT_FOUND : LOAD(T, LIVE[i]);
        IS_SAVED[i] = r == ESP_OK;
        SAVED += IS_SAVED[i];
        if (r != ESP_OK && r != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(TAG, "%s: saved data is damaged (%s), defaults used", T->NAME, esp_err_to_name(r));
            SETTINGS_DEFAULTS(i, LIVE[i]);
        }
    }
    ESP_LOGI(TAG, "%d topics, %d saved, %d with defaults, %u bytes, %d wrong tables", SETTINGS_COUNT, SAVED,
             SETTINGS_COUNT - SAVED, (unsigned)N, BAD);
    return BAD == 0 ? ESP_OK : ESP_FAIL;
}

/* ==================== JSON to values ==================== */
static double SCALE_OF(const FIELD_t *F) {
    return pow(10, F->DECIMALS);
}

/* A number with places behind the point. The struct has it without the point. */
static bool DECIMAL_IN(const FIELD_t *F, const cJSON *O, const char *KEY, void *S, int I, JSON_WHY_t *WHY) {
    const cJSON *J = cJSON_GetObjectItemCaseSensitive(O, KEY);
    double V = cJSON_IsNumber(J) ? round(J->valuedouble * SCALE_OF(F)) : NAN;
    if (J == NULL) {
        return true;
    }
    if (!(V >= F->MIN && V <= F->MAX)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A NUMBER FROM %.*f TO %.*f", KEY, F->DECIMALS,
                 F->MIN / SCALE_OF(F), F->DECIMALS, F->MAX / SCALE_OF(F));
        return false;
    }
    NUMBER_SET(F, S, I, (int64_t)V);
    return true;
}

static bool VALUE_IN(const FIELD_t *F, const cJSON *O, const char *KEY, void *S, int I, JSON_WHY_t *WHY) {
    /* CHANGE 2026-12-29: a text must come as a text, and the values of a list are checked for empty too.
     * REASON: the number 0123 lost its zero, which made a wrong SIM PIN, and an empty list value was saved. */
    const cJSON *V = cJSON_GetObjectItemCaseSensitive(O, KEY);
    if (F->TYPE == FIELD_TEXT && V != NULL && !cJSON_IsString(V)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE TEXT", KEY);
        return false;
    }
    if (F->TYPE != FIELD_TEXT && cJSON_IsString(V) && V->valuestring[0] == '\0') {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS EMPTY", KEY);
        return false;
    }
    if (F->TYPE == FIELD_BOOL) {
        return JSON_FIELD_BOOL(O, KEY, (bool *)VALUE_AT(F, S, I), WHY);
    }
    if (F->TYPE == FIELD_TEXT) {
        char *T = (char *)VALUE_AT(F, S, I);
        char *NEW = MEMORY_GET(F->SIZE);
        if (NEW == NULL) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "NOT ENOUGH MEMORY");
            return false;
        }
        bool OK = JSON_FIELD_RULE(O, KEY, NEW, F->SIZE, false, F->RULE, WHY);
        if (OK) {
            memset(T, 0, F->SIZE);
            strlcpy(T, NEW, F->SIZE);
            OK = VALUE_OK(F, S, I, WHY);
        }
        memset(NEW, 0, F->SIZE);
        free(NEW);
        return OK;
    }
    if (F->DECIMALS > 0) {
        return DECIMAL_IN(F, O, KEY, S, I, WHY);
    }
    if (F->TYPE == FIELD_U32) {
        uint32_t NUMBER = NUMBER_GET(F, S, I);
        bool OK = JSON_FIELD_U32(O, KEY, F->MIN, F->MAX, false, &NUMBER, WHY);
        NUMBER_SET(F, S, I, NUMBER);
        return OK;
    }
    int NUMBER = NUMBER_GET(F, S, I);
    bool OK = F->TYPE == FIELD_CHOICE ? JSON_FIELD_CHOICE(O, KEY, F->CHOICES, F->CHOICE_COUNT, &NUMBER, WHY)
                                      : JSON_FIELD_INT(O, KEY, F->MIN, F->MAX, false, &NUMBER, WHY);
    NUMBER_SET(F, S, I, NUMBER);
    return OK;
}

/* A list may be shorter. The rest is then set to the default. */
static bool LIST_IN(const FIELD_t *F, const cJSON *LIST, void *S, JSON_WHY_t *WHY) {
    int N = cJSON_GetArraySize(LIST);
    if (!cJSON_IsArray(LIST) || N > F->REPEAT) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A LIST OF AT MOST %d VALUES", F->NAME, F->REPEAT);
        return false;
    }
    for (int i = 0; i < F->REPEAT; i++) {
        VALUE_DEFAULT(F, S, i);
        if (i >= N) {
            continue;
        }
        cJSON *O = cJSON_CreateObject();
        bool OK = O != NULL && cJSON_AddItemReferenceToObject(O, F->NAME, cJSON_GetArrayItem(LIST, i));
        if (!OK) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "NOT ENOUGH MEMORY");
        }
        OK = OK && VALUE_IN(F, O, F->NAME, S, i, WHY);
        cJSON_Delete(O);
        if (!OK) {
            return false;
        }
    }
    return true;
}

static bool ALL_IN(const SETTINGS_TOPIC_t *T, const cJSON *IN, void *S, JSON_WHY_t *WHY) {
    const cJSON *V;
    if (!cJSON_IsObject(IN)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "THE SETTINGS ARE MISSING IN THE REQUEST");
        return false;
    }
    cJSON_ArrayForEach(V, IN) {
        const FIELD_t *F = NULL;
        for (int i = 0; i < T->COUNT && F == NULL; i++) {
            if (!T->FIELDS[i].FIXED && strcmp(T->FIELDS[i].NAME, V->string) == 0) {
                F = &T->FIELDS[i];
            }
        }
        if (F == NULL) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%.40s IS NOT A SETTING OF %s", V->string, T->NAME);
            return false;
        }
        if (cJSON_IsNull(V)) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A VALUE, NOT NULL", F->NAME);
            return false;
        }
        if (F->REPEAT > 1 ? !LIST_IN(F, V, S, WHY) : !VALUE_IN(F, IN, F->NAME, S, 0, WHY)) {
            return false;
        }
    }
    return T->CHECK == NULL || T->CHECK(S, WHY);
}

/* ==================== change ==================== */
static void COMPARE(const SETTINGS_TOPIC_t *T, const void *OLD, const void *NEW, SETTINGS_RESULT_t *R) {
    size_t N = 0;
    memset(R, 0, sizeof(*R));
    for (int i = 0; i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        if (memcmp(VALUE_AT(F, OLD, 0), VALUE_AT(F, NEW, 0), (size_t)F->SIZE * F->REPEAT) == 0) {
            continue;
        }
        R->CHANGED = true;
        R->RESTART = R->RESTART || F->RESTART;
        if (N < sizeof(R->FIELDS)) {
            N += snprintf(R->FIELDS + N, sizeof(R->FIELDS) - N, "%s%s", N > 0 ? ", " : "", F->NAME);
        }
    }
}

/* CHANGE_LOCK is taken. NVS first, then the values in use, then the event. */
static esp_err_t USE(SETTINGS_ID_t ID, const void *NEW, bool ERASE) {
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    esp_err_t r = ESP_OK;
    if (!ERASE) {
        r = STORE(T, NEW);
    } else if (IS_SAVED[ID]) {
        r = NVS_CLEAR_NAMESPACE_KEY(NVS_SPACE, T->KEY);
    }
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "%s: not saved, the old values stay: %s", T->NAME, esp_err_to_name(r));
        return r;
    }
    if (xSemaphoreTake(READ_LOCK, pdMS_TO_TICKS(READ_WAIT_MS)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    memcpy(LIVE[ID], NEW, T->SIZE);
    IS_SAVED[ID] = !ERASE;
    xSemaphoreGive(READ_LOCK);
    if (main_event_handle != NULL) {
        int32_t WHICH = ID;
        r = esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SETTINGS_CHANGED, &WHICH, sizeof(WHICH),
                              pdMS_TO_TICKS(1000));
        if (r != ESP_OK) {
            ESP_LOGE(TAG, "%s: saved, but the event was not sent: %s", T->NAME, esp_err_to_name(r));
        }
    }
    return ESP_OK;
}

typedef enum { PART, RESET, RESTORE } CHANGE_t;

/* The values before the change, or the defaults with what must stay. true: something was kept. */
static bool START_VALUES(SETTINGS_ID_t ID, CHANGE_t HOW, const void *OLD, void *NEW) {
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    bool KEPT = false;
    if (HOW == PART) {
        memcpy(NEW, OLD, T->SIZE);
        return true;
    }
    SETTINGS_DEFAULTS(ID, NEW);
    for (int i = 0; i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        size_t N = (size_t)F->SIZE * F->REPEAT;
        if ((F->KEEP || (F->SECRET && HOW == RESTORE)) && memcmp(VALUE_AT(F, NEW, 0), VALUE_AT(F, OLD, 0), N) != 0) {
            memcpy(VALUE_AT(F, NEW, 0), VALUE_AT(F, OLD, 0), N);
            KEPT = true;
        }
    }
    return KEPT;
}

/* CHANGE 2026-12-28: a restore from a backup, and fields with KEEP.
 * REASON: step 8. A reset of the topic DEVICE deleted the serial number, which is set once. */
static esp_err_t CHANGE(SETTINGS_ID_t ID, CHANGE_t HOW, const cJSON *IN, SETTINGS_RESULT_t *RESULT, JSON_WHY_t *WHY) {
    WHY->TEXT[0] = '\0';
    memset(RESULT, 0, sizeof(*RESULT));
    if (ID >= SETTINGS_COUNT || LIVE[ID] == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    if (T->FIXED) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    uint8_t *OLD = MEMORY_GET(2 * (T->SIZE + 8));
    if (OLD == NULL) {
        return ESP_ERR_NO_MEM;
    }
    uint8_t *NEW = OLD + ((T->SIZE + 7) & ~7u);
    esp_err_t r = ESP_ERR_TIMEOUT;
    if (xSemaphoreTake(CHANGE_LOCK, pdMS_TO_TICKS(CHANGE_WAIT_MS)) == pdTRUE) {
        SETTINGS_GET(ID, OLD);
        bool ERASE = !START_VALUES(ID, HOW, OLD, NEW) && HOW == RESET;
        r = ESP_ERR_INVALID_ARG;
        if (HOW == RESET || ALL_IN(T, IN, NEW, WHY)) {
            COMPARE(T, OLD, NEW, RESULT);
            r = RESULT->CHANGED || (ERASE && IS_SAVED[ID]) ? USE(ID, NEW, ERASE) : ESP_OK;
        }
        xSemaphoreGive(CHANGE_LOCK);
    }
    memset(OLD, 0, 2 * (T->SIZE + 8)); // it may hold a password
    free(OLD);
    return r;
}

static const cJSON NOTHING = {0};

esp_err_t SETTINGS_CHANGE(SETTINGS_ID_t ID, const cJSON *IN, SETTINGS_RESULT_t *RESULT, JSON_WHY_t *WHY) {
    return CHANGE(ID, PART, IN != NULL ? IN : &NOTHING, RESULT, WHY);
}

esp_err_t SETTINGS_RESTORE(SETTINGS_ID_t ID, const cJSON *IN, SETTINGS_RESULT_t *RESULT, JSON_WHY_t *WHY) {
    return CHANGE(ID, RESTORE, IN != NULL ? IN : &NOTHING, RESULT, WHY);
}

esp_err_t SETTINGS_RESET(SETTINGS_ID_t ID, SETTINGS_RESULT_t *RESULT) {
    JSON_WHY_t WHY;
    return CHANGE(ID, RESET, NULL, RESULT, &WHY);
}

/* ==================== values to JSON ==================== */
static cJSON *VALUE_OUT(const FIELD_t *F, const void *S, int I) {
    if (F->TYPE == FIELD_BOOL) {
        return cJSON_CreateBool(*VALUE_AT(F, S, I) != 0);
    }
    if (F->TYPE == FIELD_TEXT) {
        return cJSON_CreateString((const char *)VALUE_AT(F, S, I));
    }
    if (F->TYPE == FIELD_CHOICE) {
        return cJSON_CreateString(F->CHOICES[NUMBER_GET(F, S, I) % F->CHOICE_COUNT]);
    }
    return cJSON_CreateNumber(NUMBER_GET(F, S, I) / SCALE_OF(F));
}

static bool FIELD_OUT(cJSON *O, const char *NAME, const FIELD_t *F, const void *S) {
    if (F->REPEAT == 1) {
        return cJSON_AddItemToObject(O, NAME, VALUE_OUT(F, S, 0));
    }
    cJSON *A = cJSON_AddArrayToObject(O, NAME);
    bool OK = A != NULL;
    for (int i = 0; OK && i < F->REPEAT; i++) {
        if (F->TYPE == FIELD_TEXT && *VALUE_AT(F, S, i) == '\0') {
            continue; // empty places of a text list are left out
        }
        OK = cJSON_AddItemToArray(A, VALUE_OUT(F, S, i));
    }
    return OK;
}

cJSON *SETTINGS_JSON(SETTINGS_ID_t ID, const void *S) {
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    cJSON *O = cJSON_CreateObject();
    bool OK = O != NULL;
    for (int i = 0; OK && i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        if (F->FIXED) {
            continue;
        }
        if (F->SECRET) {
            char NAME[40];
            snprintf(NAME, sizeof(NAME), "%s_SET", F->NAME);
            OK = cJSON_AddBoolToObject(O, NAME, *VALUE_AT(F, S, 0) != '\0') != NULL;
        } else {
            OK = FIELD_OUT(O, F->NAME, F, S);
        }
    }
    if (!OK) {
        cJSON_Delete(O);
        O = NULL;
    }
    return O;
}

cJSON *SETTINGS_BACKUP_JSON(SETTINGS_ID_t ID) {
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    uint8_t *S = MEMORY_GET(2 * (T->SIZE + 8));
    cJSON *O = cJSON_CreateObject();
    bool OK = S != NULL && O != NULL;
    if (OK) {
        uint8_t *STANDARD = S + ((T->SIZE + 7) & ~7u);
        SETTINGS_GET(ID, S);
        SETTINGS_DEFAULTS(ID, STANDARD);
        for (int i = 0; OK && i < T->COUNT; i++) {
            const FIELD_t *F = &T->FIELDS[i];
            size_t N = (size_t)F->SIZE * F->REPEAT;
            bool SAME = T->DEFAULTS != NULL && memcmp(VALUE_AT(F, S, 0), VALUE_AT(F, STANDARD, 0), N) == 0;
            OK = F->FIXED || F->SECRET || SAME || FIELD_OUT(O, F->NAME, F, S);
        }
    }
    if (S != NULL) {
        memset(S, 0, 2 * (T->SIZE + 8)); // it may hold a password
        free(S);
    }
    if (!OK) {
        cJSON_Delete(O);
        O = NULL;
    }
    return O;
}

cJSON *SETTINGS_SCHEMA(SETTINGS_ID_t ID) {
    static const char *const TYPES[] = {"BOOL", "NUMBER", "NUMBER", "NUMBER", "NUMBER", "CHOICE", "TEXT"};
    const SETTINGS_TOPIC_t *T = &SETTINGS_TOPICS[ID];
    uint8_t *S = MEMORY_GET(T->SIZE);
    cJSON *R = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(R, "FIELDS");
    bool OK = S != NULL && A != NULL;
    if (OK) {
        SETTINGS_DEFAULTS(ID, S);
    }
    for (int i = 0; OK && i < T->COUNT; i++) {
        const FIELD_t *F = &T->FIELDS[i];
        if (F->FIXED) {
            continue;
        }
        cJSON *O = cJSON_CreateObject();
        OK = O != NULL && cJSON_AddItemToArray(A, O);
        cJSON_AddStringToObject(O, "NAME", F->NAME);
        cJSON_AddStringToObject(O, "TYPE", F->CHOICES != NULL ? "CHOICE" : TYPES[F->TYPE]);
        if (F->CHOICES != NULL) {
            cJSON_AddItemToObject(O, "CHOICES", cJSON_CreateStringArray(F->CHOICES, F->CHOICE_COUNT));
        } else if (F->TYPE == FIELD_TEXT) {
            cJSON_AddNumberToObject(O, "MIN_LENGTH", (double)F->MIN);
            cJSON_AddNumberToObject(O, "MAX_LENGTH", F->SIZE - 1);
            cJSON_AddStringToObject(O, "CHARACTERS", JSON_RULE_NAME(F->RULE));
        } else if (F->TYPE != FIELD_BOOL) {
            cJSON_AddNumberToObject(O, "MIN", F->MIN / SCALE_OF(F));
            cJSON_AddNumberToObject(O, "MAX", F->MAX / SCALE_OF(F));
            cJSON_AddNumberToObject(O, "DECIMALS", F->DECIMALS);
        }
        if (F->UNIT != NULL) {
            cJSON_AddStringToObject(O, "UNIT", F->UNIT);
        }
        if (F->REPEAT > 1) {
            cJSON_AddNumberToObject(O, "LIST", F->REPEAT);
        }
        cJSON_AddBoolToObject(O, "SECRET", F->SECRET);
        OK = OK && cJSON_AddBoolToObject(O, "RESTART", F->RESTART) != NULL &&
             (F->SECRET || FIELD_OUT(O, "DEFAULT", F, S));
    }
    if (S != NULL) {
        memset(S, 0, T->SIZE);
        free(S);
    }
    if (!OK) {
        cJSON_Delete(R);
        R = NULL;
    }
    return R;
}
