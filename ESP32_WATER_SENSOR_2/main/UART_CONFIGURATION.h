/*
 * UART_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_UART_CONFIGURATION_H_
#define MAIN_UART_CONFIGURATION_H_

#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include "driver/uart.h"
//#include "GLOBAL_VARIABLE.h"

// #define RS485_TXD_PIN    GPIO_NUM_17
// #define RS485_RXD_PIN    GPIO_NUM_16
// #define RS485_UART_NUM    UART_NUM_2
// #define RS485_DE_PIN     GPIO_NUM_4  //GPIO_NUM_18
// #define RS485_RE_PIN     GPIO_NUM_5  // NOT USE 

// #define RS232_TXD_PIN    GPIO_NUM_32
// #define RS232_RXD_PIN    GPIO_NUM_33
// #define RS232_UART_NUM         UART_NUM_1
// #define RS232_DTR_PIN         GPIO_NUM_26


// #define ESP32_S3_PINOUT_ENABLE

#ifdef ESP32_S3_PINOUT_ENABLE

    #define RS485_TXD_PIN    GPIO_NUM_17
    #define RS485_RXD_PIN    GPIO_NUM_18
    #define RS485_UART_NUM    UART_NUM_2
    #define RS485_DE_PIN     GPIO_NUM_9  //GPIO_NUM_18
    #define RS485_RE_PIN     GPIO_NUM_8  // NOT USE 

    #define RS232_TXD_PIN    GPIO_NUM_1
    #define RS232_RXD_PIN    GPIO_NUM_2
    #define RS232_UART_NUM   UART_NUM_1
    #define RS232_DTR_PIN    GPIO_NUM_16

#else

    #define RS485_TXD_PIN    GPIO_NUM_17
    #define RS485_RXD_PIN    GPIO_NUM_16
    #define RS485_UART_NUM    UART_NUM_2
    #define RS485_DE_PIN     GPIO_NUM_4  //GPIO_NUM_18
    #define RS485_RE_PIN     GPIO_NUM_5  // NOT USE 

    #define RS232_TXD_PIN    GPIO_NUM_32
    #define RS232_RXD_PIN    GPIO_NUM_33
    #define RS232_UART_NUM   UART_NUM_1
    #define RS232_DTR_PIN    GPIO_NUM_26

#endif


#define DEFAULT_UART_DELAY_MS 500
extern uint8_t POS_UART_RX_BUFF[200];


int UART_RECIEVE_DATA( uart_port_t  UART_NUM , uint16_t DATA_LENGTH, uint32_t RX_TIME);
int UART_SEND_DATA(uart_port_t  UART_NUM , uint8_t *REGISTER_ADDRESS ,uint16_t TX_DATA_LENGTH);

void BAUD_RATE_CONFIG(uart_port_t  UART_NUM ,uint32_t baud_rate_addr);
void PARITY_BIT_CONFIG(uart_port_t  UART_NUM , const char* parity_bit ) ;
void STOP_BIT_CONFIG(uart_port_t  UART_NUM , uint8_t STOP_BIT) ;
void DATA_BIT_CONFIG(uart_port_t  UART_NUM , uint8_t DATA_BIT);
void INIT_UART_RS485();
void INIT_UART_RS232();
bool RS232_DATA_VALIDATE(void);
void UART_DTR_ENABLE( bool level );
void UART_CONFIGURATION();
bool RS232_PIN_TEST(void);
bool RS485_PIN_TEST(void);

esp_err_t DCN_RS485_BusInit(void);
esp_err_t DCN_RS485_ReadRegisters(uint8_t address,uint8_t function,uint16_t start,uint16_t count,uint16_t *registers,uint32_t baud,uint8_t parity,uint8_t stop_bits);

#endif /* MAIN_UART_CONFIGURATION_H_ */
