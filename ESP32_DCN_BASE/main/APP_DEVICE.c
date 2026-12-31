/*
 * APP_DEVICE.c
 *
 * The list of connected devices and its web addresses. The list is changed only in the task of the web server.
 * LOCK protects it for the task that reads the slaves, for commands and alarms. No lock is held while a slave is
 * asked: the task works with a copy, and GENERATION shows whether the device was changed meanwhile.
 */
#include "esp_attr.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "BATCH.h"
#include "BOARD_CONFIG.h"
#include "ENERGY_METER.h"
#include "HEAP_DEBUG.h"
#include "LOGIC.h"
#include "PID_CONTROLLER.h"
#include "IO_PINS.h"
#include "MODBUS_CONFIGURATION.h"
#include "RTC_CONFIGURATION.h"
#include "DCN_CONFIGURATION.h"
#include "SD_CARD.h"
#include "SETTINGS_TABLE.h"
#include "UART_CONFIGURATION.h"

#define TAG "DEVICES"
#define SPACE "DEVICES"
#define PATH_HEAD "/devices/"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define SCAN_MIN_MS 200
#define SCAN_MAX_MS 86400000
#define TIMEOUT_MAX_MS 10000
#define LOST_EVERY_MS 30000 // a lost device is asked again after this time

#define VIEW_LEN 23

typedef struct {
    char NAME[LABEL_LEN + 1];
    char TEMPLATE[TEMPLATE_ID_LEN + 1];
    MODBUS_SLAVE_t SLAVE;
    uint32_t SCAN_MS; // 0: the time of the port
    bool ENABLED;
    int WORD_ORDER; // for values of several registers. -1: as in the template
    char TYPE[OPERATION_LEN + 1]; // type of operation it belongs to. Empty: it works with every type
    char VIEW[VIEW_LEN + 1]; // how the web pages show it. Empty: the pages choose
} CONFIG_t;

typedef struct {
    bool THERE;
    CONFIG_t C;
    bool TOGETHER; // its type works at the same time as others, see SETUP_MENU.h
    uint8_t CATEGORY; // of its template
    uint8_t MAX_REGISTERS, READ_GAPS;
    bool WRITE_MULTIPLE;
    char MAKER[LABEL_LEN + 1], MODEL[LABEL_LEN + 1]; // of its template
    uint8_t ALARM_COUNT;
    SLAVE_ALARM_t *ALARMS;
    uint8_t COUNT; // of POINTS and VALUES
    POINT_t *POINTS;
    VALUE_t *VALUES;
    uint32_t GENERATION;
    int64_t NEXT_US;
    uint32_t READS, ERRORS;
    uint32_t ERRORS_IN_A_ROW;
    uint32_t GOOD_AT_S; // 0: never
    int64_t READ_US; // the last answer, for the graph
    SLIDE_t *SLIDES; // headings of its template, SLIDE_COUNT of them. NULL: none
    uint8_t SLIDE_COUNT;
    const char *WHY;
} DEVICE_t;

/* CHANGE 2026-12-31: in PSRAM, where the board has it.
 * REASON: on the real board only 3 to 36 KB of the internal memory were free. WiFi, TLS and the tasks need it. */
EXT_RAM_BSS_ATTR static DEVICE_t LIST[DEVICES_MAX]; // number 1 is LIST[0]
static char OPERATION[OPERATION_LEN + 1]; // the present one. LOCK protects it
static bool OPERATION_TOGETHER; // slaves of the joint types work now. LOCK protects it
static SemaphoreHandle_t LOCK;
static uint32_t GENERATIONS;

static bool TAKE(void) {
    if (LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        return true;
    }
    ESP_LOGW(TAG, "the list is busy");
    return false;
}

static uint32_t NOW_S(void) {
    return esp_timer_get_time() / 1000000;
}

/* ==================== state ==================== */
static SLAVE_COMM_SET_t COMM_NOW(void) {
    SLAVE_COMM_SET_t S;
    SETTINGS_GET(SET_SLAVE_COMM, &S);
    return S;
}

static uint32_t ERRORS_ALLOWED(void) {
    return COMM_NOW().MAX_ERROR_COUNT;
}

/* CHANGE 2026-12-30: nothing is sent to a slave with too many errors, when COMM_ERROR_BLOCK is on.
 * REASON: asked for. An answer or COMM RESET sets its errors to 0, and it is read as before. */
static bool BLOCKED(const DEVICE_t *D, const SLAVE_COMM_SET_t *S) {
    return S->COMM_ERROR_BLOCK && D->ERRORS_IN_A_ROW >= S->MAX_ERROR_COUNT;
}

/* CHANGE 2026-12-30: energy meters, PID controllers, sensors and Modbus devices work at the same time.
 * REASON: asked for. A custom system still works alone, and devices of other systems wait. They also work beside the
 * water controller, see SETUP_MENU_HOST. */
static bool IN_USE(const DEVICE_t *D) {
    return D->THERE && (D->C.TYPE[0] == '\0' || strcmp(D->C.TYPE, OPERATION) == 0 || (D->TOGETHER && OPERATION_TOGETHER));
}

static bool RUNS(const DEVICE_t *D) {
    return IN_USE(D) && D->C.ENABLED;
}

void DEVICES_OPERATION_USE(void) {
    DEVICE_SET_t S;
    SETTINGS_GET(SET_DEVICE, &S);
    bool TOGETHER = SETUP_MENU_TOGETHER(S.OPERATION) || SETUP_MENU_HOST(S.OPERATION);
    if (LOCK == NULL || !TAKE()) {
        return; // before the start, DEVICES_START reads it
    }
    strlcpy(OPERATION, S.OPERATION, sizeof(OPERATION));
    OPERATION_TOGETHER = TOGETHER;
    xSemaphoreGive(LOCK);
    LOGIC_CHANGED();
}

static DEVICE_STATE_t STATE_OF(const DEVICE_t *D, uint32_t ALLOWED) {
    if (!RUNS(D)) {
        return DEVICE_OFF;
    }
    if (D->ERRORS_IN_A_ROW >= ALLOWED) {
        return DEVICE_LOST;
    }
    return D->ERRORS_IN_A_ROW > 0 ? DEVICE_TROUBLE : D->GOOD_AT_S > 0 ? DEVICE_GOOD : DEVICE_WAITING;
}

static const char *STATE_NAME(DEVICE_STATE_t S) {
    static const char *const NAMES[] = {"OFF", "WAITING", "GOOD", "TROUBLE", "LOST"};
    return NAMES[S];
}

void DEVICE_FOLDER(int NUMBER, const char *NAME, char OUT[DEVICE_FOLDER_LEN + 1]) {
    char SAFE[20];
    SD_CARD_SAFE_NAME(NAME, SAFE, sizeof(SAFE));
    snprintf(OUT, DEVICE_FOLDER_LEN + 1, "D%02u_%s", (unsigned)NUMBER % 100, SAFE);
}

static const char *VALUE_STATE(const POINT_t *P, const VALUE_t *V) {
    static const char *const NAMES[] = {"NONE", "GOOD", "OLD", "ERROR"};
    if (V->STATE == VALUE_GOOD && P->HAS_LOW && V->VALUE < P->LOW) {
        return "LOW";
    }
    if (V->STATE == VALUE_GOOD && P->HAS_HIGH && V->VALUE > P->HIGH) {
        return "HIGH";
    }
    return NAMES[V->STATE];
}

/* With the alarms of the slave, which have a hysteresis. */
static const char *POINT_STATE(const DEVICE_t *D, int PLACE) {
    for (int i = 0; i < D->ALARM_COUNT && D->VALUES[PLACE].STATE == VALUE_GOOD; i++) {
        if (D->ALARMS[i].POINT == PLACE && D->ALARMS[i].STATE >= ALARM_IS_LOW) {
            return SLAVE_ALARM_NAME(D->ALARMS[i].STATE);
        }
    }
    return VALUE_STATE(&D->POINTS[PLACE], &D->VALUES[PLACE]);
}

/* ==================== for the reading task ==================== */
static uint32_t SCAN_TIME(const DEVICE_t *D) {
    PORT_SET_t P;
    if (D->C.SCAN_MS > 0) {
        return D->C.SCAN_MS;
    }
    if (D->C.SLAVE.PORT >= PORT_TCP) {
        LOGGING_SET_t L;
        SETTINGS_GET(SET_LOGGING, &L);
        return L.DEVICE_DATA_SCAN_RATE; // TODO: CONFIRM. Milliseconds, for devices without a serial port
    }
    SETTINGS_GET(UART_PORT_TOPIC(D->C.SLAVE.PORT), &P);
    return P.POLLING_INTERVAL_MS;
}

/* By function, then by address. The lists are short. */
static void SORT(SCAN_JOB_t *J) {
    for (int i = 1; i < J->COUNT; i++) {
        uint8_t X = J->ORDER[i];
        uint32_t KEY = J->POINTS[X].FUNCTION << 16 | J->POINTS[X].ADDRESS;
        int k = i;
        for (; k > 0; k--) {
            const POINT_t *P = &J->POINTS[J->ORDER[k - 1]];
            if ((uint32_t)(P->FUNCTION << 16 | P->ADDRESS) <= KEY) {
                break;
            }
            J->ORDER[k] = J->ORDER[k - 1];
        }
        J->ORDER[k] = X;
    }
}

static void COPY(SCAN_JOB_t *J, const DEVICE_t *D, uint32_t ALLOWED) {
    J->GENERATION = D->GENERATION;
    J->SLAVE = D->C.SLAVE;
    J->MAX_REGISTERS = D->MAX_REGISTERS;
    J->READ_GAPS = D->READ_GAPS;
    J->LOST = D->ERRORS_IN_A_ROW >= ALLOWED;
    J->ANSWERED = false;
    J->WHY = NULL;
    J->COUNT = 0;
    J->POINT_COUNT = D->COUNT;
    memcpy(J->POINTS, D->POINTS, D->COUNT * sizeof(POINT_t));
    memcpy(J->VALUES, D->VALUES, D->COUNT * sizeof(VALUE_t));
    for (int i = 0; i < D->COUNT; i++) {
        if (D->POINTS[i].USED && D->POINTS[i].FUNCTION != 0) {
            J->ORDER[J->COUNT++] = i;
        }
    }
}

bool DEVICES_NEXT(SCAN_JOB_t *J, uint32_t *WAIT_MS) {
    int64_t NOW = esp_timer_get_time();
    int64_t FIRST = INT64_MAX;
    int N = -1;
    SLAVE_COMM_SET_t S = COMM_NOW();
    if (!TAKE()) {
        return false;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        bool SENDS = RUNS(&LIST[i]) && (S.TEST_AGAIN_S > 0 || !BLOCKED(&LIST[i], &S));
        if (SENDS && LIST[i].COUNT > 0 && LIST[i].NEXT_US < FIRST) {
            FIRST = LIST[i].NEXT_US;
            N = i;
        }
    }
    bool DUE = N >= 0 && FIRST <= NOW;
    if (DUE) {
        J->NUMBER = N + 1;
        COPY(J, &LIST[N], S.MAX_ERROR_COUNT);
    }
    xSemaphoreGive(LOCK);
    if (DUE) {
        SORT(J);
    } else {
        int64_t MS = N >= 0 ? (FIRST - NOW) / 1000 + 1 : 500;
        *WAIT_MS = MS < 500 ? MS : 500; // a new device starts soon
    }
    return DUE;
}

/* LOCK is taken. A value from before a single error stays good until the slave counts as lost. */
static const double *GOOD_VALUE(const DEVICE_t *D, int PLACE) {
    uint8_t S = PLACE < D->COUNT ? D->VALUES[PLACE].STATE : VALUE_NONE;
    return S == VALUE_GOOD || S == VALUE_OLD ? &D->VALUES[PLACE].VALUE : NULL;
}

/* The text for the activity log when an alarm begins or ends. */
static void ALARM_SAY(const DEVICE_t *D, const SLAVE_ALARM_t *A, uint8_t BEFORE, char *TEXT, size_t SIZE) {
    const POINT_t *P = &D->POINTS[A->POINT];
    if (A->STATE >= ALARM_IS_LOW) {
        snprintf(TEXT, SIZE, "%.24s, %.24s: too %s, %.*f %s", D->C.NAME, A->NAME,
                 A->STATE == ALARM_IS_LOW ? "low" : "high", P->DECIMALS, D->VALUES[A->POINT].VALUE, P->UNIT);
    } else if (BEFORE >= ALARM_IS_LOW) {
        snprintf(TEXT, SIZE, "%.24s, %.24s: ends, %s", D->C.NAME, A->NAME,
                 A->STATE == ALARM_NORMAL ? "the value is good" : "no value");
    }
}

typedef char ALARM_TEXTS_t[SLAVE_ALARMS_MAX][100];

/* TEXTS gets one line for each alarm that begins or ends. */
static void ALARMS_LOOK(DEVICE_t *D, bool LOST, ALARM_TEXTS_t TEXTS) {
    for (int i = 0; i < D->ALARM_COUNT; i++) {
        SLAVE_ALARM_t *A = &D->ALARMS[i];
        uint8_t BEFORE = A->STATE;
        if (SLAVE_ALARM_LOOK(A, LOST ? NULL : GOOD_VALUE(D, A->POINT), GOOD_VALUE(D, A->REFERENCE))) {
            ALARM_SAY(D, A, BEFORE, TEXTS[i], sizeof(TEXTS[i]));
        }
    }
}

/* Acknowledges the alarms of one slave, 0: of all. So many were new. -1: busy. */
static int ALARMS_SILENCE(int NUMBER) {
    int N = 0;
    if (!TAKE()) {
        return -1;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        for (int k = 0; LIST[i].THERE && (NUMBER == 0 || NUMBER == i + 1) && k < LIST[i].ALARM_COUNT; k++) {
            SLAVE_ALARM_t *X = &LIST[i].ALARMS[k];
            if (X->STATE >= ALARM_IS_LOW && !X->SILENT) {
                X->SILENT = true;
                N++;
            }
        }
    }
    xSemaphoreGive(LOCK);
    return N;
}

void DEVICES_ALARMS_WORK(void) {
    uint16_t PINS = 0, TAKEN = 0;
    uint32_t LOUD = 0;
    if (IO_PINS_BUTTON() && ALARMS_SILENCE(0) > 0) {
        ACTIVITY_LOG("ALARM", "SYSTEM", "Hooter switched off with its button");
    }
    if (!TAKE()) {
        return;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        DEVICE_t *D = &LIST[i];
        for (int k = 0; D->THERE && k < D->ALARM_COUNT; k++) {
            SLAVE_ALARM_t *A = &D->ALARMS[k];
            uint16_t PIN = A->OUTPUT > 0 ? 1U << (A->OUTPUT - 1) : 0;
            if (!RUNS(D)) {
                SLAVE_ALARM_LOOK(A, NULL, NULL);
            }
            TAKEN |= A->ENABLED ? PIN : 0;
            if (A->STATE >= ALARM_IS_LOW) {
                PINS |= PIN;
                LOUD |= A->SILENT ? 0 : 1UL << i;
            }
        }
    }
    xSemaphoreGive(LOCK);
    SLAVE_ALARM_OUTPUTS(TAKEN, PINS, (LOUD & BATCH_SLAVES_NOW()) != 0);
}

/* For the activity log. Without the block nothing is written there. */
static void COMM_SAY(const SLAVE_COMM_SET_t *S, const char *NAME, const char *WHAT) {
    char TEXT[80];
    if (S->COMM_ERROR_BLOCK) {
        snprintf(TEXT, sizeof(TEXT), "%.31s: communication %s", NAME, WHAT);
        ACTIVITY_LOG("COMMUNICATION", "SYSTEM", TEXT);
    }
}

/* CHANGE 2026-12-31: added. REASON: the first program read the decimal places from the PID controller too, and a set
 * value must not be ten times too large. LOCK is taken. The values with DOT have the right number at the next reading. */
static void DOT_USE(DEVICE_t *D) {
    int PLACES = -1;
    for (int i = 0; i < D->COUNT; i++) {
        if (strcasecmp(D->POINTS[i].NAME, "DP") == 0 && D->VALUES[i].STATE == VALUE_GOOD && D->VALUES[i].VALUE >= 0 &&
            D->VALUES[i].VALUE <= 4) {
            PLACES = D->VALUES[i].VALUE;
        }
    }
    for (int i = 0; PLACES >= 0 && i < D->COUNT; i++) {
        POINT_t *P = &D->POINTS[i];
        double SCALE = pow(10, -PLACES);
        if (P->DOT && (P->DECIMALS != PLACES || P->SCALE != SCALE)) {
            P->DECIMALS = PLACES;
            P->SCALE = SCALE;
            D->VALUES[i].STATE = VALUE_NONE;
        }
    }
}

void DEVICES_RESULT(const SCAN_JOB_t *J) {
    DEVICE_t *D = &LIST[J->NUMBER - 1];
    SLAVE_COMM_SET_t S = COMM_NOW();
    uint32_t ALLOWED = S.MAX_ERROR_COUNT;
    uint32_t BEFORE = 0, AFTER = 0;
    char NAME[LABEL_LEN + 1];
    if (!TAKE()) {
        return;
    }
    if (!D->THERE || D->GENERATION != J->GENERATION) {
        xSemaphoreGive(LOCK); // changed or deleted meanwhile
        return;
    }
    BEFORE = D->ERRORS_IN_A_ROW;
    memcpy(D->VALUES, J->VALUES, D->COUNT * sizeof(VALUE_t));
    DOT_USE(D);
    D->READS++;
    D->WHY = J->WHY;
    D->ERRORS += J->WHY != NULL;
    if (J->ANSWERED) {
        D->ERRORS_IN_A_ROW = 0;
        D->GOOD_AT_S = NOW_S() > 0 ? NOW_S() : 1;
        D->READ_US = esp_timer_get_time();
    } else if (J->COUNT > 0) {
        D->ERRORS_IN_A_ROW++;
    }
    AFTER = D->ERRORS_IN_A_ROW;
    ALARM_TEXTS_t TEXTS = {0};
    ALARMS_LOOK(D, AFTER >= ALLOWED, TEXTS);
    uint32_t EVERY = SCAN_TIME(D);
    EVERY = AFTER >= ALLOWED && EVERY < LOST_EVERY_MS ? LOST_EVERY_MS : EVERY;
    EVERY = BLOCKED(D, &S) ? S.TEST_AGAIN_S * 1000UL : EVERY; // 0: DEVICES_NEXT leaves it out
    D->NEXT_US = esp_timer_get_time() + (int64_t)EVERY * 1000;
    strlcpy(NAME, D->C.NAME, sizeof(NAME));
    bool METER = D->CATEGORY == CATEGORY_ENERGY;
    xSemaphoreGive(LOCK);
    if (METER) {
        ENERGY_RESULT(J);
    }
    for (int i = 0; i < SLAVE_ALARMS_MAX; i++) {
        if (TEXTS[i][0] != '\0') {
            ACTIVITY_LOG("ALARM", "SYSTEM", TEXTS[i]);
        }
    }
    if (BEFORE < ALLOWED && AFTER >= ALLOWED) {
        ESP_LOGW(TAG, "%d %s does not answer: %s", J->NUMBER, NAME, J->WHY != NULL ? J->WHY : "");
        COMM_SAY(&S, NAME, "blocked after too many errors");
    } else if (BEFORE >= ALLOWED && AFTER == 0) {
        ESP_LOGI(TAG, "%d %s answers again", J->NUMBER, NAME);
        COMM_SAY(&S, NAME, "works again");
    }
}

void DEVICES_COMM_USE(void) {
    uint32_t ALLOWED = ERRORS_ALLOWED();
    if (LOCK == NULL || !TAKE()) {
        return;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (LIST[i].ERRORS_IN_A_ROW >= ALLOWED) {
            LIST[i].NEXT_US = 0; // the new times begin now
        }
    }
    xSemaphoreGive(LOCK);
}

bool DEVICES_COPY(int NUMBER, DEVICE_COPY_t *OUT) {
    const DEVICE_t *D = &LIST[NUMBER - 1];
    uint32_t ALLOWED = ERRORS_ALLOWED();
    if (!D->THERE || !TAKE()) {
        return false;
    }
    bool THERE = D->THERE;
    if (THERE) {
        OUT->NUMBER = NUMBER;
        strlcpy(OUT->NAME, D->C.NAME, sizeof(OUT->NAME));
        OUT->STATE = STATE_OF(D, ALLOWED);
        OUT->STATE_NAME = STATE_NAME(OUT->STATE);
        SLAVE_ALARMS_TEXT(D->ALARMS, D->ALARM_COUNT, OUT->ALARM_TEXT, sizeof(OUT->ALARM_TEXT));
        OUT->COUNT = D->COUNT;
        memcpy(OUT->POINTS, D->POINTS, D->COUNT * sizeof(POINT_t));
        memcpy(OUT->VALUES, D->VALUES, D->COUNT * sizeof(VALUE_t));
    }
    xSemaphoreGive(LOCK);
    return THERE;
}

/* ==================== alarms ==================== */
#define LOST_REST 26 // ", 16 " and " and 15 more" with some room
bool DEVICES_LOST(char *TEXT, size_t SIZE) {
    uint32_t ALLOWED = ERRORS_ALLOWED();
    size_t L = 0;
    int N = 0;
    int LEFT = 0;
    if (!TAKE()) {
        return false;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (!LIST[i].THERE || STATE_OF(&LIST[i], ALLOWED) != DEVICE_LOST) {
            continue;
        }
        /* CHANGE 2026-12-31: every name that has room. REASON: only the first slave was named. */
        if (LEFT == 0 && L + strlen(LIST[i].C.NAME) + LOST_REST < SIZE) {
            L += snprintf(TEXT + L, SIZE - L, "%s%d %s", N == 0 ? "No answer from device " : ", ", i + 1, LIST[i].C.NAME);
        } else {
            LEFT++;
        }
        N++;
    }
    xSemaphoreGive(LOCK);
    if (LEFT > 0) {
        snprintf(TEXT + L, SIZE - L, " and %d more", LEFT);
    }
    if (N == 0) {
        strlcpy(TEXT, "All devices answer", SIZE);
    }
    return N > 0;
}

bool DEVICES_OUTSIDE(char *TEXT, size_t SIZE) {
    int N = 0;
    if (!TAKE()) {
        return false;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        const DEVICE_t *D = &LIST[i];
        for (int k = 0; RUNS(D) && k < D->COUNT; k++) {
            const POINT_t *P = &D->POINTS[k];
            const char *S = POINT_STATE(D, k);
            if (P->USED && (strcmp(S, "LOW") == 0 || strcmp(S, "HIGH") == 0) && N++ == 0) {
                snprintf(TEXT, SIZE, "%.31s, %.31s is too %s: %.*f %s", D->C.NAME, P->LABEL[0] ? P->LABEL : P->NAME,
                         S[0] == 'L' ? "low" : "high", P->DECIMALS, D->VALUES[k].VALUE, P->UNIT);
            }
        }
    }
    xSemaphoreGive(LOCK);
    if (N > 1) {
        size_t L = strlen(TEXT);
        snprintf(TEXT + L, SIZE - L, " and %d more", N - 1);
    }
    if (N == 0) {
        strlcpy(TEXT, "All values are inside their limits", SIZE);
    }
    return N > 0;
}

/* ==================== reading and checking ==================== */
/* The changes of one device for one value of its template. */
static bool POINT_CHANGES(const cJSON *O, DEVICE_t *D, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME", "LABEL", "UNIT", "SCALE", "OFFSET", "DECIMALS", "LOW", "HIGH", "USED"};
    char NAME[POINT_NAME_LEN + 1] = "";
    POINT_t *P = NULL;
    int DECIMALS = -1;
    if (!cJSON_IsObject(O) || !JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", NAME, sizeof(NAME), true, RULE_CODE, WHY)) {
        return false;
    }
    for (int i = 0; i < D->COUNT; i++) {
        P = strcasecmp(D->POINTS[i].NAME, NAME) == 0 ? &D->POINTS[i] : P;
    }
    if (P == NULL) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "NAME MUST BE A VALUE OF THE TEMPLATE, NOT %s", NAME);
        return false;
    }
    double SCALE = P->SCALE;
    if (!JSON_FIELD_RULE(O, "LABEL", P->LABEL, sizeof(P->LABEL), false, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "UNIT", P->UNIT, sizeof(P->UNIT), false, RULE_ANY, WHY) ||
        !JSON_FIELD_DOUBLE(O, "SCALE", &SCALE, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "OFFSET", &P->OFFSET, NULL, WHY) ||
        !JSON_FIELD_INT(O, "DECIMALS", 0, 6, false, &DECIMALS, WHY) ||
        !JSON_FIELD_DOUBLE(O, "LOW", &P->LOW, &P->HAS_LOW, WHY) ||
        !JSON_FIELD_DOUBLE(O, "HIGH", &P->HIGH, &P->HAS_HIGH, WHY) || !JSON_FIELD_BOOL(O, "USED", &P->USED, WHY)) {
        return false;
    }
    if (SCALE == 0 || (P->HAS_LOW && P->HAS_HIGH && P->LOW > P->HIGH)) {
        strlcpy(WHY->TEXT, SCALE == 0 ? "SCALE MUST BE A NUMBER THAT IS NOT 0" : "LOW MUST BE LOWER THAN HIGH",
                sizeof(WHY->TEXT));
        return false;
    }
    P->DOT = P->DOT && SCALE == P->SCALE && DECIMALS < 0; // the numbers of a person win
    P->SCALE = SCALE;
    P->DECIMALS = DECIMALS >= 0 ? DECIMALS : P->DECIMALS;
    return true;
}

static bool CONFIG_READ(const cJSON *O, CONFIG_t *C, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME",   "TEMPLATE", "PORT",     "SLAVE",      "SCAN_MS",    "ENABLED",
                                        "POINTS", "HOST",     "TCP_PORT", "TIMEOUT_MS", "WORD_ORDER", "VIEW", "TYPE",
                                        "ALARMS"};
    char PORT[12] = "";
    int SLAVE = 1, TIMEOUT = 0;
    SERIAL_PORT_t P;
    *C = (CONFIG_t){.ENABLED = true, .WORD_ORDER = -1};
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "THE DEVICE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", C->NAME, sizeof(C->NAME), true, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "TEMPLATE", C->TEMPLATE, sizeof(C->TEMPLATE), true, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "PORT", PORT, sizeof(PORT), true, RULE_CODE, WHY) ||
        !JSON_FIELD_INT(O, "TIMEOUT_MS", 0, TIMEOUT_MAX_MS, false, &TIMEOUT, WHY) ||
        !JSON_FIELD_U32(O, "SCAN_MS", 0, SCAN_MAX_MS, false, &C->SCAN_MS, WHY) ||
        !JSON_FIELD_CHOICE(O, "WORD_ORDER", WORD_ORDERS, ORDER_COUNT, &C->WORD_ORDER, WHY) ||
        !JSON_FIELD_RULE(O, "VIEW", C->VIEW, sizeof(C->VIEW), false, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "TYPE", C->TYPE, sizeof(C->TYPE), false, RULE_CODE, WHY) ||
        !JSON_FIELD_BOOL(O, "ENABLED", &C->ENABLED, WHY)) {
        return false;
    }
    if (C->NAME[0] == '\0') {
        strlcpy(WHY->TEXT, "NAME IS EMPTY", sizeof(WHY->TEXT));
        return false;
    }
    if (!MODBUS_PORT_FIND(PORT, &P)) {
        strlcpy(WHY->TEXT, "PORT MUST BE TCP, BOARD, LOGIC, RS232 OR RS485_1 TO RS485_4", sizeof(WHY->TEXT));
        return false;
    }
    bool TCP = P == PORT_TCP;
    int LAST = P == PORT_LOGIC ? LOGIC_PROGRAMS_MAX : MODBUS_SLAVE_MAX; // the place of the program
    if (TCP ? !JSON_FIELD_INT(O, "SLAVE", 0, MODBUS_UNIT_MAX, false, &SLAVE, WHY) ||
                  !MODBUS_HOST_READ(O, &C->SLAVE, WHY)
            : !JSON_FIELD_INT(O, "SLAVE", 1, LAST, P != PORT_BOARD, &SLAVE, WHY)) {
        return false;
    }
    if (C->SCAN_MS > 0 && C->SCAN_MS < SCAN_MIN_MS) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "SCAN_MS MUST BE 0 OR FROM %d TO %d", SCAN_MIN_MS, SCAN_MAX_MS);
        return false;
    }
    C->SLAVE.PORT = P;
    C->SLAVE.DEVICE_ID = SLAVE;
    C->SLAVE.RX_WAIT_TIME = TIMEOUT;
    return true;
}

static void EMPTY(DEVICE_t *D) {
    free(D->POINTS);
    free(D->VALUES);
    free(D->ALARMS);
    free(D->SLIDES);
    memset(D, 0, sizeof(*D));
}

/* A device from its JSON text, with own memory for the values. false: D is empty, WHY has the reason. */
static bool DEVICE_MAKE(const cJSON *O, DEVICE_t *D, JSON_WHY_t *WHY) {
    memset(D, 0, sizeof(*D));
    if (!CONFIG_READ(O, &D->C, WHY)) {
        return false;
    }
    TEMPLATE_t *T = TEMPLATE_GET(D->C.TEMPLATE);
    if (T == NULL) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "TEMPLATE MUST BE IN THE LIST OF TEMPLATES, NOT %s", D->C.TEMPLATE);
        return false;
    }
    if (T->LOGIC != (D->C.SLAVE.PORT == PORT_LOGIC)) {
        strlcpy(WHY->TEXT, T->LOGIC ? "PORT MUST BE LOGIC, THE TEMPLATE IS A LOGIC PROGRAM"
                                    : "TEMPLATE MUST BE A LOGIC PROGRAM FOR THE PORT LOGIC", sizeof(WHY->TEXT));
        free(T);
        return false;
    }
    D->TOGETHER = SETUP_MENU_TOGETHER(D->C.TYPE);
    D->COUNT = T->POINT_COUNT;
    D->CATEGORY = T->CATEGORY;
    strlcpy(D->MAKER, T->MAKER, sizeof(D->MAKER));
    strlcpy(D->MODEL, T->NAME, sizeof(D->MODEL));
    D->MAX_REGISTERS = T->MAX_REGISTERS;
    D->READ_GAPS = T->READ_GAPS;
    D->WRITE_MULTIPLE = T->WRITE_MULTIPLE;
    D->POINTS = MEMORY_GET(D->COUNT * sizeof(POINT_t));
    D->VALUES = MEMORY_GET(D->COUNT * sizeof(VALUE_t));
    D->SLIDES = T->SLIDE_COUNT > 0 ? MEMORY_GET(T->SLIDE_COUNT * sizeof(SLIDE_t)) : NULL;
    if (D->POINTS != NULL && D->VALUES != NULL) {
        memcpy(D->POINTS, T->POINTS, D->COUNT * sizeof(POINT_t));
    }
    if (D->SLIDES != NULL) {
        D->SLIDE_COUNT = T->SLIDE_COUNT;
        memcpy(D->SLIDES, T->SLIDES, D->SLIDE_COUNT * sizeof(SLIDE_t));
    }
    free(T);
    if (D->POINTS == NULL || D->VALUES == NULL) {
        strlcpy(WHY->TEXT, "NOT ENOUGH MEMORY", sizeof(WHY->TEXT));
        EMPTY(D);
        return false;
    }
    for (int i = 0; D->C.WORD_ORDER >= 0 && D->C.SLAVE.PORT != PORT_LOGIC && i < D->COUNT; i++) {
        D->POINTS[i].ORDER = D->C.WORD_ORDER;
    }
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(O, "POINTS");
    const cJSON *P;
    int LINE = 0;
    if (L != NULL && !cJSON_IsArray(L)) {
        strlcpy(WHY->TEXT, "POINTS MUST BE A LIST", sizeof(WHY->TEXT));
        EMPTY(D);
        return false;
    }
    cJSON_ArrayForEach(P, L) {
        LINE++;
        if (!POINT_CHANGES(P, D, WHY)) {
            JSON_WHY_LINE("POINTS", LINE, WHY);
            EMPTY(D);
            return false;
        }
    }
    if (!SLAVE_ALARMS_READ(cJSON_GetObjectItemCaseSensitive(O, "ALARMS"), D->POINTS, D->COUNT, &D->ALARMS,
                           &D->ALARM_COUNT, WHY)) {
        EMPTY(D);
        return false;
    }
    D->THERE = true;
    D->GENERATION = ++GENERATIONS;
    return true;
}

/* The alarm that has an output pin, also when it is switched off now. NULL: the pin is free. NUMBER: not this device. */
static const SLAVE_ALARM_t *PIN_OWNER(int PIN, int NUMBER, int *OWNER) {
    for (int i = 0; i < DEVICES_MAX; i++) {
        for (int k = 0; LIST[i].THERE && i + 1 != NUMBER && k < LIST[i].ALARM_COUNT; k++) {
            if (LIST[i].ALARMS[k].OUTPUT == PIN) {
                *OWNER = i + 1;
                return &LIST[i].ALARMS[k];
            }
        }
    }
    return NULL;
}

/* Each output belongs to one alarm only. */
static bool PINS_FIT(const DEVICE_t *D, int NUMBER, JSON_WHY_t *WHY) {
    uint16_t MINE = 0;
    for (int i = 0; i < D->ALARM_COUNT; i++) {
        int PIN = D->ALARMS[i].OUTPUT, OWNER = 0;
        if (PIN == 0) {
            continue;
        }
        const char *NO = IO_PINS_ALARM_REFUSED(PIN);
        const SLAVE_ALARM_t *A = PIN_OWNER(PIN, NUMBER, &OWNER);
        if (NO != NULL) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "OUTPUT C%d %s", PIN, NO);
        } else if (A != NULL) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "OUTPUT C%d BELONGS TO THE ALARM %.24s OF DEVICE %d", PIN, A->NAME, OWNER);
        } else if (MINE & (1U << PIN)) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "OUTPUT C%d MUST BE USED ONLY ONCE", PIN);
        } else {
            MINE |= 1U << PIN;
            continue;
        }
        return JSON_WHY_LINE("ALARMS", i + 1, WHY);
    }
    return true;
}

/* Can devices of these two types work at the same time? */
static bool MEET(const DEVICE_t *A, const DEVICE_t *B) {
    bool HOST = (SETUP_MENU_HOST(A->C.TYPE) && B->TOGETHER) || (SETUP_MENU_HOST(B->C.TYPE) && A->TOGETHER);
    return A->C.TYPE[0] == '\0' || B->C.TYPE[0] == '\0' || strcmp(A->C.TYPE, B->C.TYPE) == 0 ||
           (A->TOGETHER && B->TOGETHER) || HOST;
}

/* Against the other devices. NUMBER: this device itself, or 0. */
static bool FITS(const DEVICE_t *D, int NUMBER, JSON_WHY_t *WHY) {
    int POINTS = D->COUNT;
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (!LIST[i].THERE || i + 1 == NUMBER) {
            continue;
        }
        POINTS += LIST[i].COUNT;
        const MODBUS_SLAVE_t *A = &LIST[i].C.SLAVE, *B = &D->C.SLAVE; // IP and TCP_PORT are 0 on a serial line
        /* Devices of different systems never work at the same time, so they may have the same number. */
        if (MEET(&LIST[i], D) && A->PORT == B->PORT && A->DEVICE_ID == B->DEVICE_ID && A->IP == B->IP && A->TCP_PORT == B->TCP_PORT) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "SLAVE MUST BE FREE ON THIS PORT, DEVICE %d %.31s HAS THE NUMBER %d",
                     i + 1, LIST[i].C.NAME, B->DEVICE_ID);
            return false;
        }
    }
    if (POINTS > DEVICE_POINTS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "ALL DEVICES TOGETHER MAY HAVE AT MOST %d VALUES", DEVICE_POINTS_MAX);
        return false;
    }
    if (D->C.SLAVE.PORT < PORT_TCP && strcmp(UART_PORT_STATUS(D->C.SLAVE.PORT), "NOT FITTED") == 0) {
        strlcpy(WHY->TEXT, "PORT MUST BE FITTED ON THIS BOARD", sizeof(WHY->TEXT));
        return false;
    }
    if (D->C.SLAVE.PORT == PORT_LOGIC && !LOGIC_FITS(D->C.TEMPLATE, D->C.SLAVE.DEVICE_ID, WHY)) {
        return false;
    }
    return PINS_FIT(D, NUMBER, WHY);
}

/* ==================== for the slave types and templates ==================== */
int DEVICES_OF_TYPE(const char *TYPE) {
    int N = 0;
    for (int i = 0; i < DEVICES_MAX; i++) {
        N += LIST[i].THERE && strcmp(LIST[i].C.TYPE, TYPE) == 0;
    }
    return N;
}

void DEVICES_TYPE_CHANGED(const char *TYPE) {
    bool TOGETHER = SETUP_MENU_TOGETHER(TYPE);
    if (!TAKE()) {
        return;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        LIST[i].TOGETHER = strcmp(LIST[i].C.TYPE, TYPE) == 0 ? TOGETHER : LIST[i].TOGETHER;
    }
    xSemaphoreGive(LOCK);
}

int DEVICES_WITH(const char *TEMPLATE_ID) {
    int N = 0;
    for (int i = 0; i < DEVICES_MAX; i++) {
        N += LIST[i].THERE && strcasecmp(LIST[i].C.TEMPLATE, TEMPLATE_ID) == 0;
    }
    return N;
}

bool DEVICES_TEMPLATE_FITS(const TEMPLATE_t *T, JSON_WHY_t *WHY) {
    int POINTS = 0;
    for (int i = 0; i < DEVICES_MAX; i++) {
        bool SAME = strcasecmp(LIST[i].C.TEMPLATE, T->ID) == 0;
        POINTS += LIST[i].THERE ? SAME ? T->POINT_COUNT : LIST[i].COUNT : 0;
        if (LIST[i].THERE && SAME && T->LOGIC != (LIST[i].C.SLAVE.PORT == PORT_LOGIC)) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "LOGIC CANNOT BE ADDED OR REMOVED WHILE DEVICE %d USES THIS TEMPLATE", i + 1);
            return false;
        }
    }
    if (POINTS > DEVICE_POINTS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "ALL DEVICES TOGETHER MAY HAVE AT MOST %d VALUES", DEVICE_POINTS_MAX);
        return false;
    }
    return true;
}

static void KEY_OF(int NUMBER, char OUT[8]) {
    snprintf(OUT, 8, "D%02u", (unsigned)NUMBER % 1000);
}

/* A change for a value that is not in the template any more would stop the device, so it is left out. */
static void OLD_CHANGES_REMOVE(cJSON *O) {
    cJSON *L = cJSON_GetObjectItemCaseSensitive(O, "POINTS");
    const cJSON *ID = cJSON_GetObjectItemCaseSensitive(O, "TEMPLATE");
    TEMPLATE_t *T = cJSON_IsString(ID) ? TEMPLATE_GET(ID->valuestring) : NULL;
    for (int i = cJSON_GetArraySize(L) - 1; T != NULL && i >= 0; i--) {
        const char *NAME = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(L, i), "NAME"));
        bool FOUND = false;
        for (int k = 0; NAME != NULL && k < T->POINT_COUNT; k++) {
            FOUND = FOUND || strcasecmp(T->POINTS[k].NAME, NAME) == 0;
        }
        if (!FOUND) {
            cJSON_DeleteItemFromArray(L, i);
        }
    }
    free(T);
}

/* Reads one saved device again. */
static void LOAD(int NUMBER) {
    char KEY[8];
    DEVICE_t D, OLD;
    JSON_WHY_t WHY = {"NOT SAVED"};
    KEY_OF(NUMBER, KEY);
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
    OLD_CHANGES_REMOVE(O);
    if (O == NULL || !DEVICE_MAKE(O, &D, &WHY)) {
        ESP_LOGE(TAG, "device %d is left out: %s", NUMBER, WHY.TEXT);
    } else if (TAKE()) {
        OLD = LIST[NUMBER - 1];
        LIST[NUMBER - 1] = D;
        xSemaphoreGive(LOCK);
        EMPTY(&OLD);
    } else {
        EMPTY(&D);
    }
    cJSON_Delete(O);
    free(T);
}

void DEVICES_TEMPLATE_CHANGED(const char *TEMPLATE_ID) {
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (LIST[i].THERE && strcasecmp(LIST[i].C.TEMPLATE, TEMPLATE_ID) == 0) {
            LOAD(i + 1);
        }
    }
    LOGIC_CHANGED();
    PID_DEVICES_CHANGED();
}

static void LOAD_KEY(const char *KEY, void *ARG) {
    int N = KEY[0] == 'D' ? atoi(KEY + 1) : 0;
    (void)ARG;
    if (N >= 1 && N <= DEVICES_MAX) {
        LOAD(N);
    }
}

esp_err_t DEVICES_START(void) {
    int N = 0;
    LOCK = xSemaphoreCreateMutex();
    if (LOCK == NULL) {
        return ESP_ERR_NO_MEM;
    }
    DEVICE_STORE_START(); // without it the device works, but nothing can be saved
    esp_err_t r = TEMPLATES_START();
    if (r != ESP_OK) {
        return r;
    }
    DEVICES_OPERATION_USE();
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, NULL);
    for (int i = 0; i < DEVICES_MAX; i++) {
        N += LIST[i].THERE;
    }
    ESP_LOGI(TAG, "%d devices", N);
    r = ENERGY_START();
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "used energy is not counted: %s", esp_err_to_name(r));
    }
    return DEVICE_SCAN_START();
}

/* ==================== for the logic programs ==================== */
bool DEVICE_LOGIC_THERE(int NUMBER) {
    return LIST[NUMBER - 1].THERE && LIST[NUMBER - 1].C.SLAVE.PORT == PORT_LOGIC;
}

/* CHANGE 2026-12-31: new. REASON: PID_CONTROLLER.c looks after the output and the settings of its controllers. */
bool DEVICE_PID_GET(int NUMBER, DEVICE_PID_t *OUT) {
    const DEVICE_t *D = &LIST[NUMBER - 1];
    uint32_t ALLOWED = ERRORS_ALLOWED();
    memset(OUT, 0, sizeof(*OUT));
    if (!D->THERE) {
        return true;
    }
    if (!TAKE()) {
        return false;
    }
    OUT->THERE = D->THERE;
    OUT->GOOD = D->THERE && STATE_OF(D, ALLOWED) == DEVICE_GOOD;
    OUT->CATEGORY = D->CATEGORY;
    OUT->SLAVE = D->C.SLAVE;
    strlcpy(OUT->TEMPLATE, D->C.TEMPLATE, sizeof(OUT->TEMPLATE));
    xSemaphoreGive(LOCK);
    return true;
}

bool DEVICE_PID_THERE(int NUMBER) {
    return LIST[NUMBER - 1].THERE && strcmp(CATEGORY_NAME(LIST[NUMBER - 1].CATEGORY), "PID_CONTROLLER") == 0;
}

bool DEVICE_LOGIC_GET(int NUMBER, DEVICE_LOGIC_t *OUT) {
    const DEVICE_t *D = &LIST[NUMBER - 1];
    if (!DEVICE_LOGIC_THERE(NUMBER) || !TAKE()) {
        return false;
    }
    bool OK = IN_USE(D) && D->C.SLAVE.PORT == PORT_LOGIC;
    *OUT = (DEVICE_LOGIC_t){.NUMBER = NUMBER, .SLOT = D->C.SLAVE.DEVICE_ID, .GENERATION = D->GENERATION, .RUNS = RUNS(D)};
    strlcpy(OUT->TEMPLATE, D->C.TEMPLATE, sizeof(OUT->TEMPLATE));
    strlcpy(OUT->NAME, D->C.NAME, sizeof(OUT->NAME));
    xSemaphoreGive(LOCK);
    return OK;
}

bool DEVICE_VALUE_GET(int NUMBER, const char *POINT, double *OUT) {
    const double *V = NULL;
    uint32_t ALLOWED = ERRORS_ALLOWED();
    if (NUMBER < 1 || NUMBER > DEVICES_MAX || !LIST[NUMBER - 1].THERE || !TAKE()) {
        return false;
    }
    const DEVICE_t *D = &LIST[NUMBER - 1];
    for (int i = 0; RUNS(D) && D->ERRORS_IN_A_ROW < ALLOWED && V == NULL && i < D->COUNT; i++) {
        V = strcasecmp(D->POINTS[i].NAME, POINT) == 0 ? GOOD_VALUE(D, i) : NULL;
    }
    *OUT = V != NULL ? *V : *OUT;
    xSemaphoreGive(LOCK);
    return V != NULL;
}

void DEVICE_READ_SOON(int NUMBER) {
    if (TAKE()) {
        LIST[NUMBER - 1].ERRORS_IN_A_ROW = 0;
        LIST[NUMBER - 1].NEXT_US = 0;
        xSemaphoreGive(LOCK);
    }
}

/* Also of alarms that are switched off now. */
uint16_t DEVICES_ALARM_PINS(void) {
    uint16_t PINS = 0;
    if (!TAKE()) {
        return 0xFFFF;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        for (int k = 0; LIST[i].THERE && k < LIST[i].ALARM_COUNT; k++) {
            PINS |= LIST[i].ALARMS[k].OUTPUT > 0 ? 1U << (LIST[i].ALARMS[k].OUTPUT - 1) : 0;
        }
    }
    xSemaphoreGive(LOCK);
    return PINS;
}

bool DEVICE_NAME_GET(int NUMBER, char OUT[LABEL_LEN + 1]) {
    if (!LIST[NUMBER - 1].THERE || !TAKE()) {
        return false;
    }
    bool OK = IN_USE(&LIST[NUMBER - 1]);
    strlcpy(OUT, LIST[NUMBER - 1].C.NAME, LABEL_LEN + 1);
    xSemaphoreGive(LOCK);
    return OK;
}

/* ==================== web ==================== */
/* LOCK is taken. */
static cJSON *DEVICE_JSON(int NUMBER, uint32_t ALLOWED) {
    const DEVICE_t *D = &LIST[NUMBER - 1];
    char FOLDER[DEVICE_FOLDER_LEN + 1];
    DEVICE_FOLDER(NUMBER, D->C.NAME, FOLDER);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "NUMBER", NUMBER);
    cJSON_AddStringToObject(O, "NAME", D->C.NAME);
    cJSON_AddStringToObject(O, "TEMPLATE", D->C.TEMPLATE);
    cJSON_AddStringToObject(O, "MAKE", D->MAKER);
    cJSON_AddStringToObject(O, "MODEL", D->MODEL);
    cJSON_AddStringToObject(O, "FOLDER", FOLDER); // on the SD card
    cJSON_AddStringToObject(O, "CATEGORY", CATEGORY_NAME(D->CATEGORY));
    cJSON_AddStringToObject(O, "VIEW", D->C.VIEW);
    cJSON_AddStringToObject(O, "TYPE", D->C.TYPE);
    cJSON_AddBoolToObject(O, "IN_USE", IN_USE(D)); // false: it belongs to another type of operation
    cJSON_AddStringToObject(O, "PORT", MODBUS_PORT_NAME(D->C.SLAVE.PORT));
    if (D->C.SLAVE.PORT == PORT_TCP) {
        char IP[16];
        esp_ip4addr_ntoa(&(esp_ip4_addr_t){.addr = D->C.SLAVE.IP}, IP, sizeof(IP));
        cJSON_AddStringToObject(O, "HOST", IP);
        cJSON_AddNumberToObject(O, "TCP_PORT", D->C.SLAVE.TCP_PORT);
    }
    cJSON_AddNumberToObject(O, "SLAVE", D->C.SLAVE.DEVICE_ID);
    cJSON_AddNumberToObject(O, "SCAN_MS", D->C.SCAN_MS);
    cJSON_AddBoolToObject(O, "ENABLED", D->C.ENABLED);
    cJSON_AddStringToObject(O, "STATE", STATE_NAME(STATE_OF(D, ALLOWED)));
    cJSON_AddStringToObject(O, "ERROR", RUNS(D) && D->WHY != NULL ? D->WHY : "");
    cJSON_AddNumberToObject(O, "READS", D->READS);
    cJSON_AddNumberToObject(O, "ERRORS", D->ERRORS);
    cJSON_AddNumberToObject(O, "ERRORS_NOW", D->ERRORS_IN_A_ROW); // one after the other, an answer sets it to 0
    SLAVE_COMM_SET_t S = COMM_NOW();
    cJSON_AddBoolToObject(O, "BLOCKED", RUNS(D) && BLOCKED(D, &S));
    if (D->GOOD_AT_S > 0) {
        cJSON_AddNumberToObject(O, "LAST_ANSWER_S", NOW_S() - D->GOOD_AT_S);
    } else {
        cJSON_AddNullToObject(O, "LAST_ANSWER_S");
    }
    /* When its values were read, for the graph. READ_AT in ms since 1970, null without a clock. */
    if (D->GOOD_AT_S > 0) {
        struct timeval T;
        int64_t AGO = (esp_timer_get_time() - D->READ_US) / 1000;
        gettimeofday(&T, NULL);
        cJSON_AddNumberToObject(O, "READ_AGO_MS", AGO);
        if (CLOCK_VALID(T.tv_sec)) {
            cJSON_AddNumberToObject(O, "READ_AT", (double)((int64_t)T.tv_sec * 1000 + T.tv_usec / 1000 - AGO));
        }
    }
    cJSON_AddItemToObject(O, "ALARMS", SLAVE_ALARMS_JSON(D->ALARMS, D->ALARM_COUNT, D->POINTS));
    return O;
}

static esp_err_t LIST_GET(httpd_req_t *req) {
    uint32_t ALLOWED = ERRORS_ALLOWED();
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    if (!TAKE()) {
        cJSON_Delete(D);
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    int POINTS = 0;
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (LIST[i].THERE) {
            cJSON_AddItemToArray(A, DEVICE_JSON(i + 1, ALLOWED));
            POINTS += LIST[i].COUNT;
        }
    }
    xSemaphoreGive(LOCK);
    cJSON_AddNumberToObject(D, "DEVICES_MAX", DEVICES_MAX);
    cJSON_AddNumberToObject(D, "POINTS", POINTS);
    cJSON_AddNumberToObject(D, "POINTS_MAX", DEVICE_POINTS_MAX);
    return DCN_API_DATA(req, D);
}

static int NUMBER_OF(const char *PATH) {
    const char *T = PATH + strlen(PATH_HEAD);
    char *END;
    long N = strtol(T, &END, 10);
    bool OK = T[0] >= '1' && T[0] <= '9' && (*END == '\0' || *END == '?') && N <= DEVICES_MAX;
    return OK && LIST[N - 1].THERE ? N : 0;
}

static esp_err_t ONE_GET(httpd_req_t *req) {
    char KEY[8];
    int N = NUMBER_OF(req->uri + strlen(DCN_API_BASE));
    if (N == 0) {
        return DCN_API_REPLY(req, 404, "THIS DEVICE DOES NOT EXIST");
    }
    KEY_OF(N, KEY);
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
    free(T);
    if (O != NULL && cJSON_GetObjectItemCaseSensitive(O, "POINTS") == NULL) {
        cJSON_AddArrayToObject(O, "POINTS");
    }
    return DCN_API_DATA(req, O);
}

/* LOCK is taken. */
static cJSON *VALUES_JSON(const DEVICE_t *D) {
    cJSON *A = cJSON_CreateArray();
    for (int i = 0; A != NULL && i < D->COUNT; i++) {
        const POINT_t *P = &D->POINTS[i];
        const VALUE_t *V = &D->VALUES[i];
        if (!P->USED) {
            continue;
        }
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "NAME", P->NAME);
        cJSON_AddStringToObject(O, "LABEL", P->LABEL);
        if (V->STATE == VALUE_GOOD || V->STATE == VALUE_OLD) {
            cJSON_AddNumberToObject(O, "VALUE", POINT_ROUND(P, V->VALUE));
        } else {
            cJSON_AddNullToObject(O, "VALUE");
        }
        cJSON_AddStringToObject(O, "UNIT", P->UNIT);
        cJSON_AddNumberToObject(O, "DECIMALS", P->DECIMALS);
        cJSON_AddStringToObject(O, "STATE", POINT_STATE(D, i));
        cJSON_AddBoolToObject(O, "WRITE", P->WRITE);
        if (P->TYPE == POINT_BOOL) {
            cJSON_AddBoolToObject(O, "BOOL", true); // the page shows on and off
        }
        cJSON_AddItemToArray(A, O);
    }
    return A;
}

/* The kinds of devices in use, each one once. The menu and the dashboard follow them. */
cJSON *DEVICES_OPERATIONS_JSON(void) {
    cJSON *A = cJSON_CreateArray();
    uint32_t HAS = 0;
    DEVICE_SET_t S;
    SETTINGS_GET(SET_DEVICE, &S);
    if (TAKE()) {
        for (int i = 0; i < DEVICES_MAX; i++) {
            HAS |= IN_USE(&LIST[i]) ? 1U << LIST[i].CATEGORY : 0;
        }
        xSemaphoreGive(LOCK);
    }
    for (int i = 0; i < 32; i++) {
        const char *NAME = CATEGORY_NAME(i);
        bool WATER = strcmp(S.OPERATION, OPERATION_WATER) == 0 && strcmp(NAME, OPERATION_WATER) == 0;
        if ((HAS & 1U << i) != 0 || WATER) {
            cJSON_AddItemToArray(A, cJSON_CreateString(NAME));
        }
    }
    return A;
}

/* The devices with their values into A. ONLY 0: all of them. */
static bool LIVE_ITEMS(cJSON *A, int ONLY) {
    uint32_t ALLOWED = ERRORS_ALLOWED();
    if (A == NULL || !TAKE()) {
        return false;
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (IN_USE(&LIST[i]) && (ONLY == 0 || ONLY == i + 1)) {
            cJSON *O = DEVICE_JSON(i + 1, ALLOWED);
            cJSON_AddItemToObject(O, "POINTS", VALUES_JSON(&LIST[i]));
            cJSON_AddItemToArray(A, O);
        }
    }
    xSemaphoreGive(LOCK);
    cJSON *O;
    cJSON_ArrayForEach(O, A) {
        cJSON *E = ENERGY_JSON(cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(O, "NUMBER")));
        if (E != NULL) {
            cJSON_AddItemToObject(O, "ENERGY", E);
        }
    }
    return true;
}

char *DEVICES_LIVE_TEXT(void) {
    cJSON *D = cJSON_CreateObject();
    cJSON_AddStringToObject(D, "EVENT", "DEVICES");
    cJSON_AddNumberToObject(D, "BATCH_CHANGES", BATCH_CHANGES()); // another number: read /batches again
    cJSON_AddItemToObject(D, "HOOTER", SLAVE_ALARM_HOOTER_JSON());
    char *T = LIVE_ITEMS(cJSON_AddArrayToObject(D, "ITEMS"), 0) ? cJSON_PrintUnformatted(D) : NULL;
    cJSON_Delete(D);
    return T;
}

static esp_err_t LIVE_GET(httpd_req_t *req) {
    char QUERY[48] = "", ONE[8] = "";
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    int ONLY = DCN_API_QUERY(QUERY, "DEVICE", ONE, sizeof(ONE)) ? atoi(ONE) : 0;
    if (ONE[0] != '\0' && (ONLY < 1 || ONLY > DEVICES_MAX || !LIST[ONLY - 1].THERE)) {
        return DCN_API_REPLY(req, 404, "THIS DEVICE DOES NOT EXIST");
    }
    cJSON *D = cJSON_CreateObject();
    cJSON_AddItemToObject(D, "HOOTER", SLAVE_ALARM_HOOTER_JSON());
    if (!LIVE_ITEMS(cJSON_AddArrayToObject(D, "ITEMS"), ONLY)) {
        cJSON_Delete(D);
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    return DCN_API_DATA(req, D);
}

/* ==================== the JSON of the first DCN program ==================== */
/* LOCK is taken. "PARA_1": ["ACTIVE_ENERGY", "123.45", "kWh"]. OFF: no communication. */
static cJSON *OLD_SLIDE_JSON(const DEVICE_t *D, int SLIDE, bool LOST) {
    cJSON *O = cJSON_CreateObject();
    int N = 0;
    cJSON_AddStringToObject(O, "SLIDE_HEADER", D->SLIDES[SLIDE - 1]);
    for (int i = 0; i < D->COUNT; i++) {
        const POINT_t *P = &D->POINTS[i];
        char KEY[20], VALUE[40] = "OFF";
        if (P->SLIDE != SLIDE || !P->USED) {
            continue;
        }
        const double *V = LOST ? NULL : GOOD_VALUE(D, i);
        if (V != NULL) {
            snprintf(VALUE, sizeof(VALUE), *V > -1e15 && *V < 1e15 ? "%.*f" : "%.*e", P->DECIMALS, *V);
        }
        const char *PARTS[] = {P->NAME, VALUE, P->UNIT};
        snprintf(KEY, sizeof(KEY), "PARA_%d", ++N);
        cJSON_AddItemToObject(O, KEY, cJSON_CreateStringArray(PARTS, COUNT_OF(PARTS)));
    }
    return O;
}

/* LOCK is taken. That program had one alarm for each slave, so here is the first one. */
static void OLD_ALARM_ADD(cJSON *O, const DEVICE_t *D) {
    static const char *const NAMES[] = {"ALERT_DISABLE", "ALERT_DISABLE", "NORMAL", "LOW", "HIGH"};
    const SLAVE_ALARM_t *A = D->ALARM_COUNT > 0 ? &D->ALARMS[0] : NULL;
    char PIN[8] = "", LOW[24] = "", HIGH[24] = "", HYSTERESIS[24] = "";
    if (A != NULL) {
        snprintf(PIN, sizeof(PIN), A->OUTPUT > 0 ? "C%u" : "", (unsigned)A->OUTPUT % 100);
        snprintf(LOW, sizeof(LOW), A->HAS_LOW ? "%.10g" : "", A->LOW);
        snprintf(HIGH, sizeof(HIGH), A->HAS_HIGH ? "%.10g" : "", A->HIGH);
        snprintf(HYSTERESIS, sizeof(HYSTERESIS), "%.10g", A->HYSTERESIS);
    }
    const char *POINT = A != NULL ? D->POINTS[A->POINT].NAME : "";
    cJSON_AddStringToObject(O, "SOFT_ALARM_ALERT", NAMES[A != NULL ? A->STATE : ALARM_IS_OFF]);
    cJSON_AddStringToObject(O, "CONTROLLER_PIN", PIN);
    cJSON_AddStringToObject(O, "ALARM_PARAMETER_NAME", POINT);
    cJSON_AddStringToObject(O, "ALARM_LOW_THRESHOLD", LOW);
    cJSON_AddStringToObject(O, "ALARM_HIGH_THRESHOLD", HIGH);
    cJSON_AddBoolToObject(O, "ALARM_HYS_THRESHOLD_CHECK", A != NULL && A->HYSTERESIS > 0);
    cJSON_AddStringToObject(O, "ALARM_HYS_THRESHOLD_PAR_NAME", POINT);
    cJSON_AddStringToObject(O, "ALARM_HYS_THRESHOLD", HYSTERESIS);
}

/* LOCK is taken. */
static cJSON *OLD_SLAVE_JSON(int NUMBER, uint32_t ALLOWED) {
    const DEVICE_t *D = &LIST[NUMBER - 1];
    bool LOST = STATE_OF(D, ALLOWED) == DEVICE_LOST;
    int DECIMALS = 0;
    cJSON *O = cJSON_CreateObject();
    for (int i = 0; i < D->COUNT; i++) {
        DECIMALS = D->POINTS[i].DECIMALS > DECIMALS ? D->POINTS[i].DECIMALS : DECIMALS;
    }
    cJSON_AddStringToObject(O, "DEVICE_TYPE", CATEGORY_NAME(D->CATEGORY));
    cJSON_AddStringToObject(O, "DEVICE_NAME", D->C.NAME);
    cJSON_AddNumberToObject(O, "SLAVE_ID", D->C.SLAVE.DEVICE_ID);
    cJSON_AddNumberToObject(O, "SLAVE_NO", NUMBER);
    cJSON_AddStringToObject(O, "SLAVE_MAKE", D->MAKER);
    cJSON_AddStringToObject(O, "SLAVE_MODEL", D->MODEL);
    cJSON_AddNumberToObject(O, "DECIMAL_POINT_INTEGER", DECIMALS);
    OLD_ALARM_ADD(O, D);
    cJSON_AddNumberToObject(O, "COUNT_SLIDE", D->SLIDE_COUNT);
    for (int S = 1; S <= D->SLIDE_COUNT; S++) {
        char KEY[20];
        snprintf(KEY, sizeof(KEY), "SLIDE_%d", S);
        cJSON_AddItemToObject(O, KEY, OLD_SLIDE_JSON(D, S, LOST));
    }
    return O;
}

/* GET /live-data: the names, texts and slides are those of LIVE_DATA_CONVERT_JSON in SLAVE_SYSTEM_MAIN.c, so programs
 * that read the first DCN go on working. Without the envelope SUCCESS and DATA. */
static esp_err_t OLD_FORM_GET(httpd_req_t *req) {
    uint32_t ALLOWED = ERRORS_ALLOWED();
    cJSON *ROOT = cJSON_CreateObject();
    int COUNT = 0;
    cJSON_AddNumberToObject(ROOT, "SLAVE_COUNT", 0); // its place is first
    DCN_LIVE_HEAD_ADD(ROOT);
    cJSON *H = SLAVE_ALARM_HOOTER_JSON();
    bool ON = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(H, "ON"));
    cJSON_Delete(H);
    cJSON_AddStringToObject(ROOT, "HOOTER_FEEDBACK_BUTTON", ON ? "ON" : "OFF");
    if (!TAKE()) {
        cJSON_Delete(ROOT);
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (IN_USE(&LIST[i])) {
            char KEY[20];
            snprintf(KEY, sizeof(KEY), "SLAVE_%d", ++COUNT);
            cJSON_AddItemToObject(ROOT, KEY, OLD_SLAVE_JSON(i + 1, ALLOWED));
        }
    }
    xSemaphoreGive(LOCK);
    cJSON_SetNumberValue(cJSON_GetObjectItemCaseSensitive(ROOT, "SLAVE_COUNT"), COUNT);
    for (int i = 1; i <= COUNT; i++) {
        char KEY[20];
        snprintf(KEY, sizeof(KEY), "SLAVE_%d", i);
        cJSON *O = cJSON_GetObjectItemCaseSensitive(ROOT, KEY);
        BATCH_OLD_FORM_ADD(O, cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(O, "SLAVE_NO")));
    }
    char *T = cJSON_PrintUnformatted(ROOT);
    cJSON_Delete(ROOT);
    if (T == NULL) {
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t r = httpd_resp_sendstr(req, T);
    free(T);
    return r;
}

static void DELETE_ONE(int NUMBER, DCN_ANSWER_t *A) {
    char KEY[8];
    DEVICE_t OLD;
    KEY_OF(NUMBER, KEY);
    esp_err_t r = DEVICE_TEXT_DELETE(SPACE, KEY);
    if (r != ESP_OK || !TAKE()) {
        DCN_REFUSE(A, r != ESP_OK ? DCN_API_STATUS(r) : 503, "NOT DELETED: %s",
                   r != ESP_OK ? DEVICE_TEXT_WHY(r) : "BUSY, TRY AGAIN");
        return;
    }
    OLD = LIST[NUMBER - 1];
    memset(&LIST[NUMBER - 1], 0, sizeof(OLD));
    xSemaphoreGive(LOCK);
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%d %s", NUMBER, OLD.C.NAME);
    EMPTY(&OLD);
    ENERGY_DELETE(NUMBER);
    LOGIC_CHANGED();
    DCN_SAY(A, "DELETED");
}

/* D is checked and moves into the list. */
static void SAVE(const cJSON *BODY, int NUMBER, bool NEW, DEVICE_t *D, DCN_ANSWER_t *A) {
    char KEY[8];
    KEY_OF(NUMBER, KEY);
    char *T = cJSON_PrintUnformatted(BODY);
    esp_err_t r = T != NULL ? DEVICE_TEXT_SAVE(SPACE, KEY, T) : ESP_ERR_NO_MEM;
    free(T);
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", DEVICE_TEXT_WHY(r));
        EMPTY(D);
        return;
    }
    if (!TAKE()) {
        EMPTY(D);
        DCN_REFUSE(A, 503, "SAVED, BUT IT IS USED ONLY AFTER A RESTART");
        return;
    }
    DEVICE_t OLD = LIST[NUMBER - 1];
    LIST[NUMBER - 1] = *D;
    xSemaphoreGive(LOCK);
    const MODBUS_SLAVE_t *X = &OLD.C.SLAVE, *Y = &D->C.SLAVE;
    if (X->PORT != Y->PORT || X->DEVICE_ID != Y->DEVICE_ID || X->IP != Y->IP || X->TCP_PORT != Y->TCP_PORT ||
        strcmp(OLD.C.TEMPLATE, D->C.TEMPLATE) != 0) {
        ENERGY_METER_CHANGED(NUMBER);
    }
    EMPTY(&OLD);
    LOGIC_CHANGED();
    PID_DEVICES_CHANGED();
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%d %s", NUMBER, D->C.NAME);
    A->STATUS = NEW ? 201 : 200;
    A->DATA = cJSON_CreateObject();
    cJSON_AddNumberToObject(A->DATA, "NUMBER", NUMBER);
    DCN_SAY(A, "SAVED");
}

/* POST /devices, PUT and DELETE /devices/<number>. PUT replaces the whole device. */
static void APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    bool NEW = strcmp(C->METHOD, "POST") == 0;
    int N = NEW ? 0 : NUMBER_OF(C->PATH);
    DEVICE_t D;
    JSON_WHY_t WHY;
    if (!NEW && N == 0) {
        DCN_REFUSE(A, 404, "THIS DEVICE DOES NOT EXIST");
        return;
    }
    if (strcmp(C->METHOD, "DELETE") == 0) {
        DELETE_ONE(N, A);
        return;
    }
    for (int i = 0; NEW && N == 0 && i < DEVICES_MAX; i++) {
        N = LIST[i].THERE ? 0 : i + 1;
    }
    if (N == 0) {
        DCN_REFUSE(A, 409, "AT MOST %d DEVICES", DEVICES_MAX);
        return;
    }
    if (!DEVICE_MAKE(C->BODY, &D, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (!FITS(&D, N, &WHY)) {
        EMPTY(&D);
        DCN_REFUSE(A, 409, "%s", WHY.TEXT);
        return;
    }
    SAVE(C->BODY, N, NEW, &D, A);
}

/* ==================== commands ==================== */
#define COMM_BLOCKED_TEXT "THE COMMUNICATION IS BLOCKED AFTER TOO MANY ERRORS, PRESS COMM RESET"

typedef struct {
    CONFIG_t C;
    bool MULTIPLE;
    bool RUNS;
    bool BLOCKED;
    bool FOUND;
    POINT_t POINT;
} TARGET_t;

static bool TARGET_GET(int NUMBER, const char *POINT, TARGET_t *T) {
    bool THERE = false;
    SLAVE_COMM_SET_t S = COMM_NOW();
    memset(T, 0, sizeof(*T));
    if (NUMBER < 1 || NUMBER > DEVICES_MAX || !TAKE()) {
        return false;
    }
    const DEVICE_t *D = &LIST[NUMBER - 1];
    if (D->THERE) {
        THERE = true;
        T->C = D->C;
        T->MULTIPLE = D->WRITE_MULTIPLE;
        T->RUNS = RUNS(D);
        T->BLOCKED = BLOCKED(D, &S);
    }
    for (int i = 0; THERE && i < D->COUNT; i++) {
        if (strcasecmp(D->POINTS[i].NAME, POINT) == 0) {
            T->POINT = D->POINTS[i];
            T->FOUND = true;
        }
    }
    xSemaphoreGive(LOCK);
    return THERE;
}

/* The new value is read back soon. */
static void READ_SOON(int NUMBER) {
    if (TAKE()) {
        LIST[NUMBER - 1].NEXT_US = 0;
        xSemaphoreGive(LOCK);
    }
}

bool DEVICE_VALUE_WRITE(int NUMBER, const char *POINT, double VALUE, JSON_WHY_t *WHY) {
    TARGET_t T;
    const char *BAD = !TARGET_GET(NUMBER, POINT, &T) ? "THIS DEVICE DOES NOT EXIST"
                      : !T.RUNS                      ? "THIS DEVICE IS SWITCHED OFF"
                      : T.BLOCKED                    ? COMM_BLOCKED_TEXT
                      : !T.FOUND                     ? "THIS VALUE DOES NOT EXIST"
                      : !T.POINT.WRITE               ? "THIS VALUE CAN ONLY BE READ"
                                                     : NULL;
    if (BAD != NULL) {
        strlcpy(WHY->TEXT, BAD, sizeof(WHY->TEXT));
        return false;
    }
    if (!POINT_WRITE(&T.C.SLAVE, &T.POINT, T.MULTIPLE, VALUE, WHY)) {
        return false;
    }
    READ_SOON(NUMBER);
    return true;
}

static bool COMMAND_FIND(const char *TEMPLATE, const char *NAME, COMMAND_t *OUT) {
    TEMPLATE_t *T = TEMPLATE_GET(TEMPLATE);
    bool FOUND = false;
    for (int i = 0; T != NULL && i < T->COMMAND_COUNT; i++) {
        if (strcasecmp(T->COMMANDS[i].NAME, NAME) == 0) {
            *OUT = T->COMMANDS[i];
            FOUND = true;
        }
    }
    free(T);
    return FOUND;
}

static void COMMAND_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"DEVICE", "POINT", "COMMAND", "VALUE"};
    char POINT[POINT_NAME_LEN + 1] = "", COMMAND[POINT_NAME_LEN + 1] = "";
    int NUMBER = 0;
    double VALUE = 0;
    bool HAS = false;
    JSON_WHY_t WHY;
    TARGET_t T;
    COMMAND_t K;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_INT(C->BODY, "DEVICE", 1, DEVICES_MAX, true, &NUMBER, &WHY) ||
        !JSON_FIELD_RULE(C->BODY, "POINT", POINT, sizeof(POINT), false, RULE_CODE, &WHY) ||
        !JSON_FIELD_RULE(C->BODY, "COMMAND", COMMAND, sizeof(COMMAND), false, RULE_CODE, &WHY) ||
        !JSON_FIELD_DOUBLE(C->BODY, "VALUE", &VALUE, &HAS, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if ((POINT[0] == '\0') == (COMMAND[0] == '\0') || HAS != (POINT[0] != '\0')) {
        DCN_REFUSE(A, 400, "SEND POINT WITH VALUE, OR COMMAND");
        return;
    }
    if (!TARGET_GET(NUMBER, POINT, &T)) {
        DCN_REFUSE(A, 404, "THIS DEVICE DOES NOT EXIST");
        return;
    }
    if (!T.RUNS || T.BLOCKED) {
        DCN_REFUSE(A, 409, "%s", T.RUNS ? COMM_BLOCKED_TEXT : "THIS DEVICE IS SWITCHED OFF");
        return;
    }
    if (POINT[0] != '\0' && (!T.FOUND || !T.POINT.WRITE)) {
        DCN_REFUSE(A, T.FOUND ? 409 : 404, T.FOUND ? "THIS VALUE CAN ONLY BE READ" : "THIS VALUE DOES NOT EXIST");
        return;
    }
    if (COMMAND[0] != '\0' && !COMMAND_FIND(T.C.TEMPLATE, COMMAND, &K)) {
        DCN_REFUSE(A, 404, "THIS COMMAND DOES NOT EXIST");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%d %s %s", NUMBER, T.C.NAME, POINT[0] != '\0' ? POINT : COMMAND);
    bool OK = POINT[0] != '\0' ? POINT_WRITE(&T.C.SLAVE, &T.POINT, T.MULTIPLE, VALUE, &WHY)
                               : COMMAND_SEND(&T.C.SLAVE, &K, &WHY);
    if (!OK) {
        DCN_REFUSE(A, strncmp(WHY.TEXT, "VALUE", 5) == 0 ? 400 : 409, "%s", WHY.TEXT);
        return;
    }
    READ_SOON(NUMBER);
    DCN_SAY(A, "THE DEVICE HAS TAKEN IT");
}

/* The outputs that an alarm can have. The list is only changed in the task of the web server, so no lock is needed. */
static esp_err_t ALARM_GET(httpd_req_t *req) {
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "PINS");
    for (int PIN = 1; PIN <= ALARM_OUTPUT_LAST; PIN++) {
        int OWNER = 0;
        const char *NO = IO_PINS_ALARM_REFUSED(PIN);
        const SLAVE_ALARM_t *X = PIN_OWNER(PIN, 0, &OWNER);
        cJSON *O = cJSON_CreateObject();
        cJSON_AddNumberToObject(O, "PIN", PIN);
        cJSON_AddBoolToObject(O, "FREE", NO == NULL && X == NULL);
        cJSON_AddNumberToObject(O, "DEVICE", OWNER);
        cJSON_AddStringToObject(O, "ALARM", X != NULL ? X->NAME : "");
        cJSON_AddStringToObject(O, "WHY", NO != NULL ? NO : "");
        cJSON_AddItemToArray(A, O);
    }
    cJSON_AddNumberToObject(D, "ALARMS_MAX", SLAVE_ALARMS_MAX);
    cJSON_AddBoolToObject(D, "CHIP", IO_PINS_CHIP());
    return DCN_API_DATA(req, D);
}

/* Acknowledges: the hooter is quiet until the next alarm. The output of the slave stays on. */
static void ALARM_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"DEVICE"};
    JSON_WHY_t WHY;
    int NUMBER = 0;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_INT(C->BODY, "DEVICE", 1, DEVICES_MAX, false, &NUMBER, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    int N = ALARMS_SILENCE(NUMBER);
    if (N < 0) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    if (N == 0) {
        DCN_REFUSE(A, 409, "THERE IS NO NEW ALARM");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%d ALARMS", N);
    DCN_SAY(A, "ACKNOWLEDGED");
}

/* POST /devices/comm-reset: the errors of a blocked slave are 0 again, and it is read as before. */
static void COMM_RESET_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"DEVICE"};
    JSON_WHY_t WHY;
    TARGET_t T;
    int NUMBER = 0;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_INT(C->BODY, "DEVICE", 1, DEVICES_MAX, true, &NUMBER, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (!TARGET_GET(NUMBER, "", &T)) {
        DCN_REFUSE(A, 404, "THIS DEVICE DOES NOT EXIST");
        return;
    }
    if (!T.RUNS || !T.BLOCKED) {
        DCN_REFUSE(A, 409, "THE COMMUNICATION OF THIS DEVICE IS NOT BLOCKED");
        return;
    }
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    LIST[NUMBER - 1].ERRORS_IN_A_ROW = 0;
    LIST[NUMBER - 1].GOOD_AT_S = 0; // state WAITING until the next answer
    LIST[NUMBER - 1].NEXT_US = 0;
    xSemaphoreGive(LOCK);
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%d %s", NUMBER, T.C.NAME);
    DCN_SAY(A, "IT IS READ AGAIN");
}

void DEVICES_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/devices",
         .PLACE = "DEVICES",
         .GET = LIST_GET,
         .APPLY = APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_CONFIGURATION,
         .ALSO = {MODULE_DEVICES, MODULE_BATCHES, MODULE_PID}},
        {.URI = "/devices/live", .PLACE = "DEVICES", .GET = LIVE_GET, .MODULE = MODULE_DEVICES},
        {.URI = "/live-data", .PLACE = "DEVICES", .GET = OLD_FORM_GET, .MODULE = MODULE_DEVICES},
        {.URI = "/devices/command",
         .PLACE = "DEVICES",
         .APPLY = COMMAND_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_DEVICES,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
        {.URI = "/devices/alarm",
         .PLACE = "DEVICES",
         .GET = ALARM_GET,
         .APPLY = ALARM_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_DEVICES,
         .RIGHT = RIGHT_CONTROL},
        {.URI = "/devices/comm-reset",
         .PLACE = "COMM_RESET",
         .APPLY = COMM_RESET_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_DEVICES,
         .RIGHT = RIGHT_CONTROL},
        {.URI = "/devices/*",
         .PLACE = "DEVICES",
         .GET = ONE_GET,
         .APPLY = APPLY,
         .METHODS = DCN_PUT | DCN_DELETE,
         .MODULE = MODULE_CONFIGURATION,
         .ALSO = {MODULE_DEVICES}},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
