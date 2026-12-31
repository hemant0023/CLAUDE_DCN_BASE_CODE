/*
 * UART_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 *
 * The serial ports: RS232 on its own line, and RS485 with 1 port or with 4 ports behind a 1-to-4 multiplexer.
 * The settings come from /api/v1/rs232 and /api/v1/rs485/1 to 4.
 *
 * All RS485 ports share one line, so only one port talks at a time. Every exchange is:
 *   UART_BUS_TAKE(port), UART_SEND_DATA, UART_RECIEVE_DATA, UART_BUS_GIVE(port), also after an error.
 *
 * CHANGE 2026-12-28: port numbers in place of UART numbers, four RS485 ports, settings from the table.
 * REASON: PROMPT.md part 2. Before, only one RS485 port was there and RS232 always had 9600 8N1.
 */

#ifndef MAIN_UART_CONFIGURATION_H_
#define MAIN_UART_CONFIGURATION_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "driver/uart.h"

#include "BOARD_CONFIG.h"
#include "SETTINGS_TOPICS.h"

typedef enum {
    SERIAL_RS232,
    SERIAL_RS485_1,
    SERIAL_RS485_2,
    SERIAL_RS485_3,
    SERIAL_RS485_4,
    SERIAL_PORT_COUNT,
} SERIAL_PORT_t;

#define SERIAL_ANSWER_MAX 256 // the longest Modbus frame
#define SERIAL_WAIT_MS 15000  // the longest wait for a line that another part uses

/* Baud rate, parity and bits, for a device that does not use the settings of its port. */
typedef struct {
    uint32_t BAUD_RATE;
    uart_parity_t PARITY;
    uart_stop_bits_t STOP_BITS;
    uart_word_length_t DATA_BITS;
} SERIAL_FORMAT_t;

/* Since the start of the device. */
typedef struct {
    uint32_t TX, RX, ERRORS, LAST_RX;
} UART_COUNT_t;

/* Once at the start, after the settings are loaded. */
esp_err_t UART_START(void);
/* After a change of SET_RS232 or SET_RS485_1 to 4. ESP_ERR_TIMEOUT: the line is busy, try again. */
esp_err_t UART_SETTINGS_USE(SETTINGS_ID_t ID);

/* Takes the line and selects the port. OTHER: NULL for the settings of the port. The same task may take the same port
 * again. ESP_ERR_NOT_SUPPORTED: not fitted, ESP_ERR_NOT_ALLOWED: switched off, ESP_ERR_INVALID_STATE: not started,
 * ESP_ERR_TIMEOUT: busy. */
esp_err_t UART_BUS_TAKE(SERIAL_PORT_t PORT, const SERIAL_FORMAT_t *OTHER, uint32_t TIMEOUT_MS);
void UART_BUS_GIVE(SERIAL_PORT_t PORT);
/* The errors of UART_BUS_TAKE in words. */
const char *UART_BUS_TEXT(esp_err_t e);

/* Only between UART_BUS_TAKE and UART_BUS_GIVE. */
void UART_FLUSH(SERIAL_PORT_t PORT);
/* Number of bytes, 0: not sent in time, -1: error. */
int UART_SEND_DATA(SERIAL_PORT_t PORT, const uint8_t *DATA, uint16_t LENGTH);
/* Waits up to WAIT_MS for the first byte, then reads until LENGTH bytes are there or the line is silent.
 * Number of bytes, 0: no answer, -1: error. */
int UART_RECIEVE_DATA(SERIAL_PORT_t PORT, uint8_t *OUT, uint16_t LENGTH, uint32_t WAIT_MS);

/* Data that comes on RS232 without a request. CB runs in the task of the port and must not wait long. */
void UART_RS232_LISTEN(void (*CB)(const uint8_t *DATA, size_t LENGTH));

const char *UART_PORT_NAME(SERIAL_PORT_t PORT);            // "RS232", "RS485_1"
bool UART_PORT_FIND(const char *NAME, SERIAL_PORT_t *OUT); // the other way round
SETTINGS_ID_t UART_PORT_TOPIC(SERIAL_PORT_t PORT);         // the settings of this port
const char *UART_PORT_STATUS(SERIAL_PORT_t PORT);          // "RUNNING", "OFF", "NOT FITTED", ...
void UART_COUNT_GET(SERIAL_PORT_t PORT, UART_COUNT_t *OUT);
void UART_HTTP_REGISTER(void);

#endif /* MAIN_UART_CONFIGURATION_H_ */
