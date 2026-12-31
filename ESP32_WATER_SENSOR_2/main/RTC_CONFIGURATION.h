/*
 * RTC_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_RTC_CONFIGURATION_H_
#define MAIN_RTC_CONFIGURATION_H_

#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <time.h>
#include <HTTP_SERVER.h>

#include <esp_err.h>

//#include "esp_event.h"
#include "cJSON.h"

 time_t     DATE_TIME_TO_SEC_FORMAT(const char *datetime_str);
esp_err_t   DATE_TIME_JSON_PARSE(const char *response);
cJSON *     DCN_INFORMATION_GET_HANDLER();
void        format_datetime(const char *datetime_str);
void        set_time(int year, int month, int date, int hour, int min, int sec);
time_t DATE_TIME_TO_SEC(const char *datetime_str);
char* seconds_to_hms_STR(time_t seconds, size_t str_size);
void epoch_to_hms(time_t epoch, char *buffer, size_t buffer_size);
void seconds_to_hms(time_t seconds, char *hms_str, size_t str_size);
 void MCP79410_RTC_IC_INIT();
 void UPDATE_DEVICE_UPTIME();
 void   UPDATE_DEVICE_DATE_TIME();

extern time_t   CURRENT_TIME;
extern char  TIME_buffer[12];
extern char  DATE_buffer[30];
extern char  DATE_TIME_STR[45];

  esp_err_t SYSTEM_DATE_TIME_HANDLER(httpd_req_t *req);
void SYSTEM_DATE_TIME_URI_REGISTER(httpd_handle_t server);




  
#endif /* MAIN_RTC_CONFIGURATION_H_ */
