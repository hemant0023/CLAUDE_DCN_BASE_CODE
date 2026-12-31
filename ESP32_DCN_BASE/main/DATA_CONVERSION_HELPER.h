/*
 * DCN_CONFIGURATION.h
 *
 *  Created on: 19-Aug-2026
 *      Author: Acer
 */

#ifndef DATA_CONVERSION_HELPER_H_
#define DATA_CONVERSION_HELPER_H_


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
#include "cJSON.h"
#include <HTTP_SERVER.h>

#include "GLOBAL_VARIABLE.h"   // mem_val_struct

extern mem_val_struct mem_val;

char* hex_to_ascii(uint8_t *hex_data, int len );
uint16_t uint8_t_into_L0NG_int_2bytes(uint8_t hex0, uint8_t hex1);
uint32_t uint8_t_into_L0NG_int(uint8_t hex0, uint8_t hex1, uint8_t hex2, uint8_t hex3); 


#endif