#include "PUMP_CONTROL.h"
#include "PUMP_BOARD.h"
/*
 * RTC_CONFIGURATION.c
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
esp_err_t RTC_ERR;
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


//#include "esp_event.h"
#include "cJSON.h"


#include "I2C_CONFIGURATION.h"
#include "RTC_CONFIGURATION.h"
#include <HTTP_SERVER.h>
#include "DCN_CONFIGURATION.h"
//RTC
#include "esp_timer.h"
#include <time.h>
#include <sys/time.h>


#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "GLOBAL_VARIABLE.h"



//#include "lwip/apps/sntp.h"
#define RTC_TIME_TAG  "RTC TIME"
esp_err_t  DATE_TIME_JSON_PARSE(const char *response);
cJSON * DCN_INFORMATION_GET_HANDLER();
void format_datetime(const char *datetime_str);
void set_time(int year, int month, int date, int hour, int min, int sec);
time_t DATE_TIME_TO_SEC(const char *datetime_str);
void seconds_to_hms(time_t seconds, char *hms_str, size_t str_size);
char* seconds_to_hms_STR(time_t seconds, size_t str_size);


time_t   CURRENT_TIME= 0;
char     TIME_buffer[12];
char      DATE_buffer[30];
char     DATE_TIME_STR[45];


bool mcp79410_RTC_INIT_FLAG = false;
#define MCP79410_ADDR 0x6F 
#define MAX_RETRIES 3  // Number of retry attempts




/*typedef struct
{
    uint32_t days;
    uint8_t hours;
    uint8_t minutes;
    uint8_t seconds;
    char DCN_UPTIME_STR[32];
}UPTIME_STRUCT;

*/



esp_err_t mcp79410_enable_oscillator(){
	
	if(I2C_INIT_FLAG == false){
        ESP_LOGE("mcp79410_read_time", "I2C Initialized failed");
         return ESP_FAIL;
   }
   
    uint8_t sec;
    
    RTC_ERR = I2C__read( MCP79410_ADDR,0x00, &sec, 1);
    
    if (RTC_ERR != ESP_OK) {
        ESP_LOGE(RTC_TIME_TAG, "Error reading seconds register for oscillator enable");
        return RTC_ERR;
    }

    if (!(sec & 0x80)) {  // If oscillator is off, enable it
        RTC_ERR = I2C_write( MCP79410_ADDR,0x00, sec | 0x80);
        if (RTC_ERR == ESP_OK) {
            ESP_LOGI(RTC_TIME_TAG, "RTC Oscillator Enabled");
        }
    } else {
        ESP_LOGI(RTC_TIME_TAG, "RTC Oscillator Already Enabled");
    }
    return RTC_ERR;
    
}


uint8_t bcdToDec(uint8_t value){
     return ((value/16) * 10+(value%16));
}


uint8_t int_to_bcd(uint8_t value){
	return (((value/10) * 16) + (value%10));
}

esp_err_t mcp79410_set_time(int second, int minute, int hour, int day, int date, int month, int year){
	
    if(I2C_INIT_FLAG == false){
        ESP_LOGE("mcp79410_set_time", "I2C Initialized failed");
         return ESP_FAIL;
   }

    // Convert integer values to BCD
    uint8_t bcd_second = int_to_bcd(second) | 0x80; // Start oscillator (bit 7)
    uint8_t bcd_minute = int_to_bcd(minute) & 0x7F;
    uint8_t bcd_hour = int_to_bcd(hour) & 0x3F; //12 HR// PM
    uint8_t bcd_day = (int_to_bcd(day) & 0x07) | 0x08; // Vbat enable bit
    uint8_t bcd_date = int_to_bcd(date) & 0x3F;
    uint8_t bcd_month = int_to_bcd(month) & 0x1F;
    uint8_t bcd_year = int_to_bcd(year); // Convert to 2-digit format

    // Write each register using mcp79410_write()
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x00, bcd_second)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x01, bcd_minute)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x02, bcd_hour)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x03, bcd_day)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x04, bcd_date)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x05, bcd_month)) != ESP_OK) return RTC_ERR;
    if ((RTC_ERR = I2C_write( MCP79410_ADDR,0x06, bcd_year)) != ESP_OK) return RTC_ERR;

    ESP_LOGI(RTC_TIME_TAG, "RTC time successfully set.");
    return ESP_OK;
    
    
}


esp_err_t mcp79410_read_time(){
	
	if(I2C_INIT_FLAG == false){
       ESP_LOGE("mcp79410_read_time", "I2C Initialized failed");
       return ESP_FAIL;
   }

    uint8_t time_data[7];
    RTC_ERR = I2C__read( MCP79410_ADDR,0x00, time_data, 7);
    if (RTC_ERR != ESP_OK){
        ESP_LOGE("mcp79410_read_time", "Failed to read time from MCP79410");
        return RTC_ERR;
    }

    // Convert BCD to decimal and apply bit masking where needed
    uint8_t sec   = bcdToDec(time_data[0] & 0x7F);  // Mask oscillator bit
    uint8_t min   = bcdToDec(time_data[1] & 0x7F);
    uint8_t hour  = bcdToDec(time_data[2] & 0x3F);
    uint8_t day   = bcdToDec(time_data[3] & 0x07);
    uint8_t date  = bcdToDec(time_data[4] & 0x3F);
    uint8_t month = bcdToDec(time_data[5] & 0x1F);
    int  year  = 2000 + bcdToDec(time_data[6]); // Convert to four-digit year

    // Log the retrieved time
    ESP_LOGI("mcp79410_read_time", "Time Set: %02d:%02d:%02d, day:%d Date: %02d-%02d-%04d", hour, min, sec, day,date, month, year);
    set_time( year,  month,  date,  hour,  min,  sec);
    return ESP_OK;
}


 void MCP79410_RTC_IC_INIT(){

     if(I2C_INIT_FLAG == false){
	    ESP_LOGE("MCP79410_RTC_IC_INIT", "I2C Initialization failed. Exiting...");
	    return;
	}  vTaskDelay(pdMS_TO_TICKS(5));
      
    if(mcp79410_enable_oscillator() != ESP_OK){
        ESP_LOGE("MCP79410_RTC_IC_INIT", "RTC Oscillator Enable failed. Exiting...");
       
    }
     vTaskDelay(pdMS_TO_TICKS(5));
 
    int retry_count = 0;
    while (retry_count < MAX_RETRIES){
		
        RTC_ERR = mcp79410_read_time();
        if (RTC_ERR == ESP_OK) {
            ESP_LOGI("MCP79410_RTC_IC_INIT", "RTC time read successfully.");
            mcp79410_RTC_INIT_FLAG = true;
            return;  
        }
        
        ESP_LOGE("MCP79410_RTC_IC_INIT", "RTC time read failed. Retrying... (%d/%d)", retry_count + 1, MAX_RETRIES);
        vTaskDelay(pdMS_TO_TICKS(300));  // Wait before retrying
        retry_count++;
    }
    
    ESP_LOGE("MCP79410_RTC_IC_INIT", "RTC time read failed after %d retries. Exiting...", MAX_RETRIES);
    mcp79410_RTC_INIT_FLAG = false;
    
}
 
 void set_time(int year, int month, int date, int hour, int min, int sec){

	struct tm timeinfo = {	
        .tm_year = year - 1900, // tm_year is the number of years since 1900
        .tm_mon  = month - 1,   // tm_mon is 0-based (0 = January)
        .tm_mday = date,
        .tm_hour = hour,
        .tm_min  = min,
        .tm_sec  = sec,
        
    };
    
	time_t now = mktime(&timeinfo); // Convert struct tm to time_t
    if (now == -1) {
         ESP_LOGE("set_time"," mktime failed");
           return ;
       }

    struct timeval now_tv = { .tv_sec = now, .tv_usec = 0 };
    settimeofday(&now_tv, NULL);    // Set the system time

    ESP_LOGI("set_time", "Time manually set to: %s", asctime(&timeinfo));

 
     snprintf(TIME_buffer, sizeof(TIME_buffer),"%02d:%02d:%02d",timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
     snprintf(DATE_buffer,sizeof(DATE_buffer),"%d-%02d-%02d",timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
     sprintf(DATE_TIME_STR,"%s %s",DATE_buffer,TIME_buffer);
     
        ESP_LOGI("SET_TIME", "SYSTEM FORMATED TIME : %s \n",TIME_buffer);
        ESP_LOGI("SET_DATE", "SYSTEM FORMATED DATE :%s  \n", DATE_buffer);
        ESP_LOGI("set_time", "SYSTEM FORMATED DATE_TIME :%s  \n", DATE_TIME_STR);
     
      
}

 time_t DATE_TIME_TO_SEC_FORMAT(const char *datetime_str){
	
    int year, month, date, hour, minute, second;
    sscanf(datetime_str, "%d-%d-%d %d:%d:%d", &year, &month, &date, &hour, &minute, &second);

    struct tm t = {0};
    t.tm_year = year - 1900; // tm_year is years since 1900
    t.tm_mon  = month - 1;   // tm_mon is 0-based (0 = Jan)
    t.tm_mday = date;
    t.tm_hour = hour;
    t.tm_min  = minute;
    t.tm_sec  = second;

    // convert to time_t (epoch seconds, local time)
    time_t epoch_seconds = mktime(&t);
     if (epoch_seconds== -1) {
          ESP_LOGW("DATE_TIME_TO_SEC","DATE_TIME_TO_SEC FAILED %s",datetime_str);
           return 0;
       }

    /*struct timeval now_tv = { .tv_sec = epoch_seconds, .tv_usec = 0 };
    settimeofday(&now_tv, NULL);    // Set the system time
*/
    ESP_LOGI(RTC_TIME_TAG, "Time manually set to: %s", asctime(&t));

    printf("DATE_TIME_TO_SEC_FORMAT Formatted DateTime: %02d-%02d-%02d %02d:%02d:%02d\n",date, month, year, hour, minute, second);
    printf("DATE_TIME_TO_SEC_FORMAT  Epoch Seconds: %llu\n",epoch_seconds);
  
   
  

    return epoch_seconds;
}

 time_t DATE_TIME_TO_SEC(const char *datetime_str){
	
    int year, month, date, hour, minute, second;
    sscanf(datetime_str, "%d-%d-%dT%d:%d:%d", &year, &month, &date, &hour, &minute, &second);

    struct tm t = {0};
    t.tm_year = year - 1900; // tm_year is years since 1900
    t.tm_mon  = month - 1;   // tm_mon is 0-based (0 = Jan)
    t.tm_mday = date;
    t.tm_hour = hour;
    t.tm_min  = minute;
    t.tm_sec  = second;

    // convert to time_t (epoch seconds, local time)
    time_t epoch_seconds = mktime(&t);
     if (epoch_seconds== -1) {
          ESP_LOGW("DATE_TIME_TO_SEC","DATE_TIME_TO_SEC FAILED %s",datetime_str);
           return 0;
       }

    /*struct timeval now_tv = { .tv_sec = epoch_seconds, .tv_usec = 0 };
    settimeofday(&now_tv, NULL);    // Set the system time
*/
    ESP_LOGI(RTC_TIME_TAG, "Time manually set to: %s", asctime(&t));

 
    printf("DATE_TIME_TO_SEC Epoch Seconds: %llu\n",epoch_seconds);
    printf("DATE_TIME_TO_SEC Formatted DateTime: %02d-%02d-%02d %02d:%02d:%02d\n",date, month, year, hour, minute, second);
    printf("DATE_TIME_TO_SEC UPDATED Time: %02d:%02d:%02d \n",t.tm_hour, t.tm_min, t.tm_sec);
    printf("DATE_TIME_TO_SECUPDATED Date: %02d-%02d-%d \n",t.tm_mon + 1,t.tm_mday,t.tm_year + 1900);
  

    return epoch_seconds;
}

char* seconds_to_hms_STR(time_t seconds, size_t str_size){
	
	static char hms_str[10];
   
    //if (str_size < 9) return NULL;
    
     if ( str_size < 9) { // Prevent buffer overflow
        ESP_LOGE("seconds_to_hms_STR", "str_size is less then 9 error :  %d",str_size);

        return NULL;
    }
    
if (seconds <= 0 ){
      snprintf(hms_str, str_size, "HH:MM:SS"); 
      return hms_str;
   }
    
    struct tm timeinfo;
    localtime_r(&seconds, &timeinfo);  // Convert time_t to broken-down local time
    snprintf(hms_str, str_size, "%02d:%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    return hms_str;
    
}

void epoch_to_hms(time_t epoch, char *buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size < 9){
        return;
   }
if (epoch <= 0 ){
   snprintf(buffer,buffer_size, "HH:MM:SS"); 
   }
  
    struct tm timeinfo;

    localtime_r(&epoch, &timeinfo);

    snprintf(buffer,
             buffer_size,
             "%02d:%02d:%02d",
             timeinfo.tm_hour,
             timeinfo.tm_min,
             timeinfo.tm_sec);
}

void seconds_to_hms(time_t seconds, char *hms_str, size_t str_size){
	
	if (hms_str == NULL){
    ESP_LOGE("seconds_to_hms", "NULL buffer");
    return;
}

if (str_size < 9){
    ESP_LOGE("seconds_to_hms", "Buffer too small: %u", (unsigned)str_size);
    snprintf(hms_str, str_size, "ERROR");
    return;
}

if (seconds <= 0 ){
   snprintf(hms_str, str_size,  "HH:MM:SS"); 
   }

memset(hms_str, 0, str_size);

    uint32_t hours = (int)(seconds / 3600);
    uint32_t minutes = (int)((seconds % 3600) / 60);
    uint32_t sec = (int)(seconds % 60);
 
  snprintf(hms_str, str_size, "%02lu:%02lu:%02lu",
             (unsigned long)hours,
             (unsigned long)minutes,
             (unsigned long)sec);
             
         
             
   // snprintf(hms_str, str_size, "%02d:%02d:%02d", hours, minutes, sec);
}

void format_datetime(const char *datetime_str){

    if (datetime_str == NULL) {
        ESP_LOGE("format_datetime", "NULL datetime received");
        return;
    }

 int year, month, date, hour, minute, second;  char extra;
 //sscanf(datetime_str, "%d-%d-%dT%d:%d:%d", &year, &month, &date, &hour, &minute, &second);
 if (sscanf(datetime_str,"%4d-%2d-%2dT%2d:%2d:%2d%c",&year, &month, &date,&hour, &minute, &second, &extra) != 6) {
        ESP_LOGE("format_datetime","Invalid datetime format. Expected YYYY-MM-DDTHH:MM:SS");
        return;
    }

  // Validate date and time ranges
    struct tm check_time = {0};

    check_time.tm_year = year - 1900;
    check_time.tm_mon  = month - 1;
    check_time.tm_mday = date;
    check_time.tm_hour = hour;
    check_time.tm_min  = minute;
    check_time.tm_sec  = second;

    time_t timestamp = mktime(&check_time);
    struct tm *validated = localtime(&timestamp);
    if (validated == NULL ||validated->tm_year != year - 1900 ||validated->tm_mon  != month - 1 || validated->tm_mday != date || validated->tm_hour != hour || validated->tm_min  != minute || validated->tm_sec  != second) {
        ESP_LOGE("format_datetime", "Invalid date/time values");
        return;
    }

  

  ESP_LOGW("format_datetime","Formatted DateTime: %02d-%02d-%02d %02d:%02d:%02d\n",date ,month,year,hour,minute,second);

  if(mcp79410_RTC_INIT_FLAG == true){   	 
  RTC_ERR=mcp79410_set_time( second, minute,  hour, 1, date , month, year - 2000);
  if (RTC_ERR == ESP_OK) {
	  vTaskDelay(pdMS_TO_TICKS(100));
       mcp79410_read_time();
    }else if(RTC_ERR != ESP_OK){
        ESP_LOGE("format_datetime", "RTC Time Set failed. Exiting...");
      
    }
    
  }else{
	  set_time( year,  month,  date, hour,minute ,second);
        //printf("date - time :%s--%s \n",DATE_buffer,TIME_buffer);
       }
	
}


 
/*void time_update_task(void *pvParameters){
	
   
    struct tm timeinfo;
    while (1){
		
        time(&CURRENT_TIME);
        localtime_r(&CURRENT_TIME, &timeinfo);
        snprintf(TIME_buffer, sizeof(TIME_buffer),"%02d:%02d:%02d",timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        snprintf(DATE_buffer,sizeof(DATE_buffer), "%d/%02d/%02d",timeinfo.tm_year + 1900, timeinfo.tm_mon + 1,timeinfo.tm_mday);
        snprintf(DATE_TIME_STR,sizeof(DATE_TIME_STR),"%s-%s",DATE_buffer,TIME_buffer);
        //ESP_LOGI("SET_TIME", "SYSTEM FORMATED TIME : %s \n",TIME_buffer);
        //ESP_LOGI("SET_DATE", "SYSTEM FORMATED DATE :%s  \n", DATE_buffer);
      //  ESP_LOGI("time_update_task", "UPDATE DATE_TIME :%s \n", DATE_TIME_STR);
 




///// HEAP CHECK ///////////

   FREE_HEAP_VAR =  esp_get_free_heap_size();
   ESP_LOGW(TAG, "FREE HEAP: %llu bytes \n",FREE_HEAP_VAR);
   
     if (FREE_HEAP_VAR < 30000){
      
        ESP_LOGE(TAG, "Heap critically low! less < 30000 ESP32 FREE heap : %llu bytes \n",FREE_HEAP_VAR);
       
       if(FREE_HEAP_VAR < 5000){
		 ESP_LOGE(TAG, "Heap critically low! < 5000 REBOOTING DEVICE : %llu bytes \n",FREE_HEAP_VAR);
         PUMP_BOARD_Inhibit();
         PUMP_ACTIVITY_LOG("RESET_REQUEST","SYSTEM","Software restart requested");
         vTaskDelay(pdMS_TO_TICKS(300));
         (void)PUMP_SYSTEM_FlushLogs(1500);
         esp_restart();
       }
    }
     
      vTaskDelay(pdMS_TO_TICKS(300));
    }
}
*/



typedef struct{
	
	
    char utc_offset[10];     // UTC offset string
     char timezone[50];       // Timezone string
    int day_of_week;         // Day of the week (integer)
    int day_of_year;
    int year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t secounds;
    uint8_t milliSeconds;      // Day of the year (integer)
    char datetime[50];       // Datetime string
    char utc_datetime[50];   // UTC Datetime string
    long unixtime;           // Unix time (long)
    int week_number;         // Week number (integer)
    char abbreviation[10]; 
    
    bool dst;                // Daylight saving time flag (boolean)
    
} time_info_t;

  time_info_t http_time_info;
  
void TIME_INFO_json_response(const char *json_data, time_info_t *time_info) {
	
    // Parse the JSON data
    
     //printf("json_data  %s \n",json_data);
    
    cJSON *root = cJSON_Parse(json_data);
    
    if (root == NULL) {
        ESP_LOGE(RTC_TIME_TAG, "Error parsing JSON data");
        return;
    }

    // Extract "utc_offset"
    cJSON *utc_offset = cJSON_GetObjectItem(root, "utc_offset");
    if (utc_offset != NULL) {
        strncpy(time_info->utc_offset, utc_offset->valuestring, sizeof(time_info->utc_offset) - 1);
    }

    // Extract "timezone"
    cJSON *timezone = cJSON_GetObjectItem(root, "timezone");
    if (timezone != NULL) {
        strncpy(time_info->timezone, timezone->valuestring, sizeof(time_info->timezone) - 1);
    }

    // Extract "day_of_week"
    cJSON *day_of_week = cJSON_GetObjectItem(root, "dayofweek");
    if (day_of_week != NULL) {
        time_info->day_of_week = day_of_week->valueint;
    }

    // Extract "day_of_year"
    cJSON *day_of_year = cJSON_GetObjectItem(root, "day_of_year");
    if (day_of_year != NULL) {
        time_info->day_of_year = day_of_year->valueint;
    }
    
      cJSON *hour  = cJSON_GetObjectItem(root, "hour");
    if (day_of_week != NULL) {
        time_info->hour = hour ->valueint;
    }
       
      cJSON *minute  = cJSON_GetObjectItem(root, "minute");
    if (day_of_week != NULL) {
        time_info->minute = minute->valueint;
    }
    
    cJSON *secounds  = cJSON_GetObjectItem(root, "secounds");
    if (day_of_week != NULL) {
        time_info->secounds = secounds->valueint;
    }


    // Extract "datetime"
    cJSON *datetime = cJSON_GetObjectItem(root, "datetime");
    if (datetime != NULL) {
        strncpy(time_info->datetime, datetime->valuestring, sizeof(time_info->datetime) - 1);
    }

 

    cJSON_Delete(root);
    
      ESP_LOGI(RTC_TIME_TAG, "UTC Offset: %s", time_info->utc_offset);
      ESP_LOGI(RTC_TIME_TAG, "Timezone: %s", time_info->timezone);
      ESP_LOGI(RTC_TIME_TAG, "Day of Week: %d", time_info->day_of_week);
      ESP_LOGI(RTC_TIME_TAG, "Day of Year: %d", time_info->day_of_year);
      ESP_LOGI(RTC_TIME_TAG, "Datetime: %s", time_info->datetime);
      ESP_LOGI(RTC_TIME_TAG, "UTC Datetime: %s", time_info->utc_datetime);
      ESP_LOGI(RTC_TIME_TAG, "Unix Time: %ld", time_info->unixtime);
      ESP_LOGI(RTC_TIME_TAG, "Week Number: %d", time_info->week_number);
      ESP_LOGI(RTC_TIME_TAG, "Timezone Abbreviation: %s", time_info->abbreviation);
      ESP_LOGI(RTC_TIME_TAG, "DST: %s", time_info->dst ? "true" : "false");
}


void UPDATE_DEVICE_UPTIME(){
	
    uint64_t uptime = esp_timer_get_time() / 1000000ULL;

    DEVICE_LOGGER.DCN_UPTIME = uptime;

    uint32_t day = uptime / 86400;

    uptime %= 86400;

    uint8_t hour = uptime / 3600;

    uptime %= 3600;

    uint8_t min = uptime / 60;

    uint8_t sec = uptime % 60;

    sprintf(DEVICE_LOGGER.DCN_UPTIME_STR,"%luD-%02u:%02u:%02u", day, hour, min,sec);
}
void UPDATE_DEVICE_DATE_TIME(){

	    struct tm timeinfo;

         time(&CURRENT_TIME);
        localtime_r(&CURRENT_TIME, &timeinfo);
      
        snprintf(TIME_buffer, sizeof(TIME_buffer),"%02d:%02d:%02d",timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        snprintf(DATE_buffer,sizeof(DATE_buffer), "%d-%02d-%02d",timeinfo.tm_year + 1900, timeinfo.tm_mon + 1,timeinfo.tm_mday);
        snprintf(DATE_TIME_STR,sizeof(DATE_TIME_STR),"%s %s",DATE_buffer,TIME_buffer);
       
        if(DATE_TIME_DEBUG){
        ESP_LOGI("SET_TIME", "SYSTEM FORMATED TIME : %s \n",TIME_buffer);
        ESP_LOGI("SET_DATE", "SYSTEM FORMATED DATE :%s  \n", DATE_buffer);
        ESP_LOGI("time_update_task", "UPDATE DATE_TIME :%s \n", DATE_TIME_STR);  }

}


  //{"SYSTEM_DATE_TIME":{"CREATE_TIME":"7:03 PM","CREATE_DATE":"21 Aug 2026","DATE_TIME":"2026-08-21T19:03:52"}}
  
esp_err_t  DATE_TIME_JSON_PARSE(const char * content){ 

   cJSON *root = cJSON_Parse(content);
   if(!root){
        ESP_LOGE("DATE_TIME_JSON_PARSE", "Error parsing JSON");
        return ESP_FAIL;
    }

    cJSON *device_config = cJSON_GetObjectItem(root, "SYSTEM_DATE_TIME");
    if (!device_config) {
        ESP_LOGE("DATE_TIME_JSON_PARSE", "SYSTEM_DATE_TIME not found in JSON");
         if(root){  cJSON_Delete(root); }
         return ESP_FAIL;
    }


    cJSON *temp = cJSON_GetObjectItem(device_config, "CREATE_DATE");
    if (temp && cJSON_IsString(temp)) {
        strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE, temp->valuestring, 15 - 1);
    }
    
    temp = cJSON_GetObjectItem(device_config, "CREATE_TIME");
    if (temp && cJSON_IsString(temp)) {
        strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_TIME, temp->valuestring, 15 - 1);
    }

    temp = cJSON_GetObjectItem(device_config, "DATE_TIME");
    if (temp && cJSON_IsString(temp)) {
        strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME, temp->valuestring, 30 - 1);
        
        format_datetime(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME);
    }
    
    if(root){  cJSON_Delete(root); }
   
   
    if(PRINT_DEBUG ){
    ESP_LOGI("DATE_TIME_JSON_PARSE", "DATE: %s", DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE);
    ESP_LOGI("DATE_TIME_JSON_PARSE", "TIME: %s", DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_TIME);
    ESP_LOGI("DATE_TIME_JSON_PARSE", "DATE_TIME: %s", DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME);
   }
   
    return ESP_OK;
    
   }
 
 
 
 esp_err_t SYSTEM_DATE_TIME_HANDLER(httpd_req_t *req){
	 
    
   ESP_LOGI("SYSTEM_DATE_TIME_HANDLER"," REQUEST_RECIEVE");
 REQUEST_HEADER(req); 
 httpd_resp_set_hdr(req, "Access-Control-Allow-Origin",  "*");
 httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
 httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");


    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)return ESP_OK;

if (req->method == HTTP_POST){
             
     err=ESP_FAIL;
     if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
	    ESP_LOGI("SYSTEM_DATE_TIME_HANDLER" ,"POST Data: %s\n", HTTP_POST_CONTENT);
		
		err = DATE_TIME_JSON_PARSE(HTTP_POST_CONTENT);
       if(HTTP_POST_CONTENT){
      free(HTTP_POST_CONTENT);
      HTTP_POST_CONTENT = NULL;
      }
      
      }
        
   if(err == ESP_OK){
			  PUMP_ACTIVITY_LOG("CONFIG_CHANGE",ctx.USER_ID,"System date/time updated");
              httpd_resp_send(req,"DATE & TIME UPDATED", HTTPD_RESP_USE_STRLEN);
     }else{
			 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DATE & TIME ERROR");
             ESP_LOGE("SYSTEM_DATE_TIME_HANDLER", "DATE & TIME ERROR");
             return ESP_FAIL;
           } 
     
     
   }else{
            httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
            return ESP_FAIL;
        }
  

    return ESP_OK;
}

void SYSTEM_DATE_TIME_URI_REGISTER(httpd_handle_t server){

static  const httpd_uri_t cors_handle_SYSTEM_DATE_TIME= {
		   
                            .uri       = "/SYSTEM_DATE_TIME",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_SYSTEM_DATE_TIME);


static const httpd_uri_t SYSTEM_DATE_TIME_URI = {
		   
                          .uri       = "/SYSTEM_DATE_TIME",
                          .method    = HTTP_POST,
                          .handler   = SYSTEM_DATE_TIME_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &SYSTEM_DATE_TIME_URI);

}
/*
void get_time_via_http(void){
	
	int  REQUEST_STATUS= 0;
	esp_netif_ip_info_t ip_info;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    
     if (netif) {
        esp_netif_get_ip_info(netif, &ip_info);
        ESP_LOGI("NETWORK", "IP Address: " IPSTR, IP2STR(&ip_info.ip));
        HTTP_CLIENT_RESPOND_DATA_FLAG =  true;
       REQUEST_STATUS = PERFORM_HTTP_REQUEST(3,"http://timeapi.io/api/Time/current/zone?timeZone=Asia/Kolkata",HTTP_METHOD_GET,NULL,NULL, NULL,0);
    
 
    }else {
		
        ESP_LOGE("NETWORK", "Failed to get network  IP interface");
    }
    
   if(REQUEST_STATUS == 200){
	   
     format_datetime(http_time_info.datetime);  
     
   }else{
	   
   //format_datetime(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME);
   
    }
 
 }
*/