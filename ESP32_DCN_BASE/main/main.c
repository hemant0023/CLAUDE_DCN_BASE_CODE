#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
#include "LOGO.h"
#include "APP_DEVICE.h"
#include "BATCH.h"
#include "ENERGY_METER.h"
#include "PID_CONTROLLER.h"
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

///ESP32
#include <esp_err.h>
__thread esp_err_t err;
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
#include "SETTINGS_TABLE.h"
#include "COMM_GSM.h"
#include "SETTINGS_API.h"


bool HEAP_DEBUG        = 1;
bool REPORT_DEBUG      = 1;
bool UART_DEBUG        = 1;
bool PRINT_DEBUG       = 0;
bool SYSTEM_DEBUG      = 0;
bool MQTT_DEBUG        = 0;
bool PROFILE_DEBUG     = 0;
bool TCA_DEBUG         = 0;
bool MODBUS_DEBUG      = 0;
bool SOFT_ALARM_DEBUG  = 0;
bool MDNS_DEBUG        = 0;
bool HTTP_SERVER_DEBUG = 1;
bool WDT_DEBUG         = 1;
bool DATE_TIME_DEBUG =   0;

 char     TEMP_CHAR_20_STR[20]= {0};
 
 
time_t  elapsed_time =   0;
char    elapsed_time_hms [10]  = {0};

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


#include "USERS_CONFIGURATION.h"
#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"
#include "JWT_AUTH.h"

#include "CERT_FILES.h"
#include "DEVICE_IDENTITY.h"
#include "FCC_NETWORK.h"
#include "FCC_SYSTEM.h"
#include "IO_PINS.h"
#include "LOGIC.h"
#include "PUMP_CONTROL.h"
#include "REMOTE_DEBUG.h"


 mem_val_struct mem_val = {0};
 char   RESPOND_STATUS_CONTENT[50] = {0};
 

 bool       SETTING_TRANSMISSION_STATUS_FLAG = true;
 bool       MQTT_REPORT_TASK_FLAG =  true;

 
 #define START_LIVE_DATA_MUTEX 1
 SemaphoreHandle_t live_data_mutex = NULL;
 uint16_t LIVE_DATA_CONTENT_prev_alloc_size = 0;
 char*    LIVE_DATA_CONTENT = NULL;
 size_t   LIVE_TEMP_DATA_LEN = 0;
 char *   LIVE_TEMP_DATA = NULL;

TaskHandle_t WATCHDOG_TASK_HANDLE = NULL;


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
    char STRENGTH[40];
    snprintf(STRENGTH,sizeof(STRENGTH),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(root, "WIFI_STRENGTH", STRENGTH);
    cJSON_AddStringToObject(root, "EVENT", "LIVE_DATA");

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
        LIVE_DATA_CONTENT = (char *)MEMORY_GET(LIVE_TEMP_DATA_LEN + 100);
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


/* CHANGE 2026-12-28: every file adds its addresses to one table, see DCN_API.h.
 * REASON: one check of login and rights for all of them. */
void API_http_server_task(void) {
    
    INIT_USER_AUTH_URI();
    INIT_USER_MANAGER_URI();
    SETTINGS_API_REGISTER();
    GSM_HTTP_REGISTER();
    SYSTEM_DATE_TIME_URI_REGISTER();
    WIFI_HTTPD_REGISTER_URI();
    SD_CARD_HTTPD_REGISTER_URI();
    ACTIVITY_LOG_HTTP_REGISTER();
    LOGO_HTTP_REGISTER();
    TEMPLATES_HTTP_REGISTER();
    DEVICES_HTTP_REGISTER();
    PID_HTTP_REGISTER();
    BATCH_HTTP_REGISTER();
    ENERGY_HTTP_REGISTER();
    PUMP_HTTP_REGISTER();
    SETUP_MENU_HTTP_REGISTER();
    IO_PINS_HTTP_REGISTER();
    LOGIC_HTTP_REGISTER();
    FCC_SYSTEM_HTTP_REGISTER();
    LIVE_REGISTER(server);
    DCN_API_START(server);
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

/* CHANGE 2026-12-29: a pin that the settings use for something else is no lamp.
 * REASON: C12 to C14 can be free inputs and outputs now, see IO_PINS.c. */
static esp_err_t LAMP_WRITE(uint8_t PIN, bool LEVEL) {
    return TCA.PIN[PIN - 1].FUNCTION == FUNC_LED_OUTPUT ? TCA9555_WITE_OUTPUT(PIN, LEVEL) : ESP_ERR_NOT_SUPPORTED;
}

bool SET_LED_OUTPUT_WIFI_AP(bool LEVEL){
    
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=LAMP_WRITE(C12,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"WIFI_AP_LED ON":"WIFI_AP_LED OFF");
    }
    return r==ESP_OK;
}

bool SET_LED_OUTPUT_WIFI_STA(bool LEVEL) {
    
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=LAMP_WRITE(C13,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"UPLINK_LED ON":"UPLINK_LED OFF");
    }
    return r==ESP_OK;
}


bool SET_LED_OUTPUT_BOOT(bool LEVEL) {

    if (PINS_OK(PINS_LED)) {
        GPIO_OUTPUT(LED_OUTPUT_BOOT,LEVEL);
    }
    static bool last,known;
    if(known&&last==LEVEL)return true;
    esp_err_t r=LAMP_WRITE(C14,LEVEL);
    if(r==ESP_OK&&(!known||last!=LEVEL)) {
        last=LEVEL;known=true;
        ACTIVITY_LOG("OUTPUT_CHANGE","SYSTEM",LEVEL?"BOOT_LED ON":"BOOT_LED OFF");
    }
    return r==ESP_OK;
}

bool SET_LED_OUTPUT_BLUTOOTH(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned. */ }
bool SET_LED_OUTPUT_RS232(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned. */ }
bool SET_LED_OUTPUT_SYSTEM_STATUS(bool LEVEL) { (void)LEVEL; return false; /* No TCA pin assigned. */ }


/* CHANGE 2026-12-30: the text is only made while a home page is open. REASON: Czarai: "DO NOT RUN FUNCTION WHICH IS NOT
 * NEEDED". It was made every 0.8 s, also when nobody looked. */
void WEB_SOCKET_LIVE_TASK(){
    if (!MQTT_REPORT_TASK_FLAG || !WEB_SOCKET_FLAG || ws_client_count <= 0 || server == NULL) {
        return;
    }
	

    if (esp_get_free_heap_size() < 14000) {
        ESP_LOGW("WEB_SOCKET_LIVE_TASK", "Skipping WS broadcast due to low heap (%lu bytes)", (unsigned long)esp_get_free_heap_size());
        return;
    }

	 err = LIVE_DATA_CONVERT_JSON();
         char *copy=err==ESP_OK?LIVE_DATA_Copy():NULL;
         if(copy){
            WEBSOCKET_DATA_SEND(copy);free(copy);
         }
}


time_t websocket_last_connected_time = 0;
void watchdog_task(void *pvParameters){
	
    esp_err_t err = esp_task_wdt_add(NULL);
    if (err == ESP_ERR_INVALID_STATE){
    ESP_LOGW("WDT_DOG_TASK", "Task already subscribed to watchdog");
    }else if (err != ESP_OK){
    ESP_LOGE("WDT_DOG_TASK", "Failed to add task to watchdog: %s", esp_err_to_name(err));
    } 


    while (1){
        UPDATE_DEVICE_DATE_TIME();
        UPDATE_DEVICE_UPTIME();

    // WiFi, TLS and the tasks need internal memory; the total also counts PSRAM and hides a shortage
    FREE_HEAP_VAR = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    static uint8_t LOW_HEAP_ROUNDS = 0;
    if(FREE_HEAP_VAR >= 10000) LOW_HEAP_ROUNDS = 0;
     if (FREE_HEAP_VAR < 25000) {
        ESP_LOGE("WDT_DOG_TASK", "Heap critically low! less < 25000 ESP32 FREE heap : %llu bytes \n", FREE_HEAP_VAR);


        if(FREE_HEAP_VAR < 10000 && ++LOW_HEAP_ROUNDS >= 5){      // not after one short dip
		 ESP_LOGE("WDT_DOG_TASK", "Heap critically low! < 10000 REBOOTING DEVICE : %llu bytes \n",FREE_HEAP_VAR);
         ACTIVITY_LOG("RESET_REQUEST","SYSTEM","Low heap watchdog restart");
         vTaskDelay(pdMS_TO_TICKS(300));
         (void)ACTIVITY_LOG_FLUSH(1500);
         esp_restart();
       }
    }
    
   if(WIFI_RESET_BUTTON_DIASBLE_FLAG == false ){
    if (PINS_OK(PINS_BUTTON)) IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(GPIO_READ_LEVEL_PIN(IN_PIN_1) == 0);
    }
     
      esp_task_wdt_reset(); 
      if(WDT_DEBUG){ ESP_LOGI("WDT_DOG_TASK","WDT_LAST_TIME_STAMP : %s || %llu/%d hms",seconds_to_hms_STR(WDT_LAST_TIME_STAMP,10),CURRENT_TIME - WDT_LAST_TIME_STAMP ,WDT_RESET_TIME_SEC ); } 
       
        if(    CURRENT_TIME - WDT_LAST_TIME_STAMP >= WDT_RESET_TIME_SEC - (WDT_RESET_TIME_SEC/2) ){
			WDT_LAST_TIME_STAMP = CURRENT_TIME;
			
			
            if( err  != ESP_OK){ESP_LOGE("WDT_DOG_TASK","FAILED WDT RESET ERROR : %s", esp_err_to_name(err));
            }else{if(WDT_DEBUG){ESP_LOGI("WDT_DOG_TASK","WDT TRIGGERING.....");   } }
     
         }else{
              }


       if( WDT_DEBUG){
         ESP_LOGI("WDT_DOG_TASK","DCN_MAC:    %s  ",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
         ESP_LOGI("WDT_DOG_TASK","DCN_ENAME : %s || SR: DCN-%s",NVS_STORAGE.DEVICE_NAME_NVS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
         ESP_LOGI("WDT_DOG_TASK", "DCN_MDNS HOSTNAME : %s.local  ",NVS_STORAGE.dcn_hostname_TOKEN);
         ESP_LOGI("WDT_DOG_TASK","SYSTEM DEFAULT_FOLDER : %s" , DEVICE_LOGGER.SLAVE_FOLDER_NAME);  
         if(MQTT_CONNECTED_FLAG){ ESP_LOGI("WDT_DOG_TASK", "MQTT_CONNECTED_FLAG SBC_IP : %s  ",SBC_IP); }
         ESP_LOGW("WDT","FREE HEAP: %llu bytes (%.2f KB) || DATE_TIME : %s || DCN_UPTIME : %s ",FREE_HEAP_VAR,FREE_HEAP_VAR / 1024.0f ,DATE_TIME_STR,   DEVICE_LOGGER.DCN_UPTIME_STR);
         }

         /* CHANGE 2026-12-28: the signal is read every 8 seconds. REASON: only the watchdog debug switch updated it. */
         static uint8_t SIGNAL_ROUNDS = 0;
         if (WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG && ++SIGNAL_ROUNDS >= 10) {
             SIGNAL_ROUNDS = 0;
             GET_WIFI_RSSI_INFORMATION();
         }

       wifi_mode_t actual_mode;
       if(esp_wifi_get_mode(&actual_mode)==ESP_OK)SET_LED_OUTPUT_WIFI_AP(actual_mode==WIFI_MODE_AP||actual_mode==WIFI_MODE_APSTA);
       WEB_SOCKET_LIVE_TASK();

     vTaskDelay(pdMS_TO_TICKS(800));
   
    }///WHILE 

     vTaskDelete(NULL);
}

#if BOARD_HAS_PSRAM
static void *JSON_MEMORY_GET(size_t SIZE) {
    return heap_caps_malloc_prefer(SIZE, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_8BIT);
}
#endif

void app_main(void){
    /* CHANGE 2026-12-28: RS485 sending is off first, then the pins are checked.
     * REASON: nothing may reach the slaves at the start, and two parts must not use one pin. */
    RS485_SEND_OFF();
#if BOARD_HAS_PSRAM
    /* CHANGE 2026-12-28: JSON trees are in PSRAM.
     * REASON: the values of many devices are thousands of small blocks, which would fill the internal memory. */
    cJSON_Hooks HOOKS = {.malloc_fn = JSON_MEMORY_GET, .free_fn = free};
    cJSON_InitHooks(&HOOKS);
#endif

    HEAP_STACK_MEMORY_PRINT("APP MAIN");

    err = nvs_flash_init();
    /* CHANGE 2026-12-29: the reason is logged and the second start is checked.
     * REASON: a damaged memory was emptied without a word, and all settings and users were gone. */
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE("app_main", "saved settings are damaged, they start empty: %s", esp_err_to_name(err));
        err = nvs_flash_erase();
        err = err == ESP_OK ? nvs_flash_init() : err;
    }
    if (err != ESP_OK) {
        ESP_LOGE("app_main", "settings cannot be saved: %s", esp_err_to_name(err));
    }

    REMOTE_DEBUG_INIT(); // first, so the start is visible in the web monitor
    CERT_FILES_INIT(); // before the reset, which deletes them, and before the web certificate is read
    DEVICE_FACTORY_RESET_RUN();
    DEVICE_IDENTITY_INIT();
    SETTINGS_INIT();
    DEVICE_FACTORY_RESET_END();
    SETTINGS_USE(SET_DEBUG);
    SETTINGS_USE(SET_CLOCK);
    PINS_CHECK();
    GPIO_PIN_INIT();

    ACTIVITY_LOG_INIT();

    if (PINS_OK(PINS_I2C) && i2c_master_init() == ESP_OK) {
        I2C_INIT_FLAG = true;
        ESP_LOGI("app_main", "I2C Initialized");
        vTaskDelay(100 / portTICK_PERIOD_MS);
        MCP79410_RTC_IC_INIT();
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }

    if(I2C_INIT_FLAG) SYSTEM_TCA9555();

	INIT_DCN_SYSTEM();
    INIT_SPIFFS();
    LOGO_START();
    INIT_SD_CARD();
    HEAP_STACK_MEMORY_PRINT("APP MAIN 1");
    INIT_USER_MANAGER();
   
    SET_LED_OUTPUT_BOOT(true);


     HEAP_STACK_MEMORY_PRINT("APP MAIN 2");

    live_data_mutex = xSemaphoreCreateMutex();
    if(live_data_mutex == NULL){
    ESP_LOGE("app_main", "Failed to create live_data_mutex ");
    }
 

    /* CHANGE 2026-12-28: the event loop and its handler are in CUSTUM_EVENT.c.
     * REASON: that file was only a fragment that did not compile. */
    MAIN_EVENT_CREATE();

  FCC_SYSTEM_START();                          // before the web server, which shows its data; it changes "err", so not after the next line
  MAIN_EVENT_START();

   esp_task_wdt_config_t wdt_config = {
        .timeout_ms = 15000,  // 10 seconds timeout (milliseconds)
        .trigger_panic = true// Enable panic on timeout
  };if(esp_task_wdt_init(&wdt_config) == ESP_ERR_INVALID_STATE) esp_task_wdt_reconfigure(&wdt_config);   // ESP-IDF has started it already

   
  if(xTaskCreatePinnedToCore(watchdog_task, "WATCH_DOG", 6 * 1024, NULL, tskIDLE_PRIORITY + 1, &WATCHDOG_TASK_HANDLE,1)!= pdPASS){
      ESP_LOGE("app_main", "Failed to create WATCH_DOG task");
    }  
    
     /* Boot/status indication is C14, set after pump initialization. */
}
