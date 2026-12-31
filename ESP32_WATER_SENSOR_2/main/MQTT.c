/*
 * MQTT.c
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
#include "MQTT.h"
#include "SD_CARD.h"

////MQTT////////
#include "mqtt_client.h"
//#include "AUTONICS_PID.h"

#define MQTT_TAG "DCN_MQTT_EVENT"
esp_mqtt_client_handle_t MQTT_CLIENT = NULL;
SemaphoreHandle_t MQTT_PUBLISH_mutex = NULL;



#define     MQTT_BUFFER_SIZE  10 * 1024
#define     BROKER_URL_MAX_LEN 30
#define     MQTT_PORT 1883
#define     MQTT_TLS_PORT 8883
#define     MAX_RECONNECT_ATTEMPTS 5
#define     MQTT_PUBLISH_MAX_RETRY 3

char        BROKER_URL[BROKER_URL_MAX_LEN];
bool        START_MQTT_PUBLISH_mutex  = false;
bool        MQTT_STOP_FLAG = false;
bool        MQTT_INNITIALIZED_FLAG = false;
bool        MQTT_CONNECTED_FLAG    = false;
int16_t     MQTT_MESSAGE_ID = 0;
uint8_t     MQTT_RECONNNECT_RETRY = 0;
char        MQTT_TOPIC_KEY[80];

#define MQTT_CLIENT_RECONNECT_TIME_MS_FLAG 1000
void  MQTT_CLIENT_RECONNECT(uint32_t MQTT_CLIENT_RECONNECT_TIME_MS);
void        INITAILZE_MQTT(mqtt_mode_t mode);
void        MQTT_RESPONSE_SEND(const char* response_data);
void        MQTT_SUBSCRIBE_TOPIC(const char *topic, const char *PRE_TOPIC ,uint8_t QOS);
esp_err_t   MQTT_SUBSCRIBE_EVENT_DATA(const char* TOPIC , char* DATA,int TOPIC_LEN , int DATA_LEN);
int16_t     PUBLISH_MQTT_DATA(const char *topic, const char *data,uint8_t QOS);
void        mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);
void        mqtt_error_handler(esp_mqtt_event_handle_t event);
void        MQTT_STOP_CLEAR();
void        MQTT_STOP_CLEAR_DESTROY();


char mqtt_topic_sv_profile_set_key[40];
char mqtt_topic_start_stop_button_set_key[48];
char mqtt_topic_REPORT_SYNC_key[40];



 void mqtt_error_handler(esp_mqtt_event_handle_t event){
	
	    if (!event->error_handle) {
        ESP_LOGE(MQTT_TAG, "MQTT Error: No error handle available.");
        return;
    }
	  
         ESP_LOGE(MQTT_TAG, " \n \n LAST ERROR MQTT (%s)", strerror(event->error_handle->esp_transport_sock_errno));
      
         esp_mqtt_error_codes_t *err_handle = event->error_handle;
       
         switch (err_handle->error_type){
		   
       case MQTT_ERROR_TYPE_TCP_TRANSPORT:
        
            ESP_LOGW(MQTT_TAG, "MQTT_ERROR_TYPE_TCP_TRANSPORT : Internal error reported from MQTT broker on connection .");
            ESP_LOGE(MQTT_TAG, "MQTT Error: Error reported from TCP Transport Issue /esp-tls  .");
            ESP_LOGE(MQTT_TAG, "TLS Error: 0x%x", err_handle->esp_tls_last_esp_err);
            ESP_LOGE(MQTT_TAG, "TLS Stack Error: 0x%x", err_handle->esp_tls_stack_err);
            ESP_LOGE(MQTT_TAG, "TLS Cert Verify Flags: 0x%x", err_handle->esp_tls_cert_verify_flags);
            ESP_LOGE(MQTT_TAG, "Socket Errno: %d", err_handle->esp_transport_sock_errno);
            break;

        case MQTT_ERROR_TYPE_CONNECTION_REFUSED:
        
            ESP_LOGW(MQTT_TAG, "MQTT_ERROR_TYPE_CONNECTION_REFUSED : Internal error reported from MQTT broker on connection .");
            switch (err_handle->connect_return_code){
				
                case MQTT_CONNECTION_REFUSE_PROTOCOL:
                    ESP_LOGE(MQTT_TAG, "  Reason: Wrong Protocol.");
                    break;
                case MQTT_CONNECTION_REFUSE_ID_REJECTED:
                    ESP_LOGE(MQTT_TAG, " Reason: ID Rejected.");
                    break;
                case MQTT_CONNECTION_REFUSE_SERVER_UNAVAILABLE:
                    ESP_LOGE(MQTT_TAG, " Reason: Server Unavailable.");
                    break;
                case MQTT_CONNECTION_REFUSE_BAD_USERNAME:
                    ESP_LOGE(MQTT_TAG, "-Reason: Incorrect Username.");
                    break;
                case MQTT_CONNECTION_REFUSE_NOT_AUTHORIZED:
                    ESP_LOGE(MQTT_TAG, " Reason: Not Authorized (Invalid Credentials).");
                    break;
                default:
                    ESP_LOGE(MQTT_TAG, " Unknown Connection Refusal Code: %d", err_handle->connect_return_code);
                    break;
            }
            break;
            
            case MQTT_ERROR_TYPE_SUBSCRIBE_FAILED:
            
                ESP_LOGE(MQTT_TAG, "MQTT_ERROR_TYPE_SUBSCRIBE_FAILED");
                
                break;
            default:
                ESP_LOGE(MQTT_TAG, "OTHER ERROR  type: %d", event->error_handle->error_type);
                
                break;
       }

       
   
}


 
 
 
 void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data){
	
	 
    	
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id){
		
		
    case MQTT_EVENT_BEFORE_CONNECT:
     
            ESP_LOGW(MQTT_TAG, "MQTT_EVENT_BEFORE_CONNECT: MQTT TRYING connecting.......");
            MQTT_CONNECTED_FLAG  = false;
            break;		
		
    case MQTT_EVENT_CONNECTED:
          
           ESP_LOGI(MQTT_TAG, "MQTT_EVENT_CONNECTED");
           MQTT_CONNECTED_FLAG =true;
           MQTT_RECONNNECT_RETRY = 0;
        
           ESP_LOGI(MQTT_TAG, "Session Present: %d",       event->session_present);
           ESP_LOGI(MQTT_TAG, "MQTT Protocol Version: %d", event->protocol_ver);
      
       if(event->session_present){
              ESP_LOGI(MQTT_TAG, "The broker remembers previous subscriptions. Subscriptions remain active.");
        }else{	
              ESP_LOGI(MQTT_TAG, "No previous session found. A new session has been started. Subscriptions need to be re-subscribed.");
             } 


           MQTT_SUBSCRIBE_TOPIC( "topic/sbc-alive",NULL,0); // NO MAC ADDRESS 
           MQTT_SUBSCRIBE_TOPIC("sv_profile_set","sbc",1 );
           MQTT_SUBSCRIBE_TOPIC("sv_start_condition_set","sbc",1 );
           MQTT_SUBSCRIBE_TOPIC("report_sync_req","sbc",1 );
           break;
    
    case MQTT_EVENT_DISCONNECTED:
        
         MQTT_CONNECTED_FLAG  = false;
         ESP_LOGE(MQTT_TAG, "MQTT_EVENT_DISCONNECTED..........."); 
       
       
	  if(MQTT_RECONNNECT_RETRY >= MAX_RECONNECT_ATTEMPTS ){
		  
		 ESP_LOGE(MQTT_TAG, "Attempting Reconnection FAILED  MQTT (%d/%d)...", MQTT_RECONNNECT_RETRY + 1, MAX_RECONNECT_ATTEMPTS);
	     MQTT_CONNECTED_FLAG  = false;
		 esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
		 
	 }else if(esp_wifi_sta_get_ap_info(&ap_info)== ESP_OK  && event->client != NULL){
     
             ESP_LOGE(MQTT_TAG, "Attempting Reconnection MQTT (%d/%d)...", MQTT_RECONNNECT_RETRY , MAX_RECONNECT_ATTEMPTS);

              MQTT_RECONNNECT_RETRY++;
              MQTT_CLIENT_RECONNECT(MQTT_CLIENT_RECONNECT_TIME_MS_FLAG);
          
                 
            
     
      }else{
		  
		   ESP_LOGE(MQTT_TAG, "FAIL TO RECONNECT WIFI DISCONNECT OR MQTT CLIENT IS NULL  %d/%d)...", MQTT_RECONNNECT_RETRY + 1, MAX_RECONNECT_ATTEMPTS);
		  
	       }
         
         
           break; 
                                                
    case MQTT_EVENT_PUBLISHED:
      
        if(MQTT_DEBUG){ESP_LOGI(MQTT_TAG, "MQTT_EVENT_PUBLISHED:DATA PUBLISH SUCCESSFULLY, message ID: %d", event->msg_id); }
        
         break;
        
        
    case MQTT_EVENT_DATA:
    if(MQTT_DEBUG){
        ESP_LOGI(MQTT_TAG, "MQTT_EVENT_DATA");
      
        ESP_LOGI(MQTT_TAG, " - QoS: %d, Retain: %d, Dup: %d", event->qos, event->retain, event->dup);
        ESP_LOGI(MQTT_TAG, "Total Data Length: %d", event->total_data_len);
        ESP_LOGI(MQTT_TAG, "Current Data Offset: %d", event->current_data_offset);   
      
      }  
      ESP_LOGI(MQTT_TAG, "Message received on topic: %.*s ",event->topic_len, event->topic);
      
        if (event->dup) {
                ESP_LOGW(MQTT_TAG, "WARNING: This is a duplicate message! Message was resent due to a missing acknowledgment. (QoS 1 or 2 message re-delivered due to lost acknowledgment)");
            } else {
                ESP_LOGI(MQTT_TAG, "First time receiving this message");
            }
            
            if (event->current_data_offset == 0 && event->data_len == event->total_data_len){
				   ESP_LOGI(MQTT_TAG, "Message: %.*s", event->data_len, event->data);
				   MQTT_SUBSCRIBE_EVENT_DATA(event->topic ,event->data,event->topic_len,event->data_len);
  
          }else{
			 ESP_LOGI(MQTT_TAG, "Fragmented message receiving MQTT");
     
              }
  
     
     
        break;
        
        case  MQTT_EVENT_DELETED:
  
         ESP_LOGE(MQTT_TAG, "MQTT_EVENT_DELETED means a message was removed from the MQTT outbox. ERROR OUTBOX SIZE (MAY BE DUE TO  Client stop )");
        if (MQTT_CLIENT != NULL){
            ESP_LOGW(MQTT_TAG,"MQTT outbox size: %d",esp_mqtt_client_get_outbox_size(MQTT_CLIENT));}
         ESP_LOGE(MQTT_TAG, "could not send/ack old message for too long, so deleting it now.");
        //QoS 1 and 2 messages are stored in an internal outbox until they are sent and acknowledged.
        //If a message stays too long in that outbox (no ACK from broker, or we stayed disconnected), it is expired and deleted after CONFIG_MQTT_OUTBOX_EXPIRED_TIMEOUT_MS.

         break;
         
       case MQTT_EVENT_ERROR:
        
         ESP_LOGE(MQTT_TAG, "DCN MQTT_EVENT_ERROR..........");
         mqtt_error_handler(event);
         break;
         
        default:
        ESP_LOGI(MQTT_TAG, "Other event id:%d", event->event_id);
        break;
    }
    
}


// Define MQTT configuration
/*  esp_mqtt_client_config_t mqtt_cfg = {
    .broker.address.uri = NULL,                 // Default: No broker URI set
    .broker.address.port = 0,                   // Default: 0 (use protocol default)
    .broker.verification.certificate = NULL,    // Default: No TLS certificate
    .credentials.client_id = NULL,              // Default: No client ID (ESP-IDF auto-generates one)
    .credentials.username = NULL,               // Default: No username
    .credentials.authentication.password = NULL, // Default: No password
    .credentials.authentication.certificate = NULL, // Default: No client certificate
    .credentials.authentication.key = NULL,    // Default: No client private key
    //.session.protocol_ver = MQTT_PROTOCOL_V_311, // Default: MQTT 3.1.1   // MQTT_PROTOCOL_V_3_1 // MQTT_PROTOCOL_V_3_1_1 // MQTT_PROTOCOL_V_5
    .session.keepalive = 120,                   // Default: 120 seconds
    .session.disable_clean_session = false,     // Default: Clean session enabled
    .session.message_retransmit_timeout = 0,    // Default: 0 (use protocol default)
    .session.last_will.topic = NULL,            // Default: No Last Will topic
    .session.last_will.msg = NULL,              // Default: No Last Will message
    .session.last_will.msg_len = 0,             // Default: No Last Will message length
    .session.last_will.qos = 0,                 // Default: QoS 0
    .session.last_will.retain = false,          // Default: Do not retain Last Will
   
    .network.timeout_ms = 10000,                // Default: 10 seconds timeout
    .network.disable_auto_reconnect = false,    // Default: Auto-reconnect enabled
    .network.reconnect_timeout_ms = 10000,      // Default: 10 seconds reconnect timeout
   // .network.reconnect_timeout_backoff = 0,     // Default: 0 (no backoff)
   // .network.alpn_protos = NULL,                // Default: No ALPN
   // .network.use_global_ca_store = false,       // Default: Do not use global CA store
  
   // .network.reconnect_cb = NULL,               // Default: No custom reconnect callback
   // .network.connect_cb = NULL,                 // Default: No custom connect callback
   // .network.disconnect_cb = NULL,              // Default: No custom disconnect callback
   
    .buffer.size = 1024,                        // Default: 1024 bytes
    .buffer.out_size = 512,                     // Default: 512 bytes output buffer
    .task.priority = 5,                         // Default: Task priority 5
    .task.stack_size = 6144,                    // Default: Stack size 6144 bytes
  //.task.core = 0,                             // Default: Runs on core 0
 // .task.pinned = false,                       // Default: Not pinned to any core
};
*/
void  MQTT_STOP_CLEAR_DESTROY(){
	
        if(MQTT_INNITIALIZED_FLAG && MQTT_CLIENT != NULL && !MQTT_STOP_FLAG){

	        ESP_LOGW(EVENT_GROUP_TAG, "MQTT_STOP_CLEAR_DESTROY");
                   
            err = esp_mqtt_client_stop(MQTT_CLIENT);
           if (err != ESP_OK) {
            ESP_LOGE("MQTT_STOP_CLEAR_DESTROY", "Failed to stop MQTT client, error code: %d", err);
          //  return;
            }
           esp_mqtt_client_unregister_event( MQTT_CLIENT, ESP_EVENT_ANY_ID,mqtt_event_handler);
     
          err = esp_mqtt_client_destroy(MQTT_CLIENT);
        if (err == ESP_OK) {
			  MQTT_CLIENT = NULL; 
        }else{
			
			 ESP_LOGE("MMQTT_STOP_CLEAR_DESTROY", "Failed to destroy MQTT client, error code: %d", err);
		     return;
		    }
                 
                 MQTT_STOP_FLAG =  true;
                 MQTT_CONNECTED_FLAG  = false;
              
              }


}


void  MQTT_STOP_CLEAR(){
	
              if(MQTT_INNITIALIZED_FLAG && MQTT_CLIENT != NULL && !MQTT_STOP_FLAG){

	            ESP_LOGW(EVENT_GROUP_TAG, "FOURCE ESP MQTT STOP ");
                 esp_mqtt_client_stop(MQTT_CLIENT);
                 esp_mqtt_client_unregister_event( MQTT_CLIENT, ESP_EVENT_ANY_ID,mqtt_event_handler);
                 MQTT_STOP_FLAG =  true;
                 MQTT_CONNECTED_FLAG  = false;
              
              }


}
void  MQTT_START_CLEAR(){
	
    if(MQTT_INNITIALIZED_FLAG && MQTT_CLIENT != NULL && MQTT_STOP_FLAG){
             esp_mqtt_client_start(MQTT_CLIENT);
             esp_mqtt_client_register_event(MQTT_CLIENT, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);  
             MQTT_STOP_FLAG = false;
             MQTT_CONNECTED_FLAG  = true;
           
        }
}        

void  MQTT_CLIENT_RECONNECT(uint32_t MQTT_CLIENT_RECONNECT_TIME_MS){
	
	 if(MQTT_CLIENT_RECONNECT_TIME_MS > 0 ){ vTaskDelay(pdMS_TO_TICKS(MQTT_CLIENT_RECONNECT_TIME_MS));  }
	 
              err = esp_mqtt_client_reconnect(MQTT_CLIENT);
             if(err == ESP_OK){
                    ESP_LOGW("MQTT_CLIENT_RECONNECT", " Reconnect MQTT SUCCESS ............");
             }else{
					ESP_LOGE("MQTT_CLIENT_RECONNECT", "Failed to Reconnect MQTT Error: %d", err);
                  }
 }

void  INITAILZE_MQTT(mqtt_mode_t mode){
	
	  if ( MQTT_CLIENT != NULL) {
        ESP_LOGW("MQTT", "MQTT client already initialized. Reinitializing...");
        
      
         err = esp_mqtt_client_stop(MQTT_CLIENT);
        if (err != ESP_OK) {
            ESP_LOGE("MQTT", "Failed to stop MQTT client, error code: %d", err);
            // return;
         }
     
        err = esp_mqtt_client_destroy(MQTT_CLIENT);
        if (err == ESP_OK) {
			  MQTT_CLIENT = NULL; 
        }else{
			
			 ESP_LOGE("MQTT", "Failed to destroy MQTT client, error code: %d", err);
		     return;
		    }
		        
    }
     
        if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG && strlen(SBC_IP) < 12){
			
        ESP_LOGE("INITAILZE_MQTT", "SBC_IP or WIFI_CONNECTED_FLAG  ERROR  : %s[%d]", SBC_IP,strlen(SBC_IP) );
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
        return;
    }
    

    snprintf(BROKER_URL, sizeof(BROKER_URL), "%s%s","mqtt://", SBC_IP);
    ESP_LOGI(MQTT_TAG, "Broker Url is : %s", BROKER_URL);
  
    sprintf( MQTT_TOPIC_KEY,"DCN_%s_CLIENT",NVS_STORAGE.SERIAL_NUMBER_STRING); 
 
    esp_mqtt_client_config_t mqtt_cfg = { 0 };
   
         mqtt_cfg.broker.address.hostname = SBC_IP;
  
		  switch (mode){
			  
		      case MQTT_MODE_SSL:  
		          
            mqtt_cfg.broker.address.port = 8883;
            mqtt_cfg.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
            mqtt_cfg.broker.verification.certificate = (const char *)sbc_cert_start;
            mqtt_cfg.broker.verification.certificate_len = (size_t)(sbc_cert_end - sbc_cert_start);
            mqtt_cfg.broker.verification.skip_cert_common_name_check = false;
            mqtt_cfg.broker.verification.common_name = (const char *)"sensewell.local";
            // client auth if needed
            mqtt_cfg.credentials.authentication.certificate = (const char *) servercert_start;
            mqtt_cfg.credentials.authentication.certificate_len = (size_t)(servercert_end - servercert_start);
            mqtt_cfg.credentials.authentication.key = (const char *) prvtkey_pem_start;
            mqtt_cfg.credentials.authentication.key_len = (size_t)(prvtkey_pem_end - prvtkey_pem_start);
       
          //.broker.verification.psk_hint_key
        //  .broker.verification.use_global_ca_store
        //  .broker.verification.crt_bundle_attach
         // .network.alpn_protos = NULL,                // Default: No ALPN
         // .network.use_global_ca_store = false,       // Default: Do not use global CA store
          
            break;

        case MQTT_MODE_TCP:
        default:
        
          //mqtt_cfg.broker.address.uri = BROKER_URL,
            mqtt_cfg.broker.address.port = 1883;
            mqtt_cfg.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
         // .credentials.username = NULL,            
        //  .credentials.authentication.password = NULL, 
           
            break;
       }
		
        mqtt_cfg.credentials.client_id = MQTT_TOPIC_KEY, 
        mqtt_cfg.credentials.username =  "SBC_MQTT_BROKER",            
        mqtt_cfg.credentials.authentication.password = "KHADAS", 
        mqtt_cfg.network.disable_auto_reconnect = false,
        mqtt_cfg.network.refresh_connection_after_ms = 120000,
        mqtt_cfg.network.reconnect_timeout_ms= 10000,
        mqtt_cfg.network.timeout_ms = 20000, 

        mqtt_cfg.session.protocol_ver = MQTT_PROTOCOL_V_3_1_1,
        mqtt_cfg.session.disable_keepalive = false,
        mqtt_cfg.session.keepalive = 800,
        mqtt_cfg.session.disable_clean_session = false,
        mqtt_cfg.session.message_retransmit_timeout = 120,
 
        mqtt_cfg.buffer.out_size = 9 *1024 ,  // Max size of a single outgoing MQTT message
        mqtt_cfg.buffer.size=      9 * 1024 , // Total buffer for send + receive
        mqtt_cfg.task.priority = tskIDLE_PRIORITY + 4,
        mqtt_cfg.task.stack_size = 5 *1024, 
        mqtt_cfg.outbox.limit =    10 *1024 , //8192, // Total memory the outbox is allowed to use

    // Initialize MQTT client
    MQTT_CLIENT = esp_mqtt_client_init(&mqtt_cfg);
    if (MQTT_CLIENT == NULL){
        ESP_LOGE("MQTT", "MQTT INITALIZED FAILED...........");
        MQTT_INNITIALIZED_FLAG = false;
        return;
    }
    
    esp_err_t err = esp_mqtt_client_register_event(MQTT_CLIENT, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    if(err != ESP_OK){
        ESP_LOGE("MQTT", "Failed to register event handler, error code: %d", err);
        MQTT_INNITIALIZED_FLAG = false;
        if(MQTT_CLIENT != NULL){
        esp_mqtt_client_destroy(MQTT_CLIENT);
        MQTT_CLIENT = NULL;
        }
        return;
    }
    

     snprintf(mqtt_topic_sv_profile_set_key, sizeof(mqtt_topic_sv_profile_set_key),"sbc/sv_profile_set/%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);	
     snprintf(mqtt_topic_start_stop_button_set_key, sizeof(mqtt_topic_start_stop_button_set_key),"sbc/sv_start_condition_set/%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
     snprintf(mqtt_topic_REPORT_SYNC_key, sizeof(mqtt_topic_REPORT_SYNC_key),"sbc/report_sync_req/%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);

    MQTT_INNITIALIZED_FLAG = true;
    MQTT_STOP_FLAG = false;
    err = esp_mqtt_client_start(MQTT_CLIENT);
    if (err != ESP_OK) {
		MQTT_INNITIALIZED_FLAG = false;
        ESP_LOGE("MQTT", "Failed to start MQTT client, error code: %d", err);
        if (MQTT_CLIENT != NULL){
        esp_mqtt_client_destroy(MQTT_CLIENT);
        MQTT_CLIENT = NULL;
        }
        return;
    }
    
    MQTT_PUBLISH_mutex = xSemaphoreCreateMutex();
    if(MQTT_PUBLISH_mutex != NULL){
		   START_MQTT_PUBLISH_mutex = true;
      }else{ESP_LOGE("MQTT", "MQTT_PUBLISH_mutex Mutex creation failed");}
    
       ESP_LOGI("MQTT", "MQTT INITALIZED SUCESSFULL");
    
}

esp_err_t MQTT_SUBSCRIBE_EVENT_DATA(const char* TOPIC , char* DATA,int TOPIC_LEN , int DATA_LEN){
	
	
	
	              if(strncmp(TOPIC, "topic/sbc-alive", TOPIC_LEN) == 0){
	         
					ESP_LOGE("MQTT", "===================Re-send mDNS DCN information REQUEST BY SBC================");
                
                   if (strncmp(DATA,"hello", TOPIC_LEN) == 0){ // Fix payload comparison
                    ESP_LOGW("MQTT", "SBC SAY HELLO TO DCN: SEND DCN INFORMATION TO SBC FOR RECONFIGUATION ");
                    }
                    esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY);
              
                
                }else if(strncmp(TOPIC,mqtt_topic_sv_profile_set_key, TOPIC_LEN) == 0){
					
				
				 //BATCH_CONFIGURATION_MQTT_handler(DATA,DATA_LEN);
				 
			    }else if(strncmp(TOPIC,mqtt_topic_start_stop_button_set_key,TOPIC_LEN) == 0){
			
				// PID_DATA_TEMPLATE_RUN_STOP_MQTT_handler(DATA,DATA_LEN);
				 
			    }else if(strncmp(TOPIC,mqtt_topic_REPORT_SYNC_key,TOPIC_LEN) == 0){
			   
			     MQTT_REPORT_SYNC_REQUEST_HANDLER(DATA ,DATA_LEN);
			   
			    }else{  
			     ESP_LOGE("MQTT", "MQTT EVENT MICHMATCH TOPIC[%d] : %s DATA:[%d]= %s" ,TOPIC_LEN,TOPIC,DATA_LEN ,DATA  ); 
			     return ESP_FAIL; 
			     }
			    
			    return ESP_OK;
	
}


void MQTT_SUBSCRIBE_TOPIC(const char *topic, const char *PRE_TOPIC ,uint8_t QOS){
	
	
    if (MQTT_CLIENT == NULL){
        ESP_LOGE("MQTT_SUBSCRIBE_TOPIC", "MQTT client is NULL! Cannot subscribe.");
        return;
    }

    if (topic == NULL){
        ESP_LOGE("MQTT_SUBSCRIBE_TOPIC", "INVALID OR NULL TOPIC ");
        return;
    }
   

    if(PRE_TOPIC != NULL){
    snprintf(MQTT_TOPIC_KEY, sizeof(MQTT_TOPIC_KEY),"%s/%s/%s",PRE_TOPIC,topic ,NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    }else{
    snprintf(MQTT_TOPIC_KEY, sizeof(MQTT_TOPIC_KEY),"%s",topic);
	     }
      
      
      MQTT_MESSAGE_ID = 0;
      MQTT_MESSAGE_ID = esp_mqtt_client_subscribe_single(MQTT_CLIENT, MQTT_TOPIC_KEY, QOS);
  //  MQTT_MESSAGE_ID = esp_mqtt_client_subscribe(client, topic, qos);
     if(MQTT_MESSAGE_ID > 0){
	      ESP_LOGI("MQTT_SUBSCRIBE_TOPIC", "SUBCRIBE TOPIC : %s:[QOS:%d], MSG_ID =%d", MQTT_TOPIC_KEY,QOS, MQTT_MESSAGE_ID);
     }else if(MQTT_MESSAGE_ID == -1){
          ESP_LOGI("MQTT_SUBSCRIBE_TOPIC", "SUBCRIBE TOPIC FAILED|| MQTT_SKIP_PUBLISH_IF_DISCONNECTED  ");
     }else if(MQTT_MESSAGE_ID == -2){
           ESP_LOGI("MQTT_SUBSCRIBE_TOPIC", "SUBCRIBE TOPIC FAILED  full outbox");
     }else {
          ESP_LOGE("MQTT_SUBSCRIBE_TOPIC", "UNKNOWN MQTT_MESSAGE_ID for SUBCRIBE TOPIC : %s[%d], MSG_ID =%d", MQTT_TOPIC_KEY,QOS, MQTT_MESSAGE_ID); 
        }
   
  
}

#define MQTT_PUBLISH_MUTEX_TIMEOUT_MS   50
#define MQTT_PUBLISH_BACKOFF_MS         200
bool MQTT_FORCE_PUBLISH = false;

void MQTT_RESPONSE_SEND(const char* response_data){
	
	uint8_t retry_count =0;
	uint8_t QOS =0;
	retry:
	
	 if(MQTT_CONNECTED_FLAG ){
		 
		// MQTT_REPORT_TASK_FLAG = false;
	    
        sprintf( MQTT_TOPIC_KEY,"dcn-response/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);            
        MQTT_MESSAGE_ID = PUBLISH_MQTT_DATA( MQTT_TOPIC_KEY,response_data,QOS);
        vTaskDelay(15 / portTICK_PERIOD_MS);
       if(MQTT_MESSAGE_ID == 254){								
	
		ESP_LOGI("MQTT_RESPONSE_SEND", "MQTT_RESPONSE_SEND TOPIC:%s DATA : %s \n", MQTT_TOPIC_KEY,response_data);
        }else{
		 
		ESP_LOGE("MQTT_RESPONSE_SEND", " MQTT RE-ATTEMPED : [%d/3] FAILED TOPIC: %s DATA : %s \n", retry_count + 1 ,MQTT_TOPIC_KEY,response_data);
		if (retry_count == 1) { MQTT_FORCE_PUBLISH = true; ESP_LOGW("MQTT_RESPONSE_SEND", "FORCED PUBLISH "); }
	    vTaskDelay(15 / portTICK_PERIOD_MS);
		retry_count++;

		if(retry_count >= 3){ 
			ESP_LOGW("MQTT_RESPONSE_SEND", "FORCED PUBLISH RESPOND DIRECTLY ");
		    esp_mqtt_client_enqueue(MQTT_CLIENT, MQTT_TOPIC_KEY, response_data,0, QOS, 0, false);
		 }else{ goto retry;}
			
        }
       
       }else{ 	ESP_LOGE("MQTT_RESPONSE_SEND", "MQTT_CONNECTED_FLAG NOT CONNECTED \n");
       if(retry_count < 3){  vTaskDelay(pdMS_TO_TICKS(MQTT_PUBLISH_BACKOFF_MS));   goto retry; } 
       }
       
       //MQTT_REPORT_TASK_FLAG = true;
}

int16_t PUBLISH_MQTT_DATA(const char *topic, const char *data,uint8_t QOS){
	
	
	bool GOT_MUTEX = false;
/*
	 if(START_MQTT_PUBLISH_mutex &&){
	  if (xSemaphoreTake(MQTT_PUBLISH_mutex, pdMS_TO_TICKS(50)) != pdTRUE ||  ){
          ESP_LOGE("DCN_MQTT_PUBLISED", "CHOULD GIVE MUTEX ERROR ");
          
          return 0;
    }else{
        GOT_MUTEX = true;  // Remember you have the mutex now
    }
  }*/
  
  if (START_MQTT_PUBLISH_mutex && !MQTT_FORCE_PUBLISH){
	  
        if (xSemaphoreTake(MQTT_PUBLISH_mutex, pdMS_TO_TICKS(MQTT_PUBLISH_MUTEX_TIMEOUT_MS)) != pdTRUE) {
            ESP_LOGE("DCN_MQTT_PUBLISED", "CHOULD GIVE MUTEX ERROR ");
            return -1; // failed to acquire
       }else { GOT_MUTEX = true; }
    
    
    } else if (START_MQTT_PUBLISH_mutex && MQTT_FORCE_PUBLISH){
        // We intentionally skip the mutex when forced.
         MQTT_FORCE_PUBLISH = false;
        ESP_LOGW("DCN_MQTT_PUBLISED", "FORCED PUBLISH - skipping mutex (MQTT_FORCE_PUBLISH=true)");
        
    }

    if (MQTT_INNITIALIZED_FLAG != true || MQTT_CLIENT == NULL){
		
        ESP_LOGE("MQTT_PUBLISED", "MQTT client is NULL! Cannot publish data or MQTT NOT INNITIALIZED_FLAG ");
         if(START_MQTT_PUBLISH_mutex && GOT_MUTEX) {xSemaphoreGive(MQTT_PUBLISH_mutex);}
          return -1;  // Return 0 to indicate failure
     }
    
   if ( topic == NULL || data == NULL  || strlen(data) > MQTT_BUFFER_SIZE){
	   
       ESP_LOGE("MQTT_PUBLISED", "Invalid topic or data provided for publishing mqtt Message size exceeds buffer: %d bytes ",strlen(data));
        if(START_MQTT_PUBLISH_mutex && GOT_MUTEX) {xSemaphoreGive(MQTT_PUBLISH_mutex);}
       return -1;
   }
       uint8_t retry_count = 0;
      
    
	   
	   if(SYSTEM_DEBUG){	   
	   // ESP_LOGI("MQTT_PUBLISED", "BEFORE PUBLISH OUTBOX SIZE :%d ", esp_mqtt_client_get_outbox_size(MQTT_CLIENT));
        }
        
      if (++retry_count > MQTT_PUBLISH_MAX_RETRY) {
           ESP_LOGE("MQTT_PUBLISED", "Retry limit reached. MQTT publish failed.");
           if(START_MQTT_PUBLISH_mutex && GOT_MUTEX) {xSemaphoreGive(MQTT_PUBLISH_mutex);}
          return -1;
          }
          
         RE_PUBLISH_MESSSAGE:
   
     if(!MQTT_CONNECTED_FLAG){
		   ESP_LOGE("MQTT_PUBLISED", "MQTT NOT CONNECTED WAITING .......RE-ATTEMPT  ");
		   vTaskDelay(pdMS_TO_TICKS(MQTT_PUBLISH_BACKOFF_MS));
           goto RE_PUBLISH_MESSSAGE;
		}  

int outbox = esp_mqtt_client_get_outbox_size(MQTT_CLIENT);
if (outbox > 7000){
    ESP_LOGW("MQTT_PUBLISED","Outbox busy (%d), dropping telemetry",outbox);
     if(START_MQTT_PUBLISH_mutex && GOT_MUTEX) {xSemaphoreGive(MQTT_PUBLISH_mutex);}
       return -1;
    //  goto RE_PUBLISH_MESSSAGE;
}


     // MQTT_MESSAGE_ID =  esp_mqtt_client_enqueue(client, topic, data,0, QOS, 0, false);
      MQTT_MESSAGE_ID = esp_mqtt_client_publish(MQTT_CLIENT, topic, data, 0, 1, 0);
   
       if(QOS !=0 && MQTT_MESSAGE_ID == 0){
			 ESP_LOGE("MQTT_PUBLISED", "MQTT MESSAGE NOT RECIEVE || QOS is %d || MQTT_MESSAGE_ID=%d",QOS, MQTT_MESSAGE_ID );
       
         }else if(MQTT_MESSAGE_ID == -1){
			 ESP_LOGE("MQTT_PUBLISED", "PUBLISH MQTT failed || MQTT_SKIP_PUBLISH_IF_DISCONNECTED");
         return MQTT_MESSAGE_ID;
         }else if(MQTT_MESSAGE_ID == -2){
			 
             ESP_LOGE("MQTT_PUBLISED", "DCN ERROR MQTT OUTBOX FULL SKIP PUBLISH : %d",esp_mqtt_client_get_outbox_size(MQTT_CLIENT));
           //MQTT_CONNECTED_FLAG = false;
           // esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,CONNECT_MQTT,NULL,0,portMAX_DELAY);
             //err = esp_mqtt_client_stop(MQTT_CLIENT);
            // if(err == ESP_OK){
		      	//vTaskDelay(100 / portTICK_PERIOD_MS);
              //  esp_mqtt_client_start(MQTT_CLIENT);
            //    MQTT_CONNECTED_FLAG = true;
           //  }

		   if( QOS >0){ ESP_LOGW("MQTT_PUBLISED","RE_PUBLISH_MESSSAGE ");  
		   vTaskDelay(pdMS_TO_TICKS(MQTT_PUBLISH_BACKOFF_MS)); 
		   goto RE_PUBLISH_MESSSAGE; }
           
          }else{
			  
			  
			if(MQTT_DEBUG){    
		    ESP_LOGI("MQTT_PUBLISED","TOPIC :%s || MQTT_MESSAGE_ID=%d ", topic, MQTT_MESSAGE_ID);
		    //ESP_LOGI("MQTT_PUBLISED", "%s", data); 
		    }
		    
	      
            }
        
        
     
    if(MQTT_DEBUG){ ESP_LOGI("MQTT_PUBLISED", "AFTER PUBLISH OUTBOX SIZE : %d ", esp_mqtt_client_get_outbox_size(MQTT_CLIENT)); }
     
    
    
    if(START_MQTT_PUBLISH_mutex && GOT_MUTEX) {xSemaphoreGive(MQTT_PUBLISH_mutex);}
    return 254;
    
}
