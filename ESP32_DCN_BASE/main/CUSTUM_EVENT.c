/*
 * CUSTUM_EVENT.c
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 *
 * The event loop of the system: WiFi started, address received, fall back to the hotspot.
 * CHANGE 2026-12-28: complete file, the handler came from main.c without changes.
 * REASON: the old file was a fragment and was not built.
 */
#include <string.h>

#include <esp_err.h>
#include <esp_event.h>
#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ACTIVITY_LOG.h"
#include "CUSTUM_EVENT.h"
#include "DCN_CONFIGURATION.h"
#include "DEVICE_IDENTITY.h"
#include "ETHERNET_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"
#include "GPIO_CONFIGURATION.h"
#include "HTTP_SERVER.h"
#include "MDNS_CONFIGURATION.h"
#include "MQTT.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_API.h"
#include "WIFI_CONFIGURATION.h"

esp_event_loop_handle_t main_event_handle = NULL;
ESP_EVENT_DEFINE_BASE(MAIN_EVENT_BASE);

static void main_event_handler(void *handler_arg,esp_event_base_t event_base,int32_t event_id,void *event_data){
	
   
   switch(event_id){
		
    case WIFI_STARTED:
    
        ESP_LOGI(EVENT_GROUP_TAG,"SYSTEM STARTED..........");
        ESP_LOGI(EVENT_GROUP_TAG,"Connecting to WiFi.........");
        WIFI_INIT();
        ETHERNET_SETTINGS_USE();

        SET_LED_OUTPUT_WIFI_AP(WIFI_MODE==WIFI_MODE_APSTA||WIFI_MODE==WIFI_MODE_AP);
        if(WIFI_MODE == WIFI_MODE_APSTA  || WIFI_MODE == WIFI_MODE_AP){
            start_mdns_service();
        }
        
        break;
  
     case STA_WIFI_CONNECTED:

        break;
     
     case STA_WIFI_DISCONNECTED: 

        SET_LED_OUTPUT_WIFI_STA(false);
        ACTIVITY_LOG("NETWORK_CHANGE","SYSTEM","WiFi uplink disconnected");

              
		break;
		
    case IP_GET:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STATION IP_GET....... ");

        SET_LED_OUTPUT_WIFI_STA(true);
        ACTIVITY_LOG("NETWORK_CHANGE","SYSTEM","WiFi uplink IP acquired"); 

        strncpy(NVS_STORAGE.DCN_IP_ADDRESS,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(NVS_STORAGE.DCN_IP_ADDRESS));
       

       if(strncmp(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR, sizeof(WIFI_CREDENTIAL.STA_IP_STR)) != 0){
			
		   ESP_LOGW(EVENT_GROUP_TAG, "LAST_STA_CONNECTED_IP  : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
		 
		   strncpy(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(WIFI_CREDENTIAL.STA_IP_STR));
		
		
		   if(strlen(SBC_IP) > 12 ){
			memset(SBC_IP,0,sizeof(SBC_IP));
			ESP_LOGE(EVENT_GROUP_TAG, "RESENDING STA IP TO SBC ON CHANGE IP CHANGE : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
		   }
		   
		     
		 }
      
          
          start_mdns_service();
          CLOCK_NTP_USE();
          MQTT_TRY_NOW();
          esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0,
                            0); // never wait here: this task empties the queue
          break;


    case FIND_SBC:
        
        if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG){    
        }
        
        break;
        
    case SEND_ESP_DATA:
    
      if(strlen(MDNS_INFORMATION.IP_RESULT_IPV4) > 10 ){    
         strncpy(SBC_IP,MDNS_INFORMATION.IP_RESULT_IPV4,IP_ADDR_STR_MAX_LEN);
         SEND_DCN_INFO_SBC(SBC_IP , true); 
       }

       //CHANGE-MOHIT

        break;
        
    case CONNECT_MQTT:
    
     
        ESP_LOGI(EVENT_GROUP_TAG," INITIALING AND CONNECTING TO MQTT BROKER............r");
        
        break;
         
     case SEND_MQTT_DATA:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STAR SENDING MQTT DATA");
        MQTT_REPORT_TASK_FLAG = true;
        break;
        
      case AP_STA_WIFI_FALLBACK:
    
        ESP_LOGI(EVENT_GROUP_TAG," WIFI_AP_STA mode WIFI_FALLBACK");
        if(WIFI_MODE != WIFI_MODE_APSTA){
		   STOP_START_HTTP_SERVER(&server, true, false);  // event cannot stop sttp server
           WIFI_MODE_APSTA_STA_ENABLE = WIFI_CREDENTIAL.AP_SSID_STA_MODE[0] != '\0';
           WIFI_FALLBACK("WIFI_AP_STA");
           SETTING_TRANSMISSION_STATUS_FLAG = true;   
		 }
		 
        break;
        
         case STA_MODE_WIFI_FALLBACK: 

          ESP_LOGI(EVENT_GROUP_TAG," STA mode WIFI_FALLBACK");
          STOP_START_HTTP_SERVER(&server , true ,false);

          WIFI_MODE_APSTA_STA_ENABLE = WIFI_CREDENTIAL.AP_SSID_STA_MODE[0] != '\0';
          WIFI_FALLBACK("WIFI_AP_STA");


          SETTING_TRANSMISSION_STATUS_FLAG = true;   
         break;

         case WIFI_TRY_AGAIN:
             WIFI_CONNECT_AGAIN();
             break;

         case ETHERNET_CONNECTED:
             STOP_START_HTTP_SERVER(&server, false, true);
             start_mdns_service();
             CLOCK_NTP_USE();
             MQTT_TRY_NOW();
             esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, 0);
             break;

         case CLOCK_SYNCED:
             CLOCK_CHIP_WRITE();
             break;

         case WEB_CERT_CHANGED:
             vTaskDelay(pdMS_TO_TICKS(1000)); // the browser gets its answer first
             STOP_START_HTTP_SERVER(&server, true, false);
             DEVICE_WEB_CERT_LOAD();
             STOP_START_HTTP_SERVER(&server, false, true);
             break;

         case WEB_CHECK_TIME_OVER:
             WEB_CHECK_LATE();
             break;

         case SETTINGS_CHANGED:

             if (event_data != NULL) {
                 SETTINGS_USE((SETTINGS_ID_t) * (const int32_t *)event_data);
             }
             break;

         default:
             ESP_LOGI(EVENT_GROUP_TAG, "DEFAULT");
             break;
        
    }
}

esp_err_t MAIN_EVENT_CREATE(void){
    esp_event_loop_args_t args = {.queue_size = 8,
                                  .task_name = "SBC_EVENT",
                                  .task_stack_size = 6 * 1024,
                                  .task_core_id = tskNO_AFFINITY,
                                  .task_priority = tskIDLE_PRIORITY + 3};
    esp_err_t r = esp_event_loop_create(&args, &main_event_handle);
    if (r != ESP_OK) ESP_LOGE("MAIN_EVENT", "Failed to create event loop: %s", esp_err_to_name(r));
    return r;
}

esp_err_t MAIN_EVENT_START(void){
    esp_err_t r = esp_event_handler_instance_register_with(main_event_handle, MAIN_EVENT_BASE, ESP_EVENT_ANY_ID, main_event_handler, NULL, NULL);
    if (r == ESP_OK) r = esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, WIFI_STARTED, NULL, 0, pdMS_TO_TICKS(1000));
    if (r != ESP_OK) ESP_LOGE("MAIN_EVENT", "Failed to start the event handler: %s", esp_err_to_name(r));
    return r;
}
