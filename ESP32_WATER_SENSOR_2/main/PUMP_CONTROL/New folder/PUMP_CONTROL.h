#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "esp_http_server.h"
#include "cJSON.h"
esp_err_t PUMP_SYSTEM_Start(bool (*safety_ok)(void), void (*gate_off)(void),
                            bool (*gate_kick)(void), void (*lcd)(const char [4][21]));
void PUMP_SYSTEM_LevelUpdate(float feet, bool valid);
esp_err_t JSN_SR04T_Start(int trig_gpio, int echo_gpio, float sensor_height_feet);
void PUMP_SYSTEM_LEDUpdate(uint8_t pin,bool on);
bool PUMP_SYSTEM_FlushLogs(uint32_t timeout_ms);
bool PUMP_ACTIVITY_LOG(const char *type,const char *user,const char *message);
void PUMP_SYSTEM_EnergyUpdate(const char *id,bool configured,bool valid,
                              float voltage_v,float current_a,float power_kw,double energy_kwh,float pf);
bool PUMP_SYSTEM_TCALock(void);
void PUMP_SYSTEM_TCAUnlock(void);
cJSON *PUMP_SYSTEM_StatusJSON(void);
esp_err_t PUMP_HTTP_Register(httpd_handle_t server);
