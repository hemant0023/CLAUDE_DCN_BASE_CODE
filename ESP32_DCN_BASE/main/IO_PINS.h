/*
 * IO_PINS.h
 *
 * The 16 pins C1 to C16 of the TCA9555 as free inputs and outputs, when the water controller does not use them. The
 * settings are the topic IO (/api/v1/io-pins). An input shows its level, or counts its edges.
 *   GET   /api/v1/io-pins/state    the pins that are used, and what they are now
 *   POST  /api/v1/io-pins/output   {"PIN":9,"ON":true}
 * The port BOARD of the connected devices gives the same values to the data log, see the template BOARD-IO.
 */
#ifndef MAIN_IO_PINS_H_
#define MAIN_IO_PINS_H_

#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>
#include "cJSON.h"

void IO_PINS_PREPARE(void); // the pins from the settings, before TCA9555_Init
esp_err_t IO_PINS_START(void);
void IO_PINS_HTTP_REGISTER(void);
cJSON *IO_PINS_STATE(void); // the caller deletes it
/* For SLAVE_ALARM.c: a pin that is an output, a lamp of the board or not used at all can become an alarm output. */
const char *IO_PINS_ALARM_REFUSED(uint8_t PIN); // NULL: it can be used
bool IO_PINS_ALARM_SET(uint8_t PIN, bool ON);   // false: not switched
/* For LOGIC_IO.c: a pin that the settings, the alarms and the water controller do not use can belong to a program. */
const char *IO_PINS_LOGIC_REFUSED(uint8_t PIN); // NULL: it can be used
bool IO_PINS_LOGIC_TAKE(uint8_t PIN, bool OUT, bool ACTIVE_LOW);
void IO_PINS_LOGIC_GIVE(uint8_t PIN);           // an output is switched off first
bool IO_PINS_LOGIC_GET(uint8_t PIN, bool *ON);  // false: no value now
bool IO_PINS_LOGIC_SET(uint8_t PIN, bool ON);   // false: not switched
bool IO_PINS_BUTTON(void);                      // the feedback button of the hooter was pressed since the last call
bool IO_PINS_CHIP(void);                        // the TCA9555 answers
/* 0 to 15: the state of C1 to C16. 16 to 31: their counters. NULL: good, else the reason. */
const char *IO_PINS_REGISTERS_READ(uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES);

#endif /* MAIN_IO_PINS_H_ */
