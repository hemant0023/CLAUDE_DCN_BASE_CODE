/*
 * ENERGY_METER.h
 *
 *  Created on: 24-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_ENERGY_METER_H_
#define MAIN_ENERGY_METER_H_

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


void READ_UNITECH_UT_1403_TEMP_HUMIDITY_MODULE(uint8_t i);
void READ_SELEC_ENERGY_METER_EM368_C_LIVE__DATA(uint8_t i);
void READ_SELEC_ENERGY_METER_EM2M_LIVE_DATA(uint8_t i);
void READ_ENERGY_METER_TRINITY_POWER_PRO_LIVE_DATA(uint8_t i);

#endif /* MAIN_ENERGY_METER_H_ */
