#include <esp_event.h>
#include <esp_netif_sntp.h>
#include <esp_sntp.h>
#include "CUSTUM_EVENT.h"
#include "ETHERNET_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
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
#include "JSON_HELPER.h"
#include "JWT_AUTH.h"



//#include "lwip/apps/sntp.h"
#define RTC_TIME_TAG  "RTC TIME"
esp_err_t  DATE_TIME_JSON_PARSE(const char *response);
cJSON * DCN_INFORMATION_GET_HANDLER();
void set_time(int year, int month, int date, int hour, int min, int sec);
time_t DATE_TIME_TO_SEC(const char *datetime_str);
void seconds_to_hms(time_t seconds, char *hms_str, size_t str_size);
char* seconds_to_hms_STR(time_t seconds, size_t str_size);


time_t   CURRENT_TIME= 0;
char     TIME_buffer[12];
char      DATE_buffer[30];
char     DATE_TIME_STR[45];


bool mcp79410_RTC_INIT_FLAG = false;
static const char *SOURCE = "NONE"; // see CLOCK_SOURCE
static volatile time_t LAST_SYNC;
#define MCP79410_ADDR 0x6F 
#define MAX_RETRIES 3  // Number of retry attempts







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
            SOURCE = CLOCK_VALID(time(NULL)) ? "CLOCK CHIP" : "NONE";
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
         .tm_mon = month - 1,    // tm_mon is 0-based (0 = January)
         .tm_mday = date,
         .tm_hour = hour,
         .tm_min = min,
         .tm_sec = sec,
         .tm_isdst = -1, // CHANGE 2026-12-28: summer time is found by itself. REASON: one hour wrong in summer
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
     snprintf(DATE_TIME_STR,sizeof(DATE_TIME_STR),"%s %s",DATE_buffer,TIME_buffer);
     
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
    t.tm_isdst = -1;

    // convert to time_t (epoch seconds, local time)
    time_t epoch_seconds = mktime(&t);
     if (epoch_seconds== -1) {
          ESP_LOGW("DATE_TIME_TO_SEC","DATE_TIME_TO_SEC FAILED %s",datetime_str);
           return 0;
       }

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
    t.tm_isdst = -1;

    // convert to time_t (epoch seconds, local time)
    time_t epoch_seconds = mktime(&t);
     if (epoch_seconds== -1) {
          ESP_LOGW("DATE_TIME_TO_SEC","DATE_TIME_TO_SEC FAILED %s",datetime_str);
           return 0;
       }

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
             
         
             
}

/* CHANGE 2026-12-28: false when the time was not set. REASON: the web page said "set" for a refused time. */
bool format_datetime(const char *datetime_str) {

    if (datetime_str == NULL) {
        ESP_LOGE("format_datetime", "NULL datetime received");
        return false;
    }

 int year, month, date, hour, minute, second;  char extra;
 if (sscanf(datetime_str,"%4d-%2d-%2dT%2d:%2d:%2d%c",&year, &month, &date,&hour, &minute, &second, &extra) != 6) {
        ESP_LOGE("format_datetime","Invalid datetime format. Expected YYYY-MM-DDTHH:MM:SS");
        return false;
    }

  // Validate date and time ranges
    struct tm check_time = {0};

    check_time.tm_year = year - 1900;
    check_time.tm_mon  = month - 1;
    check_time.tm_mday = date;
    check_time.tm_hour = hour;
    check_time.tm_min  = minute;
    check_time.tm_sec  = second;
    check_time.tm_isdst = -1;

    time_t timestamp = mktime(&check_time);
    struct tm *validated = localtime(&timestamp);
    if (validated == NULL ||validated->tm_year != year - 1900 ||validated->tm_mon  != month - 1 || validated->tm_mday != date || validated->tm_hour != hour || validated->tm_min  != minute || validated->tm_sec  != second) {
        ESP_LOGE("format_datetime", "Invalid date/time values");
        return false;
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
       }
       return true;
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

    snprintf(DEVICE_LOGGER.DCN_UPTIME_STR,sizeof(DEVICE_LOGGER.DCN_UPTIME_STR),"%luD-%02u:%02u:%02u", day, hour, min,sec);
}
void UPDATE_DEVICE_DATE_TIME(){

	    struct tm timeinfo;

         time(&CURRENT_TIME);
        localtime_r(&CURRENT_TIME, &timeinfo);
      
        snprintf(TIME_buffer, sizeof(TIME_buffer),"%02d:%02d:%02d",timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        snprintf(DATE_buffer,sizeof(DATE_buffer), "%d-%02d-%02d",timeinfo.tm_year + 1900, timeinfo.tm_mon + 1,timeinfo.tm_mday);
        snprintf(DATE_TIME_STR,sizeof(DATE_TIME_STR),"%s %s",DATE_buffer,TIME_buffer);
        if (!CLOCK_VALID(CURRENT_TIME)) {
            strlcpy(DATE_TIME_STR, TIME_NOT_SET_TEXT, sizeof(DATE_TIME_STR));
        }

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

   /* ==================== valid time, time from the internet ==================== */
   bool CLOCK_VALID(time_t T) {
       return T >= (time_t)JWT_MIN_VALID_EPOCH;
   }

   const char *CLOCK_SOURCE(void) {
       return SOURCE;
   }

   time_t CLOCK_LAST_SYNC(void) {
       return LAST_SYNC;
   }

   /* Replaces the weak function of ESP-IDF, which only sets the clock. Runs in the network task, so it does not
    * wait and does not use the clock chip: CLOCK_CHIP_WRITE does that in the main event loop. */
   void sntp_sync_time(struct timeval *TV) {
       if (!CLOCK_VALID(TV->tv_sec) || settimeofday(TV, NULL) != 0) {
           return;
       }
       sntp_set_sync_status(SNTP_SYNC_STATUS_COMPLETED);
       SOURCE = "INTERNET";
       LAST_SYNC = TV->tv_sec;
       esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, CLOCK_SYNCED, NULL, 0, 0);
   }

   /* Starts, stops or starts again with the saved settings. Call it after a network is connected. ESP-IDF asks the
    * server every hour, and after an error with a growing wait. Not from the network task. */
   void CLOCK_NTP_USE(void) {
       static CLOCK_SET_t S; // the name must stay in memory
       static bool RUNNING;
       if (RUNNING) {
           esp_netif_sntp_deinit();
           RUNNING = false;
       }
       SETTINGS_GET(SET_CLOCK, &S);
       if (!S.NTP_ENABLED || !NETWORK_UP()) {
           return;
       }
       esp_sntp_config_t C = ESP_NETIF_SNTP_DEFAULT_CONFIG(S.NTP_SERVER);
       esp_err_t r = esp_netif_sntp_init(&C);
       RUNNING = r == ESP_OK;
       ESP_LOGI(RTC_TIME_TAG, "time from %s: %s", S.NTP_SERVER, RUNNING ? "asked" : esp_err_to_name(r));
   }

   /* The chip keeps the local time, as before, so it is written again after a change of the time zone too. */
   void CLOCK_CHIP_WRITE(void) {
       struct tm T;
       time_t NOW = time(NULL);
       if (!CLOCK_VALID(NOW) || !I2C_INIT_FLAG) {
           return;
       }
       localtime_r(&NOW, &T);
       esp_err_t r =
           mcp79410_set_time(T.tm_sec, T.tm_min, T.tm_hour, T.tm_wday + 1, T.tm_mday, T.tm_mon + 1, T.tm_year - 100);
       mcp79410_RTC_INIT_FLAG = r == ESP_OK; // a chip that did not answer at the start is used again
       if (r != ESP_OK) {
           ESP_LOGE(RTC_TIME_TAG, "clock chip not written: %s", esp_err_to_name(r));
       }
   }

/* ==================== web address /clock/set ==================== */
/* {"DATE_TIME":"2026-12-31T23:59:00"}, in the time zone of the device */
static void CLOCK_SET_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const cJSON *T = cJSON_GetObjectItemCaseSensitive(C->BODY, "DATE_TIME");
    int Y, MO, D, H, MI, S;
    char REST;
    bool OK = cJSON_IsString(T) && cJSON_GetArraySize(C->BODY) == 1 &&
              sscanf(T->valuestring, "%4d-%2d-%2dT%2d:%2d:%2d%c", &Y, &MO, &D, &H, &MI, &S, &REST) == 6 && DATE_OK(Y, MO, D) &&
              H >= 0 && H < 24 && MI >= 0 && MI < 60 && S >= 0 && S < 60;
    if (!OK) {
        DCN_REFUSE(A, 400, "DATE_TIME MUST BE LIKE 2026-12-31T23:59:00");
        return;
    }
    if (!format_datetime(T->valuestring)) {
        DCN_REFUSE(A, 400, "THIS TIME DOES NOT EXIST IN THE TIME ZONE OF THE DEVICE");
        return;
    }
    SOURCE = "BY HAND";
    strlcpy(A->FIELDS, "DATE_TIME", sizeof(A->FIELDS));
    DCN_SAY(A, "DATE AND TIME SET");
}

void SYSTEM_DATE_TIME_URI_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/clock/set", .PLACE = "CLOCK", .APPLY = CLOCK_SET_APPLY, .METHODS = DCN_POST, .MODULE = MODULE_CLOCK, .RIGHT = RIGHT_CONTROL},
    };
    DCN_API_REGISTER(R, 1);
}
