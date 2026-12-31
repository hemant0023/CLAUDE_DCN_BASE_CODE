/*
 * SLAVE_ALARM.h
 *
 * The alarms of a slave. Each one watches one value with settings of its own, and an output pin is on while the value is
 * wrong. The settings are the list ALARMS of the slave (/api/v1/devices/<number>), saved with it in NVS:
 *   {"NAME":"Too hot","ENABLED":true,"POINT":"PV","LOW":20,"HIGH":80,"HYSTERESIS":2,"OUTPUT":9}
 *   {"NAME":"Off the set value","ENABLED":true,"POINT":"PV","REFERENCE":"SV","BAND":5,"HYSTERESIS":1,"OUTPUT":10}
 *   LOW, HIGH     limits, one or both
 *   REFERENCE     instead of them: another value of the slave. The limits are this value minus and plus BAND, so the
 *                 alarm of a PID controller follows its set value
 *   HYSTERESIS    so far the value must come back inside the limits before the alarm ends. Without it an output would
 *                 switch on and off all the time at the limit
 *   OUTPUT        pin C1 to C14 of the TCA9555, 0: none. A pin belongs to one alarm only in the whole device. The lamps
 *                 C12 to C14 of the board are no lamps any more while an alarm has them
 *   COLOR_NORMAL, COLOR_LOW, COLOR_HIGH   "#RRGGBB", how the web pages show each state
 *
 * HOOTER of the topic ALARMS is one more output (C15 or C16) for all slaves. It is on while a slave in a running batch
 * has an alarm that nobody has acknowledged. The feedback button acknowledges all of them: the hooter goes off, the
 * alarms and their outputs stay until the values are good. It is on the web page, and HOOTER_BUTTON (C15 or C16) is a
 * real one:
 *   GET   /api/v1/devices/alarm   which pins are free, and which alarm has the others
 *   POST  /api/v1/devices/alarm   {"DEVICE":1}, or {} for all slaves
 * A slave that does not answer has no value and so no alarm here, ALARMS.c tells about it.
 */
#ifndef MAIN_SLAVE_ALARM_H_
#define MAIN_SLAVE_ALARM_H_

#include <stdbool.h>
#include <stdint.h>
#include "cJSON.h"
#include "DEVICE_TEMPLATE.h"

#define SLAVE_ALARMS_MAX 8 // for one slave
#define ALARM_OUTPUT_LAST 14
enum { COLOR_OF_NORMAL, COLOR_OF_LOW, COLOR_OF_HIGH, COLOR_COUNT };

typedef enum { ALARM_IS_OFF, ALARM_NO_VALUE, ALARM_NORMAL, ALARM_IS_LOW, ALARM_IS_HIGH } SLAVE_ALARM_STATE_t;

typedef struct {
    char NAME[LABEL_LEN + 1];
    bool ENABLED;
    bool HAS_LOW, HAS_HIGH;
    uint8_t OUTPUT;
    uint8_t POINT, REFERENCE; // places in the list of values. REFERENCE only counts with BAND above 0
    uint32_t COLORS[COLOR_COUNT];
    double LOW, HIGH, BAND, HYSTERESIS;
    /* From here on the present state. */
    uint8_t STATE;            // SLAVE_ALARM_STATE_t
    bool SILENT;              // acknowledged, until the value is good again
    double LOW_NOW, HIGH_NOW; // the limits of the last look
} SLAVE_ALARM_t;

/* Reads the list ALARMS. POINTS are the values of the slave. L may be NULL: no alarms. OUT gets own memory. */
bool SLAVE_ALARMS_READ(const cJSON *L, const POINT_t *POINTS, int COUNT, SLAVE_ALARM_t **OUT, uint8_t *OUT_COUNT,
                       JSON_WHY_t *WHY);

/* Looks at a new value. VALUE and REFERENCE are NULL when they are not good. true: the state has changed. */
bool SLAVE_ALARM_LOOK(SLAVE_ALARM_t *A, const double *VALUE, const double *REFERENCE);

/* OFF, NO_VALUE, NORMAL, LOW, HIGH */
const char *SLAVE_ALARM_NAME(uint8_t STATE);

/* All alarms in one word for the data log: empty, NORMAL, or "Too hot HIGH, Level LOW". */
void SLAVE_ALARMS_TEXT(const SLAVE_ALARM_t *A, int COUNT, char *OUT, size_t SIZE);

/* The enabled ones for the web pages. */
cJSON *SLAVE_ALARMS_JSON(const SLAVE_ALARM_t *A, int COUNT, const POINT_t *POINTS);

/* {"PIN":15,"ON":true,"WANTED":true}. PIN 0: none is set. ON: the output is on. WANTED: it should be on. */
cJSON *SLAVE_ALARM_HOOTER_JSON(void);

/* Switches the pins, bit 0: C1. TAKEN: all pins that belong to an alarm. RINGS: the hooter too. Only pins that change
 * are written. */
void SLAVE_ALARM_OUTPUTS(uint16_t TAKEN, uint16_t PINS, bool RINGS);

#endif /* MAIN_SLAVE_ALARM_H_ */
