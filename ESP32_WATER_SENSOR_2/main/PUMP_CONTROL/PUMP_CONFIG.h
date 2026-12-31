#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Counts are bounded to the original single-TCA9555 application.
 * Pin numbers C1..C16 (1..16). Active-low must match TCA.PIN[].INVERT_LOGIC.
 * Edit configuration in PUMP_CONTROL.c BEFORE commissioning. */
#define PUMP_MAX_SENSORS 4
#define PUMP_MAX_MOTORS 3
typedef struct {
    uint8_t PIN;
    bool ACTIVE_LOW;
    float LEVEL_FEET;
} PUMP_SENSOR_CONFIG_t;
typedef struct {
    uint8_t RELAY_PIN;
    bool RELAY_ACTIVE_LOW;
    uint8_t MANUAL_PIN;       // 0 = unused, hardwired manual only
    bool MANUAL_ACTIVE_LOW;
    uint8_t ON_SENSOR;        // 1-based sensor index, S1 reserved for low protection
    float OFF_FEET;
} PUMP_MOTOR_CONFIG_t;
typedef struct {
    uint8_t SENSOR_COUNT, MOTOR_COUNT;
    bool HARDWIRED_MANUAL;    // false = original DCN manual; true = external manual
    uint8_t SELECTOR_MANUAL_PIN, SELECTOR_AUTO_PIN, ALARM_PIN;
    bool SELECTOR_ACTIVE_LOW, ALARM_ACTIVE_LOW;
    PUMP_SENSOR_CONFIG_t SENSOR[PUMP_MAX_SENSORS];
    PUMP_MOTOR_CONFIG_t MOTOR[PUMP_MAX_MOTORS];
} PUMP_CONFIG_t;
