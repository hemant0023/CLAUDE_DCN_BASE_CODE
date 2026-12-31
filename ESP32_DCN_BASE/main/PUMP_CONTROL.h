/*
 * PUMP_CONTROL.h
 *
 * Water controller: up to 4 float sensors and 3 pump motors on the TCA9555, with an optional measured level. It runs
 * only when the setting OPERATION is WATER_CONTROLLER. The rules are in PUMP_LOGIC.c, the settings in the topic
 * WATER (/api/v1/water).
 *   GET   /api/v1/water/state   what the inputs, the motors and the level are now
 *   POST  /api/v1/water/motor   {"MOTOR":1,"ON":true}, only in MANUAL or REMOTE, with REMOTE_ENABLED
 *   POST  /api/v1/water/mode    {"MODE":"REMOTE"}, the selector from the web page: AUTO, MANUAL, REMOTE, OFF, or
 *                               SELECTOR for the one at the panel. It ends when the selector at the panel is moved
 *
 * The motors stay off until MOTORS_ENABLED is set and the safety chain is connected and closed: GATE_PIN switches the
 * supply of the relays, HEARTBEAT_PIN feeds a watchdog outside, SAFETY_PIN is high while the plant is safe. This
 * program does not replace a protection against running dry, overload, a missing phase or an emergency stop.
 */
#ifndef MAIN_PUMP_CONTROL_H_
#define MAIN_PUMP_CONTROL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "JSON_HELPER.h"
#include "SETTINGS_TOPICS.h"

struct cJSON;

bool PUMP_SELECTED(void);     // OPERATION is WATER_CONTROLLER. The same until the restart
void PUMP_PINS_PREPARE(void); // inputs and outputs of the TCA9555 from the settings, before TCA9555_Init
esp_err_t PUMP_START(void);
void PUMP_HTTP_REGISTER(void);
struct cJSON *PUMP_STATE(void); // the caller deletes it
bool PUMP_SETTINGS_CHECK(const WATER_SET_t *S, JSON_WHY_t *WHY);

/* For ALARMS.c. true: something is wrong, TEXT says what. */
bool PUMP_WRONG(char *TEXT, size_t SIZE);
/* For FCC_DISPLAY.c. LINE 0 mode and level, 1 sensors, 2 motors, 3 state. */
void PUMP_DISPLAY_TEXT(int LINE, char *OUT, size_t SIZE);
/* For the port BOARD of the connected devices: the values as registers. NULL: good, else the reason. */
const char *PUMP_REGISTERS_READ(uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES);

#endif /* MAIN_PUMP_CONTROL_H_ */
