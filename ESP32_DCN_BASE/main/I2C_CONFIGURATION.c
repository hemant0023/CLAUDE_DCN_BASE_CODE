/*
 * I2C_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */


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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#include "driver/i2c.h"
#include "I2C_CONFIGURATION.h"
#include "freertos/semphr.h"

bool I2C_INIT_FLAG = false;
static SemaphoreHandle_t i2c_bus_mutex;
SemaphoreHandle_t I2C_BusMutex(void){return i2c_bus_mutex;}

esp_err_t i2c_master_init(){

    if (I2C_INIT_FLAG) return ESP_OK;
    if (!i2c_bus_mutex) i2c_bus_mutex = xSemaphoreCreateMutex();
    if (!i2c_bus_mutex) return ESP_ERR_NO_MEM;
	
	
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA,
        .scl_io_num = I2C_MASTER_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };

    esp_err_t err = i2c_param_config(I2C_PORT, &conf);
    if (err != ESP_OK) {
        ESP_LOGE("I2C_INIT", "I2C configuration failed: %s", esp_err_to_name(err));
        return err;
    }

    err = i2c_driver_install(I2C_PORT, conf.mode, 0, 0, 0);
    if (err != ESP_OK) {
        ESP_LOGE("I2C_INIT", "I2C driver installation failed: %s", esp_err_to_name(err));
    } else {
        I2C_INIT_FLAG=true;
        ESP_LOGI("I2C_INIT", "I2C initialized successfully");
    }
    return err;
}

esp_err_t I2C_write(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t value){
	

    if (!I2C_INIT_FLAG || !i2c_bus_mutex) return ESP_ERR_INVALID_STATE;
    if(xSemaphoreTake(i2c_bus_mutex,pdMS_TO_TICKS(200))!=pdTRUE) return ESP_ERR_TIMEOUT;
    uint8_t data[2] = {reg, value};
    esp_err_t err = i2c_master_write_to_device(I2C_PORT, DEVICE_ADDR, data, 2, pdMS_TO_TICKS(100));
    xSemaphoreGive(i2c_bus_mutex);
    
    if (err != ESP_OK) {
        ESP_LOGE("I2C_write", "Failed to write to DEVICE_ADDR : 0x%X (Reg: 0x%02X): %s",DEVICE_ADDR, reg, esp_err_to_name(err));
    }
    return err;
}


/* CHANGE 2026-12-30: several bytes in one write. REASON: ADC and DAC chips have registers of 16 bits. */
esp_err_t I2C_write_bytes(uint8_t DEVICE_ADDR, uint8_t reg, const uint8_t *data, size_t len) {
    uint8_t B[5] = {reg};
    if (len > sizeof(B) - 1) return ESP_ERR_INVALID_SIZE;
    if (!I2C_INIT_FLAG || !i2c_bus_mutex) return ESP_ERR_INVALID_STATE;
    memcpy(B + 1, data, len);
    if (xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return ESP_ERR_TIMEOUT;
    esp_err_t err = i2c_master_write_to_device(I2C_PORT, DEVICE_ADDR, B, len + 1, pdMS_TO_TICKS(100));
    xSemaphoreGive(i2c_bus_mutex);
    return err;
}

bool I2C_THERE(uint8_t DEVICE_ADDR) {
    i2c_cmd_handle_t C = I2C_INIT_FLAG && i2c_bus_mutex ? i2c_cmd_link_create() : NULL;
    if (C == NULL || xSemaphoreTake(i2c_bus_mutex, pdMS_TO_TICKS(200)) != pdTRUE) {
        if (C != NULL) i2c_cmd_link_delete(C);
        return false;
    }
    i2c_master_start(C);
    i2c_master_write_byte(C, DEVICE_ADDR << 1 | I2C_MASTER_WRITE, true);
    i2c_master_stop(C);
    esp_err_t err = i2c_master_cmd_begin(I2C_PORT, C, pdMS_TO_TICKS(100));
    xSemaphoreGive(i2c_bus_mutex);
    i2c_cmd_link_delete(C);
    return err == ESP_OK;
}

esp_err_t I2C__read(uint8_t DEVICE_ADDR , uint8_t reg, uint8_t *data, size_t len){
	
    if (!I2C_INIT_FLAG || !i2c_bus_mutex) return ESP_ERR_INVALID_STATE;
    if(xSemaphoreTake(i2c_bus_mutex,pdMS_TO_TICKS(200))!=pdTRUE) return ESP_ERR_TIMEOUT;
    esp_err_t err = i2c_master_write_read_device(I2C_PORT, DEVICE_ADDR, &reg, 1, data, len, pdMS_TO_TICKS(100));
    xSemaphoreGive(i2c_bus_mutex);
    if (err != ESP_OK) {
        ESP_LOGE("I2C__read", "Failed to read from DEVICE_ADDR : 0x%X (Reg: 0x%02X): %s",DEVICE_ADDR, reg, esp_err_to_name(err));
    }
    return err;
}