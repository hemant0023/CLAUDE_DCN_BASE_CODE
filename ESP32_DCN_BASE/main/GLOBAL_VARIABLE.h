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
// all your typedefs go here (enum, structs, union, etc.)
// (I’m just showing the last one for brevity)

#define IP_ADDR_STR_MAX_LEN      16


#define EXTRACT_AND_SCALE(high, low,scale) (((high) << 8) | (low))

//=====================================
/* The pins and limits of the board are in BOARD_CONFIG.h. */
//=====================================


typedef union{
	

    float    val_float; // 4-BYTE
    uint32_t val_long;   // 4-BYTE
    uint16_t val_int[2]; // 4- BYTE 
    uint8_t  val_char[4]; // 4BYTE 

} mem_val_struct;

 
///DEBUGGING FUNCTION 
extern __thread esp_err_t err;       // one copy per task, so two tasks cannot change each other's result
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
extern bool TCA_DEBUG;    // inputs and interrupts of the TCA9555
extern bool MODBUS_DEBUG; // requests and answers


extern char TEMP_CHAR_20_STR[20];

extern time_t  elapsed_time ;
extern char    elapsed_time_hms [10];

extern char  RESPOND_STATUS_CONTENT[50];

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
void       API_http_server_task(void);


