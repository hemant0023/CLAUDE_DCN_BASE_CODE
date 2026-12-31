/*
 * SLAVE_ALARM.c - see SLAVE_ALARM.h
 *
 * Settings and rules of the alarms of one slave. APP_DEVICE.c holds them with the slave and asks after each reading.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ALARMS.h"
#include "HEAP_DEBUG.h"
#include "IO_PINS.h"
#include "SLAVE_ALARM.h"

#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))

/* ==================== settings ==================== */
static bool REFUSE(JSON_WHY_t *WHY, const char *TEXT) {
    snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s", TEXT);
    return false;
}

/* The place of a value in the list. -1: not there, or switched off. */
static int PLACE(const char *NAME, const POINT_t *POINTS, int COUNT) {
    for (int i = 0; i < COUNT; i++) {
        if (POINTS[i].USED && strcasecmp(POINTS[i].NAME, NAME) == 0) {
            return i;
        }
    }
    return -1;
}

/* NULL: the numbers fit together. */
static const char *WRONG(const SLAVE_ALARM_t *S, bool HAS_REFERENCE) {
    if (HAS_REFERENCE) {
        return S->REFERENCE == S->POINT         ? "REFERENCE MUST BE ANOTHER VALUE THAN POINT"
               : S->BAND <= 0                   ? "BAND MUST BE LARGER THAN 0"
               : S->HYSTERESIS >= S->BAND       ? "HYSTERESIS MUST BE SMALLER THAN BAND"
                                                : NULL;
    }
    if (!S->HAS_LOW && !S->HAS_HIGH) {
        return "LOW OR HIGH IS MISSING";
    }
    if (S->HAS_LOW && S->HAS_HIGH) {
        return S->LOW >= S->HIGH                        ? "LOW MUST BE LOWER THAN HIGH"
               : S->HYSTERESIS * 2 >= S->HIGH - S->LOW  ? "HYSTERESIS MUST BE SMALLER THAN HALF OF HIGH MINUS LOW"
                                                        : NULL;
    }
    return NULL;
}

/* "#RRGGBB". A missing colour stays as it is. */
static bool COLOR_READ(const cJSON *O, const char *KEY, uint32_t *OUT, JSON_WHY_t *WHY) {
    char T[8] = "";
    if (!JSON_FIELD_RULE(O, KEY, T, sizeof(T), false, RULE_ANY, WHY)) {
        return false;
    }
    if (T[0] == '\0') {
        return true;
    }
    if (T[0] != '#' || strlen(T) != 7 || strspn(T + 1, "0123456789abcdefABCDEF") != 6) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE LIKE #D93025", KEY);
        return false;
    }
    *OUT = strtoul(T + 1, NULL, 16);
    return true;
}

static bool ALARM_READ(const cJSON *O, const POINT_t *POINTS, int COUNT, SLAVE_ALARM_t *A, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME",      "ENABLED",    "POINT",  "LOW",          "HIGH",      "BAND",
                                        "REFERENCE", "HYSTERESIS", "OUTPUT", "COLOR_NORMAL", "COLOR_LOW", "COLOR_HIGH"};
    char POINT[POINT_NAME_LEN + 1] = "", REFERENCE[POINT_NAME_LEN + 1] = "";
    int PIN = 0;
    *A = (SLAVE_ALARM_t){.ENABLED = true, .COLORS = {0x188038, 0xFBC02D, 0xD93025}}; // green, yellow, red
    if (!cJSON_IsObject(O)) {
        return REFUSE(WHY, "EACH LINE MUST BE AN OBJECT");
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) || !JSON_FIELD_BOOL(O, "ENABLED", &A->ENABLED, WHY) ||
        !JSON_FIELD_RULE(O, "NAME", A->NAME, sizeof(A->NAME), false, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "POINT", POINT, sizeof(POINT), false, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "REFERENCE", REFERENCE, sizeof(REFERENCE), false, RULE_CODE, WHY) ||
        !JSON_FIELD_DOUBLE(O, "LOW", &A->LOW, &A->HAS_LOW, WHY) ||
        !JSON_FIELD_DOUBLE(O, "HIGH", &A->HIGH, &A->HAS_HIGH, WHY) ||
        !JSON_FIELD_DOUBLE(O, "BAND", &A->BAND, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "HYSTERESIS", &A->HYSTERESIS, NULL, WHY) ||
        !JSON_FIELD_INT(O, "OUTPUT", 0, ALARM_OUTPUT_LAST, false, &PIN, WHY) ||
        !COLOR_READ(O, "COLOR_NORMAL", &A->COLORS[COLOR_OF_NORMAL], WHY) ||
        !COLOR_READ(O, "COLOR_LOW", &A->COLORS[COLOR_OF_LOW], WHY) ||
        !COLOR_READ(O, "COLOR_HIGH", &A->COLORS[COLOR_OF_HIGH], WHY)) {
        return false;
    }
    A->OUTPUT = PIN;
    A->STATE = A->ENABLED ? ALARM_NO_VALUE : ALARM_IS_OFF;
    int P = PLACE(POINT, POINTS, COUNT), R = PLACE(REFERENCE, POINTS, COUNT);
    A->POINT = P < 0 ? 0 : P;
    A->REFERENCE = R < 0 ? 0 : R;
    if (!A->ENABLED) {
        return true; // half filled settings are kept until it is switched on
    }
    if (P < 0 || (REFERENCE[0] != '\0' && R < 0)) {
        return REFUSE(WHY, P < 0 ? "POINT MUST BE A VALUE THAT IS READ" : "REFERENCE MUST BE A VALUE THAT IS READ");
    }
    if (A->HYSTERESIS < 0) {
        return REFUSE(WHY, "HYSTERESIS MUST BE 0 OR MORE");
    }
    const char *NO = WRONG(A, REFERENCE[0] != '\0');
    A->BAND = REFERENCE[0] != '\0' ? A->BAND : 0;
    if (A->NAME[0] == '\0') {
        strlcpy(A->NAME, POINTS[P].LABEL[0] != '\0' ? POINTS[P].LABEL : POINTS[P].NAME, sizeof(A->NAME));
    }
    return NO == NULL || REFUSE(WHY, NO);
}

bool SLAVE_ALARMS_READ(const cJSON *L, const POINT_t *POINTS, int COUNT, SLAVE_ALARM_t **OUT, uint8_t *OUT_COUNT,
                       JSON_WHY_t *WHY) {
    int N = cJSON_GetArraySize(L), LINE = 0;
    const cJSON *O;
    *OUT = NULL;
    *OUT_COUNT = 0;
    if (L == NULL || (cJSON_IsArray(L) && N == 0)) {
        return true;
    }
    if (!cJSON_IsArray(L) || N > SLAVE_ALARMS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "ALARMS MUST BE A LIST OF UP TO %d ALARMS", SLAVE_ALARMS_MAX);
        return false;
    }
    SLAVE_ALARM_t *A = MEMORY_GET(N * sizeof(*A));
    if (A == NULL) {
        return REFUSE(WHY, "NOT ENOUGH MEMORY");
    }
    cJSON_ArrayForEach(O, L) {
        if (!ALARM_READ(O, POINTS, COUNT, &A[LINE], WHY)) {
            free(A);
            return JSON_WHY_LINE("ALARMS", LINE + 1, WHY);
        }
        LINE++;
    }
    *OUT = A;
    *OUT_COUNT = N;
    return true;
}

/* ==================== rules ==================== */
const char *SLAVE_ALARM_NAME(uint8_t STATE) {
    static const char *const NAMES[] = {"OFF", "NO_VALUE", "NORMAL", "LOW", "HIGH"};
    return NAMES[STATE < COUNT_OF(NAMES) ? STATE : 0];
}

bool SLAVE_ALARM_LOOK(SLAVE_ALARM_t *A, const double *VALUE, const double *REFERENCE) {
    bool FOLLOWS = A->BAND > 0;
    uint8_t BEFORE = A->STATE;
    if (!A->ENABLED || VALUE == NULL || (FOLLOWS && REFERENCE == NULL)) {
        A->STATE = A->ENABLED ? ALARM_NO_VALUE : ALARM_IS_OFF;
        A->SILENT = false;
        return A->STATE != BEFORE;
    }
    A->LOW_NOW = FOLLOWS ? *REFERENCE - A->BAND : A->HAS_LOW ? A->LOW : -INFINITY;
    A->HIGH_NOW = FOLLOWS ? *REFERENCE + A->BAND : A->HAS_HIGH ? A->HIGH : INFINITY;
    double LOW = A->LOW_NOW + (BEFORE == ALARM_IS_LOW ? A->HYSTERESIS : 0);
    double HIGH = A->HIGH_NOW - (BEFORE == ALARM_IS_HIGH ? A->HYSTERESIS : 0);
    A->STATE = *VALUE < LOW ? ALARM_IS_LOW : *VALUE > HIGH ? ALARM_IS_HIGH : ALARM_NORMAL;
    A->SILENT = A->SILENT && A->STATE == BEFORE; // from low to high is a new alarm
    return A->STATE != BEFORE;
}

void SLAVE_ALARMS_TEXT(const SLAVE_ALARM_t *A, int COUNT, char *OUT, size_t SIZE) {
    size_t N = 0;
    bool ANY = false;
    OUT[0] = '\0';
    for (int i = 0; i < COUNT; i++) {
        ANY = ANY || A[i].ENABLED;
        if (A[i].STATE >= ALARM_IS_LOW && N < SIZE) {
            N += snprintf(OUT + N, SIZE - N, "%s%s %s", N > 0 ? ", " : "", A[i].NAME, SLAVE_ALARM_NAME(A[i].STATE));
        }
    }
    if (ANY && N == 0) {
        strlcpy(OUT, "NORMAL", SIZE);
    }
}

static void COLOR_ADD(cJSON *O, const char *KEY, uint32_t COLOR) {
    char T[10];
    snprintf(T, sizeof(T), "#%06X", (unsigned)(COLOR & 0xFFFFFF));
    cJSON_AddStringToObject(O, KEY, T);
}

static void LIMIT_ADD(cJSON *O, const char *KEY, bool KNOWN, double LIMIT) {
    cJSON_AddItemToObject(O, KEY, KNOWN && isfinite(LIMIT) ? cJSON_CreateNumber(LIMIT) : cJSON_CreateNull());
}

cJSON *SLAVE_ALARMS_JSON(const SLAVE_ALARM_t *A, int COUNT, const POINT_t *POINTS) {
    cJSON *L = cJSON_CreateArray();
    for (int i = 0; i < COUNT; i++, A++) {
        if (!A->ENABLED) {
            continue;
        }
        bool KNOWN = A->STATE >= ALARM_NORMAL;
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "NAME", A->NAME);
        cJSON_AddStringToObject(O, "STATE", SLAVE_ALARM_NAME(A->STATE));
        cJSON_AddStringToObject(O, "POINT", POINTS[A->POINT].NAME);
        if (A->BAND > 0) {
            cJSON_AddStringToObject(O, "REFERENCE", POINTS[A->REFERENCE].NAME);
        }
        LIMIT_ADD(O, "LOW", KNOWN, A->LOW_NOW);
        LIMIT_ADD(O, "HIGH", KNOWN, A->HIGH_NOW);
        cJSON_AddNumberToObject(O, "OUTPUT", A->OUTPUT);
        cJSON_AddBoolToObject(O, "SILENT", A->SILENT);
        COLOR_ADD(O, "COLOR_NORMAL", A->COLORS[COLOR_OF_NORMAL]);
        COLOR_ADD(O, "COLOR_LOW", A->COLORS[COLOR_OF_LOW]);
        COLOR_ADD(O, "COLOR_HIGH", A->COLORS[COLOR_OF_HIGH]);
        cJSON_AddItemToArray(L, O);
    }
    return L;
}

/* ==================== outputs ==================== */
static uint16_t READY; // pins that are outputs for alarms already
static uint16_t ON;    // what they got last
static bool RINGS_NOW;

cJSON *SLAVE_ALARM_HOOTER_JSON(void) {
    uint8_t PIN = ALARMS_HOOTER_PIN();
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "PIN", PIN);
    cJSON_AddBoolToObject(O, "ON", PIN > 0 && (ON & (1U << (PIN - 1))) != 0);
    cJSON_AddBoolToObject(O, "WANTED", RINGS_NOW);
    return O;
}

void SLAVE_ALARM_OUTPUTS(uint16_t TAKEN, uint16_t PINS, bool RINGS) {
    uint8_t HOOTER = ALARMS_HOOTER_PIN();
    RINGS_NOW = RINGS;
    if (HOOTER > 0) {
        TAKEN |= 1U << (HOOTER - 1);
        PINS |= RINGS ? 1U << (HOOTER - 1) : 0;
    }
    uint16_t WORK = (PINS ^ ON) | (TAKEN & ~READY); // a new pin is switched off at once, so a lamp does not stay on
    for (int i = 0; WORK != 0 && i < 16; i++) {
        uint16_t BIT = 1U << i;
        if ((WORK & BIT) != 0 && IO_PINS_ALARM_SET(i + 1, PINS & BIT)) {
            ON = (PINS & BIT) != 0 ? ON | BIT : ON & ~BIT; // else once more at the next look
            READY |= BIT;
        }
    }
}
