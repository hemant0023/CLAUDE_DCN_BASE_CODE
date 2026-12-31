/*
 * PUMP_LOGIC.c - see PUMP_LOGIC.h
 *
 * CHANGE 2026-12-29: from PUMP_CONTROL.c and PUMP_ULTRASONIC.c of the old project, with settings instead of fixed
 * values, and levels as whole numbers of 0.01 ft.
 * REASON: every value can be changed on the web page, and the rules can be checked without a board.
 */
#include "PUMP_LOGIC.h"

#include <math.h>
#include <stdio.h>

#define NO(...)                                                                                                        \
    do {                                                                                                               \
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), __VA_ARGS__);                                                           \
        return false;                                                                                                  \
    } while (0)
#define FT(LEVEL) ((LEVEL) / 100.0)

/* ==================== settings ==================== */
/* C12 to C14 are the lamps of the network and of the start. */
static bool PIN_CLAIM(uint32_t *USED, uint8_t PIN, const char *NAME, JSON_WHY_t *WHY) {
    if (PIN < 1 || PIN > 16) {
        NO("%s MUST BE FROM 1 TO 16", NAME);
    }
    if (PIN >= 12 && PIN <= 14) {
        NO("%s MUST NOT BE 12, 13 OR 14, THE STATUS LAMPS USE THEM", NAME);
    }
    if (*USED >> PIN & 1) {
        NO("%s MUST NOT USE C%d, IT IS USED TWICE", NAME, PIN);
    }
    *USED |= 1UL << PIN;
    return true;
}

static bool PINS_GOOD(const WATER_SET_t *S, JSON_WHY_t *WHY) {
    uint32_t USED = 0;
    if (!PIN_CLAIM(&USED, S->SELECTOR_MANUAL_PIN, "SELECTOR_MANUAL_PIN", WHY) ||
        !PIN_CLAIM(&USED, S->SELECTOR_AUTO_PIN, "SELECTOR_AUTO_PIN", WHY) ||
        !PIN_CLAIM(&USED, S->ALARM_PIN, "ALARM_PIN", WHY)) {
        return false;
    }
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        if (!PIN_CLAIM(&USED, S->SENSOR_PINS[i], "SENSOR_PINS", WHY)) {
            return false;
        }
    }
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        bool NO_SWITCH = S->HARDWIRED_MANUAL && S->SWITCH_PINS[i] == 0;
        if (!PIN_CLAIM(&USED, S->RELAY_PINS[i], "RELAY_PINS", WHY) ||
            (!NO_SWITCH && !PIN_CLAIM(&USED, S->SWITCH_PINS[i], "SWITCH_PINS", WHY))) {
            return false;
        }
    }
    return true;
}

static bool MOTORS_GOOD(const WATER_SET_t *S, JSON_WHY_t *WHY) {
    int LAST_SENSOR = 1, LAST_OFF = 0;
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        int SENSOR = S->ON_SENSORS[i], OFF = S->OFF_LEVELS[i];
        if (SENSOR <= LAST_SENSOR || SENSOR > S->SENSOR_COUNT) {
            NO("ON_SENSORS MUST RISE FROM MOTOR TO MOTOR, FROM 2 TO %d", S->SENSOR_COUNT);
        }
        int ON = S->SENSOR_LEVELS[SENSOR - 1];
        if (OFF < S->SENSOR_LEVELS[0] || OFF > ON || (i > 0 && (OFF >= ON || OFF <= LAST_OFF))) {
            NO("OFF_LEVELS OF MOTOR %d MUST BE ABOVE THE MOTOR BEFORE AND BELOW ITS SENSOR AT %.2f ft", i + 1, FT(ON));
        }
        LAST_SENSOR = SENSOR;
        LAST_OFF = OFF;
    }
    return true;
}

static bool ULTRASONIC_GOOD(const WATER_SET_t *S, JSON_WHY_t *WHY) {
    if (S->MIN_VALID_SAMPLES > S->SAMPLE_COUNT || S->MIN_VALID_SAMPLES <= S->SAMPLE_COUNT / 2) {
        NO("MIN_VALID_SAMPLES MUST BE MORE THAN HALF OF SAMPLE_COUNT");
    }
    if (S->LEVEL_TIMEOUT_S * 1000 <= S->SAMPLE_COUNT * (PUMP_SAMPLE_EVERY_MS + PUMP_ECHO_WAIT_MS)) {
        NO("LEVEL_TIMEOUT_S IS TOO SHORT FOR %d SAMPLES", S->SAMPLE_COUNT);
    }
    /* Also when the tank is full, the water must be far enough from the sensor. */
    if ((S->SENSOR_HEIGHT - S->MAX_LEVEL) / 100.0f * PUMP_CM_PER_FOOT < PUMP_MIN_DISTANCE_CM ||
        S->SENSOR_HEIGHT / 100.0f * PUMP_CM_PER_FOOT > PUMP_MAX_DISTANCE_CM) {
        NO("SENSOR_HEIGHT MUST BE AT LEAST 0.83 ft ABOVE MAX_LEVEL AND AT MOST 19.68 ft");
    }
    return true;
}

bool PUMP_LevelsCheck(const WATER_SET_t *S, JSON_WHY_t *WHY) {
    int BEFORE = 0;
    if (!PINS_GOOD(S, WHY)) {
        return false;
    }
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        if (S->SENSOR_LEVELS[i] <= BEFORE) {
            NO("SENSOR_LEVELS MUST RISE FROM SENSOR TO SENSOR");
        }
        BEFORE = S->SENSOR_LEVELS[i];
    }
    if (S->HIGH_LEVEL < BEFORE) {
        NO("HIGH_LEVEL MUST NOT BE BELOW THE HIGHEST SENSOR, %.2f ft", FT(BEFORE));
    }
    if (S->CRITICAL_LEVEL <= S->HIGH_LEVEL) {
        NO("CRITICAL_LEVEL MUST BE ABOVE HIGH_LEVEL");
    }
    if (S->MAX_LEVEL < S->CRITICAL_LEVEL) {
        NO("MAX_LEVEL MUST NOT BE BELOW CRITICAL_LEVEL");
    }
    return MOTORS_GOOD(S, WHY) && (S->LEVEL_FROM != LEVEL_FROM_ULTRASONIC || ULTRASONIC_GOOD(S, WHY));
}

/* ==================== state ==================== */
void PUMP_SelectMode(PUMP_STATUS_t *P, bool MANUAL, bool AUTOMATIC, bool SETTLED) {
    P->SELECTOR_MANUAL = MANUAL;
    P->SELECTOR_AUTO = AUTOMATIC;
    P->SELECTOR_ERROR = MANUAL && AUTOMATIC;
    P->OFF = !SETTLED || P->SELECTOR_ERROR || (!MANUAL && !AUTOMATIC);
    P->MANUAL = !P->OFF && MANUAL;
}

const char *const PUMP_CHOICE_TEXT[PUMP_CHOICES] = {"SELECTOR", "AUTO", "MANUAL", "REMOTE", "OFF"};

/* REMOTE is MANUAL without the switches: only orders of the web page count. With HARDWIRED_MANUAL the switches at the
 * panel are wired to the motors, so nothing can be chosen while the panel is on MANUAL.
 * OFF at the panel stops AUTO and MANUAL, the web page can still switch the motors there: that place is REMOTE. */
void PUMP_Choose(const WATER_SET_t *S, PUMP_STATUS_t *P, PUMP_CHOICE_t CHOICE, bool REMOTE_AT_OFF) {
    P->CHOICE = PUMP_BY_PANEL;
    if (P->OFF && REMOTE_AT_OFF && !P->SELECTOR_MANUAL && !P->SELECTOR_AUTO) {
        CHOICE = CHOICE == PUMP_BY_OFF ? PUMP_BY_OFF : PUMP_BY_REMOTE;
    } else if (P->OFF || (S->HARDWIRED_MANUAL && (P->MANUAL || CHOICE == PUMP_BY_MANUAL))) {
        return;
    }
    P->CHOICE = CHOICE;
    if (CHOICE != PUMP_BY_PANEL) {
        P->OFF = CHOICE == PUMP_BY_OFF;
        P->MANUAL = CHOICE == PUMP_BY_MANUAL || CHOICE == PUMP_BY_REMOTE;
    }
}

/* A wet sensor needs all sensors below it to be wet too. */
static bool SENSOR_ORDER_WRONG(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    bool LOWER_WET = true;
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        if (P->SENSOR[i] && !LOWER_WET) {
            return true;
        }
        LOWER_WET = LOWER_WET && P->SENSOR[i];
    }
    return false;
}

static bool MISMATCH(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    if (!P->LEVEL_VALID || !P->FLOAT_READY) {
        return false;
    }
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        if (P->SENSOR[i] ? P->LEVEL < S->SENSOR_LEVELS[i] - S->MISMATCH_LEVEL
                         : P->LEVEL > S->SENSOR_LEVELS[i] + S->MISMATCH_LEVEL) {
            return true;
        }
    }
    return false;
}

void PUMP_CheckLevel(const WATER_SET_t *S, PUMP_STATUS_t *P) {
    P->SENSOR_ERROR = P->FLOAT_READY && SENSOR_ORDER_WRONG(S, P);
    P->LEVEL_MISMATCH = S->SOURCE == PUMP_COMBINED && MISMATCH(S, P);
    /* Sensor 1 protects the pumps against running dry. */
    P->LEVEL_TOO_LOW = S->SOURCE != PUMP_ULTRASONIC_ONLY && !P->SENSOR[0];
    /* With FLOAT_ONLY a wrong measurement cannot stop a motor. */
    if (S->SOURCE != PUMP_FLOAT_ONLY && P->LEVEL_VALID && P->LEVEL < S->SENSOR_LEVELS[0]) {
        P->LEVEL_TOO_LOW = true;
    }
    P->LEVEL_TOO_HIGH = P->LEVEL_VALID && P->LEVEL >= S->HIGH_LEVEL;
    P->CRITICAL_LEVEL = P->LEVEL_VALID && P->LEVEL >= S->CRITICAL_LEVEL;
}

bool PUMP_Allowed(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    if (!P->INPUT_READY || P->OFF || P->SELECTOR_ERROR || P->IO_ERROR || P->INTERLOCK_ERROR) {
        return false;
    }
    /* Nobody stands at the pump in REMOTE, so it does not run dry. TODO: CONFIRM */
    if (P->CHOICE == PUMP_BY_REMOTE) {
        return !P->LEVEL_TOO_LOW;
    }
    /* MANUAL does not look at the water level. The safety chain of the plant must protect the pumps there. */
    if (P->MANUAL) {
        return !S->HARDWIRED_MANUAL;
    }
    if (P->LEVEL_TOO_LOW || (S->SOURCE != PUMP_ULTRASONIC_ONLY && !P->FLOAT_READY)) {
        return false;
    }
    switch (S->SOURCE) {
    case PUMP_FLOAT_ONLY:
        return !P->SENSOR_ERROR;
    case PUMP_ULTRASONIC_ONLY:
        return P->LEVEL_VALID;
    case PUMP_COMBINED:
        return !P->SENSOR_ERROR && P->LEVEL_VALID && !P->LEVEL_MISMATCH;
    default:
        return false;
    }
}

bool PUMP_Alarm(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    bool FLOAT_ERROR = S->SOURCE != PUMP_ULTRASONIC_ONLY && P->SENSOR_ERROR;
    bool NO_LEVEL = S->SOURCE != PUMP_FLOAT_ONLY && !P->LEVEL_VALID;
    return P->SELECTOR_ERROR || P->IO_ERROR || FLOAT_ERROR || NO_LEVEL || P->LEVEL_MISMATCH || P->INTERLOCK_ERROR ||
           P->LEVEL_TOO_HIGH ||
           (P->MANUAL && P->CHOICE != PUMP_BY_REMOTE && P->LEVEL_TOO_LOW); // in MANUAL only a warning
}

PUMP_ERROR_t PUMP_Error(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    if (P->IO_ERROR) {
        return PUMP_IO_ERROR;
    }
    if (P->SELECTOR_ERROR) {
        return PUMP_SELECTOR_FAULT;
    }
    if (P->INTERLOCK_ERROR) {
        return PUMP_SAFETY_OPEN;
    }
    if (!P->INPUT_READY) {
        return PUMP_WAITING_FOR_INPUT;
    }
    if (S->SOURCE != PUMP_ULTRASONIC_ONLY && P->SENSOR_ERROR) {
        return PUMP_FLOAT_ORDER;
    }
    if (P->LEVEL_MISMATCH) {
        return PUMP_LEVEL_MISMATCH;
    }
    if (P->CRITICAL_LEVEL) {
        return PUMP_CRITICAL_LEVEL;
    }
    if (P->LEVEL_TOO_HIGH) {
        return PUMP_HIGH_LEVEL;
    }
    if (S->SOURCE != PUMP_FLOAT_ONLY && !P->LEVEL_VALID) {
        return PUMP_NO_LEVEL;
    }
    return P->LEVEL_TOO_LOW ? PUMP_LOW_LEVEL : PUMP_NORMAL;
}

/* At most 20 characters, for the screen. */
const char *PUMP_ErrorText(PUMP_ERROR_t ERROR) {
    static const char *const TEXTS[PUMP_ERROR_COUNT] = {
        "NORMAL",         "TCA I2C ERROR",  "SELECTOR FAULT", "SAFETY INTERLOCK", "WAITING FOR INPUT", "FLOAT SEQUENCE",
        "LEVEL MISMATCH", "CRITICAL LEVEL", "HIGH LEVEL",     "LEVEL NOT VALID",  "LOW LEVEL",
    };
    return ERROR < PUMP_ERROR_COUNT ? TEXTS[ERROR] : "UNKNOWN";
}

const char *PUMP_ModeText(const WATER_SET_t *S, const PUMP_STATUS_t *P) {
    if (P->IO_ERROR) {
        return "UNKNOWN";
    }
    if (P->SELECTOR_ERROR) {
        return "FAULT";
    }
    if (P->OFF || !P->INPUT_READY) {
        return "OFF";
    }
    if (P->CHOICE == PUMP_BY_REMOTE) {
        return "REMOTE";
    }
    if (P->MANUAL) {
        return S->HARDWIRED_MANUAL ? "MANUAL_HW" : "MANUAL";
    }
    return "AUTO";
}

/* ==================== motors ==================== */
void PUMP_AutoControl(const WATER_SET_t *S, const PUMP_STATUS_t *P, bool DEMAND[PUMP_MAX_MOTORS]) {
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        int SENSOR = S->ON_SENSORS[i] - 1;
        if (S->SOURCE == PUMP_FLOAT_ONLY) {
            bool WET = true;
            for (int k = 0; k <= SENSOR; k++) {
                WET = WET && P->SENSOR[k];
            }
            DEMAND[i] = WET;
        } else {
            /* The first motor stops below its level, the others at it. Between ON and OFF nothing changes. */
            bool OFF = i == 0 ? P->LEVEL < S->OFF_LEVELS[i] : P->LEVEL <= S->OFF_LEVELS[i];
            bool FLOAT_WET = S->SOURCE != PUMP_COMBINED || P->SENSOR[SENSOR];
            if (FLOAT_WET && P->LEVEL >= S->SENSOR_LEVELS[SENSOR]) {
                DEMAND[i] = true;
            } else if (OFF) {
                DEMAND[i] = false;
            }
        }
        if (i > 0 && !DEMAND[i - 1]) {
            DEMAND[i] = false;
        }
    }
}

/* After a start, a change of the mode or a fault a switch must be off once before it can start its motor. */
void PUMP_ManualControl(const WATER_SET_t *S, const PUMP_STATUS_t *P, PUMP_PLAN_t *L) {
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        if (!P->SWITCH[i]) {
            L->ARMED[i] = true;
        }
        L->DEMAND[i] = P->SWITCH[i] && L->ARMED[i];
    }
}

void PUMP_NextMotors(const WATER_SET_t *S, const PUMP_STATUS_t *P, PUMP_PLAN_t *L, uint64_t NOW,
                     bool NEXT[PUMP_MAX_MOTORS]) {
    for (int i = 0; i < PUMP_MAX_MOTORS; i++) {
        NEXT[i] = P->MOTOR[i] && L->DEMAND[i];
        if (P->MOTOR[i] && !NEXT[i]) {
            L->LAST_STOP[i] = NOW;
        }
    }
    if (L->LAST_START != 0 && NOW - L->LAST_START < S->START_GAP_S * 1000ULL) {
        return;
    }
    bool LOWER_RUN = true; // in AUTO a motor needs all motors before it
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        if (L->DEMAND[i] && !NEXT[i] && (P->MANUAL || LOWER_RUN) && NOW - L->LAST_STOP[i] >= S->MIN_OFF_S * 1000ULL) {
            NEXT[i] = true;
            L->LAST_START = NOW;
            return;
        }
        LOWER_RUN = LOWER_RUN && NEXT[i];
    }
}

/* ==================== ultrasonic sensor ==================== */
static bool DISTANCE_GOOD(float CM) {
    return isfinite(CM) && CM >= PUMP_MIN_DISTANCE_CM && CM <= PUMP_MAX_DISTANCE_CM;
}

/* m/s and microseconds to cm, divided by 2 because the sound goes there and back. */
bool PUMP_PulseToDistance(const WATER_SET_t *S, int64_t PULSE_US, float *CM) {
    *CM = (float)PULSE_US * S->SOUND_SPEED / 20000.0f;
    return PULSE_US > 0 && DISTANCE_GOOD(*CM);
}

/* The mean of the samples near the middle one. */
bool PUMP_FilterSamples(const WATER_SET_t *S, float *SAMPLES, unsigned COUNT, float *CM) {
    if (COUNT == 0 || COUNT < S->MIN_VALID_SAMPLES || COUNT > PUMP_SAMPLES_MAX) {
        return false;
    }
    for (unsigned i = 1; i < COUNT; i++) {
        float V = SAMPLES[i];
        unsigned k = i;
        for (; k > 0 && SAMPLES[k - 1] > V; k--) {
            SAMPLES[k] = SAMPLES[k - 1];
        }
        SAMPLES[k] = V;
    }
    float MIDDLE = COUNT % 2 ? SAMPLES[COUNT / 2] : (SAMPLES[COUNT / 2 - 1] + SAMPLES[COUNT / 2]) / 2.0f;
    float SUM = 0;
    unsigned KEPT = 0;
    for (unsigned i = 0; i < COUNT; i++) {
        if (DISTANCE_GOOD(SAMPLES[i]) && fabsf(SAMPLES[i] - MIDDLE) <= S->OUTLIER_CM) {
            SUM += SAMPLES[i];
            KEPT++;
        }
    }
    if (KEPT == 0 || KEPT < S->MIN_VALID_SAMPLES) {
        return false;
    }
    *CM = SUM / KEPT;
    return true;
}

bool PUMP_DistanceToLevel(const WATER_SET_t *S, float CM, int32_t *LEVEL) {
    if (!DISTANCE_GOOD(CM)) {
        return false;
    }
    *LEVEL = lroundf(S->SENSOR_HEIGHT - CM / PUMP_CM_PER_FOOT * 100.0f);
    return *LEVEL >= 0 && *LEVEL <= S->MAX_LEVEL;
}
