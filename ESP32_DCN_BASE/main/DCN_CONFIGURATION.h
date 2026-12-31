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

    char     AUTOMATION_LOCAL_CREATE_DATE_TIME[30];
    char     AUTOMATION_LOCAL_CREATE_DATE     [15];
    char     AUTOMATION_LOCAL_CREATE_TIME     [15];
    
    char     AUTOMATION_DEVICE_NAME[32]; 
   
    uint16_t AUTOMATION_STORAGE_COUNT;
    uint16_t AUTOMATION_STORAGE_RATE;
    
     
    
    char     SLAVE_FOLDER_NAME[32];
    char     DCN_FOLDER_NAME  [32];
    
    char     DCN_RESET_REASON_STR[20];
    
    char     DCN_AREA_NAME[32];
    char     DCN_ZONE_NAME[32];
    char     DCN_GROUP_NAME[32];
    char     DCN_SYSTEM_STATUS[32];
    
    uint64_t DCN_UPTIME;
    char DCN_UPTIME_STR[32];

    bool SLAVE_COMM_ERR_OFF_STATE;
    
    
    uint32_t  BOOT_COUNT;

}DEVICE_LOGGER_STRUCT;
 
extern DEVICE_LOGGER_STRUCT DEVICE_LOGGER;

void INIT_DCN_SYSTEM(void);              // MAC address, serial number and the values below
void DEVICE_LOGGER_USE(void);            // copies the settings topics DEVICE and LOGGING into DEVICE_LOGGER
void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG);
void DCN_LIVE_HEAD_ADD(cJSON *O);        // the first fields of the live JSON of the first DCN program
uint8_t ESP_LAST_RESET_REASON();
#endif /* MAIN_DCN_CONFIGURATION_H_ */
