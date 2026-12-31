#include "ETHERNET_CONFIGURATION.h"
#include "HEAP_DEBUG.h"


#include <stdint.h>
#include "esp_http_server.h"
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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"


#include "RTC_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>

#include "DCN_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"



/////SBC_INFORMATION 
char     SBC_IP[IP_ADDR_STR_MAX_LEN] = {0};
 char    FULL_URL_SBC_IP[40]  = {0};
 
NVS_STORAGE_STRUCT  NVS_STORAGE = {0};
DEVICE_LOGGER_STRUCT DEVICE_LOGGER = {0};
#define HTTP_SBC_INFO_MAX_RETRY_COUNT 3


/* Fixed values. The settings follow in DEVICE_LOGGER_USE(). */
static void DEVICE_LOGGER_START(void) {
    memset(&DEVICE_LOGGER, 0, sizeof(DEVICE_LOGGER));
    strlcpy(DEVICE_LOGGER.SLAVE_FOLDER_NAME, "DEFAULT_FOLDER", sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME));
    strlcpy(DEVICE_LOGGER.DCN_SYSTEM_STATUS, "ONLINE", sizeof(DEVICE_LOGGER.DCN_SYSTEM_STATUS));
    DEVICE_LOGGER.SLAVE_COMM_ERR_OFF_STATE = true;
}

/* CHANGE 2026-12-28: the values come from the settings topics DEVICE and LOGGING.
 * REASON: the whole struct was stored in NVS, and the page saved the received text without a check. */
void DEVICE_LOGGER_USE(void) {
    DEVICE_SET_t D;
    LOGGING_SET_t L;
    SETTINGS_GET(SET_DEVICE, &D);
    SETTINGS_GET(SET_LOGGING, &L);
    strlcpy(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, D.DEVICE_NAME, sizeof(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME));
    strlcpy(NVS_STORAGE.DEVICE_NAME_NVS_STR, D.DEVICE_NAME, sizeof(NVS_STORAGE.DEVICE_NAME_NVS_STR));
    strlcpy(DEVICE_LOGGER.DCN_ZONE_NAME, D.ZONE_NAME, sizeof(DEVICE_LOGGER.DCN_ZONE_NAME));
    strlcpy(DEVICE_LOGGER.DCN_AREA_NAME, D.AREA_NAME, sizeof(DEVICE_LOGGER.DCN_AREA_NAME));
    strlcpy(DEVICE_LOGGER.DCN_GROUP_NAME, D.GROUP_NAME, sizeof(DEVICE_LOGGER.DCN_GROUP_NAME));
    DEVICE_LOGGER.AUTOMATION_STORAGE_RATE = L.DEVICE_STORAGE_RATE;
    DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT = L.DEVICE_STORAGE_COUNT;
}

uint8_t ESP_LAST_RESET_REASON(){
	
    esp_reset_reason_t reason = esp_reset_reason();
     printf("\nReset Reason Code: %d\n", reason);

    const char *reason_desc = "Unknown reset reason";  // Default description

     switch (reason) {
		 
        case ESP_RST_POWERON:
            reason_desc = "Power-on reset"; 
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"POWER RST",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_SW:
            reason_desc = "Software reset via esp_restart()";
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"SOFT RST",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_PANIC:
            reason_desc = "Exception/panic reset (WDT timeout, crash)";
             strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"PANIC",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_TASK_WDT:
            reason_desc = "Task Watchdog Timer (TWDT) timeout";
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"TASK WDT",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_INT_WDT:
            reason_desc = "Interrupt Watchdog Timer (IWDT) timeout";
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"INTR WDT",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_BROWNOUT:
            reason_desc = "Brownout detected (low voltage)";
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"BRWNOUT RST",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_SDIO:
            reason_desc = "Reset via SDIO";
             strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"RST SDIO",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_DEEPSLEEP:
            reason_desc = "Wake-up from deep sleep";
            strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"DEEP SLEEP",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        case ESP_RST_EXT:
            reason_desc = "External reset (RESET button pressed)";
             strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"EXT POWER",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
            break;
        default:
           strncpy(DEVICE_LOGGER.DCN_RESET_REASON_STR,"UNKNOWN",sizeof(DEVICE_LOGGER.DCN_RESET_REASON_STR));
           break;
      }

        DEVICE_LOGGER.BOOT_COUNT++;
        printf("Reset Reason: %s[%s]\n", reason_desc,DEVICE_LOGGER.DCN_RESET_REASON_STR);
     
  // uint16_t CSV_LEN = snprintf(reset_reason_str, sizeof(reset_reason_str), "%s/%s  || CODE_REASON: %d || %s \n",DATE_buffer,TIME_buffer, reason, reason_desc);
   return  reason;
}


cJSON * DCN_INFORMATION_GET_HANDLER(){
	
    cJSON *root = cJSON_CreateObject();
     if(root == NULL){
         ESP_LOGE("DCN_INFORMATION_GET_HANDLER","Error creating JSON root object\n");
        return NULL;
    }
    
    cJSON *dcn_logger = cJSON_CreateObject();
     if(dcn_logger == NULL){
         ESP_LOGE("DCN_INFORMATION_GET_HANDLER","Error creating JSON dcn_logger object\n");
        if(root){ cJSON_Delete(root);}
        return NULL;
    }

    cJSON_AddStringToObject(dcn_logger,"DCN_WIFI_SSID", strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE)> 0 ?WIFI_CREDENTIAL.AP_SSID_STA_MODE: "NOT CONFIGURED");
     
    cJSON_AddStringToObject(dcn_logger, "DCN_STATION_IP", WIFI_CREDENTIAL.STA_IP_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_ACCESS_POINT_IP", WIFI_CREDENTIAL.AP_LOCAL_IP_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_WIFI_MODE",
                            WIFI_CREDENTIAL.MODE == WIFI_USE_STATION ? "STATION_MODE"
                            : WIFI_CREDENTIAL.MODE == WIFI_USE_HOTSPOT
                                ? "ACCESS_POINT_MODE"
                                : "DUAL_MODE"); // ACCESS_POINT_MODE || STATION_MODE

    snprintf(TEMP_CHAR_20_STR,sizeof(TEMP_CHAR_20_STR),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(dcn_logger, "DCN_WIFI_STRENGTH", TEMP_CHAR_20_STR);
    
    // Add DCN parameters
    cJSON_AddStringToObject(dcn_logger, "DCN_SERIAL_NUMBER", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(dcn_logger, "DCN_MAC_ADDRESS",  NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_IP_ADDRESS", NVS_STORAGE.DCN_IP_ADDRESS); 
    cJSON_AddStringToObject(dcn_logger, "DCN_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);

    cJSON_AddStringToObject(dcn_logger, "DCN_ZONE_NAME",         DEVICE_LOGGER.DCN_ZONE_NAME);
    cJSON_AddStringToObject(dcn_logger, "DCN_SYSTEM_STATUS",         DEVICE_LOGGER.DCN_SYSTEM_STATUS);
    cJSON_AddStringToObject(dcn_logger, "DCN_TIME",        DATE_TIME_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_UPTIME",         DEVICE_LOGGER.DCN_UPTIME_STR);
    
 
    cJSON_AddStringToObject(dcn_logger, "DCN_ESP_SOF_VER", IDF_VER);
    cJSON_AddStringToObject(dcn_logger, "DCN_ESP_HAR_VER", "V11.1");


    cJSON_AddItemToObject(root, "DCN_LOGGER_DATA", dcn_logger);
    return root;
  
}


void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG){
	
       static uint8_t HTTP_SBC_INFO_RETRY_COUNT = 0;
       vTaskDelay(1000 / portTICK_PERIOD_MS);

       if (NETWORK_UP() && strlen(SBC_IP) < 12) {
           ESP_LOGE("SEND_DCN_INFO_SBC",
                    "SBC_IP or WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ERROR! FAILED TO TO SEND HTTP REQUEST");
           esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
           return;
       }

         snprintf(FULL_URL_SBC_IP,sizeof(FULL_URL_SBC_IP),"%s%s%s",SBC_IP_HEAD,SBC_IP,SBC_IP_TAIL);
         ESP_LOGW("SEND_DCN_INFO_SBC","FULL_URL_SBC_IP SBC: %s",FULL_URL_SBC_IP);


    cJSON *root = DCN_INFORMATION_GET_HANDLER();
    if(!root){
        ESP_LOGE("SEND_DCN_INFO_SBC", "Failed to create JSON");
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY);
        return; 
    }
      
     char *TEMP_DATA = NULL;
    if(root){
    TEMP_DATA = cJSON_PrintUnformatted(root);
     cJSON_Delete(root);}  // Now safe to delete root
    if(!TEMP_DATA){
        ESP_LOGE("SEND_DCN_INFO_SBC", "Failed to print JSON");
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY);
        return;
    }


     HTTP_CLIENT_RESPOND_DATA_FLAG =  true;
    uint16_t  status_code = PERFORM_HTTP_REQUEST(1, FULL_URL_SBC_IP, HTTP_METHOD_POST, TEMP_DATA, "application/json", NULL, 0);
    
    if(TEMP_DATA){free(TEMP_DATA);TEMP_DATA = NULL;}
   
     vTaskDelay(1000 / portTICK_PERIOD_MS);
     
    if(status_code == 200){
           ESP_LOGI("SEND_DCN_INFO_SBC","DCN INFORMATION SUCCESSFULL SEND TO SBC");
           HTTP_SBC_INFO_RETRY_COUNT =0; 
          if(http_res && http_res->response ){DATE_TIME_JSON_PARSE(http_res->response); }

         if (http_res){
         if (http_res->response){ free(http_res->response); }
         free(http_res); http_res = NULL;
        }

         if(MQTT_RE_INTIALIZED_FLAG){
	     vTaskDelay(  200  / portTICK_PERIOD_MS);   
         esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, CONNECT_MQTT, NULL, 0, portMAX_DELAY); 
         }
   
   
    }else{
	    ESP_LOGE("SEND_DCN_INFO_SBC", "DCN_SBC_INFORMATION POST DATA FAIL, status code: %d", status_code);
		HTTP_SBC_INFO_RETRY_COUNT ++; 
		if(HTTP_SBC_INFO_RETRY_COUNT >= HTTP_SBC_INFO_MAX_RETRY_COUNT){
			 ESP_LOGE("SEND_DCN_INFO_SBC", "HTTP_SBC_INFO_RETRY_COUNT MAX ATTEMPTED RICH FIND SBC :  %d/%d" ,HTTP_SBC_INFO_RETRY_COUNT, HTTP_SBC_INFO_MAX_RETRY_COUNT);
			 HTTP_SBC_INFO_RETRY_COUNT = 0;
			 vTaskDelay(  500  / portTICK_PERIOD_MS);       
	        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
		}else{      
	        vTaskDelay(  500  / portTICK_PERIOD_MS);  
           esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY);
        }
       
    }

}

void INIT_DCN_SYSTEM(void) {
    uint8_t MAC[6] = {0};
    DEVICE_SET_t S;
    DEVICE_LOGGER_START();
    ESP_LAST_RESET_REASON();
    esp_efuse_mac_get_default(MAC);
    snprintf(NVS_STORAGE.ESP32_MAC_ADDRESS_STR, sizeof(NVS_STORAGE.ESP32_MAC_ADDRESS_STR), "%02X:%02X:%02X:%02X:%02X:%02X", MAC[0],
             MAC[1], MAC[2], MAC[3], MAC[4], MAC[5]);
    /* CHANGE 2026-12-28: the MAC address until a serial number is set. TODO: CONFIRM.
     * REASON: every device had the same number. */
    SETTINGS_GET(SET_DEVICE, &S);
    if (S.SERIAL_NUMBER[0] != '\0') {
        strlcpy(NVS_STORAGE.SERIAL_NUMBER_STRING, S.SERIAL_NUMBER, sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING));
    } else {
        snprintf(NVS_STORAGE.SERIAL_NUMBER_STRING, sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING), "%02X%02X%02X%02X%02X%02X", MAC[0], MAC[1],
                 MAC[2], MAC[3], MAC[4], MAC[5]);
    }
    strlcpy(DEVICE_LOGGER.DCN_FOLDER_NAME, NVS_STORAGE.SERIAL_NUMBER_STRING, sizeof(DEVICE_LOGGER.DCN_FOLDER_NAME));
    DEVICE_LOGGER_USE();
    ESP_LOGI("INIT_DCN_SYSTEM", "MAC %s, serial number %s%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR, NVS_STORAGE.SERIAL_NUMBER_STRING,
             S.SERIAL_NUMBER[0] != '\0' ? "" : " (not set, this is the MAC address)");
}

void DCN_LIVE_HEAD_ADD(cJSON *O) {
    char STRENGTH[24];
    snprintf(STRENGTH, sizeof(STRENGTH), "%d dbi:(%d%%)", WIFI_CREDENTIAL.RSSI_DBI, WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(O, "DCN_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(O, "DCN_SERIAL_NO", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(O, "DCN_MAC", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(O, "DCN_UPTIME", DEVICE_LOGGER.DCN_UPTIME_STR);
    cJSON_AddStringToObject(O, "AREA_NAME", DEVICE_LOGGER.DCN_AREA_NAME);
    cJSON_AddStringToObject(O, "ZONE_NAME", DEVICE_LOGGER.DCN_ZONE_NAME);
    cJSON_AddStringToObject(O, "GROUP_NAME", DEVICE_LOGGER.DCN_GROUP_NAME);
    cJSON_AddStringToObject(O, "SYSTEM_STATUS", DEVICE_LOGGER.DCN_SYSTEM_STATUS);
    cJSON_AddStringToObject(O, "WIFI_CONNECTED_RSSI_EVA_STR", WIFI_CREDENTIAL.RSSI_EVA_STR);
    cJSON_AddStringToObject(O, "WIFI_STRENGTH", STRENGTH);
}
