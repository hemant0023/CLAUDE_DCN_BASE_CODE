/*
 * GPIO_CONFIGURATION.h
 *
 *  Created on: 21-Aug-2026
 *      Author: Acer
 *
 * The pin numbers are in BOARD_CONFIG.h. This file knows which part uses which pin.
 */

#ifndef MAIN_GPIO_CONFIGURATION_H_
#define MAIN_GPIO_CONFIGURATION_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "hal/gpio_types.h"
#include "driver/gpio.h"

#include "BOARD_CONFIG.h"
#include "GLOBAL_VARIABLE.h"

/* CHANGE 2026-12-28: pin numbers moved to BOARD_CONFIG.h, pins of an older board removed, pin check added.
 * REASON: one file has all pins. Two parts on one pin must not both start. */

/* Parts that use pins. The first ones win when a pin is used twice. */
typedef enum {
    PINS_NOBODY,
    PINS_RS485,
    PINS_I2C,
    PINS_SD_CARD,
    PINS_TCA9555,
    PINS_BUTTON,
    PINS_LED,
    PINS_RS232,
    PINS_FIXED_COUNT, // up to here checked at the start, the parts below when they start
    PINS_RS485_SELECT = PINS_FIXED_COUNT,
    PINS_GSM,
    PINS_LORA,
    PINS_ETHERNET,
    PINS_WATER,
    PINS_LOGIC,
    PINS_PART_COUNT
} PIN_PART_t;

void RS485_SEND_OFF(void);                      // the first call of the program
void PINS_CHECK(void);                          // the parts with fixed pins, before anything uses a pin
void PINS_GIVE(PIN_PART_t PART);
bool PINS_OK(PIN_PART_t PART);                  // false: another part has one of its pins, do not start it
const char *PIN_OWNER_NAME(int PIN);           // NULL: nobody uses it now
bool PIN_SELECTABLE(int PIN, bool IS_OUTPUT);   // may a setting choose this pin?

/* All pins or none. Pins of -1 are skipped. */
esp_err_t PINS_TAKE(PIN_PART_t PART, const int8_t *PINS, size_t COUNT);

void GPIO_PIN_INIT(void);

/* Status LEDs on the TCA9555, in main.c. False: not set. */
bool SET_LED_OUTPUT_WIFI_AP(bool LEVEL);
bool SET_LED_OUTPUT_WIFI_STA(bool LEVEL);

void GPIO_OUTPUT(gpio_num_t GPIO_NO , uint32_t level );
extern bool WIFI_RESET_BUTTON_DIASBLE_FLAG ;
int GPIO_READ_LEVEL_PIN(gpio_num_t GPIO_PIN);
void IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(int current_state);
#endif /* MAIN_GPIO_CONFIGURATION_H_ */
