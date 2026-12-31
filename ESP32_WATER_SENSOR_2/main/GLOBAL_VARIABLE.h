/*
 * GLOBAL_VARIABLE.h
 *
 *  Created on: 29-Nov-2025
 *      Author: Acer
 */

#pragma once

#include <time.h>
#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>
//#include <SAMPLES_CONFIGURATION.h>
// all your typedefs go here (enum, structs, union, etc.)
// (I’m just showing the last one for brevity)

//// PASSWORD
#define CONFIG_EXAMPLE_BASIC_AUTH 1
#define BASIC_AUTH_USERID "ADMIN"
#define BASIC_AUTH_USERNAME "ADMIN"
#define BASIC_AUTH_PASSWORD "ADMIN@123"
// #define SV_AUTH_PASSWORD "ADMIN@123"
#define IP_ADDR_STR_MAX_LEN      16


 #define ONLY_SIREN_SYSTEM_RUN_FLAG false

#define EXTRACT_AND_SCALE(high, low,scale) (((high) << 8) | (low))

//=====================================
//#define ESP32_S3_PINOUT_ENABLE
//=====================================

#define USER_ID_MAX_LEN                15


typedef union{
	

    float    val_float; // 4-BYTE
    uint32_t val_long;   // 4-BYTE
    uint16_t val_int[2]; // 4- BYTE 
    uint8_t  val_char[4]; // 4BYTE 

} mem_val_struct;

 
///DEBUGGING FUNCTION 
extern esp_err_t err;
extern bool HEAP_DEBUG;
extern bool REPORT_DEBUG;
extern bool UART_DEBUG;
extern bool PRINT_DEBUG;
extern bool SYSTEM_DEBUG;
extern bool WDT_DEBUG ;
extern bool DATE_TIME_DEBUG;
extern bool MQTT_DEBUG;
extern bool PROFILE_DEBUG;
extern bool SOFT_ALARM_DEBUG;
extern bool MDNS_DEBUG;
extern bool HTTP_SERVER_DEBUG;


extern bool user_authentication_enabled_flag;

extern bool TEMP_RESULT_FLAG[10];
extern float TEMP_FLOAT;
extern char *TEMP_CHAR_STR;
extern char TEMP_CHAR_20_STR[20];
extern char     TEMP_CHAR_50_STR[50];
extern uint8_t TEMP_UINT8;
extern uint16_t TEMP_UINT16;
extern uint32_t TEMP_UINT32;

extern time_t  display_time ;
extern time_t  elapsed_time ;
extern char    elapsed_time_hms [10];
extern char    duration_time_hms[10] ;

extern char  RESPOND_STATUS_CONTENT[50];
extern char  *RESPOND_STATUS_STATUS_CONTENT;

typedef struct{

  char  LATITUDE[15];
  char  LONGITUDE[15];
  char  ADDRESS[150];
  char  CITY[20];
  char  STATE[20];

}FETCH_ADDRESS_STRUCT;

  esp_err_t LIVE_DATA_CONVERT_JSON();
  char *LIVE_DATA_Copy(void);
 extern char*    LIVE_DATA_CONTENT ;
 extern size_t   LIVE_TEMP_DATA_LEN ;
 extern char *   LIVE_TEMP_DATA ;
void       API_http_server_task();





