/*
 * PUMP_CONTROL.c - see PUMP_CONTROL.h
 *
 * The control task looks at the inputs every 100 ms, decides with PUMP_LOGIC.c and sets the relays. It never waits for
 * the network, the flash or a slave: a second task does that. LOCK protects SHARED, only for copies.
 * After an error of the TCA9555 all motors stay off until the restart, because nobody knows what the relays do.
 *
 * CHANGE 2026-12-29: from the old project. Settings instead of fixed values, the web pages are under /api/v1/water,
 * the log is the activity log, and the relays go off before every restart.
 * REASON: every value can be changed on the web page, with the same login, rights and logs as the other parts.
 *
 * CHANGE 2026-12-31: the state has the present run time of a motor, its sensor, the rest of a web order and its energy
 * meter. The values that are on or off have TYPE BOOL in the template.
 * REASON: asked for, the dashboard shows them. The rules of the motors are not changed.
 *
 * CHANGE 2026-12-31: the selector can be set from the web page: AUTO, MANUAL, REMOTE, OFF, or SELECTOR for the one at
 * the panel. With the selector at the panel on OFF there is no AUTO and no MANUAL, but the web page can switch the
 * motors (REMOTE). A fault at the panel wins, and moving the selector there ends the choice of the page.
 * REASON: asked for.
 */
#include "PUMP_CONTROL.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_system.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "DCN_API.h"
#include "GPIO_CONFIGURATION.h"
#include "HEAP_DEBUG.h"
#include "PUMP_PRIVATE.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "TCA9555_GPIO_EXT.h"

#define ROUND_MS 100
#define WORK_MS 1000
#define SAVE_EVERY_S 600 // run times
#define SPACE "WATER"
#define RUN_KEY "RUN"
#define CHOICE_KEY "MODE"
#define PANEL_ROUNDS 5 // the selector stands still for so long before its place counts as moved
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define FT(LEVEL) ((LEVEL) / 100.0)

typedef struct {
    bool ACTIVE; // a person gave an order on the web page
    bool ON;
    uint64_t UNTIL_MS;
    char USER[sizeof(((AUTH_CONTEXT_t *)0)->USER_ID)];
} REMOTE_t;

typedef struct {
    uint64_t TODAY_MS[PUMP_MAX_MOTORS], TOTAL_MS[PUMP_MAX_MOTORS];
    uint32_t STARTS[PUMP_MAX_MOTORS];
    int32_t DAY; // 20261229. 0: the clock was never right
} RUN_TIME_t;

typedef struct {
    bool VALID;
    int32_t LEVEL;
    float CM;
    uint64_t AT_MS;
} MEASURED_t;

/* The selector from the web page. AT: where the one at the panel stood then. */
typedef struct {
    PUMP_CHOICE_t CHOICE, AT;
    char USER[sizeof(((AUTH_CONTEXT_t *)0)->USER_ID)];
} CHOICE_t;

WATER_SET_t PUMP_SET;
static const char *TAG = "PUMP_CONTROL";
static bool SELECTED, STARTED;
static portMUX_TYPE LOCK = portMUX_INITIALIZER_UNLOCKED;
static struct {
    PUMP_STATUS_t STATUS;
    PUMP_PLAN_t PLAN;
    REMOTE_t REMOTE[PUMP_MAX_MOTORS];
    CHOICE_t CHOICE;
    PUMP_CHOICE_t PANEL; // where the selector at the panel stands, PUMP_BY_PANEL: not known, moving or a fault
    bool CHOICE_SAVE;
    RUN_TIME_t RUN;
    uint64_t ON_AT_MS[PUMP_MAX_MOTORS]; // the last start, for the page
    MEASURED_t LEVEL;
    bool MOTORS_ENABLED, REMOTE_ENABLED; // these and REMOTE_TIME_S work at once, all other settings after a restart
    uint16_t REMOTE_TIME_S;
} SHARED;

/* Only the control task uses it. */
typedef struct {
    PUMP_STATUS_t NOW, OLD;
    PUMP_PLAN_t PLAN;
    bool FIRST;
    bool GATE_FAULT; // the safety chain opened while a motor ran: off until the restart
    char WHO[PUMP_MAX_MOTORS][sizeof(((REMOTE_t *)0)->USER)];
    char CHOSEN_BY[sizeof(((CHOICE_t *)0)->USER)];
    PUMP_CHOICE_t PANEL, PANEL_NEXT, CHOICE;
    uint8_t PANEL_SAME;
    uint64_t LAST_MS;
} CONTROL_t;

bool PUMP_SELECTED(void) {
    static bool LOADED;
    if (!LOADED) {
        DEVICE_SET_t D;
        SETTINGS_GET(SET_DEVICE, &D);
        SETTINGS_GET(SET_WATER, &PUMP_SET);
        SELECTED = strcmp(D.OPERATION, OPERATION_WATER) == 0;
        LOADED = true;
    }
    return SELECTED;
}

void PUMP_LevelUpdate(int32_t LEVEL, float CM, uint64_t AT_MS, bool VALID) {
    portENTER_CRITICAL(&LOCK);
    SHARED.LEVEL.VALID = VALID && LEVEL >= 0 && LEVEL <= PUMP_SET.MAX_LEVEL;
    if (SHARED.LEVEL.VALID) {
        SHARED.LEVEL.LEVEL = LEVEL;
        SHARED.LEVEL.CM = CM;
        SHARED.LEVEL.AT_MS = AT_MS;
    }
    portEXIT_CRITICAL(&LOCK);
}

/* ==================== control task ==================== */
static void IO_ERROR(CONTROL_t *C, bool TCA_LOCKED) {
    PUMP_STATUS_t *P = &C->NOW;
    PUMP_BOARD_GateOff(); // works without the TCA9555
    P->IO_ERROR = true;
    P->OUTPUT_KNOWN = P->INPUT_READY = P->MANUAL = false;
    P->OFF = true;
    memset(P->MOTOR, 0, sizeof(P->MOTOR));
    if (TCA_LOCKED) {
        PUMP_BOARD_AllOff();
    }
    ESP_LOGE(TAG, "TCA9555 error, all motors are off until the restart");
}

static void READ(CONTROL_t *C) {
    if (C->NOW.IO_ERROR) {
        return;
    }
    if (!TCA9555_Lock()) {
        IO_ERROR(C, false);
        return;
    }
    if (!PUMP_BOARD_ReadInputs(&C->NOW) || (!C->FIRST && !PUMP_BOARD_VerifyMotors(C->NOW.MOTOR))) {
        IO_ERROR(C, true);
    }
    TCA9555_Unlock();
}

/* The selector at the panel and the choice of the web page. Whoever moves the selector at the panel has the control
 * again, also when it was moved while the device was off. Turning it to OFF stops all motors at once. Only after it
 * stood there for PANEL_ROUNDS can the web page start them again. */
static void CHOICE_READ(CONTROL_t *C) {
    PUMP_STATUS_t *P = &C->NOW;
    CHOICE_t OLD;
    bool ENDED = false, KNOWN = P->INPUT_READY && !P->IO_ERROR;
    PUMP_CHOICE_t AT = !KNOWN || P->SELECTOR_ERROR ? PUMP_BY_PANEL
                       : P->SELECTOR_MANUAL        ? PUMP_BY_MANUAL
                       : P->SELECTOR_AUTO          ? PUMP_BY_AUTO
                                                   : PUMP_BY_OFF;
    C->PANEL_SAME = AT != C->PANEL_NEXT ? 0 : C->PANEL_SAME < PANEL_ROUNDS ? C->PANEL_SAME + 1 : C->PANEL_SAME;
    C->PANEL_NEXT = AT;
    if (C->PANEL_SAME >= PANEL_ROUNDS) {
        C->PANEL = AT;
    }
    portENTER_CRITICAL(&LOCK);
    const bool STILL = C->PANEL_SAME >= PANEL_ROUNDS;
    SHARED.PANEL = STILL ? AT : PUMP_BY_PANEL;
    OLD = SHARED.CHOICE;
    const bool MOVED = C->PANEL != PUMP_BY_PANEL && C->PANEL != OLD.AT;
    if (OLD.CHOICE != PUMP_BY_PANEL && (!SHARED.REMOTE_ENABLED || MOVED)) {
        SHARED.CHOICE.CHOICE = PUMP_BY_PANEL;
        SHARED.CHOICE_SAVE = ENDED = true;
    }
    PUMP_CHOICE_t CHOICE = SHARED.CHOICE.CHOICE;
    const bool AT_OFF = SHARED.REMOTE_ENABLED && STILL && !ENDED && AT == PUMP_BY_OFF;
    strlcpy(C->CHOSEN_BY, ENDED || CHOICE == C->CHOICE ? "LOCAL" : OLD.USER, sizeof(C->CHOSEN_BY));
    portEXIT_CRITICAL(&LOCK);
    C->CHOICE = CHOICE;
    PUMP_Choose(&PUMP_SET, P, CHOICE, AT_OFF);
    if (ENDED) {
        ACTIVITY_LOGF("WATER", "SYSTEM", "Web choice %s ended: %s", PUMP_CHOICE_TEXT[OLD.CHOICE],
                      MOVED ? "selector at the panel moved" : "REMOTE_ENABLED is off");
    }
}

/* Orders from the web page and the level. A switch that is moved wins over the web page. When the time of an order is
 * over the motor stays off, also with its switch on. */
static void SHARED_READ(CONTROL_t *C, bool MODE_CHANGED, REMOTE_t REMOTE[PUMP_MAX_MOTORS], bool *ENABLED) {
    PUMP_STATUS_t *P = &C->NOW;
    bool EXPIRED[PUMP_MAX_MOTORS] = {0};
    portENTER_CRITICAL(&LOCK);
    uint64_t NOW = PUMP_Now();
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        REMOTE_t *R = &SHARED.REMOTE[i];
        if (C->FIRST || MODE_CHANGED || !P->MANUAL || !SHARED.REMOTE_ENABLED || C->OLD.SWITCH[i] != P->SWITCH[i]) {
            R->ACTIVE = R->ON = false;
        }
        EXPIRED[i] = R->ACTIVE && R->ON && NOW >= R->UNTIL_MS;
        if (EXPIRED[i]) {
            R->ON = false;
        }
        REMOTE[i] = *R;
    }
    const MEASURED_t M = SHARED.LEVEL;
    *ENABLED = SHARED.MOTORS_ENABLED;
    portEXIT_CRITICAL(&LOCK);
    P->LEVEL_VALID = M.VALID && NOW - M.AT_MS <= PUMP_SET.LEVEL_TIMEOUT_S * 1000ULL;
    P->LEVEL = P->LEVEL_VALID ? M.LEVEL : 0;
    P->DISTANCE_CM = P->LEVEL_VALID ? M.CM : NAN;
    P->REMOTE = false;
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        P->REMOTE = P->REMOTE || REMOTE[i].ACTIVE;
        strlcpy(C->WHO[i], REMOTE[i].ACTIVE ? REMOTE[i].USER : P->MANUAL ? "LOCAL" : "AUTO", sizeof(C->WHO[i]));
        if (EXPIRED[i]) {
            ACTIVITY_LOGF("WATER", REMOTE[i].USER, "Motor %d: time of the web order is over, it stays off", i + 1);
        }
    }
}

static void REMOTE_CLEAR(CONTROL_t *C) {
    portENTER_CRITICAL(&LOCK);
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        SHARED.REMOTE[i].ACTIVE = SHARED.REMOTE[i].ON = false;
    }
    portEXIT_CRITICAL(&LOCK);
    C->NOW.REMOTE = false;
}

static void WRITE(CONTROL_t *C, const bool NEXT[PUMP_MAX_MOTORS], bool SAFE) {
    static const bool ALL_OFF[PUMP_MAX_MOTORS] = {0};
    PUMP_STATUS_t *P = &C->NOW;
    bool ANY = NEXT[0] || NEXT[1] || NEXT[2];
    if (!ANY || !SAFE) {
        PUMP_BOARD_GateOff();
    }
    if (P->IO_ERROR) {
        return;
    }
    if (!TCA9555_Lock()) {
        IO_ERROR(C, false);
        return;
    }
    if (!PUMP_BOARD_WriteOutputs(P, NEXT, C->FIRST)) {
        IO_ERROR(C, true);
    } else if (ANY && !PUMP_BOARD_GateKick()) {
        C->GATE_FAULT = P->INTERLOCK_ERROR = true;
        if (!PUMP_BOARD_WriteOutputs(P, ALL_OFF, false)) {
            IO_ERROR(C, true);
        }
    }
    TCA9555_Unlock();
}

/* One line for each change, for the activity log. */
static void LOG_CHANGES(const CONTROL_t *C) {
    const PUMP_STATUS_t *P = &C->NOW, *O = &C->OLD;
    const WATER_SET_t *S = &PUMP_SET;
    PUMP_ERROR_t E = PUMP_Error(S, P);
    if (C->FIRST) {
        ACTIVITY_LOGF("WATER", "SYSTEM", "Started: %d sensors, %d motors, %s", S->SENSOR_COUNT, S->MOTOR_COUNT,
                      PUMP_ErrorText(E));
        return;
    }
    if (PUMP_ModeText(S, P) != PUMP_ModeText(S, O)) {
        ACTIVITY_LOGF("WATER", P->CHOICE != O->CHOICE ? C->CHOSEN_BY : "LOCAL", "Mode %s, before %s", PUMP_ModeText(S, P), PUMP_ModeText(S, O));
    }
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        if (P->SENSOR[i] != O->SENSOR[i]) {
            ACTIVITY_LOGF("WATER", "LOCAL", "Sensor %d %s", i + 1, P->SENSOR[i] ? "wet" : "dry");
        }
    }
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        if (P->SWITCH[i] != O->SWITCH[i]) {
            ACTIVITY_LOGF("WATER", "LOCAL", "Switch of motor %d %s", i + 1, P->SWITCH[i] ? "on" : "off");
        }
        if (P->MOTOR[i] != O->MOTOR[i]) {
            ACTIVITY_LOGF(P->MOTOR[i] ? "MOTOR_START" : "MOTOR_STOP", C->WHO[i], "Motor %d %s%s", i + 1,
                          P->MOTOR[i] ? "on" : "off", P->OUTPUT_KNOWN ? "" : ", relay not known");
        }
    }
    if (E != PUMP_Error(S, O) || PUMP_Alarm(S, P) != PUMP_Alarm(S, O)) {
        ACTIVITY_LOGF("WATER", "SYSTEM", "State %s, alarm %s", PUMP_ErrorText(E), PUMP_Alarm(S, P) ? "on" : "off");
    }
}

static void PUBLISH(CONTROL_t *C) {
    PUMP_STATUS_t *P = &C->NOW;
    uint64_t NOW = PUMP_Now();
    if (P->IO_ERROR || P->INTERLOCK_ERROR || P->OFF) {
        REMOTE_CLEAR(C);
    }
    portENTER_CRITICAL(&LOCK);
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        if (C->OLD.MOTOR[i]) { // it ran since the last round
            SHARED.RUN.TODAY_MS[i] += NOW - C->LAST_MS;
            SHARED.RUN.TOTAL_MS[i] += NOW - C->LAST_MS;
        }
        if (P->MOTOR[i] && !C->OLD.MOTOR[i]) {
            SHARED.RUN.STARTS[i]++;
            SHARED.ON_AT_MS[i] = NOW;
        }
    }
    SHARED.STATUS = *P;
    SHARED.PLAN = C->PLAN;
    portEXIT_CRITICAL(&LOCK);
    C->LAST_MS = NOW;
    LOG_CHANGES(C);
    C->OLD = *P;
    C->FIRST = false;
}

static void ONE_ROUND(CONTROL_t *C) {
    PUMP_STATUS_t *P = &C->NOW;
    REMOTE_t REMOTE[PUMP_MAX_MOTORS];
    bool ENABLED, NEXT[PUMP_MAX_MOTORS];
    READ(C);
    CHOICE_READ(C);
    bool MODE_CHANGED = C->OLD.MANUAL != P->MANUAL || C->OLD.OFF != P->OFF ||
                        (C->OLD.CHOICE == PUMP_BY_REMOTE) != (P->CHOICE == PUMP_BY_REMOTE);
    SHARED_READ(C, MODE_CHANGED, REMOTE, &ENABLED);
    PUMP_CheckLevel(&PUMP_SET, P);
    P->INTERLOCK_ERROR = C->GATE_FAULT || !PUMP_BOARD_SafetyOK();
    bool SAFE = ENABLED && PUMP_Allowed(&PUMP_SET, P);
    if (!SAFE || C->FIRST || MODE_CHANGED) {
        memset(C->PLAN.DEMAND, 0, sizeof(C->PLAN.DEMAND));
        memset(C->PLAN.ARMED, 0, sizeof(C->PLAN.ARMED));
        REMOTE_CLEAR(C);
    } else if (P->MANUAL) {
        PUMP_ManualControl(&PUMP_SET, P, &C->PLAN);
        for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
            bool SWITCH = P->CHOICE != PUMP_BY_REMOTE && C->PLAN.DEMAND[i];
            C->PLAN.DEMAND[i] = REMOTE[i].ACTIVE ? REMOTE[i].ON : SWITCH;
        }
    } else {
        PUMP_AutoControl(&PUMP_SET, P, C->PLAN.DEMAND);
    }
    PUMP_NextMotors(&PUMP_SET, P, &C->PLAN, PUMP_Now(), NEXT);
    WRITE(C, NEXT, SAFE);
    PUBLISH(C);
}

static void CONTROL_TASK(void *ARG) {
    (void)ARG;
    static CONTROL_t C;
    TickType_t WAKE = xTaskGetTickCount();
    C.FIRST = C.NOW.OFF = C.OLD.OFF = true;
    C.LAST_MS = PUMP_Now();
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        C.PLAN.LAST_STOP[i] = C.LAST_MS; // nobody knows whether it ran just before the start
    }
    for (;;) {
        ONE_ROUND(&C);
        vTaskDelayUntil(&WAKE, pdMS_TO_TICKS(ROUND_MS));
    }
}

/* ==================== work task: level of a device, days, run times ==================== */
static void DEVICE_LEVEL(DEVICE_COPY_t *D) {
    if (D == NULL || !DEVICES_COPY(PUMP_SET.LEVEL_DEVICE, D)) {
        PUMP_LevelUpdate(0, NAN, 0, false);
        return;
    }
    for (int i = 0; i < D->COUNT; i++) {
        const VALUE_t *V = &D->VALUES[i];
        if (strcasecmp(D->POINTS[i].NAME, PUMP_SET.LEVEL_POINT) == 0) {
            bool GOOD = V->STATE == VALUE_GOOD && V->VALUE >= 0 && V->VALUE <= FT(PUMP_SET.MAX_LEVEL);
            PUMP_LevelUpdate(GOOD ? lround(V->VALUE * 100) : 0, NAN, V->AT_S * 1000ULL, GOOD);
            return;
        }
    }
    PUMP_LevelUpdate(0, NAN, 0, false);
}

static int32_t TODAY(void) {
    time_t T = time(NULL);
    struct tm D;
    if (!CLOCK_VALID(T) || localtime_r(&T, &D) == NULL) {
        return 0;
    }
    return (D.tm_year + 1900) * 10000 + (D.tm_mon + 1) * 100 + D.tm_mday;
}

/* The run times of a day start with 0. The day before is one line in the activity log. */
static bool NEW_DAY(void) {
    int32_t DAY = TODAY();
    RUN_TIME_t OLD;
    if (DAY == 0) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    OLD = SHARED.RUN;
    if (OLD.DAY != DAY) {
        SHARED.RUN.DAY = DAY;
        if (OLD.DAY != 0) {
            memset(SHARED.RUN.TODAY_MS, 0, sizeof(SHARED.RUN.TODAY_MS));
        }
    }
    portEXIT_CRITICAL(&LOCK);
    if (OLD.DAY != 0 && OLD.DAY != DAY) {
        ACTIVITY_LOGF("WATER", "SYSTEM", "Run time on %ld: motor 1 %lu min, 2 %lu min, 3 %lu min", (long)OLD.DAY,
                      (unsigned long)(OLD.TODAY_MS[0] / 60000), (unsigned long)(OLD.TODAY_MS[1] / 60000),
                      (unsigned long)(OLD.TODAY_MS[2] / 60000));
    }
    return OLD.DAY != DAY;
}

/* Day, then for each motor the seconds of today, all seconds and the number of starts. */
static void RUN_SAVE(const RUN_TIME_t *R) {
    char TEXT[200];
    int N = snprintf(TEXT, sizeof(TEXT), "[%ld", (long)R->DAY);
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        N += snprintf(TEXT + N, sizeof(TEXT) - N, ",%llu,%llu,%lu", R->TODAY_MS[i] / 1000, R->TOTAL_MS[i] / 1000,
                      (unsigned long)R->STARTS[i]);
    }
    strlcat(TEXT, "]", sizeof(TEXT));
    esp_err_t r = DEVICE_TEXT_SAVE(SPACE, RUN_KEY, TEXT);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "run times not saved: %s", DEVICE_TEXT_WHY(r));
    }
}

static void RUN_LOAD(void) {
    char *TEXT = DEVICE_TEXT_LOAD(SPACE, RUN_KEY);
    cJSON *A = TEXT != NULL ? cJSON_Parse(TEXT) : NULL;
    double V[1 + 3 * PUMP_MAX_MOTORS];
    bool OK = cJSON_GetArraySize(A) == 1 + 3 * PUMP_MAX_MOTORS;
    for (int i = 0; OK && i < 1 + 3 * PUMP_MAX_MOTORS; i++) {
        const cJSON *N = cJSON_GetArrayItem(A, i);
        OK = cJSON_IsNumber(N) && N->valuedouble >= 0 && N->valuedouble < 1e12;
        V[i] = OK ? N->valuedouble : 0;
    }
    if (OK) {
        SHARED.RUN.DAY = V[0];
        for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
            SHARED.RUN.TODAY_MS[i] = V[1 + i * 3] * 1000;
            SHARED.RUN.TOTAL_MS[i] = V[2 + i * 3] * 1000;
            SHARED.RUN.STARTS[i] = V[3 + i * 3];
        }
    }
    cJSON_Delete(A);
    free(TEXT);
}

/* The choice of the web page is kept over a restart. In REMOTE the motors are off then, orders are not kept. */
static void CHOICE_SAVE(void) {
    char TEXT[24];
    portENTER_CRITICAL(&LOCK);
    const CHOICE_t C = SHARED.CHOICE;
    bool SAVE = SHARED.CHOICE_SAVE;
    SHARED.CHOICE_SAVE = false;
    portEXIT_CRITICAL(&LOCK);
    if (!SAVE) {
        return;
    }
    snprintf(TEXT, sizeof(TEXT), "%s %s", PUMP_CHOICE_TEXT[C.CHOICE], PUMP_CHOICE_TEXT[C.AT]);
    esp_err_t r = DEVICE_TEXT_SAVE(SPACE, CHOICE_KEY, TEXT);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "choice of the web page not saved: %s", DEVICE_TEXT_WHY(r));
    }
}

/* The number of a choice, PUMP_CHOICES: no such text. */
static PUMP_CHOICE_t CHOICE_FROM(const char *TEXT) {
    PUMP_CHOICE_t C = PUMP_BY_PANEL;
    while (C < PUMP_CHOICES && strcmp(PUMP_CHOICE_TEXT[C], TEXT) != 0) {
        C++;
    }
    return C;
}

static void CHOICE_LOAD(void) {
    char *TEXT = DEVICE_TEXT_LOAD(SPACE, CHOICE_KEY);
    char *AT = TEXT != NULL ? strchr(TEXT, ' ') : NULL;
    if (AT != NULL) {
        *AT++ = '\0';
        PUMP_CHOICE_t C = CHOICE_FROM(TEXT), PANEL = CHOICE_FROM(AT);
        if (C < PUMP_CHOICES && PANEL != PUMP_BY_PANEL && PANEL < PUMP_CHOICES) {
            SHARED.CHOICE.CHOICE = C;
            SHARED.CHOICE.AT = PANEL;
            strlcpy(SHARED.CHOICE.USER, "SYSTEM", sizeof(SHARED.CHOICE.USER));
        }
    }
    free(TEXT);
}

static void SETTINGS_READ(void) {
    WATER_SET_t S;
    SETTINGS_GET(SET_WATER, &S);
    portENTER_CRITICAL(&LOCK);
    SHARED.MOTORS_ENABLED = S.MOTORS_ENABLED;
    SHARED.REMOTE_ENABLED = S.REMOTE_ENABLED;
    SHARED.REMOTE_TIME_S = S.REMOTE_TIME_S;
    portEXIT_CRITICAL(&LOCK);
}

static void WORK_TASK(void *ARG) {
    DEVICE_COPY_t *D = ARG;
    uint64_t SAVED_MS = PUMP_Now();
    uint8_t WAS_ON = 0;
    for (;;) {
        RUN_TIME_t R;
        uint8_t ON = 0;
        SETTINGS_READ();
        CHOICE_SAVE();
        if (PUMP_SET.LEVEL_FROM == LEVEL_FROM_DEVICE) {
            DEVICE_LEVEL(D);
        }
        bool SAVE = NEW_DAY();
        portENTER_CRITICAL(&LOCK);
        R = SHARED.RUN;
        for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
            ON |= SHARED.STATUS.MOTOR[i] << i;
        }
        portEXIT_CRITICAL(&LOCK);
        if (SAVE || (WAS_ON & ~ON) != 0 || (ON != 0 && PUMP_Now() - SAVED_MS >= SAVE_EVERY_S * 1000ULL)) {
            RUN_SAVE(&R);
            SAVED_MS = PUMP_Now();
        }
        WAS_ON = ON;
        vTaskDelay(pdMS_TO_TICKS(WORK_MS));
    }
}

/* ==================== start ==================== */
/* Before a restart. The relays would keep their state until the TCA9555 is set up again. */
static void SHUTDOWN(void) {
    PUMP_BOARD_Inhibit();
    portENTER_CRITICAL(&LOCK);
    SHARED.MOTORS_ENABLED = false;
    portEXIT_CRITICAL(&LOCK);
    if (TCA9555_Lock()) {
        PUMP_BOARD_AllOff();
        TCA9555_Unlock();
    }
}

static void LEVEL_START(void) {
    if (PUMP_SET.LEVEL_FROM != LEVEL_FROM_ULTRASONIC || PUMP_SET.TRIG_PIN < 0 || PUMP_SET.ECHO_PIN < 0) {
        return;
    }
    if (!PINS_OK(PINS_WATER) || PUMP_ULTRASONIC_Start() != ESP_OK) {
        ACTIVITY_LOG("ERROR", "SYSTEM", "Ultrasonic sensor not started");
    }
}

esp_err_t PUMP_START(void) {
    if (!PUMP_SELECTED() || STARTED) {
        return ESP_OK;
    }
    const int8_t PINS[] = {PUMP_SET.TRIG_PIN, PUMP_SET.ECHO_PIN, PUMP_SET.GATE_PIN, PUMP_SET.HEARTBEAT_PIN,
                           PUMP_SET.SAFETY_PIN};
    DEVICE_COPY_t *D = PUMP_SET.LEVEL_FROM == LEVEL_FROM_DEVICE ? MEMORY_GET(sizeof(*D)) : NULL;
    if (PINS_TAKE(PINS_WATER, PINS, sizeof(PINS)) == ESP_OK) {
        PUMP_BOARD_InitSafe();
    }
    SHARED.STATUS.OFF = true;
    SHARED.STATUS.DISTANCE_CM = NAN;
    RUN_LOAD();
    CHOICE_LOAD();
    SETTINGS_READ();
    esp_err_t r = esp_register_shutdown_handler(SHUTDOWN);
    if (r != ESP_OK && r != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "relays do not go off before a restart: %s", esp_err_to_name(r));
    }
    if (xTaskCreate(CONTROL_TASK, "PUMP_CONTROL", 5120, NULL, 5, NULL) != pdPASS) {
        free(D);
        return ESP_ERR_NO_MEM;
    }
    STARTED = true;
    if (xTaskCreate(WORK_TASK, "PUMP_WORK", 5120, D, tskIDLE_PRIORITY + 1, NULL) != pdPASS) {
        free(D);
        ACTIVITY_LOG("ERROR", "SYSTEM", "Water controller runs without run times and level of a device");
    }
    LEVEL_START();
    ESP_LOGI(TAG, "started, motors %s, safety chain %s", SHARED.MOTORS_ENABLED ? "enabled" : "locked",
             PUMP_BOARD_Connected() ? "connected" : "not connected");
    return ESP_OK;
}

/* ==================== for other parts ==================== */
static bool STATUS_COPY(PUMP_STATUS_t *P, RUN_TIME_t *R) {
    portENTER_CRITICAL(&LOCK);
    *P = SHARED.STATUS;
    if (R != NULL) {
        *R = SHARED.RUN;
    }
    portEXIT_CRITICAL(&LOCK);
    return STARTED;
}

static const char *STATE_TEXT(const PUMP_STATUS_t *P) {
    PUMP_ERROR_t E = PUMP_Error(&PUMP_SET, P);
    return E == PUMP_LOW_LEVEL && P->MANUAL && P->CHOICE != PUMP_BY_REMOTE ? "MANUAL LOW WARNING" : PUMP_ErrorText(E);
}

bool PUMP_WRONG(char *TEXT, size_t SIZE) {
    PUMP_STATUS_t P;
    if (!STATUS_COPY(&P, NULL) || !PUMP_Alarm(&PUMP_SET, &P)) {
        return false;
    }
    if (P.LEVEL_VALID) {
        snprintf(TEXT, SIZE, "Water controller: %s, level %.2f ft", STATE_TEXT(&P), FT(P.LEVEL));
    } else {
        snprintf(TEXT, SIZE, "Water controller: %s", STATE_TEXT(&P));
    }
    return true;
}

void PUMP_DISPLAY_TEXT(int LINE, char *OUT, size_t SIZE) {
    PUMP_STATUS_t P;
    if (!STATUS_COPY(&P, NULL)) {
        strlcpy(OUT, LINE == 0 ? "NO WATER CONTROLLER" : "", SIZE);
        return;
    }
    const int COUNT = LINE == 1 ? PUMP_SET.SENSOR_COUNT : PUMP_SET.MOTOR_COUNT;
    const char *MODE = PUMP_ModeText(&PUMP_SET, &P);
    size_t N = 0;
    OUT[0] = '\0';
    if (LINE == 0 && P.LEVEL_VALID) {
        snprintf(OUT, SIZE, "%s  %5.2f ft", MODE, FT(P.LEVEL));
    } else if (LINE == 0) {
        snprintf(OUT, SIZE, "%s  LEVEL:---", MODE);
    } else if (LINE == 3) {
        bool LOCKED = !SHARED.MOTORS_ENABLED && !P.IO_ERROR && !P.SELECTOR_ERROR;
        strlcpy(OUT, LOCKED ? "MOTORS LOCKED" : STATE_TEXT(&P), SIZE);
    } else if (LINE == 2 && !P.OUTPUT_KNOWN) {
        strlcpy(OUT, "OUTPUT UNKNOWN", SIZE);
    } else {
        for (int i = 0; i < COUNT && N < SIZE; i++) {
            N += snprintf(OUT + N, SIZE - N, "%s%c%d:%d", i > 0 ? " " : "", LINE == 1 ? 'S' : 'R', i + 1,
                          LINE == 1 ? P.SENSOR[i] : P.MOTOR[i]);
        }
    }
}

/* The template WATER in this file has the same addresses. 0xFFFF: no value. */
#define REGISTERS 24
const char *PUMP_REGISTERS_READ(uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES) {
    PUMP_STATUS_t P;
    RUN_TIME_t R;
    uint16_t V[REGISTERS] = {0};
    if (!STATUS_COPY(&P, &R)) {
        return "THE WATER CONTROLLER IS NOT CHOSEN OR WAITS FOR THE RESTART";
    }
    if (ADDRESS + COUNT > REGISTERS) {
        return "ILLEGAL DATA ADDRESS";
    }
    V[0] = P.LEVEL_VALID ? P.LEVEL : 0xFFFF;
    V[1] = P.SELECTOR_ERROR || P.IO_ERROR ? 3 : P.OFF || !P.INPUT_READY ? 0 : P.CHOICE == PUMP_BY_REMOTE ? 4 : P.MANUAL ? 1 : 2;
    for (int i = 0; i < PUMP_MAX_SENSORS; i++) {
        V[2 + i] = P.SENSOR[i];
    }
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        uint32_t TOTAL = R.TOTAL_MS[i] / 60000;
        V[6 + i] = P.MOTOR[i];
        V[11 + i] = R.TODAY_MS[i] / 60000;
        V[14 + 2 * i] = TOTAL >> 16;
        V[15 + 2 * i] = TOTAL & 0xFFFF;
        V[21 + i] = R.STARTS[i]; // starts again with 0 after 65535
    }
    V[9] = PUMP_Alarm(&PUMP_SET, &P);
    V[10] = PUMP_Error(&PUMP_SET, &P);
    V[20] = isfinite(P.DISTANCE_CM) ? lroundf(P.DISTANCE_CM * 10) : 0xFFFF;
    memcpy(VALUES, V + ADDRESS, COUNT * sizeof(V[0]));
    return NULL;
}

/* clang-format off */
const char *const WATER_TEMPLATES[] = {
TEMPLATE_TEXT({"ID": "WATER", "NAME": "Water level and pump control", "MAKER": "EMERTECH", "CATEGORY": "WATER_CONTROLLER",
  "MAX_REGISTERS": 24, "NOTE": "Port BOARD. Fault code 0: no fault. Other codes: docs/WATER.md.",
  "POINTS": [
    {"NAME": "LEVEL", "LABEL": "Water level", "UNIT": "ft", "ADDRESS": 0, "SCALE": 0.01, "DECIMALS": 2, "RAW_MAX": 3000},
    {"NAME": "MODE", "LABEL": "0 off 1 man 2 auto 3 flt 4 rem", "ADDRESS": 1},
    {"NAME": "S1", "LABEL": "Sensor 1", "ADDRESS": 2, "TYPE": "BOOL"}, {"NAME": "S2", "LABEL": "Sensor 2", "ADDRESS": 3, "TYPE": "BOOL"},
    {"NAME": "S3", "LABEL": "Sensor 3", "ADDRESS": 4, "TYPE": "BOOL"}, {"NAME": "S4", "LABEL": "Sensor 4", "ADDRESS": 5, "TYPE": "BOOL"},
    {"NAME": "M1", "LABEL": "Motor 1", "ADDRESS": 6, "TYPE": "BOOL"}, {"NAME": "M2", "LABEL": "Motor 2", "ADDRESS": 7, "TYPE": "BOOL"},
    {"NAME": "M3", "LABEL": "Motor 3", "ADDRESS": 8, "TYPE": "BOOL"},
    {"NAME": "ALARM", "LABEL": "Alarm", "ADDRESS": 9, "TYPE": "BOOL"}, {"NAME": "ERROR", "LABEL": "Fault code", "ADDRESS": 10},
    {"NAME": "M1_TODAY", "LABEL": "Motor 1 run time today", "UNIT": "min", "ADDRESS": 11},
    {"NAME": "M2_TODAY", "LABEL": "Motor 2 run time today", "UNIT": "min", "ADDRESS": 12},
    {"NAME": "M3_TODAY", "LABEL": "Motor 3 run time today", "UNIT": "min", "ADDRESS": 13},
    {"NAME": "M1_TOTAL", "LABEL": "Motor 1 total run time", "UNIT": "min", "ADDRESS": 14, "TYPE": "U32"},
    {"NAME": "M2_TOTAL", "LABEL": "Motor 2 total run time", "UNIT": "min", "ADDRESS": 16, "TYPE": "U32"},
    {"NAME": "M3_TOTAL", "LABEL": "Motor 3 total run time", "UNIT": "min", "ADDRESS": 18, "TYPE": "U32"},
    {"NAME": "DISTANCE", "LABEL": "Ultrasonic distance", "UNIT": "cm", "ADDRESS": 20, "SCALE": 0.1, "DECIMALS": 1, "RAW_MAX": 6000},
    {"NAME": "M1_STARTS", "LABEL": "Motor 1 start count", "ADDRESS": 21},
    {"NAME": "M2_STARTS", "LABEL": "Motor 2 start count", "ADDRESS": 22},
    {"NAME": "M3_STARTS", "LABEL": "Motor 3 start count", "ADDRESS": 23}]}),
NULL};
/* clang-format on */

/* ==================== web ==================== */
/* Seconds until a motor that shall run may start. */
static unsigned WAIT_S(const PUMP_PLAN_t *L, const PUMP_STATUS_t *P, int i, uint64_t NOW) {
    uint64_t FREE = L->LAST_STOP[i] + PUMP_SET.MIN_OFF_S * 1000ULL;
    uint64_t GAP = L->LAST_START != 0 ? L->LAST_START + PUMP_SET.START_GAP_S * 1000ULL : 0;
    FREE = GAP > FREE ? GAP : FREE;
    return L->DEMAND[i] && !P->MOTOR[i] && FREE > NOW ? (FREE - NOW + 999) / 1000 : 0;
}

static void MOTORS_JSON(cJSON *O, const PUMP_STATUS_t *P, const PUMP_PLAN_t *L, const RUN_TIME_t *R,
                        const REMOTE_t REMOTE[PUMP_MAX_MOTORS], const uint64_t ON_AT_MS[PUMP_MAX_MOTORS]) {
    cJSON *A = cJSON_AddArrayToObject(O, "MOTORS");
    uint64_t NOW = PUMP_Now();
    WATER_SET_t S; // the meters of the motors work without a restart
    SETTINGS_GET(SET_WATER, &S);
    cJSON_AddNumberToObject(O, "REMOTE_TIME_S", S.REMOTE_TIME_S);
    for (int i = 0; i < PUMP_SET.MOTOR_COUNT; i++) {
        cJSON *M = cJSON_CreateObject();
        cJSON_AddNumberToObject(M, "NUMBER", i + 1);
        cJSON_AddBoolToObject(M, "ON", P->MOTOR[i]);
        cJSON_AddBoolToObject(M, "SWITCH", P->SWITCH[i]);
        cJSON_AddBoolToObject(M, "REMOTE", REMOTE[i].ACTIVE);
        cJSON_AddNumberToObject(M, "REMOTE_LEFT_S",
                                REMOTE[i].ACTIVE && REMOTE[i].ON && REMOTE[i].UNTIL_MS > NOW ? (REMOTE[i].UNTIL_MS - NOW + 999) / 1000 : 0);
        cJSON_AddBoolToObject(M, "DEMAND", L->DEMAND[i]);
        cJSON_AddNumberToObject(M, "WAIT_S", WAIT_S(L, P, i, NOW));
        cJSON_AddNumberToObject(M, "ON_SENSOR", PUMP_SET.ON_SENSORS[i]);
        cJSON_AddNumberToObject(M, "ON_LEVEL", FT(PUMP_SET.SENSOR_LEVELS[PUMP_SET.ON_SENSORS[i] - 1]));
        cJSON_AddNumberToObject(M, "OFF_LEVEL", FT(PUMP_SET.OFF_LEVELS[i]));
        cJSON_AddNumberToObject(M, "RUN_S", P->MOTOR[i] && NOW > ON_AT_MS[i] ? (NOW - ON_AT_MS[i]) / 1000 : 0);
        cJSON_AddNumberToObject(M, "TODAY_S", R->TODAY_MS[i] / 1000);
        cJSON_AddNumberToObject(M, "TOTAL_S", R->TOTAL_MS[i] / 1000);
        cJSON_AddNumberToObject(M, "STARTS", R->STARTS[i]);
        cJSON_AddNumberToObject(M, "METER", S.MOTOR_METERS[i]); // number of its energy meter, 0: none
        cJSON_AddItemToArray(A, M);
    }
}

static void LEVEL_JSON(cJSON *O, const PUMP_STATUS_t *P) {
    cJSON *A = cJSON_AddArrayToObject(O, "SENSORS");
    for (int i = 0; i < PUMP_SET.SENSOR_COUNT; i++) {
        cJSON *S = cJSON_CreateObject();
        cJSON_AddNumberToObject(S, "NUMBER", i + 1);
        cJSON_AddNumberToObject(S, "LEVEL", FT(PUMP_SET.SENSOR_LEVELS[i]));
        cJSON_AddBoolToObject(S, "WET", P->SENSOR[i]);
        cJSON_AddItemToArray(A, S);
    }
    if (P->LEVEL_VALID) {
        cJSON_AddNumberToObject(O, "LEVEL", FT(P->LEVEL));
    } else {
        cJSON_AddNullToObject(O, "LEVEL");
    }
    if (isfinite(P->DISTANCE_CM)) {
        cJSON_AddNumberToObject(O, "DISTANCE_CM", round(P->DISTANCE_CM * 10.0) / 10);
    } else {
        cJSON_AddNullToObject(O, "DISTANCE_CM");
    }
    cJSON_AddNumberToObject(O, "HIGH_LEVEL", FT(PUMP_SET.HIGH_LEVEL));
    cJSON_AddNumberToObject(O, "CRITICAL_LEVEL", FT(PUMP_SET.CRITICAL_LEVEL));
    cJSON_AddNumberToObject(O, "MAX_LEVEL", FT(PUMP_SET.MAX_LEVEL));
}

cJSON *PUMP_STATE(void) {
    static const char *const SOURCES[] = {"FLOAT_ONLY", "ULTRASONIC_ONLY", "COMBINED"};
    PUMP_STATUS_t P;
    PUMP_PLAN_t L;
    RUN_TIME_t R;
    REMOTE_t REMOTE[PUMP_MAX_MOTORS];
    uint64_t ON_AT_MS[PUMP_MAX_MOTORS];
    bool ENABLED, REMOTE_ENABLED;
    PUMP_CHOICE_t CHOICE, PANEL;
    cJSON *O = cJSON_CreateObject();
    cJSON_AddBoolToObject(O, "RUNNING", STARTED);
    if (!STARTED) {
        return O;
    }
    portENTER_CRITICAL(&LOCK);
    P = SHARED.STATUS;
    L = SHARED.PLAN;
    R = SHARED.RUN;
    memcpy(REMOTE, SHARED.REMOTE, sizeof(REMOTE));
    memcpy(ON_AT_MS, SHARED.ON_AT_MS, sizeof(ON_AT_MS));
    ENABLED = SHARED.MOTORS_ENABLED;
    REMOTE_ENABLED = SHARED.REMOTE_ENABLED;
    CHOICE = SHARED.CHOICE.CHOICE;
    PANEL = SHARED.PANEL;
    portEXIT_CRITICAL(&LOCK);
    bool CONNECTED = PUMP_BOARD_Connected();
    cJSON_AddStringToObject(O, "MODE", PUMP_ModeText(&PUMP_SET, &P));
    cJSON_AddStringToObject(O, "CHOICE", PUMP_CHOICE_TEXT[CHOICE]); // of the web page. SELECTOR: the panel counts
    cJSON_AddStringToObject(O, "PANEL", PANEL == PUMP_BY_PANEL ? "UNKNOWN" : PUMP_CHOICE_TEXT[PANEL]);
    cJSON_AddStringToObject(O, "STATUS", STATE_TEXT(&P));
    cJSON_AddNumberToObject(O, "ERROR", PUMP_Error(&PUMP_SET, &P));
    cJSON_AddBoolToObject(O, "ALARM", PUMP_Alarm(&PUMP_SET, &P));
    cJSON_AddStringToObject(O, "SAFETY", !CONNECTED ? "NOT CONNECTED" : P.INTERLOCK_ERROR ? "OPEN" : "CLOSED");
    cJSON_AddBoolToObject(O, "MOTORS_ENABLED", ENABLED);
    cJSON_AddBoolToObject(O, "REMOTE_ENABLED", REMOTE_ENABLED);
    cJSON_AddBoolToObject(O, "HARDWIRED_MANUAL", PUMP_SET.HARDWIRED_MANUAL);
    cJSON_AddStringToObject(O, "SOURCE", SOURCES[PUMP_SET.SOURCE % COUNT_OF(SOURCES)]);
    cJSON_AddStringToObject(O, "LEVEL_FROM", PUMP_SET.LEVEL_FROM == LEVEL_FROM_DEVICE ? "DEVICE" : "ULTRASONIC");
    LEVEL_JSON(O, &P);
    MOTORS_JSON(O, &P, &L, &R, REMOTE, ON_AT_MS);
    return O;
}

static esp_err_t STATE_GET(httpd_req_t *req) {
    return DCN_API_DATA(req, PUMP_STATE());
}

/* NULL: taken. The control task does it in the next round. */
static const char *MOTOR_ORDER(int i, bool ON, const char *USER) {
    const char *WHY = NULL;
    portENTER_CRITICAL(&LOCK);
    const PUMP_STATUS_t *P = &SHARED.STATUS;
    if (!STARTED) {
        WHY = "THE WATER CONTROLLER DOES NOT RUN, SEE OPERATION";
    } else if (!SHARED.REMOTE_ENABLED) {
        WHY = "MOTORS CANNOT BE SWITCHED FROM THE WEB PAGE, SEE REMOTE_ENABLED";
    } else if (!P->MANUAL || P->OFF || !P->INPUT_READY) {
        WHY = "CHOOSE REMOTE OR MANUAL FIRST";
    } else if (PUMP_SET.HARDWIRED_MANUAL && P->CHOICE != PUMP_BY_REMOTE) {
        WHY = "IN MANUAL THE SWITCHES ARE WIRED TO THE MOTORS";
    } else if (ON && !SHARED.MOTORS_ENABLED) {
        WHY = "THE MOTORS ARE LOCKED, SEE MOTORS_ENABLED";
    } else if (ON && P->CHOICE == PUMP_BY_REMOTE && P->LEVEL_TOO_LOW) {
        WHY = "THE WATER IS TOO LOW";
    } else if (ON && !PUMP_Allowed(&PUMP_SET, P)) {
        WHY = "THE SAFETY CHAIN IS OPEN OR NOT CONNECTED";
    } else {
        REMOTE_t *R = &SHARED.REMOTE[i];
        R->ACTIVE = true;
        R->ON = ON;
        R->UNTIL_MS = PUMP_Now() + SHARED.REMOTE_TIME_S * 1000ULL;
        strlcpy(R->USER, USER, sizeof(R->USER));
    }
    portEXIT_CRITICAL(&LOCK);
    return WHY;
}

/* NULL: taken. The control task does it in the next round. */
static const char *CHOICE_ORDER(PUMP_CHOICE_t CHOICE, const char *USER) {
    const char *WHY = NULL;
    portENTER_CRITICAL(&LOCK);
    const PUMP_STATUS_t *P = &SHARED.STATUS;
    if (!STARTED) {
        WHY = "THE WATER CONTROLLER DOES NOT RUN, SEE OPERATION";
    } else if (CHOICE != PUMP_BY_PANEL && !SHARED.REMOTE_ENABLED) {
        WHY = "THE SELECTOR CANNOT BE CHANGED FROM THE WEB PAGE, SEE REMOTE_ENABLED";
    } else if ((CHOICE == PUMP_BY_AUTO || CHOICE == PUMP_BY_MANUAL) && SHARED.PANEL == PUMP_BY_OFF) {
        WHY = "THE SELECTOR AT THE PANEL IS OFF: ONLY REMOTE OR OFF";
    } else if (CHOICE != PUMP_BY_PANEL && (P->IO_ERROR || SHARED.PANEL == PUMP_BY_PANEL)) {
        WHY = "THE SELECTOR AT THE PANEL IS NOT KNOWN OR HAS A FAULT";
    } else if (CHOICE != PUMP_BY_PANEL && PUMP_SET.HARDWIRED_MANUAL &&
               (CHOICE == PUMP_BY_MANUAL || SHARED.PANEL == PUMP_BY_MANUAL)) {
        WHY = "IN MANUAL THE SWITCHES ARE WIRED TO THE MOTORS";
    } else {
        SHARED.CHOICE.CHOICE = CHOICE;
        SHARED.CHOICE.AT = CHOICE != PUMP_BY_PANEL ? SHARED.PANEL : SHARED.CHOICE.AT;
        SHARED.CHOICE_SAVE = true;
        strlcpy(SHARED.CHOICE.USER, USER, sizeof(SHARED.CHOICE.USER));
    }
    portEXIT_CRITICAL(&LOCK);
    return WHY;
}

static void MODE_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"MODE"};
    JSON_WHY_t E;
    const cJSON *M = cJSON_GetObjectItemCaseSensitive(C->BODY, "MODE");
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &E)) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
        return;
    }
    PUMP_CHOICE_t CHOICE = cJSON_IsString(M) ? CHOICE_FROM(M->valuestring) : PUMP_CHOICES;
    if (CHOICE == PUMP_CHOICES) {
        DCN_REFUSE(A, 400, "MODE MUST BE SELECTOR, AUTO, MANUAL, REMOTE OR OFF");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "MODE %s", PUMP_CHOICE_TEXT[CHOICE]);
    const char *WHY = CHOICE_ORDER(CHOICE, C->USER->USER_ID);
    if (WHY != NULL) {
        DCN_REFUSE(A, 409, "%s", WHY);
        return;
    }
    DCN_SAY(A, "TAKEN");
}

static void MOTOR_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"MOTOR", "ON"};
    JSON_WHY_t E;
    int MOTOR = 0;
    bool ON = false;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &E) ||
        !JSON_FIELD_INT(C->BODY, "MOTOR", 1, PUMP_SET.MOTOR_COUNT > 0 ? PUMP_SET.MOTOR_COUNT : PUMP_MAX_MOTORS, true,
                        &MOTOR, &E) ||
        !JSON_FIELD_BOOL(C->BODY, "ON", &ON, &E)) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
        return;
    }
    if (cJSON_GetObjectItemCaseSensitive(C->BODY, "ON") == NULL) {
        DCN_REFUSE(A, 400, "ON IS MISSING");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "MOTOR %d %s", MOTOR, ON ? "ON" : "OFF");
    const char *WHY = MOTOR_ORDER(MOTOR - 1, ON, C->USER->USER_ID);
    if (WHY != NULL) {
        DCN_REFUSE(A, 409, "%s", WHY);
        return;
    }
    DCN_SAY(A, "TAKEN, THE MOTOR FOLLOWS WHEN ITS WAITING TIME IS OVER");
}

void PUMP_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/water/state", .PLACE = "WATER", .GET = STATE_GET, .MODULE = MODULE_WATER},
        {.URI = "/water/motor",
         .PLACE = "WATER",
         .APPLY = MOTOR_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_WATER,
         .RIGHT = RIGHT_CONTROL},
        {.URI = "/water/mode",
         .PLACE = "WATER",
         .APPLY = MODE_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_WATER,
         .RIGHT = RIGHT_CONTROL},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
