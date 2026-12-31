#pragma once
/* Commissioning constants. No unidentified GPIO is driven. Do not enable
 * power relays until the independent series safety chain and watchdog
 * have been electrically verified with contactors disconnected. */
#define PUMP_ENABLE_MOTORS             1
#define PUMP_ENABLE_REMOTE_MOTOR       0
#define PUMP_BOARD_GATE_GPIO          (-1) /* active high master coil permissive */
#define PUMP_BOARD_HEARTBEAT_GPIO     (-1) /* to independent edge watchdog */
#define PUMP_BOARD_SAFETY_GPIO        (-1) /* isolated active-high HEALTHY feedback; fail-low */
#define PUMP_BOARD_JSN_TRIG_GPIO       (-1)
#define PUMP_BOARD_JSN_ECHO_GPIO       (-1)
#define PUMP_BOARD_SENSOR_HEIGHT_FT    7.0f /* example only: measure zero datum -> probe */
#define PUMP_BOARD_LCD_ADDRESS         0x27

#define PUMP_BOARD_INPUT_ACTIVE_LOW    1 /* contact to ground + external pull-up */
#define PUMP_BOARD_RELAY_ACTIVE_LOW    1 /* verify relay module */
#define PUMP_BOARD_LED_ACTIVE_LOW      0 /* verify LED interface */
#define PUMP_BOARD_ALARM_ACTIVE_LOW    1
#include "esp_err.h"
esp_err_t PUMP_BOARD_InitSafe(void);
void      PUMP_BOARD_GateOff(void);
void PUMP_BOARD_Inhibit(void);
esp_err_t PUMP_BOARD_Start(void);


// File	Responsibility
// PUMP_CONTROL.c	AUTO/MANUAL logic, float sensors, motor commands, alarms and activity logs
// PUMP_BOARD.c	Hardware initialization, motor safety, ultrasonic and LCD interface
// PUMP_BOARD.h	Hardware pin assignments and enable configuration