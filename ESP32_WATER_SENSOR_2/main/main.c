#include "esp_wifi.h"

#include <inttypes.h>
#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include "CUSTUM_EVENT.h"
#include "esp_event.h"

esp_event_loop_handle_t main_event_handle = NULL;
ESP_EVENT_DEFINE_BASE(MAIN_EVENT_BASE);   // DEFINEED 

///ESP32
#include <esp_err.h>
esp_err_t err;
#include <esp_log.h>
#include "esp_system.h"
#include <sys/param.h>   


#include "esp_task_wdt.h"
#define  WDT_RESET_TIME_SEC 15
time_t WDT_LAST_TIME_STAMP = 0;

///freertos
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "TCA9555_GPIO_EXT.h"

// #include "PUMP_CONTROL.h"
// #include "PUMP_BOARD.h"
// #include "PUMP_METER.h"

#include "PUMP_CONTROL.h"
#include "PUMP_BOARD.h"
#include "PUMP_ULTRASONIC.h"
#include "PUMP_METER.h"
//#include "freertos/queue.h"
//#include "freertos/idf_additions.h" 

bool HEAP_DEBUG        = 1;
bool REPORT_DEBUG      = 1;
bool UART_DEBUG        = 1;
bool PRINT_DEBUG       = 0;
bool SYSTEM_DEBUG      = 0;
bool MQTT_DEBUG        = 0;
bool PROFILE_DEBUG     = 0;
bool SOFT_ALARM_DEBUG  = 0;
bool MDNS_DEBUG        = 0;
bool HTTP_SERVER_DEBUG = 1;
bool WDT_DEBUG         = 1;
bool DATE_TIME_DEBUG =   0;

bool user_authentication_enabled_flag = true;


 bool     TEMP_RESULT_FLAG[10] = {0};
 float    TEMP_FLOAT = 0.0;
 char  *  TEMP_CHAR_STR = NULL;
 char     TEMP_CHAR_20_STR[20]= {0};
  char     TEMP_CHAR_50_STR[50]= {0};
 uint8_t  TEMP_UINT8 = 0;
 uint16_t TEMP_UINT16 = 0;
 uint32_t TEMP_UINT32 = 0;
 
 
time_t  display_time =   0;
time_t  elapsed_time =   0;
char    elapsed_time_hms [10]  = {0};
char    duration_time_hms[10] =  {0};

//RTC
#include "RTC_CONFIGURATION.h"
#include "esp_timer.h"
#include <time.h>
///SD CARD 
#include "SD_CARD.h"

///MQTTT
#include <MQTT.h>

///////////////////SERVER
#include "cJSON.h"
#include <esp_https_server.h>
#include <esp_http_server.h>
#include "esp_http_client.h"

#include <HTTP_SERVER.h>

// HEAP DEBUG
#include "HEAP_DEBUG.h"
#include "esp_heap_caps.h"

///WIFI////////
#include <WIFI_CONFIGURATION.h>
/////UART
#include <UART_CONFIGURATION.h>
//I2C
#include "I2C_CONFIGURATION.h"
//MDNS
#include "MDNS_CONFIGURATION.h"
///NVS
#include <CUSTUM_NVS_CONFIGURATION.h>
#include <nvs_flash.h>
#include <nvs.h>
//GPIO
#include <GPIO_CONFIGURATION.h>
#include "GLOBAL_VARIABLE.h"
#include "DCN_CONFIGURATION.h"

//#include "TCA9555_GPIO_EXT.h"
//#include "OTHERS_CHANNEL_MODBUS.h"


#include "USERS_CONFIGURATION.h"
#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "JWT_AUTH.h"


 mem_val_struct mem_val = {0};
 char   RESPOND_STATUS_CONTENT[50] = {0};
char  *RESPOND_STATUS_STATUS_CONTENT = NULL;
 
 //#define MAX_SLAVE_DEVICE_ALLOWED  20
 //SLAVE_DEVICE_STRUCT *SLAVE_DEVICE = NULL;
//uint8_t    SLAVE_DEVICE_COUNT =      0;
//uint32_t   SLAVE_DEVICE_SCAN_COUNT = 0;

 bool       SETTING_TRANSMISSION_STATUS_FLAG = true;
 bool       MQTT_REPORT_TASK_FLAG =  true;

 
 #define START_LIVE_DATA_MUTEX 1
 SemaphoreHandle_t live_data_mutex = NULL;
 uint16_t LIVE_DATA_CONTENT_prev_alloc_size = 0;
 char*    LIVE_DATA_CONTENT = NULL;
 size_t   LIVE_TEMP_DATA_LEN = 0;
 char *   LIVE_TEMP_DATA = NULL;

TaskHandle_t WATCHDOG_TASK_HANDLE = NULL;
TaskHandle_t MODBUS_TASK_HANDLE =  NULL;



// 2  > Select Sample from Dropdown:
// 1 = ELECTROCHEMISTRY 2 = PHOTOMETER
// GET /SAMPLE_MANAGER_CONFIGURATION?ID=<sampleId>&MODULE= 1/2  OR ELECTROCHEMISTRY/PHOTOMETER

// RESPONSE //
// {
// "STATUS_CODE": 200,400,500,405 
// "MESSAGE": "INVALID" ,"SUCCESS", "ALREADY PROCESS" //( PAST TEST DONE)
// }


 esp_err_t LIVE_DATA_CONVERT_JSON(){
	 
    bool GOT_MUTEX = false;
	 if(START_LIVE_DATA_MUTEX){
      if(!live_data_mutex) return ESP_ERR_INVALID_STATE;
	  if (xSemaphoreTake(live_data_mutex, pdMS_TO_TICKS(100)) != pdTRUE){
          ESP_LOGW("LIVE_DATA", "Could not take mutex, function skipped");
          return ESP_ERR_TIMEOUT;
    }else{
        GOT_MUTEX = true;  // Remember you have the mutex now
    }
    
    }
	 
    cJSON *root = cJSON_CreateObject();
    if(!root){
     ESP_LOGE("HTTP_LIVE_DATA", "json root error");
      if(START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
      return ESP_FAIL;
    }
    
    cJSON_AddStringToObject(root, "DCN_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(root, "DCN_SERIAL_NO", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(root, "DCN_MAC", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(root, "DCN_UPTIME", DEVICE_LOGGER.DCN_UPTIME_STR);
    cJSON_AddStringToObject(root, "ZONE_NAME",  DEVICE_LOGGER.DCN_ZONE_NAME);
    cJSON_AddStringToObject(root, "SYSTEM_STATUS", DEVICE_LOGGER.DCN_SYSTEM_STATUS);
    cJSON_AddStringToObject(root, "DCN_TIME",DATE_TIME_STR);

    cJSON_AddStringToObject(root, "WIFI_CONNECTED_RSSI_EVA_STR",WIFI_CREDENTIAL.RSSI_EVA_STR);
    snprintf(TEMP_CHAR_20_STR,sizeof(TEMP_CHAR_20_STR),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(root, "WIFI_STRENGTH", TEMP_CHAR_20_STR);
    
    

  if (!root){
     ESP_LOGE("LIVE_DATA", "json root error");
      if(START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
    return ESP_FAIL;
    }
    
         if(LIVE_TEMP_DATA){
          free(LIVE_TEMP_DATA);
          LIVE_TEMP_DATA = NULL;
         }

     LIVE_TEMP_DATA = cJSON_PrintUnformatted(root);
     if (root){ cJSON_Delete(root); } 
     if(LIVE_TEMP_DATA == NULL){
        ESP_LOGE("LIVE_DATA", "FAILED TEMP_DATA");
        if(START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
        return ESP_FAIL;
    }
    
    LIVE_TEMP_DATA_LEN =0;
    LIVE_TEMP_DATA_LEN = strlen(LIVE_TEMP_DATA);
   
   if(SYSTEM_DEBUG){ ESP_LOGI("LIVE_DATA","LIVE_TEMP_DATA_LEN  : %d",LIVE_TEMP_DATA_LEN);}
    if (LIVE_DATA_CONTENT == NULL || LIVE_DATA_CONTENT_prev_alloc_size < LIVE_TEMP_DATA_LEN + 2){
      
        if (LIVE_DATA_CONTENT != NULL){
            free(LIVE_DATA_CONTENT);
            LIVE_DATA_CONTENT = NULL;
        }
      
        ESP_LOGW("LIVE_DATA","LIVE_DATA_BUFFER RE-ALLOCATED");
        LIVE_DATA_CONTENT = (char *)malloc(LIVE_TEMP_DATA_LEN + 100);
        if(LIVE_DATA_CONTENT){
         LIVE_DATA_CONTENT_prev_alloc_size = LIVE_TEMP_DATA_LEN + 100;
        }else{
         LIVE_DATA_CONTENT_prev_alloc_size = 0; 
         ESP_LOGE("LIVE_DATA", "Memory allocation failed");
         }
        
     
    }
      
   
    if(LIVE_DATA_CONTENT &&  LIVE_TEMP_DATA  && LIVE_DATA_CONTENT_prev_alloc_size > LIVE_TEMP_DATA_LEN + 2 ){
		  
		memset(LIVE_DATA_CONTENT, 0, LIVE_DATA_CONTENT_prev_alloc_size);
        strncpy(LIVE_DATA_CONTENT,LIVE_TEMP_DATA,LIVE_TEMP_DATA_LEN + 1);
        LIVE_DATA_CONTENT[LIVE_TEMP_DATA_LEN] = '\n';
        LIVE_DATA_CONTENT[LIVE_TEMP_DATA_LEN + 1] = '\0';

        if(LIVE_TEMP_DATA){
          free(LIVE_TEMP_DATA);
          LIVE_TEMP_DATA = NULL;
        }
         

     }else{

       ESP_LOGE("HTTP_LIVE_DATA", "ERROR Memory allocation failed OR LIVE_DATA_CONTENT");
       if(LIVE_TEMP_DATA != NULL){
          free(LIVE_TEMP_DATA);
          LIVE_TEMP_DATA = NULL;
        }
        
        if (START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
         return ESP_FAIL;

	 }
        if (START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
         return ESP_OK;
   }
  
/* Own a stable copy of shared live JSON; never hold mutex during network send. */
char *LIVE_DATA_Copy(void){

    if(!live_data_mutex||xSemaphoreTake(live_data_mutex,pdMS_TO_TICKS(100))!=pdTRUE)return NULL;
    char *copy=LIVE_DATA_CONTENT?strdup(LIVE_DATA_CONTENT):NULL;
    xSemaphoreGive(live_data_mutex);return copy;
}


 esp_err_t LIVE_DATA_GET_HANDLER(httpd_req_t *req){

  REQUEST_HEADER(req);

//    AUTH_CONTEXT_t auth_ctx ;
//     if(user_authentication_enabled_flag == true){
//         err =  JWT_AUTHORIZE_REQUEST(req, USER_ROLE_NONE, &auth_ctx);
//         if (err != ESP_OK) {
//             ESP_LOGW("LIVE_DATA_GET_HANDLER", "JWT_AUTHORIZE_REQUEST ERROR: %s %s", req->uri, esp_err_to_name(err));
//             send_unauthorized(req, err, true);
//             return ESP_FAIL;
//         }
//     }else{  ESP_LOGW("LIVE_DATA_GET_HANDLER", "User authentication is disabled. Allowing access to all users."); }


  if(req->method == HTTP_GET && httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) == HTTPD_WS_CLIENT_HTTP ){
		  
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    
    httpd_resp_set_hdr(req, "Connection", "keep-alive"); 
    
    ESP_LOGI("LIVE_DATA_GET_HANDLER", "ACTIVE CLIENT(FD=%d) -> HTTP CONNECTION", httpd_req_to_sockfd(req));
    

    err = LIVE_DATA_CONVERT_JSON();
    
    char *copy=err==ESP_OK?LIVE_DATA_Copy():NULL;
    if(copy){
    httpd_resp_set_type(req,"application/json");
    httpd_resp_send(req,copy,HTTPD_RESP_USE_STRLEN);free(copy);
    }else{
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "LIVE_DATA_FAIL");
         }
      
 }else if(httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) == HTTPD_WS_CLIENT_WEBSOCKET){
		 
        ESP_LOGI("LIVE_DATA_GET_HANDLER", "WEBSOCKET ACTIVE CLIENT(FD=%d) -> WEBSOCKET CONNECTION", httpd_req_to_sockfd(req));
        WEBSOCKET_TASK(req);
        
 }else if(httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) == HTTPD_WS_CLIENT_INVALID){  
  
    ESP_LOGE("LIVE_DATA_GET_HANDLER", "HTTPD_WS_CLIENT_INVALID  (fd=%d)  AND REQ INFO :  %d", httpd_req_to_sockfd(req) ,httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) );

 }else{
	 
	     //ESP_LOGI("LIVE_DATA_GET_HANDLER : %d",  req->method);
	    ESP_LOGE("LIVE_DATA_GET_HANDLER", "UNKNOW SOCKET (fd=%d)  AND REQ INFO :  %d", httpd_req_to_sockfd(req) ,httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) ); 
	    // WEBSOCKET_TASK(req);
	    // httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "REQUEST_ERROR");
      } 
      
   return ESP_OK;


}

esp_err_t CLEAR_CONFIGURATION_HANDLER(httpd_req_t *req){


    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

    ESP_LOGI("CLEAR_CONFIGURATION_HANDLER","CLEAR CONFIGURATION REQUEST RECEIVED");

    /*
     * URL example:
     *
     * /CLEAR_CONFIGURATION?state=SAMPLE /REPORT_CONFIGURATION /USER /ELECTROCHEMISTRY /PHOTOMETER / REPORT_META_DATA /REPORT_CONFIGURATION
     */

    
    AUTH_CONTEXT_t auth_ctx ;
    {
        err =  JWT_AUTHORIZE_REQUEST(req, USER_ROLE_MASTER_ADMIN, &auth_ctx);
        if (err != ESP_OK) {
            ESP_LOGW("CLEAR_CONFIGURATION_HANDLER", "JWT_AUTHORIZE_REQUEST ERROR: %s %s", req->uri, esp_err_to_name(err));
            send_unauthorized(req, err, true);
            return ESP_FAIL;
        }
    }


    char state[32] = {0};
    int ret = httpd_req_get_url_query_str( req,state,sizeof(state));
    if (ret != ESP_OK){
        ESP_LOGE("CLEAR_CONFIGURATION_HANDLER","URL query string not found");
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"STATE NOT PROVIDED"
        );

        return ESP_FAIL;
    }

    /*
     * Extract "state" value.
     */

    char state_value[32] = {0};
    ret = httpd_query_key_value(state,"state",state_value,sizeof(state_value));

    if (ret != ESP_OK){
        ESP_LOGE("CLEAR_CONFIGURATION_HANDLER","STATE KEY NOT FOUND");
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"STATE KEY NOT FOUND");
        return ESP_FAIL;
    }

    ESP_LOGI("CLEAR_CONFIGURATION_HANDLER","STATE = %s",state_value);

     if (strcmp(state_value, "DCN_CONFIGURATION") == 0){
         
        ESP_LOGW("CLEAR_CONFIGURATION_HANDLER","DCN_CONFIGURATION NVS");
        CLEAR_DEVICE_LOGGGER_CONFIGURATION_NVS_NVS();
        PUMP_ACTIVITY_LOG("CONFIG_CLEAR_REQUEST",auth_ctx.USER_ID,"DCN configuration clear requested");
        httpd_resp_send(req,"DCN_CONFIGURATION NVS CLEARED",HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
    }else if (strcmp(state_value, "USER") == 0){
        ESP_LOGW("CLEAR_CONFIGURATION_HANDLER","CLEARING USER NVS");
        CLEAR_ALL_USER_CONFIG_NVS();
        PUMP_ACTIVITY_LOG("CONFIG_CLEAR_REQUEST",auth_ctx.USER_ID,"User configuration clear requested");
        httpd_resp_send(req,"USER NVS CLEARED",HTTPD_RESP_USE_STRLEN);
        return ESP_OK;
   

  }else{
        ESP_LOGE("CLEAR_CONFIGURATION_HANDLER","INVALID STATE = %s",state_value);
        httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"INVALID STATE");
        return ESP_ERR_INVALID_ARG;
    }

}




static esp_err_t DEBUG_CONFIGURATION_HTTP_HANDLER(httpd_req_t *req){
    static const char *TAG = "DEBUG_CONFIGURATION_HTTP_HANDLER";
    AUTH_CONTEXT_t ctx;
    if(JWT_AUTHORIZE_PERMISSION(req,PERM_SYSTEM_CONFIGURATION,&ctx)!=ESP_OK)return ESP_OK;

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET,POST,OPTIONS");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

    if (req->method == HTTP_POST)
    {
        char *content = NULL;

        if (FETCH_HTTP_POST_CONTENT(req, &content) != ESP_OK || content == NULL)
        {
            ESP_LOGE(TAG, "Failed to receive POST content");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID_REQUEST");
            return ESP_FAIL;
        }

        cJSON *root = cJSON_Parse(content);
        free(content);

        if (root == NULL)
        {
            ESP_LOGE(TAG, "Invalid JSON received");
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID_JSON");
            return ESP_FAIL;
        }

        struct
        {
            const char *key;
            bool *value;
        } debug_config[] =
        {
            {"HEAP_DEBUG",        &HEAP_DEBUG},
            {"REPORT_DEBUG",      &REPORT_DEBUG},
            {"UART_DEBUG",        &UART_DEBUG},
            {"PRINT_DEBUG",       &PRINT_DEBUG},
            {"SYSTEM_DEBUG",      &SYSTEM_DEBUG},
            {"MQTT_DEBUG",        &MQTT_DEBUG},
            {"PROFILE_DEBUG",     &PROFILE_DEBUG},
            {"SOFT_ALARM_DEBUG",  &SOFT_ALARM_DEBUG},
            {"MDNS_DEBUG",        &MDNS_DEBUG},
            {"HTTP_SERVER_DEBUG", &HTTP_SERVER_DEBUG},
            {"WDT_DEBUG",         &WDT_DEBUG},
            {"DATE_TIME_DEBUG",   &DATE_TIME_DEBUG}
        };

        const size_t config_count = sizeof(debug_config) / sizeof(debug_config[0]);

        for (size_t i = 0; i < config_count; i++)
        {
            cJSON *item = cJSON_GetObjectItemCaseSensitive(root, debug_config[i].key);

            if (item != NULL)
            {
                if (!cJSON_IsBool(item))
                {
                    ESP_LOGW(TAG, "Invalid value for %s", debug_config[i].key);
                    cJSON_Delete(root);
                    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID_DEBUG_VALUE");
                    return ESP_FAIL;
                }

                *(debug_config[i].value) = cJSON_IsTrue(item);

                ESP_LOGI(TAG, "%s = %s",
                         debug_config[i].key,
                         *(debug_config[i].value) ? "TRUE" : "FALSE");
            }
        }

        cJSON_Delete(root);
        PUMP_ACTIVITY_LOG("CONFIG_CHANGE",ctx.USER_ID,"Debug configuration updated");

        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req,
            "{\"STATUS_CODE\":200,\"STATUS\":\"SUCCESS\",\"MESSAGE\":\"DEBUG_CONFIGURATION_UPDATED\"}",
            HTTPD_RESP_USE_STRLEN);

        return ESP_OK;
    }

    httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD_NOT_ALLOWED");
    return ESP_FAIL;
}


void API_http_server_task(){

DCN_SYSTEM_HTTPD_REGISTER_URI_HANDLERS(server);
SYSTEM_DATE_TIME_URI_REGISTER(server);
SD_CARD_HTTPD_REGISTER_URI(server);
WIFI_HTTPD_REGISTER_URI(server);
INIT_USER_MANAGER_URI();
esp_err_t pump_uri=PUMP_HTTP_Register(server);
if(pump_uri!=ESP_OK) ESP_LOGE("PUMP_HTTP","Pump routes failed: %s",esp_err_to_name(pump_uri));
pump_uri=PUMP_METER_Register(server);
if(pump_uri!=ESP_OK) ESP_LOGE("PUMP_HTTP","Meter routes failed: %s",esp_err_to_name(pump_uri));


static const httpd_uri_t cors_4CONFIG_DATA = {

         .uri       = "/LIVE_DATA",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
};httpd_register_uri_handler(server,&cors_4CONFIG_DATA);


   static const httpd_uri_t live_DATA  = {
         .uri       = "/LIVE_DATA",
         .method    = HTTP_GET,
         .handler   =LIVE_DATA_GET_HANDLER,
         .user_ctx  = NULL,
         .is_websocket = true,
         .handle_ws_control_frames = true

};httpd_register_uri_handler(server, &live_DATA);

    static const httpd_uri_t cors_debug_configuration = {
        .uri      = "/DEBUG_CONFIGURATION",
        .method   = HTTP_OPTIONS,
        .handler  = cors_handle,
        .user_ctx = NULL
    };httpd_register_uri_handler(server, &cors_debug_configuration);

    static const httpd_uri_t post_debug_configuration = {
        .uri      = "/DEBUG_CONFIGURATION",
        .method   = HTTP_POST,
        .handler  = DEBUG_CONFIGURATION_HTTP_HANDLER,
        .user_ctx = NULL
    };httpd_register_uri_handler(server, &post_debug_configuration);
    

   
}
bool SET_LED_OUTPUT_BLUTOOTH(bool LEVEL);
bool SET_LED_OUTPUT_WIFI_AP(bool LEVEL);
bool SET_LED_OUTPUT_WIFI_STA(bool LEVEL);
bool SET_LED_OUTPUT_BOOT( bool LEVEL);
bool SET_LED_OUTPUT_RS232(bool LEVEL);


typedef enum {
   TCA9555,ESP32_GPIO , NONE
} LED_OUTPUT_TYPE_ENUM;

#define LED_OUTPUT_TYPE TCA9555 

bool SET_LED_OUTPUT_WIFI_AP(bool LEVEL){
    
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=TCA9555_WITE_OUTPUT(C12,LEVEL);
    if(r==ESP_OK)PUMP_SYSTEM_LEDUpdate(C12,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        PUMP_ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"WIFI_AP_LED ON":"WIFI_AP_LED OFF");
    }
    return r==ESP_OK;
}

bool SET_LED_OUTPUT_WIFI_STA(bool LEVEL) {
    
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=TCA9555_WITE_OUTPUT(C13,LEVEL);
    if(r==ESP_OK)PUMP_SYSTEM_LEDUpdate(C13,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        PUMP_ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"UPLINK_LED ON":"UPLINK_LED OFF");
    }
    return r==ESP_OK;
}



bool SET_LED_OUTPUT_BOOT(bool LEVEL) {

    GPIO_OUTPUT(LED_OUTPUT_BOOT,LEVEL);
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=TCA9555_WITE_OUTPUT(C14,LEVEL);
    if(r==ESP_OK)PUMP_SYSTEM_LEDUpdate(C14,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        PUMP_ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"BOOT_LED ON":"BOOT_LED OFF");
    }
    return r==ESP_OK;
}

bool SET_LED_OUTPUT_BLUTOOTH(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned; C9-C11 are motors. */ }
bool SET_LED_OUTPUT_RS232(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned; C9-C11 are motors. */ }
bool SET_LED_OUTPUT_SYSTEM_STATUS(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned; C9-C11 are motors. */ }


void WEB_SOCKET_LIVE_TASK(){
	

    if (esp_get_free_heap_size() < 14000) {
        ESP_LOGW("WEB_SOCKET_LIVE_TASK", "Skipping WS broadcast due to low heap (%lu bytes)", (unsigned long)esp_get_free_heap_size());
        return;
    }

	 err = LIVE_DATA_CONVERT_JSON();
	  if(MQTT_REPORT_TASK_FLAG && WEB_SOCKET_FLAG && ws_client_count > 0 && server  ){
		  //  printf("WEB_SOCKET_LIVE_TASK CLIENT COUNT %d \n",ws_client_count);
         char *copy=err==ESP_OK?LIVE_DATA_Copy():NULL;
         if(copy){
            WEBSOCKET_DATA_SEND(copy);free(copy);
            //vTaskDelay(700 / portTICK_PERIOD_MS); 
         }
           
     }
     
       
	    //  if(MQTT_REPORT_TASK_FLAG && MQTT_CONNECTED_FLAG){
			//     if(err == ESP_OK && LIVE_DATA_CONTENT){
      //           sprintf( MQTT_TOPIC_KEY,"topic/live/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
      //           PUBLISH_MQTT_DATA( MQTT_TOPIC_KEY,LIVE_DATA_CONTENT,0);
      //           // printf("MQTT_CONNECTED_FLAG....... %s\n",LIVE_DATA_CONTENT);
      //          //  printf("MQTT_CONNECTED_FLAG..LIVE_DATA SEND ..... \n");
      //            }
      //         }
    
         
            return;
	
}




time_t websocket_last_connected_time = 0;
void watchdog_task(void *pvParameters){
	
    esp_err_t err = esp_task_wdt_add(NULL);
    if (err == ESP_ERR_INVALID_STATE){
    ESP_LOGW("WDT_DOG_TASK", "Task already subscribed to watchdog");
    }else if (err != ESP_OK){
    ESP_LOGE("WDT_DOG_TASK", "Failed to add task to watchdog: %s", esp_err_to_name(err));
    } 

    
         /*or esp_task_wdt_delete(NULL);  // remove first (ignores if not added)
         esp_task_wdt_add(NULL);     // add again*/
 
    while (1){
        UPDATE_DEVICE_DATE_TIME();
        UPDATE_DEVICE_UPTIME();

    FREE_HEAP_VAR = esp_get_free_heap_size();
     if (FREE_HEAP_VAR < 25000) {
        ESP_LOGE("WDT_DOG_TASK", "Heap critically low! less < 25000 ESP32 FREE heap : %llu bytes \n", FREE_HEAP_VAR);


       

        if(FREE_HEAP_VAR < 10000){
		 ESP_LOGE("WDT_DOG_TASK", "Heap critically low! < 10000 REBOOTING DEVICE : %llu bytes \n",FREE_HEAP_VAR);
         PUMP_BOARD_Inhibit();
         PUMP_ACTIVITY_LOG("RESET_REQUEST","SYSTEM","Low heap watchdog restart");
         vTaskDelay(pdMS_TO_TICKS(300));
         (void)PUMP_SYSTEM_FlushLogs(1500);
         esp_restart();
       }
    }
    
   if(WIFI_RESET_BUTTON_DIASBLE_FLAG == false ){
	 //  ESP_LOGE("RAW", "GPIO34 = %d", gpio_get_level(IN_PIN_1));
    IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(GPIO_READ_LEVEL_PIN(IN_PIN_1) == 0);
    }
     
      esp_task_wdt_reset(); 
      if(WDT_DEBUG){ ESP_LOGI("WDT_DOG_TASK","WDT_LAST_TIME_STAMP : %s || %llu/%d hms",seconds_to_hms_STR(WDT_LAST_TIME_STAMP,10),CURRENT_TIME - WDT_LAST_TIME_STAMP ,WDT_RESET_TIME_SEC ); } 
       
        if(    CURRENT_TIME - WDT_LAST_TIME_STAMP >= WDT_RESET_TIME_SEC - (WDT_RESET_TIME_SEC/2) ){
			WDT_LAST_TIME_STAMP = CURRENT_TIME;
			
			
           //  err = esp_task_wdt_reset(); 
            if( err  != ESP_OK){ESP_LOGE("WDT_DOG_TASK","FAILED WDT RESET ERROR : %s", esp_err_to_name(err));
            }else{if(WDT_DEBUG){ESP_LOGI("WDT_DOG_TASK","WDT TRIGGERING.....");   } }
     
         }else{
			//if(WDT_DEBUG){ESP_LOGI("WDT_DOG_TASK","TIME LEFT TO TRI WDT : %s hms",seconds_to_hms_STR(CURRENT_TIME - WDT_LAST_TIME_STAMP,10)); }
              }
              
 
   
       if( WDT_DEBUG){
         ESP_LOGI("WDT_DOG_TASK","DCN_MAC:    %s  ",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
         ESP_LOGI("WDT_DOG_TASK","DCN_ENAME : %s || SR: DCN-%s",NVS_STORAGE.DEVICE_NAME_NVS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
         ESP_LOGI("WDT_DOG_TASK", "DCN_MDNS HOSTNAME : %s.local  ",NVS_STORAGE.dcn_hostname_TOKEN);
         ESP_LOGI("WDT_DOG_TASK","SYSTEM DEFAULT_FOLDER : %s" , DEVICE_LOGGER.SLAVE_FOLDER_NAME);  
         if(MQTT_CONNECTED_FLAG){ ESP_LOGI("WDT_DOG_TASK", "MQTT_CONNECTED_FLAG SBC_IP : %s  ",SBC_IP); }
         ESP_LOGW("WDT","FREE HEAP: %llu bytes (%.2f KB) || DATE_TIME : %s || DCN_UPTIME : %s ",FREE_HEAP_VAR,FREE_HEAP_VAR / 1024.0f ,DATE_TIME_STR,   DEVICE_LOGGER.DCN_UPTIME_STR);
         if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ){GET_WIFI_RSSI_INFORMATION(); }
         }
    
      
       wifi_mode_t actual_mode;
       if(esp_wifi_get_mode(&actual_mode)==ESP_OK)SET_LED_OUTPUT_WIFI_AP(actual_mode==WIFI_MODE_AP||actual_mode==WIFI_MODE_APSTA);
       WEB_SOCKET_LIVE_TASK();

     vTaskDelay(pdMS_TO_TICKS(800));
   
    }///WHILE 

     vTaskDelete(NULL);
}



void main_event_handler(void *handler_arg,esp_event_base_t event_base,int32_t event_id,void *event_data){
	
   
   switch(event_id){
		
    case WIFI_STARTED:
    
        ESP_LOGI(EVENT_GROUP_TAG,"SYSTEM STARTED..........");
        ESP_LOGI(EVENT_GROUP_TAG,"Connecting to WiFi.........");
        WIFI_INIT();
      
        //if(WIFI_MODE == WIFI_MODE_APSTA  || WIFI_MODE == WIFI_MODE_AP){
       // start_mdns_service();
       // }

        SET_LED_OUTPUT_WIFI_AP(WIFI_MODE==WIFI_MODE_APSTA||WIFI_MODE==WIFI_MODE_AP);
        if(WIFI_MODE == WIFI_MODE_APSTA  || WIFI_MODE == WIFI_MODE_AP){
            start_mdns_service();
        }
        
        break;
  
     case STA_WIFI_CONNECTED:

        break;
     
     case STA_WIFI_DISCONNECTED: 

        //  GPIO_OUTPUT(GPIO_LED_3, 0 );
        SET_LED_OUTPUT_WIFI_STA(false);
        PUMP_ACTIVITY_LOG("NETWORK_CHANGE","SYSTEM","WiFi uplink disconnected");

          //MQTT_STOP_CLEAR();
              
		break;
		
    case IP_GET:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STATION IP_GET....... ");

        //    GPIO_OUTPUT(GPIO_LED_3, 1 );
        SET_LED_OUTPUT_WIFI_STA(true);
        PUMP_ACTIVITY_LOG("NETWORK_CHANGE","SYSTEM","WiFi uplink IP acquired"); 

        strncpy(NVS_STORAGE.DCN_IP_ADDRESS,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(NVS_STORAGE.DCN_IP_ADDRESS));
       

       if(strncmp(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR, sizeof(WIFI_CREDENTIAL.STA_IP_STR)) != 0){
			
		   ESP_LOGW(EVENT_GROUP_TAG, "LAST_STA_CONNECTED_IP  : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
		 
		   strncpy(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(WIFI_CREDENTIAL.STA_IP_STR));
		
		
		   if(strlen(SBC_IP) > 12 ){
			memset(SBC_IP,0,sizeof(SBC_IP));
			ESP_LOGE(EVENT_GROUP_TAG, "RESENDING STA IP TO SBC ON CHANGE IP CHANGE : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
    	 //   esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
		   }
		   
		     
		 }
      
       // MQTT_START_CLEAR();
          
          start_mdns_service();
       // esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY); 
        break;
        
        
        
    case FIND_SBC:
        
        if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG){    
      //  query_mdns_service(SERVICE_TYPE,SERVICE_PROTOCOL);  
        }
        
        break;
        
    case SEND_ESP_DATA:
    
      if(strlen(MDNS_INFORMATION.IP_RESULT_IPV4) > 10 ){    
         strncpy(SBC_IP,MDNS_INFORMATION.IP_RESULT_IPV4,IP_ADDR_STR_MAX_LEN);
         SEND_DCN_INFO_SBC(SBC_IP , true); 
       }

       //CHANGE-MOHIT
        //DCN_NODE_RUN_CHECK_IN_CYCLE();

        break;
        
    case CONNECT_MQTT:
    
     
        ESP_LOGI(EVENT_GROUP_TAG," INITIALING AND CONNECTING TO MQTT BROKER............r");
       // INITAILZE_MQTT(MQTT_MODE_SSL);
       // INITAILZE_MQTT(MQTT_MODE_TCP);
        
        break;
         
     case SEND_MQTT_DATA:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STAR SENDING MQTT DATA");
        MQTT_REPORT_TASK_FLAG = true;
        break;
        
      case AP_STA_WIFI_FALLBACK:
    
        ESP_LOGI(EVENT_GROUP_TAG," WIFI_AP_STA mode WIFI_FALLBACK");
        if(WIFI_MODE != WIFI_MODE_APSTA){
		   STOP_START_HTTP_SERVER(&server, true, false);  // event cannot stop sttp server 
		   // MQTT_STOP_CLEAR();
             WIFI_MODE_APSTA_STA_ENABLE = true;
		    WIFI_FALLBACK("WIFI_AP_STA");
		    SETTING_TRANSMISSION_STATUS_FLAG = true;   
		 }
		 
        break;
        
         case STA_MODE_WIFI_FALLBACK: 

          ESP_LOGI(EVENT_GROUP_TAG," STA mode WIFI_FALLBACK");
          STOP_START_HTTP_SERVER(&server , true ,false); 
        //  WIFI_MODE_APSTA_STA_ENABLE = false;
        //  STOP_START_HTTP_SERVER(&server, true, false);  // event cannot stop sttp server 

            WIFI_MODE_APSTA_STA_ENABLE = true;
		     WIFI_FALLBACK("WIFI_AP_STA");
         //  MQTT_STOP_CLEAR();
          //WIFI_FALLBACK("WIFI_STA");


          SETTING_TRANSMISSION_STATUS_FLAG = true;   
         break;  
     
      default:
        ESP_LOGI(EVENT_GROUP_TAG,"DEFAULT");
      //ESP_LOGI(EVENT_GROUP_TAG, "Event loop deleted.");
      //esp_event_loop_delete(main_event_handle);
        break;
        
    }
}


//  URI '/SAMPLE_LOCATION?ID=TEST01&MODULE=1&LATITUDE=22.28224&LONGITUDE=73.121792&ADDRESS=Bhayli,+Vadodara,+Vadodara+Rural+Taluka,+Gujarat,+India&CITY=Vadodara&STATE=Gujarat' not found

void app_main(void){
    
    setenv("TZ","IST-5:30",1); tzset();
	
            HEAP_STACK_MEMORY_PRINT("APP MAIN");

	      err = nvs_flash_init();
          if(err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND){
           nvs_flash_erase();
           nvs_flash_init();
       };
   
       
	  GPIO_PIN_INIT();
      
      PUMP_BOARD_InitSafe();

     

     if(i2c_master_init() == ESP_OK){
      I2C_INIT_FLAG = true;
      ESP_LOGI("app_main", "I2C Initialized");
      vTaskDelay(100  / portTICK_PERIOD_MS);
      MCP79410_RTC_IC_INIT();
      vTaskDelay(100  / portTICK_PERIOD_MS);
     // SYSTEM_TCA9555(); 
   }

//    print_nvs_info();
    // nvs_flash_erase();
    if(I2C_INIT_FLAG) SYSTEM_TCA9555();

	INIT_DCN_SYSTEM();
    INIT_SPIFFS();  
    INIT_SD_CARD();
    HEAP_STACK_MEMORY_PRINT("APP MAIN 1");
    INIT_USER_MANAGER();
   
    esp_err_t pump_start=PUMP_BOARD_Start();
    if(pump_start==ESP_OK){
        SET_LED_OUTPUT_BOOT(true);
        if(PUMP_METER_Start()!=ESP_OK) PUMP_ACTIVITY_LOG("METER_INIT_FAILED","SYSTEM","Energy task creation failed");
    }else{PUMP_BOARD_GateOff();ESP_LOGE("PUMP","Startup failed: %s",esp_err_to_name(pump_start));}

	
  
    
   
    //INIT_UART_RS485();
	//INIT_UART_RS232();
    //INIT_UART_NVS_DATA(); 

    // GPIO_OUTPUT(GPIO_LED_2, 1 );
    
   
     //ESP_ERROR_CHECK(heap_trace_init_standalone(trace_record, NUM_RECORDS));
     //HEAP_STACK_MEMORY_PRINT("APP_MAIN_INIT_MEMORY_BEFORE_TASK");
     //HEAP_STACK_MEMORY_PRINT("APP_MAIN_INIT_MEMORY");

  

     HEAP_STACK_MEMORY_PRINT("APP MAIN 2");

    live_data_mutex = xSemaphoreCreateMutex();
    if(live_data_mutex == NULL){
    ESP_LOGE("app_main", "Failed to create live_data_mutex ");
    }
 
  if(SD_CARD_INITALIZE_SUCCESS_FLAG){
    // ESP_LAST_RESET_REASON();
    }



  
    esp_event_loop_args_t args = {
        .queue_size = 8,
        .task_name = "SBC_EVENT",
        .task_stack_size = 4 * 1024,
        .task_core_id = tskNO_AFFINITY,
        .task_priority = tskIDLE_PRIORITY + 3
     };                                               
     
     
  err =  esp_event_loop_create(&args,&main_event_handle);
  if(err == ESP_OK){
     ESP_LOGI("app_main", "Event loop created successfully.");
  }else{
     ESP_LOGI("app_main", "Failed to create event loop: %s", esp_err_to_name(err));
       }
 
  err = esp_event_handler_instance_register_with(main_event_handle,MAIN_EVENT_BASE,ESP_EVENT_ANY_ID,main_event_handler,NULL,NULL);
  if(err == ESP_OK){
	  esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,WIFI_STARTED,NULL,0,portMAX_DELAY);    
  }else{
	   ESP_LOGI("app_main", "Failed to create event _handler_instance_registe  loop: %s", esp_err_to_name(err));
  }
  
  
   esp_task_wdt_config_t wdt_config = {
        .timeout_ms = 15000,  // 10 seconds timeout (milliseconds)
        .trigger_panic = true// Enable panic on timeout
  };esp_task_wdt_init(&wdt_config);

   
  if(xTaskCreatePinnedToCore(watchdog_task, "WATCH_DOG", 3 * 1024, NULL, tskIDLE_PRIORITY + 1, &WATCHDOG_TASK_HANDLE,1)!= pdPASS){
      ESP_LOGE("app_main", "Failed to create WATCH_DOG task");
    }  
    
     /* Boot/status indication is C14, set after pump initialization. */
}

//hemant 23:42 -12-07-2026

///SAMPLE_LOCATION?ID=gdfgd&MODULE=2&LATITUDE=0&LONGITUDE=0&ADDRESS=Location+unavailable&CITY=&STATE=' not found