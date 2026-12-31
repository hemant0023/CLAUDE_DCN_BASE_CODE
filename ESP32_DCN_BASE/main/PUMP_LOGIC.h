/*
 * PUMP_LOGIC.h
 *
 * Water controller: the decisions. Which motor may run and when, from the inputs, the level and the settings. No pins,
 * no tasks and no waiting here, so the rules can be checked on a computer. The rules are those of the old project.
 * All levels are in 0.01 ft, as in the settings.
 */
#ifndef MAIN_PUMP_LOGIC_H_
#define MAIN_PUMP_LOGIC_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "JSON_HELPER.h"
#include "SETTINGS_TOPICS.h"

#define PUMP_MIN_DISTANCE_CM 25.0f // the ultrasonic sensor sees nothing that is nearer
#define PUMP_MAX_DISTANCE_CM 600.0f
#define PUMP_CM_PER_FOOT 30.48f
#define PUMP_SAMPLES_MAX 15
#define PUMP_SAMPLE_EVERY_MS 80
#define PUMP_ECHO_WAIT_MS 65

/* The selector as it was chosen on the web page. PUMP_BY_PANEL: nothing chosen, the selector at the panel counts.
 * Saved by its text, so the order may change. */
typedef enum { PUMP_BY_PANEL, PUMP_BY_AUTO, PUMP_BY_MANUAL, PUMP_BY_REMOTE, PUMP_BY_OFF, PUMP_CHOICES } PUMP_CHOICE_t;
extern const char *const PUMP_CHOICE_TEXT[PUMP_CHOICES];

typedef struct {
    bool SENSOR[PUMP_MAX_SENSORS];
    bool SWITCH[PUMP_MAX_MOTORS]; // manual switches
    bool MOTOR[PUMP_MAX_MOTORS];  // the relays, not an answer of the motor
    bool MANUAL, OFF, SELECTOR_MANUAL, SELECTOR_AUTO, SELECTOR_ERROR, REMOTE;
    bool FLOAT_READY, INPUT_READY, OUTPUT_KNOWN;
    bool IO_ERROR, SENSOR_ERROR, LEVEL_MISMATCH, INTERLOCK_ERROR;
    bool LEVEL_VALID, LEVEL_TOO_LOW, LEVEL_TOO_HIGH, CRITICAL_LEVEL;
    int32_t LEVEL;
    float DISTANCE_CM; // NAN: not measured
    PUMP_CHOICE_t CHOICE; // the choice of the web page that counts now
} PUMP_STATUS_t;

/* What the motors shall do, and the times that a start must wait for. All times in ms since the start. */
typedef struct {
    bool DEMAND[PUMP_MAX_MOTORS];
    bool ARMED[PUMP_MAX_MOTORS]; // the manual switch was off since the last change
    uint64_t LAST_STOP[PUMP_MAX_MOTORS];
    uint64_t LAST_START; // 0: none yet
} PUMP_PLAN_t;

/* The first error, 0: everything is good. The same number goes to the data log, so add new ones only at the end. */
typedef enum {
    PUMP_NORMAL,
    PUMP_IO_ERROR,
    PUMP_SELECTOR_FAULT,
    PUMP_SAFETY_OPEN,
    PUMP_WAITING_FOR_INPUT,
    PUMP_FLOAT_ORDER,
    PUMP_LEVEL_MISMATCH,
    PUMP_CRITICAL_LEVEL,
    PUMP_HIGH_LEVEL,
    PUMP_NO_LEVEL,
    PUMP_LOW_LEVEL,
    PUMP_ERROR_COUNT
} PUMP_ERROR_t;

/* The rules between the settings, without the pins of the chip. false: WHY has the reason. */
bool PUMP_LevelsCheck(const WATER_SET_t *S, JSON_WHY_t *WHY);

void PUMP_SelectMode(PUMP_STATUS_t *P, bool MANUAL, bool AUTOMATIC, bool SETTLED);
/* The choice of the web page, after PUMP_SelectMode. A fault or a moving selector at the panel always wins.
 * REMOTE_AT_OFF: the selector stands at OFF and the web page may switch motors then. */
void PUMP_Choose(const WATER_SET_t *S, PUMP_STATUS_t *P, PUMP_CHOICE_t CHOICE, bool REMOTE_AT_OFF);
void PUMP_CheckLevel(const WATER_SET_t *S, PUMP_STATUS_t *P);
bool PUMP_Allowed(const WATER_SET_t *S, const PUMP_STATUS_t *P);
bool PUMP_Alarm(const WATER_SET_t *S, const PUMP_STATUS_t *P);
PUMP_ERROR_t PUMP_Error(const WATER_SET_t *S, const PUMP_STATUS_t *P);
const char *PUMP_ErrorText(PUMP_ERROR_t ERROR);
const char *PUMP_ModeText(const WATER_SET_t *S, const PUMP_STATUS_t *P);

void PUMP_AutoControl(const WATER_SET_t *S, const PUMP_STATUS_t *P, bool DEMAND[PUMP_MAX_MOTORS]);
void PUMP_ManualControl(const WATER_SET_t *S, const PUMP_STATUS_t *P, PUMP_PLAN_t *L);
/* Stops at once, starts one motor at a time with the waiting times. NEXT: the relays as they shall be now. */
void PUMP_NextMotors(const WATER_SET_t *S, const PUMP_STATUS_t *P, PUMP_PLAN_t *L, uint64_t NOW,
                     bool NEXT[PUMP_MAX_MOTORS]);

/* Ultrasonic sensor. false: the measurement cannot be used. */
bool PUMP_PulseToDistance(const WATER_SET_t *S, int64_t PULSE_US, float *CM);
bool PUMP_FilterSamples(const WATER_SET_t *S, float *SAMPLES, unsigned COUNT, float *CM); // sorts SAMPLES
bool PUMP_DistanceToLevel(const WATER_SET_t *S, float CM, int32_t *LEVEL);

#endif /* MAIN_PUMP_LOGIC_H_ */
