/*
 * I2C_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_I2C_CONFIGURATION_H_
#define MAIN_I2C_CONFIGURATION_H_


#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_log.h>
#include <esp_err.h>
#include "GLOBAL_VARIABLE.h"
#include "driver/i2c.h"
#include "freertos/semphr.h"


// #define ESP32_S3_PINOUT_ENABLE

#ifdef ESP32_S3_PINOUT_ENABLE
    //  #define I2C_MASTER_SDA  GPIO_NUM_8
    //  #define I2C_MASTER_SCL  GPIO_NUM_9
  
    #define I2C_MASTER_SDA GPIO_NUM_38
    #define I2C_MASTER_SCL GPIO_NUM_39

    #define I2C_MASTER_FREQ_HZ 100000  // 100kHz
    #define I2C_PORT I2C_NUM_1
    #define I2C_MASTER_TX_BUF_DISABLE 0 // I2C master does not need buffer
    #define I2C_MASTER_RX_BUF_DISABLE 0

#else

    #define I2C_MASTER_SDA 21
    #define I2C_MASTER_SCL 22
    #define I2C_MASTER_FREQ_HZ 100000  // 100kHz
    #define I2C_PORT I2C_NUM_0
    #define I2C_MASTER_TX_BUF_DISABLE 0 // I2C master does not need buffer
    #define I2C_MASTER_RX_BUF_DISABLE 0

#endif


extern bool I2C_INIT_FLAG ;
SemaphoreHandle_t I2C_BusMutex(void);
esp_err_t i2c_master_init();
esp_err_t I2C_write(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t value);
esp_err_t I2C__read(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t *data, size_t len);

#endif /* MAIN_I2C_CONFIGURATION_H_ */
