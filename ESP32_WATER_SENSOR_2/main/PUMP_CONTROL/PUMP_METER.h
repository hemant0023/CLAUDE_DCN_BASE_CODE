#pragma once
#include "esp_err.h"
#include "esp_http_server.h"
esp_err_t PUMP_METER_Start(void);
esp_err_t PUMP_METER_Register(httpd_handle_t server);
