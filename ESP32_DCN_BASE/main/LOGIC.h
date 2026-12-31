/*
 * LOGIC.h
 *
 * Programs like in a PLC, made on the web page "Logic builder". A program is a template with the part LOGIC, so it is
 * stored, copied and used like every other template. A device with the port LOGIC runs it, and its tags are the values
 * of that device: Home, graphs, alarms, batches, reports and the cloud show them without more code.
 *
 *   LOGIC_PROGRAM.c   JSON text to a checked program
 *   LOGIC_ENGINE.c    calculates the rungs, without any hardware
 *   LOGIC_IO.c        pins of the TCA9555 and of the chip, PWM, analog inputs and outputs
 *   LOGIC.c           task, connection to the other devices, web addresses
 *   ANALOG_CHIPS.c    drivers of ADC and DAC chips on I2C or SPI
 *
 * "LOGIC": {"CYCLE_MS": 100, "TAGS": [TAG, ...], "RUNGS": [RUNG, ...]}
 * TAG   {"NAME":"PUMP", "KIND":"OUTPUT", "LABEL":"...", "UNIT":"...", "DECIMALS":1, "SLIDE":1, and by its kind:
 *   INPUT    PIN "C1" to "C16" or "GPIO4", INVERT, PULL "NONE", "UP", "DOWN" (GPIO only)
 *   OUTPUT   PIN, INVERT, SAFE (on while the device of the program is switched off), INTERLOCK ["PUMP_2"]: never on
 *            together with these
 *   PWM      PIN "GPIO4", FREQUENCY 5 to 40000, INVERT, SAFE. The value is 0 to 100 %
 *   ADC      PIN "GPIO4" or CHANNEL 1.. of the chips, MV_FROM, MV_TO, FROM, TO: these mV are these values. With MV_FROM
 *            above 0, less than half of it is a broken wire, and there is no value (4 to 20 mA)
 *   DAC      CHANNEL, MV_FROM, MV_TO (0 to 2048), FROM, TO: these values are these mV at the chip, SAFE
 *   SLAVE    DEVICE, POINT: a value of another device on RS485, RS232, Modbus TCP or of this board. WRITE: the program
 *            sends it, at most once in EVERY_S seconds
 *   BIT      START, KEEP (stays after a power cut), WRITE (can be changed from the web), PULSE (on for one cycle)
 *   NUMBER   START, KEEP, WRITE, MIN, MAX
 *   TIMER    its contact is on when the time is over, its value is the time that has passed in s
 *   COUNTER  its contact is on when the count is reached, its value is the count. KEEP
 * RUNG  {"NOTE":"...", "OFF":true, "IN":[GROUP, ...], "OUT":[OUTPUT, ...]}
 *   GROUP is a list of branches, one of them must be on. A branch is a list of contacts, all of them must be on. All
 *   groups must be on. Without a group the rung is always on.
 *   contact {"TYPE":"NO", "TAG":"START"}     NO on, NC off, RISE just came on, FALL just went off, LOST has no value
 *           {"TYPE":"GT", "TAG":"TEMP", "VALUE":"SP+2"}     GT GE LT LE EQ NE, VALUE is a number or a formula
 *   output  {"TYPE":"COIL", "TAG":"PUMP"}    COIL, SET, RESET, NCOIL turned round, PCOIL and FCOIL on for one cycle when
 *                                            the rung comes on or goes off, TOGGLE changes at each start of the rung
 *           {"TYPE":"SR", "TAG":"M1", "R":"STOP"}           the rung sets, R (not 0) resets. SR: set wins, RS: reset wins
 *           {"TYPE":"TON", "TAG":"T1", "VALUE":5}           TON on late, TOF off late, TP pulse, VALUE in s. TONR adds up
 *                                                           the times of the rung until RESET
 *           {"TYPE":"CTU", "TAG":"N1", "VALUE":10}          CTU counts up, CTD counts down
 *           {"TYPE":"MOVE", "TAG":"SPEED", "VALUE":"(TEMP-20)*5"}
 *   function blocks, each parameter is a number, a tag or a formula. They work while the rung is on:
 *           HYSTERESIS  IN, ON_AT, OFF_AT: a coil that is on from ON_AT to OFF_AT. ON_AT above OFF_AT: high side (cooling,
 *                       draining), else low side (heating, filling). Rung off: off
 *           BLINK       ON_S, OFF_S: a coil that flashes. Rung off: off
 *           SCALE       IN, IN_MIN, IN_MAX, OUT_MIN, OUT_MAX: a straight line, limited to its ends
 *           LAG1        IN, T: first order filter with the time constant T in s
 *           RAMP        IN, UP, DOWN: goes to IN with at most UP and DOWN per s
 *           INTEGRAL    IN, PER_S: adds IN for every PER_S seconds: 60 for a flow per minute, 3600 per hour. IN 1 and
 *                       PER_S 3600 count running hours. RESET sets it to 0
 *           PID         PV, SP, KP, TI (s, 0: off), TD (s), OUT_MIN 0, OUT_MAX 100, AUTO 1, MAN 0, "DIRECT":true for cooling.
 *                       OUT = KP * (E + sum of E / TI - TD * change of PV). The sum stops at the limits. AUTO 0: OUT is MAN,
 *                       and the change back to AUTO has no jump. Rung off or PV lost: the SAFE value, for a NUMBER OUT_MIN
 *   Rung off: SCALE, LAG1, RAMP and INTEGRAL keep their value. IN lost: PWM and DAC go to SAFE, others keep their value.
 * A contact with a tag that has no value now, for example of a slave that does not answer, is off, NC too.
 *
 *   GET /api/v1/logic            the programs that run. ?DEVICE=3: also which contacts of it are on
 *   GET /api/v1/logic/hardware   the pins and channels that a program can use, and who uses them now
 */
#ifndef MAIN_LOGIC_H_
#define MAIN_LOGIC_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"
#include "DEVICE_TEMPLATE.h"
#include "JSON_HELPER.h"

#define LOGIC_TAGS_MAX TEMPLATE_POINTS_MAX // a bit for each tag must fit into uint64_t
#define LOGIC_RUNGS_MAX 64
#define LOGIC_CONTACTS_MAX 32 // of one rung
#define LOGIC_OUTPUTS_MAX 8   // of one rung
#define LOGIC_RUNG_NOTE_LEN 63

typedef enum {
    TAG_INPUT,
    TAG_OUTPUT,
    TAG_PWM,
    TAG_ADC,
    TAG_DAC,
    TAG_SLAVE,
    TAG_BIT,
    TAG_NUMBER,
    TAG_TIMER,
    TAG_COUNTER,
    TAG_KINDS,
} TAG_KIND_t;

typedef enum { PULL_NONE, PULL_UP, PULL_DOWN, PULL_COUNT } PULL_t;

/* PIN of a tag. 1 to 16: C1 to C16 of the TCA9555. From 100 on: GPIO 0 and so on. 0: none, CHANNEL is used. */
#define LOGIC_PIN_GPIO 100

typedef struct {
    char NAME[POINT_NAME_LEN + 1];
    uint8_t KIND; // TAG_KIND_t
    uint8_t PIN;
    uint8_t CHANNEL; // of the analog chips, from 1. 0: PIN is used
    uint8_t PULL;
    bool INVERT, WRITE, KEEP, PULSE;
    bool ON_OFF; // the value is only 0 or 1
    uint8_t DEVICE;
    char POINT[POINT_NAME_LEN + 1];
    uint16_t EVERY_S;
    uint32_t FREQUENCY;
    float MV_FROM, MV_TO;
    double FROM, TO;
    double START, SAFE;
    double MIN, MAX;
    uint64_t INTERLOCK; // bit 0: the first tag
} LOGIC_TAG_t;

typedef struct {
    double VALUE;
    bool GOOD;     // false: it has no value now
    bool DONE;     // TIMER, COUNTER: the contact
    bool POWER;    // TIMER, COUNTER, MOVE: the rung was on in the last cycle
    bool BLOCKED;  // OUTPUT: an interlock holds it off. COUNTER: the rung that counts down was on in the last cycle
    double PRESET; // COUNTER
    double WANT;   // SLAVE with WRITE: what the program wants to send
    bool HAS_WANT;
    /* Only for LOGIC.c and LOGIC_IO.c */
    bool KNOWN;     // outputs: LAST is really there. SLAVE: LAST was sent
    double LAST;
    bool ON_WAY;    // SLAVE: LOGIC_LINK works on it
    int64_t NEXT_US; // SLAVE: not sent again before this time
    int8_t PWM;     // channel, from 1
} LOGIC_STATE_t;

typedef enum {
    CONTACT_NO, CONTACT_NC, CONTACT_RISE, CONTACT_FALL, CONTACT_LOST,
    CONTACT_GT, CONTACT_GE, CONTACT_LT, CONTACT_LE, CONTACT_EQ, CONTACT_NE,
    CONTACT_TYPES,
} CONTACT_t;
typedef enum { OUT_COIL, OUT_SET, OUT_RESET, OUT_TON, OUT_TOF, OUT_TP, OUT_TONR, OUT_CTU, OUT_CTD, OUT_MOVE,
    OUT_HYSTERESIS, OUT_BLINK, OUT_SCALE, OUT_LAG1, OUT_RAMP, OUT_INTEGRAL, OUT_PID,
    OUT_NCOIL, OUT_PCOIL, OUT_FCOIL, OUT_TOGGLE, OUT_SR, OUT_RS, OUT_TYPES } OUT_t;
#define LOGIC_ARGS_MAX 9
/* The places of the parameters of a PID, as in LOGIC_BLOCKS. */
enum { PID_PV, PID_SP, PID_KP, PID_TI, PID_TD, PID_OUT_MIN, PID_OUT_MAX, PID_AUTO, PID_MAN };

/* A number, a tag or a formula, whatever is the simplest. */
typedef struct {
    char *FORMULA; // NULL: TAG or NUMBER
    int8_t TAG;    // -1: NUMBER
    double NUMBER;
} LOGIC_VALUE_t;

typedef struct {
    uint8_t TYPE;
    uint8_t TAG;
    uint8_t GROUP, BRANCH; // where it is in the rung
    bool LAST, KNOWN;      // RISE, FALL: the tag in the last cycle
    bool ON;               // for the page
    LOGIC_VALUE_t VALUE;
} LOGIC_CONTACT_t;

/* Only for the function blocks: their parameters and what they remember between two cycles. */
typedef struct {
    bool RUN;    // it worked in the last cycle. Coils: the rung was on
    bool DIRECT; // PID
    double SUM;  // PID: the integral part. BLINK: time in s. HYSTERESIS: the last result
    double PV, SLOPE; // PID: PV of the last cycle, and how fast it changes
    LOGIC_VALUE_t ARGS[];
} LOGIC_BLOCK_t;

typedef struct {
    uint8_t TYPE;
    uint8_t TAG;
    LOGIC_VALUE_t VALUE;
    LOGIC_BLOCK_t *BLOCK; // NULL: no function block
} LOGIC_OUT_t;

typedef struct {
    uint16_t CONTACT, OUT; // the first ones in the lists of the program
    uint8_t CONTACTS, OUTS;
    bool OFF; // left out
    bool ON;  // for the page
} LOGIC_RUNG_t;

typedef struct {
    uint16_t CYCLE_MS;
    uint8_t TAG_COUNT, RUNG_COUNT;
    uint16_t CONTACT_COUNT, OUT_COUNT;
    LOGIC_TAG_t *TAGS;
    LOGIC_STATE_t *STATES;
    LOGIC_RUNG_t *RUNGS;
    LOGIC_CONTACT_t *CONTACTS;
    LOGIC_OUT_t *OUTS;
} LOGIC_PROGRAM_t;

extern const char *const LOGIC_KINDS[TAG_KINDS];
extern const char *const LOGIC_CONTACTS[CONTACT_TYPES];
extern const char *const LOGIC_OUTS[OUT_TYPES];
int LOGIC_ARGS(int TYPE); // the number of parameters of a function block

/* ==================== LOGIC_PROGRAM.c ==================== */
/* The checked program, with its values at the start. NULL: WHY has the reason. */
LOGIC_PROGRAM_t *LOGIC_PROGRAM_MAKE(const cJSON *LOGIC, JSON_WHY_t *WHY);
void LOGIC_PROGRAM_FREE(LOGIC_PROGRAM_t *P); // NULL is allowed
/* Fills the points of a template from the tags of its part LOGIC. */
bool LOGIC_POINTS(const cJSON *LOGIC, TEMPLATE_t *T, JSON_WHY_t *WHY);

/* ==================== LOGIC_ENGINE.c ==================== */
/* All rungs once. The caller has put the inputs into STATES, and uses the outputs in there. MS: since the last time. */
void LOGIC_SOLVE(LOGIC_PROGRAM_t *P, uint32_t MS);
/* The contact of a tag. */
bool LOGIC_TAG_ON(const LOGIC_PROGRAM_t *P, int TAG);

/* ==================== LOGIC_IO.c ==================== */
/* NULL: this pin or channel can do this on this board. Without a look at who uses it. */
const char *LOGIC_IO_IMPOSSIBLE(const LOGIC_TAG_t *G);
/* false: another part, or another program than SLOT, has a pin or channel of this program. */
bool LOGIC_IO_FREE(const LOGIC_PROGRAM_t *P, int SLOT, JSON_WHY_t *WHY);
bool LOGIC_IO_TAKE(LOGIC_PROGRAM_t *P, int SLOT, JSON_WHY_t *WHY);
void LOGIC_IO_GIVE(LOGIC_PROGRAM_t *P, int SLOT); // the outputs go to off
void LOGIC_IO_READ(LOGIC_PROGRAM_t *P);
/* SAFE: the safe values instead of those of the program. The number of outputs that were not set. */
int LOGIC_IO_WRITE(LOGIC_PROGRAM_t *P, int SLOT, bool SAFE);
cJSON *LOGIC_IO_JSON(void);

/* ==================== LOGIC.c ==================== */
esp_err_t LOGIC_START(void);
void LOGIC_HTTP_REGISTER(void);
void LOGIC_CHANGED(void); // a device with the port LOGIC is new, changed or deleted
/* For a new or changed device: does its program fit beside the others? */
bool LOGIC_FITS(const char *TEMPLATE_ID, int SLOT, JSON_WHY_t *WHY);
/* For a changed template that runs already. */
bool LOGIC_TEMPLATE_FITS(const cJSON *LOGIC, const char *TEMPLATE_ID, JSON_WHY_t *WHY);
/* The port LOGIC: two registers for each tag. NULL: good, else the reason. */
const char *LOGIC_REGISTERS_READ(int SLOT, uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES);
const char *LOGIC_REGISTERS_WRITE(int SLOT, uint16_t ADDRESS, uint16_t COUNT, const uint16_t *VALUES);

/* ==================== ANALOG_CHIPS.c ==================== */
/* Channels are counted from 1 over all chips in the table. */
int ANALOG_INPUTS(void);
int ANALOG_OUTPUTS(void);
const char *ANALOG_INPUT_NAME(int CHANNEL);
const char *ANALOG_OUTPUT_NAME(int CHANNEL);
bool ANALOG_READ(int CHANNEL, float *MV);
bool ANALOG_WRITE(int CHANNEL, float MV);
float ANALOG_OUTPUT_MV(int CHANNEL); // the largest output
bool ANALOG_THERE(int CHANNEL, bool OUT); // does its chip answer now? For the page

#endif /* MAIN_LOGIC_H_ */
