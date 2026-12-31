/*
 * MODBUS_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_MODBUS_CONFIGURATION_H_
#define MAIN_MODBUS_CONFIGURATION_H_

#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>
#include <esp_err.h>

//#include "driver/uart.h"
//#include "GLOBAL_VARIABLE.h"
//#include <UART_CONFIGURATION.h>

extern uint16_t  FUNCT_CALL_DELAY ;
extern bool      RECIEVE_VALID_DATA_FLAG;
extern bool      COMMUNICATION_EXECUTE_FLAG;
extern bool      RESPONSE_SUCCESS_FLAG;
extern uint16_t  DATA_LENGTH;
extern uint8_t   REGISTER_FUNCTION;
extern uint8_t   REGISTER_QUANTITY;
extern uint8_t   CHANNEL_ADDRESS_MSB;
extern uint8_t   CHANNEL_ADDRESS_LSB;
extern uint16_t  WRITE_ADDRESS_REGISTER;
extern uint16_t  CHANNEL_STARTING_ADDRESS;

typedef struct {

    uint8_t  FUNCTION_CODE; // Function Code
    uint16_t  offset;       // Zero-based address offset
    bool      valid;        // Address validity
    
   
} modbus_address_result_t;

extern char          MODBUS_ERROR_CHECK_STR[64];
extern char          PID_ERROR_CHECK_STR[64];


modbus_address_result_t modbus_address_handler(uint32_t address);
uint8_t MODBUS_FUNCTION_CODE(uint8_t input);
bool REGISTER_READ_MODBUS_RTU(uint8_t READ_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME,uint8_t DEVICE_ID, uint8_t REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t REGISTER_QUANTITY );
bool REGISTER_WRITE_MODBUS_RTU(uint8_t WRITE_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME, uint8_t DEVICE_ID, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t REGISTER_DATA);
bool REGISTER_WRITE_MODBUS_RTU_MULTIPLE(uint8_t WRITE_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME, uint8_t DEVICE_ID, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t *REGISTER_DATA_ARRAY, uint16_t TOTAL_REGISTERS_TO_WRITE);


/* Synchronous owner for the SLAVE_SYSTEM_BASED RTU bus. No legacy UART
 * event task may consume the same RX stream. */

#endif /* MAIN_MODBUS_CONFIGURATION_H_ */
