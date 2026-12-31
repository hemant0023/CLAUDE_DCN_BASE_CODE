#ifndef MAIN_DCN_CONFIGURATION_H_
#define MAIN_DCN_CONFIGURATION_H_


#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>
#include <esp_err.h>
#include "cJSON.h"
#include <HTTP_SERVER.h>


#define SBC_IP_HEAD "http://"
#define SBC_IP_TAIL ":5000/api/addesp"
#define IP_ADDR_STR_MAX_LEN      16



extern char    SBC_IP[IP_ADDR_STR_MAX_LEN];
extern char    FULL_URL_SBC_IP[40];

typedef struct {

    char dcn_hostname_TOKEN[25];
    char ESP32_MAC_ADDRESS_STR[20];
	char SERIAL_NUMBER_STRING [20];
    char DEVICE_NAME_NVS_STR  [32];
    char DCN_IP_ADDRESS[20];
    char DCN_APP_VERSION[6];
    char DCN_HAR_VERSION[6];
    
}NVS_STORAGE_STRUCT;

extern  NVS_STORAGE_STRUCT  NVS_STORAGE;


typedef struct{

    char BLE_NAME[25];
    char BLE_MAC[18];
    char BLE_STATUS[15];
    char BLE_VERSION[15];
    char BLE_STENGTH[10];

}BLUETOOTH_INFO_T;


typedef struct{

    char     AUTOMATION_LOCAL_CREATE_DATE_TIME[30];
    char     AUTOMATION_LOCAL_CREATE_DATE     [15];
    char     AUTOMATION_LOCAL_CREATE_TIME     [15];
    
    char     AUTOMATION_DEVICE_NAME[32]; 
    char     AUTOMATION_PROTOCOL[15];
   
    int16_t  AUTOMATION_STORAGE_COUNT;
    int16_t  AUTOMATION_STORAGE_RATE;
    uint16_t AUTOMATION_SCAN_RATE;
    
     
    char     AUTOMATION_BAUD_RATE[10];
    char     AUTOMATION_PARITY[10];
    char     AUTOMATION_STOP_BITS[5];
    char     AUTOMATION_DATA_BITS[5];
    
    char     SLAVE_FOLDER_NAME[32];
    char     DCN_FOLDER_NAME  [32];
    
    char     DCN_RESET_REASON_STR[20];
    
    char     DCN_AREA_NAME[32];
    char     DCN_ZONE_NAME[32];
    char     DCN_GROUP_NAME[32];
    char     DCN_SYSTEM_STATUS[32];
    
    uint64_t DCN_UPTIME;
    char DCN_UPTIME_STR[32];

    uint32_t DCN_BATTERY_STATUS;
    
    uint16_t SLAVE_COMM_ERR_MAX_COUNT;
    bool SLAVE_COMM_ERR_OFF_STATE;
    
    
    uint16_t  INVENTORY;
    char      SERVER_URL[60];
    char     SET_DATE_TIME[45];
    char     SAMPLE_LIFE_TIME[45];
    char     SERVER_LAST_SYNC[45];
    uint16_t SERVER_SYNC_TIME;
    uint16_t SERVER_DELAY;

    BLUETOOTH_INFO_T BLUETOOTH_INFO;

    uint32_t  BOOT_COUNT;

}DEVICE_LOGGER_STRUCT;
 
extern DEVICE_LOGGER_STRUCT DEVICE_LOGGER;

typedef struct {
   
   char PARAMETER_NAME[25];
   char ADDRESS_KEY[32];
   char UPDATED_VALUE[32];
   char STATUS[20];
   char REASON[32];
    
}STATUS_STRUCT;


typedef struct {
	
char SLAVE_NAME[32];
bool RESULT_ALLOCATED;
uint8_t RESULT_COUNT;
uint8_t MAX_RESULT_COUNT;
 
STATUS_STRUCT *STATUS_RESULT;

}RESPOND_STATUS_STRUCT;
void INIT_DCN_SYSTEM();
//cJSON * DCN_INFORMATION_GET_HANDLER();
 void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG);

esp_err_t INIT_UART_NVS_DATA();
uint8_t ESP_LAST_RESET_REASON();
void RESPOND_STATUS_WRITE_RESULTS_TO_JSON(uint8_t AVA_SLAVE, RESPOND_STATUS_STRUCT *results);
esp_err_t DEVICE_LOGGER_DATA_handler(httpd_req_t *req);
void CLEAR_DEVICE_LOGGGER_CONFIGURATION_NVS_NVS(void);
esp_err_t SERIAL_NUMBETR_CONFIGURATION_HANDLER(httpd_req_t *req);
void DCN_SYSTEM_HTTPD_REGISTER_URI_HANDLERS(httpd_handle_t server);
#endif /* MAIN_DCN_CONFIGURATION_H_ */
