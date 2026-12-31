#include "PUMP_CONTROL.h"
#include "PUMP_BOARD.h"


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

//#include "I2C_CONFIGURATION.h"
#include "RTC_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include <CUSTUM_NVS_CONFIGURATION.h>
//#include "SIREN_SYSTEM.h"
//#include "TCA9555_GPIO_EXT.h"
#include <UART_CONFIGURATION.h>
//#include "OTHERS_CHANNEL_MODBUS.h"

#include "DCN_CONFIGURATION.h"
//#include "BLUTOOTH.h"
#include "SD_CARD.h"

#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "JWT_AUTH.h"

//#include "DCN_NODE_CLIENT.h"

/////SBC_INFORMATION 
char     SBC_IP[IP_ADDR_STR_MAX_LEN] = {0};
 char    FULL_URL_SBC_IP[40]  = {0};
 
NVS_STORAGE_STRUCT  NVS_STORAGE = {0};
DEVICE_LOGGER_STRUCT DEVICE_LOGGER = {0};
#define HTTP_SBC_INFO_MAX_RETRY_COUNT 3


void RESPOND_STATUS_WRITE_RESULTS_TO_JSON(uint8_t AVA_SLAVE, RESPOND_STATUS_STRUCT *results);
esp_err_t DEVICE_LOGGER_DATA_handler(httpd_req_t *req);

void RESPOND_STATUS_WRITE_RESULTS_TO_JSON(uint8_t AVA_SLAVE, RESPOND_STATUS_STRUCT *results){
    
     if (!results || AVA_SLAVE == 0){
        ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT", "Invalid args to RESPOND_STATUS_WRITE_RESULTS_TO_JSON");
        return;
    }
    
    cJSON *root = cJSON_CreateObject();
    if (root == NULL){
        ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error creating JSON root object\n");
        return;
    }
    
    cJSON *SLAVE_obj = cJSON_CreateObject();
    if (SLAVE_obj == NULL){
        ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error creating JSON SLAVE_obj\n");
        if (root) {cJSON_Delete(root); }
        return;
    }
    
    for (int8_t SLAVE_POS = 0; SLAVE_POS < AVA_SLAVE; SLAVE_POS++){
      
        ESP_LOGI("RESPOND_STATUS_STATUS_CONTENT"," RESULT_COUNT [ %d] : %d / %d\n",SLAVE_POS ,results[SLAVE_POS].RESULT_COUNT, results[SLAVE_POS].MAX_RESULT_COUNT );         

         if( results[SLAVE_POS].RESULT_ALLOCATED == false && results[SLAVE_POS].STATUS_RESULT == NULL && strlen(results[SLAVE_POS].SLAVE_NAME) < 1){
            ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error: STATUS_RESULT is NULL FOR SLAVE : %s\n", results[SLAVE_POS].SLAVE_NAME);
            continue; }
       
        if(results[SLAVE_POS].RESULT_COUNT == 0 || results[SLAVE_POS].RESULT_COUNT >  results[SLAVE_POS].MAX_RESULT_COUNT ){
		   ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error results[SLAVE_POS].RESULT_COUNT : %d / %d\n", results[SLAVE_POS].RESULT_COUNT, results[SLAVE_POS].MAX_RESULT_COUNT );
		   continue; }
      
 
        cJSON *status_obj = cJSON_CreateObject();
        if (status_obj == NULL){
             ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error creating JSON status_obj for SLAVE :  %d\n", SLAVE_POS);
             continue; }
            
       
        bool has_valid_entries = false;  

       
         if( results[SLAVE_POS].RESULT_COUNT >  results[SLAVE_POS].MAX_RESULT_COUNT ){
		     results[SLAVE_POS].RESULT_COUNT = results[SLAVE_POS].MAX_RESULT_COUNT;
		   }
      
        for (uint8_t i = 0; i < results[SLAVE_POS].RESULT_COUNT; i++){
			
            STATUS_STRUCT *status = &results[SLAVE_POS].STATUS_RESULT[i];
            if (status == NULL){
                 ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error: STATUS_STRUCT is NULL FOR RESULT : %d\n", i);
                 continue;
              }


            cJSON *json_entry = cJSON_CreateObject();
            if (json_entry == NULL){
                ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error creating JSON object for result :%d\n", i);
                continue;
            }
            
            cJSON_AddStringToObject(json_entry, "PARAMETER_NAME", strlen(status->PARAMETER_NAME) >= 2 ? status->PARAMETER_NAME : "N/A");
            cJSON_AddStringToObject(json_entry, "UPDATED_VALUE", strlen(status->UPDATED_VALUE) >= 2 ? status->UPDATED_VALUE : "N/A");
            cJSON_AddStringToObject(json_entry, "STATUS", strlen(status->STATUS) >= 2 ? status->STATUS : "N/A");
            cJSON_AddStringToObject(json_entry, "REASON", strlen(status->REASON) >= 2 ? status->REASON : "N/A");


            if ( status->ADDRESS_KEY[0] != '\0' && strlen(status->ADDRESS_KEY) >= 2 ){
                cJSON_AddItemToObject(status_obj, status->ADDRESS_KEY, json_entry);
                has_valid_entries = true;  // Mark that we added valid data
            } else{
                 ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Warning: Empty ADDRESS_KEY for slave : %s\n", results[SLAVE_POS].SLAVE_NAME);
                if (json_entry) { cJSON_Delete(json_entry); }
            }
        
        }

   
        if (has_valid_entries && strlen(results[SLAVE_POS].SLAVE_NAME) >= 1) {
            cJSON_AddItemToObject(SLAVE_obj, results[SLAVE_POS].SLAVE_NAME, status_obj);
        }else{
			 ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Error creating results[SLAVE_POS].SLAVE_NAME :\n");
              if (status_obj) { cJSON_Delete(status_obj);}
            }
    
    }
    
    if (strlen(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME) >= 2){
		
        cJSON_AddItemToObject(root, DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, SLAVE_obj);
   
    }else{
		
		 snprintf(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,sizeof(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME), "DCN-%s",NVS_STORAGE.SERIAL_NUMBER_STRING);
         cJSON_AddItemToObject(root, DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, SLAVE_obj);
    }

    
    char *TEMP_DATA = cJSON_PrintUnformatted(root);
     if(root){ cJSON_Delete(root); }
    if (TEMP_DATA == NULL){
		RESPOND_STATUS_STATUS_CONTENT = NULL;
        return;
    }
    

    if(RESPOND_STATUS_STATUS_CONTENT){
       free(RESPOND_STATUS_STATUS_CONTENT);
       RESPOND_STATUS_STATUS_CONTENT = NULL;
    }

    RESPOND_STATUS_STATUS_CONTENT = (char*)malloc(strlen(TEMP_DATA) + 2);
    if(RESPOND_STATUS_STATUS_CONTENT == NULL){
	ESP_LOGE("RESPOND_STATUS_STATUS_CONTENT","Memory allocation failed for RESPOND_STATUS_STATUS_CONTENT\n");
    if(TEMP_DATA){ free(TEMP_DATA); TEMP_DATA = NULL; }
        return;
    }
    
    if(RESPOND_STATUS_STATUS_CONTENT){
       memset(RESPOND_STATUS_STATUS_CONTENT, 0, strlen(TEMP_DATA) + 2);
       strcpy(RESPOND_STATUS_STATUS_CONTENT, TEMP_DATA);
       RESPOND_STATUS_STATUS_CONTENT[strlen(TEMP_DATA)] = '\n';
       RESPOND_STATUS_STATUS_CONTENT[strlen(TEMP_DATA) + 1] = '\0';
     }
   
  
   if(TEMP_DATA){ free(TEMP_DATA); TEMP_DATA = NULL; }
   
} 
 esp_err_t Convert_DEVICE_LOGGGER_JSON_TO_STRING(const char * CONTENT){
	 
	
     cJSON *root = cJSON_Parse(CONTENT);
     if(root == NULL){
		ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "Error parsing JSON");
         return ESP_FAIL;
     }
     
     cJSON *DEVICE_CONFIG = cJSON_GetObjectItem(root, "DEVICE_LOGGER_INFORMATION");
     if (DEVICE_CONFIG == NULL){
       	ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_CONFIGURATION not found in JSON");
        if(root){cJSON_Delete(root); }
         return ESP_FAIL;
     }
   
    cJSON *temp;

     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_NAME");
     if (temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, temp->valuestring, sizeof(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME) - 1);
         DEVICE_LOGGER.AUTOMATION_DEVICE_NAME[sizeof(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME) - 1] = '\0';
         strncpy(NVS_STORAGE.DEVICE_NAME_NVS_STR, temp->valuestring, sizeof(NVS_STORAGE.DEVICE_NAME_NVS_STR) - 1);
         NVS_STORAGE.DEVICE_NAME_NVS_STR[sizeof(NVS_STORAGE.DEVICE_NAME_NVS_STR) - 1] = '\0';

         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_NAME: %s", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
     }else{
       //  strcpy(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME, "NULL");
        // strcpy(NVS_STORAGE.DEVICE_NAME_NVS_STR,"DCN");
     }
     
     
     
     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "ZONE_NAME");
     if (temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.DCN_ZONE_NAME, temp->valuestring, sizeof(DEVICE_LOGGER.DCN_ZONE_NAME) - 1);
         DEVICE_LOGGER.DCN_ZONE_NAME[sizeof(DEVICE_LOGGER.DCN_ZONE_NAME) - 1] = '\0';
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "ZONE_NAME: %s", DEVICE_LOGGER.DCN_ZONE_NAME);
     }else{
       // strncpy(DEVICE_LOGGER.DCN_ZONE_NAME, "N/A", sizeof(DEVICE_LOGGER.DCN_ZONE_NAME) - 1);
       // DEVICE_LOGGER.DCN_ZONE_NAME[sizeof(DEVICE_LOGGER.DCN_ZONE_NAME) - 1] = '\0';
     }
     
     
      temp = cJSON_GetObjectItem(DEVICE_CONFIG, "AREA_NAME");
     if (temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.DCN_AREA_NAME, temp->valuestring, sizeof(DEVICE_LOGGER.DCN_AREA_NAME) - 1);
         DEVICE_LOGGER.DCN_AREA_NAME[sizeof(DEVICE_LOGGER.DCN_AREA_NAME) - 1] = '\0';
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "AREA_NAME: %s", DEVICE_LOGGER.DCN_AREA_NAME);
     }else{
     //   strncpy(DEVICE_LOGGER.DCN_AREA_NAME, "N/A", sizeof(DEVICE_LOGGER.DCN_AREA_NAME) - 1);
        //DEVICE_LOGGER.DCN_AREA_NAME[sizeof(DEVICE_LOGGER.DCN_AREA_NAME) - 1] = '\0';
     }
     
        
      temp = cJSON_GetObjectItem(DEVICE_CONFIG, "GROUP_NAME");
     if (temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.DCN_GROUP_NAME, temp->valuestring, sizeof(DEVICE_LOGGER.DCN_GROUP_NAME) - 1);
         DEVICE_LOGGER.DCN_GROUP_NAME[sizeof(DEVICE_LOGGER.DCN_GROUP_NAME) - 1] = '\0';
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "GROUP_NAME: %s", DEVICE_LOGGER.DCN_GROUP_NAME);
     }else{
       // strncpy(DEVICE_LOGGER.DCN_GROUP_NAME, "N/A", sizeof(DEVICE_LOGGER.DCN_GROUP_NAME) - 1);
       // DEVICE_LOGGER.DCN_GROUP_NAME[sizeof(DEVICE_LOGGER.DCN_GROUP_NAME) - 1] = '\0';
     }
     
    
      
    temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_DATA_SCAN_RATE");
     if(temp && cJSON_IsString(temp)) {
       DEVICE_LOGGER.AUTOMATION_SCAN_RATE = atoi(temp->valuestring);
       ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_DATA_SCAN_RATE: %d", DEVICE_LOGGER.AUTOMATION_SCAN_RATE);
     }else if(temp && cJSON_IsNumber(temp)){
       DEVICE_LOGGER.AUTOMATION_SCAN_RATE = cJSON_GetNumberValue(temp);
       ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_DATA_SCAN_RATE: %d", DEVICE_LOGGER.AUTOMATION_SCAN_RATE);
       }
        
       if( DEVICE_LOGGER.AUTOMATION_SCAN_RATE < 300){
		   DEVICE_LOGGER.AUTOMATION_SCAN_RATE = 300;
           ESP_LOGW("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_DATA_SCAN_RATE is less than 300, setting to 300");
	   }
     

     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_STORAGE_COUNT");
     if (temp && cJSON_IsString(temp)) {
         DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT = atoi(temp->valuestring);
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_STORAGE_COUNT: %d", DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT);
      }else if(temp && cJSON_IsNumber(temp)){
		  DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT = cJSON_GetNumberValue(temp);
          ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_STORAGE_COUNT: %d", DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT);
     } 


     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_STORAGE_RATE");
     if(temp && cJSON_IsString(temp)){
         DEVICE_LOGGER.AUTOMATION_STORAGE_RATE = atoi(temp->valuestring);
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_STORAGE_RATE: %d", DEVICE_LOGGER.AUTOMATION_STORAGE_RATE);   
     }else if(temp && cJSON_IsNumber(temp)){
         DEVICE_LOGGER.AUTOMATION_STORAGE_RATE =  cJSON_GetNumberValue(temp);
        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_STORAGE_RATE: %d", DEVICE_LOGGER.AUTOMATION_STORAGE_RATE);
    }
     
   
     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_PROTOCOL");
     if (temp && cJSON_IsString(temp)) {
       //  strcpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL, temp->valuestring);
       strncpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL, "MODBUS_RTU", sizeof(DEVICE_LOGGER.AUTOMATION_PROTOCOL) - 1);
       DEVICE_LOGGER.AUTOMATION_PROTOCOL[sizeof(DEVICE_LOGGER.AUTOMATION_PROTOCOL) - 1] = '\0';

       ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_PROTOCOL: %s", DEVICE_LOGGER.AUTOMATION_PROTOCOL);
     } else {
      
     }
     
     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_BAUD_RATE");
     if(temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.AUTOMATION_BAUD_RATE, temp->valuestring, sizeof(DEVICE_LOGGER.AUTOMATION_BAUD_RATE) - 1);
         DEVICE_LOGGER.AUTOMATION_BAUD_RATE[sizeof(DEVICE_LOGGER.AUTOMATION_BAUD_RATE) - 1] = '\0';

         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_BAUD_RATE: %s", DEVICE_LOGGER.AUTOMATION_BAUD_RATE);
     }else{
       //  strcpy(DEVICE_LOGGER.AUTOMATION_BAUD_RATE, "NULL");
     }
     
     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_PARITY");
     if(temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.AUTOMATION_PARITY, temp->valuestring, sizeof(DEVICE_LOGGER.AUTOMATION_PARITY) - 1);
         DEVICE_LOGGER.AUTOMATION_PARITY[sizeof(DEVICE_LOGGER.AUTOMATION_PARITY) - 1] = '\0';

         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "DEVICE_PARITY: %s", DEVICE_LOGGER.AUTOMATION_PARITY);
     } else {
        // strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NULL");
     }

    
     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_STOP_BITS");
     if(temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.AUTOMATION_STOP_BITS, temp->valuestring, sizeof(DEVICE_LOGGER.AUTOMATION_STOP_BITS) - 1);
         DEVICE_LOGGER.AUTOMATION_STOP_BITS[sizeof(DEVICE_LOGGER.AUTOMATION_STOP_BITS) - 1] = '\0';
     } else {
       //  strcpy(DEVICE_LOGGER.AUTOMATION_STOP_BITS, "NULL");
     }
     
    temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_DATA_BITS");
    if(temp && cJSON_IsString(temp)){
         strncpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, temp->valuestring, sizeof(DEVICE_LOGGER.AUTOMATION_DATA_BITS) - 1);
         DEVICE_LOGGER.AUTOMATION_DATA_BITS[sizeof(DEVICE_LOGGER.AUTOMATION_DATA_BITS) - 1] = '\0';
     } else {
        // strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "NULL");
     }
     

      temp = cJSON_GetObjectItem(DEVICE_CONFIG, "SET_DATE_TIME");//SYSTEM_DATE_TIME
      
      if (temp && cJSON_IsString(temp)) {
          strncpy(DEVICE_LOGGER.SET_DATE_TIME, temp->valuestring, sizeof(DEVICE_LOGGER.SET_DATE_TIME) - 1);
          DEVICE_LOGGER.SET_DATE_TIME[sizeof(DEVICE_LOGGER.SET_DATE_TIME) - 1] = '\0';
          format_datetime(DEVICE_LOGGER.SET_DATE_TIME); //DATE_TIME":"2026-12-14T16:04:52" formatting and setting RTC time

          if(DEVICE_LOGGER.SET_DATE_TIME[0] != '\0' && strcmp(DEVICE_LOGGER.SET_DATE_TIME, "NULL") != 0){

              ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "Setting RTC time based on SET_DATE_TIME: %s", DEVICE_LOGGER.SET_DATE_TIME);

              int year, month, date, hour, min, sec;

              if (sscanf(DEVICE_LOGGER.SET_DATE_TIME, "%d-%d-%dT%d:%d:%d", &year, &month, &date, &hour, &min, &sec) == 6) {
                    if(year > 0 && month > 0 && date > 0 && hour >= 0 && min >= 0 && sec >= 0){
                        set_time(year, month, date, hour, min, sec);
                        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "RTC time set successfully: %s", DEVICE_LOGGER.SET_DATE_TIME);
                    } else {
                        ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "Invalid date/time values: %s", DEVICE_LOGGER.SET_DATE_TIME);
                    }

                } else {
                  ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "Failed to parse SET_DATE_TIME: %s", DEVICE_LOGGER.SET_DATE_TIME);
              }

          } else {
                ESP_LOGW("DEVICE_LOGGGER_JSON_TO_STRING", "SET_DATE_TIME is empty or NULL, skipping RTC time set");
          }

         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "SET_DATE_TIME: %s", DEVICE_LOGGER.SET_DATE_TIME);
       
        }else{
          // strcpy(DEVICE_LOGGER.SET_DATE_TIME, "NULL");
      }



    temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_COMM_ERR_COUNT");
     if(temp && cJSON_IsString(temp)){
        DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT = atoi(temp->valuestring);
     }else if(temp && cJSON_IsNumber(temp)){
       DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT =  cJSON_GetNumberValue(temp);
    }
    
      temp = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_COMM_ERR_STATE");
     if (temp && cJSON_IsBool(temp))
     {
     DEVICE_LOGGER.SLAVE_COMM_ERR_OFF_STATE = cJSON_IsTrue(temp);
     }



     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "INVENTORY");
     if (temp && cJSON_IsNumber(temp)) {
        DEVICE_LOGGER.INVENTORY = cJSON_GetNumberValue(temp);

        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "INVENTORY: %d",temp->valueint);
        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "INVENTORY: %d", DEVICE_LOGGER.INVENTORY);

     }
     
    if(temp && cJSON_IsString(temp)) {
       DEVICE_LOGGER.INVENTORY = atoi(temp->valuestring);
    }else if(temp && cJSON_IsNumber(temp)){
       DEVICE_LOGGER.INVENTORY = cJSON_GetNumberValue(temp);
       
    }else {
        ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "INVENTORY not found or invalid in JSON");
         // strcpy(DEVICE_LOGGER.INVENTORY, "NULL");
     }

    temp = cJSON_GetObjectItem(DEVICE_CONFIG, "SERVER_SYNC_TIME");
    if (temp && cJSON_IsNumber(temp)) {
        DEVICE_LOGGER.SERVER_SYNC_TIME = cJSON_GetNumberValue(temp);
        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "SERVER_SYNC_TIME: %d", DEVICE_LOGGER.SERVER_SYNC_TIME);

    }else if(temp && cJSON_IsString(temp)){
        DEVICE_LOGGER.SERVER_SYNC_TIME = atoi(temp->valuestring);
        ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "SERVER_SYNC_TIME: %d", DEVICE_LOGGER.SERVER_SYNC_TIME);
    }else {
         ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "SERVER_SYNC_TIME not found or invalid in JSON");
    }

    temp = cJSON_GetObjectItem(DEVICE_CONFIG, "SAMPLE_LIFE_TIME");
    if(temp && cJSON_IsString(temp)){

         strncpy(DEVICE_LOGGER.SAMPLE_LIFE_TIME, temp->valuestring, sizeof(DEVICE_LOGGER.SAMPLE_LIFE_TIME) - 1);

         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING","RECEIVED : %s" "SAMPLE_LIFE_TIME: %s", temp->valuestring, DEVICE_LOGGER.SAMPLE_LIFE_TIME);
     
    }else if(temp && cJSON_IsNumber(temp)){

         snprintf(DEVICE_LOGGER.SAMPLE_LIFE_TIME, sizeof(DEVICE_LOGGER.SAMPLE_LIFE_TIME), "%d", temp->valueint);
         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "SAMPLE_LIFE_TIME: %s", DEVICE_LOGGER.SAMPLE_LIFE_TIME);
    }else{
         ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "SAMPLE_LIFE_TIME not found or invalid in JSON");
    }

     temp = cJSON_GetObjectItem(DEVICE_CONFIG, "SERVER_URL");
     if (temp && cJSON_IsString(temp)) {
         strncpy(DEVICE_LOGGER.SERVER_URL, temp->valuestring, sizeof(DEVICE_LOGGER.SERVER_URL) - 1);
         DEVICE_LOGGER.SERVER_URL[sizeof(DEVICE_LOGGER.SERVER_URL) - 1] = '\0';
     } else {
         ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "SERVER_URL not found or invalid in JSON");
     }

    // // cJSON *BLE_DEVICE_CONFIG = cJSON_GetObjectItem(root, "DEVICE_BLUETOOTH_INFORMATION");
    // cJSON *BLE_DEVICE_CONFIG = cJSON_GetObjectItem(DEVICE_CONFIG, "DEVICE_BLUETOOTH_INFORMATION");
    
    // if (BLE_DEVICE_CONFIG == NULL) {
    //     BLE_DEVICE_CONFIG = cJSON_GetObjectItem(root, "DEVICE_BLUETOOTH_INFORMATION");
    // }

    // if (BLE_DEVICE_CONFIG != NULL){
        
    //     char new_ble_name[sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME)] = {0};
    //     char new_ble_mac[sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC)]   = {0};
    //     strlcpy(new_ble_name, DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, sizeof(new_ble_name));
    //     strlcpy(new_ble_mac,  DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC,  sizeof(new_ble_mac));

    //     temp = cJSON_GetObjectItem(BLE_DEVICE_CONFIG, "BLE_NAME");
    //     if (temp && cJSON_IsString(temp) && temp->valuestring != NULL) {
    //         strlcpy(new_ble_name, temp->valuestring, sizeof(new_ble_name));
    //         trim_spaces(new_ble_name);
    //     }

    //     temp = cJSON_GetObjectItem(BLE_DEVICE_CONFIG, "BLE_MAC");
    //     if (temp && cJSON_IsString(temp) && temp->valuestring != NULL) {
    //         strlcpy(new_ble_mac, temp->valuestring, sizeof(new_ble_mac));
    //         trim_spaces(new_ble_mac);
    //         if (new_ble_mac[0] != '\0' && !VALIDATE_BLUETOOTH_MAC_STR(new_ble_mac)) {
    //             ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "Invalid BLE MAC address format: %s", new_ble_mac);
    //             cJSON_Delete(root);
    //             return ESP_FAIL;
    //         }
    //      }

    //     if (new_ble_name[0] == '\0' && new_ble_mac[0] == '\0') {
    //         ESP_LOGE("DEVICE_LOGGGER_JSON_TO_STRING", "Both BLE_NAME and BLE_MAC cannot be empty");
    //         cJSON_Delete(root);
    //         return ESP_FAIL;
    //     }

    //     bool ble_target_changed = (strcmp(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, new_ble_name) != 0) ||
    //                               (strcmp(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC, new_ble_mac) != 0);

    //     strlcpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, new_ble_name, sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME));
    //     strlcpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC,  new_ble_mac,  sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC));

    //     SET_BLUETOOTH_TARGET_CONFIG(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME,
    //                                 DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);

    //     if (ble_target_changed && BLU_IS_INITIALIZED()) {
    //         ESP_LOGI("DEVICE_LOGGGER_JSON_TO_STRING", "BLE target changed, resetting active BLE session");
    //         BLUTOOTH_DISCONNECT();
    //     }

    // }

      if(root){cJSON_Delete(root); }
      
      
   if(PRINT_DEBUG ){
	   
    printf("DEVICE_DATA_LOGGER_CONFIGURATION:\n");
    
     printf("AUTOMATION_LOCAL_CREATE_DATE_TIME: %s\n",DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME);
     printf("AUTOMATION_LOCAL_CREATE_DATE: %s\n",DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE);
     printf("AUTOMATION_LOCAL_CREATE_TIME: %s\n",DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_TIME);
     
     printf("AUTOMATION_DEVICE_NAME: %s\n",   DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
     printf("AUTOMATION_PROTOCOL: %s\n",  DEVICE_LOGGER.AUTOMATION_PROTOCOL);
     
     printf("AUTOMATION_BAUD_RATE: %s\n", DEVICE_LOGGER.AUTOMATION_BAUD_RATE);
     printf("AUTOMATION_DATA_BITS: %s\n", DEVICE_LOGGER.AUTOMATION_DATA_BITS);
     printf("AUTOMATION_PARITY: %s\n",    DEVICE_LOGGER.AUTOMATION_PARITY);
     printf("AUTOMATION_STOP_BITS: %s\n", DEVICE_LOGGER.AUTOMATION_STOP_BITS);
  
     printf("AUTOMATION_STORAGE_COUNT: %d\n", DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT);
     printf("AUTOMATION_STORAGE_RATE: %d\n",  DEVICE_LOGGER.AUTOMATION_STORAGE_RATE );
     printf("AUTOMATION_SCAN_RATE: %d\n", DEVICE_LOGGER.AUTOMATION_SCAN_RATE);

       }
      return ESP_OK;
 }



cJSON * CREATE_DEVICE_LOGGER_DATA__json(){
	
    cJSON *root = cJSON_CreateObject();
    if(!root){
		ESP_LOGI("CREATE_DEVICE_LOGGER_DATA_json","JSON ROOT ERROR");
		return NULL;
	}
	
    cJSON *device_logger_info = cJSON_CreateObject();
    if(!device_logger_info){
		ESP_LOGI("CREATE_DEVICE_LOGGER_DATA_json","JSON device_logger_info ERROR");
		if(root){  cJSON_Delete(root); }
		return NULL;
	}


    cJSON_AddStringToObject(device_logger_info, "WIFI_SSID", strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE)> 0 ?WIFI_CREDENTIAL.AP_SSID_STA_MODE: "NOT CONFIGURED");

   // cJSON_AddStringToObject(device_logger_info, "WIFI_RSSI_EVA_STR",WIFI_CREDENTIAL.RSSI_EVA_STR);
   
    char WIFI_STRENGHT[25]; 
    snprintf(WIFI_STRENGHT,sizeof(WIFI_STRENGHT),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(device_logger_info, "WIFI_STRENGTH", WIFI_STRENGHT);
    cJSON_AddStringToObject(device_logger_info, "WIFI_STA_IP_STR", WIFI_CREDENTIAL.STA_IP_STR);
    cJSON_AddStringToObject(device_logger_info, "WIFI_AP_IP_STR", WIFI_CREDENTIAL.AP_LOCAL_IP_STR);
    cJSON_AddStringToObject(device_logger_info, "WIFI_MODE", WIFI_CREDENTIAL.INIT_WIFI_MODE_STR);// ACCESS_POINT_MODE || STATION_MODE

         
    cJSON_AddStringToObject(device_logger_info, "SOFTWARE_VERSION", "V11.1");
    cJSON_AddStringToObject(device_logger_info, "HARDWARE_VERSION", "V11.1");

   cJSON_AddStringToObject(device_logger_info, "MAC_ADDRESS", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
   cJSON_AddStringToObject(device_logger_info, "SERIAL_NUMBER", strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) > 0 ?  NVS_STORAGE.SERIAL_NUMBER_STRING : "");
 
 
    cJSON_AddStringToObject(device_logger_info, "DATE_TIME", DATE_TIME_STR);
    cJSON_AddStringToObject(device_logger_info, "DEVICE_UPTIME",         DEVICE_LOGGER.DCN_UPTIME_STR);
    //cJSON_AddStringToObject(device_logger_info, "CREATE_TIME", DATE_buffer);
   // cJSON_AddStringToObject(device_logger_info, "CREATE_DATE", TIME_buffer);
  
    cJSON_AddStringToObject(device_logger_info, "DEVICE_NAME",         DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(device_logger_info, "DEVICE_PROTOCOL",      DEVICE_LOGGER.AUTOMATION_PROTOCOL);
    
      //cJSON_AddStringToObject(device_logger_info, "AREA_NAME",         DEVICE_LOGGER.DCN_AREA_NAME);
      cJSON_AddStringToObject(device_logger_info, "ZONE_NAME",         DEVICE_LOGGER.DCN_ZONE_NAME);
     // cJSON_AddStringToObject(device_logger_info, "GROUP_NAME",         DEVICE_LOGGER.DCN_GROUP_NAME);
      cJSON_AddStringToObject(device_logger_info, "SYSTEM_STATUS",         DEVICE_LOGGER.DCN_SYSTEM_STATUS);

      
    
    cJSON_AddStringToObject(device_logger_info, "DEVICE_PARITY",        DEVICE_LOGGER.AUTOMATION_PARITY);
    cJSON_AddStringToObject(device_logger_info, "DEVICE_BAUD_RATE",     DEVICE_LOGGER.AUTOMATION_BAUD_RATE);
    cJSON_AddStringToObject(device_logger_info, "DEVICE_STOP_BITS",     DEVICE_LOGGER.AUTOMATION_STOP_BITS);
    cJSON_AddStringToObject(device_logger_info, "DEVICE_DATA_BITS",     DEVICE_LOGGER.AUTOMATION_DATA_BITS);
   
  //  cJSON_AddNumberToObject(device_logger_info, "DEVICE_STORAGE_COUNT", DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT);
  //  cJSON_AddNumberToObject(device_logger_info, "DEVICE_STORAGE_RATE",  DEVICE_LOGGER.AUTOMATION_STORAGE_RATE);
    cJSON_AddNumberToObject(device_logger_info, "DEVICE_DATA_SCAN_RATE",DEVICE_LOGGER.AUTOMATION_SCAN_RATE);
 

   // cJSON_AddNumberToObject(device_logger_info, "DEVICE_COMM_ERR_COUNT",  DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT);
  //  cJSON_AddBoolToObject(device_logger_info, "DEVICE_COMM_ERR_STATE",DEVICE_LOGGER.SLAVE_COMM_ERR_OFF_STATE);

//    cJSON_AddStringToObject(device_logger_info, "SET_DATE_TIME",DATE_TIME_STR);    //DEVICE_LOGGER.SET_DATE_TIME

    cJSON_AddNumberToObject(device_logger_info, "INVENTORY",DEVICE_LOGGER.INVENTORY);                 
    cJSON_AddNumberToObject(device_logger_info, "SERVER_SYNC_TIME",DEVICE_LOGGER.SERVER_SYNC_TIME);   
    cJSON_AddStringToObject(device_logger_info, "SAMPLE_LIFE_TIME",DEVICE_LOGGER.SAMPLE_LIFE_TIME);      
    cJSON_AddStringToObject(device_logger_info, "SERVER_LAST_SYNC",DEVICE_LOGGER.SERVER_LAST_SYNC);  //DEVICE_LOGGER.SERVER_LAST_SYNC        
    cJSON_AddStringToObject(device_logger_info, "SERVER_URL",DEVICE_LOGGER.SERVER_URL);     

                                                                                            
   cJSON_AddStringToObject(device_logger_info, "SET_DATE_TIME",DEVICE_LOGGER.SET_DATE_TIME);   
   
         

    cJSON *device_blutooth_info = cJSON_CreateObject();
    if(!device_blutooth_info){
            ESP_LOGI("CREATE_DEVICE_LOGGER_DATA_json","JSON device_blutooth_info ERROR");     
		if(root){  cJSON_Delete(root); }
		return NULL;
	}
   
   // strlcpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS,BLU_IS_CONNECTED() ? "CONNECTED" : "DISCONNECTED",sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS));

    cJSON_AddStringToObject(device_blutooth_info, "BLE_NAME",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME);   
    cJSON_AddStringToObject(device_blutooth_info, "BLE_MAC",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);          
    cJSON_AddStringToObject(device_blutooth_info, "BLE_STATUS",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS);      
    cJSON_AddStringToObject(device_blutooth_info, "BLE_VERSION",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_VERSION);     
    cJSON_AddStringToObject(device_blutooth_info, "BLE_STENGTH",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STENGTH);   
    cJSON_AddItemToObject(device_logger_info, "DEVICE_BLUETOOTH_INFORMATION", device_blutooth_info);
    cJSON_AddItemToObject(root, "DEVICE_LOGGER_INFORMATION", device_logger_info);
   
     return root ; 
}



esp_err_t DEVICE_LOGGGER_CONFIGURATION_NVS(const char* STATE , uint8_t SAMPLE_COUNT ){ 

if(strcmp(STATE,"SAVE") == 0){

	err = STORE_BLOB_TO_NVS("DCN_NVS","CONTENT_NVS", &DEVICE_LOGGER, sizeof(DEVICE_LOGGER_STRUCT));
      if (err == ESP_OK) {   
         ESP_LOGI("DEVICE_LOGGGER_CONFIGURATION_NVS", ": DEVICE_LOGGER saved successfully to NVS:" );

          return ESP_OK;
        }


}else if(strcmp(STATE,"READ") == 0){

     //memset(&REPORT_DEFAULT_DATA, 0, sizeof(REPORT_TESTS_LIST_T)); // Default zero state
    //size_t len = sizeof(DEVICE_LOGGER_STRUCT);
    err =  READ_BLOB_TO_NVS("DCN_NVS", "CONTENT_NVS", &DEVICE_LOGGER, 0);
    if(err == ESP_OK ){  
        ESP_LOGI("DEVICE_LOGGGER_CONFIGURATION_NVS", " DEVICE_LOGGER loaded successfully from NVS.");
        return ESP_OK;
    }else{
        ESP_LOGW("DEVICE_LOGGGER_CONFIGURATION_NVS", "DEVICE_LOGGER not found in NVS. Using default values.");

        return ESP_OK;
  }
}else if(strcmp(STATE,"DELETE") == 0){

     err =   NVS_CLEAR_NAMESPACE("UART_NVS");
      if(err == ESP_OK ){  
       ESP_LOGI("DEVICE_LOGGGER_CONFIGURATION_NVS", " DEVICE_LOGGER NVS_CLEAR_NAMESPACE successfully from NVS.");
        return ESP_OK;
      }

   }else{
   ESP_LOGE("DEVICE_LOGGGER_CONFIGURATION_NVS","STATE SELECTING ERROR %s",STATE);
   return ESP_FAIL;

    }
        
return ESP_FAIL;

}


 
void DEVICE_LOGGGER_CONFIGURATION_DEFAULT(){


     memset(&DEVICE_LOGGER,0,sizeof(DEVICE_LOGGER_STRUCT));

     snprintf(DEVICE_LOGGER.DCN_FOLDER_NAME,sizeof(DEVICE_LOGGER.DCN_FOLDER_NAME), "%s",NVS_STORAGE.SERIAL_NUMBER_STRING);  /// COMPULSORY AFTER  READ_NVS_INIT_STRUCT(); 
     strncpy(DEVICE_LOGGER.SLAVE_FOLDER_NAME,"DEFAULT_FOLDER", sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME));             
     snprintf(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,sizeof(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME), "DCN-%s",NVS_STORAGE.SERIAL_NUMBER_STRING);
   
     strcpy(NVS_STORAGE.DEVICE_NAME_NVS_STR,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
     strcpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_RTU");
     DEVICE_LOGGER.AUTOMATION_SCAN_RATE =    800;
     DEVICE_LOGGER.AUTOMATION_STORAGE_RATE =  30;  // MIN 15s
     DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT = 5000; 
     strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_TIME, "HH:MM:SS", 15 - 1);
     strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE, "DD/MM/YYYY", 15 - 1);
     strncpy(DEVICE_LOGGER.AUTOMATION_LOCAL_CREATE_DATE_TIME, "HH:MM:SSTDD/MM/YYYY", 30 - 1);
     
      strncpy(DEVICE_LOGGER.DCN_AREA_NAME,     "PRODUCTION", sizeof(DEVICE_LOGGER.DCN_AREA_NAME) - 1);
      strncpy(DEVICE_LOGGER.DCN_ZONE_NAME,     "IOT_LAB", sizeof(DEVICE_LOGGER.DCN_ZONE_NAME) - 1);
      strncpy(DEVICE_LOGGER.DCN_GROUP_NAME,    "DCN", sizeof(DEVICE_LOGGER.DCN_GROUP_NAME) - 1);
      strncpy(DEVICE_LOGGER.DCN_SYSTEM_STATUS, "ONLINE", sizeof(DEVICE_LOGGER.DCN_SYSTEM_STATUS) - 1);
      DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT = 15;
      DEVICE_LOGGER.SLAVE_COMM_ERR_OFF_STATE  = true; 
      
      strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, "MD 610", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME) - 1);
    //   strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC,  "00:11:22:33:44:55", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC) - 1);
    //   strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS, "ONLINE", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS) - 1);
      strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC,  "90:39:5E:1A:F7:5A", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC) - 1);
      strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS, "DISCONNECTED", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STATUS) - 1); 
      strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_VERSION, "Version 5.1", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_VERSION) - 1);
      strncpy(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STENGTH, "-50 dBm", sizeof(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_STENGTH) - 1);


}



void CLEAR_DEVICE_LOGGGER_CONFIGURATION_NVS_NVS(void){
    
    ESP_LOGW("CLEAR_DEVICE_LOGGGER_CONFIGURATION_NVS_NVS", "Wiping all stored USERS from memory and NVS...");

    err = NVS_CLEAR_NAMESPACE("DCN_NVS");
    if (err == ESP_OK)
    { 
        memset(&DEVICE_LOGGER, 0, sizeof(DEVICE_LOGGER_STRUCT));
        DEVICE_LOGGGER_CONFIGURATION_DEFAULT();
    }

 
}

esp_err_t INIT_UART_NVS_DATA(){

       
char *JSON_BODY_NVS_CONTENT = NULL;
esp_err_t err = READ_JSON_BODY_FROM_NVS("UART_NVS", "LEN_NVS", "CONTENT_NVS", &JSON_BODY_NVS_CONTENT, NULL);
if (err != ESP_OK) {
    ESP_LOGW("INIT_UART_NVS_DATA", "ERROR UART_CONFIG_NVS read JSON body from NVS");
    return ESP_FAIL;
  }else if(err == ESP_OK && JSON_BODY_NVS_CONTENT != NULL){
		 
     err = Convert_DEVICE_LOGGGER_JSON_TO_STRING(JSON_BODY_NVS_CONTENT);
      if (err == ESP_OK) {  UART_CONFIGURATION(); 
      }else{ 
		  ESP_LOGW("INIT_UART_NVS_DATA", "Convert_DEVICE_LOGGGER_JSON_TO_STRING FAILED");
		  if(JSON_BODY_NVS_CONTENT != NULL){free(JSON_BODY_NVS_CONTENT);JSON_BODY_NVS_CONTENT = NULL;  } 
		   return ESP_FAIL;
		   }
   
   }
   
      if(JSON_BODY_NVS_CONTENT != NULL){
      free(JSON_BODY_NVS_CONTENT);
       JSON_BODY_NVS_CONTENT = NULL;  
       } 
       
  return ESP_OK;
  
}

	 
esp_err_t DEVICE_LOGGER_DATA_handler(httpd_req_t *req){

 ESP_LOGI("DEVICE_LOGGER_DATA","DEVICE_CONFIG_DATA_handler request received ");
 REQUEST_HEADER(req); 
 httpd_resp_set_hdr(req, "Access-Control-Allow-Origin",  "*");
 httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
 httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

     AUTH_CONTEXT_t auth_ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,req->method==HTTP_GET?PERM_VIEW_DEVICE:PERM_SYSTEM_CONFIGURATION,&auth_ctx)!=ESP_OK)return ESP_OK;


   

if (req->method == HTTP_POST){

      if(user_authentication_enabled_flag == true){
            if(auth_ctx.role != USER_ROLE_MASTER_ADMIN){
            ESP_LOGW("DEVICE_LOGGER_DATA_handler", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }

     if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
	   
		       
		  uint16_t HTTP_POST_CONTENT_LEN = strlen(HTTP_POST_CONTENT);
		  if(HTTP_POST_CONTENT_LEN  <= 0 ){ 
			  ESP_LOGE("DEVICE_LOGGER_DATA_handler", "HTTP_POST_CONTENT_LEN INVALID");
			  if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
              httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST CONTENT INVALID");
              return ESP_FAIL;
			   }

			
               
           NVS_CLEAR_NAMESPACE("UART_NVS");
	   vTaskDelay(pdMS_TO_TICKS(50));  
       err = STORE_JSON_BODY_TO_NVS("UART_NVS", "LEN_NVS", "CONTENT_NVS", HTTP_POST_CONTENT_LEN + 1, HTTP_POST_CONTENT, NULL);
      
       if(err!=ESP_OK){free(HTTP_POST_CONTENT);HTTP_POST_CONTENT=NULL;return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"NVS save failed");}
       err = Convert_DEVICE_LOGGGER_JSON_TO_STRING(HTTP_POST_CONTENT);      
      if(err == ESP_OK){ 
         //UART_CONFIGURATION(); 
         //FUNCT_CALL_DELAY = DEVICE_LOGGER.AUTOMATION_SCAN_RATE;

        err = DEVICE_LOGGGER_CONFIGURATION_NVS("SAVE",0);
            if(err!=ESP_OK){if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT);HTTP_POST_CONTENT=NULL;}return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"NVS save failed");}   
            // if(err == ESP_OK){
			err = INIT_UART_NVS_DATA();
			 if(err == ESP_OK){
			  httpd_resp_send(req,"DEVICE LOGGER CONFIGURED", HTTPD_RESP_USE_STRLEN);
			  PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"DCN logger configuration updated");
		    }else{   httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DEVICE LOGGER PARSE ERROR");  }
		    
         }else{   
             ESP_LOGE("DEVICE_LOGGER_DATA_handler","ERROR INVALID JSON = %s ",HTTP_POST_CONTENT);
              if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
			 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON");
		     return ESP_FAIL;
           } 
     
             if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
      
     }else{ 
         ESP_LOGE("DEVICE_LOGGER_DATA_handler","POST DATA CONTENT ERROR ");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST DATA CONTENT ERROR");
    
    }
         
         
  }else if (req->method == HTTP_GET){
   
    ESP_LOGI("DEVICE_LOGGER_DATA"," GET REQUEST DEVICE_CONFIG_DATA_handler received");
    cJSON *root = CREATE_DEVICE_LOGGER_DATA__json();
    if(!root){
         ESP_LOGE("DEVICE_LOGGER_DATA", "Failed to create JSON object.");
         httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "DEVICE LOGGER DATA JSON CONVERSION ERROR");
         return ESP_FAIL;
     }
 
   if(root){
    TEMP_CHAR_STR = cJSON_PrintUnformatted(root); 
    if(root){  cJSON_Delete(root); }
 
    if (TEMP_CHAR_STR ){
		  httpd_resp_set_type(req, "application/json");
          httpd_resp_send(req,TEMP_CHAR_STR, HTTPD_RESP_USE_STRLEN);
         if(TEMP_CHAR_STR != NULL){free(TEMP_CHAR_STR);TEMP_CHAR_STR = NULL;  } // Prevent accidental reuse 
       
    }else{ 
		
		ESP_LOGE("REPORT_LOG_DATA", "Failed DEVICE_LOGGER_DATA");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DEVICE_LOGGER_DATA ERROR");
        return ESP_FAIL;
        }
    }
    
    }else{

            httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
            return ESP_FAIL;
            
          }
        

  return ESP_OK;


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
     
   // snprintf(reset_report_path, sizeof(reset_report_path), "%s/%sRESET_REPORT.csv",MOUNT_POINT, DEVICE_LOGGER.DCN_FOLDER_NAME);
  // uint16_t CSV_LEN = snprintf(reset_reason_str, sizeof(reset_reason_str), "%s/%s  || CODE_REASON: %d || %s \n",DATE_buffer,TIME_buffer, reason, reason_desc);
  //  WRITE_DATA_IN_FILE(reset_report_path, reset_reason_str,CSV_LEN,1000);
   return  reason;
}


esp_err_t SERIAL_NUMBETR_CONFIGURATION_HANDLER(httpd_req_t *req){

	   httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
	   httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
	   httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

    AUTH_CONTEXT_t auth_ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,PERM_SYSTEM_CONFIGURATION,&auth_ctx)!=ESP_OK)return ESP_OK;

        if (req->method == HTTP_GET){
          
           cJSON *root = cJSON_CreateObject();
            if(root == NULL){
            ESP_LOGE("SERIAL_NUMBETR_CONFIGURATION_HANDLER","Error creating JSON root object\n");
            return ESP_FAIL;
           }
           
           cJSON *esp_information = cJSON_CreateObject();
             if(esp_information == NULL){
		     if(root){cJSON_Delete(root);}
            ESP_LOGE("SERIAL_NUMBETR_CONFIGURATION_HANDLER","Error creating JSON root object\n");
            return ESP_FAIL;
            }
           
                   
		     cJSON_AddStringToObject(esp_information, "DCN_IP_ADDRESS", NVS_STORAGE.DCN_IP_ADDRESS); 
             cJSON_AddStringToObject(esp_information, "DCN_SERIAL_NUMBER", NVS_STORAGE.SERIAL_NUMBER_STRING);
             cJSON_AddStringToObject(esp_information, "ESP_version", IDF_VER);
             cJSON_AddStringToObject(esp_information, "DCN_version", "V11.1");
		     cJSON_AddStringToObject(esp_information, "WIFI_SSID", strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE)> 0 ?WIFI_CREDENTIAL.AP_SSID_STA_MODE: "NOT CONFIGURED");

             cJSON_AddStringToObject(esp_information, "MAC_ADDRESS", strlen(NVS_STORAGE.ESP32_MAC_ADDRESS_STR)> 0 ? NVS_STORAGE.ESP32_MAC_ADDRESS_STR: "NOT CONFIGURED");
             cJSON_AddStringToObject(esp_information, "SERIAL_NUMBER", strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) > 0 ?  NVS_STORAGE.SERIAL_NUMBER_STRING : "");
             cJSON_AddStringToObject(esp_information, "DEVICE_LOGGER_NAME",strlen(DEVICE_LOGGER.AUTOMATION_DEVICE_NAME) > 3 ? DEVICE_LOGGER.AUTOMATION_DEVICE_NAME : "" );
             
            cJSON_AddItemToObject(root, "ESP_INFORMATION", esp_information);

          
             char *TEMP_DATA = cJSON_PrintUnformatted(root);
             if(TEMP_DATA){
             httpd_resp_set_type(req, "application/json");
             httpd_resp_send(req, TEMP_DATA, strlen(TEMP_DATA));
             
             }else{ 
				 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SEVER FAILED");
			      } 
			       
              if(root){cJSON_Delete(root); }
              if(TEMP_DATA){free(TEMP_DATA); TEMP_DATA = NULL; }  
             
             
    }else if(req->method == HTTP_POST){

        		 if( strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) >= 12 ){
        	         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, " SERIAL NUMBER ALREADY CONFIGURED");
                     return ESP_FAIL;
        	      }
        	      
        	          
        	     if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
        	       }

                 cJSON *json = cJSON_Parse(HTTP_POST_CONTENT);
                 if (HTTP_POST_CONTENT != NULL){
        	   		 free(HTTP_POST_CONTENT);
        	   		 HTTP_POST_CONTENT = NULL; 
        	   	} 
        	   	
        	   	
                 if (json == NULL){
                     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON ERROR ");
                     return ESP_FAIL;
                 }

                 cJSON *esp_info = cJSON_GetObjectItem(json, "ESP_INFORMATION");
                 if (!cJSON_IsObject(esp_info)) {
                     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing ESP_INFORMATION object");
                       if(json){ cJSON_Delete(json);}
                     return ESP_FAIL;
                 }

              
               cJSON *serial_number = cJSON_GetObjectItem(esp_info, "SERIAL_NUMBER");
                 if (!cJSON_IsString(serial_number)) {   //!cJSON_IsString(mac_address) ||
                     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERIAL_NUMBER INVALID");
                        if(json){ cJSON_Delete(json);}
                     return ESP_FAIL;
                 }
                 
            
              
              if(strlen(serial_number->valuestring) >= 12 && strlen(serial_number->valuestring) <= 15 ){
					 
			       strncpy(NVS_STORAGE.SERIAL_NUMBER_STRING, serial_number->valuestring, sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING) - 1);
                   NVS_STORAGE.SERIAL_NUMBER_STRING[sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING) - 1] = '\0';
                   ESP_LOGW("SERIAL_NUMBER_CONFIGURATION_HANDLER",": %s \n", NVS_STORAGE.SERIAL_NUMBER_STRING);

                    esp_err_t err = STORE_JSON_BODY_TO_NVS("NVS_STR_STRUCT", "LEN_NVS", "SERIAL_NUMBER",strlen(NVS_STORAGE.SERIAL_NUMBER_STRING), NVS_STORAGE.SERIAL_NUMBER_STRING, NULL);   
                    if(err == ESP_OK){
				    httpd_resp_send(req, "SERIAL NUMBER CONFIGURED SYSTEM REBOOTING....", HTTPD_RESP_USE_STRLEN);		
			       // strncpy(SYSTEM_ERROR_MSG,"SERIAL_NUMBER CONFIGURATION SUCCESSFULL",sizeof(SYSTEM_ERROR_MSG)); 
			        ESP_LOGW("SERIAL_NUMBER_CONFIGURATION_HANDLER", "SERIAL_NUMBER CONFIGURATION NVS SAVE SUCCESSFULLY ESP_RESTART");
			        vTaskDelay(5000 / portTICK_PERIOD_MS);
			        PUMP_BOARD_Inhibit();
			        PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"Serial number configuration saved");
                    PUMP_ACTIVITY_LOG("RESET_REQUEST",auth_ctx.USER_ID,"Serial number change restart");
			        vTaskDelay(pdMS_TO_TICKS(300));
			        (void)PUMP_SYSTEM_FlushLogs(1500);
			        esp_restart();
			      
                   }else{
			     
			        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERIAL_NUMBER_FAILED_TO_STORE");
			        ESP_LOGW("SERIAL_NUMBER_CONFIGURATION_HANDLER", "SERIAL_NUMBER CONFIGURATION NVS SAVE FAILED");
                  //  strncpy(SYSTEM_ERROR_MSG,"SERIAL_NUMBER FAILED TO SAVE NVS",sizeof(SYSTEM_ERROR_MSG));
		            return ESP_FAIL;
                   } 


                }else{
                	  ESP_LOGE("SERIAL_NUMBER_CONFIGURATION_HANDLER", "SERIAL_NUMBER_EXCEED_LENGTH");
                	  httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERIAL_NUMBER_EXCEED_LENGTH");
                	  return ESP_FAIL;
                }


                    if(json){ cJSON_Delete(json);}

       }else{
				 
                 httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
                 return ESP_FAIL;
               }
             
             

             return ESP_OK;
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
	//cJSON_AddStringToObject(device_logger_info,"DCN_WIFI_PASSWORD", strlen(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE)> 0 ?WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE: "NOT CONFIGURED");
     
    cJSON_AddStringToObject(dcn_logger, "DCN_STATION_IP", WIFI_CREDENTIAL.STA_IP_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_ACCESS_POINT_IP", WIFI_CREDENTIAL.AP_LOCAL_IP_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_WIFI_MODE", WIFI_CREDENTIAL.INIT_WIFI_MODE_STR);// ACCESS_POINT_MODE || STATION_MODE

    snprintf(TEMP_CHAR_20_STR,sizeof(TEMP_CHAR_20_STR),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(dcn_logger, "DCN_WIFI_STRENGTH", TEMP_CHAR_20_STR);
    
    // Add DCN parameters
    cJSON_AddStringToObject(dcn_logger, "DCN_SERIAL_NUMBER", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(dcn_logger, "DCN_MAC_ADDRESS",  NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_IP_ADDRESS", NVS_STORAGE.DCN_IP_ADDRESS); 
    cJSON_AddStringToObject(dcn_logger, "DCN_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);

   // cJSON_AddNumberToObject(dcn_logger, "WIFI_CONNECTED_RSSI", WIFI_CREDENTIAL.RSSI_DBI);
    //cJSON_AddNumberToObject(dcn_logger, "WIFI_CONNECTED_RSSI_PER",WIFI_CREDENTIAL.RSSI_PER);
    //cJSON_AddStringToObject(dcn_logger, "WIFI_CONNECTED_RSSI_EVA_STR",WIFI_CREDENTIAL.RSSI_EVA_STR);
    //cJSON_AddStringToObject(dcn_logger, "AREA_NAME",         DEVICE_LOGGER.DCN_AREA_NAME);
    //cJSON_AddStringToObject(dcn_logger, "GROUP_NAME",         DEVICE_LOGGER.DCN_GROUP_NAME);
     //cJSON_AddStringToObject(dcn_logger, "DCN_ZONE_ID",         DEVICE_LOGGER.DCN_ZONE_ID);
    cJSON_AddStringToObject(dcn_logger, "DCN_ZONE_NAME",         DEVICE_LOGGER.DCN_ZONE_NAME);
    cJSON_AddStringToObject(dcn_logger, "DCN_SYSTEM_STATUS",         DEVICE_LOGGER.DCN_SYSTEM_STATUS);
    cJSON_AddStringToObject(dcn_logger, "DCN_TIME",        DATE_TIME_STR);
    cJSON_AddStringToObject(dcn_logger, "DCN_UPTIME",         DEVICE_LOGGER.DCN_UPTIME_STR);
    
 
    cJSON_AddStringToObject(dcn_logger, "DCN_ESP_SOF_VER", IDF_VER);
    cJSON_AddStringToObject(dcn_logger, "DCN_ESP_HAR_VER", "V11.1");

// PID_LIVE_DATA
// /SIREN_CONTROL
// SLAVE_CONFIGURATION_DATA
// DEVICE_DATA_LOGGER_CONFIGURATION
// GET_WIFI_AVAILABLE_NETWORK
// WIFI_CONFIGURATION
// REPORT_LOG_DOWNLOAD
// REPORT_LOGS
// SYSTEM_DATE_TIME
// REPORT_FILE_NAME_GET
    
     //esp_chip_info_t chip_info;
    //esp_chip_info(&chip_info);
    //cJSON_AddNumberToObject(dcn_logger, "cores", chip_info.cores);
   // cJSON_AddNumberToObject(dcn_logger, "SLAVE_COUNT", SLAVE_DEVICE_COUNT);

    // Create SLAVE_DEVICES object
    // cJSON *slave_devices = cJSON_CreateObject();
    //  if(slave_devices == NULL){
    //      ESP_LOGE("DCN_INFORMATION_GET_HANDLER","Error creating JSON dcn_logger slave_devices object\n");
    //      if(dcn_logger){ cJSON_Delete(dcn_logger);}
    //     if(root){ cJSON_Delete(root);}
    //     return NULL;
    // }
   
      
    // for (int8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
		
    //     cJSON *slave_no = cJSON_CreateObject();
    //      if (slave_no == NULL){
    //      ESP_LOGE("DCN_INFORMATION_GET_HANDLER","Error creating JSON slave_no object\n");
    //       if(slave_devices){ cJSON_Delete(slave_devices);}
    //      if(dcn_logger){ cJSON_Delete(dcn_logger);}
    //     if(root){ cJSON_Delete(root);}
    //     return NULL;
    // }
    //     cJSON_AddNumberToObject(slave_no, "SLAVE_NO", i + 1);
    //     cJSON_AddStringToObject(slave_no, "SLAVE_NAME", SLAVE_DEVICE[i].SLAVE_NAME);
    //     cJSON_AddNumberToObject(slave_no, "COMMUNICATION_ID", SLAVE_DEVICE[i].SLAVE_ID);
    //     cJSON_AddStringToObject(slave_no, "SLAVE_MAKE", SLAVE_DEVICE[i].COMPANY_MAKE);
    //     cJSON_AddStringToObject(slave_no, "SLAVE_MODEL", SLAVE_DEVICE[i].MAKE_MODEL);
    //     cJSON_AddStringToObject(slave_no, "DEVICE_TYPE", SLAVE_DEVICE[i].SLAVE_TYPE_STR);
        
    //     // cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_NAME", SLAVE_DEVICE[i].SLAVE_NAME);
    //     // cJSON_AddNumberToObject(DEVICE_OBJ, "SLAVE_ID", SLAVE_DEVICE[i].SLAVE_ID);
         
    //     snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "SLAVE_%d", i + 1);
    //     cJSON_AddItemToObject(slave_devices, TEMP_CHAR_20_STR, slave_no);
    // }

    // // Attach slave_devices to dcn_logger
    // cJSON_AddItemToObject(dcn_logger, "SLAVE_DEVICES", slave_devices);
    
    // Attach dcn_logger to root

    cJSON_AddItemToObject(root, "DCN_LOGGER_DATA", dcn_logger);

       return root;
}



 void SEND_DCN_INFO_SBC(const char SBC_IP[16] ,bool MQTT_RE_INTIALIZED_FLAG){
	
       static uint8_t HTTP_SBC_INFO_RETRY_COUNT = 0;
    
       vTaskDelay(1000 / portTICK_PERIOD_MS); 
    
     if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG &&  strlen(SBC_IP) < 12){
        ESP_LOGE("SEND_DCN_INFO_SBC", "SBC_IP or WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ERROR! FAILED TO TO SEND HTTP REQUEST");
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
        return;
     }
        
         sprintf(FULL_URL_SBC_IP,"%s%s%s",SBC_IP_HEAD,SBC_IP,SBC_IP_TAIL);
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

     //printf("ES32_INFORMATION_DATA:  %s\n", TEMP_DATA);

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

void DCN_SYSTEM_HTTPD_REGISTER_URI_HANDLERS(httpd_handle_t server){

static const httpd_uri_t cors_handle_MAC_SERIAL_NUMBER = {
		   
                            .uri       = "/GET_MAC_SERIAL_NUMBER",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
};httpd_register_uri_handler(server, &cors_handle_MAC_SERIAL_NUMBER);


static const httpd_uri_t MAC_SERIAL_NUMBER = {
		   
                          .uri       = "/GET_MAC_SERIAL_NUMBER",
                          .method    = HTTP_GET,
                          .handler   = SERIAL_NUMBETR_CONFIGURATION_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &MAC_SERIAL_NUMBER);

 static const httpd_uri_t SERIAL_NUMBETR_CONFIGURATION = {

    	     	        .uri       = "/GET_MAC_SERIAL_NUMBER",
    	     	        .method    = HTTP_POST,
    	     	        .handler   = SERIAL_NUMBETR_CONFIGURATION_HANDLER,
    	     	        .user_ctx  = NULL

};httpd_register_uri_handler(server, &SERIAL_NUMBETR_CONFIGURATION);
    	           

  static const httpd_uri_t cors_1CONFIG_DATA = {
      
        .uri       = "/DEVICE_DATA_LOGGER_CONFIGURATION",
        .method    = HTTP_OPTIONS,
        .handler   =cors_handle,
        .user_ctx  = NULL
 };httpd_register_uri_handler(server,&cors_1CONFIG_DATA);

  
  static const httpd_uri_t POST_DEVICE_CONFIG_DATA = {
      
        .uri       = "/DEVICE_DATA_LOGGER_CONFIGURATION",
        .method    = HTTP_POST,
        .handler   =DEVICE_LOGGER_DATA_handler,
        .user_ctx  = NULL
 
 };httpd_register_uri_handler(server, &POST_DEVICE_CONFIG_DATA);

  static const httpd_uri_t GET_DEVICE_CONFIG_DATA = {
        .uri       = "/DEVICE_DATA_LOGGER_CONFIGURATION",
        .method    = HTTP_GET,
        .handler   =DEVICE_LOGGER_DATA_handler,
        .user_ctx  = NULL
    };httpd_register_uri_handler(server, &GET_DEVICE_CONFIG_DATA);
    

}

void INIT_DCN_SYSTEM(){
	

  
	
	        ESP_LAST_RESET_REASON();
            uint8_t mac[6];
		    esp_efuse_mac_get_default(mac);
		    sprintf(NVS_STORAGE.ESP32_MAC_ADDRESS_STR,"%02X:%02X:%02X:%02X:%02X:%02X",mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
		    ESP_LOGI("INIT_DCN_SYSTEM","MAC Address:%s \n",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
	
              vTaskDelay(5 / portTICK_PERIOD_MS);
	 
	       err = READ_JSON_BODY_FROM_NVS("NVS_STR_STRUCT", "LEN_NVS", "SERIAL_NUMBER",&TEMP_CHAR_STR, NULL);        
           if(err == ESP_OK){// && JSON_BODY_NVS_CONTENT != NULL
		      strncpy(NVS_STORAGE.SERIAL_NUMBER_STRING,TEMP_CHAR_STR,sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING));
		      ESP_LOGI("INIT_DCN_SYSTEM","NVS_SERIAL_NUMBER_STRING : LEN :[%d] DATA :%s \n",strlen(NVS_STORAGE.SERIAL_NUMBER_STRING),NVS_STORAGE.SERIAL_NUMBER_STRING);
             if(TEMP_CHAR_STR){free(TEMP_CHAR_STR);TEMP_CHAR_STR = NULL; }
          
           }else{
			    strncpy(NVS_STORAGE.SERIAL_NUMBER_STRING,"",sizeof(NVS_STORAGE.SERIAL_NUMBER_STRING));   
		        ESP_LOGE("INIT_DCN_SYSTEM", "Error (%s) reading SERIAL_NUMBER_STRING from NVS", esp_err_to_name(err));
		       // return;
		        }
            
      DEVICE_LOGGGER_CONFIGURATION_DEFAULT();
      DEVICE_LOGGGER_CONFIGURATION_NVS("READ",0);   
        
    //   if(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC[0] == '\0'){
    //      SET_BLUETOOTH_TARGET_MAC(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);
    //      ESP_LOGI("INIT_DCN_SYSTEM", "BLUETOOTH_INFO initialized: %s, %s", DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);
    //   }
           
      //SET_BLUETOOTH_TARGET_CONFIG(DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME,DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);
      ESP_LOGI("INIT_DCN_SYSTEM", "BLUETOOTH_INFO initialized -> Name: '%s', MAC: '%s'",DEVICE_LOGGER.BLUETOOTH_INFO.BLE_NAME, DEVICE_LOGGER.BLUETOOTH_INFO.BLE_MAC);
 
               //UART_CONFIGURATION(); 
            //FUNCT_CALL_DELAY = DEVICE_LOGGER.AUTOMATION_SCAN_RATE;
	
}

