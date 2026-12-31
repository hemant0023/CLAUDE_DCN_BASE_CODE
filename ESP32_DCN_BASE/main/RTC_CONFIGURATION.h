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
bool format_datetime(const char *datetime_str);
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

extern bool mcp79410_RTC_INIT_FLAG; // the clock chip answers

#define TIME_NOT_SET_TEXT "TIME NOT SET"

bool CLOCK_VALID(time_t T);     // false: the clock was never set, T is only the time since the start
const char *CLOCK_SOURCE(void); // NONE, CLOCK CHIP, INTERNET or BY HAND
time_t CLOCK_LAST_SYNC(void);   // last time from the internet, 0: never
void CLOCK_NTP_USE(void);       // settings NTP_ENABLED and NTP_SERVER
void CLOCK_CHIP_WRITE(void);    // system time to the clock chip

void SYSTEM_DATE_TIME_URI_REGISTER(void);




  
#endif /* MAIN_RTC_CONFIGURATION_H_ */
