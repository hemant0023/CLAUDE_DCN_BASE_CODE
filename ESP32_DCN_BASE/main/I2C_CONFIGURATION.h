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


#include "BOARD_CONFIG.h"               // I2C_PORT, I2C_MASTER_SDA, I2C_MASTER_SCL

#define I2C_MASTER_FREQ_HZ 100000       // 100kHz

extern bool I2C_INIT_FLAG ;
SemaphoreHandle_t I2C_BusMutex(void);
esp_err_t i2c_master_init();
esp_err_t I2C_write(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t value);
/* The register or command first, then LEN bytes, at most 4. For the ADC and DAC chips. */
esp_err_t I2C_write_bytes(uint8_t DEVICE_ADDR, uint8_t reg, const uint8_t *data, size_t len);
bool I2C_THERE(uint8_t DEVICE_ADDR); // does a chip answer to this address? Nothing is written to it
esp_err_t I2C__read(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t *data, size_t len);

#endif /* MAIN_I2C_CONFIGURATION_H_ */
