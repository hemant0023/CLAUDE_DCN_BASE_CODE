#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t JSN_SR04T_Start(int trig_gpio, int echo_gpio, float sensor_height_feet);
void PUMP_SYSTEM_LevelUpdate(float feet, bool valid);
