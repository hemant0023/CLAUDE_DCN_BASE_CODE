/*
 * PID_CONTROLLER.c
 *
 * Category PID controller: ready templates, and profiles. The controller itself does the control. This device gives
 * it a set value that changes with the time (ramp and hold), so a profile works with every controller that has a
 * writable set value.
 *   GET, POST    /api/v1/pid/profiles            PUT, DELETE  /api/v1/pid/profiles/<number>
 *   GET, POST    /api/v1/pid/runs                {"DEVICE":1,"ACTION":"START","PROFILE":1}, PAUSE, CONTINUE, SKIP, STOP
 *                                                {"DEVICE":1,"ACTION":"START","SET_POINT":120,"HOLD_MIN":60}: only a set point
 *
 * Only the web server changes PROFILES. LOCK protects RUNS. The task works with a copy while it waits for the slave,
 * and ORDER_NUMBER shows whether a person gave a new order meanwhile. Time does not go on while the controller does
 * not answer. The state is saved every minute, so a profile can go on after a power cut, or only after a short one:
 * RESUME_WITHIN_MIN. After a longer one it is over: TIME UP.
 *
 * CHANGE 2026-12-31: only a set point, output, ramp in the controller, end delay, time up, batch.
 * REASON: Czarai wants the profile to work like in the first program (PID_PROCESS.c, AUTONICS_PID.c).
 * What a controller can do is known by the names of its values that can be written:
 *   STOP (0 run, 1 stop) or RUN (1 run, 0 stop)  the output. A start switches it off and sends the first set value. The
 *       time begins when a person starts the output. Output off is a pause, output on goes on. At the end it is off.
 *   RAMP_UP, RAMP_DOWN, RAMP_UNIT (1: per minute)  the controller makes the ramp and gets the last set value of a step
 *       once. Without them this device makes the ramp and sends a new set value every WRITE_EVERY_S.
 *
 * CHANGE 2026-12-31: the output is switched off while no run goes on, and a new Autonics TK gets the settings of TK_SETTINGS.
 * REASON: Czarai chose both on 2026-12-31, "exactly as before". See WATCH_OUTPUT and SETTINGS_WORK.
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
#include "freertos/task.h"

#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "BATCH.h"
#include "BOARD_CONFIG.h"
#include "HEAP_DEBUG.h"
#include "PID_CONTROLLER.h"
#include "RTC_CONFIGURATION.h"

/* clang-format off */
const char *const PID_CONTROLLER_TEMPLATES[] = {
/* Numbers under -999 are error codes: 8002H starts, 8003H no sensor, 8004H sensor error, 8006H, 8007H. */
TEMPLATE_TEXT({"ID": "DTB", "NAME": "DTB temperature controller", "MAKER": "Delta", "CATEGORY": "PID_CONTROLLER",
  "MAX_REGISTERS": 8, "NOTE": "Send WRITE_ON once to enable parameter writing over communication.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "UNIT": "°C", "ADDRESS": 4096, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "RAW_MIN": -9999},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "UNIT": "°C", "ADDRESS": 4097, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "MODE", "LABEL": "0 PID 1 on-off 2 man 3 program", "ADDRESS": 4101, "WRITE": true, "MIN": 0, "MAX": 3},
    {"NAME": "PB", "LABEL": "Proportional band", "ADDRESS": 4105, "SCALE": 0.1, "DECIMALS": 1, "WRITE": true, "MIN": 0.1, "MAX": 999.9},
    {"NAME": "TI", "LABEL": "Integral time", "UNIT": "s", "ADDRESS": 4106, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "TD", "LABEL": "Derivative time", "UNIT": "s", "ADDRESS": 4107, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "OUT1", "LABEL": "Control output 1", "UNIT": "%", "ADDRESS": 4114, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OUT2", "LABEL": "Control output 2", "UNIT": "%", "ADDRESS": 4115, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "AT", "LABEL": "Auto-tuning", "FUNCTION": 2, "ADDRESS": 2067},
    {"NAME": "RUN", "LABEL": "Control running", "FUNCTION": 2, "ADDRESS": 2068}],
  "COMMANDS": [
    {"NAME": "WRITE_ON", "LABEL": "Enable communication write", "FUNCTION": 5, "ADDRESS": 2064, "VALUE": 1},
    {"NAME": "RUN", "LABEL": "Start control", "FUNCTION": 5, "ADDRESS": 2068, "VALUE": 1},
    {"NAME": "STOP", "LABEL": "Stop control", "FUNCTION": 5, "ADDRESS": 2068, "VALUE": 0},
    {"NAME": "AT_ON", "LABEL": "Start auto-tuning", "FUNCTION": 5, "ADDRESS": 2067, "VALUE": 1},
    {"NAME": "AT_OFF", "LABEL": "Stop auto-tuning", "FUNCTION": 5, "ADDRESS": 2067, "VALUE": 0}]}),
TEMPLATE_TEXT({"ID": "PID500", "NAME": "PID500 process controller", "MAKER": "Selec", "CATEGORY": "PID_CONTROLLER",
  "NOTE": "Verify against the display. If the values are implausible, set WORD_ORDER of the device to CDAB before you write.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "FUNCTION": 4, "ADDRESS": 66, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "ADDRESS": 512, "TYPE": "F32", "DECIMALS": 1, "WRITE": true},
    {"NAME": "OUT", "LABEL": "Control output", "UNIT": "%", "FUNCTION": 4, "ADDRESS": 64, "TYPE": "F32", "DECIMALS": 1},
    {"NAME": "PB", "LABEL": "Proportional band", "ADDRESS": 564, "TYPE": "F32", "DECIMALS": 1, "WRITE": true, "MIN": 0, "MAX": 400},
    {"NAME": "TI", "LABEL": "Integral time", "UNIT": "s", "ADDRESS": 80, "WRITE": true, "MIN": 0, "MAX": 3600}]}),
/* TK: the communication manual of Autonics. FY: the Modbus manual of TAIE. NC2438 to NC2838: the register table of the manual of
 * Nippon has the same names at the same addresses as that of TAIE. E5CC: the communications manual of Omron, 2-byte mode. */
TEMPLATE_TEXT({"ID": "AUTONICS-TK", "NAME": "TK4S/M/H/L PID controller", "MAKER": "Autonics", "CATEGORY": "PID_CONTROLLER",
  "NOTE": "9600 baud, no parity, 2 stop bits. The decimal point is read from the controller.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "UNIT": "°C", "FUNCTION": 4, "ADDRESS": 1000, "TYPE": "I16", "DOT": true, "RAW_MIN": -29999, "RAW_MAX": 30999},
    {"NAME": "DP", "LABEL": "Decimal places", "FUNCTION": 4, "ADDRESS": 1001},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "SV_LOW", "LABEL": "Setpoint low limit", "UNIT": "°C", "ADDRESS": 160, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "SV_HIGH", "LABEL": "Setpoint high limit", "UNIT": "°C", "ADDRESS": 161, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "OUT", "LABEL": "Heating output", "UNIT": "%", "FUNCTION": 4, "ADDRESS": 1004, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "COOL", "LABEL": "Cooling output", "UNIT": "%", "FUNCTION": 4, "ADDRESS": 1005, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OUT1", "LABEL": "Output 1", "FUNCTION": 2, "ADDRESS": 3},
    {"NAME": "OUT2", "LABEL": "Output 2", "FUNCTION": 2, "ADDRESS": 4},
    {"NAME": "AL1", "LABEL": "Alarm 1", "FUNCTION": 2, "ADDRESS": 9},
    {"NAME": "AL2", "LABEL": "Alarm 2", "FUNCTION": 2, "ADDRESS": 10},
    {"NAME": "RAMP_UP", "LABEL": "Ramp up rate", "UNIT": "°C/min", "ADDRESS": 115, "DOT": true, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "RAMP_DOWN", "LABEL": "Ramp down rate", "UNIT": "°C/min", "ADDRESS": 116, "DOT": true, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "RAMP_UNIT", "LABEL": "0 per s, 1 per min, 2 per h", "ADDRESS": 117, "WRITE": true, "MIN": 0, "MAX": 2},
    {"NAME": "STOP", "LABEL": "0 run, 1 stop", "ADDRESS": 50, "WRITE": true, "MIN": 0, "MAX": 1},
    {"NAME": "MANUAL", "LABEL": "0 automatic, 1 manual", "ADDRESS": 3, "WRITE": true, "MIN": 0, "MAX": 1},
    {"NAME": "AT", "LABEL": "Auto-tuning", "ADDRESS": 100, "WRITE": true, "MIN": 0, "MAX": 1},
    {"NAME": "PB", "LABEL": "Proportional band", "ADDRESS": 101, "SCALE": 0.1, "DECIMALS": 1, "WRITE": true, "MIN": 0.1, "MAX": 999.9},
    {"NAME": "TI", "LABEL": "Integral time", "UNIT": "s", "ADDRESS": 103, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "TD", "LABEL": "Derivative time", "UNIT": "s", "ADDRESS": 105, "WRITE": true, "MIN": 0, "MAX": 9999},
    {"NAME": "AL1_LOW", "LABEL": "Alarm 1 low limit", "ADDRESS": 53, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "AL1_HIGH", "LABEL": "Alarm 1 high limit", "ADDRESS": 54, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "AL2_LOW", "LABEL": "Alarm 2 low limit", "ADDRESS": 55, "TYPE": "I16", "DOT": true, "WRITE": true},
    {"NAME": "AL2_HIGH", "LABEL": "Alarm 2 high limit", "ADDRESS": 56, "TYPE": "I16", "DOT": true, "WRITE": true}]}),
TEMPLATE_TEXT({"ID": "NIPPON-NC", "NAME": "NC2438-NC2838 PID controller", "MAKER": "Nippon", "CATEGORY": "PID_CONTROLLER",
  "NOTE": "Select Modbus RTU in the controller. DOT 0 on the display: set SCALE of PV, SV and the alarms to 1.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "UNIT": "°C", "ADDRESS": 138, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "OUT", "LABEL": "Control output", "UNIT": "%", "ADDRESS": 135, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OUT1", "LABEL": "Output 1", "TYPE": "BOOL", "ADDRESS": 136, "BIT": 0},
    {"NAME": "OUT2", "LABEL": "Output 2", "TYPE": "BOOL", "ADDRESS": 136, "BIT": 1},
    {"NAME": "AL1_ON", "LABEL": "Alarm 1", "TYPE": "BOOL", "ADDRESS": 136, "BIT": 3},
    {"NAME": "AL2_ON", "LABEL": "Alarm 2", "TYPE": "BOOL", "ADDRESS": 136, "BIT": 4},
    {"NAME": "AT", "LABEL": "Auto-tuning", "ADDRESS": 2, "WRITE": true, "MIN": 0, "MAX": 1},
    {"NAME": "PB", "LABEL": "Proportional band", "ADDRESS": 57, "SCALE": 0.1, "DECIMALS": 1, "WRITE": true, "MIN": 0, "MAX": 200},
    {"NAME": "TI", "LABEL": "Integral time", "UNIT": "s", "ADDRESS": 58, "WRITE": true, "MIN": 0, "MAX": 3600},
    {"NAME": "TD", "LABEL": "Derivative time", "UNIT": "s", "ADDRESS": 59, "WRITE": true, "MIN": 0, "MAX": 900},
    {"NAME": "AL1", "LABEL": "Alarm 1 setpoint", "UNIT": "°C", "ADDRESS": 3, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "AL2", "LABEL": "Alarm 2 setpoint", "UNIT": "°C", "ADDRESS": 4, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "DOT", "LABEL": "Decimal point position", "ADDRESS": 75}]}),
TEMPLATE_TEXT({"ID": "TAIE-FY", "NAME": "FY400-FY900 PID controller", "MAKER": "TAIE", "CATEGORY": "PID_CONTROLLER",
  "NOTE": "Select Modbus RTU in the controller. DOT 0 on the display: set SCALE of PV, SV and the alarms to 1.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "UNIT": "°C", "ADDRESS": 138, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "OUT", "LABEL": "Control output", "UNIT": "%", "ADDRESS": 135, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "AT", "LABEL": "Auto-tuning", "ADDRESS": 2, "WRITE": true, "MIN": 0, "MAX": 1},
    {"NAME": "PB", "LABEL": "Proportional band", "ADDRESS": 57, "SCALE": 0.1, "DECIMALS": 1, "WRITE": true, "MIN": 0, "MAX": 200},
    {"NAME": "TI", "LABEL": "Integral time", "UNIT": "s", "ADDRESS": 58, "WRITE": true, "MIN": 0, "MAX": 3600},
    {"NAME": "TD", "LABEL": "Derivative time", "UNIT": "s", "ADDRESS": 59, "WRITE": true, "MIN": 0, "MAX": 900},
    {"NAME": "AL1", "LABEL": "Alarm 1 setpoint", "UNIT": "°C", "ADDRESS": 3, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "AL2", "LABEL": "Alarm 2 setpoint", "UNIT": "°C", "ADDRESS": 4, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1, "WRITE": true},
    {"NAME": "DOT", "LABEL": "Decimal point position", "ADDRESS": 75}]}),
TEMPLATE_TEXT({"ID": "OMRON-E5CC", "NAME": "E5CC/EC/AC PID controller", "MAKER": "Omron", "CATEGORY": "PID_CONTROLLER",
  "NOTE": "Select Modbus and enable communication write. With one decimal place set SCALE of PV and SV to 0.1.",
  "POINTS": [
    {"NAME": "PV", "LABEL": "Process value (PV)", "UNIT": "°C", "ADDRESS": 8192, "TYPE": "I16"},
    {"NAME": "SV", "LABEL": "Setpoint (SP)", "UNIT": "°C", "ADDRESS": 8451, "TYPE": "I16", "WRITE": true},
    {"NAME": "OUT", "LABEL": "Control output", "UNIT": "%", "ADDRESS": 8196, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OUT2", "LABEL": "Cooling output", "UNIT": "%", "ADDRESS": 8197, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
NULL};
/* clang-format on */

#define TAG "PID"
#define SPACE "PROFILES"
#define PATH_HEAD "/pid/profiles/"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define STEPS_MAX 20
#define SAVE_EVERY_S 60
#define RETRY_S 10
#define CLOCK_WAIT_S 120
#define LOOK_AGAIN_S 3 // after a write, so that the value is read again before it is compared
#define RATE_MAX 999.9 // the largest ramp of the Autonics TK, in degrees each minute
#define SET_POINT_NAME "ONLY SET POINT"
#define SET_POINT_UP_MIN 30 // longest power cut of a set point, like in the first program

typedef struct {
    double TARGET;
    uint32_t RAMP_S, HOLD_S;
} STEP_t;

typedef struct {
    bool THERE;
    char NAME[LABEL_LEN + 1];
    char POINT[POINT_NAME_LEN + 1];  // the set value
    char ACTUAL[POINT_NAME_LEN + 1]; // the measured value
    double TOLERANCE;                // 0: the hold time starts at once
    uint32_t WRITE_EVERY_S;          // many controllers save every set value in a memory with a limited life
    uint32_t REPEAT;
    bool CONTINUE; // after a power cut
    uint32_t RESUME_S; // but only when it was shorter than this. 0: always
    bool HAS_END;
    double END_VALUE;
    uint32_t END_DELAY_S; // at the last set value, before the end
    bool SET_POINT;       // not a saved profile: one set value, its time begins when the actual value has reached it
    uint8_t COUNT;
    STEP_t STEPS[STEPS_MAX];
} PROFILE_t;

typedef enum { RUN_NONE, RUN_RUNNING, RUN_PAUSED, RUN_ENDING, RUN_DONE, RUN_STOPPED } RUN_STATE_t;
static const char *const STATES[] = {"NONE", "RUNNING", "PAUSED", "ENDING", "DONE", "STOPPED"};

/* The output of the controller. NONE: it has no value for it that can be written. */
typedef enum { OUTPUT_NONE, OUTPUT_UNKNOWN, OUTPUT_OFF, OUTPUT_ON } OUTPUT_t;
typedef enum { ORDER_NONE, ORDER_OFF, ORDER_ON } OUTPUT_ORDER_t;

/* What must survive a power cut comes first. */
typedef struct {
    uint8_t STATE; // RUN_STATE_t
    uint8_t PROFILE; // 0: only a set point, see POINT_VALUE
    uint8_t STEP;
    bool HOLD;     // false: ramp
    bool REACHED;  // the actual value was inside the tolerance
    bool HAS_FROM; // FROM is valid
    uint32_t ROUND;
    uint32_t SECONDS; // in this ramp or hold
    double FROM;      // start of the ramp
    bool READY;       // the output is off and the first set value is in the controller
    bool STARTED;     // the time runs
    bool DELAY;       // all steps are over, only END_DELAY_S is left
    uint8_t BATCH;    // ends with this run. 0: none
    uint32_t PAUSED_S;
    double POINT_VALUE;                // only a set point
    uint32_t POINT_HOLD_S, POINT_UP_S; // its time, 0: without an end, and like RESUME_S
    uint8_t OUTPUT;                    // OUTPUT_t
    uint8_t OUTPUT_ORDER;              // OUTPUT_ORDER_t, tried until it is done
    bool SENT;    // the controller has everything of this step
    bool AGAIN;   // something was written now
    bool SLOW;    // the ramp is too slow for the controller, so this device makes it
    bool RESUMED; // after a restart, until the first answer
    bool TIME_UP;
    double SET;
    double WRITTEN;
    bool HAS_WRITTEN;
    int64_t SAVED_AT;  // before the restart, its length is still to be checked. 0: nothing to check
    uint32_t CLOCK_S;  // so long it waits for the clock
    uint32_t WAIT_S; // until the next write
    uint32_t ORDER_NUMBER;
    const char *STATUS;
    char ERROR[96];
} RUN_t;

static PROFILE_t *PROFILES;
/* CHANGE 2026-12-31: the lists and the task are there only while a PID controller or a run needs them.
 * REASON: a device without a PID controller must not give memory to it. */
static RUN_t *RUNS;          // one for each device
static volatile bool LOADED; // PROFILES and RUNS are ready. They stay until the next restart
static bool TASK_RUNS;       // LOCK protects it
static SemaphoreHandle_t LOCK;
static uint32_t ORDERS;
static uint32_t SET_UP[DEVICES_MAX]; // MARK_OF the controller that has its settings, 0: none. Only the task changes it

static bool TAKE(void) {
    if (LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        return true;
    }
    ESP_LOGW(TAG, "busy");
    return false;
}

/* ==================== saving a run ==================== */
static void RUN_KEY(int DEVICE, char OUT[8]) {
    snprintf(OUT, 8, "R%02u", (unsigned)DEVICE % 100);
}

/* LOCK is taken, or R is a copy and its profile cannot change because it runs. */
static void PROFILE_OF(const RUN_t *R, PROFILE_t *P) {
    if (R->PROFILE > 0) {
        *P = PROFILES[R->PROFILE - 1];
        return;
    }
    *P = (PROFILE_t){.THERE = true,
                     .NAME = SET_POINT_NAME,
                     .POINT = "SV",
                     .ACTUAL = "PV",
                     .WRITE_EVERY_S = 60,
                     .REPEAT = 1,
                     .CONTINUE = true,
                     .RESUME_S = R->POINT_UP_S,
                     .SET_POINT = true,
                     .COUNT = 1,
                     .STEPS = {{.TARGET = R->POINT_VALUE, .HOLD_S = R->POINT_HOLD_S}}};
}

static bool IS_ACTIVE(const RUN_t *R) {
    return R->STATE == RUN_RUNNING || R->STATE == RUN_PAUSED || R->STATE == RUN_ENDING;
}

static void RUN_SAVE(int DEVICE, const RUN_t *R) {
    char KEY[8], TEXT[256];
    time_t T = time(NULL);
    RUN_KEY(DEVICE, KEY);
    if (!IS_ACTIVE(R)) {
        DEVICE_TEXT_DELETE(SPACE, KEY);
        return;
    }
    snprintf(TEXT, sizeof(TEXT), "[%u,%u,%u,%u,%u,%lu,%lu,%.10g,%u,%lld,%u,%u,%u,%u,%lu,%.10g,%lu,%lu]", R->STATE,
             R->PROFILE, R->STEP, R->HOLD, R->REACHED, (unsigned long)R->ROUND, (unsigned long)R->SECONDS, R->FROM,
             R->HAS_FROM, (long long)(CLOCK_VALID(T) ? T : 0), R->READY, R->STARTED, R->DELAY, R->BATCH,
             (unsigned long)R->PAUSED_S, R->POINT_VALUE, (unsigned long)R->POINT_HOLD_S,
             (unsigned long)R->POINT_UP_S);
    esp_err_t r = DEVICE_TEXT_SAVE(SPACE, KEY, TEXT);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "device %d: state not saved: %s", DEVICE, DEVICE_TEXT_WHY(r));
    }
}

static void RUN_LOAD(int DEVICE, const cJSON *A) {
    enum { OLD_COUNT = 10, NEW_COUNT = 18 }; // a run that an older version saved has only the first ten numbers
    double V[NEW_COUNT] = {0};
    int COUNT = cJSON_GetArraySize(A);
    if (COUNT != OLD_COUNT && COUNT != NEW_COUNT) {
        return;
    }
    for (int i = 0; i < COUNT; i++) {
        const cJSON *N = cJSON_GetArrayItem(A, i);
        if (!cJSON_IsNumber(N) || (i != 7 && i != 15 && N->valuedouble < 0)) {
            return;
        }
        V[i] = N->valuedouble;
    }
    int N = V[1];
    PROFILE_t *P = N <= PID_PROFILES_MAX && (N > 0 || COUNT == NEW_COUNT) ? MEMORY_GET(sizeof(*P)) : NULL;
    if (P == NULL) {
        return;
    }
    RUN_t R = {.PROFILE = N, .POINT_VALUE = V[15], .POINT_HOLD_S = V[16], .POINT_UP_S = V[17]};
    PROFILE_OF(&R, P);
    bool OK = V[0] <= RUN_ENDING && P->THERE && V[2] < P->COUNT;
    bool GO_ON = P->CONTINUE || V[0] == RUN_PAUSED;
    bool STARTED = COUNT == OLD_COUNT || V[11] != 0;
    bool CHECK = V[0] != RUN_PAUSED && STARTED && P->RESUME_S > 0;
    free(P);
    if (!OK) {
        return;
    }
    R.STATE = GO_ON ? V[0] : RUN_STOPPED;
    R.STEP = V[2];
    R.HOLD = V[3];
    R.REACHED = V[4];
    R.ROUND = V[5];
    R.SECONDS = V[6];
    R.FROM = V[7];
    R.HAS_FROM = V[8];
    R.SAVED_AT = !CHECK ? 0 : V[9] > 0 ? V[9] : 1;
    R.READY = COUNT == OLD_COUNT || V[10] != 0;
    R.STARTED = STARTED;
    R.DELAY = V[12];
    R.BATCH = V[13];
    R.PAUSED_S = V[14];
    R.RESUMED = GO_ON;
    R.OUTPUT_ORDER = GO_ON ? ORDER_NONE : ORDER_OFF;
    R.STATUS = GO_ON ? "WAITING FOR THE CONTROLLER" : "STOPPED BY A POWER CUT";
    RUNS[DEVICE - 1] = R;
    ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: %s after the restart", DEVICE, GO_ON ? "goes on" : "stopped");
}

/* ==================== one second of a run ==================== */
static bool VALUE_FIND(const DEVICE_COPY_t *D, const char *NAME, double *OUT, uint8_t *DECIMALS) {
    for (int i = 0; i < D->COUNT; i++) {
        if (strcasecmp(D->POINTS[i].NAME, NAME) == 0) {
            *OUT = D->VALUES[i].VALUE;
            if (DECIMALS != NULL) {
                *DECIMALS = D->POINTS[i].DECIMALS;
            }
            return D->VALUES[i].STATE == VALUE_GOOD;
        }
    }
    return false;
}

static void NEXT_STEP(const PROFILE_t *P, RUN_t *R) {
    R->HOLD = R->REACHED = R->SENT = R->SLOW = false;
    R->SECONDS = 0;
    R->WAIT_S = 0;
    if (++R->STEP < P->COUNT) {
        return;
    }
    R->STEP = 0;
    if (++R->ROUND >= P->REPEAT) {
        R->STEP = P->COUNT - 1;
        R->ROUND = P->REPEAT - 1;
        R->DELAY = P->END_DELAY_S > 0;
        R->STATE = R->DELAY ? R->STATE : RUN_ENDING;
    }
}

/* Moves the time on and gives the new set value. */
static void TIME_ON(const PROFILE_t *P, RUN_t *R, double PV, uint32_t S) {
    const STEP_t *T = &P->STEPS[R->STEP];
    if (!R->HAS_FROM) {
        R->FROM = PV; // the first ramp starts where the process is now
        R->HAS_FROM = true;
    }
    if (R->DELAY) {
        R->SECONDS += S;
        R->SET = T->TARGET;
        R->STATUS = "END DELAY";
        R->STATE = R->SECONDS >= P->END_DELAY_S ? RUN_ENDING : R->STATE;
        return;
    }
    bool WAITS = P->TOLERANCE > 0 || P->SET_POINT; // the hold time begins when the actual value is there
    bool FAR = P->SET_POINT ? PV < T->TARGET : fabs(PV - T->TARGET) > P->TOLERANCE;
    if (!R->HOLD) {
        R->SECONDS += S;
        R->STATUS = "RAMP";
        if (R->SECONDS < T->RAMP_S) {
            R->SET = R->FROM + (T->TARGET - R->FROM) * R->SECONDS / T->RAMP_S;
            return;
        }
        R->HOLD = true;
        R->SECONDS = 0;
        R->FROM = T->TARGET;
        R->WAIT_S = 0; // the end of a ramp is written at once
    } else if (WAITS && !R->REACHED && FAR) {
        R->STATUS = "WAITING FOR THE TEMPERATURE";
    } else {
        R->REACHED = true;
        R->SECONDS += S;
        R->STATUS = "HOLD";
    }
    R->SET = T->TARGET;
    bool ENDLESS = P->SET_POINT && T->HOLD_S == 0;
    if (R->SECONDS >= T->HOLD_S && (R->REACHED || !WAITS) && !ENDLESS) {
        NEXT_STEP(P, R);
    }
}

/* false: not written, tried again later. */
static bool SET_WRITE(int DEVICE, const PROFILE_t *P, RUN_t *R, uint8_t DECIMALS) {
    JSON_WHY_t WHY;
    double TENS = pow(10, DECIMALS);
    double V = round(R->SET * TENS) / TENS;
    if (R->HAS_WRITTEN && R->WRITTEN == V) {
        return true;
    }
    bool OK = DEVICE_VALUE_WRITE(DEVICE, P->POINT, V, &WHY);
    R->WAIT_S = OK ? P->WRITE_EVERY_S : RETRY_S;
    strlcpy(R->ERROR, OK ? "" : WHY.TEXT, sizeof(R->ERROR));
    if (OK) {
        R->WRITTEN = V;
        R->HAS_WRITTEN = true;
        ESP_LOGI(TAG, "device %d: set value %.*f", DEVICE, DECIMALS, V);
    } else {
        ESP_LOGW(TAG, "device %d: set value not written: %s", DEVICE, WHY.TEXT);
    }
    return OK;
}

/* ==================== output and ramp of the controller ==================== */
/* NULL: this device has no such value, or it cannot be written. */
static const POINT_t *WRITABLE(const DEVICE_COPY_t *D, const char *NAME) {
    for (int i = 0; i < D->COUNT; i++) {
        if (D->POINTS[i].USED && D->POINTS[i].WRITE && strcasecmp(D->POINTS[i].NAME, NAME) == 0) {
            return &D->POINTS[i];
        }
    }
    return NULL;
}

/* Writes a value only when the controller shows another one. false: it was refused or lost, tried again later. */
static bool GIVE(int DEVICE, RUN_t *R, const DEVICE_COPY_t *D, const char *NAME, double V) {
    const POINT_t *P = WRITABLE(D, NAME);
    double SHOWN = 0;
    JSON_WHY_t WHY;
    if (P == NULL) {
        return true;
    }
    V = POINT_ROUND(P, V);
    bool READ = VALUE_FIND(D, NAME, &SHOWN, NULL);
    if (READ && fabs(SHOWN - V) < 0.5 / pow(10, P->DECIMALS)) {
        return true;
    }
    bool OK = DEVICE_VALUE_WRITE(DEVICE, NAME, V, &WHY);
    R->AGAIN = R->AGAIN || READ;
    R->WAIT_S = OK ? LOOK_AGAIN_S : RETRY_S;
    if (OK) {
        R->ERROR[0] = '\0';
        ESP_LOGI(TAG, "device %d: %s %.*f", DEVICE, NAME, P->DECIMALS, V);
    } else {
        snprintf(R->ERROR, sizeof(R->ERROR), "%.15s: %.76s", NAME, WHY.TEXT);
        ESP_LOGW(TAG, "device %d: %s not written: %s", DEVICE, NAME, WHY.TEXT);
    }
    return OK;
}

static OUTPUT_t OUTPUT_NOW(const DEVICE_COPY_t *D) {
    double V = 0;
    bool STOP = WRITABLE(D, "STOP") != NULL;
    if (!STOP && WRITABLE(D, "RUN") == NULL) {
        return OUTPUT_NONE;
    }
    if (D->STATE != DEVICE_GOOD || !VALUE_FIND(D, STOP ? "STOP" : "RUN", &V, NULL)) {
        return OUTPUT_UNKNOWN;
    }
    return (V == 0) == STOP ? OUTPUT_ON : OUTPUT_OFF;
}

static bool OUTPUT_GIVE(int DEVICE, RUN_t *R, const DEVICE_COPY_t *D, bool ON) {
    bool STOP = WRITABLE(D, "STOP") != NULL;
    return GIVE(DEVICE, R, D, STOP ? "STOP" : "RUN", STOP ? !ON : ON);
}

/* An order to switch off is tried until the controller shows it. One to switch on is sent once, a person may have
 * switched off meanwhile. */
static void OUTPUT_ORDER_DO(int DEVICE, RUN_t *R, const DEVICE_COPY_t *D) {
    bool ON = R->OUTPUT_ORDER == ORDER_ON;
    if (D->STATE != DEVICE_GOOD || R->WAIT_S > 0) {
        return;
    }
    R->AGAIN = false;
    if (OUTPUT_GIVE(DEVICE, R, D, ON) && (ON || !R->AGAIN)) {
        R->OUTPUT_ORDER = ORDER_NONE;
    }
}

/* Degrees each minute, calculated and rounded to 0.1 like in the first program. */
static double RATE_OF(double DIFFERENCE, uint32_t SECONDS) {
    double RATE = SECONDS > 0 ? fabs(DIFFERENCE) / (SECONDS / 60.0) : 0;
    uint32_t HUNDREDTHS = RATE < 1000000 ? RATE * 100 : 100000000;
    if (HUNDREDTHS % 10 >= 5) {
        HUNDREDTHS += 10;
    }
    return HUNDREDTHS / 10 / 10.0;
}

static bool HAS_RAMP(const DEVICE_COPY_t *D) {
    return WRITABLE(D, "RAMP_UP") != NULL && WRITABLE(D, "RAMP_DOWN") != NULL;
}

/* The ramp and the set value of the step. SENT is set when the controller shows all of it. */
static void STEP_SEND(int DEVICE, const PROFILE_t *P, RUN_t *R, const DEVICE_COPY_t *D) {
    const STEP_t *T = &P->STEPS[R->STEP];
    double DIFFERENCE = T->TARGET - R->FROM;
    bool RAMP = T->RAMP_S > 0 && !R->HOLD && !R->DELAY && DIFFERENCE != 0;
    bool UP = DIFFERENCE >= 0;
    double RATE = RAMP ? POINT_ROUND(WRITABLE(D, "RAMP_UP"), RATE_OF(DIFFERENCE, T->RAMP_S)) : 0;
    R->SLOW = RAMP && RATE == 0; // 0 switches the ramp of the controller off, so the set value would jump
    RATE = RATE > RATE_MAX ? 0 : RATE;
    R->AGAIN = false;
    bool OK = GIVE(DEVICE, R, D, "RAMP_UNIT", 1) && GIVE(DEVICE, R, D, UP ? "RAMP_DOWN" : "RAMP_UP", 0) &&
              GIVE(DEVICE, R, D, UP ? "RAMP_UP" : "RAMP_DOWN", RATE) &&
              (R->SLOW || GIVE(DEVICE, R, D, P->POINT, T->TARGET));
    R->SENT = OK && !R->AGAIN;
    if (OK && !R->SLOW) {
        R->WRITTEN = T->TARGET;
        R->HAS_WRITTEN = true;
    }
}

/* What is due in this second. false: something is still to be sent. */
static bool SEND(int DEVICE, const PROFILE_t *P, RUN_t *R, const DEVICE_COPY_t *D) {
    double SV = 0;
    uint8_t DECIMALS = 0;
    if (R->WAIT_S > 0) {
        return false;
    }
    VALUE_FIND(D, P->POINT, &SV, &DECIMALS);
    if (HAS_RAMP(D) && R->STATE != RUN_ENDING) {
        double OFF = fabs(SV - P->STEPS[R->STEP].TARGET);
        R->SENT = R->SENT && (!P->SET_POINT || OFF < 0.5 / pow(10, DECIMALS)); // only a set point is kept all the time
        if (!R->SENT) {
            STEP_SEND(DEVICE, P, R, D);
        }
        if (!R->SENT || !R->SLOW) {
            return R->SENT;
        }
    }
    return SET_WRITE(DEVICE, P, R, DECIMALS);
}

/* ==================== one run ==================== */
/* After a restart: true when the profile may go on. */
static bool GAP_SHORT(int DEVICE, const PROFILE_t *P, RUN_t *R, uint32_t S) {
    time_t T = time(NULL);
    if (R->SAVED_AT == 0) {
        return true;
    }
    if (!CLOCK_VALID(T) && R->CLOCK_S < CLOCK_WAIT_S) {
        R->CLOCK_S += S;
        R->STATUS = "WAITING FOR THE CLOCK";
        return false;
    }
    int64_t GAP = T - R->SAVED_AT;
    if (CLOCK_VALID(T) && GAP <= (int64_t)P->RESUME_S + SAVE_EVERY_S) {
        /* The controller went on with its ramp meanwhile. */
        R->SECONDS += R->OUTPUT != OUTPUT_NONE && GAP > 0 ? GAP : 0;
        R->SAVED_AT = 0;
        return true;
    }
    R->STATE = RUN_STOPPED;
    R->TIME_UP = true;
    R->OUTPUT_ORDER = ORDER_OFF;
    R->SAVED_AT = 0;
    R->STATUS = CLOCK_VALID(T) ? "THE POWER WAS OFF TOO LONG" : "NO CLOCK AFTER THE POWER CUT";
    ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: stopped, %s", DEVICE, R->STATUS);
    return false;
}

/* For a controller with an output that can be switched. true: the time goes on. */
static bool OUTPUT_FOLLOW(int DEVICE, const PROFILE_t *P, RUN_t *R, const DEVICE_COPY_t *D, double PV, uint32_t S) {
    bool ON = R->OUTPUT == OUTPUT_ON;
    if (R->STATE == RUN_ENDING) {
        return true;
    }
    if (!R->READY) {
        R->STATUS = "THE OUTPUT IS SWITCHED OFF AND THE FIRST SET VALUE IS SENT";
        R->FROM = R->HAS_FROM ? R->FROM : PV;
        R->HAS_FROM = true;
        R->SET = P->STEPS[0].RAMP_S > 0 ? R->FROM : P->STEPS[0].TARGET;
        if (R->WAIT_S == 0 && OUTPUT_GIVE(DEVICE, R, D, false)) {
            uint32_t WAIT_S = R->WAIT_S;
            R->WAIT_S = 0; // the ramp can be sent at once
            R->READY = SEND(DEVICE, P, R, D) && !ON;
            R->WAIT_S = R->WAIT_S > WAIT_S ? R->WAIT_S : WAIT_S;
        }
        return false;
    }
    if (!R->STARTED && (!ON || PV == 0)) {
        R->STATUS = "START THE OUTPUT, THEN THE TIME BEGINS";
        return false;
    }
    if (!R->STARTED) {
        ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: %s started", DEVICE, P->NAME);
    }
    R->STARTED = true;
    R->STATE = ON ? RUN_RUNNING : RUN_PAUSED;
    if (!ON) {
        R->PAUSED_S += S;
        R->STATUS = "THE OUTPUT IS OFF, TIME STANDS STILL";
    }
    return ON;
}

static void RUN_ONE(int DEVICE, const PROFILE_t *P, RUN_t *R, const DEVICE_COPY_t *D, uint32_t S) {
    double PV = 0, SV = 0;
    R->OUTPUT = OUTPUT_NOW(D);
    R->WAIT_S = R->WAIT_S > S ? R->WAIT_S - S : 0;
    if (R->OUTPUT_ORDER != ORDER_NONE) {
        OUTPUT_ORDER_DO(DEVICE, R, D);
    }
    if (!IS_ACTIVE(R) || (R->STATE == RUN_PAUSED && R->OUTPUT == OUTPUT_NONE) || !GAP_SHORT(DEVICE, P, R, S)) {
        return;
    }
    bool ANSWER = D->STATE == DEVICE_GOOD && VALUE_FIND(D, P->POINT, &SV, NULL) && R->OUTPUT != OUTPUT_UNKNOWN;
    if (!ANSWER || !VALUE_FIND(D, P->ACTUAL, &PV, NULL)) {
        /* A controller with an output of its own goes on alone, so its time goes on like in the first program. */
        bool ALONE = R->OUTPUT != OUTPUT_NONE && R->STARTED && R->STATE == RUN_RUNNING;
        R->SECONDS += ALONE ? S : 0;
        R->STATUS = ANSWER ? (ALONE ? "NO ACTUAL VALUE, TIME GOES ON" : "NO ACTUAL VALUE, TIME STANDS STILL")
                           : (ALONE ? "NO ANSWER, TIME GOES ON" : "NO ANSWER, TIME STANDS STILL");
        return;
    }
    R->RESUMED = false;
    if (R->OUTPUT != OUTPUT_NONE && !OUTPUT_FOLLOW(DEVICE, P, R, D, PV, S)) {
        return;
    }
    R->STARTED = true;
    if (R->STATE == RUN_RUNNING) {
        TIME_ON(P, R, PV, S);
    }
    if (R->STATE == RUN_ENDING) {
        R->SET = P->HAS_END ? P->END_VALUE : R->SET;
        R->SET = P->HAS_END || R->HAS_WRITTEN ? R->SET : P->STEPS[P->COUNT - 1].TARGET;
    }
    if (SEND(DEVICE, P, R, D) && R->STATE == RUN_ENDING) {
        R->STATE = RUN_DONE;
        R->STATUS = "";
        R->OUTPUT_ORDER = R->OUTPUT != OUTPUT_NONE ? ORDER_OFF : ORDER_NONE;
        ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: %s is done", DEVICE, P->NAME);
    }
}

/* ==================== settings at the first connection ==================== */
typedef struct {
    uint16_t ADDRESS;
    int16_t VALUE;
} SETTING_t;

#define TK_TEMPLATE "AUTONICS-TK"
#define TK_SV_HIGH 161 // 200 degrees, with or without a decimal place
#define SETTINGS_IN_A_SECOND 4
#define SETTING_TRIES 3
/* The same registers, values and order as READ_TK4S_FUNC_4_LIVE_PID_DATA in the first program. */
/* clang-format off */
static const SETTING_t TK_SETTINGS[] = {
    {3, 0},    // automatic
    {259, 1},  // user level high
    {252, 0},  // digital input 1 off, so that RUN and STOP work over the line
    {258, 1},  // alarm outputs while the control is stopped
    {223, 0},  // writing over the line is allowed
    {200, 1},  // alarm 1: high deviation
    {201, 0},  // alarm 1: standard
    {202, 1},  // alarm 1: hysteresis
    {203, 0},  // alarm 1: normally open
    {204, 1},  // alarm 1: on delay
    {205, 0},  // alarm 1: off delay
    {53, 0},   // alarm 1: low limit
    {162, 0},  // heating
    {163, 0},  // PID
    {206, 0},  // alarm 2 off
    {224, 0},  // alarm 3 off
    {160, 0},  // lowest set value
    {TK_SV_HIGH, 0},
};
/* clang-format on */

/* The template and the address of a controller in one number, never 0. Another one: another controller. */
static uint32_t MARK_OF(const DEVICE_PID_t *I) {
    char TEXT[TEMPLATE_ID_LEN + 48];
    uint32_t MARK = 2166136261u;
    snprintf(TEXT, sizeof(TEXT), "%s %d %d %lu %d", I->TEMPLATE, (int)I->SLAVE.PORT, I->SLAVE.DEVICE_ID,
             (unsigned long)I->SLAVE.IP, I->SLAVE.TCP_PORT);
    for (const char *C = TEXT; *C != '\0'; C++) {
        MARK = (MARK ^ (uint8_t)*C) * 16777619u;
    }
    return MARK != 0 ? MARK : 1;
}

static bool SETTINGS_DUE(int DEVICE, const DEVICE_PID_t *I) {
    return I->THERE && strcmp(I->TEMPLATE, TK_TEMPLATE) == 0 && SET_UP[DEVICE - 1] != MARK_OF(I);
}

static void SET_UP_SAVE(int DEVICE, uint32_t MARK) {
    char KEY[8];
    snprintf(KEY, sizeof(KEY), "S%d", DEVICE);
    SET_UP[DEVICE - 1] = MARK;
    esp_err_t r = MARK != 0 ? DEVICE_DATA_SAVE(SPACE, KEY, &MARK, sizeof(MARK)) : DEVICE_TEXT_DELETE(SPACE, KEY);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "device %d: mark of the settings not saved: %s", DEVICE, DEVICE_TEXT_WHY(r));
    }
}

/* A few settings in each second, so that other controllers do not wait long. true: it is not ready yet. */
static bool SETTINGS_WORK(int DEVICE, const DEVICE_PID_t *I, DEVICE_COPY_t *D) {
    static struct {
        uint8_t PLACE, TRIES, REFUSED;
    } AT[DEVICES_MAX];
    double DP = -1;
    if (!I->THERE && SET_UP[DEVICE - 1] != 0) {
        SET_UP_SAVE(DEVICE, 0); // added again, it counts as new
    }
    if (!SETTINGS_DUE(DEVICE, I)) {
        AT[DEVICE - 1].PLACE = AT[DEVICE - 1].TRIES = AT[DEVICE - 1].REFUSED = 0;
        return false;
    }
    if (!I->GOOD || !DEVICES_COPY(DEVICE, D)) {
        return I->GOOD;
    }
    VALUE_FIND(D, "DP", &DP, NULL);
    for (int i = 0; i < SETTINGS_IN_A_SECOND && AT[DEVICE - 1].PLACE < COUNT_OF(TK_SETTINGS); i++) {
        const SETTING_t *T = &TK_SETTINGS[AT[DEVICE - 1].PLACE];
        COMMAND_t C = {.FUNCTION = 6, .ADDRESS = T->ADDRESS, .VALUE = T->VALUE};
        JSON_WHY_t WHY = {0};
        C.VALUE = T->ADDRESS == TK_SV_HIGH ? (DP == 1 ? 2000 : 200) : C.VALUE;
        bool NOT_NEEDED = T->ADDRESS == TK_SV_HIGH && DP != 0 && DP != 1; // like the first program
        bool OK = NOT_NEEDED || COMMAND_SEND(&I->SLAVE, &C, &WHY);
        AT[DEVICE - 1].TRIES++;
        if (!OK && AT[DEVICE - 1].TRIES < SETTING_TRIES) {
            return true;
        }
        if (!OK) {
            AT[DEVICE - 1].REFUSED++;
            ESP_LOGW(TAG, "device %d: setting %d not written: %s", DEVICE, T->ADDRESS, WHY.TEXT);
        }
        AT[DEVICE - 1].TRIES = 0;
        AT[DEVICE - 1].PLACE++;
    }
    if (AT[DEVICE - 1].PLACE == COUNT_OF(TK_SETTINGS)) {
        SET_UP_SAVE(DEVICE, MARK_OF(I));
        DEVICE_READ_SOON(DEVICE);
        ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: first settings written, %d not accepted", DEVICE,
                      AT[DEVICE - 1].REFUSED);
    }
    return true;
}

/* ==================== task ==================== */
/* Without a run the output stays off, also when somebody starts it at the controller. */
static void WATCH_OUTPUT(int DEVICE, RUN_t *R, const DEVICE_COPY_t *D) {
    if (!IS_ACTIVE(R) && R->OUTPUT_ORDER == ORDER_NONE && OUTPUT_NOW(D) == OUTPUT_ON) {
        R->OUTPUT_ORDER = ORDER_OFF;
        ACTIVITY_LOGF("PROFILE", "SYSTEM", "Device %d: output switched off, no profile runs", DEVICE);
    }
}

typedef struct {
    PROFILE_t P;
    DEVICE_COPY_t D;
} WORK_t;

static void DEVICE_STEP(int DEVICE, WORK_t *W, uint32_t S, bool SAVE) {
    RUN_t R;
    DEVICE_PID_t I;
    if (!DEVICE_PID_GET(DEVICE, &I) || SETTINGS_WORK(DEVICE, &I, &W->D) || !TAKE()) {
        return;
    }
    R = RUNS[DEVICE - 1];
    bool WATCH = I.GOOD && strcmp(CATEGORY_NAME(I.CATEGORY), "PID_CONTROLLER") == 0;
    bool GO = WATCH || IS_ACTIVE(&R) || R.OUTPUT_ORDER != ORDER_NONE || R.BATCH != 0;
    bool BATCH_OVER = GO && !IS_ACTIVE(&R) && R.BATCH != 0;
    for (int i = 0; BATCH_OVER && i < DEVICES_MAX; i++) {
        BATCH_OVER = !IS_ACTIVE(&RUNS[i]) || RUNS[i].BATCH != R.BATCH; // its last slave ends the batch
    }
    if (GO) {
        PROFILE_OF(&R, &W->P);
    }
    xSemaphoreGive(LOCK);
    if (!GO) {
        return;
    }
    RUN_t OLD = R;
    if (!IS_ACTIVE(&R) && (!BATCH_OVER || BATCH_END(R.BATCH, DEVICE))) {
        R.BATCH = 0;
    }
    if (DEVICES_COPY(DEVICE, &W->D)) {
        if (WATCH) {
            WATCH_OUTPUT(DEVICE, &R, &W->D);
        }
        RUN_ONE(DEVICE, &W->P, &R, &W->D, S);
    } else if (IS_ACTIVE(&R)) {
        R.STATE = RUN_STOPPED;
        R.STATUS = "THE DEVICE WAS DELETED";
    } else {
        R.OUTPUT_ORDER = ORDER_NONE;
    }
    bool MINE = false;
    if (TAKE()) {
        MINE = RUNS[DEVICE - 1].ORDER_NUMBER == R.ORDER_NUMBER;
        if (MINE) {
            RUNS[DEVICE - 1] = R;
        }
        xSemaphoreGive(LOCK);
    }
    SAVE = SAVE && R.STARTED && R.STATE == RUN_RUNNING;
    bool STEP_NEW = R.STEP != OLD.STEP || R.HOLD != OLD.HOLD || R.DELAY != OLD.DELAY || R.REACHED != OLD.REACHED;
    if (MINE && (SAVE || STEP_NEW || R.STATE != OLD.STATE || R.READY != OLD.READY || R.STARTED != OLD.STARTED)) {
        RUN_SAVE(DEVICE, &R);
    }
}

/* LOCK is taken. */
static bool TASK_NEEDED(void) {
    for (int i = 0; i < DEVICES_MAX; i++) {
        const RUN_t *R = &RUNS[i];
        if (DEVICE_PID_THERE(i + 1) || IS_ACTIVE(R) || R->OUTPUT_ORDER != ORDER_NONE || R->BATCH != 0 ||
            SET_UP[i] != 0) {
            return true;
        }
    }
    return false;
}

static bool TASK_OVER(void) {
    if (!TAKE()) {
        return false;
    }
    TASK_RUNS = TASK_NEEDED();
    bool OVER = !TASK_RUNS;
    xSemaphoreGive(LOCK);
    return OVER;
}

static void TASK(void *ARG) {
    WORK_t *W = ARG;
    int64_t LAST = esp_timer_get_time();
    int64_t SAVED = LAST;
    while (!TASK_OVER()) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        int64_t NOW = esp_timer_get_time();
        uint32_t S = (NOW - LAST) / 1000000;
        bool SAVE = NOW - SAVED >= SAVE_EVERY_S * 1000000LL;
        LAST += S * 1000000LL; // the rest counts for the next time
        SAVED = SAVE ? NOW : SAVED;
        for (int i = 1; S > 0 && i <= DEVICES_MAX; i++) {
            DEVICE_STEP(i, W, S, SAVE);
        }
    }
    ESP_LOGI(TAG, "no PID controller, the task ends");
    free(W);
    vTaskDelete(NULL);
}

/* Starts the task if something needs it. false: not enough memory, or busy. */
static bool TASK_START(void) {
    if (!TAKE()) {
        return false;
    }
    bool OK = TASK_RUNS || !TASK_NEEDED();
    if (!OK) {
        WORK_t *W = MEMORY_GET(sizeof(*W));
        OK = W != NULL && xTaskCreate(TASK, "PID", 8192, W, tskIDLE_PRIORITY + 2, NULL) == pdPASS;
        TASK_RUNS = OK;
        if (!OK) {
            free(W);
        }
    }
    xSemaphoreGive(LOCK);
    if (!OK) {
        ACTIVITY_LOG("ERROR", "SYSTEM", "PID controllers are not looked after: not enough memory");
    }
    return OK;
}

/* ==================== profiles ==================== */
static bool STEP_READ(const cJSON *O, STEP_t *T, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"TARGET", "RAMP_MIN", "HOLD_MIN"};
    double RAMP = 0, HOLD = 0;
    bool FOUND = false;
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "EACH LINE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) || !JSON_FIELD_DOUBLE(O, "TARGET", &T->TARGET, &FOUND, WHY) ||
        !JSON_FIELD_DOUBLE(O, "RAMP_MIN", &RAMP, NULL, WHY) || !JSON_FIELD_DOUBLE(O, "HOLD_MIN", &HOLD, NULL, WHY)) {
        return false;
    }
    bool RAMP_BAD = RAMP < 0 || RAMP > PROFILE_MINUTES_MAX;
    if (!FOUND || RAMP_BAD || HOLD < 0 || HOLD > PROFILE_MINUTES_MAX) {
        if (!FOUND) {
            strlcpy(WHY->TEXT, "TARGET IS MISSING", sizeof(WHY->TEXT));
        } else {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST BE FROM 0 TO %d", RAMP_BAD ? "RAMP_MIN" : "HOLD_MIN",
                     PROFILE_MINUTES_MAX);
        }
        return false;
    }
    T->RAMP_S = lround(RAMP * 60);
    T->HOLD_S = lround(HOLD * 60);
    return true;
}

static bool PROFILE_READ(const cJSON *O, PROFILE_t *P, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"NAME",   "POINT",    "ACTUAL",    "TOLERANCE", "WRITE_EVERY_S",
                                        "REPEAT", "CONTINUE", "END_VALUE", "STEPS",     "RESUME_WITHIN_MIN",
                                        "END_DELAY_MIN"};
    double DELAY = 0;
    memset(P, 0, sizeof(*P));
    strlcpy(P->POINT, "SV", sizeof(P->POINT));
    strlcpy(P->ACTUAL, "PV", sizeof(P->ACTUAL));
    P->WRITE_EVERY_S = 60; // TODO: CONFIRM
    P->REPEAT = 1;
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "THE PROFILE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    if (!JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "NAME", P->NAME, sizeof(P->NAME), true, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "POINT", P->POINT, sizeof(P->POINT), false, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "ACTUAL", P->ACTUAL, sizeof(P->ACTUAL), false, RULE_CODE, WHY) ||
        !JSON_FIELD_DOUBLE(O, "TOLERANCE", &P->TOLERANCE, NULL, WHY) ||
        !JSON_FIELD_U32(O, "WRITE_EVERY_S", 5, 3600, false, &P->WRITE_EVERY_S, WHY) ||
        !JSON_FIELD_U32(O, "REPEAT", 1, 10000, false, &P->REPEAT, WHY) ||
        !JSON_FIELD_BOOL(O, "CONTINUE", &P->CONTINUE, WHY) ||
        !JSON_FIELD_U32(O, "RESUME_WITHIN_MIN", 0, 1440, false, &P->RESUME_S, WHY) ||
        !JSON_FIELD_DOUBLE(O, "END_DELAY_MIN", &DELAY, NULL, WHY) ||
        !JSON_FIELD_DOUBLE(O, "END_VALUE", &P->END_VALUE, &P->HAS_END, WHY)) {
        return false;
    }
    if (DELAY < 0 || DELAY > PROFILE_MINUTES_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "END_DELAY_MIN MUST BE FROM 0 TO %d", PROFILE_MINUTES_MAX);
        return false;
    }
    P->END_DELAY_S = lround(DELAY * 60);
    P->RESUME_S *= 60;
    const cJSON *A = cJSON_GetObjectItemCaseSensitive(O, "STEPS");
    const cJSON *L;
    int N = cJSON_GetArraySize(A);
    if (P->NAME[0] == '\0' || P->TOLERANCE < 0) {
        strlcpy(WHY->TEXT, P->NAME[0] == '\0' ? "NAME IS EMPTY" : "TOLERANCE MUST BE 0 OR MORE", sizeof(WHY->TEXT));
        return false;
    }
    if (!cJSON_IsArray(A) || N < 1 || N > STEPS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "STEPS MUST BE A LIST OF 1 TO %d LINES", STEPS_MAX);
        return false;
    }
    uint32_t ALL_S = 0;
    cJSON_ArrayForEach(L, A) {
        STEP_t *T = &P->STEPS[P->COUNT++];
        if (!STEP_READ(L, T, WHY)) {
            return JSON_WHY_LINE("STEPS", P->COUNT, WHY);
        }
        ALL_S += T->RAMP_S + T->HOLD_S;
    }
    if (ALL_S == 0) {
        strlcpy(WHY->TEXT, "STEPS MUST BE LONGER THAN 0 MINUTES TOGETHER", sizeof(WHY->TEXT));
        return false;
    }
    P->THERE = true;
    return true;
}

static void LOAD_KEY(const char *KEY, void *ARG) {
    const char KIND = *(const char *)ARG; // 'P': profile, 'R': run, 'S': SET_UP
    int N = KEY[0] == KIND ? atoi(KEY + 1) : 0;
    if (N < 1 || N > (KIND == 'P' ? PID_PROFILES_MAX : DEVICES_MAX)) {
        return;
    }
    if (KIND == 'S') {
        DEVICE_DATA_LOAD(SPACE, KEY, &SET_UP[N - 1], sizeof(SET_UP[N - 1]));
        return;
    }
    JSON_WHY_t WHY = {"NO JSON"};
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
    if (KIND == 'R') {
        RUN_LOAD(N, O);
    } else if (O == NULL || !PROFILE_READ(O, &PROFILES[N - 1], &WHY)) {
        PROFILES[N - 1].THERE = false;
        ESP_LOGE(TAG, "profile %d is left out: %s", N, WHY.TEXT);
    }
    cJSON_Delete(O);
    free(T);
}

/* Only the start and the task for the changes come here, one after the other. */
static bool LISTS_LOAD(void) {
    if (LOADED || LOCK == NULL) {
        return LOADED;
    }
    PROFILES = MEMORY_GET(PID_PROFILES_MAX * sizeof(*PROFILES));
    RUNS = MEMORY_GET(DEVICES_MAX * sizeof(*RUNS));
    if (PROFILES == NULL || RUNS == NULL) {
        free(PROFILES);
        free(RUNS);
        PROFILES = NULL;
        RUNS = NULL;
        return false;
    }
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, "P");
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, "R");
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, "S");
    LOADED = true;
    return true;
}

/* A run or a mark is saved, so there is something to finish, also without a PID controller. */
static void WORK_KEY(const char *KEY, void *ARG) {
    bool *FOUND = ARG;
    *FOUND = *FOUND || KEY[0] == 'R' || KEY[0] == 'S';
}

esp_err_t PID_PROFILES_START(void) {
    bool WORK = false;
    LOCK = xSemaphoreCreateMutex();
    if (LOCK == NULL) {
        return ESP_ERR_NO_MEM;
    }
    DEVICE_TEXT_EACH(SPACE, WORK_KEY, &WORK);
    if (WORK) {
        return LISTS_LOAD() && TASK_START() ? ESP_OK : ESP_ERR_NO_MEM;
    }
    PID_DEVICES_CHANGED();
    return ESP_OK;
}

void PID_DEVICES_CHANGED(void) {
    bool ANY = false;
    for (int i = 1; LOCK != NULL && !ANY && i <= DEVICES_MAX; i++) {
        ANY = DEVICE_PID_THERE(i);
    }
    if (!ANY) {
        return; // before the start, or nothing to do. The task ends by itself
    }
    if (!LISTS_LOAD()) {
        ACTIVITY_LOG("ERROR", "SYSTEM", "PID controllers are not looked after: not enough memory");
        return;
    }
    TASK_START();
}

/* ==================== web: profiles ==================== */
static void PROFILE_KEY(int N, char OUT[8]) {
    snprintf(OUT, 8, "P%02u", (unsigned)N % 100);
}

static esp_err_t PROFILES_GET(httpd_req_t *req) {
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (int i = 1; i <= PID_PROFILES_MAX; i++) {
        char KEY[8];
        PROFILE_KEY(i, KEY);
        char *T = !LOADED || PROFILES[i - 1].THERE ? DEVICE_TEXT_LOAD(SPACE, KEY) : NULL;
        cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
        free(T);
        if (O != NULL) {
            cJSON_AddNumberToObject(O, "NUMBER", i);
            cJSON_AddItemToArray(A, O);
        }
    }
    cJSON_AddNumberToObject(D, "PROFILES_MAX", PID_PROFILES_MAX);
    cJSON_AddNumberToObject(D, "STEPS_MAX", STEPS_MAX);
    return DCN_API_DATA(req, D);
}

/* LOCK is taken. */
static bool IN_USE(int PROFILE) {
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (RUNS[i].PROFILE == PROFILE && IS_ACTIVE(&RUNS[i])) {
            return true;
        }
    }
    return false;
}

/* P is empty for a deleted profile. */
static void PROFILE_USE(int N, const PROFILE_t *P, const char *TEXT, DCN_ANSWER_t *A) {
    char KEY[8];
    PROFILE_KEY(N, KEY);
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    bool USED = IN_USE(N);
    esp_err_t r = USED ? ESP_OK : P->THERE ? DEVICE_TEXT_SAVE(SPACE, KEY, TEXT) : DEVICE_TEXT_DELETE(SPACE, KEY);
    if (!USED && r == ESP_OK) {
        PROFILES[N - 1] = *P;
    }
    xSemaphoreGive(LOCK);
    if (USED) {
        DCN_REFUSE(A, 409, "THIS PROFILE RUNS NOW, STOP IT FIRST");
    } else if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", DEVICE_TEXT_WHY(r));
    } else {
        A->DATA = cJSON_CreateObject();
        cJSON_AddNumberToObject(A->DATA, "NUMBER", N);
        snprintf(A->FIELDS, sizeof(A->FIELDS), "PROFILE %d", N);
        DCN_SAY(A, P->THERE ? "SAVED" : "DELETED");
    }
}

static void PROFILES_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    bool NEW = strcmp(C->METHOD, "POST") == 0;
    bool GONE = strcmp(C->METHOD, "DELETE") == 0;
    JSON_WHY_t WHY;
    int N = NEW ? 0 : atoi(C->PATH + strlen(PATH_HEAD));
    if (!LISTS_LOAD()) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    if (!NEW && (N < 1 || N > PID_PROFILES_MAX || !PROFILES[N - 1].THERE)) {
        DCN_REFUSE(A, 404, "THIS PROFILE DOES NOT EXIST");
        return;
    }
    for (int i = 0; NEW && N == 0 && i < PID_PROFILES_MAX; i++) {
        N = PROFILES[i].THERE ? 0 : i + 1;
    }
    if (N == 0) {
        DCN_REFUSE(A, 409, "AT MOST %d PROFILES", PID_PROFILES_MAX);
        return;
    }
    PROFILE_t *P = MEMORY_GET(sizeof(*P)); // empty
    char *TEXT = GONE ? NULL : cJSON_PrintUnformatted(C->BODY);
    if (P == NULL || (!GONE && TEXT == NULL)) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
    } else if (!GONE && !PROFILE_READ(C->BODY, P, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
    } else {
        A->STATUS = NEW ? 201 : 200;
        PROFILE_USE(N, P, TEXT, A);
    }
    free(TEXT);
    free(P);
}

/* ==================== web: runs ==================== */
/* The names of the first program. */
static const char *STATE_TEXT(const RUN_t *R) {
    bool POINT = R->PROFILE == 0;
    switch (R->STATE) {
    case RUN_PAUSED:
        return POINT ? "SET POINT PAUSED" : "PROFILE PAUSED";
    case RUN_DONE:
        return POINT ? "SET POINT COMPLETED" : "PROFILE COMPLETED";
    case RUN_STOPPED:
        return R->TIME_UP ? (POINT ? "SET POINT TIME UP" : "PROFILE TIME UP")
                          : (POINT ? "SET POINT DEACTIVE" : "PROFILE DEACTIVE");
    case RUN_ENDING:
        return "PROCESS END DELAY";
    default:
        break;
    }
    if (R->DELAY) {
        return "PROCESS END DELAY";
    }
    if (!R->STARTED) {
        if (!R->READY) {
            return POINT ? "SET POINT INITIALIZE" : "PRO INITIALIZE";
        }
        return POINT ? "START SET POINT" : "START PROFILE";
    }
    if (R->RESUMED && !POINT) {
        return "PROFILE RESUME";
    }
    return !POINT ? "PROFILE ACTIVE" : R->REACHED ? "SET POINT TRIGGER" : "SET POINT ACTIVE";
}

/* Time of the step and of the whole run, in seconds. */
static void TIMES_ADD(cJSON *O, const PROFILE_t *P, const RUN_t *R) {
    const STEP_t *T = &P->STEPS[R->STEP];
    uint64_t ROUND = 0, BEFORE = 0;
    uint32_t STEP_ALL = R->DELAY ? P->END_DELAY_S : T->RAMP_S + T->HOLD_S;
    for (int i = 0; i < P->COUNT; i++) {
        uint32_t LENGTH = P->STEPS[i].RAMP_S + P->STEPS[i].HOLD_S;
        ROUND += LENGTH;
        BEFORE += i < R->STEP ? LENGTH : 0;
    }
    uint64_t ALL = ROUND * P->REPEAT + P->END_DELAY_S;
    uint32_t STEP = R->SECONDS + (R->HOLD && !R->DELAY ? T->RAMP_S : 0);
    STEP = STEP > STEP_ALL && STEP_ALL > 0 ? STEP_ALL : STEP;
    uint64_t DONE = R->DELAY ? ROUND * P->REPEAT + STEP : ROUND * R->ROUND + BEFORE + STEP;
    bool OVER = R->STATE == RUN_DONE || R->STATE == RUN_ENDING;
    cJSON_AddNumberToObject(O, "STEP_S", OVER ? STEP_ALL : STEP);
    cJSON_AddNumberToObject(O, "STEP_ALL_S", STEP_ALL);
    cJSON_AddNumberToObject(O, "RUN_S", OVER ? ALL : DONE);
    cJSON_AddNumberToObject(O, "RUN_ALL_S", ALL);
    cJSON_AddNumberToObject(O, "PAUSED_S", R->PAUSED_S);
}

static cJSON *RUN_JSON(int DEVICE, const PROFILE_t *P, const RUN_t *R) {
    static const char *const OUTPUTS[] = {"NONE", "UNKNOWN", "OFF", "ON"};
    const STEP_t *T = &P->STEPS[R->STEP];
    uint32_t LENGTH = R->DELAY ? P->END_DELAY_S : R->HOLD ? T->HOLD_S : T->RAMP_S;
    bool RAMP = IS_ACTIVE(R) && R->HAS_FROM && !R->HOLD && !R->DELAY && T->RAMP_S > 0;
    double RATE = RAMP ? RATE_OF(T->TARGET - R->FROM, T->RAMP_S) : 0;
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "DEVICE", DEVICE);
    cJSON_AddNumberToObject(O, "PROFILE", R->PROFILE);
    cJSON_AddStringToObject(O, "PROFILE_NAME", P->NAME);
    cJSON_AddStringToObject(O, "STATE", STATES[R->STATE]);
    cJSON_AddStringToObject(O, "TEXT", STATE_TEXT(R));
    cJSON_AddStringToObject(O, "STATUS", R->STATUS != NULL ? R->STATUS : "");
    cJSON_AddStringToObject(O, "ERROR", R->ERROR);
    cJSON_AddStringToObject(O, "OUTPUT", OUTPUTS[R->OUTPUT]);
    cJSON_AddBoolToObject(O, "STARTED", R->STARTED);
    cJSON_AddBoolToObject(O, "DELAY", R->DELAY);
    cJSON_AddNumberToObject(O, "BATCH", R->BATCH);
    cJSON_AddNumberToObject(O, "STEP", R->STEP + 1);
    cJSON_AddNumberToObject(O, "STEPS", P->COUNT);
    cJSON_AddNumberToObject(O, "ROUND", R->ROUND + 1);
    cJSON_AddNumberToObject(O, "ROUNDS", P->REPEAT);
    cJSON_AddNumberToObject(O, "SECONDS", R->SECONDS);
    cJSON_AddNumberToObject(O, "SECONDS_LEFT", LENGTH > R->SECONDS ? LENGTH - R->SECONDS : 0);
    TIMES_ADD(O, P, R);
    cJSON_AddNumberToObject(O, "TARGET", T->TARGET);
    cJSON_AddNumberToObject(O, "RAMP_UP", T->TARGET >= R->FROM ? RATE : 0);
    cJSON_AddNumberToObject(O, "RAMP_DOWN", T->TARGET < R->FROM ? RATE : 0);
    if (R->HAS_WRITTEN) {
        cJSON_AddNumberToObject(O, "SET_VALUE", R->WRITTEN);
    } else {
        cJSON_AddNullToObject(O, "SET_VALUE");
    }
    return O;
}

static esp_err_t RUNS_GET(httpd_req_t *req) {
    PROFILE_t *P = MEMORY_GET(sizeof(*P));
    if (P == NULL || !TAKE()) {
        free(P);
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (int i = 0; LOADED && i < DEVICES_MAX; i++) {
        if (RUNS[i].STATE != RUN_NONE) {
            PROFILE_OF(&RUNS[i], P);
            cJSON_AddItemToArray(A, RUN_JSON(i + 1, P, &RUNS[i]));
        }
    }
    xSemaphoreGive(LOCK);
    free(P);
    return DCN_API_DATA(req, D);
}

/* false: a set value of the profile is outside the limits of the template or of the controller itself. */
static bool TARGETS_FIT(const DEVICE_COPY_t *D, const PROFILE_t *P) {
    const POINT_t *X = WRITABLE(D, P->POINT);
    double LOW = X->MIN, HIGH = X->MAX, V = 0;
    LOW = VALUE_FIND(D, "SV_LOW", &V, NULL) && V > LOW ? V : LOW;
    HIGH = VALUE_FIND(D, "SV_HIGH", &V, NULL) && V < HIGH && V > LOW ? V : HIGH;
    for (int i = 0; i < P->COUNT; i++) {
        if (P->STEPS[i].TARGET < LOW || P->STEPS[i].TARGET > HIGH) {
            return false;
        }
    }
    return true;
}

/* NULL: the values of the profile are there and one can be written. */
static const char *START_REFUSED(int DEVICE, const PROFILE_t *P) {
    DEVICE_COPY_t *D = MEMORY_GET(sizeof(*D));
    const char *WHY = "THIS DEVICE DOES NOT EXIST";
    if (D == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    if (DEVICES_COPY(DEVICE, D)) {
        bool ACTUAL = false;
        DEVICE_PID_t I;
        for (int i = 0; i < D->COUNT; i++) {
            ACTUAL = ACTUAL || (D->POINTS[i].USED && strcasecmp(D->POINTS[i].NAME, P->ACTUAL) == 0);
        }
        WHY = D->STATE == DEVICE_OFF           ? "THIS DEVICE IS SWITCHED OFF"
              : WRITABLE(D, P->POINT) == NULL  ? "THIS DEVICE HAS NO SET VALUE WITH THE NAME IN THE PROFILE"
              : !ACTUAL                        ? "THIS DEVICE HAS NO ACTUAL VALUE WITH THE NAME IN THE PROFILE"
              : DEVICE_PID_GET(DEVICE, &I) && SETTINGS_DUE(DEVICE, &I)
                  ? "THE CONTROLLER GETS ITS FIRST SETTINGS, TRY AGAIN IN 10 S"
              : !TARGETS_FIT(D, P)             ? "A SET VALUE IS OUTSIDE THE LIMITS OF THE CONTROLLER"
                                               : NULL;
    }
    free(D);
    return WHY;
}

/* LOCK is taken. NEW is the run for START. NULL: the order fits the state. */
static const char *ORDER_USE(RUN_t *R, int ACTION, const RUN_t *NEW) {
    bool RUNS_NOW = R->STATE == RUN_RUNNING || R->STATE == RUN_ENDING;
    bool SWITCHED = R->OUTPUT != OUTPUT_NONE; // the state follows the output
    switch (ACTION) {
    case 0:
        if (IS_ACTIVE(R)) {
            return "A PROFILE RUNS ON THIS DEVICE, STOP IT FIRST";
        }
        if (NEW->PROFILE > 0 && !PROFILES[NEW->PROFILE - 1].THERE) {
            return "THIS PROFILE DOES NOT EXIST";
        }
        *R = *NEW;
        break;
    case 1:
        if (!RUNS_NOW || (SWITCHED && !R->STARTED)) {
            return "NO PROFILE RUNS ON THIS DEVICE";
        }
        R->OUTPUT_ORDER = SWITCHED ? ORDER_OFF : ORDER_NONE;
        R->STATE = SWITCHED ? R->STATE : RUN_PAUSED;
        R->STATUS = "PAUSED BY A USER";
        break;
    case 2:
        if (SWITCHED && R->STATE == RUN_RUNNING && !R->STARTED && !R->READY) {
            return "THE FIRST SET VALUE IS NOT IN THE CONTROLLER YET, TRY AGAIN";
        }
        if (R->STATE != RUN_PAUSED && !(SWITCHED && R->STATE == RUN_RUNNING && !R->STARTED)) {
            return "NO PROFILE IS PAUSED ON THIS DEVICE";
        }
        R->OUTPUT_ORDER = SWITCHED ? ORDER_ON : ORDER_NONE;
        R->STATE = SWITCHED ? R->STATE : RUN_RUNNING;
        break;
    case 3:
        if (R->STATE != RUN_RUNNING || !R->STARTED || R->DELAY) {
            return "NO PROFILE RUNS ON THIS DEVICE";
        }
        R->FROM = R->PROFILE > 0 ? PROFILES[R->PROFILE - 1].STEPS[R->STEP].TARGET : R->POINT_VALUE;
        if (R->PROFILE > 0) {
            NEXT_STEP(&PROFILES[R->PROFILE - 1], R);
        } else {
            R->STATE = RUN_ENDING;
        }
        break;
    default:
        if (!IS_ACTIVE(R)) {
            return "NO PROFILE RUNS ON THIS DEVICE";
        }
        R->STATE = RUN_STOPPED;
        R->OUTPUT_ORDER = SWITCHED ? ORDER_OFF : ORDER_NONE;
        R->STATUS = "STOPPED BY A USER, THE LAST SET VALUE STAYS";
        break;
    }
    R->WAIT_S = 0;
    R->ORDER_NUMBER = ++ORDERS;
    return NULL;
}

/* The new run for START: a saved profile, or only a set point. */
static bool START_READ(const cJSON *O, RUN_t *R, JSON_WHY_t *WHY) {
    int PROFILE = 0, BATCH = 0;
    uint32_t WITHIN = SET_POINT_UP_MIN;
    double HOLD = 0;
    bool POINT = false;
    if (!JSON_FIELD_DOUBLE(O, "SET_POINT", &R->POINT_VALUE, &POINT, WHY) ||
        !JSON_FIELD_INT(O, "PROFILE", 1, PID_PROFILES_MAX, !POINT, &PROFILE, WHY) ||
        !JSON_FIELD_DOUBLE(O, "HOLD_MIN", &HOLD, NULL, WHY) ||
        !JSON_FIELD_U32(O, "RESUME_WITHIN_MIN", 0, 1440, false, &WITHIN, WHY) ||
        !JSON_FIELD_INT(O, "BATCH", 1, BATCHES_MAX, false, &BATCH, WHY)) {
        return false;
    }
    if (POINT && (PROFILE > 0 || HOLD < 0 || HOLD > PROFILE_MINUTES_MAX)) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT),
                 PROFILE > 0 ? "PROFILE MUST BE LEFT OUT WITH SET_POINT" : "HOLD_MIN MUST BE FROM 0 TO %d",
                 PROFILE_MINUTES_MAX);
        return false;
    }
    R->STATE = RUN_RUNNING;
    R->PROFILE = PROFILE;
    R->BATCH = BATCH;
    R->POINT_HOLD_S = lround(HOLD * 60);
    R->POINT_UP_S = WITHIN * 60;
    R->STATUS = "STARTED";
    return true;
}

static void RUNS_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"DEVICE",    "ACTION",   "PROFILE",
                                        "SET_POINT", "HOLD_MIN", "RESUME_WITHIN_MIN", "BATCH"};
    static const char *const ACTIONS[] = {"START", "PAUSE", "CONTINUE", "SKIP", "STOP"};
    JSON_WHY_t E;
    int DEVICE = 0, ACTION = -1;
    RUN_t R = {0};
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &E) ||
        !JSON_FIELD_INT(C->BODY, "DEVICE", 1, DEVICES_MAX, true, &DEVICE, &E) ||
        !JSON_FIELD_CHOICE(C->BODY, "ACTION", ACTIONS, COUNT_OF(ACTIONS), &ACTION, &E) ||
        (ACTION == 0 && !START_READ(C->BODY, &R, &E))) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
        return;
    }
    if (ACTION < 0) {
        DCN_REFUSE(A, 400, "ACTION IS MISSING");
        return;
    }
    PROFILE_t *P = MEMORY_GET(sizeof(*P));
    if (P == NULL || !LISTS_LOAD()) {
        free(P);
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    PROFILE_OF(&R, P); // only the web server changes PROFILES
    const char *WHY = ACTION == 0 && P->THERE ? START_REFUSED(DEVICE, P) : NULL;
    free(P);
    if (WHY == NULL && !TAKE()) {
        WHY = "BUSY, TRY AGAIN";
    } else if (WHY == NULL) {
        WHY = ORDER_USE(&RUNS[DEVICE - 1], ACTION, &R);
        R = RUNS[DEVICE - 1];
        xSemaphoreGive(LOCK);
    }
    if (WHY != NULL) {
        DCN_REFUSE(A, 409, "%s", WHY);
        return;
    }
    RUN_SAVE(DEVICE, &R);
    if (!TASK_START()) { // after a restart it goes on
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY, RESTART THE DEVICE");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "DEVICE %d %s", DEVICE, ACTIONS[ACTION]);
    DCN_SAY(A, "DONE");
}

void PID_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/pid/profiles",
         .PLACE = "PROFILES",
         .GET = PROFILES_GET,
         .APPLY = PROFILES_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_PID},
        {.URI = "/pid/profiles/*",
         .PLACE = "PROFILES",
         .APPLY = PROFILES_APPLY,
         .METHODS = DCN_PUT | DCN_DELETE,
         .MODULE = MODULE_PID},
        {.URI = "/pid/runs",
         .PLACE = "PROFILES",
         .GET = RUNS_GET,
         .APPLY = RUNS_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_PID,
         .RIGHT = RIGHT_CONTROL,
         .ALSO = {MODULE_DEVICES}},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
