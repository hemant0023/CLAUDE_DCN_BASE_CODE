/*
 * LOGIC_PROGRAM.c
 *
 * Reads and checks the part LOGIC of a template, see LOGIC.h. Every list gets only the memory for the lines that it
 * has. Names become numbers here, so the engine does not compare texts, except in formulas.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "CALCULATION.h"
#include "HEAP_DEBUG.h"
#include "LOGIC.h"

#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define CYCLE_MIN_MS 20
#define CYCLE_MAX_MS 5000

const char *const LOGIC_KINDS[TAG_KINDS] = {"INPUT", "OUTPUT", "PWM",    "ADC",   "DAC",
                                            "SLAVE", "BIT",    "NUMBER", "TIMER", "COUNTER"};
const char *const LOGIC_CONTACTS[CONTACT_TYPES] = {"NO", "NC", "RISE", "FALL", "LOST", "GT",
                                                   "GE", "LT", "LE",   "EQ",   "NE"};
const char *const LOGIC_OUTS[OUT_TYPES] = {"COIL", "SET", "RESET", "TON", "TOF", "TP", "TONR", "CTU", "CTD", "MOVE",
                                           "HYSTERESIS", "BLINK", "SCALE", "LAG1", "RAMP", "INTEGRAL", "PID", "NCOIL",
                                           "PCOIL", "FCOIL", "TOGGLE", "SR", "RS"};

/* The parameters of the function blocks. */
typedef enum { ARG_NEEDED, ARG_ABOVE_0, ARG_OPTIONAL } ARG_RULE_t;
typedef struct {
    const char *NAME;
    ARG_RULE_t RULE; // ARG_ABOVE_0: a number must be above 0. ARG_OPTIONAL: ELSE when it is missing
    double ELSE;
} ARG_t;
#define NEED(TEXT) {TEXT, ARG_NEEDED, 0}
#define ABOVE_0(TEXT) {TEXT, ARG_ABOVE_0, 0}
#define OPTION(TEXT, VALUE) {TEXT, ARG_OPTIONAL, VALUE}
static const ARG_t BLOCKS[OUT_TYPES - OUT_HYSTERESIS][LOGIC_ARGS_MAX] = {
    {NEED("IN"), NEED("ON_AT"), NEED("OFF_AT")},
    {ABOVE_0("ON_S"), ABOVE_0("OFF_S")},
    {NEED("IN"), NEED("IN_MIN"), NEED("IN_MAX"), NEED("OUT_MIN"), NEED("OUT_MAX")},
    {NEED("IN"), ABOVE_0("T")},
    {NEED("IN"), ABOVE_0("UP"), ABOVE_0("DOWN")},
    {NEED("IN"), ABOVE_0("PER_S")},
    {NEED("PV"), NEED("SP"), ABOVE_0("KP"), OPTION("TI", 0), OPTION("TD", 0), OPTION("OUT_MIN", 0),
     OPTION("OUT_MAX", 100), OPTION("AUTO", 1), OPTION("MAN", 0)},
    {NEED(NULL)}, // the coils have no parameters, only their memory
    {NEED(NULL)},
    {NEED(NULL)},
    {NEED(NULL)},
    {NEED("R")},
    {NEED("R")},
};

int LOGIC_ARGS(int TYPE) {
    int N = 0;
    while (TYPE >= OUT_HYSTERESIS && N < LOGIC_ARGS_MAX && BLOCKS[TYPE - OUT_HYSTERESIS][N].NAME != NULL) {
        N++;
    }
    return N;
}

static bool SAY(JSON_WHY_t *WHY, const char *TEXT) {
    strlcpy(WHY->TEXT, TEXT, sizeof(WHY->TEXT));
    return false;
}

/* The lines of a list. -1: no list, or too long. A missing list is empty. */
static int LENGTH(const cJSON *O, const char *KEY, int MOST, JSON_WHY_t *WHY) {
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(O, KEY);
    int N = cJSON_GetArraySize(L);
    if ((L != NULL && !cJSON_IsArray(L)) || N > MOST) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A LIST OF AT MOST %d LINES", KEY, MOST);
        return -1;
    }
    return N;
}

/* ==================== tags ==================== */
static int FIND(const LOGIC_PROGRAM_t *P, const char *NAME) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        if (strcasecmp(P->TAGS[i].NAME, NAME) == 0) {
            return i;
        }
    }
    return -1;
}

static bool PIN_READ(const cJSON *O, LOGIC_TAG_t *G, JSON_WHY_t *WHY) {
    char PIN[8] = "";
    char *END = PIN;
    if (!JSON_FIELD_RULE(O, "PIN", PIN, sizeof(PIN), true, RULE_CODE, WHY)) {
        return false;
    }
    bool GPIO = strncmp(PIN, "GPIO", 4) == 0;
    const char *DIGITS = PIN + (GPIO ? 4 : 1);
    long N = (GPIO || PIN[0] == 'C') && DIGITS[0] >= '0' && DIGITS[0] <= '9' ? strtol(DIGITS, &END, 10) : -1;
    if (N < (GPIO ? 0 : 1) || N > (GPIO ? 48 : 16) || *END != '\0') {
        return SAY(WHY, "PIN MUST BE C1 TO C16, OR A PIN OF THE CHIP SUCH AS GPIO4");
    }
    G->PIN = GPIO ? LOGIC_PIN_GPIO + N : N;
    return true;
}

static bool PLACE_READ(const cJSON *O, LOGIC_TAG_t *G, JSON_WHY_t *WHY) {
    static const char *const PULLS[PULL_COUNT] = {"NONE", "UP", "DOWN"};
    int CHANNEL = 0, PULL = PULL_NONE;
    bool CHIP = G->KIND == TAG_DAC || (G->KIND == TAG_ADC && !cJSON_HasObjectItem(O, "PIN"));
    if (CHIP ? !JSON_FIELD_INT(O, "CHANNEL", 1, 64, true, &CHANNEL, WHY) : !PIN_READ(O, G, WHY)) {
        return false;
    }
    if (!JSON_FIELD_CHOICE(O, "PULL", PULLS, PULL_COUNT, &PULL, WHY)) {
        return false;
    }
    G->CHANNEL = CHANNEL;
    G->PULL = PULL;
    const char *NO = LOGIC_IO_IMPOSSIBLE(G);
    return NO == NULL || SAY(WHY, NO);
}

static bool SLAVE_READ(const cJSON *O, LOGIC_TAG_t *G, JSON_WHY_t *WHY) {
    int DEVICE = 0, EVERY = 1;
    if (!JSON_FIELD_INT(O, "DEVICE", 1, 255, true, &DEVICE, WHY) ||
        !JSON_FIELD_INT(O, "EVERY_S", 1, 3600, false, &EVERY, WHY) ||
        !JSON_FIELD_RULE(O, "POINT", G->POINT, sizeof(G->POINT), true, RULE_CODE, WHY)) {
        return false;
    }
    G->DEVICE = DEVICE;
    G->EVERY_S = EVERY;
    return G->POINT[0] != '\0' || SAY(WHY, "POINT IS EMPTY");
}

static bool RANGES_READ(const cJSON *O, LOGIC_TAG_t *G, JSON_WHY_t *WHY) {
    double A = 0, B = G->KIND == TAG_ADC ? 3000 : 2048;
    uint32_t F = 1000;
    G->FROM = 0;
    G->TO = 100;
    G->MIN = -HUGE_VAL;
    G->MAX = HUGE_VAL;
    if (!JSON_FIELD_DOUBLE(O, "MV_FROM", &A, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "MV_TO", &B, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "FROM", &G->FROM, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "TO", &G->TO, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "SAFE", &G->SAFE, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "START", &G->START, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "MIN", &G->MIN, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "MAX", &G->MAX, NULL, WHY) ||
        !JSON_FIELD_U32(O, "FREQUENCY", 5, 40000, false, &F, WHY)) {
        return false;
    }
    G->MV_FROM = A;
    G->MV_TO = B;
    G->FREQUENCY = F;
    if ((G->KIND == TAG_ADC || G->KIND == TAG_DAC) && (A < 0 || !(A < B))) {
        return SAY(WHY, "MV_FROM MUST BE FROM 0 AND LOWER THAN MV_TO");
    }
    if ((G->KIND == TAG_ADC || G->KIND == TAG_DAC) && G->FROM == G->TO) {
        return SAY(WHY, "FROM AND TO MUST BE DIFFERENT");
    }
    if (G->MIN > G->MAX) {
        return SAY(WHY, "MIN MUST BE LOWER THAN MAX");
    }
    if (G->KIND == TAG_NUMBER && (G->START < G->MIN || G->START > G->MAX)) {
        return SAY(WHY, "START MUST BE FROM MIN TO MAX");
    }
    if (G->KIND == TAG_PWM && (G->SAFE < 0 || G->SAFE > 100)) {
        return SAY(WHY, "SAFE MUST BE A NUMBER FROM 0 TO 100");
    }
    return true;
}

static bool TAG_READ(const cJSON *O, LOGIC_TAG_t *G, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {
        "NAME",    "KIND",   "LABEL",    "UNIT",  "DECIMALS", "SLIDE",     "PIN",     "INVERT", "PULL",
        "SAFE",    "CHANNEL", "INTERLOCK", "FREQUENCY", "MV_FROM", "MV_TO",  "FROM",    "TO",     "DEVICE",
        "POINT",   "WRITE",  "EVERY_S",  "START", "KEEP",     "PULSE",     "MIN",     "MAX"};
    int KIND = -1;
    if (!cJSON_IsObject(O)) {
        return SAY(WHY, "EACH LINE MUST BE AN OBJECT");
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", G->NAME, sizeof(G->NAME), true, RULE_CODE, WHY) ||
        !JSON_FIELD_CHOICE(O, "KIND", LOGIC_KINDS, TAG_KINDS, &KIND, WHY)) {
        return false;
    }
    /* A formula reads a name up to the first other character, so - is not possible here. */
    if (G->NAME[0] == '\0' || (G->NAME[0] >= '0' && G->NAME[0] <= '9') || strchr(G->NAME, '-') != NULL) {
        return SAY(WHY, "NAME MUST BE LETTERS, DIGITS AND _, AND BEGIN WITH A LETTER");
    }
    if (KIND < 0) {
        return SAY(WHY, "KIND IS MISSING");
    }
    G->KIND = KIND;
    G->ON_OFF = KIND == TAG_INPUT || KIND == TAG_OUTPUT || KIND == TAG_BIT;
    if (!JSON_FIELD_BOOL(O, "INVERT", &G->INVERT, WHY) || !JSON_FIELD_BOOL(O, "WRITE", &G->WRITE, WHY) ||
        !JSON_FIELD_BOOL(O, "KEEP", &G->KEEP, WHY) || !JSON_FIELD_BOOL(O, "PULSE", &G->PULSE, WHY) ||
        !RANGES_READ(O, G, WHY)) {
        return false;
    }
    if (G->ON_OFF) {
        G->SAFE = G->SAFE != 0;
        G->START = G->START != 0;
    }
    if (G->WRITE && KIND != TAG_SLAVE && KIND != TAG_BIT && KIND != TAG_NUMBER) {
        return SAY(WHY, "WRITE MUST BE OFF, THIS KIND OF TAG CANNOT BE CHANGED");
    }
    if (KIND == TAG_SLAVE) {
        return SLAVE_READ(O, G, WHY);
    }
    return KIND > TAG_DAC || PLACE_READ(O, G, WHY);
}

/* The names of an interlock can be those of later tags, so they are read when all tags are there. */
static bool INTERLOCK_READ(const cJSON *O, LOGIC_PROGRAM_t *P, int TAG, JSON_WHY_t *WHY) {
    const cJSON *X;
    LOGIC_TAG_t *G = &P->TAGS[TAG];
    if (LENGTH(O, "INTERLOCK", LOGIC_TAGS_MAX, WHY) < 0) {
        return false;
    }
    cJSON_ArrayForEach(X, cJSON_GetObjectItemCaseSensitive(O, "INTERLOCK")) {
        int N = cJSON_IsString(X) ? FIND(P, X->valuestring) : -1;
        if (G->KIND != TAG_OUTPUT || N < 0 || N == TAG || P->TAGS[N].KIND != TAG_OUTPUT) {
            return SAY(WHY, "INTERLOCK MUST BE THE NAMES OF OTHER OUTPUTS");
        }
        G->INTERLOCK |= 1ULL << N;
        P->TAGS[N].INTERLOCK |= 1ULL << TAG; // it always works in both directions
    }
    return true;
}

/* Two tags on one pin would work against each other. */
static bool PIN_TWICE(const LOGIC_PROGRAM_t *P, int TAG) {
    const LOGIC_TAG_t *G = &P->TAGS[TAG];
    for (int i = 0; i < TAG && G->KIND <= TAG_DAC; i++) {
        const LOGIC_TAG_t *X = &P->TAGS[i];
        bool SAME_SIDE = (X->KIND == TAG_DAC) == (G->KIND == TAG_DAC);
        if (X->KIND <= TAG_DAC && ((G->PIN > 0 && X->PIN == G->PIN) ||
                                   (G->CHANNEL > 0 && X->CHANNEL == G->CHANNEL && SAME_SIDE))) {
            return true;
        }
    }
    return false;
}

static bool TAGS_READ(const cJSON *O, LOGIC_PROGRAM_t *P, JSON_WHY_t *WHY) {
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(O, "TAGS");
    const cJSON *X;
    int N = LENGTH(O, "TAGS", LOGIC_TAGS_MAX, WHY);
    if (N <= 0) {
        return N < 0 ? false : SAY(WHY, "TAGS MUST BE A LIST WITH AT LEAST ONE LINE");
    }
    P->TAGS = MEMORY_GET(N * sizeof(LOGIC_TAG_t));
    P->STATES = MEMORY_GET(N * sizeof(LOGIC_STATE_t));
    if (P->TAGS == NULL || P->STATES == NULL) {
        return SAY(WHY, "NOT ENOUGH MEMORY");
    }
    cJSON_ArrayForEach(X, L) {
        int i = P->TAG_COUNT;
        if (!TAG_READ(X, &P->TAGS[i], WHY)) {
            return JSON_WHY_LINE("TAGS", i + 1, WHY);
        }
        if (FIND(P, P->TAGS[i].NAME) >= 0) {
            SAY(WHY, "NAME MUST BE DIFFERENT IN EACH LINE");
            return JSON_WHY_LINE("TAGS", i + 1, WHY);
        }
        if (PIN_TWICE(P, i)) {
            SAY(WHY, P->TAGS[i].PIN > 0 ? "PIN MUST BE USED ONLY ONCE" : "CHANNEL MUST BE USED ONLY ONCE");
            return JSON_WHY_LINE("TAGS", i + 1, WHY);
        }
        P->STATES[i].VALUE = P->TAGS[i].START;
        P->STATES[i].GOOD = P->TAGS[i].KIND != TAG_INPUT && P->TAGS[i].KIND != TAG_ADC && P->TAGS[i].KIND != TAG_SLAVE;
        P->TAG_COUNT++;
    }
    int i = 0;
    cJSON_ArrayForEach(X, L) {
        if (!INTERLOCK_READ(X, P, i++, WHY)) {
            return JSON_WHY_LINE("TAGS", i, WHY);
        }
    }
    return true;
}

/* ==================== rungs ==================== */
static bool NAME_KNOWN(const char *NAME, double *OUT, void *ARG) {
    *OUT = 1;
    return FIND(ARG, NAME) >= 0;
}

/* KEY: a number, the name of a tag, or a formula. */
static bool VALUE_READ(const cJSON *O, const char *KEY, LOGIC_PROGRAM_t *P, LOGIC_VALUE_t *V, JSON_WHY_t *WHY) {
    const cJSON *F = cJSON_GetObjectItemCaseSensitive(O, KEY);
    double X;
    V->TAG = -1;
    if (cJSON_IsNumber(F) && isfinite(F->valuedouble)) {
        V->NUMBER = F->valuedouble;
        return true;
    }
    if (!cJSON_IsString(F) || F->valuestring[0] == '\0') {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS MISSING", KEY);
        return false;
    }
    if (strlen(F->valuestring) > FORMULA_LEN) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS TOO LONG, AT MOST %d CHARACTERS", KEY, FORMULA_LEN);
        return false;
    }
    if (JSON_NUMBER(O, KEY, &V->NUMBER) && isfinite(V->NUMBER)) {
        return true;
    }
    V->TAG = FIND(P, F->valuestring);
    if (V->TAG >= 0) {
        return true;
    }
    const char *BAD = CALCULATE(F->valuestring, NAME_KNOWN, P, &X);
    if (BAD != NULL && strncmp(BAD, "HAS NO RESULT", 13) != 0) { // with other values there may be one
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A NUMBER, A TAG OR A FORMULA, IT %s", KEY,
                 strstr(BAD, "NAME WITHOUT") != NULL ? "HAS A NAME THAT IS NO TAG" : BAD);
        return false;
    }
    V->FORMULA = MEMORY_GET(strlen(F->valuestring) + 1);
    if (V->FORMULA == NULL) {
        return SAY(WHY, "NOT ENOUGH MEMORY");
    }
    strcpy(V->FORMULA, F->valuestring);
    return true;
}

static bool TAG_OF(const cJSON *O, const LOGIC_PROGRAM_t *P, uint8_t *TAG, JSON_WHY_t *WHY) {
    const char *NAME = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "TAG"));
    int N = NAME != NULL ? FIND(P, NAME) : -1;
    if (N < 0) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "TAG MUST BE A NAME OF THE LIST TAGS, NOT %.24s", NAME != NULL ? NAME : "EMPTY");
        return false;
    }
    *TAG = N;
    return true;
}

static bool CONTACT_READ(const cJSON *O, LOGIC_PROGRAM_t *P, int GROUP, int BRANCH, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"TYPE", "TAG", "VALUE"};
    LOGIC_CONTACT_t *C = &P->CONTACTS[P->CONTACT_COUNT];
    int TYPE = -1;
    C->VALUE.TAG = -1;
    if (!cJSON_IsObject(O)) {
        return SAY(WHY, "EACH CONTACT MUST BE AN OBJECT");
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_CHOICE(O, "TYPE", LOGIC_CONTACTS, CONTACT_TYPES, &TYPE, WHY) || !TAG_OF(O, P, &C->TAG, WHY)) {
        return false;
    }
    if (TYPE < 0) {
        return SAY(WHY, "TYPE IS MISSING");
    }
    C->TYPE = TYPE;
    C->GROUP = GROUP;
    C->BRANCH = BRANCH;
    P->CONTACT_COUNT++; // from here on its formula is released with the program
    return TYPE < CONTACT_GT || VALUE_READ(O, "VALUE", P, &C->VALUE, WHY);
}

static const char *OUT_WRONG(const LOGIC_PROGRAM_t *P, int TYPE, const LOGIC_TAG_t *G) {
    bool SWITCH = G->KIND == TAG_OUTPUT || G->KIND == TAG_BIT || (G->KIND == TAG_SLAVE && G->WRITE);
    switch (TYPE) {
    case OUT_COIL:
    case OUT_SET:
    case OUT_HYSTERESIS:
    case OUT_BLINK:
    case OUT_NCOIL:
    case OUT_PCOIL:
    case OUT_FCOIL:
    case OUT_TOGGLE:
    case OUT_SR:
    case OUT_RS:
        return SWITCH ? NULL : "TAG MUST BE AN OUTPUT, A BIT OR A SLAVE VALUE WITH WRITE";
    case OUT_RESET:
        return SWITCH || G->KIND >= TAG_NUMBER ? NULL : "TAG MUST BE SOMETHING THAT CAN BE SWITCHED OFF";
    case OUT_TON:
    case OUT_TOF:
    case OUT_TP:
    case OUT_TONR:
        return G->KIND == TAG_TIMER ? NULL : "TAG MUST BE A TIMER";
    case OUT_CTU:
    case OUT_CTD:
        return G->KIND == TAG_COUNTER ? NULL : "TAG MUST BE A COUNTER";
    case OUT_INTEGRAL:
    case OUT_LAG1:
        if (G->KIND == TAG_NUMBER || (TYPE == OUT_LAG1 && (G->KIND == TAG_PWM || G->KIND == TAG_DAC))) {
            return NULL;
        }
        return TYPE == OUT_LAG1 ? "TAG MUST BE A NUMBER, PWM OR DAC" : "TAG MUST BE A NUMBER";
    case OUT_RAMP: // both need the value that they gave in the last cycle, a slave gives its own
        return G->KIND == TAG_NUMBER || G->KIND == TAG_PWM || G->KIND == TAG_DAC ? NULL : "TAG MUST BE A NUMBER, PWM OR DAC";
    default:
        return G->KIND == TAG_PWM || G->KIND == TAG_DAC || G->KIND == TAG_NUMBER || G->KIND == TAG_COUNTER ||
                       (G->KIND == TAG_SLAVE && G->WRITE)
                   ? NULL
                   : "TAG MUST BE A NUMBER, PWM, DAC, COUNTER OR A SLAVE VALUE WITH WRITE";
    }
}

/* It writes its tag in every cycle, also when its rung is off. */
static bool COIL_LIKE(int TYPE) {
    return TYPE == OUT_COIL || TYPE == OUT_HYSTERESIS || TYPE == OUT_BLINK || (TYPE >= OUT_NCOIL && TYPE != OUT_TOGGLE);
}

/* Two coils for one output: only the last one would count. One timer in two rungs would have two times. */
static const char *OUT_TWICE(const LOGIC_PROGRAM_t *P, int TYPE, int TAG) {
    for (int i = 0; i < P->OUT_COUNT; i++) {
        int X = P->OUTS[i].TYPE;
        if (P->OUTS[i].TAG != TAG) {
            continue;
        }
        if (X == OUT_PID || TYPE == OUT_PID) {
            return "TAG MUST BE WRITTEN ONLY BY ITS PID, USE THE RUNG, AUTO AND MAN OF THE PID";
        }
        if (COIL_LIKE(X) != COIL_LIKE(TYPE)) {
            return "TAG MUST HAVE EITHER ONE COIL, OR SET AND RESET";
        }
        if (COIL_LIKE(X)) {
            return "TAG MUST HAVE ONLY ONE COIL, PUT THE CONDITIONS INTO ONE RUNG AS BRANCHES";
        }
        if (X >= OUT_TON && X <= OUT_TONR && TYPE >= OUT_TON && TYPE <= OUT_TONR) {
            return "TAG MUST BE A TIMER THAT NO OTHER RUNG STARTS";
        }
        if (X == TYPE && (X == OUT_CTU || X == OUT_CTD)) {
            return "TAG MUST BE A COUNTER THAT NO OTHER RUNG COUNTS IN THE SAME DIRECTION";
        }
    }
    return NULL;
}

static bool BLOCK_READ(const cJSON *O, LOGIC_PROGRAM_t *P, LOGIC_OUT_t *X, JSON_WHY_t *WHY) {
    const ARG_t *A = BLOCKS[X->TYPE - OUT_HYSTERESIS];
    int N = LOGIC_ARGS(X->TYPE);
    LOGIC_BLOCK_t *B = MEMORY_GET(sizeof(LOGIC_BLOCK_t) + N * sizeof(LOGIC_VALUE_t));
    X->BLOCK = B;
    if (B == NULL) {
        return SAY(WHY, "NOT ENOUGH MEMORY");
    }
    for (int i = 0; i < N; i++) {
        LOGIC_VALUE_t *V = &B->ARGS[i];
        V->TAG = -1;
        V->NUMBER = A[i].ELSE;
        if (A[i].RULE == ARG_OPTIONAL && !cJSON_HasObjectItem(O, A[i].NAME)) {
            continue;
        }
        if (!VALUE_READ(O, A[i].NAME, P, V, WHY)) {
            return false;
        }
        if (A[i].RULE == ARG_ABOVE_0 && V->TAG < 0 && V->FORMULA == NULL && V->NUMBER <= 0) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE A NUMBER ABOVE 0", A[i].NAME);
            return false;
        }
    }
    return X->TYPE != OUT_PID || JSON_FIELD_BOOL(O, "DIRECT", &B->DIRECT, WHY);
}

/* The names that a line may have, those of its own block too. */
static bool OUT_NAMES(const cJSON *O, int TYPE, JSON_WHY_t *WHY) {
    const char *KNOWN[3 + LOGIC_ARGS_MAX] = {"TYPE", "TAG", TYPE == OUT_PID ? "DIRECT" : "VALUE"};
    int N = LOGIC_ARGS(TYPE), FIRST = TYPE >= OUT_HYSTERESIS && TYPE != OUT_PID ? 2 : 3;
    for (int i = 0; i < N; i++) {
        KNOWN[FIRST + i] = BLOCKS[TYPE - OUT_HYSTERESIS][i].NAME;
    }
    return JSON_ONLY(O, KNOWN, FIRST + N, WHY);
}

static bool OUT_READ(const cJSON *O, LOGIC_PROGRAM_t *P, JSON_WHY_t *WHY) {
    LOGIC_OUT_t *X = &P->OUTS[P->OUT_COUNT];
    int TYPE = -1;
    X->VALUE.TAG = -1;
    if (!cJSON_IsObject(O)) {
        return SAY(WHY, "EACH OUTPUT MUST BE AN OBJECT");
    }
    if (!JSON_FIELD_CHOICE(O, "TYPE", LOGIC_OUTS, OUT_TYPES, &TYPE, WHY) || !OUT_NAMES(O, TYPE, WHY) ||
        !TAG_OF(O, P, &X->TAG, WHY)) {
        return false;
    }
    if (TYPE < 0) {
        return SAY(WHY, "TYPE IS MISSING");
    }
    const char *BAD = OUT_WRONG(P, TYPE, &P->TAGS[X->TAG]);
    BAD = BAD == NULL ? OUT_TWICE(P, TYPE, X->TAG) : BAD;
    if (BAD != NULL) {
        return SAY(WHY, BAD);
    }
    X->TYPE = TYPE;
    P->OUT_COUNT++;
    if (TYPE >= OUT_HYSTERESIS) {
        return BLOCK_READ(O, P, X, WHY);
    }
    return TYPE < OUT_TON || TYPE == OUT_CTD || VALUE_READ(O, "VALUE", P, &X->VALUE, WHY);
}

/* Contacts of a rung. -1: the lists are not as they must be. */
static int CONTACTS_OF(const cJSON *RUNG, JSON_WHY_t *WHY) {
    const cJSON *G, *B;
    int N = 0;
    if (LENGTH(RUNG, "IN", LOGIC_CONTACTS_MAX, WHY) < 0) {
        return -1;
    }
    cJSON_ArrayForEach(G, cJSON_GetObjectItemCaseSensitive(RUNG, "IN")) {
        if (!cJSON_IsArray(G) || G->child == NULL) {
            SAY(WHY, "IN MUST BE A LIST OF GROUPS, EACH WITH AT LEAST ONE BRANCH");
            return -1;
        }
        cJSON_ArrayForEach(B, G) {
            if (!cJSON_IsArray(B) || B->child == NULL) {
                SAY(WHY, "IN MUST NOT HAVE AN EMPTY BRANCH, IT WOULD ALWAYS BE ON");
                return -1;
            }
            N += cJSON_GetArraySize(B);
        }
    }
    if (N > LOGIC_CONTACTS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "IN MUST HAVE AT MOST %d CONTACTS IN ONE RUNG", LOGIC_CONTACTS_MAX);
        return -1;
    }
    return N;
}

static bool RUNG_READ(const cJSON *O, LOGIC_PROGRAM_t *P, LOGIC_RUNG_t *R, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NOTE", "OFF", "IN", "OUT"};
    char NOTE[LOGIC_RUNG_NOTE_LEN + 1];
    const cJSON *G, *B, *C;
    int GROUP = 0;
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NOTE", NOTE, sizeof(NOTE), false, RULE_ANY, WHY) ||
        !JSON_FIELD_BOOL(O, "OFF", &R->OFF, WHY)) {
        return false;
    }
    R->CONTACT = P->CONTACT_COUNT;
    R->OUT = P->OUT_COUNT;
    cJSON_ArrayForEach(G, cJSON_GetObjectItemCaseSensitive(O, "IN")) {
        int BRANCH = 0;
        cJSON_ArrayForEach(B, G) {
            cJSON_ArrayForEach(C, B) {
                if (!CONTACT_READ(C, P, GROUP, BRANCH, WHY)) {
                    return false;
                }
            }
            BRANCH++;
        }
        GROUP++;
    }
    cJSON_ArrayForEach(C, cJSON_GetObjectItemCaseSensitive(O, "OUT")) {
        if (!OUT_READ(C, P, WHY)) {
            return false;
        }
    }
    R->CONTACTS = P->CONTACT_COUNT - R->CONTACT;
    R->OUTS = P->OUT_COUNT - R->OUT;
    return R->OUTS > 0 || SAY(WHY, "OUT MUST HAVE AT LEAST ONE LINE");
}

static bool RUNGS_READ(const cJSON *O, LOGIC_PROGRAM_t *P, JSON_WHY_t *WHY) {
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(O, "RUNGS");
    const cJSON *X;
    int N = LENGTH(O, "RUNGS", LOGIC_RUNGS_MAX, WHY);
    int CONTACTS = 0, OUTS = 0, LINE = 0;
    if (N < 0) {
        return false;
    }
    cJSON_ArrayForEach(X, L) {
        LINE++;
        if (!cJSON_IsObject(X)) {
            SAY(WHY, "EACH LINE MUST BE AN OBJECT");
            return JSON_WHY_LINE("RUNGS", LINE, WHY);
        }
        int C = CONTACTS_OF(X, WHY);
        int K = C < 0 ? -1 : LENGTH(X, "OUT", LOGIC_OUTPUTS_MAX, WHY);
        if (K < 0) {
            return JSON_WHY_LINE("RUNGS", LINE, WHY);
        }
        CONTACTS += C;
        OUTS += K;
    }
    if (N == 0) {
        return true; // only shows its inputs
    }
    P->RUNGS = MEMORY_GET(N * sizeof(LOGIC_RUNG_t));
    P->CONTACTS = MEMORY_GET((CONTACTS + 1) * sizeof(LOGIC_CONTACT_t)); // never 0
    P->OUTS = MEMORY_GET((OUTS + 1) * sizeof(LOGIC_OUT_t));
    if (P->RUNGS == NULL || P->CONTACTS == NULL || P->OUTS == NULL) {
        return SAY(WHY, "NOT ENOUGH MEMORY");
    }
    cJSON_ArrayForEach(X, L) {
        if (!RUNG_READ(X, P, &P->RUNGS[P->RUNG_COUNT], WHY)) {
            return JSON_WHY_LINE("RUNGS", P->RUNG_COUNT + 1, WHY);
        }
        P->RUNG_COUNT++;
    }
    return true;
}

/* ==================== program ==================== */
void LOGIC_PROGRAM_FREE(LOGIC_PROGRAM_t *P) {
    if (P == NULL) {
        return;
    }
    for (int i = 0; i < P->CONTACT_COUNT; i++) {
        free(P->CONTACTS[i].VALUE.FORMULA);
    }
    for (int i = 0; i < P->OUT_COUNT; i++) {
        LOGIC_BLOCK_t *B = P->OUTS[i].BLOCK;
        for (int k = 0; B != NULL && k < LOGIC_ARGS(P->OUTS[i].TYPE); k++) {
            free(B->ARGS[k].FORMULA);
        }
        free(B);
        free(P->OUTS[i].VALUE.FORMULA);
    }
    free(P->TAGS);
    free(P->STATES);
    free(P->RUNGS);
    free(P->CONTACTS);
    free(P->OUTS);
    free(P);
}

LOGIC_PROGRAM_t *LOGIC_PROGRAM_MAKE(const cJSON *LOGIC, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"CYCLE_MS", "TAGS", "RUNGS"};
    int CYCLE = 100;
    if (!cJSON_IsObject(LOGIC)) {
        SAY(WHY, "LOGIC MUST BE AN OBJECT");
        return NULL;
    }
    LOGIC_PROGRAM_t *P = MEMORY_GET(sizeof(*P));
    if (P == NULL) {
        SAY(WHY, "NOT ENOUGH MEMORY");
        return NULL;
    }
    if (!JSON_ONLY(LOGIC, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_INT(LOGIC, "CYCLE_MS", CYCLE_MIN_MS, CYCLE_MAX_MS, false, &CYCLE, WHY) ||
        !TAGS_READ(LOGIC, P, WHY) || !RUNGS_READ(LOGIC, P, WHY)) {
        LOGIC_PROGRAM_FREE(P);
        return NULL;
    }
    P->CYCLE_MS = CYCLE;
    return P;
}

bool LOGIC_POINTS(const cJSON *LOGIC, TEMPLATE_t *T, JSON_WHY_t *WHY) {
    LOGIC_PROGRAM_t *P = LOGIC_PROGRAM_MAKE(LOGIC, WHY);
    const cJSON *X = cJSON_GetObjectItemCaseSensitive(LOGIC, "TAGS");
    bool OK = P != NULL;
    X = X != NULL ? X->child : NULL;
    for (int i = 0; OK && i < P->TAG_COUNT; i++, X = X->next) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        POINT_t *V = &T->POINTS[i];
        int SLIDE = 0, DECIMALS = G->KIND == TAG_COUNTER ? 0 : 1;
        *V = (POINT_t){.SCALE = 1, .USED = true, .MIN = G->MIN, .MAX = G->MAX, .RAW_MIN = -HUGE_VAL, .RAW_MAX = HUGE_VAL};
        strlcpy(V->NAME, G->NAME, sizeof(V->NAME));
        OK = JSON_FIELD_RULE(X, "LABEL", V->LABEL, sizeof(V->LABEL), false, RULE_ANY, WHY) &&
             JSON_FIELD_RULE(X, "UNIT", V->UNIT, sizeof(V->UNIT), false, RULE_ANY, WHY) &&
             JSON_FIELD_INT(X, "DECIMALS", 0, 6, false, &DECIMALS, WHY) &&
             JSON_FIELD_INT(X, "SLIDE", 0, SLIDES_MAX, false, &SLIDE, WHY);
        if (!OK) {
            JSON_WHY_LINE("TAGS", i + 1, WHY);
        }
        if (V->UNIT[0] == '\0' && (G->KIND == TAG_PWM || G->KIND == TAG_TIMER)) {
            strlcpy(V->UNIT, G->KIND == TAG_PWM ? "%" : "s", sizeof(V->UNIT));
        }
        V->FUNCTION = 3;
        V->ADDRESS = i * 2;
        V->TYPE = G->ON_OFF ? POINT_BOOL : POINT_F32;
        V->RAW_MAX = G->ON_OFF ? 1 : HUGE_VAL; // LOGIC.c sends 2 for a pin without a value
        V->BIT = -1;
        V->DECIMALS = G->ON_OFF ? 0 : DECIMALS;
        V->SLIDE = SLIDE;
        V->WRITE = G->WRITE && G->KIND != TAG_SLAVE; // a slave value is changed at its own device
    }
    T->POINT_COUNT = OK ? P->TAG_COUNT : 0;
    LOGIC_PROGRAM_FREE(P);
    return OK;
}
