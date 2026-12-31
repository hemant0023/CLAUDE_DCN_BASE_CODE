/*
 * MODBUS_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 *
 * Modbus RTU master for every serial port with the protocol MODBUS_RTU. Up to 247 slaves on one line.
 * With the port PORT_TCP the same functions use Modbus TCP, see MODBUS_TCP.h.
 *
 * CHANGE 2026-12-28: the functions get the port and give the values to the caller. One function does the exchange
 * for all of them.
 * REASON: four RS485 ports and RS232 can have Modbus devices. Reading and three kinds of writing had four copies of
 * the same exchange, with the values in a shared buffer.
 */

#ifndef MAIN_MODBUS_CONFIGURATION_H_
#define MAIN_MODBUS_CONFIGURATION_H_

#include <stdbool.h>
#include <stdint.h>
#include "DCN_API.h"
#include "UART_CONFIGURATION.h"

#define MODBUS_READ_MAX 125       // registers in one read, limit of Modbus
#define MODBUS_WRITE_MAX 123      // registers in one write, limit of Modbus
#define MODBUS_READ_BITS_MAX 2000 // coils or inputs in one read, limit of Modbus
#define MODBUS_WRITE_BITS_MAX 1968
#define MODBUS_SLAVE_MAX 247
#define MODBUS_UNIT_MAX 255        // the slave number of Modbus TCP, often 0, 1 or 255
#define PORT_TCP SERIAL_PORT_COUNT // the port of a device with an IP address
#define PORT_BOARD (PORT_TCP + 1)  // the water controller of this device, only for reading
#define PORT_LOGIC (PORT_TCP + 2)  // a logic program of this device, see LOGIC.h. The slave number is its place

typedef enum {
    READ_COILS = 0x01,
    READ_DISCRETE_INPUTS = 0x02,
    READ_HOLDING_REGISTERS = 0x03,
    READ_INPUT_REGISTERS = 0x04,
    WRITE_SINGLE_COIL = 0x05,
    WRITE_SINGLE_REGISTER = 0x06,
    WRITE_MULTIPLE_COILS = 0x0F,
    WRITE_MULTIPLE_REGISTERS = 0x10,
} MODBUS_FUNCTION_t;

typedef struct {
    uint32_t TOTAL_COMMUNICATION; // requests since start
    uint32_t COMMUNICATION_ERROR; // errors one after the other, 0 after a good answer
} MODBUS_COUNT_t;

typedef struct {
    uint8_t FUNCTION_CODE;
    uint16_t offset; // address in the request, starts with 0
    bool valid;
} modbus_address_result_t;

/* Which slave, and how long to try. RETRIES 0 and RX_WAIT_TIME 0: the values of the port settings. */
typedef struct {
    SERIAL_PORT_t PORT;
    uint8_t DEVICE_ID;     // 1 to 247. 0: a write for all slaves, nobody answers
    uint8_t RETRIES;       // number of requests
    uint16_t RX_WAIT_TIME; // ms
    uint16_t TCP_PORT;     // only for PORT_TCP
    uint32_t IP;           // only for PORT_TCP, in the order of the network
} MODBUS_SLAVE_t;

/* The fields HOST ("192.168.1.20") and TCP_PORT (502) of a request or a device. */
bool MODBUS_HOST_READ(const struct cJSON *O, MODBUS_SLAVE_t *S, JSON_WHY_t *WHY);
bool MODBUS_PORT_FIND(const char *NAME, SERIAL_PORT_t *OUT); // "RS232", "RS485_1", "TCP"
const char *MODBUS_PORT_NAME(SERIAL_PORT_t PORT);

uint16_t crc16_modbus(const uint8_t *data, uint16_t length);
/* 1, 10001, 30001 and 40001 and so on, as in the manual of a device. */
modbus_address_result_t modbus_address_handler(uint32_t address);

/* VALUES: one element for each register, coil or input (0 or 1). WHY: NULL, or the reason of an error.
 * The functions take the port themselves and wait for the slave, so never call them in a web request. */
bool REGISTER_READ_MODBUS_RTU(const MODBUS_SLAVE_t *S, uint8_t REGISTER_FUNCTION, uint16_t STARTING_ADDRESS,
                              uint16_t REGISTER_QUANTITY, uint16_t *VALUES, const char **WHY);
/* Function 5 or 6. */
bool REGISTER_WRITE_MODBUS_RTU(const MODBUS_SLAVE_t *S, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS,
                               uint16_t REGISTER_DATA, const char **WHY);
/* Function 15 or 16. */
bool REGISTER_WRITE_MODBUS_RTU_MULTIPLE(const MODBUS_SLAVE_t *S, uint8_t WRITE_REGISTER_FUNCTION,
                                        uint16_t STARTING_ADDRESS, const uint16_t *REGISTER_DATA_ARRAY,
                                        uint16_t TOTAL_REGISTERS_TO_WRITE, const char **WHY);

/* true: WHY is an error answer of the slave, so the slave is there. */
bool MODBUS_REFUSED(const char *WHY);
void MODBUS_COUNT_GET(SERIAL_PORT_t PORT, uint8_t DEVICE_ID, MODBUS_COUNT_t *OUT);
void MODBUS_HTTP_REGISTER(void);

#endif /* MAIN_MODBUS_CONFIGURATION_H_ */
