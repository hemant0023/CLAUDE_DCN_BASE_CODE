/*
 * ENERGY_METER.c
 *
 * Everything of the category energy meter: the count of used energy (see ENERGY_METER.h), and the ready templates.
 * The registers come from published manuals and lists, see docs/TEMPLATES.md. None was tested with a real meter. An
 * own copy can be changed on the web page.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "BOARD_CONFIG.h"
#include "ENERGY_METER.h"
#include "HEAP_DEBUG.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"

#define TAG "ENERGY"
#define SPACE "ENERGY"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define SAVED_VERSION 1
#define DAYS_KEPT 31
#define MONTHS_KEPT 12
#define SAVE_EVERY_S 3600
#define SAVE_MAX_AFTER_S 600 // a new highest power is worth a write, but not more often than this
#define STEP_BACK_KWH 0.1    // rounding inside a meter, not a new count
#define STEP_ODD_KWH 10      // a step like this must be read more than once
#define ODD_READINGS 3
#define ODD_FOR_S 30

typedef struct {
    uint32_t DATE; // 20261229, a month 202612. 0: empty
    float KWH;
    float MAX_KW;
    uint32_t MAX_AT; // seconds since 1970. 0: not known
} PERIOD_t;

/* As it is in the flash. Another layout needs another SAVED_VERSION. */
typedef struct {
    uint32_t VERSION;
    bool KNOWN;     // COUNTER is of the present meter
    double COUNTER; // of the meter, the last good reading
    double BEFORE;  // the counter before it went back. 0: never
    double TOTAL;   // all steps since this slave was set up
    double DAY_START, MONTH_START; // TOTAL at that moment
    PERIOD_t DAY, MONTH;           // the present ones, their KWH is TOTAL minus START
    PERIOD_t DAYS[DAYS_KEPT], MONTHS[MONTHS_KEPT]; // finished ones, the newest first
    float DEMAND; // highest demand, from the register of the meter. NAN: it has none
    uint32_t DEMAND_AT;
} SAVED_t;

typedef struct {
    SAVED_t S;
    bool CHANGED, MAX_NEW;
    uint32_t SAVED_S; // time since the start of the device
    uint8_t ODD;      // so many odd readings in a row
    uint32_t ODD_S;
} ENERGY_t;

static ENERGY_t *LIST[DEVICES_MAX]; // memory only for slaves that are energy meters
static SAVED_t *COPY;               // the one that is being saved
static SemaphoreHandle_t LOCK;
static SemaphoreHandle_t FLASH; // for COPY

static bool TAKE(void) {
    if (LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        return true;
    }
    ESP_LOGW(TAG, "busy");
    return false;
}

static uint32_t NOW_S(void) {
    return esp_timer_get_time() / 1000000;
}

static void KEY_OF(int NUMBER, char OUT[8]) {
    snprintf(OUT, 8, "E%02u", (unsigned)NUMBER % 100);
}

/* ==================== which value is what ==================== */
/* 1000 for MWh, 1 for kWh, 0.001 for Wh. 0: another unit. TAIL: "Wh" or "W" */
static double UNIT_FACTOR(const char *UNIT, const char *TAIL) {
    static const struct {
        char HEAD;
        double FACTOR;
    } HEADS[] = {{'k', 1}, {'K', 1}, {'M', 1000}};
    if (strcmp(UNIT, TAIL) == 0) {
        return 0.001;
    }
    for (size_t i = 0; i < COUNT_OF(HEADS); i++) {
        if (UNIT[0] == HEADS[i].HEAD && strcmp(UNIT + 1, TAIL) == 0) {
            return HEADS[i].FACTOR;
        }
    }
    return 0;
}

static bool HAS(const char *NAME, const char *A, const char *B) {
    return strcasestr(NAME, A) != NULL || strcasestr(NAME, B) != NULL;
}

typedef enum { WANT_ENERGY, WANT_POWER, WANT_DEMAND } WANT_t;

/* By unit and name, so own templates work too. The value in kWh or kW. NAN: not there or not good.
 * THERE: the meter has such a value. */
static double VALUE_OF(const SCAN_JOB_t *J, WANT_t WANT, bool *THERE) {
    int PLACE = -1;
    double FACTOR = 0;
    for (int i = 0; i < J->POINT_COUNT; i++) {
        const POINT_t *P = &J->POINTS[i];
        double F = UNIT_FACTOR(P->UNIT, WANT == WANT_ENERGY ? "Wh" : "W");
        size_t N = strlen(P->NAME);
        bool DEMAND = HAS(P->NAME, "DEMAND", "_MAX");
        bool PHASE = N > 0 && P->NAME[N - 1] >= '1' && P->NAME[N - 1] <= '3';
        bool IN = WANT == WANT_ENERGY && HAS(P->NAME, "IMPORT", "_IN");
        bool OUT = WANT == WANT_ENERGY && HAS(P->NAME, "EXPORT", "_OUT");
        if (!P->USED || F == 0 || DEMAND != (WANT == WANT_DEMAND) || PHASE || OUT) {
            continue;
        }
        if (!IN) {
            PLACE = i; // the first one that fits
            FACTOR = F;
            break;
        }
        if (PLACE < 0) {
            PLACE = i; // import only if there is no total
            FACTOR = F;
        }
    }
    *THERE = PLACE >= 0;
    bool GOOD = PLACE >= 0 && J->VALUES[PLACE].STATE == VALUE_GOOD && isfinite(J->VALUES[PLACE].VALUE);
    return GOOD ? J->VALUES[PLACE].VALUE * FACTOR : NAN;
}

/* ==================== counting. LOCK is taken ==================== */
static uint32_t DATE_OF(time_t T) {
    struct tm M;
    localtime_r(&T, &M);
    return (M.tm_year + 1900) * 10000 + (M.tm_mon + 1) * 100 + M.tm_mday;
}

/* A new day or month: the present one moves into its list. */
static void PERIOD_LOOK(PERIOD_t *P, double *START, PERIOD_t *OLD, size_t COUNT, uint32_t DATE, double TOTAL) {
    if (P->DATE == DATE) {
        return;
    }
    if (P->DATE != 0) {
        P->KWH = TOTAL - *START;
        memmove(OLD + 1, OLD, (COUNT - 1) * sizeof(*OLD));
        OLD[0] = *P;
        *START = TOTAL; // energy that was used before the clock was set belongs to the first day
    }
    *P = (PERIOD_t){.DATE = DATE};
}

/* false: the reading is odd and must be seen again. */
static bool ODD_ENOUGH(ENERGY_t *E) {
    if (E->ODD == 0) {
        E->ODD_S = NOW_S();
    }
    E->ODD += E->ODD < UINT8_MAX;
    return E->ODD >= ODD_READINGS && NOW_S() - E->ODD_S >= ODD_FOR_S;
}

/* Adds the step since the last reading. true: the meter has begun a new count. */
static bool COUNTER_LOOK(ENERGY_t *E, double V) {
    SAVED_t *S = &E->S;
    double STEP = V - S->COUNTER;
    bool BACK = false;
    if (!S->KNOWN) {
        S->KNOWN = true;
        S->COUNTER = V;
        S->BEFORE = 0;
        E->CHANGED = true;
        return false;
    }
    if (STEP < 0 && STEP > -STEP_BACK_KWH) {
        return false;
    }
    if (STEP < 0 || STEP > STEP_ODD_KWH) {
        if (!ODD_ENOUGH(E)) {
            return false;
        }
        BACK = STEP < 0;
        if (BACK) {
            S->BEFORE = S->COUNTER;
            STEP = 0;
        } else if (S->BEFORE > 0 && V >= S->BEFORE) {
            STEP = V - S->BEFORE; // the old count is back, it was only away for a while
            S->BEFORE = 0;
        }
    }
    E->ODD = 0;
    E->CHANGED = E->CHANGED || STEP > 0 || BACK;
    S->TOTAL += STEP;
    S->COUNTER = V;
    return BACK;
}

static void POWER_LOOK(ENERGY_t *E, double KW, uint32_t AT) {
    PERIOD_t *P[] = {&E->S.DAY, &E->S.MONTH};
    for (size_t i = 0; isfinite(KW) && i < COUNT_OF(P); i++) {
        if (P[i]->DATE != 0 && KW > P[i]->MAX_KW) {
            P[i]->MAX_KW = KW;
            P[i]->MAX_AT = AT;
            E->MAX_NEW = true;
        }
    }
}

/* The register keeps the highest demand itself. Here only its time is added. */
static void DEMAND_LOOK(ENERGY_t *E, double KW, uint32_t AT) {
    float V = KW;
    if (!isfinite(KW) || V == E->S.DEMAND) {
        return;
    }
    E->S.DEMAND_AT = isnan(E->S.DEMAND) ? 0 : AT; // the first reading may be old
    E->S.DEMAND = V;
    E->MAX_NEW = true;
}

/* LOCK is not taken. Memory for a new meter. */
static ENERGY_t *MAKE(void) {
    /* CHANGE 2026-12-31: COPY comes with the first meter. REASON: no memory for meters on a device without one. */
    COPY = COPY != NULL ? COPY : MEMORY_GET(sizeof(*COPY));
    ENERGY_t *E = COPY != NULL ? MEMORY_GET(sizeof(*E)) : NULL;
    if (E != NULL) {
        E->S.VERSION = SAVED_VERSION;
        E->S.DEMAND = NAN;
    }
    return E;
}

void ENERGY_RESULT(const SCAN_JOB_t *J) {
    bool HAS_ENERGY, HAS_POWER, HAS_DEMAND;
    double KWH = VALUE_OF(J, WANT_ENERGY, &HAS_ENERGY);
    double KW = VALUE_OF(J, WANT_POWER, &HAS_POWER);
    double DEMAND = VALUE_OF(J, WANT_DEMAND, &HAS_DEMAND);
    if (LOCK == NULL || !J->ANSWERED || (!HAS_ENERGY && !HAS_POWER)) {
        return;
    }
    ENERGY_t *NEW = LIST[J->NUMBER - 1] == NULL ? MAKE() : NULL;
    if (!TAKE()) {
        free(NEW);
        return;
    }
    if (LIST[J->NUMBER - 1] == NULL) {
        LIST[J->NUMBER - 1] = NEW;
        NEW = NULL;
    }
    ENERGY_t *E = LIST[J->NUMBER - 1];
    time_t T = time(NULL);
    bool CLOCK = CLOCK_VALID(T), BACK = false;
    if (E != NULL && CLOCK) {
        SAVED_t *S = &E->S;
        uint32_t DATE = DATE_OF(T);
        E->CHANGED = E->CHANGED || S->DAY.DATE != DATE;
        E->SAVED_S = S->DAY.DATE != DATE ? 0 : E->SAVED_S; // a finished day is saved at once
        PERIOD_LOOK(&S->DAY, &S->DAY_START, S->DAYS, DAYS_KEPT, DATE, S->TOTAL);
        PERIOD_LOOK(&S->MONTH, &S->MONTH_START, S->MONTHS, MONTHS_KEPT, DATE / 100, S->TOTAL);
    }
    if (E != NULL) {
        BACK = isfinite(KWH) && COUNTER_LOOK(E, KWH);
        E->SAVED_S = BACK ? 0 : E->SAVED_S; // saved at once, after a restart nobody could tell the two counts apart
        POWER_LOOK(E, KW, CLOCK ? T : 0);
        DEMAND_LOOK(E, DEMAND, CLOCK ? T : 0);
    }
    xSemaphoreGive(LOCK);
    free(NEW);
    if (BACK) {
        ACTIVITY_LOGF("DEVICE", "SYSTEM", "The energy counter of slave %d has begun again at %.2f kWh", J->NUMBER, KWH);
    }
}

void ENERGY_METER_CHANGED(int NUMBER) {
    if (LOCK == NULL || !TAKE()) {
        return;
    }
    ENERGY_t *E = LIST[NUMBER - 1];
    if (E != NULL) {
        E->S.KNOWN = false;
        E->S.DEMAND = NAN;
        E->S.DEMAND_AT = 0;
        E->ODD = 0;
        E->CHANGED = true;
        E->SAVED_S = 0;
    }
    xSemaphoreGive(LOCK);
}

/* ==================== flash ==================== */
void ENERGY_DELETE(int NUMBER) {
    char KEY[8];
    if (LOCK == NULL || !TAKE()) {
        return;
    }
    ENERGY_t *E = LIST[NUMBER - 1];
    LIST[NUMBER - 1] = NULL;
    xSemaphoreGive(LOCK);
    free(E);
    KEY_OF(NUMBER, KEY);
    DEVICE_TEXT_DELETE(SPACE, KEY);
}

/* ALL: what has changed is saved, also when its time has not come. false: nothing to save. FLASH is taken. */
static bool SAVE_ONE(bool ALL) {
    int N = 0;
    char KEY[8];
    if (!TAKE()) {
        return false;
    }
    for (int i = 0; N == 0 && i < DEVICES_MAX; i++) {
        ENERGY_t *E = LIST[i];
        uint32_t AGE = E != NULL ? NOW_S() - E->SAVED_S : 0;
        bool FIRST = E != NULL && E->SAVED_S == 0;
        bool DUE = E != NULL && ((E->CHANGED && (ALL || FIRST || AGE >= SAVE_EVERY_S)) ||
                                  (E->MAX_NEW && (ALL || AGE >= SAVE_MAX_AFTER_S)));
        if (DUE) {
            N = i + 1;
            *COPY = E->S;
            E->CHANGED = false;
            E->MAX_NEW = false;
            E->SAVED_S = NOW_S() > 0 ? NOW_S() : 1; // also when it fails, the next try is later
        }
    }
    xSemaphoreGive(LOCK);
    if (N == 0) {
        return false;
    }
    KEY_OF(N, KEY);
    DEVICE_DATA_SAVE(SPACE, KEY, COPY, sizeof(*COPY));
    if (LIST[N - 1] == NULL) {
        DEVICE_TEXT_DELETE(SPACE, KEY); // deleted while it was written
    }
    return true;
}

void ENERGY_SAVE_WORK(void) {
    if (FLASH != NULL && xSemaphoreTake(FLASH, 0) == pdTRUE) {
        SAVE_ONE(false);
        xSemaphoreGive(FLASH);
    }
}

/* Before a restart that a user, a setting or an update has asked for. */
static void SAVE_ALL(void) {
    if (FLASH != NULL && xSemaphoreTake(FLASH, pdMS_TO_TICKS(1000)) == pdTRUE) {
        for (int i = 0; i < DEVICES_MAX && SAVE_ONE(true); i++) {
        }
        xSemaphoreGive(FLASH);
    }
}

static void LOAD_KEY(const char *KEY, void *ARG) {
    (void)ARG;
    int N = KEY[0] == 'E' ? atoi(KEY + 1) : 0;
    ENERGY_t *E = N >= 1 && N <= DEVICES_MAX ? MAKE() : NULL;
    if (E == NULL) {
        return;
    }
    if (DEVICE_DATA_LOAD(SPACE, KEY, &E->S, sizeof(E->S)) && E->S.VERSION == SAVED_VERSION) {
        E->SAVED_S = 1;
        LIST[N - 1] = E; // nothing else runs yet
        return;
    }
    ESP_LOGE(TAG, "the count of slave %d is not readable, it starts again", N);
    free(E);
}

esp_err_t ENERGY_START(void) {
    FLASH = xSemaphoreCreateMutex();
    LOCK = FLASH != NULL ? xSemaphoreCreateMutex() : NULL;
    if (LOCK == NULL) {
        if (FLASH != NULL) {
            vSemaphoreDelete(FLASH);
            FLASH = NULL;
        }
        return ESP_ERR_NO_MEM;
    }
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, NULL);
    esp_err_t r = esp_register_shutdown_handler(SAVE_ALL);
    if (r != ESP_OK) {
        ESP_LOGW(TAG, "a restart can lose the count of the last hour: %s", esp_err_to_name(r));
    }
    return ESP_OK;
}

/* ==================== answers ==================== */
bool ENERGY_NOW(int NUMBER, double *TOTAL, double *COUNTER) {
    bool OK = false;
    if (LOCK != NULL && NUMBER >= 1 && NUMBER <= DEVICES_MAX && TAKE()) {
        const ENERGY_t *E = LIST[NUMBER - 1];
        OK = E != NULL && E->S.KNOWN;
        if (OK) {
            *TOTAL = E->S.TOTAL;
            *COUNTER = E->S.COUNTER;
        }
        xSemaphoreGive(LOCK);
    }
    return OK;
}

static double ROUNDED(double V) {
    return round(V * 1000) / 1000;
}

/* NAME: kWh of the period DATE. The present one, or the last finished one. 0 when nothing was counted then. */
static void PERIOD_ADD(cJSON *O, const char *NAME, uint32_t DATE, const PERIOD_t *NOW, double SO_FAR, const PERIOD_t *OLD) {
    double V = NOW->DATE == DATE ? SO_FAR : OLD[0].DATE == DATE ? OLD[0].KWH : 0;
    if (DATE == 0) {
        cJSON_AddNullToObject(O, NAME); // the clock is not set
    } else {
        cJSON_AddNumberToObject(O, NAME, ROUNDED(V));
    }
}

static cJSON *PERIODS_JSON(const PERIOD_t *NOW, double SO_FAR, const PERIOD_t *OLD, size_t COUNT) {
    cJSON *A = cJSON_CreateArray();
    for (size_t i = 0; i <= COUNT; i++) {
        const PERIOD_t *P = i == 0 ? NOW : &OLD[i - 1];
        if (P->DATE != 0) {
            const double ROW[] = {P->DATE, ROUNDED(i == 0 ? SO_FAR : P->KWH), ROUNDED(P->MAX_KW), P->MAX_AT};
            cJSON_AddItemToArray(A, cJSON_CreateDoubleArray(ROW, COUNT_OF(ROW)));
        }
    }
    return A;
}

/* LISTS: with the days and months. */
static cJSON *METER_JSON(int NUMBER, bool LISTS) {
    time_t T = time(NULL);
    bool CLOCK = CLOCK_VALID(T);
    uint32_t TODAY = CLOCK ? DATE_OF(T) : 0, YESTERDAY = CLOCK ? DATE_OF(T - 86400) : 0;
    uint32_t MONTH = TODAY / 100, LAST = MONTH == 0 ? 0 : MONTH % 100 == 1 ? MONTH - 89 : MONTH - 1;
    if (LOCK == NULL || LIST[NUMBER - 1] == NULL || !TAKE()) {
        return NULL;
    }
    const ENERGY_t *E = LIST[NUMBER - 1];
    cJSON *O = E != NULL ? cJSON_CreateObject() : NULL;
    if (O != NULL) {
        const SAVED_t *S = &E->S;
        double DAY_KWH = S->TOTAL - S->DAY_START, MONTH_KWH = S->TOTAL - S->MONTH_START;
        const PERIOD_t *M = S->MONTH.DATE == MONTH ? &S->MONTH : NULL;
        cJSON_AddNumberToObject(O, "TOTAL", ROUNDED(S->TOTAL));
        cJSON_AddNumberToObject(O, "COUNTER", ROUNDED(S->COUNTER));
        PERIOD_ADD(O, "TODAY", TODAY, &S->DAY, DAY_KWH, S->DAYS);
        PERIOD_ADD(O, "YESTERDAY", YESTERDAY, &S->DAY, DAY_KWH, S->DAYS);
        PERIOD_ADD(O, "MONTH", MONTH, &S->MONTH, MONTH_KWH, S->MONTHS);
        PERIOD_ADD(O, "LAST_MONTH", LAST, &S->MONTH, MONTH_KWH, S->MONTHS);
        /* The register of the meter if there is one, else the highest power that was read this month. */
        bool REGISTER = isfinite(S->DEMAND);
        cJSON_AddStringToObject(O, "MAX_FROM", REGISTER ? "METER" : "POWER");
        cJSON_AddNumberToObject(O, "MAX_KW", ROUNDED(REGISTER ? S->DEMAND : M != NULL ? M->MAX_KW : 0));
        cJSON_AddNumberToObject(O, "MAX_AT", REGISTER ? S->DEMAND_AT : M != NULL ? M->MAX_AT : 0);
        if (LISTS) {
            cJSON_AddItemToObject(O, "DAYS", PERIODS_JSON(&S->DAY, DAY_KWH, S->DAYS, DAYS_KEPT));
            cJSON_AddItemToObject(O, "MONTHS", PERIODS_JSON(&S->MONTH, MONTH_KWH, S->MONTHS, MONTHS_KEPT));
        }
    }
    xSemaphoreGive(LOCK);
    return O;
}

cJSON *ENERGY_JSON(int NUMBER) {
    return METER_JSON(NUMBER, false);
}

static esp_err_t ENERGY_GET(httpd_req_t *req) {
    char QUERY[48] = "", ONE[8] = "", NAME[LABEL_LEN + 1];
    REPORT_SET_t R;
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    int ONLY = DCN_API_QUERY(QUERY, "DEVICE", ONE, sizeof(ONE)) ? atoi(ONE) : 0;
    SETTINGS_GET(SET_REPORT, &R);
    cJSON *D = cJSON_CreateObject();
    cJSON_AddNumberToObject(D, "PRICE", R.ENERGY_PRICE / 100.0);
    cJSON_AddStringToObject(D, "CURRENCY", R.CURRENCY);
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (int i = 1; i <= DEVICES_MAX; i++) {
        cJSON *O = (ONLY == 0 || ONLY == i) && DEVICE_NAME_GET(i, NAME) ? METER_JSON(i, ONLY != 0) : NULL;
        if (O != NULL) {
            cJSON_AddNumberToObject(O, "DEVICE", i);
            cJSON_AddStringToObject(O, "NAME", NAME);
            cJSON_AddItemToArray(A, O);
        }
    }
    if (ONLY != 0 && cJSON_GetArraySize(A) == 0) {
        cJSON_Delete(D);
        return DCN_API_REPLY(req, 404, "THIS SLAVE IS NOT AN ENERGY METER OR WAS NEVER READ");
    }
    return DCN_API_DATA(req, D);
}

void ENERGY_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/energy", .PLACE = "ENERGY", .GET = ENERGY_GET, .MODULE = MODULE_ENERGY,
         .ALSO = {MODULE_DEVICES, MODULE_BATCHES, MODULE_REPORT}},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}

/* ==================== templates ==================== */
/* clang-format off */
const char *const ENERGY_METER_TEMPLATES[] = {
TEMPLATE_TEXT({"ID": "SDM630", "NAME": "SDM630 3-phase energy meter", "MAKER": "Eastron", "CATEGORY": "ENERGY_METER",
  "NOTE": "Default 9600 baud, no parity.",
  "POINTS": [
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 6, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "P1", "LABEL": "Active power L1", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P2", "LABEL": "Active power L2", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 14, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P3", "LABEL": "Active power L3", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 52, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 62, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 70, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_IN", "LABEL": "Active energy import", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 72, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 74, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Total active energy", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 342, "TYPE": "F32", "DECIMALS": 2}]}),

TEMPLATE_TEXT({"ID": "SDM120", "NAME": "SDM120 1-phase energy meter", "MAKER": "Eastron", "CATEGORY": "ENERGY_METER",
  "NOTE": "Default 2400 baud, no parity.",
  "POINTS": [
    {"NAME": "V", "LABEL": "Voltage", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "I", "LABEL": "Current", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 6, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "P", "LABEL": "Active power", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "S", "LABEL": "Apparent power", "UNIT": "kVA", "FUNCTION": 4, "ADDRESS": 18, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "Q", "LABEL": "Reactive power", "UNIT": "kvar", "FUNCTION": 4, "ADDRESS": 24, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 30, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 70, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_IN", "LABEL": "Active energy import", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 72, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 74, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Total active energy", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 342, "TYPE": "F32", "DECIMALS": 2}]}),

/* The same addresses for both meters. The list of the MFM383A has no line for V3, V23 and V31. */
#define SELEC_POINTS \
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V12", "LABEL": "Voltage L1-L2", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V23", "LABEL": "Voltage L2-L3", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V31", "LABEL": "Voltage L3-L1", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 18, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 20, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 42, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "S", "LABEL": "Apparent power", "UNIT": "kVA", "FUNCTION": 4, "ADDRESS": 44, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "Q", "LABEL": "Reactive power", "UNIT": "kvar", "FUNCTION": 4, "ADDRESS": 46, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 54, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 56, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "E", "LABEL": "Active energy", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 58, "TYPE": "F32", "DECIMALS": 2}
TEMPLATE_TEXT_WITH_MACROS({"ID": "MFM383A", "NAME": "MFM383A 3-phase multifunction", "MAKER": "Selec", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "Verify against the meter display. If the values are implausible, set WORD_ORDER to ABCD.",
  "POINTS": [SELEC_POINTS]}),
TEMPLATE_TEXT_WITH_MACROS({"ID": "MFM384", "NAME": "MFM384 3-phase multifunction", "MAKER": "Selec", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "Verify against the meter display. If the values are implausible, set WORD_ORDER to ABCD.",
  "POINTS": [SELEC_POINTS,
    {"NAME": "ES", "LABEL": "Apparent energy", "UNIT": "kVAh", "FUNCTION": 4, "ADDRESS": 60, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "EQ", "LABEL": "Reactive energy", "UNIT": "kvarh", "FUNCTION": 4, "ADDRESS": 62, "TYPE": "F32", "DECIMALS": 2}]}),

#define SCHNEIDER_POINTS \
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "ADDRESS": 2999, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "ADDRESS": 3001, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "ADDRESS": 3003, "TYPE": "F32", "DECIMALS": 2}, \
    {"NAME": "V12", "LABEL": "Voltage L1-L2", "UNIT": "V", "ADDRESS": 3019, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V23", "LABEL": "Voltage L2-L3", "UNIT": "V", "ADDRESS": 3021, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V31", "LABEL": "Voltage L3-L1", "UNIT": "V", "ADDRESS": 3023, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "ADDRESS": 3027, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "ADDRESS": 3029, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "ADDRESS": 3031, "TYPE": "F32", "DECIMALS": 1}, \
    {"NAME": "P1", "LABEL": "Active power L1", "UNIT": "kW", "ADDRESS": 3053, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "P2", "LABEL": "Active power L2", "UNIT": "kW", "ADDRESS": 3055, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "P3", "LABEL": "Active power L3", "UNIT": "kW", "ADDRESS": 3057, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "ADDRESS": 3059, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "Q", "LABEL": "Reactive power", "UNIT": "kvar", "ADDRESS": 3067, "TYPE": "F32", "DECIMALS": 3}, \
    {"NAME": "S", "LABEL": "Apparent power", "UNIT": "kVA", "ADDRESS": 3075, "TYPE": "F32", "DECIMALS": 3}
TEMPLATE_TEXT_WITH_MACROS({"ID": "EM6400NG", "NAME": "EM6400NG, PM2100, PM2200 meter", "MAKER": "Schneider Electric", "CATEGORY": "ENERGY_METER",
  "NOTE": "Verify against the meter display. Older EM6400 meters have other registers.",
  "POINTS": [
    {"NAME": "E", "LABEL": "Active energy import", "UNIT": "kWh", "ADDRESS": 2699, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "ADDRESS": 2701, "TYPE": "F32", "DECIMALS": 2},
    SCHNEIDER_POINTS]}),
TEMPLATE_TEXT_WITH_MACROS({"ID": "IEM3000", "NAME": "iEM3000 3-phase energy meter", "MAKER": "Schneider Electric", "CATEGORY": "ENERGY_METER",
  "NOTE": "Only the types with Modbus. Not every type has all values.",
  "POINTS": [SCHNEIDER_POINTS,
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "ADDRESS": 3109, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Active energy import", "UNIT": "kWh", "ADDRESS": 3203, "TYPE": "I64", "SCALE": 0.001, "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "ADDRESS": 3207, "TYPE": "I64", "SCALE": 0.001, "DECIMALS": 2}]}),

TEMPLATE_TEXT({"ID": "PZEM-016", "NAME": "PZEM-014/016 1-phase AC meter", "MAKER": "Peacefair", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "9600 baud, no parity.",
  "POINTS": [
    {"NAME": "V", "LABEL": "Voltage", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "I", "LABEL": "Current", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 1, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P", "LABEL": "Active power", "UNIT": "W", "FUNCTION": 4, "ADDRESS": 3, "TYPE": "U32", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "E", "LABEL": "Active energy", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 5, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 7, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 8, "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "EM368", "NAME": "EM368-C 3-phase energy meter", "MAKER": "Selec", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "Names, slides and addresses as in the first ENERGY_METER.c of EMERTECH.",
  "SLIDES": ["TOTAL ENERGY", "POWER FACTOR", "TOTAL POWER"],
  "POINTS": [
    {"NAME": "ACTIVE_ENG", "LABEL": "Active energy", "UNIT": "kWh", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "APPARRENT_ENG", "LABEL": "Apparent energy", "UNIT": "kVAh", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_ENG", "LABEL": "Reactive energy", "UNIT": "kVARh", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "PHASE_1", "LABEL": "Power factor L1", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 6, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "PHASE_2", "LABEL": "Power factor L2", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "PHASE_3", "LABEL": "Power factor L3", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "AVERAGE", "LABEL": "Average power factor", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ACTIVE_POW", "LABEL": "Active power", "UNIT": "kW", "SLIDE": 3, "FUNCTION": 4, "ADDRESS": 14, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_POW", "LABEL": "Reactive power", "UNIT": "kVAr", "SLIDE": 3, "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "DECIMALS": 2}]}),

TEMPLATE_TEXT({"ID": "EM2M", "NAME": "EM2M 1-phase energy meter", "MAKER": "Selec", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "Names, slides and addresses as in the first ENERGY_METER.c of EMERTECH.",
  "SLIDES": ["DEFAULT", "TOTAL ENERGY", "IMPORT ENERGY", "EXPORT ENERGY", "POWER", "MAX DEMAND"],
  "POINTS": [
    {"NAME": "ACTIVE_ENERGY", "LABEL": "Active energy", "UNIT": "kWh", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "AVG_VOLTAGE", "LABEL": "Average voltage", "UNIT": "V", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 20, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "AVG_CURRENT", "LABEL": "Average current", "UNIT": "A", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 22, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "POWER_FACTOR", "LABEL": "Power factor", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 24, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "FREQUENCY", "LABEL": "Frequency", "UNIT": "Hz", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 26, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_ENERGY", "LABEL": "Reactive energy", "UNIT": "kVARh", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 6, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "APPARENT_ENERGY", "LABEL": "Apparent energy", "UNIT": "kVAh", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ACTIVE_IMPORT", "LABEL": "Active energy import", "UNIT": "kWh", "SLIDE": 3, "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_IMPORT", "LABEL": "Reactive energy import", "UNIT": "kVARh", "SLIDE": 3, "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ACTIVE_EXPORT", "LABEL": "Active energy export", "UNIT": "kWh", "SLIDE": 4, "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_EXPORT", "LABEL": "Reactive energy export", "UNIT": "kVARh", "SLIDE": 4, "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ACTIVE_POWER", "LABEL": "Active power", "UNIT": "kW", "SLIDE": 5, "FUNCTION": 4, "ADDRESS": 14, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_POWER", "LABEL": "Reactive power", "UNIT": "kVAR", "SLIDE": 5, "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "APPARENT_POWER", "LABEL": "Apparent power", "UNIT": "kVA", "SLIDE": 5, "FUNCTION": 4, "ADDRESS": 18, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ACTIVE_DEMAND", "LABEL": "Active power demand", "UNIT": "kW", "SLIDE": 6, "FUNCTION": 4, "ADDRESS": 28, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "REACTIVE_DEMAND", "LABEL": "Reactive power demand", "UNIT": "kVAR", "SLIDE": 6, "FUNCTION": 4, "ADDRESS": 30, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "APPARENT_DEMAND", "LABEL": "Apparent power demand", "UNIT": "kVA", "SLIDE": 6, "FUNCTION": 4, "ADDRESS": 32, "TYPE": "F32", "DECIMALS": 2}]}),

TEMPLATE_TEXT({"ID": "TRINITY", "NAME": "Power Pro 3-phase energy meter", "MAKER": "Trinity", "CATEGORY": "ENERGY_METER",
  "NOTE": "Names, slides and addresses as in the first ENERGY_METER.c of EMERTECH.",
  "SLIDES": ["DEFAULT", "POWER", "VOLTAGE", "CURRENT", "DEMAND ENERGY"],
  "POINTS": [
    {"NAME": "ACTIVE_ENERGY", "LABEL": "Active energy", "UNIT": "kWh", "SLIDE": 1, "ADDRESS": 213, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "AVG_VOLTAGE", "LABEL": "Average voltage", "UNIT": "V", "SLIDE": 1, "ADDRESS": 207, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "AVG_CURRENT", "LABEL": "Average current", "UNIT": "A", "SLIDE": 1, "ADDRESS": 211, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "POWER_FACTOR", "LABEL": "Power factor", "SLIDE": 1, "ADDRESS": 205, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "FREQUENCY", "LABEL": "Frequency", "UNIT": "Hz", "SLIDE": 1, "ADDRESS": 219, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "REACTIVE_ENERGY", "LABEL": "Reactive energy", "UNIT": "kVARh", "SLIDE": 2, "ADDRESS": 215, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "APPARENT_ENERGY", "LABEL": "Apparent energy", "UNIT": "kVAh", "SLIDE": 2, "ADDRESS": 217, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "ACTIVE_POWER", "LABEL": "Active power", "UNIT": "kW", "SLIDE": 2, "ADDRESS": 199, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "REACTIVE_POWER", "LABEL": "Reactive power", "UNIT": "kVAR", "SLIDE": 2, "ADDRESS": 201, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "APPARENT_POWER", "LABEL": "Apparent power", "UNIT": "kVA", "SLIDE": 2, "ADDRESS": 203, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P1", "LABEL": "Voltage L1-N", "UNIT": "V", "SLIDE": 3, "ADDRESS": 227, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P2", "LABEL": "Voltage L2-N", "UNIT": "V", "SLIDE": 3, "ADDRESS": 229, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P3", "LABEL": "Voltage L3-N", "UNIT": "V", "SLIDE": 3, "ADDRESS": 231, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P1-P2", "LABEL": "Voltage L1-L2", "UNIT": "V", "SLIDE": 3, "ADDRESS": 221, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P2-P3", "LABEL": "Voltage L2-L3", "UNIT": "V", "SLIDE": 3, "ADDRESS": 223, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VOLT_P3-P1", "LABEL": "Voltage L3-L1", "UNIT": "V", "SLIDE": 3, "ADDRESS": 225, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "CURR_P1", "LABEL": "Current L1", "UNIT": "A", "SLIDE": 4, "ADDRESS": 233, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "CURR_P2", "LABEL": "Current L2", "UNIT": "A", "SLIDE": 4, "ADDRESS": 235, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "CURR_P3", "LABEL": "Current L3", "UNIT": "A", "SLIDE": 4, "ADDRESS": 237, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "ACTIVE_DEMAND", "LABEL": "Active power demand", "UNIT": "kWh", "SLIDE": 5, "ADDRESS": 239, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "REACTIVE_DEMAND", "LABEL": "Reactive power demand", "UNIT": "kVARh", "SLIDE": 5, "ADDRESS": 241, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2}]}),

/* EM4M: https://api-docs.esphome.io/selec__meter__registers_8h_source. NF29: https://www.aggsoft.com/modbus-data-logging/
 * trinity.htm. LM1340: the interface manual of Rishabh. MT4W: the communication manual of Autonics. */
TEMPLATE_TEXT({"ID": "EM4M", "NAME": "EM4M 3-phase energy meter", "MAKER": "Selec", "CATEGORY": "ENERGY_METER",
  "WORD_ORDER": "CDAB", "NOTE": "List of the ESPHome project, not of Selec. Verify against the display. If the values are implausible, set WORD_ORDER to ABCD.",
  "POINTS": [
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V12", "LABEL": "Voltage L1-L2", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V23", "LABEL": "Voltage L2-L3", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V31", "LABEL": "Voltage L3-L1", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 18, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 20, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "P1", "LABEL": "Active power L1", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 24, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "P2", "LABEL": "Active power L2", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 26, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "P3", "LABEL": "Active power L3", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 28, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 42, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "Q", "LABEL": "Reactive power", "UNIT": "kvar", "FUNCTION": 4, "ADDRESS": 44, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "S", "LABEL": "Apparent power", "UNIT": "kVA", "FUNCTION": 4, "ADDRESS": 46, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 54, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 56, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Active energy", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 58, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "EQ", "LABEL": "Reactive energy", "UNIT": "kvarh", "FUNCTION": 4, "ADDRESS": 60, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "ES", "LABEL": "Apparent energy", "UNIT": "kVAh", "FUNCTION": 4, "ADDRESS": 62, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_IN", "LABEL": "Active energy import", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 88, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 90, "TYPE": "F32", "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "NF29", "NAME": "NF29 3-phase multifunction", "MAKER": "Trinity", "CATEGORY": "ENERGY_METER",
  "MAX_REGISTERS": 16, "NOTE": "9600 baud, no parity. The meter answers at most 16 registers at a time. Verify against the display.",
  "POINTS": [
    {"NAME": "S", "LABEL": "Apparent power", "UNIT": "kVA", "ADDRESS": 2999, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "ADDRESS": 3001, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "Q", "LABEL": "Reactive power", "UNIT": "kvar", "ADDRESS": 3003, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "PF", "LABEL": "Power factor", "ADDRESS": 3005, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "VLL", "LABEL": "Average voltage L-L", "UNIT": "V", "ADDRESS": 3007, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "VLN", "LABEL": "Average voltage L-N", "UNIT": "V", "ADDRESS": 3009, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "I", "LABEL": "Average current", "UNIT": "A", "ADDRESS": 3011, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Active energy", "UNIT": "kWh", "ADDRESS": 3029, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "ES", "LABEL": "Apparent energy", "UNIT": "kVAh", "ADDRESS": 3031, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "EQ", "LABEL": "Reactive energy", "UNIT": "kvarh", "ADDRESS": 3033, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "ADDRESS": 3035, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "V12", "LABEL": "Voltage L1-L2", "UNIT": "V", "ADDRESS": 3037, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "ADDRESS": 3039, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "ADDRESS": 3041, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "PF1", "LABEL": "Power factor L1", "ADDRESS": 3043, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "V23", "LABEL": "Voltage L2-L3", "UNIT": "V", "ADDRESS": 3067, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "ADDRESS": 3069, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "ADDRESS": 3071, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "PF2", "LABEL": "Power factor L2", "ADDRESS": 3073, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "V31", "LABEL": "Voltage L3-L1", "UNIT": "V", "ADDRESS": 3097, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "ADDRESS": 3099, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "ADDRESS": 3101, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "PF3", "LABEL": "Power factor L3", "ADDRESS": 3103, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P1", "LABEL": "Active power L1", "UNIT": "kW", "ADDRESS": 3125, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "P2", "LABEL": "Active power L2", "UNIT": "kW", "ADDRESS": 3127, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "P3", "LABEL": "Active power L3", "UNIT": "kW", "ADDRESS": 3129, "TYPE": "U32", "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "LM1340", "NAME": "Rish LM 1340 3-phase meter", "MAKER": "Rishabh", "CATEGORY": "ENERGY_METER",
  "NOTE": "Default 9600 baud, no parity, address 1. Rish LM 1340 only, other types have other lists.",
  "POINTS": [
    {"NAME": "V1", "LABEL": "Voltage L1-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V2", "LABEL": "Voltage L2-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "V3", "LABEL": "Voltage L3-N", "UNIT": "V", "FUNCTION": 4, "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "I1", "LABEL": "Current L1", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 6, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I2", "LABEL": "Current L2", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 8, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "I3", "LABEL": "Current L3", "UNIT": "A", "FUNCTION": 4, "ADDRESS": 10, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "P1", "LABEL": "Active power L1", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 12, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P2", "LABEL": "Active power L2", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 14, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P3", "LABEL": "Active power L3", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 16, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "P", "LABEL": "Total active power", "UNIT": "kW", "FUNCTION": 4, "ADDRESS": 52, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "PF", "LABEL": "Power factor", "FUNCTION": 4, "ADDRESS": 64, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "F", "LABEL": "Frequency", "UNIT": "Hz", "FUNCTION": 4, "ADDRESS": 70, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "E", "LABEL": "Active energy import", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 72, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 2},
    {"NAME": "E_OUT", "LABEL": "Active energy export", "UNIT": "kWh", "FUNCTION": 4, "ADDRESS": 74, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 2},
    {"NAME": "ES", "LABEL": "Apparent energy", "UNIT": "kVAh", "FUNCTION": 4, "ADDRESS": 80, "TYPE": "F32", "SCALE": 0.001, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "MT4W", "NAME": "MT4W digital panel meter", "MAKER": "Autonics", "CATEGORY": "ENERGY_METER",
  "NOTE": "Voltage or current of one line. Set SCALE 0.1, 0.01 or 0.001 at the values as the display has decimal places.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Measured value", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "I16"},
    {"NAME": "DOT", "LABEL": "Decimal point position", "FUNCTION": 4, "ADDRESS": 1},
    {"NAME": "PEAK_HIGH", "LABEL": "Maximum value", "FUNCTION": 4, "ADDRESS": 2, "TYPE": "I16"},
    {"NAME": "PEAK_LOW", "LABEL": "Minimum value", "FUNCTION": 4, "ADDRESS": 3, "TYPE": "I16"}]}),

NULL};
