#pragma once
#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef int uart_port_t;
enum {UART_NUM_1=1,UART_NUM_2=2,UART_DATA_8_BITS=8,UART_PARITY_EVEN=2,UART_PARITY_ODD=3,UART_PARITY_DISABLE=0,UART_STOP_BITS_1=1,UART_STOP_BITS_2=2,UART_HW_FLOWCTRL_DISABLE=0,UART_SCLK_DEFAULT=0,UART_MODE_RS485_HALF_DUPLEX=1,UART_PIN_NO_CHANGE=-1};
typedef struct {int baud_rate,data_bits,parity,stop_bits,flow_ctrl,source_clk;} uart_config_t;
esp_err_t uart_param_config(uart_port_t,const uart_config_t*);
esp_err_t uart_set_pin(uart_port_t,int,int,int,int);
esp_err_t uart_driver_install(uart_port_t,int,int,int,void*,int);
esp_err_t uart_driver_delete(uart_port_t);
esp_err_t uart_set_mode(uart_port_t,int);
bool uart_is_driver_installed(uart_port_t);
esp_err_t uart_flush_input(uart_port_t);
int uart_write_bytes(uart_port_t,const void*,size_t);
esp_err_t uart_wait_tx_done(uart_port_t,uint32_t);
int uart_read_bytes(uart_port_t,void*,uint32_t,uint32_t);
