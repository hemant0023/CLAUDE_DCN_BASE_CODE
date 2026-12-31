/*
 * DEVICE_TEMPLATE.c
 *
 * Reading, checking and saving of templates, and the conversion between registers and values.
 * The list in RAM has only the names. The full text is read from the flash when it is needed.
 * All changes run in the task of the web server. LOCK protects the list for the other tasks.
 */
#include "esp_attr.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "APP_DEVICE.h"
#include "BOARD_CONFIG.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DCN_API.h"
#include "CALCULATION.h"
#include "DEVICE_TEMPLATE.h"
#include "HEAP_DEBUG.h"
#include "LOGIC.h"
#include "SETUP_MENU.h"

#define TAG "TEMPLATE"
#define SPACE "TEMPLATES"
#define PATH_HEAD "/templates/"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))

static const char *const TYPES[POINT_TYPES] = {"BOOL", "U16", "I16", "U32", "I32", "F32", "U64", "I64", "F64"};
const char *const WORD_ORDERS[ORDER_COUNT] = {"ABCD", "CDAB", "BADC", "DCBA"};
static const char *const CATEGORIES[] = {"ENERGY_METER", "SENSOR", "PID_CONTROLLER",
                                         "INPUT_OUTPUT", "OTHER",  "WATER_CONTROLLER"};

#define CATEGORY_OTHER 4

const char *CATEGORY_NAME(uint8_t CATEGORY) {
    return CATEGORIES[CATEGORY < COUNT_OF(CATEGORIES) ? CATEGORY : CATEGORY_OTHER];
}

typedef struct {
    char ID[TEMPLATE_ID_LEN + 1]; // empty: place is free
    char NAME[LABEL_LEN + 1];
    char MAKER[LABEL_LEN + 1];
    uint8_t CATEGORY;
    uint8_t POINTS;
    bool LOGIC;
    const char *TEXT; // a ready template. NULL: in the flash
} ENTRY_t;

/* CHANGE 2026-12-31: in PSRAM, where the board has it.
 * REASON: on the real board only 3 to 36 KB of the internal memory were free. WiFi, TLS and the tasks need it. */
EXT_RAM_BSS_ATTR static ENTRY_t LIST[READY_TEMPLATES_MAX + TEMPLATES_MAX];
static SemaphoreHandle_t LOCK;

/* ==================== registers and values ==================== */
uint8_t POINT_REGISTERS(uint8_t TYPE) {
    return TYPE <= POINT_I16 ? 1 : TYPE <= POINT_F32 ? 2 : 4;
}

/* All registers as one number, in the order of the point. */
static uint64_t BITS_OF(const POINT_t *P, const uint16_t *R) {
    int N = POINT_REGISTERS(P->TYPE);
    bool LOW_FIRST = P->ORDER == ORDER_CDAB || P->ORDER == ORDER_DCBA;
    bool SWAP = P->ORDER == ORDER_BADC || P->ORDER == ORDER_DCBA;
    uint64_t X = 0;
    for (int i = 0; i < N; i++) {
        uint16_t W = R[LOW_FIRST ? N - 1 - i : i];
        X = X << 16 | (SWAP ? (uint16_t)(W << 8 | W >> 8) : W);
    }
    return X;
}

double POINT_DECODE(const POINT_t *P, const uint16_t *R) {
    uint64_t X = BITS_OF(P, R);
    double V = 0;
    uint32_t X32 = (uint32_t)X;
    float F;
    if (P->BIT >= 0) {
        return X >> P->BIT & 1;
    }
    switch (P->TYPE) {
    case POINT_BOOL:
        return X >= P->RAW_MIN && X <= P->RAW_MAX ? X != 0 : NAN;
    case POINT_I16:
        V = (int16_t)X;
        break;
    case POINT_I32:
        V = (int32_t)X32;
        break;
    case POINT_F32:
        memcpy(&F, &X32, sizeof(F));
        V = F;
        break;
    case POINT_I64:
        V = (double)(int64_t)X;
        break;
    case POINT_F64:
        memcpy(&V, &X, sizeof(V));
        break;
    default:
        V = (double)X;
        break;
    }
    return V >= P->RAW_MIN && V <= P->RAW_MAX ? V * P->SCALE + P->OFFSET : NAN;
}

double POINT_ROUND(const POINT_t *P, double VALUE) {
    double TENS = pow(10, P->DECIMALS);
    double V = round(VALUE * TENS) / TENS;
    return isfinite(V) ? V : VALUE; // a very large number has no digits behind the point anyway
}

/* The smallest and largest number that fits. false: floating point. */
static bool WHOLE_RANGE(uint8_t TYPE, double *FROM, double *TO) {
    int BITS = 16 * POINT_REGISTERS(TYPE);
    switch (TYPE) {
    case POINT_F32:
    case POINT_F64:
        return false;
    case POINT_I16:
    case POINT_I32:
    case POINT_I64:
        *FROM = -ldexp(1, BITS - 1);
        *TO = ldexp(1, BITS - 1) - 1;
        return true;
    default:
        *FROM = 0;
        *TO = TYPE == POINT_BOOL ? 1 : ldexp(1, BITS) - 1;
        return true;
    }
}

bool POINT_ENCODE(const POINT_t *P, double VALUE, uint16_t OUT[4], JSON_WHY_t *WHY) {
    double FROM, TO;
    uint64_t X = 0;
    if (!isfinite(VALUE) || VALUE < P->MIN || VALUE > P->MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "VALUE MUST BE A NUMBER FROM %.10g TO %.10g", P->MIN, P->MAX);
        return false;
    }
    double RAW = (VALUE - P->OFFSET) / P->SCALE;
    if (!WHOLE_RANGE(P->TYPE, &FROM, &TO)) {
        float F = (float)RAW;
        uint32_t X32;
        memcpy(&X32, &F, sizeof(X32));
        if (P->TYPE == POINT_F32) {
            X = X32;
        } else {
            memcpy(&X, &RAW, sizeof(X));
        }
    } else {
        RAW = round(RAW);
        if (RAW < FROM || RAW > TO || fabs(RAW) > 9007199254740992.0) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "VALUE DOES NOT FIT INTO THE REGISTER OF %s", P->NAME);
            return false;
        }
        X = RAW < 0 ? (uint64_t)(int64_t)RAW : (uint64_t)RAW;
    }
    int N = POINT_REGISTERS(P->TYPE);
    for (int i = 0; i < N; i++) {
        uint16_t W = (uint16_t)(X >> 16 * (N - 1 - i));
        bool LOW_FIRST = P->ORDER == ORDER_CDAB || P->ORDER == ORDER_DCBA;
        bool SWAP = P->ORDER == ORDER_BADC || P->ORDER == ORDER_DCBA;
        OUT[LOW_FIRST ? N - 1 - i : i] = SWAP ? (uint16_t)(W << 8 | W >> 8) : W;
    }
    return true;
}

/* ==================== checking ==================== */
bool JSON_ONLY(const cJSON *O, const char *const *NAMES, size_t COUNT, JSON_WHY_t *WHY) {
    const cJSON *F;
    cJSON_ArrayForEach(F, O) {
        bool KNOWN = false;
        for (size_t i = 0; i < COUNT; i++) {
            KNOWN = KNOWN || strcmp(F->string, NAMES[i]) == 0;
        }
        if (!KNOWN) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%.24s MUST BE A KNOWN FIELD", F->string);
            return false;
        }
    }
    return true;
}

bool JSON_FIELD_DOUBLE(const cJSON *O, const char *KEY, double *OUT, bool *FOUND, JSON_WHY_t *WHY) {
    const cJSON *F = cJSON_GetObjectItemCaseSensitive(O, KEY);
    double V;
    if (FOUND != NULL) {
        *FOUND = false;
    }
    if (F == NULL || cJSON_IsNull(F)) {
        return true;
    }
    if (!JSON_NUMBER(O, KEY, &V) || !isfinite(V)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A NUMBER", KEY);
        return false;
    }
    *OUT = V;
    if (FOUND != NULL) {
        *FOUND = true;
    }
    return true;
}

bool JSON_WHY_LINE(const char *WHAT, int LINE, JSON_WHY_t *WHY) {
    size_t N = strlen(WHY->TEXT);
    N = N > sizeof(WHY->TEXT) - 24 ? sizeof(WHY->TEXT) - 24 : N;
    snprintf(WHY->TEXT + N, sizeof(WHY->TEXT) - N, " (%s, LINE %d)", WHAT, LINE);
    return false;
}

static bool POINT_READ(const cJSON *O, uint8_t ORDER, POINT_t *P, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME", "LABEL", "UNIT",       "FUNCTION", "ADDRESS",  "TYPE",
                                        "BIT",  "SCALE", "WORD_ORDER", "OFFSET",   "DECIMALS", "WRITE",
                                        "MIN",  "MAX",   "FORMULA",    "RAW_MIN",  "RAW_MAX",  "SLIDE",
                                        "DOT"};
    int FUNCTION = 3, ADDRESS = 0, BIT = -1, DECIMALS = 0, SLIDE = 0;
    int WORDS = ORDER;
    *P = (POINT_t){
        .SCALE = 1, .USED = true, .MIN = -HUGE_VAL, .MAX = HUGE_VAL, .RAW_MIN = -HUGE_VAL, .RAW_MAX = HUGE_VAL};
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "EACH LINE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", P->NAME, sizeof(P->NAME), true, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "LABEL", P->LABEL, sizeof(P->LABEL), false, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "UNIT", P->UNIT, sizeof(P->UNIT), false, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "FORMULA", P->FORMULA, sizeof(P->FORMULA), false, RULE_ANY, WHY)) {
        return false;
    }
    bool CALC = P->FORMULA[0] != '\0';
    if (CALC && cJSON_HasObjectItem(O, "ADDRESS")) {
        strlcpy(WHY->TEXT, "FORMULA MUST BE EMPTY FOR A VALUE WITH AN ADDRESS", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_FIELD_INT(O, "FUNCTION", 1, 4, false, &FUNCTION, WHY) ||
        !JSON_FIELD_INT(O, "ADDRESS", 0, 65535, !CALC, &ADDRESS, WHY)) {
        return false;
    }
    int TYPE = FUNCTION <= 2 ? POINT_BOOL : POINT_U16;
    if (!JSON_FIELD_CHOICE(O, "TYPE", TYPES, POINT_TYPES, &TYPE, WHY) ||
        !JSON_FIELD_CHOICE(O, "WORD_ORDER", WORD_ORDERS, ORDER_COUNT, &WORDS, WHY) ||
        !JSON_FIELD_INT(O, "BIT", 0, 15, false, &BIT, WHY) ||
        !JSON_FIELD_INT(O, "DECIMALS", 0, 6, false, &DECIMALS, WHY) ||
        !JSON_FIELD_INT(O, "SLIDE", 0, SLIDES_MAX, false, &SLIDE, WHY) ||
        !JSON_FIELD_DOUBLE(O, "SCALE", &P->SCALE, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "OFFSET", &P->OFFSET, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "MIN", &P->MIN, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "RAW_MIN", &P->RAW_MIN, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "RAW_MAX", &P->RAW_MAX, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "MAX", &P->MAX, NULL, WHY) ||
        !JSON_FIELD_BOOL(O, "WRITE", &P->WRITE, WHY) || !JSON_FIELD_BOOL(O, "DOT", &P->DOT, WHY)) {
        return false;
    }
    const char *BAD = NULL;
    if (P->NAME[0] == '\0') {
        BAD = "NAME IS EMPTY";
    } else if (P->SCALE == 0) {
        BAD = "SCALE MUST BE A NUMBER THAT IS NOT 0";
    } else if (FUNCTION <= 2 && TYPE != POINT_BOOL) {
        BAD = "TYPE MUST BE BOOL FOR FUNCTION 1 AND 2";
    } else if (BIT >= 0 && (FUNCTION <= 2 || POINT_REGISTERS(TYPE) > 1)) {
        BAD = "BIT MUST BE USED WITH ONE REGISTER ONLY";
    } else if (ADDRESS + POINT_REGISTERS(TYPE) > 65536) {
        BAD = "ADDRESS MUST BE LOWER, THE VALUE HAS MORE THAN ONE REGISTER";
    } else if (P->WRITE && (CALC || FUNCTION == 2 || FUNCTION == 4 || BIT >= 0)) {
        BAD = "WRITE MUST BE OFF, THIS KIND OF VALUE CAN ONLY BE READ";
    } else if (P->MIN > P->MAX) {
        BAD = "MIN MUST BE LOWER THAN MAX";
    } else if (P->RAW_MIN > P->RAW_MAX) {
        BAD = "RAW_MIN MUST BE LOWER THAN RAW_MAX";
    }
    if (BAD != NULL) {
        strlcpy(WHY->TEXT, BAD, sizeof(WHY->TEXT));
        return false;
    }
    if (TYPE == POINT_BOOL || BIT >= 0) {
        P->SCALE = 1;
        P->OFFSET = 0;
        P->DOT = false;
    }
    P->FUNCTION = CALC ? 0 : FUNCTION;
    P->ADDRESS = ADDRESS;
    P->TYPE = TYPE;
    P->ORDER = WORDS;
    P->BIT = BIT;
    P->DECIMALS = DECIMALS;
    P->SLIDE = SLIDE;
    return true;
}

static bool COMMAND_READ(const cJSON *O, COMMAND_t *C, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME", "LABEL", "FUNCTION", "ADDRESS", "VALUE"};
    int FUNCTION = 6, ADDRESS = 0, VALUE = 0;
    *C = (COMMAND_t){0};
    if (!cJSON_IsObject(O) || !JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", C->NAME, sizeof(C->NAME), true, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "LABEL", C->LABEL, sizeof(C->LABEL), false, RULE_ANY, WHY) ||
        !JSON_FIELD_INT(O, "FUNCTION", 5, 16, false, &FUNCTION, WHY) ||
        !JSON_FIELD_INT(O, "ADDRESS", 0, 65535, true, &ADDRESS, WHY) ||
        !JSON_FIELD_INT(O, "VALUE", 0, 65535, true, &VALUE, WHY)) {
        return false;
    }
    if (C->NAME[0] == '\0' || (FUNCTION != 5 && FUNCTION != 6 && FUNCTION != 16) || (FUNCTION == 5 && VALUE > 1)) {
        strlcpy(WHY->TEXT,
                C->NAME[0] == '\0' ? "NAME IS EMPTY"
                : FUNCTION == 5    ? "VALUE MUST BE 0 OR 1 FOR FUNCTION 5"
                                   : "FUNCTION MUST BE 5, 6 OR 16",
                sizeof(WHY->TEXT));
        return false;
    }
    C->FUNCTION = FUNCTION;
    C->ADDRESS = ADDRESS;
    C->VALUE = VALUE;
    return true;
}

/* false: no list or too long. A missing list is empty. */
static bool LIST_LENGTH(const cJSON *O, const char *KEY, int FROM, int TO, uint8_t *N, JSON_WHY_t *WHY) {
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(O, KEY);
    int COUNT = cJSON_GetArraySize(L);
    if ((L != NULL && !cJSON_IsArray(L)) || COUNT < FROM || COUNT > TO) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A LIST OF %d TO %d LINES", KEY, FROM, TO);
        return false;
    }
    *N = COUNT;
    return true;
}

typedef struct {
    const POINT_t *POINTS;
    int COUNT;
} ABOVE_t;

/* For the check of a formula. Only the lines above may be used, so there is no circle. */
static bool NAME_ABOVE(const char *NAME, double *OUT, void *ARG) {
    const ABOVE_t *A = ARG;
    *OUT = 1;
    for (int i = 0; i < A->COUNT; i++) {
        if (strcasecmp(A->POINTS[i].NAME, NAME) == 0) {
            return true;
        }
    }
    return false;
}

static bool FORMULA_CHECK(const TEMPLATE_t *T, int LINE, JSON_WHY_t *WHY) {
    ABOVE_t A = {.POINTS = T->POINTS, .COUNT = LINE};
    double V;
    const char *BAD = T->POINTS[LINE].FUNCTION == 0 ? CALCULATE(T->POINTS[LINE].FORMULA, NAME_ABOVE, &A, &V) : NULL;
    if (BAD == NULL || strncmp(BAD, "HAS NO RESULT", 13) == 0) { // with other values there may be one
        return true;
    }
    bool NAME = strstr(BAD, "NAME WITHOUT") != NULL;
    snprintf(WHY->TEXT, sizeof(WHY->TEXT), "FORMULA MUST BE CORRECT, IT %s",
             NAME ? "MAY ONLY USE NAMES OF THE LINES ABOVE" : BAD);
    return false;
}

/* The headings of the slides. The points name them by number. */
static bool SLIDES_READ(const cJSON *O, TEMPLATE_t *T, JSON_WHY_t *WHY) {
    const cJSON *S;
    int i = 0;
    if (!LIST_LENGTH(O, "SLIDES", 0, SLIDES_MAX, &T->SLIDE_COUNT, WHY)) {
        return false;
    }
    cJSON_ArrayForEach(S, cJSON_GetObjectItemCaseSensitive(O, "SLIDES")) {
        if (!cJSON_IsString(S) || strlen(S->valuestring) > SLIDE_LEN) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "SLIDES MUST BE TEXTS WITH AT MOST %d CHARACTERS", SLIDE_LEN);
            return false;
        }
        strlcpy(T->SLIDES[i++], S->valuestring, sizeof(SLIDE_t));
    }
    return true;
}

static bool LINES_READ(const cJSON *O, uint8_t ORDER, TEMPLATE_t *T, JSON_WHY_t *WHY) {
    if (!LIST_LENGTH(O, "POINTS", 1, TEMPLATE_POINTS_MAX, &T->POINT_COUNT, WHY) ||
        !LIST_LENGTH(O, "COMMANDS", 0, TEMPLATE_COMMANDS_MAX, &T->COMMAND_COUNT, WHY)) {
        return false;
    }
    const cJSON *L;
    int i = 0;
    cJSON_ArrayForEach(L, cJSON_GetObjectItemCaseSensitive(O, "POINTS")) {
        if (!POINT_READ(L, ORDER, &T->POINTS[i], WHY) || !FORMULA_CHECK(T, i, WHY)) {
            return JSON_WHY_LINE("POINTS", i + 1, WHY);
        }
        for (int j = 0; j < i; j++) {
            if (strcasecmp(T->POINTS[j].NAME, T->POINTS[i].NAME) == 0) {
                snprintf(WHY->TEXT, sizeof(WHY->TEXT), "NAME MUST BE DIFFERENT IN EACH LINE");
                return JSON_WHY_LINE("POINTS", i + 1, WHY);
            }
        }
        i++;
    }
    i = 0;
    cJSON_ArrayForEach(L, cJSON_GetObjectItemCaseSensitive(O, "COMMANDS")) {
        if (!COMMAND_READ(L, &T->COMMANDS[i], WHY)) {
            return JSON_WHY_LINE("COMMANDS", i + 1, WHY);
        }
        i++;
    }
    return true;
}

static bool TEMPLATE_READ(const cJSON *O, TEMPLATE_t *T, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"ID",        "NAME",           "MAKER",  "CATEGORY", "MAX_REGISTERS",
                                        "READ_GAPS", "WRITE_MULTIPLE", "POINTS", "COMMANDS", "WORD_ORDER",
                                        "NOTE",      "SLIDES",         "LOGIC"};
    int CATEGORY = CATEGORY_OTHER, ORDER = ORDER_ABCD, MAX = 60, GAPS = 0;
    memset(T, 0, sizeof(*T));
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "THE TEMPLATE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "ID", T->ID, sizeof(T->ID), true, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "NAME", T->NAME, sizeof(T->NAME), true, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "MAKER", T->MAKER, sizeof(T->MAKER), false, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "NOTE", T->NOTE, sizeof(T->NOTE), false, RULE_ANY, WHY) ||
        !JSON_FIELD_CHOICE(O, "CATEGORY", CATEGORIES, COUNT_OF(CATEGORIES), &CATEGORY, WHY) ||
        !JSON_FIELD_CHOICE(O, "WORD_ORDER", WORD_ORDERS, ORDER_COUNT, &ORDER, WHY) ||
        !JSON_FIELD_INT(O, "MAX_REGISTERS", 4, 125, false, &MAX, WHY) ||
        !JSON_FIELD_INT(O, "READ_GAPS", 0, 50, false, &GAPS, WHY) ||
        !JSON_FIELD_BOOL(O, "WRITE_MULTIPLE", &T->WRITE_MULTIPLE, WHY)) {
        return false;
    }
    if (T->ID[0] == '\0' || T->NAME[0] == '\0') {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS EMPTY", T->ID[0] == '\0' ? "ID" : "NAME");
        return false;
    }
    T->CATEGORY = CATEGORY;
    T->MAX_REGISTERS = MAX;
    T->READ_GAPS = GAPS;
    const cJSON *LOGIC = cJSON_GetObjectItemCaseSensitive(O, "LOGIC");
    if (LOGIC != NULL) {
        if (cJSON_HasObjectItem(O, "POINTS") || cJSON_HasObjectItem(O, "COMMANDS")) {
            strlcpy(WHY->TEXT, "POINTS AND COMMANDS MUST BE EMPTY, THEY COME FROM THE TAGS OF LOGIC", sizeof(WHY->TEXT));
            return false;
        }
        T->LOGIC = true;
        T->MAX_REGISTERS = 125;
        T->READ_GAPS = 1; // an on/off tag has a register that is not used
        T->WRITE_MULTIPLE = false;
        return SLIDES_READ(O, T, WHY) && LOGIC_POINTS(LOGIC, T, WHY);
    }
    return SLIDES_READ(O, T, WHY) && LINES_READ(O, ORDER, T, WHY);
}

/* ==================== list ==================== */
/* The caller holds LOCK, or is the only task that changes the list. */
static ENTRY_t *FIND(const char *ID) {
    for (size_t i = 0; ID[0] != '\0' && i < COUNT_OF(LIST); i++) {
        if (strcasecmp(LIST[i].ID, ID) == 0) {
            return &LIST[i];
        }
    }
    return NULL;
}

static bool TAKE(void) {
    if (LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        return true;
    }
    ESP_LOGE(TAG, "the list is busy");
    return false;
}

/* The full JSON of a template. NULL: not found, damaged or no memory. */
static cJSON *TEXT_OF(const char *ID) {
    char KEY[TEMPLATE_ID_LEN + 1] = "";
    const char *READY = NULL;
    if (!TAKE()) {
        return NULL;
    }
    const ENTRY_t *E = FIND(ID);
    if (E != NULL) {
        strlcpy(KEY, E->ID, sizeof(KEY));
        READY = E->TEXT;
    }
    xSemaphoreGive(LOCK);
    if (KEY[0] == '\0') {
        return NULL;
    }
    char *T = READY == NULL ? DEVICE_TEXT_LOAD(SPACE, KEY) : NULL;
    cJSON *O = cJSON_Parse(READY != NULL ? READY : T != NULL ? T : "");
    free(T);
    if (O == NULL) {
        ESP_LOGE(TAG, "%s cannot be read", KEY);
    }
    return O;
}

TEMPLATE_t *TEMPLATE_GET(const char *ID) {
    cJSON *O = TEXT_OF(ID);
    TEMPLATE_t *T = O != NULL ? MEMORY_GET(sizeof(*T)) : NULL;
    JSON_WHY_t WHY;
    if (T != NULL && !TEMPLATE_READ(O, T, &WHY)) {
        ESP_LOGE(TAG, "%s: %s", ID, WHY.TEXT);
        free(T);
        T = NULL;
    }
    cJSON_Delete(O);
    return T;
}

cJSON *TEMPLATE_LOGIC_GET(const char *ID) {
    cJSON *O = TEXT_OF(ID);
    cJSON *L = cJSON_DetachItemFromObjectCaseSensitive(O, "LOGIC");
    cJSON_Delete(O);
    return L;
}

static void ENTRY_FILL(ENTRY_t *E, const TEMPLATE_t *T, const char *TEXT) {
    strlcpy(E->ID, T->ID, sizeof(E->ID));
    strlcpy(E->NAME, T->NAME, sizeof(E->NAME));
    strlcpy(E->MAKER, T->MAKER, sizeof(E->MAKER));
    E->CATEGORY = T->CATEGORY;
    E->POINTS = T->POINT_COUNT;
    E->TEXT = TEXT;
    E->LOGIC = T->LOGIC;
}

static void LOAD_ONE(const char *TEXT, bool READY, int FROM, int TO) {
    cJSON *O = cJSON_Parse(TEXT);
    TEMPLATE_t *T = MEMORY_GET(sizeof(*T));
    JSON_WHY_t WHY = {"NO JSON"};
    bool OK = O != NULL && T != NULL && TEMPLATE_READ(O, T, &WHY);
    for (int i = FROM; OK && i < TO; i++) {
        if (LIST[i].ID[0] == '\0') {
            ENTRY_FILL(&LIST[i], T, READY ? TEXT : NULL);
            break;
        }
    }
    if (!OK) {
        ESP_LOGE(TAG, "a template is left out: %s", WHY.TEXT);
    }
    free(T);
    cJSON_Delete(O);
}

static void LOAD_OWN(const char *KEY, void *ARG) {
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    (void)ARG;
    if (T != NULL) {
        LOAD_ONE(T, false, READY_TEMPLATES_MAX, COUNT_OF(LIST));
    }
    free(T);
}

esp_err_t TEMPLATES_START(void) {
    int OWN = 0;
    LOCK = xSemaphoreCreateMutex();
    if (LOCK == NULL) {
        return ESP_ERR_NO_MEM;
    }
    static const char *const *const READY[] = {ENERGY_METER_TEMPLATES, SENSOR_TEMPLATES, PID_CONTROLLER_TEMPLATES,
                                               WATER_TEMPLATES, IO_TEMPLATES};
    for (size_t k = 0; k < COUNT_OF(READY); k++) {
        for (int i = 0; READY[k][i] != NULL; i++) {
            LOAD_ONE(READY[k][i], true, 0, READY_TEMPLATES_MAX);
        }
    }
    DEVICE_TEXT_EACH(SPACE, LOAD_OWN, NULL);
    for (size_t i = READY_TEMPLATES_MAX; i < COUNT_OF(LIST); i++) {
        OWN += LIST[i].ID[0] != '\0';
    }
    ESP_LOGI(TAG, "%d own templates", OWN);
    return ESP_OK;
}

/* ==================== web ==================== */
static cJSON *CHOICES_JSON(void) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddItemToObject(O, "CATEGORY", cJSON_CreateStringArray(CATEGORIES, COUNT_OF(CATEGORIES)));
    cJSON_AddItemToObject(O, "TYPE", cJSON_CreateStringArray(TYPES, POINT_TYPES));
    cJSON_AddItemToObject(O, "WORD_ORDER", cJSON_CreateStringArray(WORD_ORDERS, ORDER_COUNT));
    cJSON_AddNumberToObject(O, "POINTS_MAX", TEMPLATE_POINTS_MAX);
    cJSON_AddNumberToObject(O, "COMMANDS_MAX", TEMPLATE_COMMANDS_MAX);
    cJSON_AddNumberToObject(O, "TEMPLATES_MAX", TEMPLATES_MAX);
    return O;
}

static esp_err_t LIST_GET(httpd_req_t *req) {
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (size_t i = 0; A != NULL && i < COUNT_OF(LIST); i++) {
        if (LIST[i].ID[0] == '\0') {
            continue;
        }
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "ID", LIST[i].ID);
        cJSON_AddStringToObject(O, "NAME", LIST[i].NAME);
        cJSON_AddStringToObject(O, "MAKER", LIST[i].MAKER);
        cJSON_AddStringToObject(O, "CATEGORY", CATEGORIES[LIST[i].CATEGORY]);
        cJSON_AddNumberToObject(O, "POINTS", LIST[i].POINTS);
        cJSON_AddBoolToObject(O, "READY", LIST[i].TEXT != NULL);
        cJSON_AddBoolToObject(O, "LOGIC", LIST[i].LOGIC);
        cJSON_AddNumberToObject(O, "USED_BY", DEVICES_WITH(LIST[i].ID));
        cJSON_AddItemToArray(A, O);
    }
    cJSON_AddItemToObject(D, "CHOICES", CHOICES_JSON());
    return DCN_API_DATA(req, D);
}

static const char *ID_OF(const char *PATH) {
    return strncmp(PATH, PATH_HEAD, strlen(PATH_HEAD)) == 0 ? PATH + strlen(PATH_HEAD) : "";
}

static esp_err_t ONE_GET(httpd_req_t *req) {
    char PATH[64];
    const char *FROM = req->uri + strlen(DCN_API_BASE);
    snprintf(PATH, sizeof(PATH), "%.*s", (int)strcspn(FROM, "?"), FROM);
    cJSON *O = TEXT_OF(ID_OF(PATH));
    return O != NULL ? DCN_API_DATA(req, O) : DCN_API_REPLY(req, 404, "THIS TEMPLATE DOES NOT EXIST");
}

/* T is checked. OLD: NULL for a new template. */
static void SAVE(const DCN_CHANGE_t *C, DCN_ANSWER_t *A, const TEMPLATE_t *T, ENTRY_t *OLD) {
    ENTRY_t *E = OLD;
    for (size_t i = READY_TEMPLATES_MAX; E == NULL && i < COUNT_OF(LIST); i++) {
        E = LIST[i].ID[0] == '\0' ? &LIST[i] : NULL;
    }
    if (E == NULL) {
        DCN_REFUSE(A, 409, "AT MOST %d OWN TEMPLATES", TEMPLATES_MAX);
        return;
    }
    char *TEXT = cJSON_PrintUnformatted(C->BODY);
    esp_err_t r = TEXT != NULL ? DEVICE_TEXT_SAVE(SPACE, T->ID, TEXT) : ESP_ERR_NO_MEM;
    free(TEXT);
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", DEVICE_TEXT_WHY(r));
        return;
    }
    if (TAKE()) {
        ENTRY_FILL(E, T, NULL);
        xSemaphoreGive(LOCK);
    }
    DEVICES_TEMPLATE_CHANGED(T->ID);
    strlcpy(A->FIELDS, T->ID, sizeof(A->FIELDS));
    A->STATUS = OLD == NULL ? 201 : 200;
    DCN_SAY(A, "SAVED");
}

static void DELETE_ONE(ENTRY_t *E, DCN_ANSWER_t *A) {
    int N = DEVICES_WITH(E->ID);
    if (N > 0) {
        DCN_REFUSE(A, 409, "%d DEVICES USE THIS TEMPLATE", N);
        return;
    }
    /* CHANGE 2026-12-31: own slave types count too. REASON: the type then had an answer without its template. */
    char TYPE[OPERATION_LEN + 1];
    if (SETUP_MENU_USES(E->ID, TYPE, sizeof(TYPE))) {
        DCN_REFUSE(A, 409, "THE SLAVE TYPE %s USES THIS TEMPLATE", TYPE);
        return;
    }
    esp_err_t r = DEVICE_TEXT_DELETE(SPACE, E->ID);
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT DELETED: %s", DEVICE_TEXT_WHY(r));
        return;
    }
    strlcpy(A->FIELDS, E->ID, sizeof(A->FIELDS));
    if (TAKE()) {
        memset(E, 0, sizeof(*E));
        xSemaphoreGive(LOCK);
    }
    DCN_SAY(A, "DELETED");
}

/* POST /templates, PUT and DELETE /templates/<ID> */
static void APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    bool NEW = strcmp(C->METHOD, "POST") == 0;
    ENTRY_t *E = NEW ? NULL : FIND(ID_OF(C->PATH));
    JSON_WHY_t WHY;
    if (!NEW && (E == NULL || E->TEXT != NULL)) {
        DCN_REFUSE(A, E == NULL ? 404 : 409,
                   E == NULL ? "THIS TEMPLATE DOES NOT EXIST" : "A READY TEMPLATE CANNOT BE CHANGED, COPY IT");
        return;
    }
    if (strcmp(C->METHOD, "DELETE") == 0) {
        DELETE_ONE(E, A);
        return;
    }
    TEMPLATE_t *T = MEMORY_GET(sizeof(*T));
    if (T == NULL) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    if (!TEMPLATE_READ(C->BODY, T, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
    } else if (NEW && FIND(T->ID) != NULL) {
        DCN_REFUSE(A, 409, "A TEMPLATE WITH THIS ID EXISTS");
    } else if (!NEW && strcmp(T->ID, E->ID) != 0) {
        DCN_REFUSE(A, 400, "ID MUST BE %s, IT CANNOT BE CHANGED", E->ID);
    } else if (!NEW && (!DEVICES_TEMPLATE_FITS(T, &WHY) ||
                        (T->LOGIC && !LOGIC_TEMPLATE_FITS(cJSON_GetObjectItemCaseSensitive(C->BODY, "LOGIC"), T->ID, &WHY)))) {
        DCN_REFUSE(A, 409, "%s", WHY.TEXT);
    } else {
        SAVE(C, A, T, E);
    }
    free(T);
}

void TEMPLATES_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/templates",
         .PLACE = "TEMPLATES",
         .GET = LIST_GET,
         .APPLY = APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_TEMPLATES,
         .ALSO = {MODULE_CONFIGURATION, MODULE_DEVICES}},
        {.URI = "/templates/*",
         .PLACE = "TEMPLATES",
         .GET = ONE_GET,
         .APPLY = APPLY,
         .METHODS = DCN_PUT | DCN_DELETE,
         .MODULE = MODULE_TEMPLATES,
         .ALSO = {MODULE_CONFIGURATION, MODULE_DEVICES}},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
