#pragma once
#include "driver/gpio.h"
#include <stddef.h>
typedef int i2c_port_t;
enum {I2C_NUM_0,I2C_NUM_1,I2C_NUM_MAX,I2C_MODE_MASTER};
typedef struct {int mode,sda_io_num,scl_io_num,sda_pullup_en,scl_pullup_en;struct {uint32_t clk_speed;} master;} i2c_config_t;
esp_err_t i2c_param_config(i2c_port_t,const i2c_config_t*);
esp_err_t i2c_driver_install(i2c_port_t,int,size_t,size_t,int);
esp_err_t i2c_master_write_to_device(i2c_port_t,uint8_t,const uint8_t*,size_t,uint32_t);
esp_err_t i2c_master_write_read_device(i2c_port_t,uint8_t,const uint8_t*,size_t,uint8_t*,size_t,uint32_t);
