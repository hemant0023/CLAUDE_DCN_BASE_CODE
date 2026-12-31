#include "PUMP_CONTROL.h"
#include "PUMP_BOARD.h"
/*
 * WIFI_CONFIGURATION.c
 *
 *  Created on: 08-Aug-2026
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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"

#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include <CUSTUM_NVS_CONFIGURATION.h>
#include "DCN_CONFIGURATION.h"

#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "JWT_AUTH.h"

static const char *WIFI_TAG = "WIFI";  



WIFI_CREDENTIAL_STRCT WIFI_CREDENTIAL = {0};

bool      WIFI_MODE_APSTA_STA_ENABLE = true;
bool      ESP_WIFI_PASS_AP_ENABLE = true;
uint16_t  STA_RETRY_COUNT = 0;
uint16_t  ap_count = 0;

wifi_mode_t WIFI_MODE = WIFI_MODE_NULL;
wifi_ap_record_t ap_info = {0};


#define SCAN_INTERVAL_MS           8000UL
#define MONITOR_INTERVAL_MS        5000UL
#define RSSI_CONNECT_MIN           -80   // minimum RSSI to consider connecting
#define RSSI_SWITCH_DELTA          8     // must be this much better to consider switching
#define HYSTERESIS_COUNT           3     // consecutive scans required to confirm switch
#define BACKOFF_BASE_MS            2000UL

#define DEFAULT_WIFI_SSID_PREFIX "SEWater_DCNV1"

#define ESP_WIFI_SSID_STA_DEFAULT                 "CZAR_IOT_DEPT"
#define ESP_WIFI_PASS_STA_DEFAULT                 "12345678"

#define ESP_WIFI_SSID_AP_DEFAULT                   DEFAULT_WIFI_SSID_PREFIX
#define ESP_WIFI_PASS_AP_DEFAULT                  "SEWater@WDL" 


int rssi_to_percent(int rssi){
	
    // Typical range: -100 (very weak) to -50 (excellent)
    int percent = 2 * (rssi + 100); // Map -100 to 0%, -50 to 100%
    if (percent > 100) percent = 100;
    if (percent < 0) percent = 0;
    return percent;
    
}

// Evaluate signal quality as text
const char* evaluate_rssi(int rssi) {
	
    if (rssi >= -45)    
     return "Excellent";
    else if (rssi >= -60) 
    return "Very Good";
    else if (rssi >= -65)
     return "Good";
    else if (rssi >= -75) 
    return "Fair";
    else if (rssi >= -80) 
    return "Poor";
    else return "Very Poor";
    
}



void GET_WIFI_RSSI_INFORMATION(){
	  
      if(WIFI_MODE == WIFI_MODE_STA || WIFI_MODE == WIFI_MODE_APSTA){
       err = esp_wifi_sta_get_ap_info(&ap_info);
       WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = true;
       if(err == ESP_OK){
		   
          err = esp_wifi_sta_get_rssi(&WIFI_CREDENTIAL.RSSI_DBI);   
          if(err == ESP_OK){
             WIFI_CREDENTIAL.RSSI_PER  = rssi_to_percent(WIFI_CREDENTIAL.RSSI_DBI);
             strncpy(WIFI_CREDENTIAL.RSSI_EVA_STR, evaluate_rssi(WIFI_CREDENTIAL.RSSI_DBI),sizeof(WIFI_CREDENTIAL.RSSI_EVA_STR));
              ESP_LOGI("WIFI_INFO", "RSSI:%d dBm[%d%%]|%s|IP:%s|%s", WIFI_CREDENTIAL.RSSI_DBI, WIFI_CREDENTIAL.RSSI_PER , WIFI_CREDENTIAL.RSSI_EVA_STR ,WIFI_CREDENTIAL.STA_IP_STR ,WIFI_CREDENTIAL.AP_SSID_STA_MODE);
        }else{ESP_LOGW("GET_WIFI_RSSI_INFORMATION","RSSI SCANFailed to get RSSI: %s", esp_err_to_name(err));}
       }else{
             ESP_LOGE("GET_WIFI_RSSI_INFORMATION","RSSI SCAN Not connected to any AP:%s", esp_err_to_name(err));
            
       }
    }
	
	
}


 bool pick_best_bssid_for_ssid(const char *target_ssid, int16_t rssi_min, uint8_t bssid_out[6], int *out_rssi){
   
   
    uint16_t ap_count = 0;
    wifi_ap_record_t *list = wifi_scan(&ap_count);
    if(!list || ap_count == 0){
        if (list) {free(list);}
        return false;
    }

    int best_rssi = -127;
    int best_idx = -1;
    for (int i = 0; i < ap_count; ++i){
		
        if (strcmp((const char*)list[i].ssid, target_ssid) == 0){
			
            if (list[i].rssi > best_rssi && list[i].rssi >= rssi_min){
                best_rssi = list[i].rssi;
                best_idx = i;
            }
        }
    }

    if (best_idx >= 0){
        memcpy(bssid_out, list[best_idx].bssid, 6);
        if (out_rssi) *out_rssi = list[best_idx].rssi;
        if (list) { free(list);}
        return true;
    }

     if (list) { free(list); }
    return false;
}

 esp_err_t wifi_sta_connect_best_ap(void){
	
    const char *ssid  = WIFI_CREDENTIAL.AP_SSID_STA_MODE;
    const char *pass  = WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE;

    // basic validation
    if (ssid[0] == '\0' || strlen(ssid) < 4 || strcmp(ssid, "NOT_CONFIGUARED") == 0 ||pass[0] == '\0' || strlen(pass) < 4 || strcmp(pass, "NOT_CONFIGUARED") == 0) {
        /* Removed credential-bearing debug output. */
        return ESP_FAIL;
    }

    uint8_t best_bssid[6];
    int best_rssi = -127;


    if (!pick_best_bssid_for_ssid(ssid, RSSI_CONNECT_MIN, best_bssid, &best_rssi)){
        ESP_LOGW("wifi_sta_connect_best_ap", "No suitable AP found for SSID: %s", ssid);
         return ESP_FAIL;
    }

    
  // esp_wifi_stop(); 
   //vTaskDelay(pdMS_TO_TICKS(10));
   
    wifi_config_t wifi_config = {0};
    
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password) - 1);

    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable  = false;
    wifi_config.sta.pmf_cfg.required = false;

    wifi_config.sta.bssid_set = true;
    memcpy(wifi_config.sta.bssid, best_bssid, 6);
 
  

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if(err != ESP_OK){
        ESP_LOGE("wifi_sta_connect_best_ap", "esp_wifi_set_config failed: %s", esp_err_to_name(err));
        return err;
       }
 
     
   ESP_LOGI("wifi_sta_connect_best_ap", "COMPLETE");
    return err;
    
}

 void wifi_event_handler_sta(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data){

       const char*  TAG = "WIFI EVENT STA";
   
	  
	if (event_base == WIFI_EVENT){

        if (event_id == WIFI_EVENT_STA_START){
			  STA_RETRY_COUNT = 0; 
			  ESP_LOGI(TAG, "Wi-Fi STA Started");
			  
		    wifi_sta_connect_best_ap();
			  
		     ESP_LOGI("wifi_sta_connect_best_ap", "DISCONNECTING WIFI FOR CLEAR CHECK");
		     esp_wifi_disconnect();
		     vTaskDelay(pdMS_TO_TICKS(5));
		     err = esp_wifi_connect();
		    if (err != ESP_OK) {  ESP_LOGW(TAG, "ON WIFI_EVENT_STA_START esp_wifi_connect failed: %s", esp_err_to_name(err));}
			
        }else if(event_id == WIFI_EVENT_STA_DISCONNECTED){
			
			 ESP_LOGW(TAG, "Wi-Fi STA Disconnected!");
			 wifi_event_sta_disconnected_t *AP = (wifi_event_sta_disconnected_t *) event_data;
             ESP_LOGI(TAG, "Disconnected from SSID: %.*s", AP->ssid_len, (char *)AP->ssid);
             ESP_LOGI(TAG, "BSSID: %02x:%02x:%02x:%02x:%02x:%02x",AP->bssid[0], AP->bssid[1], AP->bssid[2],AP->bssid[3], AP->bssid[4], AP->bssid[5]);
             ESP_LOGI(TAG, "Reason: %d", AP->reason);
             ESP_LOGI(TAG, "RSSI before disconnection: %d", AP->rssi);
             WIFI_CREDENTIAL.WIFI_DISCOUNT_REASON_CODE = AP->reason;
             WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
             
               esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,STA_WIFI_DISCONNECTED,NULL,0,portMAX_DELAY);
			
			/* if(MQTT_INNITIALIZED_FLAG && client != NULL && !MQTT_STOP_FLAG){

	             ESP_LOGW(TAG, "FOURCE ESP MQTT STOP");
                 esp_mqtt_client_stop(client);
                 esp_mqtt_client_unregister_event( client, ESP_EVENT_ANY_ID,mqtt_event_handler);
                 MQTT_STOP_FLAG =  true;
                 MQTT_CONNECTED_FLAG  = false;
              
              }*/
       
                 if (STA_RETRY_COUNT < WIFI_CREDENTIAL.MAX_CONN_RETRY){
		               
		           
		               err = esp_wifi_connect();
		               if (err != ESP_OK) {  ESP_LOGW(TAG, "esp_wifi_connect failed: %s", esp_err_to_name(err));
		               }else{
		                STA_RETRY_COUNT++;
		               ESP_LOGI(TAG, "Retry to connect to  AP [%d/%d] ",STA_RETRY_COUNT,WIFI_CREDENTIAL.MAX_CONN_RETRY); }

                   }else if( STA_RETRY_COUNT >= WIFI_CREDENTIAL.MAX_CONN_RETRY){ 
					     
					       STA_RETRY_COUNT = 0;
				           if(WIFI_MODE != WIFI_MODE_APSTA ){
							   
							    if(WIFI_CREDENTIAL.STA_AUTO_SWITCHING){
							    if(WIFI_CREDENTIAL.WIFI_DISCOUNT_REASON_CODE == 15 || WIFI_CREDENTIAL.WIFI_DISCOUNT_REASON_CODE == 205 ){
                                 ESP_LOGE(TAG,"FORCE FIFI STA_AUTO_SWITCHING HAS BEEN DIABLE ");
                                 WIFI_CREDENTIAL.STA_AUTO_SWITCHING = false;} }
          
							  WIFI_MODE_APSTA_STA_ENABLE = false;
							  ESP_LOGE(TAG," WIFI STATION FAILED TO CONNECT ENTERING IN ACCESS POINT MODE \n");
							  esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,AP_STA_WIFI_FALLBACK,NULL,0,portMAX_DELAY);
                           }
                           
                            
		    	  }
            
            
       
        }else if(WIFI_EVENT_STA_CONNECTED){
			
		ESP_LOGI(TAG, "WIFI_EVENT_STA_CONNECTED TO  ACCESS POINT..........");
		  
		STA_RETRY_COUNT = 0; 
		
		     
		}else if(WIFI_EVENT_STA_STOP){
			
	     ESP_LOGI(TAG, "Wi-Fi STA Stopped");
	     
		}else if(WIFI_EVENT_STA_WPS_ER_SUCCESS){
			
        ESP_LOGI(TAG, "WPS succeeded, connecting to saved AP");
     
     
        }else if( WIFI_EVENT_STA_WPS_ER_FAILED){
        ESP_LOGW(TAG, "WPS failed, retry or fallback");
      

        }else if(WIFI_EVENT_STA_WPS_ER_TIMEOUT){
        
        ESP_LOGW(TAG, "WPS timeout");
        

        }else if( WIFI_EVENT_STA_WPS_ER_PIN){
		
        /*wifi_event_sta_wps_er_pin_t* pin = (wifi_event_sta_wps_er_pin_t*) event_data;
        ESP_LOGI(TAG, "WPS_PIN = "PINSTR, PIN2STR(pin->pin_code));*/
        }
        
        
      
        
   }else if(event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP){
	
	    ESP_LOGI(TAG, "WIFI STATION GET  IP .............");
	    STA_RETRY_COUNT = 0; 
	     WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = true;
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(WIFI_TAG, "WIFI STATION IP: " IPSTR, IP2STR(&event->ip_info.ip));
        snprintf(WIFI_CREDENTIAL.STA_IP_STR, sizeof(WIFI_CREDENTIAL.STA_IP_STR), IPSTR, IP2STR(&event->ip_info.ip));
        GET_WIFI_RSSI_INFORMATION();
        
        esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,IP_GET,NULL,0,portMAX_DELAY);
      
      
      /*if(strlen(SBC_IP) > 12 ){
			memset(SBC_IP,0,sizeof(SBC_IP));
			ESP_LOGE(TAG, "RESENDING STA IP TO SBC ON CHANGE IP CHANGE : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
    	    esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
		  //SEND_DCN_INFO_SBC(SBC_IP, true ); 
		   }
		   
		 }
      
       if(MQTT_INNITIALIZED_FLAG && client != NULL && MQTT_STOP_FLAG){
             esp_mqtt_client_start(client);
             esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);  
             MQTT_STOP_FLAG = false;
             MQTT_CONNECTED_FLAG  = true;
           
        }else{ esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,IP_GET,NULL,0,portMAX_DELAY);
             }*/
             
   
     }else if(event_base == IP_EVENT && event_id == IP_EVENT_STA_LOST_IP){   
		  WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
		  ESP_LOGE(TAG, "WIFI STATION IP_EVENT_STA_LOST_IP IPV4 address lost timer expires.");
		 
	  } 
    
}

 void wifi_event_handler_ap(void* arg, esp_event_base_t event_base,int32_t event_id, void* event_data){

 const char*  TAG = "WIFI EVENT AP";
 
if (event_base == WIFI_EVENT){
	
    switch (event_id) {
		
        case WIFI_EVENT_AP_START:
            ESP_LOGI(TAG, "WIFI AP Started");
        
            break;

        case WIFI_EVENT_AP_STOP:
            ESP_LOGI(TAG, "WIFI AP Stopped");
           
            break;

        case WIFI_EVENT_AP_STACONNECTED: {
            wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
            ESP_LOGI(TAG, "WIFI AP-Station connected: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
            break;
        }

        case WIFI_EVENT_AP_STADISCONNECTED: {
            wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
            ESP_LOGI(TAG, "WIFI AP-Station disconnected: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
            break;
        }

          default:
            break;
    }
   
   } else if (event_base == IP_EVENT){
	   
	    switch (event_id) {
        case IP_EVENT_AP_STAIPASSIGNED: {
            ip_event_ap_staipassigned_t* event = (ip_event_ap_staipassigned_t*) event_data;
           
              snprintf(WIFI_CREDENTIAL.AP_LOCAL_IP_STR, sizeof(WIFI_CREDENTIAL.AP_LOCAL_IP_STR),"192.168.4.1");
              snprintf(WIFI_CREDENTIAL.AP_IP_STR, sizeof(WIFI_CREDENTIAL.AP_IP_STR), IPSTR, IP2STR(&event->ip));
             ESP_LOGI(TAG, "Station assigned IP: %s" ,WIFI_CREDENTIAL.AP_IP_STR);
            break;
        }

        default:
            break;
    }
	   
	   }
}


void WIFI_FALLBACK(char* MODE){
	 
	
	    esp_wifi_get_mode(&WIFI_MODE);
	    ESP_LOGI("WIFI_FALLBACK", "IN WIFI_FALLBACK");
	    
       // STOP_START_HTTP_SERVER(&server, true, false);  // event cannot stop sttp server 
        
    /*     if(MQTT_INNITIALIZED_FLAG && client != NULL && !MQTT_STOP_FLAG){
	             ESP_LOGW("WIFI_FALLBACK", "FOURCE ESP MQTT STOP");
                 esp_mqtt_client_stop(client);
                 esp_mqtt_client_unregister_event( client, ESP_EVENT_ANY_ID,mqtt_event_handler);
                 MQTT_STOP_FLAG =  true;
                 MQTT_CONNECTED_FLAG  = false;
              
              }*/
              
     
       
      if(WIFI_MODE == WIFI_MODE_STA){ 
		 
          esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler);
          esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &HTTP_disconnect_handler);

		
		//  vTaskDelay(10 / portTICK_PERIOD_MS);
          ESP_LOGI("WIFI_FALLBACK","CURRENT MODE :STA MODE");
          esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_sta);
          esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta);
          esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_LOST_IP, &wifi_event_handler_sta);
          esp_wifi_disconnect(); 
          
       }else if(WIFI_MODE == WIFI_MODE_AP ){
		   
		  ESP_LOGI("WIFI_FALLBACK","CURRENT MODE :AP MODE");
		  
		  esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler);
          esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler);
       
          esp_event_handler_unregister(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap);
          esp_event_handler_unregister(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap);
    
       }else if(WIFI_MODE == WIFI_MODE_APSTA ){
		   
		   ESP_LOGI("WIFI_FALLBACK","CURRENT MODE :AP+STA MODE");
		     esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler);
             esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler);
            
             esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID,&wifi_event_handler_ap);
             esp_event_handler_unregister(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap);
	   
		   
           if(WIFI_MODE_APSTA_STA_ENABLE){
			  
		     //vTaskDelay(10 / portTICK_PERIOD_MS);
			 esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_sta);
             esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta);
             esp_wifi_disconnect();
           }
           
            
	   }else{ 
		   
		  ESP_LOGE("WIFI_FALLBACK", "WIFI_MODE INVALID MODE: %s", MODE); 
		   
		    }
		
          WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
          ESP_LOGI("WIFI_FALLBACK", "FORCE STOP WIFI ");
          esp_wifi_stop();
          vTaskDelay(5 / portTICK_PERIOD_MS);
          ESP_LOGI("WIFI_FALLBACK", "FORCE DE-INIT WIFI ");
          esp_wifi_deinit();  

          esp_netif_t* sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
          if(sta_netif){
          ESP_LOGI("WIFI_FALLBACK", "Destroying existing STA netif");
          esp_netif_destroy_default_wifi(sta_netif);}

        
          esp_netif_t* AP_netif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
          if(AP_netif){
          ESP_LOGI("WIFI_FALLBACK", "Destroying existing AP netif");
          esp_netif_destroy_default_wifi(AP_netif);}
        
          
          memset(WIFI_CREDENTIAL.STA_IP_STR, 0, sizeof(WIFI_CREDENTIAL.STA_IP_STR)); 
          memset(WIFI_CREDENTIAL.AP_IP_STR, 0, sizeof(WIFI_CREDENTIAL.AP_IP_STR));

              if(strcmp(MODE,"WIFI_AP_STA")==0){

                 ESP_LOGI("WIFI_FALLBACK", "STARTING AP+STA MODE......");
                 esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler, &server);
                 esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
                 wifi_init_ap_sta();
                
              }else if(strcmp(MODE,"WIFI_STA")==0){
			     ESP_LOGI("WIFI_FALLBACK", "STARTING STA MODE......");
			     esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler, &server);
               //  esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &HTTP_disconnect_handler, &server);
			     wifi_init_sta();
				     
			  }else if(strcmp(MODE,"WIFI_AP")==0){
				ESP_LOGI("WIFI_FALLBACK", "STARTING AP MODE......");
				esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler, &server);
                esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
                wifi_init_ap();
			  }else if(strcmp(MODE,"ESP_RESTART")==0){
              ESP_LOGI("WIFI_FALLBACK", "ESP_RESTART......");
                PUMP_BOARD_Inhibit();
                PUMP_ACTIVITY_LOG("RESET_REQUEST","SYSTEM","Software restart requested");
                vTaskDelay(pdMS_TO_TICKS(300));
                (void)PUMP_SYSTEM_FlushLogs(1500);
                esp_restart();
              
               }else{
				   
			    ESP_LOGE("WIFI_FALLBACK", "NOTHING MATCH INVALID MODE: %s", MODE);
				//SETTING_TRANSMISSION_STATUS_FLAG = true;
				return;
			   }
	
	esp_wifi_get_mode(&WIFI_MODE);
	//SETTING_TRANSMISSION_STATUS_FLAG = true;           
	return;
                      
}

 cJSON * CREATE_WIFI_CREDENTIAL_JSON(){
	
    cJSON *root = cJSON_CreateObject();
    if(!root){
        ESP_LOGE("WIFI_JSON", "Failed to create JSON root");
        return NULL;
    }

    cJSON *wifi_config = cJSON_CreateObject();
    if (!wifi_config){
       if(root){ cJSON_Delete(root); }
        ESP_LOGE("WIFI_JSON", "Failed to create WIFI_CONFIGURATION object");
        return NULL;
    }
   
    cJSON_AddNumberToObject(wifi_config, "RSSI_DBI", WIFI_CREDENTIAL.RSSI_DBI);
    cJSON_AddNumberToObject(wifi_config, "RSSI_PER", WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(wifi_config, "AP_SSID_AP_MODE", WIFI_CREDENTIAL.AP_SSID_AP_MODE);

    cJSON_AddStringToObject(wifi_config, "AP_SSID_STA_MODE", WIFI_CREDENTIAL.AP_SSID_STA_MODE);

    cJSON_AddStringToObject(wifi_config, "MAC_ADDRESS_STR", WIFI_CREDENTIAL.MAC_ADDRESS_STR);
    cJSON_AddStringToObject(wifi_config, "ESP_SERIAL_NUMBER_STR", WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR);
    cJSON_AddStringToObject(wifi_config, "STA_IP_STR", WIFI_CREDENTIAL.STA_IP_STR);
    cJSON_AddStringToObject(wifi_config, "AP_IP_STR", WIFI_CREDENTIAL.AP_LOCAL_IP_STR);
    cJSON_AddStringToObject(wifi_config, "HOST_NAME_STR", WIFI_CREDENTIAL.HOST_NAME_STR);
   
   
    char TEMP_CHAR_20_STR[20];
    snprintf(TEMP_CHAR_20_STR,sizeof(TEMP_CHAR_20_STR),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(wifi_config, "WIFI_STRENGTH", TEMP_CHAR_20_STR);
   
   
   cJSON *wifi_setting = cJSON_CreateObject();
    if(!wifi_setting){
        if(wifi_config){ cJSON_Delete(wifi_config); }
        if(root){ cJSON_Delete(root); }
        ESP_LOGE("WIFI_JSON", "Failed to create WIFI_SETTING object");
        return NULL;
    }
   

        if(WIFI_CREDENTIAL.STATIC_DYNAMIC_IP == true){
		 strncpy(TEMP_CHAR_20_STR, "STATIC", sizeof(TEMP_CHAR_20_STR));
	    }else if(WIFI_CREDENTIAL.STATIC_DYNAMIC_IP == false){
		strncpy(TEMP_CHAR_20_STR, "DYNAMIC", sizeof(TEMP_CHAR_20_STR)); }
    
    cJSON_AddStringToObject(wifi_setting, "STATIC_DYNAMIC_IP", TEMP_CHAR_20_STR);
    cJSON_AddStringToObject(wifi_setting, "STATIC_IP", WIFI_CREDENTIAL.STATIC_IP);
    cJSON_AddStringToObject(wifi_setting, "GATEWAY_IP", WIFI_CREDENTIAL.GATEWAY_IP);
    cJSON_AddStringToObject(wifi_setting, "RSSI_EVA_STR", WIFI_CREDENTIAL.RSSI_EVA_STR);
    cJSON_AddStringToObject(wifi_setting, "WIFI_MODE", WIFI_CREDENTIAL.INIT_WIFI_MODE_STR);// ACCESS_POINT_MODE || STATION_MODE
      
         
        if(WIFI_CREDENTIAL.STA_AUTO_SWITCHING == true){
		 strncpy(TEMP_CHAR_20_STR, "ENABLE", sizeof(TEMP_CHAR_20_STR));
	    }else if(WIFI_CREDENTIAL.STA_AUTO_SWITCHING == false){
		strncpy(TEMP_CHAR_20_STR, "DISABLE", sizeof(TEMP_CHAR_20_STR));
	    }
    
   cJSON_AddStringToObject(wifi_setting, "STA_AUTO_SWITCHING", TEMP_CHAR_20_STR);
   
   
    /* if(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR == true){
		 strncpy(TEMP_CHAR_20_STR, "ACCESS_POINT_MODE", sizeof(TEMP_CHAR_20_STR));
	  }else if(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR == false){
		strncpy(TEMP_CHAR_20_STR, "STATION_MODE", sizeof(TEMP_CHAR_20_STR));
	  }
    */    
    

   
   
   
   cJSON_AddNumberToObject(wifi_setting, "STA_AUTO_SWITCHING_SCAN_RATE", WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE);
   cJSON_AddNumberToObject(wifi_setting, "CHANNEL_AP", WIFI_CREDENTIAL.CHANNEL_AP);
   cJSON_AddNumberToObject(wifi_setting, "MAX_STA_CONN_AP", WIFI_CREDENTIAL.MAX_STA_CONN_AP);
   cJSON_AddNumberToObject(wifi_setting, "MAX_AP_LIST", WIFI_CREDENTIAL.MAX_AP_LIST);
   cJSON_AddNumberToObject(wifi_setting, "MAX_CONN_RETRY", WIFI_CREDENTIAL.MAX_CONN_RETRY);

   cJSON_AddItemToObject(wifi_config, "WIFI_SETTING", wifi_setting);
     
   cJSON_AddItemToObject(root, "WIFI_CONFIGURATION", wifi_config);

    return  root;
      
}

esp_err_t WIFI_CONFIGURATION_PARSE_NVS(const char *content , uint16_t content_LEN , bool NVS_SAVE_REINIT ,httpd_req_t *req){
	
	  cJSON *root = cJSON_Parse(content);
      if(root == NULL){
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "Failed to parse JSON");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG,  "Invalid JSON",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
            
            return ESP_FAIL;
        }
        
  
        cJSON *wifi_config = cJSON_GetObjectItem(root, "WIFI_CONFIGURATION");
        if (!cJSON_IsObject(wifi_config)){
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "Missing WIFI_CONFIGURATION OBJECT");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID WIFI_CONFIGURATION ",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
             ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
            if(root){ cJSON_Delete(root); }
             return ESP_FAIL;
        }
        
         cJSON *temp;
         char AP_SSID_STA_MODE[32];
         char AP_PASSWORD_STA_MODE[32];
         bool IP_TYPE = false;
         char GATEWAY_IP[20];
         char STATIC_IP[20];
         char WIFI_MODE[20];
         
         
        temp = cJSON_GetObjectItem(wifi_config, "SSID");
        if (temp && cJSON_IsString(temp)){
            strncpy(AP_SSID_STA_MODE, temp->valuestring, sizeof(AP_SSID_STA_MODE) - 1);
            AP_SSID_STA_MODE[sizeof(AP_SSID_STA_MODE) - 1] = '\0';
        
        }else{
			//strncpy(AP_SSID_STA_MODE,WIFI_CREDENTIAL.AP_SSID_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE));
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "Invalid or missing AP_SSID_STA_MODE");
            if(root){ cJSON_Delete(root); }
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID AP_SSID_STA_MODE",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
            return ESP_FAIL;
          }

        temp = cJSON_GetObjectItem(wifi_config, "PASSWORD");
        if (temp && cJSON_IsString(temp)){
            strncpy(AP_PASSWORD_STA_MODE, temp->valuestring, sizeof(AP_PASSWORD_STA_MODE) - 1);
            AP_PASSWORD_STA_MODE[sizeof(AP_PASSWORD_STA_MODE) - 1] = '\0';
        
        }else{
			//strncpy(AP_PASSWORD_STA_MODE,WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE));
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID AP_PASSWORD_STA_MODE");
             if(root){ cJSON_Delete(root); }
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID AP_PASSWORD_STA_MODE",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
             ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
            return ESP_FAIL;
            }
        
       
        
        
         cJSON *wifi_setting_obj = cJSON_GetObjectItem(wifi_config, "WIFI_SETTING");
         if(cJSON_IsObject(wifi_setting_obj)){
          
          temp = cJSON_GetObjectItem(wifi_setting_obj, "STATIC_DYNAMIC_IP");
          if(temp && cJSON_IsString(temp)){
			  
            if(strcmp(temp->valuestring, "STATIC") == 0){
		 	IP_TYPE = true;
			//WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = true;
	     	}else if(strcmp(temp->valuestring,"DYNAMIC") == 0){
			//WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = false;
			IP_TYPE = false;
	        }
          
        
        }else{
             ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID STATIC_DYNAMIC_IP");
             strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG,  "INVALID STATIC_DYNAMIC_IP",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
              ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
            }
        
           
        
          temp = cJSON_GetObjectItem(wifi_setting_obj, "STATIC_IP");
         if (temp && cJSON_IsString(temp)) {
            strncpy(STATIC_IP, temp->valuestring, sizeof(STATIC_IP) - 1);
            STATIC_IP[sizeof(STATIC_IP) - 1] = '\0';
        } else {
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID STATIC_IP");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID STATIC_IP",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
           // cJSON_Delete(parsed_json);
          //  return ESP_FAIL;
        }

        temp = cJSON_GetObjectItem(wifi_setting_obj, "GATEWAY_IP");
        if (temp && cJSON_IsString(temp)) {
            strncpy(GATEWAY_IP, temp->valuestring, sizeof(GATEWAY_IP) - 1);
            GATEWAY_IP[sizeof(GATEWAY_IP) - 1] = '\0';
        } else {
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID GATEWAY_IP");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID GATEWAY_IP",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
             ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
           // cJSON_Delete(parsed_json);
          //  return ESP_FAIL;
        }
        
        
        
        temp = cJSON_GetObjectItem(wifi_setting_obj, "MAX_CONN_RETRY");
        if (temp && cJSON_IsNumber(temp)){
            WIFI_CREDENTIAL.MAX_CONN_RETRY =  temp->valueint;
        }else{
			ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID  STA_RETRY_COUNT");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID MAX_CONN_RETRY",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
           // cJSON_Delete(parsed_json);
          //  return ESP_FAIL;
            }
        
        
        
            temp = cJSON_GetObjectItem(wifi_setting_obj, "WIFI_MODE");
            if (temp && cJSON_IsString(temp)){
		     strncpy(WIFI_MODE, temp->valuestring, sizeof(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR));
      
            }else{
			
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "INVALID WIFI_MODE");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID WIFI_MODE",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
            //cJSON_Delete(parsed_json);
            //return ESP_FAIL;
            }
        
        
          temp = cJSON_GetObjectItem(wifi_setting_obj, "STA_AUTO_SWITCHING");
          if (temp && cJSON_IsString(temp)){
            if(strcmp(temp->valuestring,"ENABLE") == 0){
			WIFI_CREDENTIAL.STA_AUTO_SWITCHING= true;
	     	}else if(strcmp(temp->valuestring,"DISABLE") == 0){
		    WIFI_CREDENTIAL.STA_AUTO_SWITCHING= false;
	        }
	        
        }else{
			
            ESP_LOGE("WIFI_CONFIGURATION_PARSE_NVS", "Invalid or missing STA_AUTO_SWITCHING");
            strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID STA_AUTO_SWITCHING",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
            //cJSON_Delete(parsed_json);
            //return ESP_FAIL;
            }
        
        
          temp = cJSON_GetObjectItem(wifi_setting_obj, "STA_AUTO_SWITCHING_SCAN_RATE");
	      if (temp && cJSON_IsNumber(temp)){
             WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE  =  temp->valueint;
             }else if (temp && cJSON_IsString(temp)){ 
             WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE  =  atoi(temp->valuestring);
             }
             
             if(WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE  <=  800 ){ 
             WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE  = 800;
              }
        
        
        
        }else{
			
			  ESP_LOGW("WIFI_CONFIGURATION_HANDLER", "Missing WIFI_SETTING object");
			  strcpy(GATEWAY_IP,WIFI_CREDENTIAL.GATEWAY_IP); 
			  strcpy(STATIC_IP,WIFI_CREDENTIAL.STATIC_IP);
			  IP_TYPE  = WIFI_CREDENTIAL.STATIC_DYNAMIC_IP;
			  strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "Missing WIFI_SETTING object",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
			 
             }
             
        if(root){  cJSON_Delete(root); }
        
         ESP_LOGI("WIFI_CONFIGURATION_HANDLER", "NEW/OLD WIFI MODE : %s / %s ",WIFI_MODE,WIFI_CREDENTIAL.INIT_WIFI_MODE_STR);
        /* Removed credential-bearing debug output. */
        
        
		 if(NVS_SAVE_REINIT){  
			 
         esp_err_t err = STORE_JSON_BODY_TO_NVS("WIFI_CONFIG_NVS", "LEN_NVS", "CONTENT_NVS",content_LEN, content, NULL);   
         if(err == ESP_OK){
			 
			//if(req !=NULL){httpd_resp_send(req, "WIFI CONFIGURATION SUCCESSFULL", HTTPD_RESP_USE_STRLEN);} 
			
			 strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG,"SAVE WIFI CONFIGURATION SUCCESSFULL",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG)); 
			 ESP_LOGI("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);

	       //  esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,STA_MODE_WIFI_FALLBACK,NULL,0,portMAX_DELAY);
               
          }else{
			  
			 if(req !=NULL){httpd_resp_send(req, "WIFI SAVE CONFIGURATION FAILED", HTTPD_RESP_USE_STRLEN);}  
			 strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG,"WIFI CONFIGURATION FAILED TO SAVE",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
			 ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
		     return ESP_FAIL;
           } 

         if( strcmp(WIFI_MODE,"STATION_MODE") == 0 ){
		
			 if(strlen(AP_SSID_STA_MODE) < 2 || strlen(AP_PASSWORD_STA_MODE ) < 2 ){
              strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "INVALID AP NAME OR PASSWORD_STA_MODE",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
              if(req !=NULL){httpd_resp_send(req,WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, HTTPD_RESP_USE_STRLEN);}
              ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
              return ESP_FAIL;
		   }
			 
		  if(strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,AP_SSID_STA_MODE) != 0  
          || strcmp(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,AP_PASSWORD_STA_MODE) !=0 
          || WIFI_CREDENTIAL.STATIC_DYNAMIC_IP != IP_TYPE 
          || strcmp(WIFI_CREDENTIAL.STATIC_IP,STATIC_IP) != 0 
          || strcmp(WIFI_CREDENTIAL.GATEWAY_IP,GATEWAY_IP) != 0
          || strcmp(WIFI_CREDENTIAL.STATIC_IP,STATIC_IP) != 0 
          || strcmp(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,WIFI_MODE) != 0 
             ){  
       
           strncpy(WIFI_CREDENTIAL.AP_SSID_STA_MODE,AP_SSID_STA_MODE,  sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE));
           strncpy(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,AP_PASSWORD_STA_MODE,sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE));  
           strcpy(WIFI_CREDENTIAL.GATEWAY_IP,GATEWAY_IP); 
		   strcpy(WIFI_CREDENTIAL.STATIC_IP,STATIC_IP);
		   WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = IP_TYPE;
           strcpy(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,WIFI_MODE);
       
         esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,STA_MODE_WIFI_FALLBACK,NULL,0,portMAX_DELAY);
         return ESP_OK;   
           
           }else{ 
			   
			strncpy(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, "WIFI CONFIGURATION ALREADY EXIT SAME",sizeof(WIFI_CREDENTIAL.SYSTEM_ERROR_MSG));
			ESP_LOGW("WIFI_CONFIGURATION_HANDLER", "%s",WIFI_CREDENTIAL.SYSTEM_ERROR_MSG);
			 if(req !=NULL){httpd_resp_send(req,WIFI_CREDENTIAL.SYSTEM_ERROR_MSG, HTTPD_RESP_USE_STRLEN);}
			 return ESP_OK;
			 
		    }
		    
		    
		 }else if( strcmp(WIFI_MODE,"ACCESS_POINT_MODE") == 0 ){    
			
			   strncpy(WIFI_CREDENTIAL.AP_SSID_STA_MODE,AP_SSID_STA_MODE,  sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE));
               strncpy(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,AP_PASSWORD_STA_MODE,sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE));  
               strcpy(WIFI_CREDENTIAL.GATEWAY_IP,GATEWAY_IP); 
		       strcpy(WIFI_CREDENTIAL.STATIC_IP,STATIC_IP);
		       WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = IP_TYPE;
		       strcpy(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,WIFI_MODE);
		      
		      WIFI_MODE_APSTA_STA_ENABLE = true;
			  esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,AP_STA_WIFI_FALLBACK,NULL,0,portMAX_DELAY);
            
             return ESP_OK;
       
		 }else{
			 
			 ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "INVALID WIFI MODE %s",WIFI_MODE);
			 
			 }
   
         }else{ 
		
		   ESP_LOGI("WIFI_CONFIGURATION_HANDLER", "PARSE WIFI CONFIGURATION");
		   
		   strncpy(WIFI_CREDENTIAL.AP_SSID_STA_MODE,AP_SSID_STA_MODE,  sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE));
           strncpy(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,AP_PASSWORD_STA_MODE,sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE));  
           strcpy(WIFI_CREDENTIAL.GATEWAY_IP,GATEWAY_IP); 
		   strcpy(WIFI_CREDENTIAL.STATIC_IP,STATIC_IP);
		   WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = IP_TYPE;
		   strcpy(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,WIFI_MODE);
		   
		   }
		    
	return ESP_OK;
}


esp_err_t WIFI_CONFIGURATION_HANDLER(httpd_req_t *req){

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    
     AUTH_CONTEXT_t auth_ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,PERM_SYSTEM_CONFIGURATION,&auth_ctx)!=ESP_OK)return ESP_OK;


    ESP_LOGI(WIFI_TAG, "WIFI_CONFIGURATION_HANDLER request received");

    if(req->method == HTTP_GET){
    
       ESP_LOGI("DEVICE_LOGGER_DATA"," GET WIFI_CONFIGURATION_HANDLER received");
    
      cJSON *root = CREATE_WIFI_CREDENTIAL_JSON();
      if(!root){
        ESP_LOGE("WIFI_CONFIGURATION_HANDLER", "Failed to create JSON object.");
         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "WIFI CONFIGURATION SERVER ERROR");
         return ESP_FAIL;
     }
      char *TEMP_DATA = NULL;
    TEMP_DATA = cJSON_PrintUnformatted(root); 
    if(root){cJSON_Delete(root);}
    if (!TEMP_DATA ){
        ESP_LOGE("REPORT_LOG_DATA", "Failed to serialize JSON data.");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "WIFI CONGIF READ ERROR");
        return ESP_FAIL;
    }
    
      printf("WIFI CONFIG DATA :%s \n",TEMP_DATA );
      httpd_resp_set_type(req, "application/json");
      httpd_resp_send(req, TEMP_DATA, HTTPD_RESP_USE_STRLEN);
      
      
       if(TEMP_DATA != NULL){
          free(TEMP_DATA);
          TEMP_DATA= NULL;  
         }
 
    }else if(req->method == HTTP_POST){

        //    if(user_authentication_enabled_flag == true){
        //     if(auth_ctx.role != USER_ROLE_ADMIN && auth_ctx.role != USER_ROLE_MASTER_ADMIN ){
        //     ESP_LOGW("WIFI_CONFIGURATION_HANDLER", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
        //     send_forbidden(req, true);
        //     return ESP_ERR_INVALID_STATE;
        //     } 
        //  }
       
			
         if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
        /* Removed credential-bearing debug output. */
         
       // httpd_resp_send(req, "WIFI CONFIGURATION SUCCESSFULL ", HTTPD_RESP_USE_STRLEN);
     
       err = WIFI_CONFIGURATION_PARSE_NVS(HTTP_POST_CONTENT,req->content_len ,true ,req);
       if(err == ESP_OK){
           PUMP_ACTIVITY_LOG("CONFIG_CHANGE",auth_ctx.USER_ID,"WiFi configuration accepted");
			  httpd_resp_send(req, "WIFI CONFIGURATION SUCCESSFUL ", HTTPD_RESP_USE_STRLEN); 
		  
       }else{
		   
             httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "WIFI CONFIGURATION JSON ERROR");
            } 
        
      if(HTTP_POST_CONTENT){
      free(HTTP_POST_CONTENT);
      HTTP_POST_CONTENT = NULL;
      }
      
       }else{
             httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID WIFI CONFIGURATION CONTENT");
            } 
      
    }else{
        httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD_NOT_ALLOWED");
        return ESP_FAIL;
    }
    
    

    return ESP_OK;
}

void nvs_read_wifi(){
	
 
    char *JSON_BODY_NVS_CONTENT = NULL;
    esp_err_t err = READ_JSON_BODY_FROM_NVS("WIFI_CONFIG_NVS", "LEN_NVS", "CONTENT_NVS", &JSON_BODY_NVS_CONTENT, NULL);
    if(err != ESP_OK){
       ESP_LOGE("nvs_read_wifi", "Failed to read WIFI_CONFIG_NVS  JSON body from NVS");
   
      }else if(err == ESP_ERR_NVS_NOT_FOUND){
        
        ESP_LOGE("nvs_read_wifi", "Failed to read WIFI_CONFIG_NVS NVS NOT FOUND");
          
    }else if(err == ESP_OK && JSON_BODY_NVS_CONTENT != NULL){
		  
        /* Removed credential-bearing debug output. */
      WIFI_CONFIGURATION_PARSE_NVS(JSON_BODY_NVS_CONTENT,0,false ,NULL );
	      
    }
    
      if(JSON_BODY_NVS_CONTENT != NULL){
       free(JSON_BODY_NVS_CONTENT);
       JSON_BODY_NVS_CONTENT = NULL;  // Prevent accidental reuse
     } 
   
 printf("nvs_read_wifi |  AP_SSID_STA_MODE LEN : %d | SSID_NAME:%s\n ",strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE),WIFI_CREDENTIAL.AP_SSID_STA_MODE);
        /* Removed credential-bearing debug output. */
    
}

wifi_ap_record_t *wifi_scan(uint16_t *found_ap_count){
	
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true,
       .scan_type = WIFI_SCAN_TYPE_PASSIVE,
       // .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        //.scan_time.passive = 200,
        .scan_time.active.min = 150,
        .scan_time.active.max = 200,
    
    };

    ESP_LOGI("WIFI_SCAN_TAG", "Starting Wi-Fi scan......");
    err = esp_wifi_scan_start(&scan_config, true);
    if(err != ESP_OK){ 
	  ESP_LOGE("WIFI_SCAN_TAG", "Scan start failed: %s", esp_err_to_name(err));
        return NULL;
     }

    uint16_t ap_count = 0;
    err = esp_wifi_scan_get_ap_num(&ap_count);
    if (err != ESP_OK){
        ESP_LOGE("WIFI_SCAN", "Failed to get AP count: %s", esp_err_to_name(err));
        return NULL;
    }ESP_LOGI("WIFI_SCAN", "Number of Access Points found: %d", ap_count);

    if (ap_count == 0){
		ESP_LOGE("WIFI_SCAN", "ERROR Number of Access Points found: %d", ap_count);
		return NULL;
      }
     
     if(ap_count > WIFI_CREDENTIAL.MAX_AP_LIST){
        ap_count = WIFI_CREDENTIAL.MAX_AP_LIST;
    }
    
    *found_ap_count = ap_count;  // Return the number of APs found
    wifi_ap_record_t *ap_records = (wifi_ap_record_t *)malloc(ap_count * sizeof(wifi_ap_record_t));
    if (ap_records == NULL) {
        ESP_LOGE("WIFI_SCAN_TAG", "Memory allocation failed");
        return NULL;
    }


  if(esp_wifi_scan_get_ap_records(&ap_count, ap_records) != ESP_OK){
    ESP_LOGE("WIFI_SCAN_TAG", "Failed to get AP records");
      if (ap_records){
         free(ap_records);
         ap_records = NULL;
      }
    return NULL;
}

             for(int i = 0; i < ap_count; i++){		
              printf("SCAN NETWORK:%s |RSSI: %ddBm |CHANNEL: %d", ap_records[i].ssid, ap_records[i].rssi, ap_records[i].primary);
              printf("|MAC: %02x:%02x:%02x:%02x:%02x:%02x \n",ap_records[i].bssid[0], ap_records[i].bssid[1], ap_records[i].bssid[2],ap_records[i].bssid[3], ap_records[i].bssid[4], ap_records[i].bssid[5]);
             // printf("==== MAC: %d:%d:%d:%d:%d:%d \n",ap_records[i].bssid[0], ap_records[i].bssid[1], ap_records[i].bssid[2],ap_records[i].bssid[3], ap_records[i].bssid[4], ap_records[i].bssid[5]);
            }

   
     return ap_records;
     
}

esp_err_t WIFI_AVAILABLE_NETWORK_HANDLER(httpd_req_t *req){
	
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

    if(req->method == HTTP_GET){
		uint16_t ap_count = 0;
		
        wifi_ap_record_t *ap_records = wifi_scan(&ap_count);
       if(ap_records == NULL && ap_count > 0 ){
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "NETWORK FAILED");
            return ESP_FAIL;
        }

        cJSON *json_root = cJSON_CreateObject();
        cJSON *json_array = cJSON_CreateArray();

        for (int i = 0; i < ap_count; i++){
			
            cJSON *ap_json = cJSON_CreateObject();
            cJSON_AddStringToObject(ap_json, "SSID", (char *)ap_records[i].ssid);
            char RSSI_EVA_STR[20];
             uint16_t  RSSI_PER  = rssi_to_percent(ap_records[i].rssi);
              strncpy(RSSI_EVA_STR , evaluate_rssi(ap_records[i].rssi),sizeof(RSSI_EVA_STR));
               
            
            cJSON_AddNumberToObject(ap_json, "RSSI", ap_records[i].rssi);
            cJSON_AddNumberToObject(ap_json, "RSSI_PER", RSSI_PER);
            cJSON_AddStringToObject(ap_json, "RSSI_STR", RSSI_EVA_STR);
            
            cJSON_AddNumberToObject(ap_json, "CHANNEL", ap_records[i].primary);
            cJSON_AddItemToArray(json_array, ap_json);
        }
        
        cJSON_AddNumberToObject(json_root, "NETWORK_COUNT", ap_count);
        cJSON_AddItemToObject(json_root, "AVAILABLE_WIFI_NETWORKS", json_array);
        char *TEMP_DATA = NULL; 
        TEMP_DATA = cJSON_PrintUnformatted(json_root);
        if(TEMP_DATA){
        ESP_LOGI("WIFI_SCAN_TAG", "Scanned APs JSON: %s", TEMP_DATA);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, TEMP_DATA, strlen(TEMP_DATA));
        }else{
	    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "NETWORK FAILED");
		}
          
        esp_wifi_clear_ap_list();
        
        if(ap_records){ 
        free(ap_records); 
        ap_records = NULL;
        }
      
        if(json_root){
        cJSON_Delete(json_root);
        }
        
        if(TEMP_DATA){
        free(TEMP_DATA);
        TEMP_DATA = NULL;
        }
        
       
        
    }else{
		
        httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "Method Not Allowed");
        return ESP_FAIL;
    }

    return ESP_OK;
}





void STA_SSID_SCAN_TASK(void *pvParameters){
	
    uint16_t ap_count = 0;

    while (1) {
        wifi_ap_record_t *ap_list = wifi_scan(&ap_count);

        if (ap_list != NULL && ap_count > 0){
            for (int i = 0; i < ap_count; i++){
                if (strncmp((const char *)ap_list[i].ssid, WIFI_CREDENTIAL.AP_SSID_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE)) == 0) {
                    ESP_LOGI("STA_SSID_SCAN_TASK", "Matched known SSID: %s | RSSI: %d | Channel: %d",ap_list[i].ssid, ap_list[i].rssi, ap_list[i].primary);
                    esp_wifi_clear_ap_list();
                    if (ap_list){
                    free(ap_list);
                    ap_list = NULL;
                    }
                   
                    if(WIFI_MODE == WIFI_MODE_APSTA){
                        ESP_LOGI("STA_SSID_SCAN_TASK", "Switching from AP+STA to STA mode...");
                        vTaskDelay(pdMS_TO_TICKS(50)); 
                        WIFI_FALLBACK("WIFI_STA");
                    } else{
                        ESP_LOGI("STA_SSID_SCAN_TASK", "Already in STA mode. No fallback needed.");
                    }

                    vTaskDelete(NULL);  // End task after successful switch
                    return;
                }
            }
                  esp_wifi_clear_ap_list();
                   if (ap_list){
                    free(ap_list);
                    ap_list = NULL;
                    }
        } else {
            ESP_LOGW("STA_SSID_SCAN_TASK", "No access points found during scan.");
        }

        ESP_LOGW("STA_SSID_SCAN_TASK", "No known SSID (%s) found in this scan cycle.", WIFI_CREDENTIAL.AP_SSID_STA_MODE);

        // Wait before next scan
        vTaskDelay(pdMS_TO_TICKS(WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE));
    }

    // Task safety cleanup
    vTaskDelete(NULL);
}


void wifi_init_sta(void){

   //printf("WIFI STATION MODE\n ");
  //esp_netif_init();
 // esp_event_loop_create_default();	
	
    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
     if (sta_netif == NULL) {
        ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
       } 
  
    if(WIFI_CREDENTIAL.STATIC_DYNAMIC_IP && sta_netif != NULL){
    esp_netif_ip_info_t ip_info;
       memset(&ip_info, 0, sizeof(ip_info));
    ip_info.ip.addr = esp_ip4addr_aton(WIFI_CREDENTIAL.STATIC_IP);     // Static IP
    ip_info.gw.addr = esp_ip4addr_aton(WIFI_CREDENTIAL.GATEWAY_IP);      // Router gateway
    ip_info.netmask.addr = esp_ip4addr_aton("255.255.255.0");
   
     if (esp_netif_dhcpc_stop(sta_netif) == ESP_OK){
            if (esp_netif_set_ip_info(sta_netif, &ip_info) != ESP_OK){
                ESP_LOGE(WIFI_TAG, "esp_netif_set_ip_info failed");
            } else {
                ESP_LOGI(WIFI_TAG, "STATIC_IP CONGFIGUARED :%s GATEWAY_IP :%s",WIFI_CREDENTIAL.STATIC_IP, WIFI_CREDENTIAL.GATEWAY_IP);
            }
        } else {
            ESP_LOGW(WIFI_TAG, "esp_netif_dhcpc_stop failed or was not running");
        }
   
    

    }
 
 
   esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,    &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT,   IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta, NULL);
   esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_LOST_IP,  &wifi_event_handler_sta, NULL, NULL);
 
   esp_netif_set_hostname(sta_netif, WIFI_CREDENTIAL.HOST_NAME_STR);
    
    wifi_config_t wifi_config = {
        .sta = {
			//.failure_retry_cnt
	
            .ssid =     ESP_WIFI_SSID_STA_DEFAULT,
            .password = ESP_WIFI_PASS_STA_DEFAULT,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
           // .scan_method = WIFI_FAST_SCAN,
           
            .pmf_cfg = {
                .capable = false,
              
                .required = false
               
            },
        },
    };

  if (  WIFI_CREDENTIAL.AP_SSID_STA_MODE[0] != '\0'
   && strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE) >= 4 
   && strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,"NOT_CONFIGUARED") != 0
   && WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE[0] != '\0'
   && strlen(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) >= 4 
   && strcmp(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,"NOT_CONFIGUARED") != 0
   ){
	
   strncpy((char *)wifi_config.sta.ssid,WIFI_CREDENTIAL.AP_SSID_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE) - 1);
   strncpy((char *)wifi_config.sta.password,WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) - 1);

 }else{ESP_LOGE("WIFI","Invalid WiFi configuration");
 return ;
 }
 
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_max_tx_power(78);  // Set maximum TX power (78 = 19.5 dBm)
    esp_wifi_set_ps(WIFI_PS_NONE);  // Disable Wi-Fi power saving mode for max performance
   
  
    //esp_wifi_set_storage(WIFI_STORAGE_FLASH);  //WIFI_STORAGE_RAM	StORE Wi-Fi configuration  (Lost after restart or power off)  WIFI_STORAGE_FLASH	Saves Wi-Fi configuration in NVS Flash (Persistent after restart).
   // esp_wifi_set_storage( WIFI_STORAGE_RAM); 
   
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
    
 }

void wifi_init_ap(){
	
	
	  //  esp_netif_init();
	//  esp_event_loop_create_default();
	  
	  
	  esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();
     if (ap_netif == NULL) {
        ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
       // return ;
       } 	  
	
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

   // esp_event_handler_instance_register(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap,NULL,NULL);

   esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap,NULL);
   esp_event_handler_register(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap, NULL);
 

    wifi_config_t wifi_config_ap = {
        .ap = {
            .ssid = ESP_WIFI_SSID_AP_DEFAULT,
            .ssid_len = strlen(ESP_WIFI_SSID_AP_DEFAULT),
            .channel = WIFI_CREDENTIAL.CHANNEL_AP ,
            .password = ESP_WIFI_PASS_AP_DEFAULT,
            .max_connection = WIFI_CREDENTIAL.MAX_STA_CONN_AP,
			.authmode = WIFI_AUTH_WPA_WPA2_PSK,
			.pmf_cfg = {                            // Protected Management Frames 
            .capable = false,  // Enable PMF support
            .required = false // PMF is not mandatory
            }

        },
        
           };
           
           
if (strlen(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR) >= 12 && strcmp(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,"NOT_CONFIGURARED") !=0) {
	
	char ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR[50];
    snprintf(ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR, sizeof(ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR),"DCN-%s", WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR);
    strncpy((char *)wifi_config_ap.ap.ssid, ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR, sizeof(wifi_config_ap.ap.ssid));
    strncpy((char *)wifi_config_ap.ap.password, ESP_WIFI_PASS_AP_DEFAULT, sizeof(wifi_config_ap.ap.password));
   
}else{
	
    strncpy((char *)wifi_config_ap.ap.ssid, ESP_WIFI_SSID_AP_DEFAULT, sizeof(wifi_config_ap.ap.ssid));
    strncpy((char *)wifi_config_ap.ap.password, ESP_WIFI_PASS_AP_DEFAULT, sizeof(wifi_config_ap.ap.password));
}

wifi_config_ap.ap.ssid[sizeof(wifi_config_ap.ap.ssid) - 1] = '\0';
wifi_config_ap.ap.password[sizeof(wifi_config_ap.ap.password) - 1] = '\0';
wifi_config_ap.ap.ssid_len = strlen((char *)wifi_config_ap.ap.ssid);  
    
   if(ESP_WIFI_PASS_AP_ENABLE == false || wifi_config_ap.ap.ssid_len == 0){
    wifi_config_ap.ap.authmode = WIFI_AUTH_OPEN;
   }else{
    wifi_config_ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
   }
   
   
           esp_wifi_set_ps(WIFI_PS_NONE); 
           esp_wifi_set_mode(WIFI_MODE_AP);
           esp_wifi_set_config(WIFI_IF_AP, &wifi_config_ap);
           esp_wifi_start();
    
           
}


esp_netif_t * WIFI_APSTA_MODE_STA_CONFIG(void){
	
      esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
     if (sta_netif == NULL) {
        ESP_LOGW("WIFI_APSTA_MODE_STA_CONFIG", "Failed to create default Wi-Fi AP netif");
       } 
  
    if(WIFI_CREDENTIAL.STATIC_DYNAMIC_IP && sta_netif != NULL){
    esp_netif_ip_info_t ip_info;
       memset(&ip_info, 0, sizeof(ip_info));
    ip_info.ip.addr = esp_ip4addr_aton(WIFI_CREDENTIAL.STATIC_IP);     // Static IP
    ip_info.gw.addr = esp_ip4addr_aton(WIFI_CREDENTIAL.GATEWAY_IP);      // Router gateway
    ip_info.netmask.addr = esp_ip4addr_aton("255.255.255.0");
   
     if (esp_netif_dhcpc_stop(sta_netif) == ESP_OK){
            if (esp_netif_set_ip_info(sta_netif, &ip_info) != ESP_OK){
                ESP_LOGE("WIFI_APSTA_MODE_STA_CONFIG", "esp_netif_set_ip_info failed");
            } else {
                ESP_LOGI("WIFI_APSTA_MODE_STA_CONFIG", "STATIC_IP CONGFIGUARED :%s GATEWAY_IP :%s",WIFI_CREDENTIAL.STATIC_IP, WIFI_CREDENTIAL.GATEWAY_IP);
            }
        } else {
            ESP_LOGW("WIFI_APSTA_MODE_STA_CONFIG", "esp_netif_dhcpc_stop failed or was not running");
        }
   
    //esp_netif_dhcps_start(ap_netif);     // Restart DHCP server NOT NEEDED FOR STATIC 

    }
     
    
 
   esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,    &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT,   IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta, NULL);
   //esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_LOST_IP,  &wifi_event_handler_sta, NULL, NULL);

  //esp_netif_set_hostname(sta_netif, WIFI_CREDENTIAL.HOST_NAME_STR);
    wifi_config_t wifi_config = {
        .sta = {
			//.failure_retry_cnt
	
            .ssid =    ESP_WIFI_SSID_STA_DEFAULT,
            .password = ESP_WIFI_PASS_STA_DEFAULT,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
           // .scan_method = WIFI_FAST_SCAN,
           
            .pmf_cfg = {
                .capable = false,
              
                .required = false
               
            },
        },
    };

if (  WIFI_CREDENTIAL.AP_SSID_STA_MODE[0] != '\0'
   && strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE) >= 4 
   && strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,"NOT_CONFIGUARED") != 0
   && WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE[0] != '\0'
   && strlen(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) >= 4 
   && strcmp(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,"NOT_CONFIGUARED") != 0
   ){
	
   strncpy((char *)wifi_config.sta.ssid,WIFI_CREDENTIAL.AP_SSID_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_SSID_STA_MODE) - 1);
   strncpy((char *)wifi_config.sta.password,WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE, sizeof(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) - 1);

 }else{
	 
        /* Removed credential-bearing debug output. */
    strlcpy((char *)wifi_config.sta.ssid, ESP_WIFI_SSID_STA_DEFAULT, sizeof(wifi_config.sta.ssid));
    strlcpy((char *)wifi_config.sta.password, ESP_WIFI_PASS_STA_DEFAULT, sizeof(wifi_config.sta.password));
    
  
}
	
  esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
  esp_wifi_set_max_tx_power(78);  // Set maximum TX power (78 = 19.5 dBm)
  return sta_netif;
  
  }
 
 esp_netif_t * WIFI_APSTA_MODE_AP_CONFIG(void){
	 
	 esp_netif_t *esp_ap_netif = esp_netif_create_default_wifi_ap();
    if (esp_ap_netif == NULL){
    ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
    
   } 
  
    esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap,NULL);
    esp_event_handler_register(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap, NULL);
  
 
 
    wifi_config_t wifi_config_ap = {
           .ap = {
			    
               .ssid = ESP_WIFI_SSID_AP_DEFAULT,
               .ssid_len = 0,
               .password = ESP_WIFI_PASS_AP_DEFAULT,
               .channel = WIFI_CREDENTIAL.CHANNEL_AP , //6//1//11    
               .ssid_hidden= 0,
               .max_connection = WIFI_CREDENTIAL.MAX_STA_CONN_AP,
   			   .authmode = WIFI_AUTH_WPA2_PSK,
               .beacon_interval= 50, //100 
               .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP ,// Use AES-CCMP encryption
               .csa_count = 5 ,//Channel Switch Announcement (CSA)  //4-10 (Medium)	Balanced approach: Allows clients time to prepare
           
             // .sae_pwe_h2e
            //.ftm_responder
            //.dtim_period
               .pmf_cfg = {      // Protected Management Frames   If true, ESP32 supports PMF, but does not force clients to use it.If true, PMF is required, and clients must support PMF to connect.
               .capable = false,  // Enable PMF support
               .required = false // PMF is optional for clients
            
            }
            
           },

   
    };
    

    
if (strlen(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR) >= 12 && strcmp(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,"NOT_CONFIGUARED") != 0){
	
	char ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR[50];
    snprintf(ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR, sizeof(ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR),"%s-%s",DEFAULT_WIFI_SSID_PREFIX ,WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR);
    strncpy((char *)wifi_config_ap.ap.ssid, ESP_WIFI_SSID_AP_WIFI_CREDENTIALS_DEFAULT_STR, sizeof(wifi_config_ap.ap.ssid));
    strncpy((char *)wifi_config_ap.ap.password, ESP_WIFI_PASS_AP_DEFAULT, sizeof(wifi_config_ap.ap.password));
   
}else{
	
    strncpy((char *)wifi_config_ap.ap.ssid, ESP_WIFI_SSID_AP_DEFAULT, sizeof(wifi_config_ap.ap.ssid));
    strncpy((char *)wifi_config_ap.ap.password,ESP_WIFI_PASS_AP_DEFAULT, sizeof(wifi_config_ap.ap.password));
     
     }

wifi_config_ap.ap.ssid[sizeof(wifi_config_ap.ap.ssid) - 1] = '\0';
wifi_config_ap.ap.password[sizeof(wifi_config_ap.ap.password) - 1] = '\0';
wifi_config_ap.ap.ssid_len = strlen((char *)wifi_config_ap.ap.ssid);  

  ESP_LOGW(WIFI_TAG, "wifi_config_ap.ap.ssid_len : %d",wifi_config_ap.ap.ssid_len);   

  
   
    if (ESP_WIFI_PASS_AP_ENABLE == false || wifi_config_ap.ap.ssid_len == 0){
    wifi_config_ap.ap.authmode = WIFI_AUTH_OPEN;
   }else{
    wifi_config_ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
   }
   
     esp_wifi_set_config(WIFI_IF_AP, &wifi_config_ap);
	
	  return esp_ap_netif;
	  
}

void wifi_init_ap_sta(void){
	
   
   wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
   esp_wifi_init(&cfg);
  
    wifi_country_t country_config = {
    .cc = "IN",  // Country code for India //US 1-11
    .schan = 1,  // Start from channel 1
    .nchan = 13, // India allows channels 1-13
    .policy = WIFI_COUNTRY_POLICY_MANUAL // Use a fixed country setting

};esp_wifi_set_country(&country_config); // Set country configuration
    
   
    
     esp_wifi_set_ps(WIFI_PS_NONE);  
     esp_wifi_set_mode(WIFI_MODE_APSTA);
   
   
     ESP_LOGI(WIFI_TAG, "ESP_WIFI_MODE_AP_CONFIGURING......");
   // esp_netif_t *esp_netif_ap = WIFI_APSTA_MODE_AP_CONFIG();
      WIFI_APSTA_MODE_AP_CONFIG();
    
    if(WIFI_MODE_APSTA_STA_ENABLE){
    ESP_LOGI(WIFI_TAG, "ESP_WIFI_MODE_STA_CONFIGURING......");
    esp_netif_t *esp_netif_sta = WIFI_APSTA_MODE_STA_CONFIG();
    esp_netif_set_default_netif(esp_netif_sta);  
     }
   
    esp_wifi_start();
    esp_wifi_get_mode(&WIFI_MODE); 		


  /* if(esp_netif_napt_enable(esp_netif_ap) != ESP_OK){
       ESP_LOGE(WIFI_TAG, "NAPT not enabled on AP interface");
   }*/
 
   if(WIFI_MODE_APSTA_STA_ENABLE == false && WIFI_CREDENTIAL.STA_AUTO_SWITCHING  && strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE) > 4 && strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,"NOT_CONFIGURARED") !=0){
	     esp_wifi_get_mode(&WIFI_MODE); 
         xTaskCreate(STA_SSID_SCAN_TASK, "STA_SSID_SCAN_TASK", 4096, NULL, 3, NULL);
 
    }   
   
   
}

void WIFI_HTTPD_REGISTER_URI(httpd_handle_t server){

 static const httpd_uri_t cors_handle_WIFI_CONFIGURATION = {
	 
                       .uri       = "/WIFI_CONFIGURATION",
                       .method    = HTTP_OPTIONS,
                       .handler   = cors_handle,
                       .user_ctx  = NULL
};httpd_register_uri_handler(server, &cors_handle_WIFI_CONFIGURATION);
 
 static const httpd_uri_t WIFI_CONFIGURATION = {

    	     .uri       = "/WIFI_CONFIGURATION",
    	      .method    = HTTP_POST,
    	      .handler   = WIFI_CONFIGURATION_HANDLER,
    	      .user_ctx  = NULL
    	      
};httpd_register_uri_handler(server, &WIFI_CONFIGURATION);
      
static const httpd_uri_t GET_WIFI_CONFIGURATION = {

    	     .uri       = "/WIFI_CONFIGURATION",
    	      .method    = HTTP_GET,
    	      .handler   = WIFI_CONFIGURATION_HANDLER,
    	      .user_ctx  = NULL
    	      
};httpd_register_uri_handler(server, &GET_WIFI_CONFIGURATION);       
 
static const httpd_uri_t cors_handle_WIFI_AVAILABLE_NETWORK= {
                       .uri       = "/GET_WIFI_AVAILABLE_NETWORK",
                       .method    = HTTP_OPTIONS,
                       .handler   = cors_handle,
                       .user_ctx  = NULL
};httpd_register_uri_handler(server, &cors_handle_WIFI_AVAILABLE_NETWORK);
 
 static const httpd_uri_t GET_WIFI_AVAILABLE_NETWORK_URI = {

    	     .uri       = "/GET_WIFI_AVAILABLE_NETWORK",
    	      .method    = HTTP_GET,
    	      .handler   = WIFI_AVAILABLE_NETWORK_HANDLER,
    	      .user_ctx  = NULL
    	      
};httpd_register_uri_handler(server, &GET_WIFI_AVAILABLE_NETWORK_URI);

}             

void WIFI_INIT(){
	
	err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_NO_MEM){
       ESP_LOGE("WIFI_INIT", "esp_netif_init failed: %s", esp_err_to_name(err));
      }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE("WIFI_INIT", "esp_event_loop_create_default failed: %s", esp_err_to_name(err));
    }
	 
	 
	WIFI_CREDENTIAL.MAX_STA_CONN_AP =  10;
	WIFI_CREDENTIAL.MAX_CONN_RETRY =    5;
	WIFI_CREDENTIAL.STATIC_DYNAMIC_IP = false;
	strcpy(WIFI_CREDENTIAL.GATEWAY_IP,"192.168.0.1");
	strcpy(WIFI_CREDENTIAL.STATIC_IP,"192.168.0.50");
	strcpy(WIFI_CREDENTIAL.HOST_NAME_STR,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
	
	WIFI_CREDENTIAL.RSSI_DBI = 0;
	WIFI_CREDENTIAL.RSSI_PER = 0;
	WIFI_CREDENTIAL.MAX_AP_LIST = 16;
	WIFI_CREDENTIAL.CHANNEL_AP =   1;
    WIFI_CREDENTIAL.STA_AUTO_SWITCHING = false;
    WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE = 8000;
   
    
    
     strncpy(WIFI_CREDENTIAL.MAC_ADDRESS_STR,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,sizeof(WIFI_CREDENTIAL.MAC_ADDRESS_STR));
    
    if(strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) >= 12 && strcmp(NVS_STORAGE.SERIAL_NUMBER_STRING,"NOT_CONFIGUARED") != 0){
		
    strcpy(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
    
    }else{strcpy(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,"NOT_CONFIGUARED");}
  
    strcpy(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,"STATION_MODE"); //STATION_MODE  ||  ACCESS_POINT_MODE
    nvs_read_wifi();

       strcpy(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,"DUAL_MODE");
      ESP_LOGI("WIFI_INIT","ESP_SERIAL_NUMBER_STR   :LEN= [%d]:%s",strlen(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR),WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR);
      ESP_LOGI("WIFI_INIT","AP_SSID_STA_MODE        :LEN= [%d]:%s",strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE),WIFI_CREDENTIAL.AP_SSID_STA_MODE);
        /* Removed credential-bearing debug output. */
     
    if( strcmp(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,"DUAL_MODE") == 0  &&  strcmp(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,"NOT_CONFIGUARED") != 0 && strlen(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR) >= 12 && strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE) > 2 && strlen(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) > 2 && strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,"NOT_CONFIGUARED") !=0 && strcmp(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,"NOT_CONFIGUARED") !=0){
		     
		     ESP_LOGI("WIFI_INIT", "--------------------- WIFI DUAL  MODE-----------------------------");
		    // esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler, &server);
            // esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &HTTP_disconnect_handler, &server);
           // wifi_init_sta();  

        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler, &server);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
        wifi_init_ap_sta();
		  	    
                
    } else if( strcmp(WIFI_CREDENTIAL.INIT_WIFI_MODE_STR,"STATION_MODE") == 0  &&  strcmp(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR,"NOT_CONFIGUARED") != 0 && strlen(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR) >= 12 && strlen(WIFI_CREDENTIAL.AP_SSID_STA_MODE) > 2 && strlen(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE) > 2 && strcmp(WIFI_CREDENTIAL.AP_SSID_STA_MODE,"NOT_CONFIGUARED") !=0 && strcmp(WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE,"NOT_CONFIGUARED") !=0){
		     
		     ESP_LOGI("WIFI_INIT", "--------------------- WIFI STATION MODE-----------------------------");
		    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler, &server);
            esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &HTTP_disconnect_handler, &server);
             wifi_init_sta();  

        // esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler, &server);
        // esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
        // wifi_init_ap_sta();
		  	    
		    
		      
     }else{
		      
		   ESP_LOGI("WIFI_INIT", "---------------------WIFI ACCESS MODE MODE------------------------------");
		    esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler,   &server);
            esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
 
		    WIFI_MODE_APSTA_STA_ENABLE = false;
	        wifi_init_ap_sta();
	      
         }
        
      esp_wifi_get_mode(&WIFI_MODE);      
            
}
