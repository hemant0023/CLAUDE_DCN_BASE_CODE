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

//#include "freertos/queue.h"
//#include "freertos/idf_additions.h" 


bool HEAP_DEBUG        = 0;
bool REPORT_DEBUG      = 0;
bool UART_DEBUG        = 0;
bool PRINT_DEBUG       = 0;
bool SYSTEM_DEBUG      = 0;
bool MQTT_DEBUG        = 0;
bool PROFILE_DEBUG     = 0;
bool SOFT_ALARM_DEBUG  = 0;
bool MDNS_DEBUG        = 0;
bool HTTP_SERVER_DEBUG = 0;
bool WDT_DEBUG         = 0;
bool DATE_TIME_DEBUG =   0;
  

 bool     TEMP_RESULT_FLAG[10] = {0};
 float    TEMP_FLOAT = 0.0;
 char  *  TEMP_CHAR_STR = NULL;
 char     TEMP_CHAR_20_STR[20]= {0};
 uint8_t  TEMP_UINT8 = 0X00;
 uint16_t TEMP_UINT16 = 0X00;
 uint32_t TEMP_UINT32 = 0X00;
char TEMP_CHAR_40_STR[40] = {0};
 
 time_t  display_time =   0;
time_t  elapsed_time =   0;
char    elapsed_time_hms [10]  = {0};
char    duration_time_hms[10] =  {0};

#include "GYROSCOPE.h"
#include "GLOBAL_VARIABLE.h"
#include "TCA9555_GPIO_EXT.h"
#include "OTHERS_CHANNEL_MODBUS.h"
#include "DCN_CONFIGURATION.h"
///////////////////SERVER

#include "cJSON.h"
#include <esp_https_server.h>
#include <esp_http_server.h>
#include "esp_http_client.h"
#include <HTTP_SERVER.h>
#include <GPIO_CONFIGURATION.h>

////SIREN_SYSTEM
#include "SIREN_SYSTEM.h"
#include "AUTONICS_PID.h"
#include "ENERGY_METER.h"

// HEAP DEBUG
#include "HEAP_DEBUG.h"
#include "esp_heap_caps.h"

///WIFI////////
#include <WIFI_CONFIGURATION.h>


/////UART
#include <UART_CONFIGURATION.h>

//I2C
#include "I2C_CONFIGURATION.h"
#include "MDNS_CONFIGURATION.h"
///NVS
#include <CUSTUM_NVS_CONFIGURATION.h>
#include <nvs_flash.h>
#include <nvs.h>


#include <MQTT.h>
#include "RTC_CONFIGURATION.h"
#include "esp_timer.h"
#include <time.h>
#include "SD_CARD.h"
#include "SYSTEM_ALARM_CONFIGURATION.h"
 
#include "SAMPLES_CONFIGURATION.h"
#include "AUTONICS_PID.h"
#include "PID_PROCESS.h"
bool    START_PROFILE_TASK = false; 
 
 
   mem_val_struct mem_val = {0};
 //SemaphoreHandle_t slave_mutex  = NULL;
char   RESPOND_STATUS_CONTENT[50] = {0};
char  *RESPOND_STATUS_STATUS_CONTENT = NULL;
 
 #define MAX_SLAVE_DEVICE_ALLOWED  20
 SLAVE_DEVICE_STRUCT *SLAVE_DEVICE = NULL;
 
 uint8_t    SLAVE_DEVICE_COUNT =      0;
 uint32_t   SLAVE_DEVICE_SCAN_COUNT = 0;
 bool       SETTING_TRANSMISSION_STATUS_FLAG = true;
 bool       MQTT_REPORT_TASK_FLAG =  true;

 
 DEVICE_BATCH_STATE_ENUM_STRCT DEVICE_BATCH_STATE_ENUM = INITIALIZING; //So define it using one of your enum states.
 
SETTING_PARAMETER_READ_STRUCT   *SETTING_PARAMETER_READ = NULL;
bool                             SETTING_READ_START_FLAG  = false;
uint8_t                          SETTING_PARAMETER_POSITION = 0;
uint8_t                          PID_SETTING_READ_SUCCESS = 0;
uint8_t       selected_positions[125] = {0};  
uint8_t       position= 0;
uint8_t       COUNT=    0;
uint8_t       M_POS =   0;
uint8_t READ_CONTROLLER_SETTING_LAST_POS = 0;

BIT_MAPPING_STRUCT BIT_MAPPING;


/* char slide_key[20] = {0};
 char param_key[25] = {0};*/
 
 #define START_LIVE_DATA_MUTEX 1
 SemaphoreHandle_t live_data_mutex = NULL;
 uint16_t LIVE_DATA_CONTENT_prev_alloc_size = 0;
 char*    LIVE_DATA_CONTENT = NULL;
 size_t   LIVE_TEMP_DATA_LEN = 0;
 char *   LIVE_TEMP_DATA = NULL;

TaskHandle_t WATCHDOG_TASK_HANDLE = NULL;
TaskHandle_t MODBUS_TASK_HANDLE = NULL;


void      GET_DEVICE_CHANNEL_ADDRESS(const char* COMPANY_MAKE, const char* MAKE_MODEL ,const char* PARAMETER_1,const char* PARAMETER_2,const char* PARAMETER_3, uint8_t SLAVE_POS,uint8_t SLAVE_ID);
esp_err_t BATCH_CONFIGURATION_NVS(const char* BATCH_NVS_STATE , uint8_t SLAVE_COUNT );

esp_err_t SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC( uint8_t SLAVE_POS);
esp_err_t SETTING_PARAMETER_READ_MEMORY_CLEAR_FUNC( uint8_t SLAVE_POS);
void SELEC_EM368_MAPPING(uint8_t SLAVE_POS,const char* MAKE_MODEL ,const char *SETTING_MODE,uint8_t SETTING_MODE_COUNT);	
	

/*enum {

  INITIALIZING,
  AVAILABLE,
  START,
  RUNNING,
  PAUSE,
  RESUME,
  END,
  COMPLETE,
  CONFIG_DISABLE,
  DEVICE_ERROR,
       
} DEVICE_BATCH_STATE_ENUM;
*/

void INITIALIZE__EMPTY_PID(){
	
	

SETTING_PARAMETER_POSITION =0;
SETTING_READ_START_FLAG = false;
SLAVE_DEVICE_SCAN_COUNT = 0;

REGISTER_FUNCTION      = 0x00;
REGISTER_QUANTITY      = 0X00;
WRITE_ADDRESS_REGISTER = 0X00;
CHANNEL_ADDRESS_MSB  =   0X00;
CHANNEL_ADDRESS_LSB =    0X00;
CHANNEL_STARTING_ADDRESS = 0X0000;

   for (int8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
	   
	
	      SLAVE_DEVICE[i].TOTAL_COMMUNICATION = 0;
	      SLAVE_DEVICE[i].COMMUNICATION_ERROR = 0;
	      SLAVE_DEVICE[i].MIN_COMM_ERROR_CHECK = 15;
	      SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = false;
	
	
	       SLAVE_DEVICE[i].MODEL_READ_SETTING_DONE_FLAG = true;
          SLAVE_DEVICE[i].SETTING_PARAMETER_READ_COUNT =  0;

	       SLAVE_DEVICE[i].INITIAL_DEVICE_READ_FLAG     = false;
	       SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;
	       
           SLAVE_DEVICE[i].SOFT_ALARM_SETTING.HOOTER_TURN_OFF_ACK_FEEDBAK = false;
           SLAVE_DEVICE[i].SOFT_ALARM_SETTING.HOOTER_TURN_ON_SLAVE = false;

       SLAVE_DEVICE[i].SLIDE_COUNT = 0;
       SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT =0;

       SLAVE_DEVICE[i].SLAVE_REPORT_HEADER_COUNT = 0;
      
  
     
       
  
       strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID, "N/A", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID) - 1);
       strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "INITIALIZING", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
       strncpy(SLAVE_DEVICE[i].SLAVE_TYPE_STR,"", sizeof(SLAVE_DEVICE[i].SLAVE_TYPE_STR) - 1);
   
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR, "ALERT_DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MAX_ALERT, "0.0", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MAX_ALERT) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MIN_ALERT, "0.0", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MIN_ALERT) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_PARAMETER_NAME, "---", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_PARAMETER_NAME) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_HYS_THRESHOLD_PARAMETER_NAME, "---", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_HYS_THRESHOLD_PARAMETER_NAME) - 1);
       strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_THRESHOLD, "0.0", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_THRESHOLD) - 1);

    strncpy(SLAVE_DEVICE[i].PID_DATA.MANIPULATED_VALUE_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.MANIPULATED_VALUE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.PARAMETER_VALUE_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.PARAMETER_VALUE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.INDICATOR_UNIT_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.INDICATOR_UNIT_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_LOW_STR, "0.0", sizeof(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_LOW_STR, "0.0", sizeof(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.HEATING_SIDE_MV_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.HEATING_SIDE_MV_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.COOLING_SIDE_MV_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.COOLING_SIDE_MV_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.HEATER_CURRENT_VALUE_MONITORING_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.HEATER_CURRENT_VALUE_MONITORING_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.ALARM_ON_TIME_DELAY_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.ALARM_ON_TIME_DELAY_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.ALARM_LOW_LIMIT_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.ALARM_LOW_LIMIT_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.ALARM_HIGH_LIMIT_STR, "---", sizeof(SLAVE_DEVICE[i].PID_DATA.ALARM_HIGH_LIMIT_STR) - 1);
 
    
   strncpy(SLAVE_DEVICE[i].PID_DATA.PROFILE_STATUS_STR,"CONFIG LOADING...",sizeof(SLAVE_DEVICE[i].PID_DATA.PROFILE_STATUS_STR) -1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.RAMP_UP_STR,"0.0", sizeof(SLAVE_DEVICE[i].PID_DATA.RAMP_UP_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.RAMP_DOWN_STR,"0.0", sizeof(SLAVE_DEVICE[i].PID_DATA.RAMP_DOWN_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.RUNNING_STEP_TIME_ELAPSE_STR, "00:00:00/00:00:00", sizeof(SLAVE_DEVICE[i].PID_DATA.RUNNING_STEP_TIME_ELAPSE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.PROFILE_CYCLE_COUNT_STR, "--", sizeof(SLAVE_DEVICE[i].PID_DATA.PROFILE_CYCLE_COUNT_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.PROFILE_STEP_COUNT_STR, "0", sizeof(SLAVE_DEVICE[i].PID_DATA.PROFILE_STEP_COUNT_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.PROFILE_TIME_ELAPSE_STR, "00:00:00/00:00:00", sizeof(SLAVE_DEVICE[i].PID_DATA.PROFILE_TIME_ELAPSE_STR) - 1);
    strncpy(SLAVE_DEVICE[i].PID_DATA.PROFILE_TARGET_SV_STR, "--", sizeof(SLAVE_DEVICE[i].PID_DATA.PROFILE_TARGET_SV_STR) - 1);
    
   
        SLAVE_DEVICE[i].PID_DATA.PROFILE_STATUS = false;
        SLAVE_DEVICE[i].PID_DATA.END_PROCESS_DELAY = 0;
        SLAVE_DEVICE[i].PID_DATA.CURRENT_STEP = 0;
        SLAVE_DEVICE[i].PID_DATA.PROFILE_TOT_STEP_COUNT = 0;
        SLAVE_DEVICE[i].PID_DATA.TOTAL_STEP_DURATION = 0;
        SLAVE_DEVICE[i].PID_DATA.TOTAL_TIME_ELAPSED_SET_POINT_COUNT = 0;
        SLAVE_DEVICE[i].PID_DATA.START_PROFILE = 0;
        SLAVE_DEVICE[i].PID_DATA.PROFILE_COMPLETED = 0;
        SLAVE_DEVICE[i].PID_DATA.PROFILE_STATUS = 0;
        SLAVE_DEVICE[i].PID_DATA.END_PROCESS_DELAY_FLAG = 0; 
        SLAVE_DEVICE[i].PID_DATA.START_PROFILE_STAMP_READ_FLAG = 0;
        SLAVE_DEVICE[i].PID_DATA.LAST_TIME_STAMP = 0;
        SLAVE_DEVICE[i].PID_DATA.START_TIME_STAMP = 0;
        SLAVE_DEVICE[i].PID_DATA.CURRENT_TIME_DIFFERENCE_NVS = 0;
      
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_RUNNING_STATUS = 0;
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_COMPLETED_STATE = 0;
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_TARGETED_SV = 0;
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_DELAY_DURATION = 0;
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_LAST_TIME_STAMP = 0;
        SLAVE_DEVICE[i].PID_DATA.SV_POINT_TIME_STAMP_READ_FLAG = 0;
    
     

      
    SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER =0;
    SLAVE_DEVICE[i].DECIMAL_SCALING_POINT =0;
    SLAVE_DEVICE[i].DECIMAL_SCALING_POINT = 0;
      
    SLAVE_DEVICE[i].PID_DATA.PROFILE_CYCLE_COUNT =0;
    SLAVE_DEVICE[i].PID_DATA.PROFILE_STEP_COUNT =0;
    SLAVE_DEVICE[i].PID_DATA.PARAMETER_VALUE =0;
    SLAVE_DEVICE[i].PID_DATA.SET_VALUE =0;
    SLAVE_DEVICE[i].PID_DATA.SET_VALUE_LOW =0;
    SLAVE_DEVICE[i].PID_DATA.SET_VALUE_HIGH =0;
    SLAVE_DEVICE[i].PID_DATA.INDICATOR_UNIT    =0;
    SLAVE_DEVICE[i].PID_DATA.HEATING_SIDE_MV         =0;          
    SLAVE_DEVICE[i].PID_DATA.COOLING_SIDE_MV    =0;
    SLAVE_DEVICE[i].PID_DATA.INDICATOR.INDICATOR_DATA =0;
    SLAVE_DEVICE[i].PID_DATA.RUN_STOP_STATE =1;
    SLAVE_DEVICE[i].PID_DATA.ALARM_ON_TIME_DELAY=0;
    SLAVE_DEVICE[i].PID_DATA.ALARM_HIGH_LIMIT= 0.0;
    SLAVE_DEVICE[i].PID_DATA.ALARM_LOW_LIMIT = 0.0;
    
    
    
	SLAVE_DEVICE[i].PID_DATA.REMO=0;
	SLAVE_DEVICE[i].PID_DATA.SUB_PROCESS_VALUE   = 0;
	SLAVE_DEVICE[i].PID_DATA.MANIPULATED_VALUE   = 0;     
	 
	/* SLAVE_DEVICE[i].ENERGY_METER_DATA.VOLTAGE = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.CURRENT = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_1 = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_2 = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_3 = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.FREQUNCY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.ACTIVE_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.REACTIVE_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.APPARRENT_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_ACTIVE_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_REACTIVE_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_APPARRENT_POWER = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_ACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_ACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_ACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_REACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_REACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_REACTIVE_ENERGY = 0.0;
     SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_APPARRENT_ENERGY = 0.0;*/
    
    // Initialize all string members to "---"
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_15, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_16, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_17, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20) - 1);
     strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24) - 1);\
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_25, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_25) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_26, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_25) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_28, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_28) - 1);
    strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_29, "---", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_29) - 1);

   
  


  
    
    //memset(SLAVE_DEVICE[i].ENERGY_METER_DATA,0,sizeof(ENERGY_METER_DATA_STRCT));
    
   }
  
}

esp_err_t Parse_SLAVE_Configuration(const char *json_str, httpd_req_t *req){
 
    uint8_t SLAVE_COUNT = 0;
    uint8_t TEMP_DEVICE_COUNT = 0;
   char key[20];
   
   cJSON * temp = NULL;
   cJSON * SLAVE_CONFIGURATION_OBJ  = NULL;
  
    cJSON *json = cJSON_Parse(json_str);
    if(json){
		
    SLAVE_CONFIGURATION_OBJ = cJSON_GetObjectItem(json, "SLAVE_CONFIGURATION");
      if (SLAVE_CONFIGURATION_OBJ){
        
          temp = cJSON_GetObjectItem(SLAVE_CONFIGURATION_OBJ, "SLAVE_COUNT");
          if(temp && cJSON_IsNumber(temp)){
		      TEMP_DEVICE_COUNT = cJSON_GetNumberValue(temp);
          }else if(temp && cJSON_IsString(temp)){
		      TEMP_DEVICE_COUNT = atoi(temp->valuestring);
          }else{ TEMP_DEVICE_COUNT = 0;}
	    
	 }else{
		 ESP_LOGE("Parse_SLAVE_Configuration","ERROR SLAVE_CONFIGURATION_OBJ ");  
	      if(json){cJSON_Delete(json);}
	        return ESP_FAIL;  }   
	    
	    
	 }else{
		  ESP_LOGE("Parse_SLAVE_Configuration","ERROR JSON ROOT "); 
	       return ESP_FAIL;
	      }
	    
	    
    if (TEMP_DEVICE_COUNT <= 0 || TEMP_DEVICE_COUNT > MAX_SLAVE_DEVICE_ALLOWED){
		SLAVE_COUNT = 1;
		ESP_LOGE("Parse_SLAVE_Configuration"," SLAVE_DEVICE_COUNT IS 0");
          strcpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"N/A");   
     }else{
		SLAVE_COUNT = TEMP_DEVICE_COUNT; 
		strcpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_RTU"); 
		 }


   if(SLAVE_COUNT > 0 && SLAVE_DEVICE == NULL ){
	 
	  SLAVE_DEVICE = malloc(SLAVE_COUNT * sizeof(SLAVE_DEVICE_STRUCT));
     if (SLAVE_DEVICE == NULL){
		ESP_LOGE("Parse_SLAVE_Configuration","SLAVE_DEVICE ERROR MEMORY ALLOCATION ERROR");
        if(json){cJSON_Delete(json);}
        return ESP_FAIL ;
       }
       
      memset(SLAVE_DEVICE,0, SLAVE_COUNT * sizeof(SLAVE_DEVICE_STRUCT));   
  
    }else if(SLAVE_COUNT > 0 && SLAVE_DEVICE != NULL){ 
		
		void *new_ptr = realloc(SLAVE_DEVICE, SLAVE_COUNT * sizeof(SLAVE_DEVICE_STRUCT));
	   if (new_ptr == NULL){
		ESP_LOGE("Parse_SLAVE_Configuration","SLAVE_DEVICE ERROR MEMORY RE-ALLOCATION ERROR");
        if(json){cJSON_Delete(json);}
        return ESP_FAIL;}
        
        ESP_LOGI("Parse_SLAVE_Configuration","SLAVE_DEVICE MEMORY RE-ALLOCATION SUCCESSFULL");
           SLAVE_DEVICE = new_ptr;
           
           
   }
    
  
      SETTING_PARAMETER_READ_MEMORY_CLEAR_FUNC(0);
     
     SLAVE_DEVICE_COUNT = SLAVE_COUNT;  
  
	SLAVE_DEVICE[0].SLAVE_ID      =  0;
    SLAVE_DEVICE[0].CHANNEL_COUNT =  0;
    SLAVE_DEVICE[0].STORAGE_COUNT =  0;
    
    strcpy(SLAVE_DEVICE[0].SLAVE_TYPE_STR,"PID");  
    strcpy(SLAVE_DEVICE[0].SLAVE_NAME,"NOT CONFIGURED");
    strcpy(SLAVE_DEVICE[0].BATCH_STATE.SLAVE_BATCH_ID,"NOT CONFIGURED");
    strcpy(SLAVE_DEVICE[0].COMPANY_MAKE,"N/A");
    strcpy(SLAVE_DEVICE[0].MAKE_MODEL,"N/A");
	strncpy(SLAVE_DEVICE[0].PROTOCOL,DEVICE_LOGGER.AUTOMATION_PROTOCOL,sizeof(SLAVE_DEVICE[0].PROTOCOL)); // IMP FOR EMPTY DEVICE 
		
	  
	  
      temp = cJSON_GetObjectItem(SLAVE_CONFIGURATION_OBJ ,"SLAVE_MAIN_FOLDER_NAME");
      if (temp && cJSON_IsString(temp)){
		  
          strncpy(DEVICE_LOGGER.SLAVE_FOLDER_NAME,  temp->valuestring, sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME));
          DEVICE_LOGGER.SLAVE_FOLDER_NAME[sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME) - 1] = '\0';  // ensure null-termination
      }else{
		  
           strncpy(DEVICE_LOGGER.SLAVE_FOLDER_NAME,"DEFAULT_FOLDER", sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME));
           }
           
           
    cJSON *slave_devices_obj = cJSON_GetObjectItem(SLAVE_CONFIGURATION_OBJ, "SLAVE_DEVICES");
    if(slave_devices_obj == NULL || !cJSON_IsObject(slave_devices_obj)){
		 ESP_LOGE("Parse_SLAVE_Configuration","ERROR SLAVE_DEVICESobj NULL");
         if(json){cJSON_Delete(json);}
        return ESP_FAIL;
    }
    
    
      for (uint8_t i = 0; i < SLAVE_COUNT; i++){
		
        snprintf(key, sizeof(key),"SLAVE_%d", i + 1);
        cJSON *slave_obj = cJSON_GetObjectItem(slave_devices_obj, key);
        if(slave_obj == NULL){
			ESP_LOGE("Parse_SLAVE_Configuration"," ERROR slave_obj NULL");
	        continue;
        }
        
       strncpy(SLAVE_DEVICE[i].PROTOCOL,DEVICE_LOGGER.AUTOMATION_PROTOCOL,sizeof(SLAVE_DEVICE[i].PROTOCOL)); // IMP FOR EMPTY DEVICE 
       
       
        temp = cJSON_GetObjectItem(slave_obj, "SLAVE_ID");
        if (temp && cJSON_IsNumber(temp)) {
            SLAVE_DEVICE[i].SLAVE_ID = cJSON_GetNumberValue(temp);
        } else {
            SLAVE_DEVICE[i].SLAVE_ID = 0x00; // Invalid ID
        }
        
  
        
        temp = cJSON_GetObjectItem(slave_obj, "CONTROLLER_PIN");
        if (temp && cJSON_IsString(temp)) {
			strncpy(SLAVE_DEVICE[i].ALARM_OUTPUT_PIN_STR,temp->valuestring, sizeof(SLAVE_DEVICE[i].ALARM_OUTPUT_PIN_STR));
         }else{
			  // snprintf(key, sizeof(key),"C%d", i + 1);
               strncpy(SLAVE_DEVICE[i].ALARM_OUTPUT_PIN_STR,"NONE", sizeof(SLAVE_DEVICE[i].ALARM_OUTPUT_PIN_STR));
     
               }
        
        
        temp = cJSON_GetObjectItem(slave_obj, "SLAVE_NAME");
        if (temp && cJSON_IsString(temp)) {
			strncpy(SLAVE_DEVICE[i].SLAVE_NAME,temp->valuestring, sizeof(SLAVE_DEVICE[i].SLAVE_NAME));
         }else{
            //strncpy(SLAVE_DEVICE[i].SLAVE_NAME,"--", sizeof(SLAVE_DEVICE[i].SLAVE_NAME));
              }
        
     
        temp = cJSON_GetObjectItem(slave_obj, "MAKE");
        if (temp && cJSON_IsString(temp)) {
            strncpy(SLAVE_DEVICE[i].COMPANY_MAKE, temp->valuestring, sizeof(SLAVE_DEVICE[i].COMPANY_MAKE));
        }else{
            //strncpy(SLAVE_DEVICE[i].COMPANY_MAKE,"---",sizeof(SLAVE_DEVICE[i].COMPANY_MAKE));
        }

                    
        temp = cJSON_GetObjectItem(slave_obj, "MODEL");
        if (temp && cJSON_IsString(temp)) {
            strncpy(SLAVE_DEVICE[i].MAKE_MODEL, temp->valuestring, sizeof(SLAVE_DEVICE[i].MAKE_MODEL));
        }else{
           // strncpy(SLAVE_DEVICE[i].MAKE_MODEL,"---", sizeof(SLAVE_DEVICE[i].MAKE_MODEL));
        }

     
  
       if(strcmp(SLAVE_DEVICE[i].COMPANY_MAKE,"OTHERS")== 0 ){
		 
	    err = PARSE_OTHERS_CONFIGURATION(slave_obj,i);
        if (err != ESP_OK){
			    ESP_LOGE("SLAVE_DEVICE CONFIG", "PARSE_OTHERS_CONFIGURATION FAILED");
			       if(json){ cJSON_Delete(json); }
			       return ESP_FAIL;
		   }
       
      }else if(strcmp(SLAVE_DEVICE[i].COMPANY_MAKE,"SIREN_SYSTEM")== 0 ){
		  
		  
		 err =  PARSE_SIREN_SYSTEM_CONFIGURATION(slave_obj,i);
		   if (err != ESP_OK){
			    ESP_LOGE("SLAVE_DEVICE CONFIG", "PARSE_SIREN_SYSTEM_CONFIGURATION FAILED");
			       if(json){ cJSON_Delete(json); }
			       return ESP_FAIL;
		   }
	  }

    }
    
    if(json){ cJSON_Delete(json); }
 


INITIALIZE__EMPTY_PID(); /// CLEAN BEFORE RE - ALLOCATE SLAVE  ++/-- SLAVE_DEVICE_COUNT CLEAN OLD SLAVE_DEVICE_COUNT

ESP_LOGI("SLAVE_DEVICE","SLAVE_DEVICE_FOLDER_NAME:%s",DEVICE_LOGGER.SLAVE_FOLDER_NAME);


  if(PRINT_DEBUG ){
	  
  for (int i = 0; i < SLAVE_DEVICE_COUNT; i++){
        ESP_LOGI("SLAVE_DEVICE", "Device_%d:", i + 1);
        ESP_LOGI("SLAVE_DEVICE", "Name: %s", SLAVE_DEVICE[i].SLAVE_NAME);
        ESP_LOGI("SLAVE_DEVICE", "ID: %d", SLAVE_DEVICE[i].SLAVE_ID);
        ESP_LOGI("SLAVE_DEVICE", "Company Make: %s", SLAVE_DEVICE[i].COMPANY_MAKE);
        ESP_LOGI("SLAVE_DEVICE", "Model: %s", SLAVE_DEVICE[i].MAKE_MODEL);
        ESP_LOGI("SLAVE_DEVICE", "Protocol: %s", SLAVE_DEVICE[i].PROTOCOL);
        ESP_LOGI("SLAVE_DEVICE", "Storage Count: %d", SLAVE_DEVICE[i].STORAGE_COUNT);
        
        ESP_LOGI("SLAVE_DEVICE", "Channel Count: %d", SLAVE_DEVICE[i].CHANNEL_COUNT);
        
    if(SLAVE_DEVICE[i].CHANNEL_COUNT > 0 && strcmp(SLAVE_DEVICE[i].COMPANY_MAKE,"OTHERS")==0 &&  SLAVE_DEVICE[i].OTHER_CHANNEL != NULL){
   
    for (int j = 0; j <  SLAVE_DEVICE[i].CHANNEL_COUNT; j++){
		
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_%d:\n", j + 1);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_NAME: %s\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_NAME);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_ADDRESS_TYPE: %d\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_ADDRESS_TYPE);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_ADDRESS: %s\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_ADDRESS);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_REGISTER_TYPE: %d\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_REGISTER_TYPE);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_REGISTER_FUNCTION: %d\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_REGISTER_FUNCTION);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_SCALING_DECIMAL: %d\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_SCALING_DECIMAL);
      ESP_LOGI("SLAVE_DEVICE_CHANNEL","   CHANNEL_UNIT: %s\n", SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_UNIT);
            
              }
            }
          }
       }

return ESP_OK;


 }



 esp_err_t SLAVE_CONFIGURATION_DATA_handler(httpd_req_t *req){


     ESP_LOGI("SLAVE_CONFIGURATION_DATA_handler","=============SLAVE_CONFIGURATION_DATA_handler ===========================");
     REQUEST_HEADER(req);
   
     httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
     httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
     httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
 
  if (req->method == HTTP_POST){
	
      ESP_LOGI("SLAVE_CONFIGURATION_DATA_handler","SLAVE_CONFIGURATION_DATA  POST  REQUEST REQUEST");
      
        if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
	    ESP_LOGI("DEVICE_LOGGER_DATA_handler" ,"POST Data: %s\n", HTTP_POST_CONTENT);
		      
		  uint16_t HTTP_POST_CONTENT_LEN = strlen(HTTP_POST_CONTENT) ;
		 
		  if(HTTP_POST_CONTENT_LEN  <= 0 ){ 
			  ESP_LOGE("SLAVE_CONFIGURATION_DATA_handler", "HTTP_POST_CONTENT_LEN INVALID");
			  if(HTTP_POST_CONTENT){free(HTTP_POST_CONTENT); HTTP_POST_CONTENT = NULL;}
              httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "POST CONTENT INVALID");
              return ESP_FAIL;
			 
			   }
			   
	    NVS_CLEAR_NAMESPACE("SLAVE_CONF_NVS");
	    vTaskDelay(pdMS_TO_TICKS(100));
	    
       // err = STORE_JSON_BODY_TO_NVS("SLAVE_CONF_NVS", "LEN_NVS", "CONTENT_NVS", req->content_len, HTTP_POST_CONTENT, NULL); 
          err = STORE_BLOB_TO_NVS("SLAVE_CONF_NVS", "CONTENT_NVS", HTTP_POST_CONTENT,HTTP_POST_CONTENT_LEN + 1);
          if(err != ESP_OK){
		       if(HTTP_POST_CONTENT){
                free(HTTP_POST_CONTENT);
                HTTP_POST_CONTENT = NULL;
                }
             
            ESP_LOGE("SLAVE_CONFIGURATION_DATA_handler", "Failed to store data to NVS");
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "FAILED TO STORE CONFIGURATION");
            return ESP_FAIL;
        }
    
      SETTING_TRANSMISSION_STATUS_FLAG = false;
	  MQTT_REPORT_TASK_FLAG  = false;
	  
	  vTaskDelay(pdMS_TO_TICKS(100));
	  
	   err = Parse_SLAVE_Configuration(HTTP_POST_CONTENT, req);
       if(err == ESP_OK){
       NVS_CLEAR_NAMESPACE("SOFT_ALARM_NVS");
       NVS_CLEAR_NAMESPACE("BATCH_NVS"); 
       NVS_CLEAR_NAMESPACE( "SV_POINT_NVS"); 
       NVS_CLEAR_NAMESPACE( "pid_profile"); 
       }
      

        if(HTTP_POST_CONTENT){
          free(HTTP_POST_CONTENT);
          HTTP_POST_CONTENT = NULL;
         }
         
         } 
         
         char *TEMP_DATA = NULL;
         cJSON * root = DCN_INFORMATION_GET_HANDLER();
        if(root){
        TEMP_DATA = cJSON_PrintUnformatted(root);
        cJSON_Delete(root);
        }
        
        
         if(TEMP_DATA){
			   httpd_resp_set_type(req, "application/json");
			   httpd_resp_send(req,TEMP_DATA, HTTPD_RESP_USE_STRLEN);
         }else{ 
			httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SERVER ISSUE");
            SETTING_TRANSMISSION_STATUS_FLAG = true;
            MQTT_REPORT_TASK_FLAG  = true;
           return ESP_FAIL;}
       
      
       if(TEMP_DATA ){
        free(TEMP_DATA);
        TEMP_DATA = NULL;
        }
        
        if(strlen(SBC_IP) > 12 && MQTT_CONNECTED_FLAG){
            SEND_DCN_INFO_SBC(SBC_IP, false);
          }
        
  
  SETTING_TRANSMISSION_STATUS_FLAG = true;
   MQTT_REPORT_TASK_FLAG  = true;
   
    
    
     }else if(req->method == HTTP_GET){

    ESP_LOGI("SLAVE_CONFIGURATION_DATA_handler","===SLAVE_CONFIGURATION_DATA  GET REQUEST REQUEST======");

	 char *JSON_BODY_NVS_CONTENT = NULL;
	 	
	 	if(JSON_BODY_NVS_CONTENT){
                free(JSON_BODY_NVS_CONTENT);
                JSON_BODY_NVS_CONTENT = NULL;
                }  
                
      JSON_BODY_NVS_CONTENT = malloc(8000);
      if(JSON_BODY_NVS_CONTENT == NULL){
        ESP_LOGE("CONFIG", "7 KB heap allocation failed");
        return ESP_FAIL;;
    }
    
          err = READ_BLOB_TO_NVS("SLAVE_CONF_NVS", "CONTENT_NVS", JSON_BODY_NVS_CONTENT, 0);
	//err = READ_BLOB_TO_NVS("SLAVE_CONF_NVS", "CONTENT_NVS", &JSON_BODY_NVS_CONTENT, 0);
	
   // err = READ_JSON_BODY_FROM_NVS("SLAVE_CONF_NVS", "LEN_NVS", "CONTENT_NVS", &JSON_BODY_NVS_CONTENT, NULL);
    if (err != ESP_OK){
			
            ESP_LOGE("SLAVE_CONFIGURATION_DATA_handler", "Failed to read JSON body from NVS");
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "FAILED TO OPEN STORAGE FILE");
            return ESP_FAIL;
        }
            if (JSON_BODY_NVS_CONTENT == NULL || strlen(JSON_BODY_NVS_CONTENT) == 0){		 
			 httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "DEVICE NOT CONFIGURARED");
		   }else{
			    ESP_LOGI("SLAVE_CONFIGURATION_DATA_handler", "READ NVS JSON: %s",JSON_BODY_NVS_CONTENT);
	            httpd_resp_set_type(req, "application/json");
	         	httpd_resp_send(req,JSON_BODY_NVS_CONTENT, HTTPD_RESP_USE_STRLEN);
	         	
	         	}
	         	
	       	if(JSON_BODY_NVS_CONTENT){
                free(JSON_BODY_NVS_CONTENT);
                JSON_BODY_NVS_CONTENT = NULL;
                }  
 
 
 }else{
            httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
             return ESP_FAIL;
        }



   return ESP_OK;

 } 



/*typedef struct{

     char       SLAVE_BATCH_STATE[20];
     char      SLAVE_BATCH_STATUS[20];
     char      SLAVE_BATCH_ID[32];
     uint8_t   BATCH_CURRENT_STEP;
     bool      BATCH_IS_RUNNING_FLAG;
     time_t    START_BATCH_TIME;
     time_t    END_BATCH_TIME;
     time_t    LAST_BATCH_TIME;
     char      PRODUCT_NAME[15];
     char      PRODUCT_CODE[15];
     bool      BATCH_ID_FILE_WRITE_SET_FLAG;
     char      BATCH_ACTION[15];
     SENSORS_DATA_STRUCT BATCH_STATE_PARAMETER;

}BATCH_STATE_STRUCT;*/


  
   
 esp_err_t BATCH_CONFIGURATION_NVS(const char* BATCH_NVS_STATE , uint8_t SLAVE_COUNT ){ 


   char SLAVE_KEY[16]; 
  
    sprintf(SLAVE_KEY, "SLAVE_%d", SLAVE_COUNT + 1);
    
    if(strcmp(BATCH_NVS_STATE,"BATCH_SAVE") == 0){
		
         SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.LAST_BATCH_TIME = CURRENT_TIME;
       
    if(strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"RUNNING") == 0 || strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"START") == 0 ){  

		 SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG = true;
	
	}else if( strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"COMPLETE") == 0 || strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"END") == 0  ){
	
	    SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG = false;
	    
	
	}else if( strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"PAUSE") == 0 || strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"RESUME") == 0 ){

      	SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG = true;

	
	}else if( strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"AVAILABLE") == 0 || strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"INITIALIZING") == 0 ){
	
	 SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG = false;
	 SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;
	
	}else{
	   
	    //ESP_LOGI("BATCH_CONFIGURATION_NVS","CURRENT_TIME :         %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME,10));
	    strncpy(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE, "AVAILABLE", sizeof(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
		
		SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG = false;
	    SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;
		
	}

     err = STORE_BLOB_TO_NVS("BATCH_NVS", SLAVE_KEY, &SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE, sizeof(BATCH_STATE_STRUCT));   
       
        if( strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"COMPLETE") == 0 || strcmp(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,"END") == 0  ){
			  //strncpy(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_ID,"N/A", sizeof(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_ID)); 
              strncpy(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE, "AVAILABLE", sizeof(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE) - 1); 
              
           }  // AFTER SAVE THEN END THE PROCESS 
    
    
  }else if(strcmp(BATCH_NVS_STATE,"BATCH_READ") == 0){
	  
    size_t len = sizeof(BATCH_STATE_STRUCT);
    err =  READ_BLOB_TO_NVS("BATCH_NVS", SLAVE_KEY, &SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE, len);
    
          printf("BATCH_CONFIGURATION_NVS || device---[%d]%s = BATCH_NAME: %s || BATCH_STATE/ACTION  %s[%d]/%s || BATCH_SETTING_WRITE_DONE_FLAG:[%d] ",
          SLAVE_COUNT + 1,
          SLAVE_DEVICE[SLAVE_COUNT].SLAVE_NAME ,
          SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_ID,
          SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE,
          SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG,
          SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_ACTION,
          SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_SETTING_WRITE_DONE_FLAG
          );
          
		    ESP_LOGI("BATCH_CONFIGURATION_NVS","CURRENT_TIME :         %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME,10));
		    ESP_LOGI("BATCH_CONFIGURATION_NVS","CURRENT_TIME :         %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME,10));
		    ESP_LOGI("BATCH_CONFIGURATION_NVS","START_BATCH_TIME :     %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.START_BATCH_TIME ,10));
            ESP_LOGI("BATCH_CONFIGURATION_NVS","LAST_TIME_FILE_STAMP : %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_COUNT].LAST_TIME_FILE_STAMP,10));
            ESP_LOGI("BATCH_CONFIGURATION_NVS","END_BATCH_TIME :     %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.END_BATCH_TIME ,10));
            
    if(err == ESP_OK && SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_IS_RUNNING_FLAG == true ){  
		  
		    
          // ESP_LOGI("BATCH_CONFIGURATION_NVS", "P1: %s", SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1);
         //  ESP_LOGI("BATCH_CONFIGURATION_NVS", "P2: %s", SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_2);
         //  ESP_LOGI("BATCH_CONFIGURATION_NVS", "P3: %s", SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_3);
 
 
	    if (strcmp(SLAVE_DEVICE[SLAVE_COUNT].SLAVE_TYPE_STR, "PID") == 0 && strcmp(SLAVE_DEVICE[SLAVE_COUNT].COMPANY_MAKE, "AUTONICS") == 0){
             CHECK_PROFILE_NVS_RUNNING_BATCH(SLAVE_COUNT);
        }
	 
	
	}else{
		
		strncpy(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE, "AVAILABLE", sizeof(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
		
		  if (strcmp(SLAVE_DEVICE[SLAVE_COUNT].SLAVE_TYPE_STR, "PID") == 0 && strcmp(SLAVE_DEVICE[SLAVE_COUNT].COMPANY_MAKE, "AUTONICS") == 0){
             CHECK_PROFILE_NVS_RUNNING_BATCH(SLAVE_COUNT);
          }
        
	    strncpy(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_ID,"N/A", sizeof(SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.SLAVE_BATCH_ID)); 
		SLAVE_DEVICE[SLAVE_COUNT].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;
		
     	}
 
    
 
   }else{
	   
   ESP_LOGE("BATCH_CONFIGURATION_NVS","BATCH_NVS_STATE ERROR %s",BATCH_NVS_STATE);
   return ESP_FAIL;
         
        }
        
return ESP_OK;

}



/*void READ_SLAVE_BATCH_ID_NVS(){
	
    esp_err_t err = nvs_open("SOFT_ALARM_NVS", NVS_READWRITE, &NVS_SOFT_SETTING_HANDLE);
    if (err != ESP_OK){
         ESP_LOGE("READ_SLAVE_BATCH_ID_NVS","Error (%s) opening SOFT_ALARM_NVS SLAVE_BATCH_ structure read handle!\n", esp_err_to_name(err));
        return;
    }
    char key[16];
    size_t required_size =0;
    
    for (uint8_t SLAVE_NO_COUNT = 0; SLAVE_NO_COUNT < SLAVE_DEVICE_COUNT; SLAVE_NO_COUNT++){
		
        snprintf(key, sizeof(key), "SLAVE_BATCH_%d", SLAVE_NO_COUNT);
        required_size = sizeof(SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.SLAVE_BATCH_ID);
        err = nvs_get_str(NVS_SOFT_SETTING_HANDLE, key, SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.SLAVE_BATCH_ID, &required_size);
        if(err == ESP_OK){
         ESP_LOGI("READ_SLAVE_BATCH_ID_NVS","NVS SLAVE[%d]_BATCH_ID : %s", SLAVE_NO_COUNT,SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.SLAVE_BATCH_ID );
          
          snprintf(key, sizeof(key), "B_CODE_%d", SLAVE_NO_COUNT);
        required_size = sizeof(SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_CODE);
        err = nvs_get_str(NVS_SOFT_SETTING_HANDLE, key, SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_CODE, &required_size);
        if(err == ESP_OK){
         ESP_LOGI("READ_SLAVE_BATCH_ID_NVS","NVS SLAVE[%d]_BATCH_ID : %s", SLAVE_NO_COUNT,SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_CODE );
          
          } 
          
           snprintf(key, sizeof(key), "B_PRODUCT_%d", SLAVE_NO_COUNT);
        required_size = sizeof(SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_NAME);
        err = nvs_get_str(NVS_SOFT_SETTING_HANDLE, key, SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_NAME, &required_size);
        if(err == ESP_OK){
         ESP_LOGI("READ_SLAVE_BATCH_ID_NVS","NVS SLAVE[%d]_BATCH_ID : %s", SLAVE_NO_COUNT,SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.PRODUCT_NAME );
          
          } 
           
          
          
        snprintf(key, sizeof(key), "BATCH_SCAN_%d" , SLAVE_NO_COUNT);
        err = nvs_get_u16(NVS_SOFT_SETTING_HANDLE,key ,  &SLAVE_DEVICE[SLAVE_NO_COUNT].STORAGE_LOG_SCAN_RATE);
        if(err != ESP_OK){
               ESP_LOGE("READ_SLAVE_BATCH_ID_NVS","ERROR DEFAULT STORAGE_LOG_SCAN_RATE");
               SLAVE_DEVICE[SLAVE_NO_COUNT].STORAGE_LOG_SCAN_RATE = DEVICE_LOGGER.AUTOMATION_STORAGE_RATE;
            }  
            
            
             
        
        snprintf(key, sizeof(key), "BATCH_TIME_%d", SLAVE_NO_COUNT);
        err =  nvs_get_u64(NVS_SOFT_SETTING_HANDLE, key, (uint64_t*)&SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME);
         if(err != ESP_OK){
		    ESP_LOGE("READ_SLAVE_BATCH_ID_NVS","ERROR DEFAULT CURRENT_TIME_REPORT  SET");
            SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME = 0;
         }
            //NO NEED NEXT boundary
		  //time_t next_boundary = ((SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME /SLAVE_DEVICE[SLAVE_NO_COUNT].STORAGE_LOG_SCAN_RATE ) + 1) * SLAVE_DEVICE[SLAVE_NO_COUNT].STORAGE_LOG_SCAN_RATE ;
		 // ESP_LOGW("READ_SLAVE_BATCH_ID_NVS", "Slave %d first sync scheduled at RATE %d // %llu = %llu", SLAVE_NO_COUNT , SLAVE_DEVICE[SLAVE_NO_COUNT].STORAGE_LOG_SCAN_RATE  ,SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME ,next_boundary);
		 
		  SLAVE_DEVICE[SLAVE_NO_COUNT].LAST_TIME_FILE_STAMP = SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME;
		  ESP_LOGI("SLAVE_BATCH_ID","CURRENT_TIME :         %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME,10));
		  ESP_LOGI("SLAVE_BATCH_ID","START_BATCH_TIME :     %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO_COUNT].BATCH_STATE.START_BATCH_TIME ,10));
          ESP_LOGI("SLAVE_BATCH_ID","LAST_TIME_FILE_STAMP : %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO_COUNT].LAST_TIME_FILE_STAMP,10));
    
        }
        
       vTaskDelay(2 / portTICK_PERIOD_MS);
    }//FOR

    // Close the NVS handle
    nvs_close(NVS_SOFT_SETTING_HANDLE);
    
   
       
}*/

/* BATCH_CONFIGURATION_handler: POST Data: {"DCN-260407-21000501":{"SLAVE_COUNT":1,"SLAVE_1":{"SLAVE_NO":5,"SLAVE_ID":7,"SLAVE_MAKE":"AUTONICS","SLAVE_MODEL":"TK4S","LOCAL_DATE":"24 Jul 2026","LOCAL_TIME":"3:45 PM","SLAVE_BATCH_ID":"vvv234","PRODUCT_NAME":"---","PRODUCT_CODE":"1234","REPORT_SCAN_RATE":15,"BATCH_START_TIME":"2026-07-24T15:44:00","SV_PASSWORD":"Basic dXNlcjpFTUVSVEVDSEBXREw=","BATCH_ACTION":"START","SET_VALUE":45,"END_PROCESS_DELAY":300,"PROFILE_TIME_UP":60,"PROFILE_STATUS
":true,"PROFILE":{"STEPS":[{"SV":45,"DELAY":120},{"SV":50,"DELAY":120}],"STEP_COUNT":2},"PARAMETER_COUNT":6}}}*/


/* BATCH_CONFIGURATION_handler: RESPOND_STATUS_STATUS_CONTENT {"DCN-260407-21000501":{"PID-4":{"BATCH_ACTION":{"PARAMETER_NAME":"START","UPDATED_VALUE":"START","STATUS":"SUCCESSFUL","REASON":"---"},"BATCH_ID":{"PARAMETER_NAME":"SLAVE_BATCH_ID","UPDATED_VALUE":"vvv234","STATUS":"SUCCESSFUL","REASON":"---"},"PROFILE":{"PARAMETER_NAME":"PROFILE","UPDATED_VALUE":"CONFIGURED","STATUS":"--","REASON":"--"}}}}
 */
 esp_err_t BATCH_CONFIGURATION_FUNCTION(const char*content){ 
	
    START_PROFILE_TASK = false;
    uint8_t   SLAVE_NO =  0;
    char      *SV_PASSWORD = NULL;
    char      *auth_credentials = NULL;
    cJSON     *temp;
    uint8_t   AVA_SLAVE_COUNT =0;
    uint8_t RESULT_COUNT = 0; 
    char SLAVE_KEY[15];   
   
   
    RESPOND_STATUS_STATUS_CONTENT = (char*)malloc(60);
    if(RESPOND_STATUS_STATUS_CONTENT == NULL){
	ESP_LOGE("BATCH_CONFIGURATION_FUNCTION","Memory allocation failed for RESPOND_STATUS_STATUS_CONTENT");
     return ESP_ERR_NO_MEM;
    }
   
    cJSON *Root = cJSON_Parse(content);
    if (Root  == NULL) {
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "Error parsing JSON Invalid JSON");
        if(Root) cJSON_Delete(Root);
        strcpy(RESPOND_STATUS_STATUS_CONTENT,"JSON_INVALID");
        return ESP_FAIL;
    }
    
    cJSON *DCN_NAME  = cJSON_GetObjectItem(Root , DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
     if (DCN_NAME  == NULL){
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "Error parsing JSON MISSING DCN NAME INVALID JSON");
        strcpy(RESPOND_STATUS_STATUS_CONTENT,"AUTOMATION_DEVICE_NAME_INVALID");
       if (Root) cJSON_Delete(Root);
       
          return ESP_FAIL;
      }
   
   
      temp = cJSON_GetObjectItem(DCN_NAME, "SLAVE_COUNT");
      if(temp && cJSON_IsNumber(temp)){
          AVA_SLAVE_COUNT = cJSON_GetNumberValue(temp);
       }else  if(temp && cJSON_IsString(temp)){
          AVA_SLAVE_COUNT = atoi(temp->valuestring);  
 
       }else{
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING or invalid SET_VALUE_COUNT");
        if(Root) cJSON_Delete(Root);
         strcpy(RESPOND_STATUS_STATUS_CONTENT,"MISSING_SLAVE_COUNT");
        return ESP_FAIL; 
       }
      
        if(AVA_SLAVE_COUNT > SLAVE_DEVICE_COUNT ){
		   ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "SLAVE_COUNT > SLAVE_DEVICE_COUNT");
		   if (Root) cJSON_Delete(Root);
		  strcpy(RESPOND_STATUS_STATUS_CONTENT,"SLAVE_COUNT LIMIT ERROR");
           return ESP_FAIL;}
     
     
     
   RESPOND_STATUS_STRUCT *RESPONSE_STATUS = NULL;
   RESPONSE_STATUS = malloc( AVA_SLAVE_COUNT *sizeof(RESPOND_STATUS_STRUCT));
   if(RESPONSE_STATUS == NULL){
      ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "RESPONSE_STATUS  memory Failed to allocate");
      if(Root) cJSON_Delete(Root);
        strcpy(RESPOND_STATUS_STATUS_CONTENT,"MEMORY ERROR");
       return ESP_FAIL;
    }memset(RESPONSE_STATUS,0,AVA_SLAVE_COUNT *sizeof(RESPOND_STATUS_STRUCT)); 
   
    
  printf("BATCH_CONFIGURATION_FUNCTION : ------- SETTING_TRANSMISSION_STATUS and MQTT TASK :  BLOCK  AVA_SLAVE_COUNT : %d \n",AVA_SLAVE_COUNT);  
  MQTT_REPORT_TASK_FLAG = false;
  SETTING_TRANSMISSION_STATUS_FLAG = false;
  vTaskDelay(100 / portTICK_PERIOD_MS); 

  for(uint8_t SLAVE_COUNT = 0; SLAVE_COUNT < AVA_SLAVE_COUNT ; SLAVE_COUNT++){
    

    RESULT_COUNT =0; // IMPT
    sprintf(SLAVE_KEY, "SLAVE_%d", SLAVE_COUNT + 1);

    cJSON *SET_VALUE = cJSON_GetObjectItem(DCN_NAME, SLAVE_KEY);
    if (SET_VALUE == NULL) {
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING SLAVE_KEY: %s", SLAVE_KEY);
        if (Root) cJSON_Delete(Root);
        if(RESPONSE_STATUS!=NULL){
        free(RESPONSE_STATUS);
        RESPONSE_STATUS=NULL;
       }
        MQTT_REPORT_TASK_FLAG = true;
       SETTING_TRANSMISSION_STATUS_FLAG = true;
       strcpy(RESPOND_STATUS_STATUS_CONTENT,"SLAVE_KEY ERROR");
        return ESP_FAIL;
        //  goto cleanup;
    }
    
    temp = cJSON_GetObjectItem(SET_VALUE, "SLAVE_NO");
    if (temp && cJSON_IsNumber(temp)){
        SLAVE_NO = cJSON_GetNumberValue(temp);
     }else  if(temp && cJSON_IsString(temp)){
          SLAVE_NO = atoi(temp->valuestring);  
    }else{
		
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING  or INVALID SLAVE_NO");
        if (Root) cJSON_Delete(Root);
        if(RESPONSE_STATUS!=NULL){
         free(RESPONSE_STATUS);
         RESPONSE_STATUS=NULL;
        }
        MQTT_REPORT_TASK_FLAG = true;
        SETTING_TRANSMISSION_STATUS_FLAG = true;
         strcpy(RESPOND_STATUS_STATUS_CONTENT,"SLAVE_NO ERROR");
        return ESP_FAIL;
        //  goto cleanup;
    }
    
    
      if (SLAVE_NO - 1 > SLAVE_DEVICE_COUNT){
         ESP_LOGE("BATCH_CONFIGURATION_FUNCTION","INVALID SLAVE_NO/AVA_SLAVE_COUNT : %d /%d ", SLAVE_NO - 1 ,AVA_SLAVE_COUNT );
      //  RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
       // goto cleanup;
        if (Root) cJSON_Delete(Root);
        if(RESPONSE_STATUS!=NULL){
         free(RESPONSE_STATUS);
         RESPONSE_STATUS=NULL;
        }
        MQTT_REPORT_TASK_FLAG = true;
        SETTING_TRANSMISSION_STATUS_FLAG = true;
         strcpy(RESPOND_STATUS_STATUS_CONTENT,"SLAVE_NO INVALID");
        return ESP_FAIL;
     }
    
    
    strncpy(RESPONSE_STATUS[SLAVE_COUNT].SLAVE_NAME, SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME,sizeof(RESPONSE_STATUS[SLAVE_COUNT].SLAVE_NAME));
     RESPONSE_STATUS[SLAVE_COUNT].RESULT_ALLOCATED = true;
     RESPONSE_STATUS[SLAVE_COUNT].MAX_RESULT_COUNT = 5; 
     RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = 0;
      
      printf("BATCH_CONFIGURATION_FUNCTION 1==========RESULT_COUNT[%d/%d]:%s  %d/%d============================= \n",SLAVE_NO - 1,SLAVE_COUNT + 1,RESPONSE_STATUS[SLAVE_COUNT].SLAVE_NAME, RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT,RESPONSE_STATUS[SLAVE_COUNT].MAX_RESULT_COUNT);

    //  if( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT != NULL ){free(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT); RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT  = NULL;}
        //if(!RESPONSE_STATUS[SLAVE_COUNT]){continue; }
  
  
      RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT = malloc(RESPONSE_STATUS[SLAVE_COUNT].MAX_RESULT_COUNT  * sizeof(STATUS_STRUCT));
      if(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT == NULL){
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "FAILED TO ALLOCATE MEMORY FOR RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT");
         if (Root) cJSON_Delete(Root);
         if(RESPONSE_STATUS!=NULL){
         free(RESPONSE_STATUS);
         RESPONSE_STATUS=NULL;
        }
        
         MQTT_REPORT_TASK_FLAG = true;
        SETTING_TRANSMISSION_STATUS_FLAG = true;
        strcpy(RESPOND_STATUS_STATUS_CONTENT,"MEMORY ERROR");
        return ESP_FAIL;
     //  goto cleanup;
      }
     
     for (uint8_t j = 0; j < RESPONSE_STATUS[SLAVE_COUNT].MAX_RESULT_COUNT; j++){
		 
        strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].PARAMETER_NAME, "--",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].PARAMETER_NAME));
        strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].ADDRESS_KEY,    "--",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].ADDRESS_KEY));
        strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].UPDATED_VALUE,  "--",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].UPDATED_VALUE));
        strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].STATUS,         "--",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].STATUS));
        strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].REASON,         "--",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[j].REASON));
       }
    
    
    temp = cJSON_GetObjectItem(SET_VALUE, "SV_PASSWORD");
    if(temp && cJSON_IsString(temp)){
		SV_PASSWORD = NULL;
        SV_PASSWORD = strdup(temp->valuestring); 
        if(!SV_PASSWORD){
            ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "FAILED TO ALLOCATE MEMORY for SV_PASSWORD");
            RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
            goto cleanup; }
            
            
    }else{ 
		 RESULT_COUNT++;
         ESP_LOGE("SET_VALUE_BUTTON_FUNCTION", "MISSING or INVALID SV_PASSWORD");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME, "PASSWORD");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY,"PASSWORD");
		 strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"INVALID PASSWORD",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
         goto cleanup;
         }

    auth_credentials = http_auth_basic("user", SV_AUTH_PASSWORD);
    if(!auth_credentials){
        ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "Failed to generate basic auth credentials");
        RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
        goto cleanup;
    }
    
     if(strncmp(auth_credentials, SV_PASSWORD, strlen(SV_PASSWORD)) != 0){
		  ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "INVALID PASSWORD %s",SV_PASSWORD );  
		 RESULT_COUNT++;
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME,"PASSWORD");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY,"PASSWORD"   );
          strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].UPDATED_VALUE, "--");
	     strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED"         ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"INVALID PASSWORD",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
         continue;
        // goto cleanup;
        }
        
        
        
        if( SLAVE_DEVICE_COUNT == 0  ){ //|| strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0
        
         ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "INVALID BATCH_CONFIGURATION : %s--%s[%d]--%s",SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME ,SLAVE_DEVICE[SLAVE_NO - 1].INITIAL_DEVICE_READ_FLAG,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE );  
         RESULT_COUNT++;
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME);
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY, "DEVICE");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].UPDATED_VALUE, "SLAVE_DEVICE");
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"CONFIG_ERROR",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
		 RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
		  goto cleanup; 
		 
       }
   
       
       
       
       
        temp = cJSON_GetObjectItem(SET_VALUE, "BATCH_ACTION");
       if(temp && cJSON_IsString(temp)){
		 strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION, temp->valuestring, sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION));  
   
       }else{  
		  
		
         ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING or INVALID BATCH_ACTION");
         RESULT_COUNT++;
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME, "BATCH_ID");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY,"BATCH_ACTION");
		 strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"MISSISNG BATCH_ACTION",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
         goto cleanup;   }
 


   if( strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,"RESET") == 0  && strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0){
	  
	    ESP_LOGI("BATCH_CONFIGURATION_FUNCTION", "BATCH_ACTION RESET SUCCESSFULL : %s--%s--%s",SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME ,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE );  
        SLAVE_DEVICE[SLAVE_NO - 1].COMMUNICATION_ERROR_BLOCK = false;
        SLAVE_DEVICE[SLAVE_NO - 1].COMMUNICATION_ERROR = 0;
	   // SLAVE_DEVICE[SLAVE_NO - 1].MIN_COMM_ERROR_CHECK = 5;
	    RESULT_COUNT++;
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME,"RESET");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ACTION");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
        strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
        strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
      //  RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
      
   }else if(  !SLAVE_DEVICE[SLAVE_NO - 1].INITIAL_DEVICE_READ_FLAG || strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0 || strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "DEVICE_ERROR") == 0  ){  
	   
	    ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "INVALID BATCH_CONFIGURATION INITIAL_DEVICE_READ_FLAG : %s--%s[%d]--%s",SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME ,SLAVE_DEVICE[SLAVE_NO - 1].INITIAL_DEVICE_READ_FLAG,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE );  
         RESULT_COUNT++;
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME);
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY, "DEVICE");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].UPDATED_VALUE, "WAIT");
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"STATE_ERROR",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
		 RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
		 continue;
	   
	   
   }else if( strcmp( SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,"START") == 0 && strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING") != 0){// strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "AVAILABLE") == 0
         
          ESP_LOGI("BATCH_CONFIGURATION_FUNCTION", "BATCH_STATE.BATCH_ACTION START REQUEST : %s--%s--%s",SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_NAME ,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE );  

        RESULT_COUNT++;
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME,"START");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ACTION");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
       
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));       
    
        SLAVE_DEVICE[SLAVE_NO - 1].SOFT_ALARM_SETTING.HOOTER_TURN_OFF_ACK_FEEDBAK = false;
   

         temp = cJSON_GetObjectItem(SET_VALUE,"REPORT_SCAN_RATE");
         if(temp && cJSON_IsString(temp)){
			 SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE  = atoi(temp->valuestring);  
		   }else if(temp && cJSON_IsNumber(temp)){
			 SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE = cJSON_GetNumberValue(temp);
			}
			  DEVICE_LOGGER.AUTOMATION_STORAGE_RATE  = SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE; 
			  SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.STORAGE_LOG_SCAN_RATE  = SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE;


       temp = cJSON_GetObjectItem(SET_VALUE,"BATCH_START_TIME");
       if(temp && cJSON_IsString(temp)){ 
		    SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME  = DATE_TIME_TO_SEC(temp->valuestring);  
        }else if(temp && cJSON_IsNumber(temp)){
			SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME = cJSON_GetNumberValue(temp);
        }else{ 
			 SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME  = CURRENT_TIME;
		     ESP_LOGE("BATCH_CONFIGURATION_FUNCTION"," SYSTEM DEFAULT CURRENT_BATCH_TIME : %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME ,10));
			 }
		
		
		SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME  = CURRENT_TIME;	
		 
		    
          temp = cJSON_GetObjectItem(SET_VALUE, "PRODUCT_NAME");
       if(temp && cJSON_IsString(temp)){
		 strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_NAME, temp->valuestring, sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_NAME));  
       }else{ 	 strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_NAME,"---", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_NAME));    }
       
          temp = cJSON_GetObjectItem(SET_VALUE, "PRODUCT_CODE");
         if(temp && cJSON_IsString(temp)){
		 strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_CODE, temp->valuestring, sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_CODE));  
        }else{ strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_CODE,"---", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.PRODUCT_CODE)); }
     	 
			 
    temp = cJSON_GetObjectItem(SET_VALUE, "SLAVE_BATCH_ID");
    if(temp && cJSON_IsString(temp)){  
		
         RESULT_COUNT++;
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME,"SLAVE_BATCH_ID");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ID");
        strcpy(  RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, temp->valuestring);
        strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
        strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
        
         
 
         if(strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_ID,temp->valuestring) != 0){
			  
			  /* NVS_CLEAR_NAMESPACE("BATCH_NVS"); 
               NVS_CLEAR_NAMESPACE( "SV_POINT_NVS"); 
               NVS_CLEAR_NAMESPACE( "pid_profile");*/ 
               
	 	  strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_ID, temp->valuestring, sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_ID)); 
		//time_t next_boundary = ((SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME / SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE) + 1) * SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE;
	  //  SLAVE_DEVICE[SLAVE_NO - 1].LAST_TIME_FILE_STAMP = SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME;  /// NO NEDD next_boundary
  	     SLAVE_DEVICE[SLAVE_NO - 1].LAST_TIME_FILE_STAMP = 0;	 
    	
	      
          
	 	ESP_LOGI("BATCH_CONFIGURATION_FUNCTION"," SYSTEM CURRENT_TIME:         %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME,10));
	 	ESP_LOGI("BATCH_CONFIGURATION_FUNCTION"," CONFIG START_BATCH_TIME :    %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME ,10));
        ESP_LOGI("BATCH_CONFIGURATION_FUNCTION"," CONFIG LAST_TIME_FILE_STAMP :%s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO - 1].LAST_TIME_FILE_STAMP,10));
	   
	   }

      }else{  
		  
		 RESULT_COUNT++;
         ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING or INVALID SLAVE_BATCH_ID");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME, "SLAVE_BATCH_ID");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY,"BATCH_ID");
		 strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"MISSISNG BATCH_ID",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
         goto cleanup;   }
        

      if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"ENERGY_METER") == 0 ){   
	  
	 
	 
	  //  UART_DEBUG = 1;
	    GET_DEVICE_CHANNEL_ADDRESS( SLAVE_DEVICE[SLAVE_NO - 1].COMPANY_MAKE ,SLAVE_DEVICE[SLAVE_NO - 1].MAKE_MODEL,"--",NULL,NULL,SLAVE_NO - 1,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_ID );
      //  UART_DEBUG = 0;
        if(RECIEVE_VALID_DATA_FLAG){   
			
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1,SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_1,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1));
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_2,SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_8,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1));
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_3,SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_14,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1));
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_4,SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_18,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1));
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_5,SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_19,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1));
     
			
		}else {
		 strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"ENERGY_READING_ERROR",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
         continue;
			
		}

	               
       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;  
       
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "START", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO -1].BATCH_STATE.START_BATCH_TIME, true);
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
              
         
       }else if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"SENSORS") == 0 ){  
         
       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;  
       
       
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "START", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO -1].BATCH_STATE.START_BATCH_TIME, true);
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
      
       }else if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"OTHERS") == 0 ){  
         
       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;  
       
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "START", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO -1].BATCH_STATE.START_BATCH_TIME, true);
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
      
           
         
      }else if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"PID") == 0 ){     

         
           temp = cJSON_GetObjectItem(SET_VALUE, "PROFILE_STATUS");
           if (temp && cJSON_IsBool(temp)){
             SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = cJSON_IsTrue(temp);
            }else{
	          SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
                 }
     
           temp = cJSON_GetObjectItem(SET_VALUE, "END_PROCESS_DELAY");
           if(temp && cJSON_IsString(temp)){
		   SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.END_PROCESS_DELAY = atoi(temp->valuestring);
           }else if(temp && cJSON_IsNumber(temp)){
           SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.END_PROCESS_DELAY = cJSON_GetNumberValue(temp);
            }else {
		 	 ESP_LOGE("SET_VALUE_BUTTON_FUNCTION", "END_PROCESS_DELAY MISSING");
			  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.END_PROCESS_DELAY = 0;   }
       
       
          temp = cJSON_GetObjectItem(SET_VALUE, "PROFILE_TIME_UP");
          if(temp && cJSON_IsString(temp)){
		   SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TIME_UP = atoi(temp->valuestring);
          }else if(temp && cJSON_IsNumber(temp)){
           SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TIME_UP = cJSON_GetNumberValue(temp);
          }else {
		 	 ESP_LOGE("SET_VALUE_BUTTON_FUNCTION", "PROFILE_TIME_UP MISSING");
			  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TIME_UP = 1800;}
       
      

       if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS == true){

     uint8_t PROFILE_STEP_COUNT = 0;
     cJSON *PROFILE_obj = cJSON_GetObjectItem(SET_VALUE, "PROFILE");
     if(!PROFILE_obj){ 
	 ESP_LOGE("SET_VALUE_BUTTON_FUNCTION", "PROFILE_obj MISSING");
     RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
     goto cleanup;
   }
   
	   RESULT_COUNT ++;
       strcpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME, "PROFILE");
       strcpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY,    "PROFILE");
       strcpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, "CONFIGURED");
       

        temp = cJSON_GetObjectItem(SET_VALUE,"ALARM_DELAY"); /// LAST PROFILE DATA NOT CHANGE UI DATA
       if(temp && cJSON_IsNumber(temp)){
	      SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.END_PROCESS_DELAY = cJSON_GetNumberValue(temp);
      }else if(temp && cJSON_IsString(temp)){
	   SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.END_PROCESS_DELAY = atoi(temp->valuestring); } 	  
        

     
        temp = cJSON_GetObjectItem(PROFILE_obj, "STEP_COUNT");
        if( temp && cJSON_IsNumber(temp)){
        PROFILE_STEP_COUNT = (uint8_t)cJSON_GetNumberValue(temp);
        }else if(temp && cJSON_IsString(temp)){
        PROFILE_STEP_COUNT =  (uint8_t)atoi(temp->valuestring);
      }else{
		  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
		 ESP_LOGE("SET_VALUE_BUTTON_FUNCTION","ROFILE_obj ERROR: STEP_COUNT missing or invalid.\n");
         strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"MISSING STEP COUNT",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
         goto cleanup;
        
      }
             
        
       if(PROFILE_STEP_COUNT <=  0){
		 SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
		strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
        strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"INVALID STEP COUNT",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
        RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
        goto cleanup;
	  }
	  
      cJSON *steps_array = cJSON_GetObjectItem(PROFILE_obj, "STEPS");
      if (!steps_array || !cJSON_IsArray(steps_array)) {
		   ESP_LOGE("SET_VALUE_BUTTON_FUNCTION","ROFILE_obj  STEPS array missing or invalid.\n");
	       SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
           strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
           strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"INVALID STEPS",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
           RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
           goto cleanup;   
      }
       
    

     if (steps_array && cJSON_IsArray(steps_array)){
       if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile &&  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile != NULL){ 
	         free(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile);
             SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile = NULL;
       }
       

        
   SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT = PROFILE_STEP_COUNT > 0 ? PROFILE_STEP_COUNT : 1;
  

  
  ESP_LOGI("PROFILE", "PROFILE_TOT_STEP_COUNT[%d] : %d ",SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT );
  if( SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile == NULL){ 
	 // ESP_LOGI("PROFILE", "PROFILE_STEP MEMORY_ALLOCATED : %d ", SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT * sizeof(PROFILE_STEP_STRUCT));
      SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile = (PROFILE_STEP_STRUCT *)malloc(  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT * sizeof(PROFILE_STEP_STRUCT));
  if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile == NULL){
        ESP_LOGE("SET POINT FUNCTION ","ROFILE_obj MEMORY ALLOCATION FAILED FOR PROFILE STEPS ");
        RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
        goto cleanup;
    
     } memset(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile ,0,SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT* sizeof(PROFILE_STEP_STRUCT));
 
  }else{  
	  
	   strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"MEMORY ERROR",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
	    RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
        goto cleanup; 
        
      }

    uint8_t i = 0;

   for (  i = 0 ; i < SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT; ++i){
	   
	 TEMP_FLOAT =0.0;
     
     cJSON *step = cJSON_GetArrayItem(steps_array, i); // safer than ArrayForEach when you have index bound
     if (!step) {
	  ESP_LOGW("PROFILE TEST", "STEP NOT FOUND BREAK : I = %d",i);
		 break;}
		 
     if (i >= SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT) {
		  ESP_LOGI("PROFILE TEST", "BREAK : I = %d",i);
		   break; } 
		 
       ESP_LOGI("PROFILE TEST", "cJSON_ArrayForEach : I = %d/%d",i,SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT);
 
  
    temp = cJSON_GetObjectItem(step, "SV");
    
    if(temp && cJSON_IsString(temp)){
	
         SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile[i].TARGET_SET_POINT = (float)atof(temp->valuestring); 
         
    }else if(temp && cJSON_IsNumber(temp)){

	     SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile[i].TARGET_SET_POINT   = (float)cJSON_GetNumberValue(temp);
    }else{ 
		 
		ESP_LOGE("SET POINT FUNCTION ","ROFILE_obj  SV ERROR IN STEP : %d\n", i);
        SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
        if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile != NULL){  free(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile);  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile = NULL;}
        RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
        goto cleanup;
      
         }

   
   temp = cJSON_GetObjectItem(step, "DELAY");     
   if(temp && cJSON_IsString(temp)){
	   
		SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile[i].TARGET_DELAY_SEC = (float)atoi(temp->valuestring); 
	}else if(temp && cJSON_IsNumber(temp)){
		
	    SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile[i].TARGET_DELAY_SEC  = (float)cJSON_GetNumberValue(temp);
    }else{
		 ESP_LOGE("SET POINT FUNCTION ","ROFILE_obj  SV DELAY ERROR IN STEP : %d\n", i);
		  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS = false;
          if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile != NULL){  free(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile);  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.profile = NULL;} 
          RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
          goto cleanup;
         } 

 
        }  
         if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT != i){
		   SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT = i+1;}
         
       

                  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_RUNNING_STATUS = false;
                  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_COMPLETED_STATE = true;
                  SAVE_SV_POINT_RUNNING_NVS(SLAVE_NO - 1);
                  
               
              err = Start_PID_Profile( SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TOT_STEP_COUNT,SLAVE_NO - 1);  // && SLAVE_NO - 1 < SLAVE_DEVICE_COUNT    
              if(err == ESP_OK){ 

				 if(PIDProfileTaskHandle == NULL &&  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE == true){
	               if(xTaskCreatePinnedToCore(PID_Profile_Task, "PID_PROFILE_TASK", 3 * 1024, NULL, tskIDLE_PRIORITY + 4, &PIDProfileTaskHandle,1) == pdPASS) {
                          printf("==================NEW PROFILE TASK CREATED SUCCESSFULLY====== slave : [%d/%d] START_PROFILE : [%d] \n",SLAVE_NO - 1 ,SLAVE_DEVICE_COUNT, SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE);
                          START_PROFILE_TASK = true;
                        }
                   }else if(PIDProfileTaskHandle != NULL &&  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE == true){  
                      	  printf("==================PROFILE TASK ALREADY EXIT =============slave : [%d/%d] START_PROFILE : [%d] \n",SLAVE_NO - 1 ,SLAVE_DEVICE_COUNT, SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE);
                      	  
                        }
              
               strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
               strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
				
		
                
                
           }else{
				
			    strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED",        sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS));
                strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,"PROFILE CONFIG" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON));               
                  
                }
       
        }
    
    
     
 }else{
	 
	 SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS  = false;
	 
	 }




 if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS  == false){
	 
	 

             RESULT_COUNT++; 
            strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME, "SET_POINT");
            strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "SET_POINT");
            strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, "CONFIGURED");
     
     
	 	  temp = cJSON_GetObjectItem(SET_VALUE, "SET_VALUE");
		   if(temp && cJSON_IsString(temp)){
			 TEMP_FLOAT =  atof(temp->valuestring);  
		   }else if(temp && cJSON_IsNumber(temp)){
			  TEMP_FLOAT = cJSON_GetNumberValue(temp);
			}else{   
			ESP_LOGE("SET POINT FUNCTION "," ERROR SV_POINT_TARGETED_SV    : %d\n", SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV );
			TEMP_FLOAT   = 0.0;   
			}
			
				
	
        if(SLAVE_DEVICE[SLAVE_NO - 1].DECIMAL_POINT_INTEGER == 1){
			    SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV  =  TEMP_FLOAT * 1 ;
	    }else{
			    SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV   = TEMP_FLOAT * SLAVE_DEVICE[SLAVE_NO - 1 ].DECIMAL_POINT_INTEGER;
		     }
	
       
       temp = cJSON_GetObjectItem(SET_VALUE,"ALARM_DELAY");
       temp = cJSON_GetObjectItem(SET_VALUE,"END_PROCESS_DELAY"); /// LAST PROFILE DATA NOT CHANGE UI DATA
       if(temp && cJSON_IsNumber(temp)){
	    SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_DELAY_DURATION  = cJSON_GetNumberValue(temp);
      }else if(temp && cJSON_IsString(temp)){
	    SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_DELAY_DURATION  = atoi(temp->valuestring); 
	    } 	  
     
     
         SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS =    false; 
         SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE  =    false;
         SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_COMPLETED = true;
         SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_LAST_TIME_STAMP =  0;
         SAVE_PROFILE_STEP_NVS(SLAVE_NO - 1);


   	  if(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_DELAY_DURATION  > 0 &&  SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV > 0 ){
	   
	     SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_START_STATUS = true;
   	     SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_RUNNING_STATUS = false;
   	     SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_COMPLETED_STATE = false;
   	     SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_LAST_TIME_STAMP =  0;
   	     SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TIME_STAMP_READ_FLAG = false;
   	     ESP_LOGI("SET POINT FUNCTION ","SV_POINT_TARGETED_SV    : %d\n", SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV );
   	     SAVE_SV_POINT_RUNNING_NVS(SLAVE_NO - 1);
       }
       
       
    
    if(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_DOWN != 0 || SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_UP != 0){  //raMP SET 0
     
     if(REGISTER_WRITE_MODBUS_RTU(3, 1000, SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_ID, 0x06, 0x0073, 0)){
		SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_UP = 0; 
       
        vTaskDelay(50 / portTICK_PERIOD_MS); }
         
     if(REGISTER_WRITE_MODBUS_RTU(3, 1000, SLAVE_DEVICE[SLAVE_NO - 1 ].SLAVE_ID, 0x06, 0x0074, 0)){
        SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_DOWN  =0;
         }
      } 
         
       err = ESP_OK;  
     err = SET_VALUE_FUNCTION(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_TARGETED_SV);
      if (err == ESP_OK){   
		  
		  
		              vTaskDelay(50 / portTICK_PERIOD_MS);   //FOR START LOG  LOG FILE
                       STOP_PID_STATE(SLAVE_NO -  1, false);
                       SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RUN_STOP_STATE_CONDITION = true;//  ENABLE START STOP BUTTON
                      
		               strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_CYCLE_COUNT_STR,"0.0/00:00:00",sizeof(SLAVE_DEVICE [SLAVE_NO  - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR));
		               strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_STEP_COUNT_STR,"--",sizeof(SLAVE_DEVICE [SLAVE_NO  - 1].PID_DATA.PROFILE_STEP_COUNT_STR));
		               strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.RAMP_UP_STR,"0.0", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_UP_STR) - 1);
                       strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.RAMP_DOWN_STR,"0.0", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RAMP_DOWN_STR) - 1);
                       strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_STATUS_STR,"SP INITIALIZE",sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS_STR) -1);
                       strncpy(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.RUNNING_STEP_TIME_ELAPSE_STR, "--:--:--/--:--:--", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.RUNNING_STEP_TIME_ELAPSE_STR) - 1);
			         
			           if (SLAVE_DEVICE[SLAVE_NO - 1 ].DECIMAL_POINT_INTEGER == 0) {
                          snprintf(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR, sizeof(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR ), "%.*f",1,(float)SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_TARGETED_SV * 1 );
                      } else {
			              snprintf(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR, sizeof(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR ),"%.*f",SLAVE_DEVICE[SLAVE_NO - 1].DECIMAL_SCALING_POINT,(float)SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_TARGETED_SV / SLAVE_DEVICE[SLAVE_NO - 1].DECIMAL_POINT_INTEGER );
		              }
		             
		              
		              
		               seconds_to_hms(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_DELAY_DURATION, duration_time_hms, sizeof(duration_time_hms));
                       snprintf(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TIME_ELAPSE_STR,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_TIME_ELAPSE_STR),"00:00:00/%s", duration_time_hms);
                       
                       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;
                       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "START", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
                       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO -1].BATCH_STATE.START_BATCH_TIME, true);
                     
                     
                       seconds_to_hms(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_DELAY_DURATION, duration_time_hms, sizeof(duration_time_hms));
                       snprintf(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR,sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR),"%s/%s",SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR, duration_time_hms);
                      
                       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
                     
                       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
                       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
                     
    
            }else{
				
			    strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
                strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, MODBUS_ERROR_CHECK_STR,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
                  
                  
                  
                 }
     

   }
   
  

     }else{
		 
	   printf( "UNKNOWN START STATE SLAVE CONFIG SLAVE_TYPE_STR :%s====================== ", SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR);
		
       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;  
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "START", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO - 1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO -1].BATCH_STATE.START_BATCH_TIME, true);
       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
  
       
       
       }
       
       
            
           
      RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;    
      BATCH_CONFIGURATION_NVS("BATCH_SAVE",SLAVE_NO - 1);   
  
  
   }else if(  strcmp( SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,"PAUSE") == 0 &&  strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING") == 0 ){
  
  
      RESULT_COUNT++; 
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME, "PAUSE");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ACTION");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
  
  
      SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME = CURRENT_TIME;
	  strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "PAUSE", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
	  LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
      SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;  
      
           if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"PID") == 0 ){ 
		       STOP_PID_STATE(SLAVE_NO - 1, false);
		   
	       }
       
      
       BATCH_CONFIGURATION_NVS("BATCH_SAVE",SLAVE_NO - 1);   
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
       RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
  
   }else if(  strcmp( SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,"RESUME") == 0 &&  strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "PAUSE") == 0 ){
  
     RESULT_COUNT++; 
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME,"RESUME");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ACTION");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE, SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
    
    
        SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME = CURRENT_TIME;
        
	    strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RESUME", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
	    LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
        SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;  
      	strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "RUNNING", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);

 
       BATCH_CONFIGURATION_NVS("BATCH_SAVE",SLAVE_NO - 1);   
       
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
       RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
   
   
   
   
   
    }else if( strcmp( SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,"STOP") == 0   ){

     RESULT_COUNT++; 
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME, "STOP");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].ADDRESS_KEY, "BATCH_ACTION");
     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].UPDATED_VALUE,  SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
    
       printf( "=============SLAVE_BATCH_STATE :%s===================== ",SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE);
  
   if(  strcmp( SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE,"RUNNING") != 0 && strcmp(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "PAUSE") != 0 ){
	     strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].PARAMETER_NAME, "STOP_ERROR");
		 strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
         goto cleanup; 
   }


     
     SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;   
     
     
      temp = cJSON_GetObjectItem(SET_VALUE,"BATCH_START_TIME");
       if(temp && cJSON_IsString(temp)){ 
		    SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME  = DATE_TIME_TO_SEC(temp->valuestring);  
        }else if(temp && cJSON_IsNumber(temp)){
			SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME = cJSON_GetNumberValue(temp);
        }else{ 
			 SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME  = CURRENT_TIME;
		     ESP_LOGE("BATCH_CONFIGURATION_FUNCTION"," SYSTEM DEFAULT END_BATCH_TIME : %s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.START_BATCH_TIME ,10));
			 }
     
     
       //SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME = CURRENT_TIME;
         
      if(strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"ENERGY_METER") == 0 ){

        // UART_DEBUG = 1;
	    GET_DEVICE_CHANNEL_ADDRESS( SLAVE_DEVICE[SLAVE_NO - 1].COMPANY_MAKE ,SLAVE_DEVICE[SLAVE_NO - 1].MAKE_MODEL,"--",NULL,NULL,SLAVE_NO - 1,SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_ID );
       // UART_DEBUG = 0;
        if(!RECIEVE_VALID_DATA_FLAG){   
	
		 strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS, "FAILED",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON,"ENERGY_READING_ERROR",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));               
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
         continue;
			
		}

     strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "END", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
     LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
  
     TEMP_FLOAT = 0.0;
     TEMP_FLOAT = atof(SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_1) - atof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_1);
     printf( "=============TOTAL_ACTIVE_ENERGY_STR :%.*f====================== \n",2,TEMP_FLOAT);
     sprintf(SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_1,"%.*f",SLAVE_DEVICE[SLAVE_NO - 1].DECIMAL_SCALING_POINT,TEMP_FLOAT);
    
     TEMP_FLOAT = 0.0;
     
     TEMP_FLOAT =  atof(SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_8) -  atof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_STATE_PARAMETER.PARAMETER_2);
     printf( "ACTIVE_POWER_STR :%.*f",2,TEMP_FLOAT);  
     sprintf(SLAVE_DEVICE[SLAVE_NO - 1].SENSORS_DATA_PARAM.PARAMETER_8,"%.*f",SLAVE_DEVICE[SLAVE_NO - 1].DECIMAL_SCALING_POINT,TEMP_FLOAT);
   
     
     strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "SUMMARY", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
     LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
     strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "COMPLETE", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);     
     LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
          
     
       
     
    }else if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"PID") == 0 ){
    
          STOP_PID_STATE(SLAVE_NO - 1, true);
          
		 if ( SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS &&  SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE ){
			 
           SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_COMPLETED = true;
           SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.START_PROFILE = true;
          // strncpy(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR,"PROFILE_END",sizeof(SLAVE_DEVICE[SLAVE_NO - 1 ].PID_DATA.PROFILE_CYCLE_COUNT_STR));
           strncpy(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS_STR,"PROFILE_END",sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS_STR) -1);
           SAVE_PROFILE_STEP_NVS(SLAVE_NO - 1);   // ALL PRPFILE ALLOCATED TASK AND MEMORY WILL AUTO CLEAR 
 
    
        }else if( !SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS &&  SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_START_STATUS  ){  
              
                SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_TIME_STAMP_READ_FLAG = false;
		        SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.SV_POINT_COMPLETED_STATE = true;
                SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_RUNNING_STATUS = true;
                SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.SV_POINT_START_STATUS  =  true;
                snprintf(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR, sizeof(SLAVE_DEVICE[SLAVE_NO -  1].PID_DATA.PROFILE_TARGET_SV_STR ),"--");
		      //  strncpy(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS_STR, "SET_POINT_END",sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_STATUS_STR) - 1);
                strncpy(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR,"SP_STOP",sizeof(SLAVE_DEVICE[SLAVE_NO - 1].PID_DATA.PROFILE_CYCLE_COUNT_STR) -1);
                SAVE_SV_POINT_RUNNING_NVS(SLAVE_NO - 1);
                 
              }
              
              
             
	         strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "END", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
	         LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
             strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "COMPLETE", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);     
             LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
          
                
	
    }else if (strcmp( SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR,"SENSORS") == 0 ){
    
            
		       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "END", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
		       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
               strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "COMPLETE", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);     
               LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
          
    }else{
		
		       printf( "UNKNOWN STOP STATE SLAVE CONFIG SLAVE_TYPE_STR :%s====================== ", SLAVE_DEVICE[SLAVE_NO - 1].SLAVE_TYPE_STR);
		      
		       strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "END", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);
		       LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
               strncpy(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE, "COMPLETE", sizeof(SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE) - 1);     
               LOG_CSV_REPORT_DATA_IN_SDCARD(SLAVE_NO - 1 ,SLAVE_DEVICE[SLAVE_NO -1].STORAGE_LOG_SCAN_RATE,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.END_BATCH_TIME, true);
          
          }
          
          
                     
       SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = false;       
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS,"SUCCESSFUL",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
       strncpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON, "---",sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
       RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
       BATCH_CONFIGURATION_NVS("BATCH_SAVE",SLAVE_NO - 1);        
 
   
   
    }else{
		
	
         RESULT_COUNT++;
         ESP_LOGE("BATCH_CONFIGURATION_FUNCTION", "MISSING / INVALID BATCH_ACTION OR BATCH_STATE :%s / %s ",SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE);
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].PARAMETER_NAME, SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.BATCH_ACTION);
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].ADDRESS_KEY, "BATCH_ACTION");
         strcpy( RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].UPDATED_VALUE,"INVALID_STATE");
		 strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].STATUS, "FAILED" ,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].STATUS));
         strncpy(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT- 1].REASON,SLAVE_DEVICE[SLAVE_NO - 1].BATCH_STATE.SLAVE_BATCH_STATE,sizeof(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT[RESULT_COUNT-1].REASON));
         RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT; 
       //  goto cleanup; 
         continue;
    
    }
    
    
    

     RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT = RESULT_COUNT;
     printf("BATCH_CONFIGURATION_FUNCTION :  2 ==========RESULT_COUNT[%d/%d]:%s  %d/%d============================= \n",SLAVE_NO - 1,SLAVE_COUNT + 1 ,RESPONSE_STATUS[SLAVE_COUNT].SLAVE_NAME, RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT,RESPONSE_STATUS[SLAVE_COUNT].MAX_RESULT_COUNT);

     
     //printf("BATCH_CONFIGURATION_FUNCTION : ==========RESULT_COUNT[%d]: %d/3============================= \n",SLAVE_COUNT + 1, RESPONSE_STATUS[SLAVE_COUNT].RESULT_COUNT);
      
      }//for
   
 
                
   cleanup:  
   
    if (SV_PASSWORD) free(SV_PASSWORD);
    if (auth_credentials) free(auth_credentials);
    if (Root) cJSON_Delete(Root);
    
    RESPOND_STATUS_WRITE_RESULTS_TO_JSON(AVA_SLAVE_COUNT,RESPONSE_STATUS);
	
	
	for (int SLAVE_COUNT = 0; SLAVE_COUNT < AVA_SLAVE_COUNT; SLAVE_COUNT ++){
		
	     if(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT !=NULL){
         free(RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT);
         RESPONSE_STATUS[SLAVE_COUNT].STATUS_RESULT =NULL;
       }
   
   }

   if(RESPONSE_STATUS!=NULL){
   free(RESPONSE_STATUS);
    RESPONSE_STATUS=NULL;
  }
  
 return ESP_OK; 
 
}


 esp_err_t BATCH_CONFIGURATION_handler(httpd_req_t *req){
	
	
    ESP_LOGI("BATCH_CONFIGURATION_handler", "LIVE_DATA_SET_VALUE_handler");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

   if(!(SLAVE_DEVICE_COUNT > 0)){
	 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DEVICE NOT CONFIGUARED");
     return ESP_OK;
  }
   
   if (req->method == HTTP_POST){
		 
      ESP_LOGI("BATCH_CONFIGURATION_handler"," POST  REQUEST REQUEST");
      if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK && HTTP_POST_CONTENT){
	     ESP_LOGI("BATCH_CONFIGURATION_handler" ,"POST Data: %s\n", HTTP_POST_CONTENT);
         err = BATCH_CONFIGURATION_FUNCTION(HTTP_POST_CONTENT);
            
         free(HTTP_POST_CONTENT);
         HTTP_POST_CONTENT =NULL;
      
    }
    
    
   if(err == ESP_OK){
        if(RESPOND_STATUS_STATUS_CONTENT != NULL){
	    
	   ESP_LOGI("BATCH_CONFIGURATION_handler","RESPOND_STATUS_STATUS_CONTENT %s ",RESPOND_STATUS_STATUS_CONTENT);
	    
	    httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, RESPOND_STATUS_STATUS_CONTENT, HTTPD_RESP_USE_STRLEN);
        }else{ 
			httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERVER ERROR");
			ESP_LOGE("BATCH_CONFIGURATION_handler","RESPONSE ERROR ");}
      
    }else if(err == ESP_ERR_NO_MEM){              
     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERVER MEMORY ERROR");
    }else{
		
	 if(RESPOND_STATUS_STATUS_CONTENT != NULL){
     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, RESPOND_STATUS_STATUS_CONTENT);
	}else{
	 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
	     }
	   
         }

   if(RESPOND_STATUS_STATUS_CONTENT != NULL){
	  free(RESPOND_STATUS_STATUS_CONTENT);
      RESPOND_STATUS_STATUS_CONTENT=NULL;
        }

   
     SETTING_TRANSMISSION_STATUS_FLAG = true;
     MQTT_REPORT_TASK_FLAG = true;
   
    
     if(START_PROFILE_TASK == true && PIDProfileTaskHandle != NULL ){	
	   ESP_LOGI("BATCH_CONFIGURATION_handler","RESUMING PIDProfileTaskHandle  ");	 
       vTaskResume(PIDProfileTaskHandle);
       }
   
   }else{
	    httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
   }
   
   
    return ESP_OK;
    
}





/* esp_err_t LIVE_DATA_SET_VALUE_handler(httpd_req_t *req){
	

    ESP_LOGI("LIVE_DATA_SET_VALUE_handler", "LIVE_DATA_SET_VALUE_handler");

   
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");


  
   if(!(SLAVE_DEVICE_COUNT > 0)){
	 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DEVICE NOT CONFIGUARED");
     return ESP_OK;
  }
   
   if (req->method == HTTP_POST){
		 
      ESP_LOGI("LIVE_DATA_SET_VALUE_handler"," POST  REQUEST REQUEST");
      if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK && HTTP_POST_CONTENT){
	     ESP_LOGI("LIVE_DATA_SET_VALUE_handler" ,"POST Data: %s\n", HTTP_POST_CONTENT);
      //   err = SET_VALUE_BUTTON_FUNCTION(HTTP_POST_CONTENT);
   err =    BATCH_CONFIGURATION_FUNCTION(HTTP_POST_CONTENT);
       
       for(uint8_t SLAVE_COUNT = 0; SLAVE_COUNT < SLAVE_DEVICE_COUNT ; SLAVE_COUNT++){
		   ESP_LOGI("LIVE_DATA_SET_VALUE_handler"," POST  REQUEST BATCH_CONFIGURATION_NVS ");
           BATCH_CONFIGURATION_NVS("BATCH_SAVE",SLAVE_COUNT);  
       }
        
         free(HTTP_POST_CONTENT);
         HTTP_POST_CONTENT =NULL;
    }
    
    
   if(err == ESP_OK){
        if(RESPOND_STATUS_STATUS_CONTENT != NULL){
	    httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, RESPOND_STATUS_STATUS_CONTENT, HTTPD_RESP_USE_STRLEN);
        }else{ 
			httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "RESPONSE ERROR");
			ESP_LOGE("LIVE_DATA_SET_VALUE_handler","RESPONSE ERROR ");}
      
    }else if(err == ESP_ERR_NO_MEM){              
     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SERVER MEMORY ERROR");
    }else{
		
	 if(RESPOND_STATUS_STATUS_CONTENT != NULL){
     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, RESPOND_STATUS_STATUS_CONTENT);
	}else{
	 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
	     }
	   
         }

   if(RESPOND_STATUS_STATUS_CONTENT != NULL){
	  free(RESPOND_STATUS_STATUS_CONTENT);
      RESPOND_STATUS_STATUS_CONTENT=NULL;
        }

   
     SETTING_TRANSMISSION_STATUS_FLAG = true;
     MQTT_REPORT_TASK_FLAG = true;
   
    
     if(START_PROFILE_TASK == true && PIDProfileTaskHandle != NULL ){	
	   ESP_LOGI("LIVE_DATA_SET_VALUE_handler","RESUMING PIDProfileTaskHandle  ");	 
       vTaskResume(PIDProfileTaskHandle);
       }
   
   }else{
	    httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
   }
   
   
    return ESP_OK;  
}*/



 esp_err_t BATCH_CONFIGURATION_MQTT_handler(  char *content ,uint16_t content_len){
	
    
    ESP_LOGI("LIVE_DATA_SET_VALUE_MQTT_handler", "SET_VALUE_handler");
    content[content_len + 1 ] = '\0'; // Null-terminate the string
    ESP_LOGI("LIVE_DATA_SET_VALUE_MQTT_handler", "content: %s", content);
  
   if(!(SLAVE_DEVICE_COUNT > 0)){
		MQTT_RESPONSE_SEND("DEVICE NOT CONFIGUARED");
        return ESP_FAIL;
   }
     err = BATCH_CONFIGURATION_FUNCTION(content);
            
//  err = SET_VALUE_BUTTON_FUNCTION(content);
  if(err == ESP_OK && RESPOND_STATUS_STATUS_CONTENT ){
	MQTT_RESPONSE_SEND(RESPOND_STATUS_STATUS_CONTENT);
  }else if(err == ESP_ERR_NO_MEM){
	MQTT_RESPONSE_SEND("SERVER MEMORY ERROR");
  }else{
	  if(RESPOND_STATUS_STATUS_CONTENT != NULL){
  MQTT_RESPONSE_SEND( RESPOND_STATUS_STATUS_CONTENT);
	}else{
	  MQTT_RESPONSE_SEND( "Invalid JSON ");
	     }
	  
	}
	
	  if(RESPOND_STATUS_STATUS_CONTENT != NULL){
	  free(RESPOND_STATUS_STATUS_CONTENT); 
      RESPOND_STATUS_STATUS_CONTENT=NULL;
        }
  
	     
      SETTING_TRANSMISSION_STATUS_FLAG = true; 
      MQTT_REPORT_TASK_FLAG = true;
   
     /*if(MODBUS_TASK_HANDLE != NULL){	    
      vTaskResume(MODBUS_TASK_HANDLE);
      }
      */
      if(START_PROFILE_TASK == true && PIDProfileTaskHandle != NULL ){	
	   ESP_LOGI("BATCH_CONFIGURATION_handler","RESUMING PIDProfileTaskHandle  ");	 
       vTaskResume(PIDProfileTaskHandle);
       }
    
   
 return ESP_OK;

}
 
 
 

void DECIMAL_POSITION(uint16_t DECIMAL_POINT_LOCATION ,uint8_t SLAVE_INDEX){
	
	
	switch (DECIMAL_POINT_LOCATION ){
	         case 0:
	         
	        	 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_POINT_INTEGER = 1;
                 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_SCALING_POINT=  0;
                 
	             break;
	         case 1:
	         
	        	 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_POINT_INTEGER = 10;
                 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_SCALING_POINT=   1;
	             break;
	         case 2:
	         
	        	 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_POINT_INTEGER = 100;
                 SLAVE_DEVICE[SLAVE_INDEX]. DECIMAL_SCALING_POINT=    2;
	             break;
	         case 3:
	         
	        	 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_POINT_INTEGER = 1000;
                 SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_SCALING_POINT=     3;
	             break;
	             
	         default:
	              //printf("Invalid SCALING_DECIMAL_POINT value.\n");
	            SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_POINT_INTEGER = 1; // Default to 1 if value is invalid
	            SLAVE_DEVICE[SLAVE_INDEX].DECIMAL_SCALING_POINT=  0;
	             break;
	     }
		 
	
	
}



/* esp_err_t  SENSORS_SETTINGS_handler(httpd_req_t *req){
	
	httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*" );
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");

		ESP_LOGI("SENSORS_SETTINGS_handler"," _SENSORS_SETTINGS_handler");
		
     if(req->method == HTTP_POST){
		 
		 ESP_LOGI("SENSORS_SETTINGS_handler ","POST  REQUEST REQUEST");
     if(!(SLAVE_DEVICE_COUNT > 0) ){
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "DEVICES NOT CONFIGURED");
      return ESP_FAIL;
     }
     
    
      if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK && HTTP_POST_CONTENT){
	    ESP_LOGI("SENSORS_SETTINGS_handler" ,"POST Data: %s\n", HTTP_POST_CONTENT);
     
      
    cJSON *root = cJSON_Parse(HTTP_POST_CONTENT);
    if (root == NULL) {
        ESP_LOGE("SENSORS_SETTINGS_handler", "Error parsing JSON");
       httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON ");
      return ESP_FAIL;
     }
    
    
    cJSON *DEVICE_STATE_OBJ = cJSON_GetObjectItem(root, "PID_CALIBRATION_SETTING");
    if (DEVICE_STATE_OBJ == NULL) {
        ESP_LOGE("SENSORS_SETTINGS_handler", "PID_CALIBRATION_SETTING not found in JSON");
          httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON ");
           return ESP_FAIL;

    }
    
  cJSON *temp;
  uint8_t SLAVE_NO = 0;
    temp = cJSON_GetObjectItem(DEVICE_STATE_OBJ, "SLAVE_NO");
    if (temp && cJSON_IsNumber(temp)) {
         SLAVE_NO = cJSON_GetNumberValue(temp) -1;
    }else if (temp && cJSON_IsString(temp)) {
		 SLAVE_NO = atoi(temp->valuestring) -1 ;
    }else {  
		  ESP_LOGE("SENSORS_SETTINGS_handler", "SLAVE_NO NOT FOUND INVALID");
             httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID JSON SLAVE_NO NOT FOUND ");
           return ESP_FAIL;
   }

    
    if(root){	
	  cJSON_Delete(root);
	 }
	  free(HTTP_POST_CONTENT);
       HTTP_POST_CONTENT = NULL;
           
          
          httpd_resp_send(req, " COMMMAND SEND", HTTPD_RESP_USE_STRLEN);
         // GYROSCOPE_CALIBRATION_TASK(SLAVE_NO ,500); 
       }
   
   
   
   
   }
     
  return ESP_OK;

}
*/

bool READ_CONTROLLER_SETTING(uint8_t SLAVE_POS,uint8_t SLAVE_ID ,uint8_t REGISTER_FUNCTION,uint16_t STARTING_ADDRESS ,uint8_t REGISTER_QUANTITY ){
	
uint8_t POS= 0;
 if (SETTING_PARAMETER_READ == NULL || SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER== NULL  ||  SLAVE_POS >= SLAVE_DEVICE_COUNT){
        ESP_LOGE("READ_CONTROLLER_SETTING","ERROR SETTING_PARAMETER_READ NULL OR SLAVE_POS >= SLAVE_DEVICE_COUNT [%d/%d]" ,SLAVE_POS,SLAVE_DEVICE_COUNT);
        return 0;
    }

    if (REGISTER_QUANTITY >= 125) {
         ESP_LOGE("READ_CONTROLLER_SETTING","ERROR: REGISTER_QUANTITY >= 125 exceeds limit %d \n",REGISTER_QUANTITY);
        return 0;
    }
    
    
 REGISTER_READ_MODBUS_RTU(2,1000,SLAVE_ID, REGISTER_FUNCTION, STARTING_ADDRESS,  REGISTER_QUANTITY);
 if(RECIEVE_VALID_DATA_FLAG ==true){
	 
	for( POS = READ_CONTROLLER_SETTING_LAST_POS ; POS < (REGISTER_QUANTITY * 2) + READ_CONTROLLER_SETTING_LAST_POS; POS += 2){
		if(POS / 2 >= 125){ 	 // Prevent buffer overrun
              ESP_LOGE("READ_CONTROLLER_SETTING","Error: POS exceeds SETTING_PARAMETER bounds.\n");
             break;
          }

	    uint8_t data_high = 3 +  POS - READ_CONTROLLER_SETTING_LAST_POS;
        uint8_t data_low =  4 +  POS - READ_CONTROLLER_SETTING_LAST_POS;
        SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[POS/2] = EXTRACT_AND_SCALE(POS_UART_RX_BUFF[data_high],POS_UART_RX_BUFF[data_low] , SLAVE_DEVICE[SLAVE_POS].DECIMAL_POINT_INTEGER);
     // ESP_LOGI("READ_CONTROLLER_SETTING","SETTING_UART_POSISTION[%d]:[%d] \n",data_high, data_low);
       //ESP_LOGI("READ_CONTROLLER_SETTING","SETTING_PARAMETER[%d]:%d \n",POS/2, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[POS/2]);
	   }
  
     READ_CONTROLLER_SETTING_LAST_POS = POS;
      //ESP_LOGI("READ_CONTROLLER_SETTING","READ_CONTROLLER_SETTING_LAST_POS :%d \n",READ_CONTROLLER_SETTING_LAST_POS); 
  return 1;

  }else{
	  READ_CONTROLLER_SETTING_LAST_POS = (REGISTER_QUANTITY * 2) + READ_CONTROLLER_SETTING_LAST_POS; 
	   //ESP_LOGI("READ_CONTROLLER_SETTING","INVALID DATA INCREMENT READ_CONTROLLER_SETTING_LAST_POS :%d \n",READ_CONTROLLER_SETTING_LAST_POS); 
	  return 0;
	  
       }

return 1;

}

esp_err_t SETTING_PARAMETER_READ_MEMORY_CLEAR_FUNC( uint8_t SLAVE_POS_INDEX){
	

if (SETTING_PARAMETER_READ != NULL){
	
    for (uint8_t SLAVE_POS = 0; SLAVE_POS < SLAVE_DEVICE_COUNT; SLAVE_POS++){
		
        if (SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER != NULL &&  SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG ){
            free(SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER);
        }
        
         SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG = false;
    }
    
if (SETTING_PARAMETER_READ ) {
    free(SETTING_PARAMETER_READ);
    SETTING_PARAMETER_READ = NULL; }
    
}
    
  
 return ESP_OK;
 
}



esp_err_t SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC( uint8_t SLAVE_index){


 if (SLAVE_DEVICE == NULL) {
    ESP_LOGE("MEMORY", "SLAVE_DEVICE NULL");
    return ESP_FAIL;
}
 

    if (SETTING_PARAMETER_READ == NULL) {
        SETTING_PARAMETER_READ = malloc(SLAVE_DEVICE_COUNT * sizeof(SETTING_PARAMETER_READ_STRUCT));
        if (SETTING_PARAMETER_READ == NULL) {
            ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS", "ERROR IN STRUCT ALLOCATION");
            return ESP_FAIL;
        }

        memset(SETTING_PARAMETER_READ, 0,SLAVE_DEVICE_COUNT * sizeof(SETTING_PARAMETER_READ_STRUCT));
    }

for (uint8_t SLAVE_POS = 0; SLAVE_POS < SLAVE_DEVICE_COUNT; SLAVE_POS++){
	
	
	if (SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG != true){
		
   if ( SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT <= 0 ){
	    SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG = false;;
	   // return ESP_OK;
	   continue;
   }
  //  ESP_LOGE("SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC", " 11 SETTING_PARAMETER_COUNT : %d", SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT);
 
    // Free only this slave's old buffer (safe)
    if (SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER != NULL){
        free(SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER);
        SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER = NULL;
    }

    
    SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT = SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT;
    ESP_LOGI("SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC", "SETTING_PARAMETER_COUNT : %d", SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT);
    // Allocate exact memory
    SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER = malloc(SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));
    if (SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER == NULL) {
        ESP_LOGE("SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC", "ERROR IN PARAM ALLOCATION");
         return ESP_FAIL;
         
    }
    
    SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG = true;
    memset(SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER, 0, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));

 
    
    }
    
}

 return ESP_OK;
}



//////MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM
void GET_DEVICE_CHANNEL_ADDRESS(const char* COMPANY_MAKE, const char* MAKE_MODEL ,const char* PARAMETER_1,const char* PARAMETER_2,const char* PARAMETER_3, uint8_t SLAVE_POS,uint8_t SLAVE_ID ){
	 
 HEAP_STACK_MEMORY_PRINT("GET_DEVICE_CHANNEL_ADDRESS");
 
/* 
 //printf("GET_DEVICE_CHANNEL_ADDRESS  COMPANY_MAKE: %s \n",COMPANY_MAKE);
 //printf("GET_DEVICE_CHANNEL_ADDRESS  MAKE_MODE: %s \n",   MAKE_MODEL);
if(PARAMETER_1 !=NULL){
 //printf("GET_DEVICE_CHANNEL_ADDRESS   PARAMETER_1: %s \n",  PARAMETER_1);
}if(PARAMETER_2 !=NULL){
 //printf("GET_DEVICE_CHANNEL_ADDRESS   PARAMETER_2: %s \n",  PARAMETER_2);
}if(PARAMETER_3 !=NULL){
 //printf("GET_DEVICE_CHANNEL_ADDRESS   PARAMETER_3: %s \n",  PARAMETER_3);
}	 
*/
	

 SLAVE_DEVICE_SCAN_COUNT ++;
if(SLAVE_DEVICE_SCAN_COUNT >= SLAVE_DEVICE_COUNT && !SETTING_READ_START_FLAG){ 
 
   err = SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC(SLAVE_POS); 
   if(err == ESP_OK ){ SETTING_READ_START_FLAG = true; }
   REPORT_TRANSMISSION_STATUS_FLAG = true;
 }
		 
		 
 if(strcmp(COMPANY_MAKE,"NIPPON") == 0){
	 
    strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"PID");
    SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 13;
    SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 120;
	 
       if(SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG  && SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG){ 
	 
		   READ_CONTROLLER_SETTING_LAST_POS=0;
		   memset(TEMP_RESULT_FLAG, 0, sizeof(TEMP_RESULT_FLAG));
		   memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));
	 	   
        //  TEMP_RESULT_FLAG[0]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,59);
       //   vTaskDelay(300 / portTICK_PERIOD_MS);
       //   TEMP_RESULT_FLAG[1]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x003D, 58);
	     // if(TEMP_RESULT_FLAG[0] && TEMP_RESULT_FLAG[1]){
			 
	       SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG = false;
	     //}
	         
      return;            
	              
        }else if(strcmp(MAKE_MODEL,"SETTING_PAGE") == 0){

	    if(strcmp(PARAMETER_1,"REFRESH_TRUE") == 0){
		  
		   READ_CONTROLLER_SETTING_LAST_POS=0;
		   memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));
		  
	       READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,59);
           vTaskDelay(300 / portTICK_PERIOD_MS);
           READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x003D, 58);
	              
	     } NIPPON_PID_MAPPING(SLAVE_POS,"GET",0);
	       return;
	 
	 
	 
   }else if(strcmp(MAKE_MODEL,"NC2438") == 0){
	
        REGISTER_FUNCTION=0x03;
    	REGISTER_QUANTITY=0X01;
        DATA_LENGTH=7;
        READ_NIPPON_FUNC_4_LIVE_PID_DATA(SLAVE_POS);
       return;
       
       
     }else if(strcmp(MAKE_MODEL,"NC2738") == 0){       
	
        READ_NIPPON_FUNC_4_LIVE_PID_DATA(SLAVE_POS);
        return;

      }else if(strcmp(PARAMETER_1,"WRITE_CHECK_VALUE") == 0){

		   WRITE_ADDRESS_REGISTER= 0X0087;
		   REGISTER_FUNCTION=0x03;	 
    	   REGISTER_QUANTITY=0X05;
    	   DATA_LENGTH=7;
		   
       }else if(strcmp(PARAMETER_1,"SV_WRITE") == 0){
		
		  //printf("NIPPON  SV_WRITE \n ");
		 
		WRITE_ADDRESS_REGISTER= 0X0000;
        REGISTER_FUNCTION=0x06;
    	REGISTER_QUANTITY=0X01;
    	DATA_LENGTH=7;    
        return;
        
      }else if (strcmp(PARAMETER_1,"DELAY_ON_TIME_WRITE") == 0){
		
		 //printf("NIPPON  DELAY_ON_TIME_WRITE \n ");
		WRITE_ADDRESS_REGISTER= 0X0003;
        REGISTER_FUNCTION=0x06;
    	REGISTER_QUANTITY=0X01;
    	DATA_LENGTH=7;
        
        return;
        
  
    }else {ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS","COMPANY : %s INVALID MAKE : %s" ,COMPANY_MAKE,MAKE_MODEL);}  
		  
         return;
  
 
 }else if(strcmp(COMPANY_MAKE,"AUTONICS")  == 0 ){
	 
	           //printf("AUTONICS  read\n");
	            strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"PID");
	            SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 12;
	            
			      DATA_LENGTH=7;
				  REGISTER_FUNCTION=0x03;	 
			      REGISTER_QUANTITY = 1;
	
   if(SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG &&  SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG ){
	
	 
         
   /*  memset(TEMP_RESULT_FLAG, 0, sizeof(TEMP_RESULT_FLAG));
     READ_CONTROLLER_SETTING_LAST_POS = 0;     
    memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));   
     TEMP_RESULT_FLAG[0]  =READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,4);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[1]  =READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0032,13);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[2]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0064,18);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[3]  =READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0096,22);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[4]  =READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00C8,13);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[5]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00D6,19);
     vTaskDelay(100 / portTICK_PERIOD_MS);
     TEMP_RESULT_FLAG[6]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00FA,18);

           if( TEMP_RESULT_FLAG[0] && TEMP_RESULT_FLAG[1] &&  TEMP_RESULT_FLAG[2] && TEMP_RESULT_FLAG[3] && TEMP_RESULT_FLAG[4]  && TEMP_RESULT_FLAG[5]   && TEMP_RESULT_FLAG[6]  ){
			  	SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;	  	     
	           }*/
	           
	           //return;
	            
	            
     SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;	 
     
    }else if (strcmp(MAKE_MODEL,"TK4S")  == 0 || strcmp(MAKE_MODEL,"TK4N")  == 0 || strcmp(MAKE_MODEL,"TK4M")  == 0){
	     SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 110;
		
		
		 READ_TK4S_FUNC_4_LIVE_PID_DATA(SLAVE_POS);
	     return;
      
     }else if(strcmp(MAKE_MODEL,"SETTING_PAGE") == 0){  
	 
    if(strcmp(PARAMETER_1,"REFRESH_TRUE") == 0){
		  
	if(SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG == false || SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG ){
		
		memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));        
	
	  READ_CONTROLLER_SETTING_LAST_POS=0;
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,4);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0032,13);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0064,18);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x0096,22);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00C8,13);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00D6,19);
     vTaskDelay(200 / portTICK_PERIOD_MS);
     READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x00FA,18);
     }
	   
	  }
	  
	   if(strcmp(PARAMETER_2,"GET") == 0){
	    AUTRONICS_PID_MAPPING(SLAVE_POS,"GET",0);                   
	   }else if(strcmp(PARAMETER_2,"SELECTED_PARAMETER") == 0){
	     AUTRONICS_PID_MAPPING(SLAVE_POS,"SELECT",0);
	    }  return;
 
       }else if(strcmp(PARAMETER_1,"WRITE_CHECK_VALUE") == 0){
		   
	    WRITE_ADDRESS_REGISTER= 0X0000;
	    REGISTER_FUNCTION=0x03;	 
    	REGISTER_QUANTITY=0X01;
    	DATA_LENGTH=7;
		   
       }else if (strcmp(PARAMETER_1,"SV_WRITE") == 0){
		
		WRITE_ADDRESS_REGISTER= 0X0000;
        REGISTER_FUNCTION=0x06;
    	REGISTER_QUANTITY=0X01;
    	SETTING_PARAMETER_POSITION= 0;
    	DATA_LENGTH=7;
        
        return;
        
       }else if(strcmp(PARAMETER_1,"DELAY_ON_TIME_WRITE") == 0){
		
		WRITE_ADDRESS_REGISTER= 0X00CC;
        REGISTER_FUNCTION=0x06;
    	REGISTER_QUANTITY=0X01;
    	SETTING_PARAMETER_POSITION= 61;
    	DATA_LENGTH=7;
        
        return;
        
       }else if(strcmp(PARAMETER_1,"RUN_CONTROLLER") == 0) {
	
		WRITE_ADDRESS_REGISTER= 0X0032;
        REGISTER_FUNCTION=0x06;
    	REGISTER_QUANTITY=0X01;
    	DATA_LENGTH=7;
        
        return;
        
      }else {ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS","COMPANY : %s INVALID MAKE : %s" ,COMPANY_MAKE,MAKE_MODEL);}  
			
			
			
       	            
return;

}else if (strcmp(COMPANY_MAKE,"SELEC") == 0){ /////////////////////////////////////////////  SELEC_EM2M

    
    	REGISTER_FUNCTION=0x04;
    	REGISTER_QUANTITY=0X02;
    	DATA_LENGTH= 9;
    	
    	strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"ENERGY_METER");
    	SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 16;
       
        memset(TEMP_RESULT_FLAG, 0, sizeof(TEMP_RESULT_FLAG));      
		 READ_CONTROLLER_SETTING_LAST_POS=0;
		
		    
    	
      if(strcmp(MAKE_MODEL,"SELEC_EM2M") == 0 ){
		  
		  SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 50;
	   if(SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG && SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG ){
		     
		           memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));    
		       /*  TEMP_RESULT_FLAG[0]  = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,44);
		           if(TEMP_RESULT_FLAG[0]){
			          SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG =false;
	                 }return;*/
	                 
          SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG =false;
          
	        }
		  
			READ_SELEC_ENERGY_METER_EM2M_LIVE_DATA(SLAVE_POS);
			return;	
			
	  }else if (strcmp(MAKE_MODEL,"SELEC_EM368")  == 0 ){
		  
		   SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 16;
		if(SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG  && SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG){
	          
	               memset( SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER_COUNT * sizeof(int16_t));    
	
                      TEMP_RESULT_FLAG[0] = READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,15 );
                  
                      if( TEMP_RESULT_FLAG[0]  ){
			          SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG =false;
			         
	                }return;
                 
           }
           
           READ_SELEC_ENERGY_METER_EM368_C_LIVE__DATA(SLAVE_POS);	

	   return;     
       
       }else if(strcmp(PARAMETER_1,"WRITE_CHECK_VALUE") == 0){

		   WRITE_ADDRESS_REGISTER= 0X0000;
		   REGISTER_FUNCTION=0x04;	 
    	   REGISTER_QUANTITY=0X02;
    	 
      }else if(strcmp(MAKE_MODEL,"SETTING_PAGE") == 0){  
	             if(strcmp(PARAMETER_1,"REFRESH_TRUE") == 0) {
	               
	              READ_CONTROLLER_SETTING_LAST_POS=0;
	             // READ_CONTROLLER_SETTING(SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,3,0x000,15 );
                       
	         
	        }
	           
	           SELEC_EM368_MAPPING( SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL,"GET",0);
	              
	     return;
 
        }
 
    return;
   
   }else if (strcmp(COMPANY_MAKE,"TRINITY") == 0){
	   
	    	   REGISTER_FUNCTION=0x04;
               REGISTER_QUANTITY=0X02;
    	      DATA_LENGTH= 9;
    	
    	strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"ENERGY_METER");
    	SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 16;
         READ_CONTROLLER_SETTING_LAST_POS= 0;
		         
    	
	   	   if(strcmp(MAKE_MODEL,"XPERT LITE")  == 0 ){	
				   SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 0;
	            if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG){
			      SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG = false;
		        }
	  
	           READ_ENERGY_METER_TRINITY_POWER_PRO_LIVE_DATA(SLAVE_POS);	
				  
			  }
	   
    return;  
    
   }else if(strcmp(COMPANY_MAKE,"UNITECH") == 0){
	   
	         strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"SENSORS");
	        
	   	   
	   	   if(strcmp(MAKE_MODEL,"UT-1403")  == 0 ){	
				    SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 4;
				    SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 0;
			   if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG  ){
	
			       SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG = false;
			       SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;
			    }  
			    
			      READ_UNITECH_UT_1403_TEMP_HUMIDITY_MODULE(SLAVE_POS);

	        }
   return;  
  
   }else if(strcmp(COMPANY_MAKE,"SENSORS")  == 0 ){  
	  
	   	   // printf("SENSOR : %s  ",SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE); 
	   	   //  printf("=============MAKE_MODEL : %s  ",SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL); 
	         strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"SENSORS");
	         SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 5; 
	         SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 0;
			
     
		 
		   if(strcmp(MAKE_MODEL,"VIBRATION_SENSOR")  == 0 ){	
			     
			        
			   if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG== false && SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG){
		  	  //   init_vibration_sensor();
			     SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG = true; 
			      SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG = false;

			    }
			  //  vibration_monitor_task(SLAVE_POS);
			     return;
			
	            
	       }else if(strcmp(MAKE_MODEL,"GYROSCOPE_SENSOR")  == 0 ){	

			    if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG == false && I2C_INIT_FLAG == true ){

		  	        if(GYROSCOPE_MAIN_INIT(SLAVE_POS) == ESP_OK){
                       printf("GYROSCOPE_MAIN_INIT\n");
                       snprintf(SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_ID,sizeof(SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_ID),"DEFAULT_GYRO");
                       SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;
                       SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG    = true; 
                       SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;
                  
                     }
               
                }else{
				
			     if(I2C_INIT_FLAG == true && SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG == true ){
			
					 if(SLAVE_DEVICE_COUNT == 1){
					 vTaskDelay(400 / portTICK_PERIOD_MS); } 
	        	     GYROSCOPE_RUNNING_TASK(SLAVE_POS);
	        	     
	              }else{
				    ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS", "INITIAL_DEVICE_READ_FLAG == false OR I2C Initialization failed. Exiting...[%d || %d]",I2C_INIT_FLAG,SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG);
		            }
		         
		          }
	  
                 return;
			  
			     
		  }else if(strcmp(MAKE_MODEL,"AUDIO_RECORDING_SENSOR")  == 0 ){
	             
	              strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"AUDIO_RECORDING_SENSOR");
	              SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 6;
	            
	       	    if (SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG== false){
		  	       // init_microphone();
			        SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG = true; 
			         SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;
			       
			     }
	
                //  RECORDING_AUDIO_WAVE_INIT(SLAVE_POS);
	           
	       }else if(strcmp(MAKE_MODEL,"SMOKE_SENSOR")  == 0 ){	
			
	           
	       }else if(strcmp(MAKE_MODEL,"ANGLE_SENSOR")  == 0 ){	
			
	           
	       }else if(strcmp(MAKE_MODEL,"PRESSURE_SENSOR")  == 0 ){
			   	
			     // strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"PRESSURE_SENSOR");
	             // SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 4;
		            
	           /* strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"SIREN_SYSTEM");
 
	            if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG == false  ){
                 DEFAULT_SIREN_SYSTEM_CONFIGURATION();
                 SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG = true; }
                 
	             vTaskDelay(200 / portTICK_PERIOD_MS);
	             SIREN_EMERGENCY_SYSYTEM(SLAVE_POS);*/
	              

	       }else if(strcmp(MAKE_MODEL,"ACCELERATION_SENSOR")  == 0 ){	
			
	       
	       }else{
			  
			   ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS"," COMPANY : %s INVALID  MAKE : %s" ,COMPANY_MAKE,MAKE_MODEL);
	
			    }
			        			    
}else if (strcmp(COMPANY_MAKE,"SIREN") == 0 || strcmp(COMPANY_MAKE,"SIREN_SYSTEM") == 0){
     	  
     	  REPORT_TRANSMISSION_STATUS_FLAG = false;
     	  SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG = false;
            
            strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"SIREN_SYSTEM");
            SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 9 ; 
            SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 0;
            strcpy(SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_ID,"SIREN_SYSTEM");
            
           if(SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG == false  ){
               //  DEFAULT_SIREN_SYSTEM_CONFIGURATION();
            SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG = true; }
                 
           vTaskDelay(200 / portTICK_PERIOD_MS);
	       SIREN_EMERGENCY_SYSYTEM(SLAVE_POS);
			        			    
}else if (strcmp(COMPANY_MAKE,"OTHERS") == 0){
	
           strcpy(SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,"OTHERS");
           SLAVE_DEVICE[SLAVE_POS].MODEL_READ_SETTING_DONE_FLAG= false;
           SLAVE_DEVICE[SLAVE_POS].INITIAL_DEVICE_READ_FLAG = true; 
        // SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = 5; 
           SLAVE_DEVICE[SLAVE_POS].SETTING_PARAMETER_READ_COUNT = 0;
      
      
           if(SLAVE_DEVICE[SLAVE_POS].CHANNEL_COUNT > 0 &&  SLAVE_DEVICE[SLAVE_POS].OTHER_CHANNEL != NULL){
			  SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT = SLAVE_DEVICE[SLAVE_POS].CHANNEL_COUNT + 4;
              OTHERS_CHANNEL_READ(SLAVE_POS);
	       }     
 
 
 }else{
		ESP_LOGE("GET_DEVICE_CHANNEL_ADDRESS","INVALID COMPANY : %s  MAKE : %s" ,COMPANY_MAKE,MAKE_MODEL);
	    vTaskDelay(100 / portTICK_PERIOD_MS);
	  }
     
    return;
  
  }



void OTHER_PARAMETER_create_json(cJSON *slide, uint8_t POS, uint8_t slide_count, const char *param_name,int P){
	
	 if (slide == NULL || param_name == NULL)
    {
        ESP_LOGE("PID_PARAMETER_create_json", "Invalid input parameter");
        return;
    }
	
     cJSON *parameter_array = cJSON_CreateArray();
	       if (parameter_array == NULL){
            ESP_LOGE("JSON", "Failed to create JSON array");
            return;
         }
        
       cJSON_AddItemToArray(parameter_array , cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].NAME));
       cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].VALUE));
       cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].UNIT));
       cJSON_AddItemToObject(slide, param_name, parameter_array);

   }


void ENERGY_PARAMETER_create_json(cJSON *slide, uint8_t POS, uint8_t slide_count, const char *param_name,int P) {
	
	 if (slide == NULL || param_name == NULL)
    {
        ESP_LOGE("PID_PARAMETER_create_json", "Invalid input parameter");
        return;
    }
	
    cJSON *parameter_array = cJSON_CreateArray();
	       if (parameter_array == NULL){
            ESP_LOGE("JSON", "Failed to create JSON array");
            return;
         }
        
       cJSON_AddItemToArray(parameter_array , cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].NAME));
       cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].VALUE));
       cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].UNIT));
       cJSON_AddItemToObject(slide, param_name, parameter_array);
   
}

void PID_PARAMETER_create_json(cJSON *slide, uint8_t POS, uint8_t slide_count, const char *param_name,int P){
	
    if (slide == NULL || param_name == NULL)
    {
        ESP_LOGE("PID_PARAMETER_create_json", "Invalid input parameter");
        return;
    }

    if (slide_count == 1){
		
		 cJSON *slave_paramerter_OBJ = cJSON_CreateObject();
         if(slave_paramerter_OBJ == NULL) {
         ESP_LOGE("JSON", "Failed to create JSON object.");
           return;
        }
        
        
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "RUN_STOP_STATE", SLAVE_DEVICE[POS].PID_DATA.RUN_STOP_STATE);
        if(SLAVE_DEVICE[POS].PID_DATA.RUN_STOP_STATE_CONDITION == true){
         cJSON_AddStringToObject(slave_paramerter_OBJ, "RUN_STOP_STATE_CONDITION", "ENABLE");
        }else {
		cJSON_AddStringToObject(slave_paramerter_OBJ, "RUN_STOP_STATE_CONDITION", "DISABLE");
	    }

          if (atof(SLAVE_DEVICE[POS].PID_DATA.PARAMETER_VALUE_STR) <= 0 || atof(SLAVE_DEVICE[POS].PID_DATA.SET_VALUE_STR) <= 0){
          vTaskDelay(pdMS_TO_TICKS(3000));
        }
		
       
        cJSON_AddStringToObject(slave_paramerter_OBJ, "PARAMETER_VALUE", SLAVE_DEVICE[POS].PID_DATA.PARAMETER_VALUE_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "SET_VALUE", SLAVE_DEVICE[POS].PID_DATA.SET_VALUE_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "SET_VALUE_LOW", SLAVE_DEVICE[POS].PID_DATA.SET_VALUE_LOW_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "SET_VALUE_HIGH", SLAVE_DEVICE[POS].PID_DATA.SET_VALUE_HIGH_STR);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_UNIT", SLAVE_DEVICE[POS].PID_DATA.INDICATOR_UNIT);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "INDICATOR_UNIT_STR", SLAVE_DEVICE[POS].PID_DATA.INDICATOR_UNIT_STR);
   
     /* cJSON_AddStringToObject(slave_paramerter_OBJ, "HEATING_SIDE_MV", SLAVE_DEVICE[POS].PID_DATA.HEATING_SIDE_MV_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "COOLING_SIDE_MV", SLAVE_DEVICE[POS].PID_DATA.COOLING_SIDE_MV_STR);*/
      
/*        cJSON_AddStringToObject(slave_paramerter_OBJ, "SOFT_ALARM_ALERT", SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR);
        snprintf(SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR,sizeof(SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR),"[%s]-%s",SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.ALARM_MAX_ALERT, SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "SOFT_ALARM_THRESHOLD", SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "SOFT_THRESHOLD_VALUE", SLAVE_DEVICE[POS].SOFT_ALARM_SETTING.ALARM_MAX_ALERT);*/
        
        
        
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_AL1", SLAVE_DEVICE[POS].PID_DATA.INDICATOR.AL1);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_AL2", SLAVE_DEVICE[POS].PID_DATA.INDICATOR.AL2);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_OUT_1", SLAVE_DEVICE[POS].PID_DATA.INDICATOR.OUT_1);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_OUT_2", SLAVE_DEVICE[POS].PID_DATA.INDICATOR.OUT_2);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "INDICATOR_MAN", SLAVE_DEVICE[POS].PID_DATA.INDICATOR.MAN);
        
        
        cJSON_AddStringToObject(slave_paramerter_OBJ, "PRO_STEPS", SLAVE_DEVICE[POS].PID_DATA.PROFILE_STEP_COUNT_STR);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "PRO_TARGET", SLAVE_DEVICE[POS].PID_DATA.PROFILE_CYCLE_COUNT_STR);
        cJSON_AddNumberToObject(slave_paramerter_OBJ, "ALARM_ON_DELAY_TIME",  SLAVE_DEVICE[POS].PID_DATA.ALARM_ON_TIME_DELAY);
        cJSON_AddStringToObject(slave_paramerter_OBJ, "ALARM_END_DELAY", SLAVE_DEVICE[POS].PID_DATA.ALARM_ON_TIME_DELAY_STR);
        
        cJSON_AddItemToObject(slide, param_name, slave_paramerter_OBJ);
        
       }else{
		   
	      cJSON *parameter_array = cJSON_CreateArray();
	       if (parameter_array == NULL){
            ESP_LOGE("JSON", "Failed to create JSON array.");
            return;
           }
        
        
            cJSON_AddItemToArray(parameter_array , cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].NAME));
            cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].VALUE));
            cJSON_AddItemToArray(parameter_array,  cJSON_CreateString(  SLAVE_DEVICE[POS].SLIDE_PARAMETER[P].UNIT));
        
            cJSON_AddItemToObject(slide, param_name, parameter_array);
           
   
            }
           
   
   
}


 
 esp_err_t LIVE_DATA_CONVERT_JSON(){
	 
    bool GOT_MUTEX = false;
	 if(START_LIVE_DATA_MUTEX) {
	  if (xSemaphoreTake(live_data_mutex, pdMS_TO_TICKS(100)) != pdTRUE){
          ESP_LOGW("LIVE_DATA", "Could not take mutex, function skipped");
          return false;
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
    
    cJSON_AddNumberToObject(root, "SLAVE_COUNT", SLAVE_DEVICE_COUNT);
    cJSON_AddStringToObject(root, "DCN_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(root, "DCN_SERIAL_NO", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(root, "DCN_MAC", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(root, "DCN_UPTIME",         DEVICE_LOGGER.DCN_UPTIME_STR);
    cJSON_AddStringToObject(root, "AREA_NAME",         DEVICE_LOGGER.DCN_AREA_NAME);
    cJSON_AddStringToObject(root, "ZONE_NAME",         DEVICE_LOGGER.DCN_ZONE_NAME);
    cJSON_AddStringToObject(root, "GROUP_NAME",         DEVICE_LOGGER.DCN_GROUP_NAME);
    cJSON_AddStringToObject(root, "SYSTEM_STATUS",         DEVICE_LOGGER.DCN_SYSTEM_STATUS);
  
    //cJSON_AddNumberToObject(root, "WIFI_CONNECTED_RSSI", WIFI_CREDENTIAL.RSSI_DBI);
   // cJSON_AddNumberToObject(root, "WIFI_CONNECTED_RSSI_PER",WIFI_CREDENTIAL.RSSI_PER);
   
   
    cJSON_AddStringToObject(root, "WIFI_CONNECTED_RSSI_EVA_STR",WIFI_CREDENTIAL.RSSI_EVA_STR);
    snprintf(TEMP_CHAR_20_STR,sizeof(TEMP_CHAR_20_STR),"%d dbi:(%d%%)",WIFI_CREDENTIAL.RSSI_DBI,WIFI_CREDENTIAL.RSSI_PER);
    cJSON_AddStringToObject(root, "WIFI_STRENGTH", TEMP_CHAR_20_STR);
    
    
   // cJSON_AddStringToObject(root, "HOOTER_FEEDBACK",HOOTER_FEEDBACK_STR);
   cJSON_AddStringToObject(root, "HOOTER_FEEDBACK_BUTTON",HOOTER_FEEDBACK_BUTTON_STATE_STR);
    
 
    for (uint8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
		
        cJSON *DEVICE_OBJ = cJSON_CreateObject();
        if(!DEVICE_OBJ){
         ESP_LOGE("HTTP_LIVE_DATA", "DEVICE_OBJ error");
         if( root){cJSON_Delete(root); }
          if(START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
         return ESP_FAIL;
        }
          
         cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_TYPE", SLAVE_DEVICE[i].SLAVE_TYPE_STR);
       

        // if(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.HOOTER_TURN_OFF_ACK_FEEDBAK == true){
        //    // cJSON_AddStringToObject(DEVICE_OBJ, "HOOTER_FEEDBACK", "FEEDBACK_ACK");


        //     sprintf(TEMP_CHAR_40_STR, "%s|F_AK", SLAVE_DEVICE[i].SLAVE_NAME);
        // }else{

        //      if(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.HOOTER_TURN_ON_SLAVE == true){
        //        sprintf(TEMP_CHAR_40_STR, "%s|F_HT", SLAVE_DEVICE[i].SLAVE_NAME);
        //      }else{  
        //         sprintf(TEMP_CHAR_40_STR, "%s|F_NR", SLAVE_DEVICE[i].SLAVE_NAME); 
        //     }

           
        //    //  cJSON_AddStringToObject(DEVICE_OBJ, "HOOTER_FEEDBACK", "NORMAL");
        // }

          // cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_NAME",TEMP_CHAR_40_STR);

         cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_NAME",    SLAVE_DEVICE[i].SLAVE_NAME);
         
         cJSON_AddNumberToObject(DEVICE_OBJ, "SLAVE_ID", SLAVE_DEVICE[i].SLAVE_ID);
         cJSON_AddNumberToObject(DEVICE_OBJ, "SLAVE_NO", i + 1);
         cJSON_AddStringToObject(DEVICE_OBJ, "SLAVE_MAKE", SLAVE_DEVICE[i].COMPANY_MAKE);
         cJSON_AddStringToObject(DEVICE_OBJ, "SLAVE_MODEL", SLAVE_DEVICE[i].MAKE_MODEL);
         
        cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_BATCH_STATE", SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE);
        cJSON_AddStringToObject(DEVICE_OBJ, "SOFT_ALARM_ALERT", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR);
      
      if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SIREN_SYSTEM") != 0){
	
         cJSON_AddStringToObject(DEVICE_OBJ, "DEVICE_BATCH_ID", SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID);  //BATCH 
         cJSON_AddStringToObject(DEVICE_OBJ, "PRODUCT_NAME", SLAVE_DEVICE[i].BATCH_STATE.PRODUCT_NAME);
         cJSON_AddStringToObject(DEVICE_OBJ, "PRODUCT_CODE", SLAVE_DEVICE[i].BATCH_STATE.PRODUCT_CODE);
         
         
         cJSON_AddNumberToObject(DEVICE_OBJ, "DECIMAL_POINT_INTEGER",SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER);
         cJSON_AddStringToObject(DEVICE_OBJ, "CONTROLLER_PIN", SLAVE_DEVICE[i].ALARM_OUTPUT_PIN_STR);
         cJSON_AddNumberToObject(DEVICE_OBJ, "RUN_STOP_STATE", SLAVE_DEVICE[i].RUN_STOP_STATE);   
     

        if(SLAVE_DEVICE[i].RUN_STOP_STATE_CONDITION == true){
         cJSON_AddStringToObject(DEVICE_OBJ, "RUN_STOP_STATE_CONDITION", "ENABLE");
        }else{
		cJSON_AddStringToObject(DEVICE_OBJ, "RUN_STOP_STATE_CONDITION", "DISABLE");
	    }

         // snprintf(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR,sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR),"[%s]-%s",SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MAX_ALERT, SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT);
      
       //   cJSON_AddStringToObject(DEVICE_OBJ, "SOFT_ALARM_THRESHOLD", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_THRESHOLD_STR);
      //    cJSON_AddStringToObject(DEVICE_OBJ, "SOFT_THRESHOLD_VALUE", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MAX_ALERT);
         // cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_ACTION", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT);
         
         cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_PARAMETER_NAME", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_PARAMETER_NAME);
         cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_LOW_THRESHOLD", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MIN_ALERT);
       
         cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_HIGH_THRESHOLD", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_MAX_ALERT);
         cJSON_AddBoolToObject(  DEVICE_OBJ, "ALARM_HYS_THRESHOLD_CHECK", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_HYS_THRESHOLD_CHECK);
         cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_HYS_THRESHOLD_PAR_NAME", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_HYS_THRESHOLD_PARAMETER_NAME);
         cJSON_AddStringToObject(DEVICE_OBJ, "ALARM_HYS_THRESHOLD", SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_THRESHOLD);
        }
         
        
       if (SLAVE_DEVICE[i].SLIDE_COUNT > 10){
        ESP_LOGE("HTTP_LIVE_DATA","Invalid SLIDE_COUNT=%d",SLAVE_DEVICE[i].SLIDE_COUNT);
          cJSON_Delete(DEVICE_OBJ);      // <-- Missing
        continue;
      }
      
       
        if (SLAVE_DEVICE[i].SLIDE_COUNT < 10){
			
			  cJSON_AddNumberToObject(DEVICE_OBJ, "COUNT_SLIDE", SLAVE_DEVICE[i].SLIDE_COUNT);
			  
        for (uint8_t SLIDE_INDEX = 1; SLIDE_INDEX <= SLAVE_DEVICE[i].SLIDE_COUNT; SLIDE_INDEX++){
			
      
            
            cJSON *slide_PARAMETER = cJSON_CreateObject();
            if(!slide_PARAMETER){
            ESP_LOGE("HTTP_LIVE_DATA", "slide_PARAMETER error");
               if( DEVICE_OBJ){cJSON_Delete(DEVICE_OBJ); }
               if( root){cJSON_Delete(root); }
             if(START_LIVE_DATA_MUTEX && GOT_MUTEX) {xSemaphoreGive(live_data_mutex);}
              return ESP_FAIL;
            }
            
            for (uint8_t h = 0; h < SLAVE_DEVICE[i].SLIDE_HEADER_COUNT; h++){
			
                if (SLAVE_DEVICE[i].SlideHeader[h].slide_no == SLIDE_INDEX) {
                    cJSON_AddStringToObject(slide_PARAMETER, "SLIDE_HEADER", SLAVE_DEVICE[i].SlideHeader[h].header);
                }
            }
            
            if (SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT < 30){
				
               //   cJSON_AddNumberToObject(slide_PARAMETER, "SLIDE_PARAM_COUNT", SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT);
                  
            for (uint8_t SLIDE_PARAMETER_POS = 0, count = 1; SLIDE_PARAMETER_POS < SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT ; SLIDE_PARAMETER_POS++){
				
                if (SLAVE_DEVICE[i].SLIDE_PARAMETER[SLIDE_PARAMETER_POS].slide_no == SLIDE_INDEX){
					
                    sprintf(TEMP_CHAR_20_STR, "PARA_%d", count++);
                    
                    if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "PID") == 0){
						
                         PID_PARAMETER_create_json(slide_PARAMETER, i, SLIDE_INDEX, TEMP_CHAR_20_STR,SLIDE_PARAMETER_POS);
                  
                    }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SIREN_SYSTEM") == 0){
						
						    SIREN_SYSTEM_create_json(slide_PARAMETER, i, SLIDE_INDEX, TEMP_CHAR_20_STR ,SLIDE_PARAMETER_POS);
						    
                    }else if (strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "ENERGY_METER") == 0){
						
				          ENERGY_PARAMETER_create_json(slide_PARAMETER, i, SLIDE_INDEX, TEMP_CHAR_20_STR ,SLIDE_PARAMETER_POS);
                        
                    }else if (strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "OTHERS") == 0 || strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0){
						
						 OTHER_PARAMETER_create_json(slide_PARAMETER, i, SLIDE_INDEX, TEMP_CHAR_20_STR ,SLIDE_PARAMETER_POS);
                    }			
                   
                   }
            
             } 
            
          }else{  ESP_LOGE("HTTP_LIVE_DATA", "ERROR SLIDE_PARAMETER_COUNT %d/30 ",SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT); }

              sprintf(TEMP_CHAR_20_STR, "SLIDE_%d", SLIDE_INDEX);
            cJSON_AddItemToObject(DEVICE_OBJ, TEMP_CHAR_20_STR, slide_PARAMETER);
        
        
        }/// SLAVE LOOP

    
        snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "SLAVE_%d", i + 1);
        cJSON_AddItemToObject(root, TEMP_CHAR_20_STR, DEVICE_OBJ);
        
     }else{    ESP_LOGE("HTTP_LIVE_DATA", "ERROR SLIDE_COUNT  %d/10 ",SLAVE_DEVICE[i].SLIDE_COUNT);  }
 }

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
  

  
 esp_err_t LIVE_DATA_GET_HANDLER(httpd_req_t *req){

  REQUEST_HEADER(req);
  
  if(req->method == HTTP_GET && httpd_ws_get_fd_info(req->handle, httpd_req_to_sockfd(req)) == HTTPD_WS_CLIENT_HTTP ){
		  
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    
    httpd_resp_set_hdr(req, "Connection", "keep-alive"); 
    
    ESP_LOGI("LIVE_DATA_GET_HANDLER", "ACTIVE CLIENT(FD=%d) -> HTTP CONNECTION", httpd_req_to_sockfd(req));
    

    err = LIVE_DATA_CONVERT_JSON();
    
    if(err == ESP_OK && LIVE_DATA_CONTENT){
    
    httpd_resp_set_type(req,"application/json");
    httpd_resp_send(req, LIVE_DATA_CONTENT, HTTPD_RESP_USE_STRLEN);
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


void LOG_CSV_REPORT_DATA_IN_SDCARD(uint8_t i,time_t WRITE_THRESHOLD ,time_t CURRENT_TIME_REPORT , bool force_write){
	
	
	if(!SD_CARD_INITALIZE_SUCCESS_FLAG){
			HANDLE_SD_CARD_ERROR();

		}
	
     if(force_write){
	     
	      WRITE_THRESHOLD = 1;
          SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;
          
	}else if(!SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG){
		 return;
	 }

	    

	
    if(  SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP == 0 && WRITE_THRESHOLD > 0 && CURRENT_TIME_REPORT > 0) { // next_boundary
	     SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP = ((CURRENT_TIME_REPORT / WRITE_THRESHOLD) + 1) * WRITE_THRESHOLD;
         ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD", " FIRST INIT Slave[%d] LAST_TIME_FILE_STAMP: %s hh_mm_ss", i,  seconds_to_hms_STR(SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP,10));
      
      }

      
       if(SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP > CURRENT_TIME_REPORT && !force_write ){
			 
         ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","WAITING .........FOR REPORT CURRENT_TIME_REPORT SYNCRONIZATION");
       ///  ESP_LOGW("LOG_CSV_REPORT_DATA_IN_SDCARD", "SLAVE_DEVICE[%d] : LAST_TIME_FILE_STAMP > CURRENT_TIME_REPORT DIFFERENCE : %s hh_mm_ss" ,i ,seconds_to_hms_STR(time_DIFFERENENCE,10));
         printf("CURRENT_TIME :[%s] ",seconds_to_hms_STR(CURRENT_TIME_REPORT,10));
         printf("LAST_TIME_FILE_STAMP :[%s] hh_mm_ss \n",seconds_to_hms_STR(SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP,10));
         return;
     }
     
     
       time_t  time_DIFFERENENCE =0;
       
       if (CURRENT_TIME_REPORT >= SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP){
          
           time_DIFFERENENCE = CURRENT_TIME_REPORT - SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP;
      
       } else if(!force_write) {
        ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "TIME ERROR: CURRENT < LAST");
        return;
     }  
     
        /* ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","SLAVE:[%d] TIME DIFF/SCAN_RATE:  %llu/%llu  ",i ,time_DIFFERENENCE,WRITE_THRESHOLD);
         ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","CURRENT_TIME : %s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME_REPORT,10));
         ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","LAST_TIME_FILE_STAMP :%s hh_mm_ss",seconds_to_hms_STR(SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP,10));
       */
         
        
     
     
      /*   if(force_write){
		WRITE_THRESHOLD = 1; }
        
     if(force_write){
		  ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "FORCE LOG REPORT DATA TRIGGER AND  REPORT_TRANSMISSION_STATUS_FLAG IS  FALSE");
		  REPORT_TRANSMISSION_STATUS_FLAG = true;
          SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG = true;
         }*/


        if(  WRITE_THRESHOLD <= 0 &&  DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT  <= 0 ){ //&& time_DIFFERENENCE >=  WRITE_THRESHOLD
		  ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD","SD PARAMETER ERROR  WRITE_THRESHOLD :%llu  || AUTOMATION_STORAGE_COUNT : %d   is ZERO \n",WRITE_THRESHOLD,DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT);
		
			FILE_WRITING_READING_FLAG = false; 
			return;
          }
          
	    if (force_write){ // Just use CURRENT_TIME_REPORT directly, DO NOT update LAST_TIME_FILE_STAMP
          
           if(REPORT_DEBUG){ ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","FORCE WRITE REPORT DATA CURRENT_TIME :%s hh_mm_ss",seconds_to_hms_STR(CURRENT_TIME_REPORT,10));}
      
        }else if (force_write == false && time_DIFFERENENCE >= WRITE_THRESHOLD){ // Normal scheduled logging  //EXACT TIME SEQENCE SIENCE START /// NOT PROPER BOUNDRIES
                                                                                 // Align to the last exact multiple
            int intervals = time_DIFFERENENCE / WRITE_THRESHOLD;                 // Update LAST_TIME_FILE_STAMP exactly to the used timestamp
            SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP  = SLAVE_DEVICE[i].LAST_TIME_FILE_STAMP + (intervals * WRITE_THRESHOLD);
           
           
        }else{
            return; // Not enough time passed for normal write
             }

	 //REPORT_DEBUG = 1;
	 
	 
	 if(SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG  && SD_CARD_INITALIZE_SUCCESS_FLAG){
		   
		   
      uint16_t CSV_DATA_len = 0;
      char     TIME_buffer[20]; 
      char     DATE_buffer[30];
      struct tm timeinfo;
      static char  FILE_FOLDER_PATH[160];
   	  struct stat st;
   
       if(FILE_WRITING_READING_FLAG == true){  
	     vTaskDelay(300 / portTICK_PERIOD_MS);
        }FILE_WRITING_READING_FLAG = true;       
		   
			  
   	      snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s/%s/%s/%s/%s.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID);
   	      
   	      if (stat(FILE_FOLDER_PATH, &st) != 0){
		  ESP_LOGW("LOG_CSV_REPORT_DATA_IN_SDCARD", "BATCH CREATING_MISSING_DIRECTORY: %s \n", FILE_FOLDER_PATH);
		 err = LOG__FILE_FOLDER_SDCARD(i,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,DATE_TIME_STR,SLAVE_DEVICE[i].COMPANY_MAKE, SLAVE_DEVICE[i].MAKE_MODEL);
         if(err != ESP_OK){ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "FAILED TO CREATE FILE AND FOLDER DIRECTORY: %s \n", FILE_FOLDER_PATH);
          FILE_WRITING_READING_FLAG = false;       
          return; }
          vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
          }
	 
	 
	
        memset(CSV_DATA,0,sizeof(CSV_DATA));
      
	   localtime_r(&CURRENT_TIME_REPORT , &timeinfo);
       snprintf(TIME_buffer, sizeof(TIME_buffer),"%02d:%02d:%02d",timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
       snprintf(DATE_buffer,sizeof(DATE_buffer), "%d/%02d/%02d",timeinfo.tm_year + 1900, timeinfo.tm_mon + 1,timeinfo.tm_mday);
   
     if(REPORT_DEBUG){  ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD", "SLAVE_TYPE_STR : %s \n",SLAVE_DEVICE[i].SLAVE_TYPE_STR); }

        
       if (strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "PID") == 0){	
		  
		   //const char *PID_headers[] = {"DATE","TIME", " PV  ", "  SV  ","MODE" ,"OUT1",  "PROF DUR / S.P ", "CYC.NO / STEPS", "STEP_ELASPE", "TOT_ELASPE", "PRO STATUS", "AL_THRES", "AL_STATUS"};
           //fprintf(file,"SR_NO,DATE,TIME,DCN-MAC,DCN SR-NO,DCN-NAME,DEVICE_ID,MAKE,MODEL,DEVICE NAME,BATCH_ID,PV,SV,MODE,OUT1,PROF DUR/S.P ,CYC NO/STEPS,AL1 LOW,AL1 HIGH,AL1 ON DELAY,AL1 STATUS,SOFT-AL-LOW,SOFT-AL-HIGH,SOFT-AL-STATUS,DATA_COUNT\n");
           //CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%20s,%20s,%32s,%4d,%24s,%24s,%30s,%30s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%16s\n",
           
          
   
   
     if (atof(SLAVE_DEVICE[i].PID_DATA.PARAMETER_VALUE_STR) <= 0 || atof(SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR) <= 0){
     vTaskDelay(pdMS_TO_TICKS(3000));
     }

             CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%20s,%20s,%20s,%20s,%20s,%20s,%7s - %7s,%20s,%20s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             
           //NVS_STORAGE.ESP32_MAC_ADDRESS_STR,
           //NVS_STORAGE.SERIAL_NUMBER_STRING,
           //DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,
           //SLAVE_DEVICE[i].SLAVE_ID, 
           //SLAVE_DEVICE[i].COMPANY_MAKE,
          // SLAVE_DEVICE[i].MAKE_MODEL,
          
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             
             SLAVE_DEVICE[i].PID_DATA.PARAMETER_VALUE_STR,
             SLAVE_DEVICE[i].PID_DATA.SET_VALUE_STR,
             (SLAVE_DEVICE[i].PID_DATA.RUN_STOP_STATE == 1 )? "STOP":"RUN",
             (SLAVE_DEVICE[i].PID_DATA.INDICATOR.OUT_1 != 1 )? "OFF":"ON", 
              SLAVE_DEVICE[i].PID_DATA.PROFILE_CYCLE_COUNT_STR,
    
              SLAVE_DEVICE[i].PID_DATA.RAMP_UP_STR ,
              SLAVE_DEVICE[i].PID_DATA.RAMP_DOWN_STR ,
              SLAVE_DEVICE[i].PID_DATA.PROFILE_STEP_COUNT_STR,  
           
              SLAVE_DEVICE[i].PID_DATA.RUNNING_STEP_TIME_ELAPSE_STR,
              SLAVE_DEVICE[i].PID_DATA.PROFILE_TIME_ELAPSE_STR,
              SLAVE_DEVICE[i].PID_DATA.PROFILE_STATUS_STR,
              
              SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
              //SLAVE_DEVICE[i].PID_DATA.PROFILE_TIME_UP 
    ); 
   
        }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "ENERGY_METER") == 0){
		  
	        char  ENERGY_METER_DATA_POWER[45];
          snprintf(ENERGY_METER_DATA_POWER ,sizeof(ENERGY_METER_DATA_POWER),"%s/%s/%s",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20,SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21,SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22);
        
        
         // CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%20s,%20s,%32s,%4d,%24s,%24s,%30s,%30s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%16s",
             CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%25s",
                    
             DATE_buffer,
             TIME_buffer,
            //NVS_STORAGE.ESP32_MAC_ADDRESS_STR,
           //  NVS_STORAGE.SERIAL_NUMBER_STRING,
           //  DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,
           //  SLAVE_DEVICE[i].SLAVE_ID, 
           //  SLAVE_DEVICE[i].COMPANY_MAKE,
           //  SLAVE_DEVICE[i].MAKE_MODEL,
           
             SLAVE_DEVICE[i].SLAVE_NAME,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,  
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19,
             ENERGY_METER_DATA_POWER,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13,
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
           
            
       );    
              
        }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0 && strcmp(SLAVE_DEVICE[i].COMPANY_MAKE, "SENSORS") == 0 && strcmp(SLAVE_DEVICE[i].MAKE_MODEL, "VIBRATION_SENSOR") == 0 ){
		  
		     CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
      
         ); 
	
       }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0 && strcmp( SLAVE_DEVICE[i].COMPANY_MAKE, "SENSORS") == 0 && strcmp(SLAVE_DEVICE[i].MAKE_MODEL, "GYROSCOPE_SENSOR") == 0 ){
		  
		     CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
      
         ); 
         
         } else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0 && strcmp( SLAVE_DEVICE[i].COMPANY_MAKE, "SENSORS") == 0 && strcmp(SLAVE_DEVICE[i].MAKE_MODEL, "TEMPERATURE_SENSOR") == 0 ){
		  
		  CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
      
         ); 
         
          } else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0 && strcmp( SLAVE_DEVICE[i].COMPANY_MAKE, "SENSORS") == 0 && strcmp(SLAVE_DEVICE[i].MAKE_MODEL, "PRESSURE_SENSOR") == 0 ){
		  
		   CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
      
         ); 
         
         
          }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SENSORS") == 0 && strcmp( SLAVE_DEVICE[i].COMPANY_MAKE, "UNITECH") == 0 && strcmp(SLAVE_DEVICE[i].MAKE_MODEL, "UT-1403") == 0 ){
		  
		   CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%32s,%20s,%20s,%25s",
             
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
             SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,
             SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,
           //  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
      
         ); 
        
        } else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "SIREN_SYSTEM") == 0 ){

			//	  STATUS EVENT_ID EVENT_NAME EVENT_SOURCE DURATION ACK_REQUIRED ACK_RECEIVED ACK_SOURCE SIREN_STATE ALARM_ALERT
		   CSV_DATA_len = snprintf(CSV_DATA, 513,"%14s,%14s,%32s,%32s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%20s,%25s",
              
             DATE_buffer,
             TIME_buffer,
             SLAVE_DEVICE[i].SLAVE_NAME, 
            SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
           //  SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE,
  
             SIREN_RUNTIME.ALARM_STATUS,
             SIREN_RUNTIME.ACTIVE_EVENT_ID,
             SIREN_RUNTIME.ACTIVE_EVENT_NAME,
             SIREN_RUNTIME.ALARM_SOURCE,
             SIREN_RUNTIME.ALARM_DURATION_STR,
             (SIREN_RUNTIME.ACK_REQUIRED == 1 )? "YES":"NO",
             (SIREN_RUNTIME.ACK_RECEIVED == 1 )? "YES":"NO", 
             SIREN_RUNTIME.ACK_SOURCE,
             //(SIREN_RUNTIME.SIREN_STATE == 1 )? "ON":"OFF",
 
             SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR
         ); 
        
         
   }else if(strcmp(SLAVE_DEVICE[i].SLAVE_TYPE_STR, "OTHERS") == 0 && SLAVE_DEVICE[i].CHANNEL_COUNT > 0 &&  SLAVE_DEVICE[i].OTHER_CHANNEL != NULL){
	

     CSV_DATA_len = snprintf(CSV_DATA, sizeof(CSV_DATA),"%14s,%14s,%32s,%32s,%32s",
        
        DATE_buffer,
        TIME_buffer,
        SLAVE_DEVICE[i].SLAVE_NAME,
        SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,
        SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE);

        for (uint8_t j = 0; j < SLAVE_DEVICE[i].CHANNEL_COUNT; j++){
       
           int len = snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR),",%s(%s)",
           
           // SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_NAME,
            SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_VALUE_STR,
            SLAVE_DEVICE[i].OTHER_CHANNEL[j].CHANNEL_UNIT
            
            );

       if(CSV_DATA_len + len + 25 < sizeof(CSV_DATA)){
        memcpy(&CSV_DATA[CSV_DATA_len], TEMP_CHAR_20_STR, len);
        CSV_DATA_len += len;
        CSV_DATA[CSV_DATA_len] = '\0';
       }
   }

   CSV_DATA_len += snprintf(CSV_DATA + CSV_DATA_len,sizeof(CSV_DATA) - CSV_DATA_len,",%25s",SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR);
         
       
         
        }else{
			
			 memset(CSV_DATA,0,sizeof(CSV_DATA));
			 ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD","UNMATCH SLAVE TYPE: %s  COMPANY :%s MAKE :%s",SLAVE_DEVICE[i].SLAVE_TYPE_STR ,SLAVE_DEVICE[i].COMPANY_MAKE,SLAVE_DEVICE[i].MAKE_MODEL);
			return; 
			
	  	    }
	  	    
	   if(REPORT_DEBUG){	    
      // ESP_LOGW("CSV", "CSV DATA: %s",CSV_DATA);  
     // ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD","CSV length: %d", CSV_DATA_len); 
     }



       
   
   	   
   	    
   
   	  
   	  /*  if(SD_CARD_INITALIZE_SUCCESS_FLAG ){
        
   	    snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH),"%s/%s/%s/%s/%s.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,"DEVICE_RECORDS");
   	    
   	    if(stat(FILE_FOLDER_PATH, &st) != 0){
	       ESP_LOGW("CSV_RECORD_DATA", "CREATING_MISSING_DIRECTORY: %s", FILE_FOLDER_PATH);
           LOG__FILE_FOLDER_SDCARD( i,DEVICE_LOGGER.DCN_FOLDER_NAME, DEVICE_LOGGER.SLAVE_FOLDER_NAME, SLAVE_DEVICE[i].SLAVE_NAME, "DEVICE_RECORDS", DATE_TIME_STR, SLAVE_DEVICE[i].COMPANY_MAKE, SLAVE_DEVICE[i].MAKE_MODEL);
           vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);   
        } 
        
          if(stat(FILE_FOLDER_PATH, &st) == 0  && SD_CARD_INITALIZE_SUCCESS_FLAG){
         err = WRITE_DATA_IN_FILE(FILE_FOLDER_PATH ,CSV_DATA ,CSV_DATA_len,6000);
   	      vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
		  } 

		}*/
		
   	    
           
           if( stat(FILE_FOLDER_PATH, &st) == 0){
				//ESP_LOGI("LOG_CSV_REPORT_DATA_IN_SDCARD", "LOG REPORT TO BATCH FILE: %s CSV DATA[%d]: %s \n", FILE_FOLDER_PATH ,CSV_DATA_len, CSV_DATA);
            err = WRITE_DATA_IN_FILE(FILE_FOLDER_PATH ,CSV_DATA ,CSV_DATA_len,6000);
            
          }else{
		     		 ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "BATCH FILE ERROR OR SD CARD : %s \n", FILE_FOLDER_PATH);
		       }
		   
		   
		   
		   
		   /////////////////
		   
		   if(MQTT_CONNECTED_FLAG  && err == ESP_OK ){
			   
			     FILE_WRITING_READING_FLAG = false;
		         WRITE_DATA_TO_SBC_MQTT(FILE_FOLDER_PATH,CSV_DATA,1,1,1,1,false); 
		       
 
  
   	      }else if( err == ESP_OK && !MQTT_CONNECTED_FLAG && REPORT_DATA_SYNC){
	         
	          snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s/%s/%s/%s/%s_REPORT_DATA_SYNC.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID); 				 

			     if(stat(FILE_FOLDER_PATH, &st) != 0){
				  			
				    vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);   
		            ESP_LOGW("LOG_CSV_REPORT_DATA_IN_SDCARD", "REPORT_DATA_SYNC CREATING_MISSING_DIRECTORY: %s", FILE_FOLDER_PATH);
		            memset(FILE_FOLDER_PATH ,0,sizeof(FILE_FOLDER_PATH));
		            snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s_REPORT_SYNC",SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID);
		            memset(FILE_FOLDER_PATH ,0,sizeof(FILE_FOLDER_PATH));
		            err = LOG__FILE_FOLDER_SDCARD(i,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,FILE_FOLDER_PATH,DATE_TIME_STR,SLAVE_DEVICE[i].COMPANY_MAKE, SLAVE_DEVICE[i].MAKE_MODEL);
                     if(err != ESP_OK){ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "FAILED TO CREATE FILE AND FOLDER DIRECTORY: %s \n", FILE_FOLDER_PATH);
                      FILE_WRITING_READING_FLAG = false; 
                      return; }
         
                    
                    snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s/%s/%s/%s/%s_REPORT_SYNC.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[i].SLAVE_NAME,SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID); 				 
                     vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
               }
			 
			 
		           if(stat(FILE_FOLDER_PATH, &st) == 0){
                       WRITE_DATA_IN_FILE(FILE_FOLDER_PATH ,CSV_DATA ,CSV_DATA_len,6000);
	            
	               }else{
					
		     		 ESP_LOGE("LOG_CSV_REPORT_DATA_IN_SDCARD", "REPORT_DATA_SYNC OR SD CARD : %s \n", FILE_FOLDER_PATH);
		     	  }     
			         
			      
		 } ////SYNC REPORT 			      
			 
             
        }else{
			if(REPORT_DEBUG){ESP_LOGW("LOG_CSV_REPORT_DATA_IN_SDCARD","SD CARD INT OR BATCH FLAG NOT TRIGGER\n");}
			FILE_WRITING_READING_FLAG = false; 
			return;
			
          }
			   
			
			

   
    
   
  	 
 		
  FILE_WRITING_READING_FLAG = false;    
  return;
}

////////////////////////////////////////////////////////////////////////////////////////////////SD CARD ////////////////////////////////////////////////////////////////////////

   	    
typedef struct {
 
 
     char *      PARAMETER_NAME;
     uint32_t    MODBUS_ADDRESS;
     char        INPUT_TYPE[15];
     uint8_t     OPTION_COUNT;
     
     
  struct {
	  
         char *key;
         char *value;
        
          } OPTION_KEY_VALUE[30]; 
     
     uint16_t DECIMAL_SCALING_POINT;
      
     float    MIN_VALUE;
     float    MAX_VALUE;
     
     uint16_t   CURRENT_VALUE;
     uint8_t    CURRENT_VALUE_POSITION;
     
     char       VALUE_TYPE[15]; // "uint8_t", "uint16_t", "float"
     uint16_t   DEFAULT_VALUE;
     char       UNIT[15];
     uint8_t    LEVEL;

} modbus_MAPPING_SETTING_t;






/*uint8_t selected_positions[125];
uint8_t position=0;
 uint8_t  COUNT= 0;
 uint8_t M_POS =0;
 char group_name[20];
 char TEMP_VALUE_MIN_STR[14];
 char TEMP_VALUE_MAX_STR[14];
 float max_value = 0;
 float  min_value = 0;
 //char TEMP_CHAR_20_STR[10];
 uint32_t address ;
 char address_key[15];*/
 
 
void GENERATE_SLAVE_SETTING_JSON(modbus_MAPPING_SETTING_t *mappings, const char *SETTING_MODE ,uint8_t PARAMETER_COUNT,uint8_t SLAVE_POS){
	
	
	
	HEAP_STACK_MEMORY_PRINT("GENERATE_SLAVE_SETTING_JSON READ");
         
         char     TEMP_VALUE_MIN_STR[14] = {0};
char     TEMP_VALUE_MAX_STR[14] = {0};
uint32_t address ;
 
         
         char address_key[20];
         float max_value = 0;
         float  min_value = 0;
         
    cJSON *root = cJSON_CreateObject();
    if(!root){
       ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","GENERATE_SLAVE_SETTING_JSON: root object creation failed\n");
        return;
    }


 
    cJSON *PARAMETER = cJSON_CreateObject();
     if (!PARAMETER){
         ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","GENERATE_SLAVE_SETTING_JSON: PARAMETER object creation failed\n");
         
        if(root){cJSON_Delete(root);}
        return;
    }
   
     if(strcmp(SETTING_MODE,"SELECT")==0){
		
     COUNT = position;
    
      }else{
		  
       COUNT =  PARAMETER_COUNT;
		  
	     }
     
    
     
     //min _max 
     
      int16_t DECIMAL_POINT_INTEGER = SLAVE_DEVICE[SLAVE_POS].DECIMAL_POINT_INTEGER; 
    //int16_t DECIMAL_POINT_INTEGER = 10;
    
     for (int i = 0; i < COUNT; i++) {
		 
		 
     if(strcmp(SETTING_MODE,"SELECT")==0){
		 
		 M_POS  =  selected_positions[i];
		  //printf("SLECTED POSITION :[%d]:%d\n",i,M_POS);
		 
   }else{
	   
	     M_POS = i;
		   
        }
		
		if( M_POS > PARAMETER_COUNT){  
			
			   ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","GENERATE_SLAVE_SETTING_JSON:  SELECT NEW SETTING PARAMETER \n");
			    if(PARAMETER){cJSON_Delete(PARAMETER);}
			     if(root){cJSON_Delete(root);}
			 return;
		}

		
         snprintf(address_key, sizeof(address_key), "GROUP_%d", mappings[M_POS].LEVEL);
        cJSON_AddNumberToObject(PARAMETER, "D_P_I", SLAVE_DEVICE[SLAVE_POS].DECIMAL_POINT_INTEGER );
        cJSON *group = cJSON_GetObjectItem(PARAMETER, address_key);
        if (!group) {
			
            group = cJSON_CreateObject();
            cJSON_AddItemToObject(PARAMETER, address_key, group);
            cJSON_AddStringToObject(group, "G_N", address_key);
        }
		
		
        cJSON *item = cJSON_CreateObject();
      
        if (!item) {
			
             ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","GENERATE_SLAVE_SETTING_JSON: Failed to create JSON object for parameter %d\n", M_POS);
            continue; // Skip the current iteration
        }
       
        if (mappings[M_POS].PARAMETER_NAME != NULL) {
			
            cJSON_AddStringToObject(item, "P_N", mappings[M_POS].PARAMETER_NAME);
       } else {
			
             //printf("Error: PARAMETER_NAME is NULL for parameter %d\n", M_POS);
        }
           cJSON_AddStringToObject(item, "I_T", mappings[M_POS].INPUT_TYPE);
           cJSON_AddStringToObject(item, "V_T", mappings[M_POS].VALUE_TYPE);
          
      

        if ( strcmp(mappings[M_POS].INPUT_TYPE, "INPUT_FIELD") == 0) {
		    

            if (mappings[M_POS].MIN_VALUE > 32768){
				
                 min_value = 65536 - mappings[M_POS].MIN_VALUE;
                if (strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0) {
                    snprintf(TEMP_VALUE_MIN_STR, sizeof(TEMP_VALUE_MIN_STR), "-%.*f",1, min_value);
                } else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
                    TEMP_FLOAT = (float) min_value / DECIMAL_POINT_INTEGER;
                    snprintf(TEMP_VALUE_MIN_STR, sizeof(TEMP_VALUE_MIN_STR), "-%.*f",mappings[M_POS].DECIMAL_SCALING_POINT, TEMP_FLOAT);
                }
                cJSON_AddStringToObject(item, "MIN_V", TEMP_VALUE_MIN_STR);
            } else {
                if (strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0) {
                    snprintf(TEMP_VALUE_MIN_STR, sizeof(TEMP_VALUE_MIN_STR), "%.*f", 1, mappings[M_POS].MIN_VALUE);
                } else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
                     TEMP_FLOAT = (float) mappings[M_POS].MIN_VALUE / DECIMAL_POINT_INTEGER;
                    snprintf(TEMP_VALUE_MIN_STR, sizeof(TEMP_VALUE_MIN_STR), "%.*f", mappings[M_POS].DECIMAL_SCALING_POINT, TEMP_FLOAT);
                }
                cJSON_AddStringToObject(item, "MIN_V", TEMP_VALUE_MIN_STR);
            }

            // Repeat for MAX_VALUE handling
            if (mappings[M_POS].MAX_VALUE > 32768) {
				
                  max_value = 65536 - mappings[M_POS].MAX_VALUE;
                
                if (strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0) {
                    snprintf(TEMP_VALUE_MAX_STR, sizeof(TEMP_VALUE_MAX_STR),"-%.*f",1, max_value);
                } else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
                     TEMP_FLOAT = (float) max_value / DECIMAL_POINT_INTEGER;
                    snprintf(TEMP_VALUE_MAX_STR, sizeof(TEMP_VALUE_MAX_STR), "-%.*f",mappings[M_POS].DECIMAL_SCALING_POINT ,TEMP_FLOAT);
                }
                
                cJSON_AddStringToObject(item, "MAX_V", TEMP_VALUE_MAX_STR);
            
            } else {
                if (strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0) {
                    snprintf(TEMP_VALUE_MAX_STR, sizeof(TEMP_VALUE_MAX_STR),"%.*f",1,mappings[M_POS].MAX_VALUE);
                } else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
                     TEMP_FLOAT = (float) mappings[M_POS].MAX_VALUE / DECIMAL_POINT_INTEGER;
                    snprintf(TEMP_VALUE_MAX_STR, sizeof(TEMP_VALUE_MAX_STR), "%.*f", mappings[M_POS].DECIMAL_SCALING_POINT, TEMP_FLOAT);
                }
                cJSON_AddStringToObject(item, "MAX_V", TEMP_VALUE_MAX_STR);
            }
       }
   
        
          ///// if -ve value   
        if (mappings[M_POS].CURRENT_VALUE > 32768){
				
             mappings[M_POS].CURRENT_VALUE  = 65536 - mappings[M_POS].CURRENT_VALUE ;
            
        if(strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0){
			
           // cJSON_AddNumberToObject(item, "CURRENT_VALUE", mappings[M_POS].CURRENT_VALUE);
            
             snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "-%d", mappings[M_POS].CURRENT_VALUE);
             cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR);
                   
        }else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
			
             TEMP_FLOAT = (float) mappings[M_POS].CURRENT_VALUE / SLAVE_DEVICE[SLAVE_POS].DECIMAL_POINT_INTEGER;
           
            snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "-%.*f", mappings[M_POS].DECIMAL_SCALING_POINT, TEMP_FLOAT);
            cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR);
     
         } else {
			
           snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "-%d", mappings[M_POS].CURRENT_VALUE);
            cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR);;
            
                }
            ///// if +ve value     
        }else{
			
			 if (strcmp(mappings[M_POS].VALUE_TYPE, "INTEGER") == 0) {
			
           // cJSON_AddNumberToObject(item, "CURRENT_VALUE", mappings[M_POS].CURRENT_VALUE);
             snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "%d", mappings[M_POS].CURRENT_VALUE);
             cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR);
                   
        } else if (strcmp(mappings[M_POS].VALUE_TYPE, "FLOAT") == 0) {
			
            TEMP_FLOAT = (float) mappings[M_POS].CURRENT_VALUE / SLAVE_DEVICE[SLAVE_POS].DECIMAL_POINT_INTEGER;
          
            snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "%.*f", mappings[M_POS].DECIMAL_SCALING_POINT, TEMP_FLOAT);
            cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR);
     
         } else {
			
          snprintf(TEMP_CHAR_20_STR, sizeof(TEMP_CHAR_20_STR), "%d", mappings[M_POS].CURRENT_VALUE);
          cJSON_AddStringToObject(item, "C_V", TEMP_CHAR_20_STR); 
                }
			
	       }    


       cJSON_AddNumberToObject(item, "C_V_P", mappings[M_POS].CURRENT_VALUE_POSITION);
       cJSON_AddNumberToObject(item, "M_P", M_POS);//MAPPING_POSITION
       cJSON_AddStringToObject(item, "U", mappings[M_POS].UNIT);
       cJSON_AddNumberToObject(item, "D_V", mappings[M_POS].DEFAULT_VALUE);

        if (strcmp(mappings[M_POS].INPUT_TYPE, "OPTION") == 0 && mappings[M_POS].OPTION_COUNT > 0) {
			
            cJSON_AddNumberToObject(item, "OP_C", mappings[M_POS].OPTION_COUNT);

            cJSON *options = cJSON_CreateArray();
            if (!options) {
                 //printf("Error: Failed to create OPTIONS array for parameter %d\n", M_POS);
                cJSON_Delete(item);
                continue;
            }
          
            for (int j = 0; j < mappings[M_POS].OPTION_COUNT; j++) {
                if (mappings[M_POS].OPTION_KEY_VALUE[j].key != NULL && mappings[M_POS].OPTION_KEY_VALUE[j].value != NULL) {
					
                    cJSON *option = cJSON_CreateObject();
                    cJSON_AddStringToObject(option, "k", mappings[M_POS].OPTION_KEY_VALUE[j].key);
                    cJSON_AddStringToObject(option, "v", mappings[M_POS].OPTION_KEY_VALUE[j].value);
                    cJSON_AddItemToArray(options, option);
                } else {
                     //printf("Error: NULL key or value for option %d of parameter %d\n", j, M_POS);
                }
            }
            cJSON_AddItemToObject(item, "OP", options);
        }

        address = mappings[i].MODBUS_ADDRESS;
        modbus_address_result_t result = modbus_address_handler(address);
        if (result.valid) {
			
            snprintf(address_key, sizeof(address_key), "%lu(%04X)", address, result.offset);
            cJSON_AddItemToObject(group, address_key, item);
            
        } else {
             //printf("Error: Invalid Modbus address: %lu\n", address);
            cJSON_Delete(item);
            continue;
        }
    }
    
    HEAP_STACK_MEMORY_PRINT("GENERATE_SLAVE_SETTING_JSON READ 11");
    cJSON_AddItemToObject(root, "PID_SETTING", PARAMETER);
    ESP_LOGI("GENERATE_SLAVE_SETTING_JSON","COPING TO TEMP_DATA CHECK ..........");
    HEAP_STACK_MEMORY_PRINT("GENERATE_SLAVE_SETTING_JSON READ 22");
  
      //uint32_t  FREE_HEAP_VAR =  esp_get_free_heap_size();
      //ESP_LOGI("GENERATE_SLAVE_SETTING_JSON", "FREE HEAP: %lu bytes \n",FREE_HEAP_VAR);
     if (FREE_HEAP_VAR < 20000){
	 ESP_LOGI("GENERATE_SLAVE_SETTING_JSON", "FREE HEAP LOW ALERT : %llu bytes \n",FREE_HEAP_VAR);
		  if(root){cJSON_Delete(root);}
          return;
      }

char *TEMP_DATA = cJSON_PrintUnformatted(root);
      if(root){cJSON_Delete(root);}
      if(TEMP_DATA == NULL){
      ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","ERROR : TEMP_DATA");
      if(root){cJSON_Delete(root);}
      return;
     }

uint16_t TEMP_DATA_LENGTH = strlen(TEMP_DATA);
 ESP_LOGI("GENERATE_SLAVE_SETTING_JSON","TEMP_DATA_LENGTH = %d \n", TEMP_DATA_LENGTH);

if (TEMP_CHAR_STR != NULL){
    free(TEMP_CHAR_STR);
    TEMP_CHAR_STR = NULL;
}

TEMP_CHAR_STR = malloc(TEMP_DATA_LENGTH + 2);
if (TEMP_CHAR_STR == NULL){
    ESP_LOGE("GENERATE_SLAVE_SETTING_JSON","Error:MEMORY ALLOCATION TEMP_CHAR_STR");
    if(TEMP_DATA){ free(TEMP_DATA); TEMP_DATA = NULL;}
    return;
}

if (TEMP_CHAR_STR){
strcpy(TEMP_CHAR_STR, TEMP_DATA);
TEMP_CHAR_STR[TEMP_DATA_LENGTH] = '\n';  // Append newline
TEMP_CHAR_STR[TEMP_DATA_LENGTH + 1] = '\0';  // Ensure null-termination
}

if(TEMP_DATA){
free(TEMP_DATA);
 TEMP_DATA = NULL;
 }
   
}




void AUTRONICS_PID_MAPPING(uint8_t SLAVE_POS, const char *SETTING_MODE,uint8_t SETTING_MODE_COUNT){
	
	//HEAP_STACK_MEMORY_PRINT("AUTRONICS_PID_MAPPING");
	
	 uint8_t TK_SERIES_SLAVE_SCALING_DECIMAL_POINT= SLAVE_DEVICE[SLAVE_POS].DECIMAL_SCALING_POINT;
	 ESP_LOGI("AUTRONICS_PID_MAPPING "," DECIMAL_SCALING_POINT : %d \n",TK_SERIES_SLAVE_SCALING_DECIMAL_POINT);

	 if(TK_SERIES_SLAVE_SCALING_DECIMAL_POINT > 1){
		 TK_SERIES_SLAVE_SCALING_DECIMAL_POINT = 1;
	 }

	float  TEMP_INPUT_TYPE_LOW_V  =  SLAVE_DEVICE[SLAVE_POS].PID_DATA.TEMP_INPUT_TYPE_LOW_V  ;
	float  TEMP_INPUT_TYPE_HIGH_V =  SLAVE_DEVICE[SLAVE_POS].PID_DATA.TEMP_INPUT_TYPE_HIGH_V ;
	 
	  modbus_MAPPING_SETTING_t  AUTRONICS_PARAMETER_MAPPING[] = {
		
  ///P=0
         {"SV SET VALUE", MODBUS_SV_SET_VALUE_ADDR, "INPUT_FIELD", 0, {{}}, TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45] , SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46],SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[0],0 , "FLOAT", 0,"°C",1},
    //   {"HEATING MV", MODBUS_HEATING_MV_ADDR, "INPUT_FIELD", 0, {{}}, TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[1],1, "FLOAT", 0, "%",1},
    //   {"COOLING MV", MODBUS_COOLING_MV_ADDR, "INPUT_FIELD", 0, {{}}, TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[2],2, "FLOAT", 0, "%",1},
         {"AUTO_MANUAL_CONTROL", MODBUS_AUTO_MANUAL_CONTROL_ADDR, "OPTION", 2, {{"0", "AUTO"}, {"1", "MANUAL"}}, 0, 0, 1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3],3, "TEXT", 0, "-",1},
  
   ///P=1
       {"CONTROL_RUN_STOP", MODBUS_CONTROL_OUTPUT_RUN_STOP_ADDR,"OPTION", 2, {{"0", "RUN"}, {"1", "STOP"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4],4,"TEXT", 0, "-",1},
       {"HEATING_CURRENT_MONITORING", MODBUS_HEATING_CURRENT_MONITORING_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,500,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[6], 6, "FLOAT",0,"A",1},
       {"ALARM_1_LOW_LIMIT", MODBUS_ALARM_OUTPUT_1_LOW_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[7],7, "FLOAT", 1550,    "°C",1},
       {"ALARM_1_HIGH_LIMIT", MODBUS_ALARM_OUTPUT_1_HIGH_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0, {{}},0,0,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[8],8, "FLOAT", 1550,"°C",1},    
  //     {"MULTI_SV_NUMBER",MODBUS_MULTI_SV_NUMBER_ADDR,"OPTION", 4, {{"0", "SV-0"}, {"1", "SV-1"},{"2", "SV-2"},{"3", "SV-3"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5],5 , "TEXT", 0, "-",2},
   //    {"SET_VALUE_0", MODBUS_SET_VALUE_0_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[11],11, "FLOAT", 0, "°C",1},
  //    {"SET_VALUE_1", MODBUS_SET_VALUE_1_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[12],12, "FLOAT", 0,  "°C",1},
   //   {"SET_VALUE_2", MODBUS_SET_VALUE_2_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[13],13, "FLOAT", 0, "°C",1},
   //   {"SET_VALUE_3", MODBUS_SET_VALUE_3_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[14],14, "FLOAT", 0, "°C",1},
      // {"ALARM_2_LOW_LIMIT", MODBUS_ALARM_OUTPUT_2_LOW_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[9],9, "INTEGER",1550,"°C",1},
     //  {"ALARM_2_HIGH_LIMIT", MODBUS_ALARM_OUTPUT_2_HIGH_LIMIT_SET_VALUE_ADDR,"INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[10],10, "INTEGER", 1550,"°C",1},       
      // {"ALARM_3_LOW_LIMIT", MODBUS_ALARM_OUTPUT_3_LOW_LIMIT_SET_VALUE_ADDR,"INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[15],15, "INTEGER", 1550,"SEC",1},
      // {"ALARM_3_HIGH_LIMIT", MODBUS_ALARM_OUTPUT_3_HIGH_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[16],16,"INTEGER", 1550,"°C",1},
            
   ///P=2        
 /*    
  {"AUTO_TUNNING RUN/STOP", MODBUS_AUTO_TUNNING_MODE_ADDR,"OPTION", 2, {{"0", "OFF"},{"1", "ON"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[17],17, "TEXT", 0, "-",2},
   {"HEATING PROPORTIONAL BAND", MODBUS_HEATING_PROPORTIONAL_BAND_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 1, 9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[18],18, "FLOAT", 0, "°C/°F/%",2},
 //  {"COOLING PROPORTIONAL BAND", MODBUS_COOLING_PROPORTIONAL_BAND_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 1, 9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[19],19, "FLOAT", 0, "°C",2},
  {"HEATING INTEGRAL TIME", MODBUS_HEATING_INTEGRAL_TIME_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 0,9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[20],20, "FLOAT", 0, "SEC.",2},
 //  {"COOLING INTEGRAL TIME", MODBUS_COOLING_INTEGRAL_TIME_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 0, 9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[21],21, "FLOAT", 0, "SEC.",2},
   {"HEATING DERIVATIVE TIME", MODBUS_HEATING_DERIVATIVE_TIME_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 0, 9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[22],22, "FLOAT", 0, "SEC.",2},
  // {"COOLING DERIVATE TIME",MODBUS_COOLING_DERIVATIVE_TIME_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  0, 9999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[23],23, "FLOAT", 0, "SEC.",2},
  // {"DEAD_OVERLAP BAND", MODBUS_DEAD_OVERLAP_BAND_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  999, 999, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[24],24, "FLOAT", 0, "DIGIT",2},
 //    {"MANUAL RESET", MODBUS_MANUAL_RESET_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 0, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[25],25, "FLOAT", 0, "DIGIT ",2},
   {"HEATING HYSTERESIS", MODBUS_HEATING_HYSTERESIS_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT, 1, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[26],26, "FLOAT", 0, "DIGIT",2},
   {"HEATING OFF OFFSET", MODBUS_HEATING_OFF_OFFSET_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  0, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[27],27, "FLOAT", 0, "DIGIT",2},
 //  {"COOLING HYSTERESIS", MODBUS_COOLING_HYSTERESIS_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  1, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[28],28, "FLOAT", 0, "Â°DIGIT",2},
  // {"COOLING OFF OFFSET", MODBUS_COOLING_OFF_OFFSET_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  0, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[29],29, "FLOAT", 0, "DIGIT",2},
 //  {"MV LOW-LIMIT SET VALUE", MODBUS_MV_LOW_LIMIT_SET_VALUE_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  0, 1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[30],30, "FLOAT", 0, "%",2},
//   {"MV HIGH-LIMIT SET VALUE", MODBUS_MV_HIGH_LIMIT_SET_VALUE_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  0, 100, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[31],31, "FLOAT", 0, "%",2},
   {"RAMP UP CHANGE RATE", MODBUS_RAMP_UP_CHANGE_RATE_ADDR,"INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  TEMP_INPUT_TYPE_LOW_V, TEMP_INPUT_TYPE_HIGH_V, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[32],32, "FLOAT", 0, "DIGIT",2},
   {"RAMP DOWN CHANGE RATE", MODBUS_RAMP_DOWN_CHANGE_RATE_ADDR,"INPUT_FIELD",0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,  TEMP_INPUT_TYPE_LOW_V, TEMP_INPUT_TYPE_HIGH_V, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[33],33, "FLOAT", 0, "DIGIT",2},
   {"RAMP TIME UINT",  MODBUS_RAMP_TIME_UNIT_ADDR,"OPTION", 3, {{"0", "SEC"},{"1", "MIN"},{"2", "HOUR"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[34],34, "TEXT", 0, "TIME",2},

//P=3

     

 {"SENSOR TEMPERATURE UNIT", MODBUS_SENSOR_TEMPERATURE_UNIT_ADDR,"OPTION", 2, {{"0", "°C"},{"1", "°F"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[36],36, "TEXT", 0, "-",3},
 //{"ANALOG LOW-LIMIT INPUT VALUE", MODBUS_ANALOG_LOW_LIMIT_INPUT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[37],37,"INTEGER", 0000,"DIGIT",3},
// {"ANALOG HIGH-LIMIT INPUT VALUE", MODBUS_ANALOG_HIGH_LIMIT_INPUT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[38],38,"INTEGER", 1000,"DIGIT",3},
// {"SCALING DECIMAL POINT", MODBUS_SCALING_DECIMAL_POINT_ADDR, "OPTION", 4, {{"0", "0"},{"1", "0.0"},{"2", "0.00"},{"3", "0.000"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[39],39,"TEXT", 0,"-",3},
// {"LOW-LIMIT SCALE VALUE", MODBUS_LOW_LIMIT_SCALE_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[40],40,"INTEGER", 000.0,"DIGIT",3},
// {"HIGH-LIMIT SCALE VALUE", MODBUS_HIGH_LIMIT_SCALE_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[41],41,"INTEGER", 100.0,"DIGIT",3},
 {"DISPLAY UNIT", MODBUS_DISPLAY_UNIT_ADDR,"OPTION", 3, {{"0", "°C"},{"1", "°F"},{"2", "%"},{"3", "OFF"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[42],42, "TEXT", 0, "-",3}, {"INPUT CORRECTION", MODBUS_INPUT_CORRECTION_ADDR, "INPUT_FIELD", 0,{{}},0,-999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[43],43,"INTEGER", 0000,"DIGIT",3},
 {"INPUT DIGITAL FILTER", MODBUS_INPUT_DIGITAL_FILTER_ADDR, "INPUT_FIELD", 0,{{}},0,1,1200,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[44],44,"INTEGER", 1,"SEC.",3},

 {"SV LOW LIMIT SET VALUE", MODBUS_SV_LOW_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,TEMP_INPUT_TYPE_LOW_V, TEMP_INPUT_TYPE_HIGH_V,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[45],45,"FLOAT", 200,"°C/°F/%",3},
 {"SV HIGH LIMIT SET VALUE", MODBUS_SV_HIGH_LIMIT_SET_VALUE_ADDR, "INPUT_FIELD", 0,{{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,TEMP_INPUT_TYPE_LOW_V, TEMP_INPUT_TYPE_HIGH_V,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[46],46,"FLOAT", 1350,"°C/°F/%",3},
 {"CONTROL_OPERATION_MODE", MODBUS_CONTROL_OUTPUT_OPERATION_MODE_ADDR,"OPTION", 3, {{"0", "HEAT"}, {"1", "COOL"},{"2", "HEAT&COOL"}},0,0,2, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[47],47, "TEXT", 2, "-",3},
 {"CONTROL_TYPE", MODBUS_CONTROL_TYPE_ADDR,"OPTION", 4, {{"0", "PID"}, {"1", "P_ON"},{"2", "ON_P"},{"3", "ON_ON"}},0,0,3, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[48],48, "TEXT", 0, "-",3},
 {"HEATING_CONTOL_TIME", MODBUS_HEATING_CONTOL_TIME_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,1,1200, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[55],55, "FLOAT", 200,"SEC",3},
 {"COOLING_CONTOL_TIME", MODBUS_COOLING_CONTOL_TIME_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,1,1200,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[56],56, "FLOAT",  200,"SEC",3},

 {"AUTO_TUNNING_MODE", MODBUS_AUTO_TUNNING_MODE_ADDR,"OPTION", 2, {{"0", "TUNNING_1"},{"1", "TUNNING_2"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[49],49, "TEXT", 0, "-",2},
// {"OUT1 CONTROL OUTPUT SELECTION", MODBUS_OUT1_CONTROL_OUTPUT_SELECTION_ADDR,"OPTION", 2, {{"0", "SSR"},{"1", "CURR"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[50],50, "TEXT", 0, "-",3},
// {"OUT1 SSR OUTPUT TYPE", MODBUS_OUT1_SSR_OUTPUT_TYPE_ADDR,"OPTION", 3, {{"0", "STND"},{"1", "CYCLE"},{"2", "PHAS"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[51],51, "TEXT", 0, "-",3},
 //{"OUT1 CURRENT OUTPUT RANGE", MODBUS_OUT1_CURRENT_OUTPUT_RANGE_ADDR,"OPTION", 2, {{"0", "4-20"},{"1", "0-20"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[52],52, "TEXT", 0, "-",3},
// {"OUT2 CONTROL OUTPUT SELECTION", MODBUS_OUT2_CONTROL_OUTPUT_SELECTION_ADDR,"OPTION", 2, {{"0", "SSR"},{"1", "CURR"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[53],53, "TEXT", 0, "-",3},
// {"OUT2 CURRENT OUTPUT RANGE", MODBUS_OUT2_CURRENT_OUTPUT_RANGE_ADDR,"OPTION", 2, {{"0", "4-20"},{"1", "0-20"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[54],54, "TEXT", 0, "-",3},
  

   //P=4
   
     {"ALARM_1_OPERATION",     MODBUS_ALARM_1_OPERATION_ADDR,"OPTION", 6, {{"0", "OFF"},{"1", "DEVIATION HIGH LIMIT"}, {"2", "DEVIATION LOW LIMIT"},{"3", "DEVIATION HIGH-LOW LIMIT"}, {"4", "DEVIATION HIGH-LOW REVERSE "},{"5", "ABSOLUTE HIGH "},{"6", "ABSOLUTE LOW "} },0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[57],57,"TEXT", 0, "-",4},
     {"ALARM_1_OPTION",        MODBUS_ALARM_1_OPTION_ADDR,"OPTION", 6, {{"0", "STANDARD"}, {"1", "LATCH"},{"2", "SEQUENCE"},{"3", "LATCH_AND SEQUENCE "},{"4", "SEQUENCE_2"},{"5", "LATCH_AND SEQUENCE_2 "}},0,0,3, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[58],58 , "TEXT", 0, "-",4},     
     {"ALARM_1_HYSTERESIS",    MODBUS_ALARM_1_HYSTERESIS_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[59],59, "FLOAT",001,"-",4},     
     {"ALARM_1_CONTACT_TYPE",  MODBUS_ALARM_1_CONTACT_TYPE_ADDR, "OPTION" , 2,{{"0", "N_OPEN"}, {"1", "N_CLOSED"}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[60],60, "TEXT", 1,"-",4},
     {"ALARM_1_ON_DELAY_TIME", MODBUS_ALARM_1_ON_DELAY_TIME_ADDR, "INPUT_FIELD", 0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[61],61 ,"INTEGER", 000,"SEC",4},
     {"ALARM_1_OFF_DELAY_TIME",MODBUS_ALARM_1_OFF_DELAY_TIME_ADDR, "INPUT_FIELD",0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER [62],62,"INTEGER",000,"SEC",4},
      
      
   {"ALARM_2_OPERATION",     MODBUS_ALARM_2_OPERATION_ADDR,"OPTION", 6, {{"0", "OFF"},{"1", "DEVIATION HIGH LIMIT"}, {"2", "DEVIATION LOW LIMIT"},{"3", "DEVIATION HIGH-LOW LIMIT"}, {"4", "DEVIATION HIGH-LOW REVERSE "},{"5", "ABSOLUTE HIGH "},{"6", "ABSOLUTE LOW "} },0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[63],63,"TEXT", 0, "-",4},
    {"ALARM_2_OPTION",        MODBUS_ALARM_2_OPTION_ADDR,"OPTION", 6, {{"0", "STANDARD"}, {"1", "LATCH"},{"2", "SEQUENCE"},{"3", "LATCH_AND SEQUENCE "},{"4", "SEQUENCE_2"},{"5", "LATCH_AND SEQUENCE_2 "}},0,0,3, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[64],64 , "TEXT", 0, "-",4},     
    {"ALARM_2_HYSTERESIS",    MODBUS_ALARM_2_HYSTERESIS_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[65],65, "FLOAT",001,"-",4},     
    {"ALARM_2_CONTACT_TYPE",  MODBUS_ALARM_2_CONTACT_TYPE_ADDR, "OPTION" , 2,{{"0", "N_OPEN"}, {"1", "N_CLOSED"}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[66],66, "TEXT", 1,"-",4},
    {"ALARM_2_ON_DELAY_TIME", MODBUS_ALARM_2_ON_DELAY_TIME_ADDR, "INPUT_FIELD", 0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[67],67 ,"INTEGER", 000,"SEC",4},
    {"ALARM_2_OFF_DELAY_TIME",MODBUS_ALARM_2_OFF_DELAY_TIME_ADDR, "INPUT_FIELD",0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[68],68,"INTEGER",000,"SEC",4},
  
    {"ALARM_3_OPERATION MODE",MODBUS_ALARM_3_OPERATION_ADDR,"OPTION", 6, {{"0", "OFF"},{"1", "DEVIATION HIGH LIMIT"}, {"2", "DEVIATION LOW LIMIT"},{"3", "DEVIATION HIGH-LOW LIMIT"}, {"4", "DEVIATION HIGH-LOW REVERSE "},{"5", "ABSOLUTE HIGH "},{"6", "ABSOLUTE LOW "} },0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[80],80,"TEXT", 0, "-",4},
    {"ALARM_3_OPTION",        MODBUS_ALARM_3_OPTION_ADDR,"OPTION", 6, {{"0", "STANDARD"}, {"1", "LATCH"},{"2", "SEQUENCE"},{"3", "LATCH_AND SEQUENCE "},{"4", "SEQUENCE_2"},{"5", "LATCH_AND SEQUENCE_2 "}},0,0,3, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[81],81 , "TEXT", 0, "-",4},     
    {"ALARM_3_HYSTERESIS",    MODBUS_ALARM_3_HYSTERESIS_ADDR,"INPUT_FIELD", 0,  {{}},TK_SERIES_SLAVE_SCALING_DECIMAL_POINT,0,1000,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[82],82, "FLOAT",001,"DIGIT",4},     
    {"ALARM_3_CONTACT_TYPE",  MODBUS_ALARM_3_CONTACT_TYPE_ADDR, "OPTION" , 2,{{"0", "N_OPEN"}, {"1", "N_CLOSED"}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[83],83, "TEXT", 0,"-",4},
    {"ALARM_3_ON_DELAY_TIME", MODBUS_ALARM_3_ON_DELAY_TIME_ADDR, "INPUT_FIELD", 0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[84],84 ,"INTEGER", 000,"SEC",4},
    {"ALARM_3_OFF_DELAY_TIME",MODBUS_ALARM_3_OFF_DELAY_TIME_ADDR, "INPUT_FIELD",0,{{}},0,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[85],85,"INTEGER",0000,"SEC",4},
      
      
   //  {"LBA TIME",MODBUS_LBA_TIME_ADDR, "INPUT_FIELD",0,{{}},0,0,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[69],69,"INTEGER",0,"SEC",4},
 //   {"LBA BAND",MODBUS_LBA_BAND_ADDR, "INPUT_FIELD",0,{{}},0,TEMP_INPUT_TYPE_LOW_V, TEMP_INPUT_TYPE_HIGH_V,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[70],70,"FLOAT",2,"°C/°F%F.S.",4},
   //  {"ANALOG TRANSMISSION OUTPUT1", MODBUS_ANALOG_TRANSMISSION_OUTPUT1_ADDR, "OPTION", 4, {{"0", "PU"},{"1", "SU"},{"2", "H-AU"},{"3", "-AU"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[71],71,"INTEGER", 0,"DIGIT",5},
  //   {"TRANSMISSION OUTPUT1 LOW LIMIT VALUE", MODBUS_TRANSMISSION_OUTPUT1_LOW_LIMIT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[72],72,"INTEGER", -200,"°C/°F/-",5},
    // {"TRANSMISSION OUTPUT1 HIGH LIMIT VALUE", MODBUS_TRANSMISSION_OUTPUT1_HIGH_LIMIT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[73],73,"INTEGER", 1350,"°C/°F/-",5},
    // {"COMMUNICATION ADDRESS", MODBUS_COMMUNICATION_ADDR, "INPUT_FIELD", 0,{{}},0,1,99,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[74],74,"INTEGER", 01,"-",5},
    // {"COMMUNICATION SPEED", MODBUS_COMMUNICATION_SPEED_ADDR,"OPTION", 5, {{"0", "2400"},{"1", "4800"},{"2", "9600"},{"3", "19200"},{"4", "38200"}},0,0,4,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[75],75, "TEXT", 0, "bps",5},
    // {"COMMUNICATION PARITY BIT", MODBUS_COMMUNICATION_PARITY_BIT_ADDR,"OPTION", 3, {{"0", "NONE"},{"1", "EVEN"},{"2", "ODD"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[76],76, "TEXT", 0, "-",5},
   //  {"COMMUNICATION STOP BIT", MODBUS_COMMUNICATION_STOP_BIT_ADDR,"OPTION", 2, {{"0", "1"},{"1", "2"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[77],77, "TEXT", 2, "BIT",5},
    // {"COMMUNICATION RESPONSE WAITING TIME",MODBUS_COMMUNICATION_RESPONSE_WAITING_TIME_ADDR, "INPUT_FIELD",0,{{}},0,5,99,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[78],78,"INTEGER",20,"Ms",5},
    // {"COMMUNICATION WRITE", MODBUS_COMMUNICATION_WRITE_ADDR,"OPTION", 2, {{"0", "ENABLE"},{"1", "DISABLE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[79],79, "TEXT", 0, "-",5},

    // {"ANALOG TRANSMISSION OUTPUT2", MODBUS_ANALOG_TRANSMISSION_OUTPUT2_ADDR, "OPTION", 4, {{"0", "PU"},{"1", "SU"},{"2", "H-AU"},{"3", "-AU"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[86],86,"INTEGER", 0,"DIGIT",5},
    // {"TRANSMISSION OUTPUT2 LOW LIMIT VALUE", MODBUS_TRANSMISSION_OUTPUT2_LOW_LIMIT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[87],87,"INTEGER", 200,"°C/°F",5},
   //  {"TRANSMISSION OUTPUT2 HIGH LIMIT VALUE", MODBUS_TRANSMISSION_OUTPUT2_HIGH_LIMIT_VALUE_ADDR, "INPUT_FIELD", 0,{{}},0,0,0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[88],88,"INTEGER", 1350,"°C/°F",5},
  
 //P=5

//   {"MULTI SV", MODBUS_MULTI_SV_ADDR,"OPTION", 3, {{"0", "ONE"},{"1", "TWO"},{"2","FOUR"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[89],89, "TEXT", 1, "-",5},
   {"DIGITAL INPUT KEY", MODBUS_DIGITAL_INPUT_KEY_ADDR,"OPTION", 4, {{"0", "STOP"},{"1", "ALARM DEACTIVATE"},{"2", "AUTO TUNING RUN/STOP"},{"3", "OFF"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[90],90, "TEXT", 0, "-",5},
   {"DL-1 INPUT TERMINAL FUNCTION", MODBUS_DL1_INPUT_TERMINAL_FUNCTION_ADDR,"OPTION", 5, {{"0", "OFF"},{"1", "STOP"},{"2", "AL.nE"},{"3", "nAn"},{"4", "At.Su"}},0,0,4,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[91],91, "TEXT", 0, "-",5},
  // {"DL-2 INPUT TERMINAL FUNCTION", MODBUS_DL2_INPUT_TERMINAL_FUNCTION_ADDR,"OPTION", 5, {{"0", "OFF"},{"1", "STOP"},{"2", "AL.nE"},{"3", "nAn"},{"4", "At.Su"}},0,0,4,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[92],92, "TEXT", 0, "-",5},
 //  {"MANUAL CONTROL/INITIAL MV", MODBUS_MANUAL_CONTROL_INITIAL_MV_ADDR,"OPTION", 2, {{"0", "AUTO"},{"1", "Pn.Au"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[93],93, "TEXT", 0, "-",5},
  // {"MANUAL CONTROL/PRESENT MV",MODBUS_MANUAL_CONTROL_PRESENT_MV_ADDR, "INPUT_FIELD",0,{{}},0,000.0,100.0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[94],94,"FLOAT",000.0,"%",5},
 //  {"SENSOR ERROR,MV",MODBUS_MANUAL_CONTROL_PRESENT_MV_ADDR , "INPUT_FIELD",0,{{}},0,0,100.0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[95],95,"FLOAT",0,"%",5},
   {"CONTROL STOP,MV",MODBUS_CONTROL_STOP_ADDR, "INPUT_FIELD",0,{{}},0,0,100.0,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[96],96,"FLOAT",0,"%",5},
   {"CONTROL_ST0P_ALARM_OUTPUT", MODBUS_CONTROL_STOP_ALARM_OUTPUT_ADDR,"OPTION", 2, {{"0", "CONTINUOUS"}, {"1", "OFF"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[97],97,"TEXT", 0, "-",5},
   {"USER_LEVEL", MODBUS_USER_LEVEL_ADDR,"OPTION", 2, {{"0", "STANDARD"}, {"1", "HIGH"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[98],98,"TEXT", 0, "-",5}, 
   {"PARAMETER INITIALIZATION", MODBUS_PARAMETER_INITIALIZATION_ADDR,"OPTION", 2, {{"0", "NO"}, {"1", "YES"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[99],99,"TEXT", 0, "-",5},
   {"SV_SETTING_LOCK", MODBUS_SV_SETTING_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[100],100,"TEXT", 0, "-",5},
   {"PARAM_1_GROUP_LOCK", MODBUS_PARAMETER_1_GROUP_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[101],101,"TEXT", 0, "-",5},
   {"PARAM_2_GROUP_LOCK", MODBUS_PARAMETER_2_GROUP_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[102],102,"TEXT", 0, "-",5},
   {"PARAM_3_GROUP_LOCK", MODBUS_PARAMETER_3_GROUP_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[103],103,"TEXT", 0, "-",5},
   {"PARAM_4_GROUP_LOCK", MODBUS_PARAMETER_4_GROUP_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[104],104,"TEXT", 0, "-",5},
   {"PARAM_5_GROUP_LOCK", MODBUS_PARAMETER_5_GROUP_LOCK_ADDR,"OPTION", 2, {{"0", "UNLOCK"}, {"1", "LOCK"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[105],105,"TEXT", 0, "-",5},
   {"PASSWORD SETTING",MODBUS_PASSWORD_SETTING_ADDR, "INPUT_FIELD",0,{{}},0,0000,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[106],106,"INTEGER",0000,"-",5},
*/
	};
	
	uint8_t PARAMETER_COUNT= 0;	
    PARAMETER_COUNT = sizeof(AUTRONICS_PARAMETER_MAPPING) / sizeof(AUTRONICS_PARAMETER_MAPPING[0]);

    ESP_LOGI("AUTRONICS_PID_MAPPING", "MAPPING_SETTING_t SIZE : %d || PARAMETER COUNT = %d\n", sizeof(AUTRONICS_PARAMETER_MAPPING),PARAMETER_COUNT);
    GENERATE_SLAVE_SETTING_JSON(AUTRONICS_PARAMETER_MAPPING, SETTING_MODE, PARAMETER_COUNT,SLAVE_POS);
 
	
}

void NIPPON_PID_MAPPING(uint8_t SLAVE_POS,const char *SETTING_MODE,uint8_t SETTING_MODE_COUNT){
	

    SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT = SLAVE_DEVICE[SLAVE_POS].DECIMAL_SCALING_POINT;
 
	    modbus_MAPPING_SETTING_t NIPPON_PARAMETER_MAPPING[] = {
	

          {"SV SET VALUE",      400001, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[76], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[77], SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[0],0, "FLOAT", 0,"°C",11},
           {"MANIPULATED VALUE", 400002, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[1],1,"FLOAT", 0, "%",1},
           {"AUTO_TUNING",       400003, "OPTION", 4, {{"0","OFF"},{"1","ON"},{"2","PR.TU(EXECUTE ONCE)"},{"3","PRTU(EXECUTE ALWAYS)"}}, 0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[2],2, "TEXT", 0, "-",1},
        
          {"ALARM1 SET VALUE",  400004, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3],3, "FLOAT", 10,"°C",1},
            {"ALARM1 SOAK TIME",  400004, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,9959,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3],3, "FLOAT", 10,"hr.mi",1},
           {"HBA CURRENT SETTING VALUE", 400004, "OPTION", 2, {{"UPPER","HEATER CURRENT DISPLAY"},{"DOWN","CURRENT SETTING VALUE"}}, 0,0,1000,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3],3, "TEXT", 10, "A",1},
        
            {"ALARM2 SET VALUE", 400005, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4],4, "FLOAT", 10,"°C",1},
       //    NIPPON_PARAMETER_MAPPING[7] = (modbus_MAPPING_SETTING_t) {"HBA CURRENT SETTING VALUE", 400005, "OPTION", 2, {{"UPPER","HEATER CURRENT DISPLAY"},{"DOWN","CURRENT SETTING VALUE"}}, 0,0,1000,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4], "TEXT", 10, "A",1},
       //     NIPPON_PARAMETER_MAPPING[8] = (modbus_MAPPING_SETTING_t){"ALARM2 SOAK TIME", 400005, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,9959,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4], "FLOAT", 10,"hr.mi",1},

          {"ALARM3 SET VALUE", 400006, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5],5, "FLOAT", 10,"°C",1},
      //      NIPPON_PARAMETER_MAPPING[10] = (modbus_MAPPING_SETTING_t){"ALARM3 SOAK TIME", 400006, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,9959,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5],5, "FLOAT", 10,"hr.mi",1},
     //       NIPPON_PARAMETER_MAPPING[11] = (modbus_MAPPING_SETTING_t){"RATE CHANGE DURING SV RAMP", 400006, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5], 5,"FLOAT", 1000,"°C/minute",1},
     //      NIPPON_PARAMETER_MAPPING[12] = (modbus_MAPPING_SETTING_t) {"SLAVE SC RATE", 400006, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4],4, "FLOAT", 9999,"°C",1},
        
         {"SUB OUTPUT PROPORTIONAL BAND", 400065, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,200,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[64],64, "FLOAT", 3,"°C",1},
         {"SUB OUTPUT INTEGRAL TIME", 400066, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,3600,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[65],65, "FLOAT", 240,"°C",1},
        {"SUB OUTPUT DERIVATIVE TIME", 400067, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,900,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[66],66, "FLOAT", 60,"°C",1},
        {"SUB OUTPUT CONTROL CYCLE", 400068, "OPTION", 3, {{"0","LINEAR SIGNAL"},{"1","SSR DRIVE"},{"2","RELAY"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[67],67, "FLOAT", 10,"°C",1},
         
       //    NIPPON_PARAMETER_MAPPING[17] ={"LEVEL LOCK", 400072, "OPTION", 16, {{"0000","0"},{"0001","1"},{"0010","16"},{"0011","17"},{"0100","256"},{"0101","257"},{"0110","272"},{"0111","273"},{"1000","4096"},{"1001","4097"},{"1010","4112"},{"1011","4113"},{"1100","4352"},{"1101","4353"},{"1110","4368"},{"1111","4369"}},0,0,16,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[71],71, "FLOAT",0,"°C",1},
          //  {"MAIN INPUT TYPE", 400073, "OPTION", 21, {{"0","K1(-50.0~600.0°C)"},{"1","K2(-50.0~1200.0°C)"},{"2","J1(-50.0~400.0°C)"},{"3","J3(-50.0~400.0°C)"},{"4","R(-50~1760°C)"},{"5","S(-50~1760°C)"},{"6","B(-50~1820°C)"},{"7","E(-50~900°C)"},{"8","N(-50~1300°C)"},{"9","T1(-199.9~400°C)"},{"10","T2(-199~400°C)"},{"11","W(-50~2320°C)"},{"12","PL(-50~1200°C)"},{"13","L(-50~800°C)"},{"14","PT1(-199.9~850°C)"}, {"15","PT2(-199~850°C)"},{"16","PT3(0~850°C)"},{"17","AN1"},{"18","AN2"},{"19","AN3"},{"20","AN4"}},0,0,20,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[72],72, "FLOAT",0,"°C",3},
        //  {"MAIN INPUT ZERO CALIBRATION", 400074, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[73],73, "FLOAT", 0,"°C",3},
        //   {"MAIN INPUT SPAN CALIBRATION", 400075, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[74],74, "FLOAT", 0,"°C",3},
        
          //  {"DECIMAL POINT POSITION", 400076, "OPTION", 4, {{"0","0000"},{"1","000.0"},{"2","00.00"},{"3","0.000"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[75],75, "FLOAT", 1,"°C",3},
          /* {"INPUT SCALE LOW", 400077, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[76],76, "FLOAT", 0,"°C",3},
            {"INPUT SCALE HIGH", 400078, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[77],77, "FLOAT", 0,"°C",3},         
      
      //   NIPPON_PARAMETER_MAPPING[24] = (modbus_MAPPING_SETTING_t) {"SUB INPUT ZERO CALIBRATION", 400079, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[78],78, "FLOAT", 0,"°C",3},
    //     NIPPON_PARAMETER_MAPPING[25] = (modbus_MAPPING_SETTING_t){"SUB INPUT SPAN CALIBRATION", 400080, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,100,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[79],79, "FLOAT", 0,"°C",3},
       
           {"ALARM_1 MODE SELECTION", 400081, "OPTION", 20, {{"0","NO ALARM FUNCTION"},{"1","DEVIATION HIGH(WITH HOLD ACTION)"},{"2","DEVIATION LOW(WITH HOLD ACTION)"},{"3","DEVITION HIGH/LOW(WITH HOLD ACTION)"},{"4","BAND(WITH HOLD ACTION)"},{"5","PROCESS HIGH (WITH HOLD ACTION)"},{"6","PROCESS LOW (WITH HOLD ACTION)"},{"7","PROGRAM SEGMENT EXECUTE ALARM"},{"8","SYSTEM ERROR"},{"9","HEATER BREAL ALARM"},{"10","SOAK_A"},{"11","DEVIATION HIGH"},{"12","DEVIATION LOW"},{"13","DEVIATION HIGH/LOW"},{"14","BAND"},{"15","PROCESS HIGH"},{"16","PROCESS LOW"},{"17","PROGRAM RUN/END"},{"18","SYSTEM NORMAL"},{"19","SOAK_B"}},0,0,19,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[80],80, "FLOAT",11,"°C",3}, 
           {"ALARM_1 TIME SETTING", 400082, "OPTION", 2, {{"0","FLICKER"},{"99.59","CONTINUED ON"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[81],81, "FLOAT", 9959,"MIN.SEC",3},
     
       //    NIPPON_PARAMETER_MAPPING[28] = (modbus_MAPPING_SETTING_t) {"ALARM_2 MODE SELECTION", 400083, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,0,19,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[82],82, "FLOAT", 0,"°C",3},
       //    NIPPON_PARAMETER_MAPPING[29] = (modbus_MAPPING_SETTING_t) {"ALARM_2 TIME SETTING", 400084, "OPTION", 2, {{"0","FLICKER"},{"99.59","CONTINUED ON"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[83],83, "FLOAT", 9959,"MIN.SEC",3},
       
       
            {"HYSTERESIS SETTING FOR ALARM", 400087, "INPUT_FIELD", 0, {{}}, SETTING_PARAMETER_READ[SLAVE_POS].SCALING_DECIMAL_POINT,-1999,9999,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[86],86, "FLOAT", 10,"°C",3},
        
        
           {"UNIT", 400103, "OPTION", 3, {{"0","°C"},{"1","°F"},{"2","U(LINEAR SIGNAL)"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[102],102, "FLOAT", 0,"°C",3}, 
        {"CONTROL ACTION SELECTION", 400106, "OPTION", 2, {{"0","HEAT(REVERSE ACTION)"},{"1","COOL(DIRECT ACTION)"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[105],105, "FLOAT", 1,"°C",3},
           {"POWER FREQUENCY", 400108, "OPTION", 2, {{"0","50HZ"},{"1","60HZ"},{"2","U(LINEAR SIGNAL)"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[107],107, "FLOAT", 1,"°C",3},
        */

    };
  
   uint8_t PARAMETER_COUNT=0;	
if (strcmp(SETTING_MODE, "GET") == 0) {
    
     PARAMETER_COUNT = sizeof(NIPPON_PARAMETER_MAPPING) / sizeof(NIPPON_PARAMETER_MAPPING[0]);
    //printf(" size of AUTRONICS PARAMETER : %d || COUNT = %d\n", sizeof(NIPPON_PARAMETER_MAPPING),PARAMETER_COUNT);
   
    
 } else if (strcmp(SETTING_MODE, "SELECT") == 0) {  
	 
   PARAMETER_COUNT=SETTING_MODE_COUNT;
   
   }
   
   GENERATE_SLAVE_SETTING_JSON(NIPPON_PARAMETER_MAPPING, SETTING_MODE, PARAMETER_COUNT,SLAVE_POS);
	
	
}

void SELEC_EM368_MAPPING(uint8_t SLAVE_POS, const char* MAKE_MODEL, const char *SETTING_MODE,uint8_t SETTING_MODE_COUNT){ 
	
	   //printf("MAKE_MODE: %s \n",MAKE_MODEL);
	  
	 modbus_MAPPING_SETTING_t *parameter_mapping= NULL;
     uint8_t PARAMETER_COUNT = 0;
    
      parameter_mapping = (modbus_MAPPING_SETTING_t *)malloc(22 * sizeof(modbus_MAPPING_SETTING_t));
    
        if (parameter_mapping == NULL) {
             //printf("Memory allocation failed\n");
            return;
        }
        
        
	   
	if(strcmp(MAKE_MODEL,"SELEC_EM368")  == 0 ){

	    modbus_MAPPING_SETTING_t SELEC_EM368_PARAMETER_MAPPING[] = {
 
     
        {"NEW PASSWORD",  400001, "INPUT_FIELD", 0, {{}},0,1,9998,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[0],0, "INTEGER", 0,"-",1},       
        {"N/W SELECTION", 400002, "OPTION", 2, {{"0","3P -4W"},{"1","3P -3W"}},0,0,1, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[1],1, "INTEGER", 0,"-",1},
        {"CT SECONDARY",  400003, "OPTION", 2, {{"1","1A"},{"5","5A"}},0,1,5, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[2],2, "INTEGER", 0,"A",1},
        {"CT PRIMARY",  400004, "INPUT_FIELD", 0, {{}},0,5,1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3],3, "INTEGER", 0,"A",1},
      //  {"CT PRIMARY", 400004, "INPUT_FIELD", 0, {{}},0,1,1000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[3], "INTEGER", 0,"A",1},
        {"PT SECONDARY", 400005, "INPUT_FIELD", 0, {{}},0,100,5000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4],4, "INTEGER", 0,"V",1},
        {"PT PRIMARY ", 400006, "INPUT_FIELD", 0, {{}},0,100,5000, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5],5, "INTEGER", 0,"V",1},
       
               
        {"RESET ACTIVE ENERGY ", 400013, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[12],12, "INTEGER", 0,"kWh",2},
        {"RESET APPARENT ENERGY ", 400014, "OPTION", 2,{{"0","FALSE"},{"1","TRUE"}},0,0,1, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[13],13, "INTEGER", 0,"kVAh",2},
        {"RESET REACTIVE ENERGY ", 400015, "OPTION", 2,{{"0","FALSE"},{"1","TRUE"}},0,0,1, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[14],14, "INTEGER", 0,"kVArh",2},
    
          /* {"SLAVE ID ", 400009, "INPUT_FIELD", 0, {{}},0,1,225, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[8],8, "INTEGER", 0,"-",1},
             {"BAUD RATE ", 400010, "OPTION", 7, {{"0","300"},{"1","600"},{"2","1200"},{"3","2400"},{"4","4800"},{"5","9600"},{"6","19200"}},0,0,6, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[9], 9,"INTEGER", 0,"bps",3},
             {"PARITY ", 400011, "OPTION", 4, {{"0","NONE"},{"1","ODD"},{"2","EVEN"}},0,0,2, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[10],10, "INTEGER", 0,"-",3},
             {"STOP BITS ", 400012, "OPTION", 2, {{"0","1"},{"1","2"}},0,0,1, SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[11],11, "INTEGER", 0,"-",3},*/
     
     
        };
        PARAMETER_COUNT = sizeof( SELEC_EM368_PARAMETER_MAPPING) / sizeof( SELEC_EM368_PARAMETER_MAPPING[0]);
        memcpy(parameter_mapping,  SELEC_EM368_PARAMETER_MAPPING, sizeof( SELEC_EM368_PARAMETER_MAPPING));
     
        
        //memset( SELEC_EM368_PARAMETER_MAPPING, 0, sizeof(SELEC_EM368_PARAMETER_MAPPING));
        
        }else if (strcmp(MAKE_MODEL,"SELEC_EM2M")  == 0 ){
   
	    modbus_MAPPING_SETTING_t SELEC_EM2M_PARAMETER_MAPPING[] = {  
        
      
     
       {"NEW PASSWORD", 400001, "INPUT_FIELD", 0, {{}},0,0,9998,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[0],0, "INTEGER", 0,"-",1},
       {"SLAVE ID ", 400002, "INPUT_FIELD", 0, {{}},0,1,225,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[1],1, "INTEGER", 0,"-",1},
       {"DEMAND INTERVAL METHOD", 400005, "OPTION", 2, {{"0","SLIDING"},{"1","FIXED"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[4],4, "INTEGER", 0,"-",1},
       {"DEMAND INTERVAL LENGTH", 400006, "INPUT_FIELD", 0, {{}},0,1,30,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[5],5, "INTEGER", 0,"-",1},
       {"DEMAND INTERVAL DURATION", 400007, "INPUT_FIELD", 0, {{}},0,1,30,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[6],6, "INTEGER", 0,"-",1},
       {"POP", 400008, "OPTION", 6, {{"0","TOTAL Wh"},{"1","TOTAL VArh"},{"2","IP Wh"},{"3","EP Wh"},{"4","IP VArh"},{"5","EP VArh"}},0,0,5,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[7],7, "INTEGER", 0,"Wh/VArh",1},
       //   {"PULSE WEIGHT", 400009, "OPTION", 4, {{"0","1"},{"1","10"},{"2","100"},{"3","1000"}},0,0,3,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[8], "INTEGER", 0,"-",1},
       //   {"PULSE DURATION", 400010, "INPUT_FIELD", 0, {{}},2,005,200,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[9], "FLOAT", 0,"-",1},
         /* {"BAUD RATE", 400011, "OPTION", 2, {{"0","9600"},{"1","19200"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[10], "INTEGER", 0,"-",1},
            {"PARITY", 400012, "OPTION", 3, {{"0","NONE"},{"1","ODD"},{"2","EVEN"}},0,0,2,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[11], "INTEGER", 0,"-",1},
            {"STOP BITS ", 400013, "OPTION", 2, {{"0","1"},{"1","2"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[12], "INTEGER", 0,"-",1},*/
       {"BACKLIGHT OFF", 400013, "INPUT_FIELD", 0, {{}},0,0,7200,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[13],13, "INTEGER", 0,"-",1},
       {"FACTORY DEFAULT ", 400014, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[14],14, "INTEGER", 0,"-",1},
       {"RESET ACTIVE ENERGY ", 400041, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[40],40, "INTEGER", 0,"kWh",1},
       {"RESET APPARENT ENERGY ", 400042, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[41],41, "INTEGER", 0,"kVAh",1},
      {"RESET REACTIVE ENERGY ", 400043, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[42],42, "INTEGER", 0,"kVArh",1},
      {"RESET MAX DEMAND ", 400044, "OPTION", 2, {{"0","FALSE"},{"1","TRUE"}},0,0,1,SETTING_PARAMETER_READ[SLAVE_POS].SETTING_PARAMETER[43],43, "INTEGER", 0,"-",1},
        
        };
          PARAMETER_COUNT = sizeof(SELEC_EM2M_PARAMETER_MAPPING) / sizeof(SELEC_EM2M_PARAMETER_MAPPING[0]);
         memcpy(parameter_mapping, SELEC_EM2M_PARAMETER_MAPPING, sizeof(SELEC_EM2M_PARAMETER_MAPPING));
       
      

        }
        
        
        
   /* uint8_t PARAMETER_COUNT = sizeof(SELEC_EM368_PARAMETER_MAPPING) / sizeof(SELEC_EM368_PARAMETER_MAPPING[0]);
     //printf("PARAMETER_COUNT = %d\n", PARAMETER_COUNT);
	GENERATE_SLAVE_SETTING_JSON(SELEC_EM368_PARAMETER_MAPPING, PARAMETER_COUNT);
	memset(SELEC_EM368_PARAMETER_MAPPING, 0, sizeof(SELEC_EM368_PARAMETER_MAPPING));*/
	
	 if (parameter_mapping) {
        
     if (strcmp(SETTING_MODE, "GET") == 0) {
    
         //printf("PARAMETER_COUNT = %d\n", PARAMETER_COUNT);
  
       }else if (strcmp(SETTING_MODE, "SELECT") == 0) {  
	 
        PARAMETER_COUNT= SETTING_MODE_COUNT;
   
         }
   
      GENERATE_SLAVE_SETTING_JSON(parameter_mapping, SETTING_MODE, PARAMETER_COUNT,SLAVE_POS);

       if(parameter_mapping){
       free(parameter_mapping);
       parameter_mapping = NULL; 
       }
       
    }
          
 }   
     
      



void SELECTED_PARAMETER_POSITION_json_parse(const char *json_string){
	
    cJSON *root = cJSON_Parse(json_string);
    if (!root) {
         //printf("Error: JSON parsing failed!\n");
        return;
    }

    cJSON *pid_setting = cJSON_GetObjectItem(root, "PID_SETTING");
    if (!pid_setting) {
         //printf("Error: PID_SETTING not found in JSON\n");
        cJSON_Delete(root);
        return;
    }
    

    cJSON *mode = cJSON_GetObjectItem(pid_setting, "MODE");
    if (mode && cJSON_IsString(mode)) {
         //printf("MODE: %s\n", mode->valuestring);
    }

    cJSON *mapping_position = cJSON_GetObjectItem(pid_setting, "MAPPING_POSITION");
    
     if (mapping_position && cJSON_IsArray(mapping_position)) {
		
        int array_size = cJSON_GetArraySize(mapping_position);
        
         //printf("MAPPING_POSITION:");
         for (int i = 0; i < array_size; i++) {
            cJSON *value = cJSON_GetArrayItem(mapping_position, i);
             
            if (cJSON_IsNumber(value)) {
				selected_positions[i] = value->valueint;
                 //printf("selected_positions:[%d]:%d\n",i,selected_positions[i]);
            }
        }
         //printf("\n");
    }

    cJSON *position_count = cJSON_GetObjectItem(pid_setting, "POSITION_COUNT");
    if (position_count && cJSON_IsNumber(position_count)) {
		position = position_count->valueint;
         //printf("POSITION_COUNT: %d\n", position_count->valueint);
    }
    

    cJSON_Delete(root);
}
 
 esp_err_t GET_REQ_SAVED_PID_SETTING_DATA_handler(httpd_req_t *req) {
	
	
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    httpd_resp_set_hdr(req, "Connection", "keep-alive"); 
   
    ESP_LOGI("PID_SETTING_REQUEST", "POST_SAVED_PID_SETTING_DATA_handler request received");
  
    char SLAVE_ID[7];
    uint8_t SLAVE_POS = 0;
   // char SLAVE_NAME[32];
    char SLAVE_NO[7];
    char SLAVE_MODEL[25];
    char SLAVE_MAKE[25];
    char REFRESH[7] = "FALSE";
    char SETTING_MODE[25];
  
     size_t buf_len = httpd_req_get_url_query_len(req) + 1;
        if (buf_len > 1) {
			
            char *buf = malloc(buf_len);
            if (!buf) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to allocate memory for query string.");
                httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "HTTPD_500_INTERNAL_SERVER_ERROR");
                return ESP_FAIL;
            }

         
            if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to extract query string.");
                if(buf){free(buf);}
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                return ESP_FAIL;
            }
            ESP_LOGI("PID_SETTING_DATA_HANDLER", "Found URL  => %s", buf);

          
            err = httpd_query_key_value(buf, "REFRESH", REFRESH, sizeof(REFRESH));
           
            if (err != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get REFRESH parameter.");
                if(buf){free(buf);}
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                return ESP_FAIL;
            }

            err = httpd_query_key_value(buf, "SLAVE_NO", SLAVE_NO, sizeof(SLAVE_NO));
            if (err == ESP_OK) {
                SLAVE_POS = atoi(SLAVE_NO) -1 ;
                ESP_LOGI("PID_SETTING_DATA_HANDLER", " SLAVE_POS to %d", SLAVE_POS);
            } else {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SLAVE_NO parameter.");
                if(buf){free(buf);}
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                return ESP_FAIL;
            }
            
                err = httpd_query_key_value(buf, "MODE",SETTING_MODE, sizeof(SETTING_MODE));
            if (err != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SETTING_MODE parameter.");
                if(buf){free(buf);}
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                return ESP_FAIL;
            }
            
            
            err = httpd_query_key_value(buf, "SLAVE_ID", SLAVE_ID, sizeof(SLAVE_ID));
            if (err == ESP_OK) {
               // slave_id = atoi(SLAVE_ID);
               // ESP_LOGI("PID_SETTING_DATA", "SLAVE_ID to %d", slave_id_int);
            } else {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SLAVE_ID parameter.");
                if(buf){free(buf);}
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                return ESP_FAIL;
            }

           // err = httpd_query_key_value(buf, "SLAVE_NAME", SLAVE_NAME, sizeof(SLAVE_NAME));
            //if (err != ESP_OK) {
              //  ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SLAVE_NAME parameter");
                //if(buf){free(buf);}
               //httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
                //return ESP_FAIL;
           // }

            err = httpd_query_key_value(buf, "SLAVE_MODEL", SLAVE_MODEL, sizeof(SLAVE_MODEL));
            if (err != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SLAVE_MODEL parameter.");
                //if(buf){free(buf);}
               // httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, HTTPD_400_BAD_REQUEST");
               // return ESP_FAIL;
            }

            err = httpd_query_key_value(buf, "SLAVE_MAKE", SLAVE_MAKE, sizeof(SLAVE_MAKE));
            if (err != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA_HANDLER", "Failed to get SLAVE_MAKE parameter.");
             //  if(buf){free(buf);}
              // httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "HTTPD_400_BAD_REQUEST");
              // return ESP_FAIL;
            }
            
          
            

           if(buf){free(buf);}
      }

  if (req->method == HTTP_GET) {
	  
    
            if(strcmp(SETTING_MODE,"GET")==0){
                   if (strcmp(REFRESH, "TRUE") == 0){
                     SETTING_TRANSMISSION_STATUS_FLAG = false;
                        GET_DEVICE_CHANNEL_ADDRESS(SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE, "SETTING_PAGE" , "REFRESH_TRUE",SETTING_MODE,NULL,  SLAVE_POS , SLAVE_DEVICE[SLAVE_POS].SLAVE_ID);
                   }else{        
	                  GET_DEVICE_CHANNEL_ADDRESS(SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE, "SETTING_PAGE" , "REFRESH_FALSE",SETTING_MODE,NULL,  SLAVE_POS , SLAVE_DEVICE[SLAVE_POS].SLAVE_ID);
                        }

              }else if (strcmp(SETTING_MODE,"SELECTED_PARAMETER")==0){
				  
				  if(strlen(SLAVE_MODEL) <= 15 && strlen(SLAVE_MAKE) <= 15){
	              char *JSON_BODY_NVS_CONTENT = NULL;
                  err = READ_JSON_BODY_FROM_NVS(SLAVE_MODEL, "LEN_NVS", SLAVE_MAKE, &JSON_BODY_NVS_CONTENT, NULL);
                  if (err != ESP_OK){
		             ESP_LOGE("PID_SETTING_DATA_HANDLER", "POST NVS SERVER ERROR");
                     httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "NVS SERVER ERROR");
                     return ESP_FAIL;
                     }
           
                    if (JSON_BODY_NVS_CONTENT == NULL || strlen(JSON_BODY_NVS_CONTENT) == 0){
				        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SELECTED PARAMETER NOT FOUND");
		           }else{
                        SELECTED_PARAMETER_POSITION_json_parse(JSON_BODY_NVS_CONTENT);
                        if(strcmp(REFRESH, "TRUE") == 0){
                           SETTING_TRANSMISSION_STATUS_FLAG = false;
                           GET_DEVICE_CHANNEL_ADDRESS(SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE, "SETTING_PAGE" , "REFRESH_TRUE",SETTING_MODE,NULL,  SLAVE_POS , SLAVE_DEVICE[SLAVE_POS].SLAVE_ID);       
                         }else{      
	                       GET_DEVICE_CHANNEL_ADDRESS(SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE, "SETTING_PAGE" , "REFRESH_FALSE",SETTING_MODE,NULL,  SLAVE_POS , SLAVE_DEVICE[SLAVE_POS].SLAVE_ID);
                              }
 
			             }
                   
                   
                  }else{
                      ESP_LOGE("PID_SETTING_DATA_HANDLER","POST MAKE AND MODEL NAME ERROR :  %s | %s",SLAVE_MODEL,SLAVE_MAKE);
                     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID QUERY");	   		   
		              
		               }

           }else{
				
			    ESP_LOGE("PID_SETTING_DATA_HANDLER", "REQUEST SETTING MODE INVALID");
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID SETTING MODE");
                
                }
                
              
                  if(TEMP_CHAR_STR != NULL){
				
                          httpd_resp_set_type(req, "application/json");
                          httpd_resp_send(req, TEMP_CHAR_STR, HTTPD_RESP_USE_STRLEN);
                
               }else{
                          ESP_LOGE("PID_SETTING_DATA_HANDLER", "TEMP_CHAR_STR is NULL");
                          httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SETTING'S NOT AVAILABLE");
                
                     }
                     
if (TEMP_CHAR_STR){
    free(TEMP_CHAR_STR);
    TEMP_CHAR_STR = NULL;
    }   
      
    }else if(req->method ==HTTP_POST){
		
		 if(strlen(SLAVE_MODEL) <= 15 && strlen(SLAVE_MAKE) <= 15){
		
		    if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK && HTTP_POST_CONTENT){
	         ESP_LOGI("PID_SETTING_DATA_HANDLER" ,"POST Data: %s\n", HTTP_POST_CONTENT);

	   err = STORE_JSON_BODY_TO_NVS(SLAVE_MODEL, "LEN_NVS", SLAVE_MAKE, req->content_len, HTTP_POST_CONTENT, NULL);
       if(HTTP_POST_CONTENT){
	    free(HTTP_POST_CONTENT);
	    HTTP_POST_CONTENT=NULL;
	    }
	    }
	    
        if (err != ESP_OK){
            ESP_LOGE("PID_SETTING_DATA_HANDLER", "NVS SERVER ERROR");
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "NVS SERVER ERROR");
            return ESP_FAIL;
            
         }else{
			
			httpd_resp_send(req,"COMMAND SUCCESSFULL", HTTPD_RESP_USE_STRLEN);
			
		     }
        
         }else{
                     ESP_LOGE("PID_SETTING_DATA_HANDLER","GET MAKE AND MODEL NAME ERROR : %s | %s", SLAVE_MODEL,SLAVE_MAKE);
                     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID QUERY");	   
		     }
        
       
	 }else{
            httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD NOT ALLOWED");
             return ESP_FAIL;
         }
	    

    SETTING_TRANSMISSION_STATUS_FLAG = true;
    return ESP_OK;
}


///////////////////////////////////////////////////////////wwwwwwwwwwwwwwwwwwwwwwwssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssssswwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwsssss

char *PID_SETTING_RESULT_STATUS_CONTENT= NULL;

typedef struct {   
			
	    char     PARAMETER_NAME[32];
	    uint32_t PARAMETER_ADDRESS; 
	    
	    uint16_t MIN_VALUE;
	    uint16_t MAX_VALUE;
	    uint16_t CURRENT_VALUE;
	    uint8_t  CURRENT_VALUE_POSITION;
	    uint16_t DEFAULT_VALUE;
	   
	    
	    int    UPDATED_VALUE;
	    
	    char STATUS[20];
        char REASON[50];
        
} PID_SETTING_REGISTER_STRCT;

typedef struct {
	   
		PID_SETTING_REGISTER_STRCT *SETTING_REGISTER_OBJ;
	    int SLAVE_ID;
		char SLAVE_NAME[32];
	    int PARAMETER_COUNT;
	    uint8_t SLAVE_NO;    
	    char SLAVE_MAKE[32];
	    char MAKE_MODEL[32];
	    char SETTING_MODE[32];
	    
	}UPDATED_PID_SETTING_STRUCT;

UPDATED_PID_SETTING_STRUCT UPDATED_PID_SETTING_REGISTER;

void MODBUS_RTU_WRITE_RESULTS_TO_JSON(int result_count, PID_SETTING_REGISTER_STRCT *results){
	
   
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
         //printf("Error creating JSON root object\n");
        return;
    }

    cJSON *pid_set_status_obj = cJSON_CreateObject();
    if (pid_set_status_obj == NULL) {
         //printf("Error creating JSON PID_SET_STATUS_OBJ\n");
        cJSON_Delete(root);
        return;
    }

    
    for (int i = 0; i < result_count; i++) {
			
        cJSON *json_entry = cJSON_CreateObject();
        if (json_entry == NULL) {
             //printf("Error creating JSON object for result %d\n", i);
            continue;
        }

        // Add fields to the JSON object
        cJSON_AddStringToObject(json_entry, "PARAMETER_NAME", results[i].PARAMETER_NAME);
        cJSON_AddNumberToObject(json_entry, "UPDATED_VALUE", results[i].UPDATED_VALUE);
        cJSON_AddStringToObject(json_entry, "STATUS", results[i].STATUS);
        cJSON_AddStringToObject(json_entry, "REASON", results[i].REASON);

                
        char address_key[20];
        modbus_address_result_t address_result = modbus_address_handler(results[i].PARAMETER_ADDRESS);
        if (address_result.valid) {
            snprintf(address_key, sizeof(address_key), "%lu(%04X)", results[i].PARAMETER_ADDRESS, address_result.offset);
        
         } else {
            snprintf(address_key, sizeof(address_key), "INVALID_%lu", results[i].PARAMETER_ADDRESS);
                }

             cJSON_AddItemToObject(pid_set_status_obj, address_key, json_entry);
        }

    cJSON_AddItemToObject(root, "PID_SETTING_STATUS", pid_set_status_obj);

   
char *json_string = cJSON_Print(root);
    if(root){
    cJSON_Delete(root);  // Free JSON structure immediately after conversion
   }
    if (json_string == NULL) {
         //printf("Error converting JSON to string\n");
        return;
    }

    uint16_t json_string_len = strlen(json_string);
     //printf("json_length = %d \n", json_string_len);

    // Free previously allocated memory safely
    if (PID_SETTING_RESULT_STATUS_CONTENT != NULL) {
        free(PID_SETTING_RESULT_STATUS_CONTENT);
        PID_SETTING_RESULT_STATUS_CONTENT = NULL;
    }

    // Allocate memory with error checking
    PID_SETTING_RESULT_STATUS_CONTENT = malloc(json_string_len + 2);
    if (PID_SETTING_RESULT_STATUS_CONTENT != NULL) {
        strncpy(PID_SETTING_RESULT_STATUS_CONTENT, json_string, json_string_len + 1);
        PID_SETTING_RESULT_STATUS_CONTENT[json_string_len] = '\n';
        PID_SETTING_RESULT_STATUS_CONTENT[json_string_len + 1] = '\0';
    } else {
         //printf("Memory allocation failed for PID_SETTING_RESULT_STATUS_CONTENT.\n");
    }

     //printf("\n--- MODBUS Write Results JSON ---\n%s\n", json_string);
     if (json_string){
    free(json_string);  
    json_string = NULL;
    }// Free json_string safely
}


void MODBUS_RTU_WRITE_PID_SETTING_OPERATION( uint8_t register_index , UPDATED_PID_SETTING_STRUCT *NEW_SETTING){
	
  
 
    if (NEW_SETTING == NULL || NEW_SETTING->SETTING_REGISTER_OBJ == NULL) {
		 //printf("Error: Invalid PID settings structure.\n");
        return;
    }

     //printf("\n--- PID Settings ---\n");
    
     //printf("Slave ID: %d\n", NEW_SETTING->SLAVE_ID);
     //printf("Number of Parameters FOR SETTING: %d\n", NEW_SETTING->PARAMETER_COUNT);

    PID_SETTING_REGISTER_STRCT *PID_SETTING_RESULTS = malloc(register_index *sizeof(PID_SETTING_REGISTER_STRCT));
     if (PID_SETTING_RESULTS == NULL){
         //printf("Error: Memory allocation failed for PID_SETTING_RESULTS.\n");
        return;
     }memset(PID_SETTING_RESULTS, 0, sizeof(PID_SETTING_REGISTER_STRCT) * NEW_SETTING->PARAMETER_COUNT);
    
     uint8_t  result_count = 0;
   
       // for (int i = 0; i < NEW_SETTING->PARAMETER_COUNT; i++) {
		
	 if ( NEW_SETTING->PARAMETER_COUNT > register_index  || NEW_SETTING->PARAMETER_COUNT < register_index  ) {
			 
         //printf("Warning: Only %d registers parsed out of %d specified.\n", register_index,  NEW_SETTING->PARAMETER_COUNT);
       
       }else{
		   
		    //printf("CORRECT: Only %d registers SAME AS %d  PARAMETER specified.\n", register_index,  NEW_SETTING->PARAMETER_COUNT);
		   
	        }
       
    for (int i = 0; i < register_index; i++) {
		
        PID_SETTING_REGISTER_STRCT *reg = &NEW_SETTING->SETTING_REGISTER_OBJ[i];
       
         //printf("Parameter %d:\n", i + 1);
         //printf("PARAMETER_ADDRESS: %lu\n",       reg->PARAMETER_ADDRESS);
         //printf("PARAMETER_NAME: %s\n",           reg->PARAMETER_NAME);
         //printf("Range: MIN: %d, MAX: %d\n",      reg->MIN_VALUE, reg->MAX_VALUE);
         //printf("DEFAULT VALUE  : %d \n",         reg->DEFAULT_VALUE);
         //printf("CURRENT VALUE POSITION : %d \n", reg->CURRENT_VALUE_POSITION);
         //printf("CURRENT VALUE  : %d \n",         reg->CURRENT_VALUE);
         //printf("UPDATED VALUE  : %d \n",         reg->UPDATED_VALUE);

        modbus_address_result_t ADDRESS_result = modbus_address_handler(reg->PARAMETER_ADDRESS);


        strncpy(PID_SETTING_RESULTS[result_count].PARAMETER_NAME,     reg->PARAMETER_NAME, sizeof(PID_SETTING_RESULTS[result_count].PARAMETER_NAME) - 1);
        PID_SETTING_RESULTS[result_count].UPDATED_VALUE     = reg->UPDATED_VALUE;
        PID_SETTING_RESULTS[result_count].PARAMETER_ADDRESS = reg->PARAMETER_ADDRESS;
          
     if (ADDRESS_result.valid) {
			
			 SETTING_TRANSMISSION_STATUS_FLAG = false;
			 RESPONSE_SUCCESS_FLAG=true;
			 
			 vTaskDelay(2000 / portTICK_PERIOD_MS); 
			  //printf("Address: Offset: 0x%04X, Function Code: 0x%02X\n", ADDRESS_result.offset, ADDRESS_result.FUNCTION_CODE);
         
            GET_DEVICE_CHANNEL_ADDRESS(SLAVE_DEVICE[ NEW_SETTING->SLAVE_NO - 1].COMPANY_MAKE, "---" , "WRITE_CHECK_VALUE",NULL,NULL, NEW_SETTING->SLAVE_NO , NEW_SETTING->SLAVE_ID );
    
            REGISTER_READ_MODBUS_RTU(3,3000,NEW_SETTING->SLAVE_ID, REGISTER_FUNCTION, WRITE_ADDRESS_REGISTER, REGISTER_QUANTITY);  ///FOR CLEARING BUFFFF
           
            if(RECIEVE_VALID_DATA_FLAG ==true &&  SETTING_TRANSMISSION_STATUS_FLAG == false ){
			   
			   RECIEVE_VALID_DATA_FLAG=false;   
		     
		       vTaskDelay(700 / portTICK_PERIOD_MS);
		   
             REGISTER_WRITE_MODBUS_RTU(3,4000,NEW_SETTING->SLAVE_ID, 0X06, ADDRESS_result.offset, reg->UPDATED_VALUE);
             
           
            if (RECIEVE_VALID_DATA_FLAG){
				
				RECIEVE_VALID_DATA_FLAG=false;
			    SETTING_PARAMETER_READ[NEW_SETTING->SLAVE_NO- 1].SETTING_PARAMETER[reg->CURRENT_VALUE_POSITION] =reg->UPDATED_VALUE;
			    
                strcpy(PID_SETTING_RESULTS[result_count].STATUS, "SUCCESSFUL");
                strcpy(PID_SETTING_RESULTS[result_count].REASON, "---");
                 //printf("Write SUCCESSFUL FOR %s\n", reg->PARAMETER_NAME);
          
            } else {
				
                strcpy(PID_SETTING_RESULTS[result_count].STATUS, "FAILED");
                strcpy(PID_SETTING_RESULTS[result_count].REASON, MODBUS_ERROR_CHECK_STR);
                 //printf("Write FAILED  FOR %s\n", reg->PARAMETER_NAME);  
                             
             
                   }
                   
                   
              }else{
				  
				   strcpy(PID_SETTING_RESULTS[result_count].STATUS, "FAILED");
                   strcpy(PID_SETTING_RESULTS[result_count].REASON, MODBUS_ERROR_CHECK_STR);
				    //printf("WRITE_CHECK_VALUE FAILED \n"); 
			    
			       }   
            
            
     }else {
			
			 RESPONSE_SUCCESS_FLAG=true;
			 strcpy(PID_SETTING_RESULTS[result_count].STATUS, "INVALID ADDRESS");
			  //printf("INVALID MODVUS address  %s\n", reg->PARAMETER_NAME);
                                
            }

        result_count++;
    }
    

     MODBUS_RTU_WRITE_RESULTS_TO_JSON(result_count, PID_SETTING_RESULTS);
     free(PID_SETTING_RESULTS);

}


int Convert_UPDATED_PID_SETTING_DATA_JSON_TO_STRING(const char *json_str, UPDATED_PID_SETTING_STRUCT *PID_UPDATED_SETTING) {
  
  
    // Check for null input
    if (json_str == NULL || PID_UPDATED_SETTING == NULL) {
         //printf("Error: NULL input arguments.\n");
        return 0;
    }

    // Parse the JSON string
    cJSON *root = cJSON_Parse(json_str);
    if (root == NULL) {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr) {
             //printf("JSON Parse Error: %s\n", error_ptr);
        } else {
             //printf("JSON Parse Error: Unknown error.\n");
        }
        return 0 ;
    }

    // Get the "PID_SETTING" object
    cJSON *PID_SETTING_OBJ = cJSON_GetObjectItem(root, "PID_SETTING");
    if (!PID_SETTING_OBJ || !cJSON_IsObject(PID_SETTING_OBJ)) {
         //printf("Error: 'PID_SETTING' not found or invalid in JSON.\n");
       if(root){	cJSON_Delete(root); }
        return 0;
    }

    // Extract "PARAMETER_COUNT"
    cJSON *temp = cJSON_GetObjectItem(PID_SETTING_OBJ, "PARAMETER_COUNT");
    if (!temp || !cJSON_IsNumber(temp)) {
         //printf("Error: 'PARAMETER_COUNT' is missing or invalid.\n");
        PID_UPDATED_SETTING->PARAMETER_COUNT = 0;
       if(root){	cJSON_Delete(root); }
        return 0;
    }
    PID_UPDATED_SETTING->PARAMETER_COUNT = temp->valueint;

    if (PID_UPDATED_SETTING->PARAMETER_COUNT <= 0) {
         //printf("Error: 'PARAMETER_COUNT' must be greater than 0.\n");
         if(root){	cJSON_Delete(root); }
        return 0 ;
    }

    // Allocate memory for registers
    


    cJSON *DEVICE_ID_temp = cJSON_GetObjectItem(PID_SETTING_OBJ, "SLAVE_ID");
    if (!DEVICE_ID_temp || !cJSON_IsNumber(DEVICE_ID_temp)) {
         //printf("Warning: 'SLAVE_ID' is missing or invalid. Defaulting to 1.\n");
       return 0;
        
    } else {
        PID_UPDATED_SETTING->SLAVE_ID = DEVICE_ID_temp->valueint;
    }
    
    cJSON *DEVICE_SLAVE_NO_temp = cJSON_GetObjectItem(PID_SETTING_OBJ, "SLAVE_NO");
    if (!DEVICE_SLAVE_NO_temp || !cJSON_IsNumber(DEVICE_SLAVE_NO_temp)) {
		
         //printf("Warning: 'DEVICE_SLAVE_NO' is missing or invalid. Defaulting to 1.\n");
        return 0;
        
    } else {
		
        PID_UPDATED_SETTING->SLAVE_NO = DEVICE_SLAVE_NO_temp->valueint;
     }
    
    cJSON *TEMP = cJSON_GetObjectItem(PID_SETTING_OBJ, "SLAVE_MAKE");
    if (!TEMP || !cJSON_IsString(TEMP)) {
   
	    //printf("Warning: 'SLAVE_MAKE' is missing or invalid \n");
       strncpy(PID_UPDATED_SETTING->SLAVE_MAKE, "N/A", sizeof(PID_UPDATED_SETTING->SLAVE_MAKE) - 1);
      return 0 ;
    } else {
		
        strncpy(PID_UPDATED_SETTING->SLAVE_MAKE, TEMP->valuestring, sizeof(PID_UPDATED_SETTING->SLAVE_MAKE) - 1);
    }
    
    TEMP = cJSON_GetObjectItem(PID_SETTING_OBJ, "SLAVE_MODEL");
     
    if (!TEMP || !cJSON_IsString(TEMP)){
   
	    //printf("Warning: 'SLAVE_MODEL' is missing or invalid \n");
       strncpy(PID_UPDATED_SETTING->MAKE_MODEL, "N/A", sizeof(PID_UPDATED_SETTING->MAKE_MODEL) - 1);
      return 0 ;
  
    }else{
		
        strncpy(PID_UPDATED_SETTING->MAKE_MODEL, TEMP->valuestring, sizeof(PID_UPDATED_SETTING->MAKE_MODEL) - 1);
           
         }
    
     TEMP = cJSON_GetObjectItem(PID_SETTING_OBJ, "SLAVE_NAME");
     
    if (!TEMP || !cJSON_IsString(TEMP)) {
   
	    //printf("Warning: 'SLAVE_NAME is missing or invalid \n");
       strncpy(PID_UPDATED_SETTING->SLAVE_NAME, "N/A", sizeof(PID_UPDATED_SETTING->SLAVE_NAME) - 1);
       return 0 ;
    } else {
		
        strncpy(PID_UPDATED_SETTING->SLAVE_NAME, TEMP->valuestring, sizeof(PID_UPDATED_SETTING->SLAVE_NAME) - 1);
    }
    
    TEMP = cJSON_GetObjectItem(PID_SETTING_OBJ, "SETTING_MODE");
      if (!TEMP || !cJSON_IsString(TEMP)) {
   
	    //printf("Warning: 'SETTING_MODE' is missing or invalid \n");
       strncpy(PID_UPDATED_SETTING->SETTING_MODE, "N/A", sizeof(PID_UPDATED_SETTING->SETTING_MODE) - 1);
       
      return 0;
      
      }else{
		
             strncpy(PID_UPDATED_SETTING->SETTING_MODE, TEMP->valuestring, sizeof(PID_UPDATED_SETTING->SETTING_MODE) - 1);
        
           }
          
      PID_UPDATED_SETTING->SETTING_REGISTER_OBJ = (PID_SETTING_REGISTER_STRCT *)malloc(PID_UPDATED_SETTING->PARAMETER_COUNT * sizeof(PID_SETTING_REGISTER_STRCT));
 
    if (!PID_UPDATED_SETTING->SETTING_REGISTER_OBJ) {
         //printf("Error: Memory allocation failed for 'SETTING_REGISTER_OBJ'.\n");
        if(root){	cJSON_Delete(root); }
        return 0;
    }
    
  
      int register_index = 0;
      
      cJSON *entry;
      cJSON_ArrayForEach(entry, PID_SETTING_OBJ) {
		  
        // Skip non-register entries
        if (strcmp(entry->string, "PARAMETER_COUNT") == 0 || strcmp(entry->string, "SLAVE_ID") == 0 || strcmp(entry->string, "SLAVE_NAME") == 0 ||strcmp(entry->string, "SLAVE_MAKE") == 0 || strcmp(entry->string, "SLAVE_MODEL") == 0 || strcmp(entry->string, "SLAVE_NO") == 0 || strcmp(entry->string, "SETTING_MODE") == 0 ) {
            continue;
        }

        if (register_index >= PID_UPDATED_SETTING->PARAMETER_COUNT) {
			
             //printf("Error: JSON contains more registers than 'PARAMETER_COUNT'. Skipping extra entries.\n");
            break;
        }

        PID_SETTING_REGISTER_STRCT *REGISTER_READ = &PID_UPDATED_SETTING->SETTING_REGISTER_OBJ[register_index++];
        
        REGISTER_READ->PARAMETER_ADDRESS = (uint32_t)strtoul(entry->string, NULL, 10);

        cJSON *param = cJSON_GetObjectItem(entry, "PARAMETER_NAME");
        
        if (!param || !cJSON_IsString(param)) {
             //printf("Warning: 'PARAMETER_NAME' missing or invalid for register %d. Defaulting to 'N/A'.\n", register_index);
            strncpy(REGISTER_READ->PARAMETER_NAME, "N/A", sizeof(REGISTER_READ->PARAMETER_NAME) - 1);
        } else {
            strncpy(REGISTER_READ->PARAMETER_NAME, param->valuestring, sizeof(REGISTER_READ->PARAMETER_NAME) - 1);
        }

        cJSON *MIN_VALUE_KEY = cJSON_GetObjectItem(entry, "MIN_VALUE");
        REGISTER_READ->MIN_VALUE = (MIN_VALUE_KEY && cJSON_IsNumber(MIN_VALUE_KEY)) ? MIN_VALUE_KEY->valueint : 0;

        cJSON *MAX_VALUE_KEY = cJSON_GetObjectItem(entry, "MAX_VALUE");
        REGISTER_READ->MAX_VALUE = (MAX_VALUE_KEY && cJSON_IsNumber(MAX_VALUE_KEY)) ? MAX_VALUE_KEY->valueint : 0;

        cJSON *CURRENT_VALUE_KEY = cJSON_GetObjectItem(entry, "CURRENT_VALUE");
        REGISTER_READ->CURRENT_VALUE = (CURRENT_VALUE_KEY && cJSON_IsNumber(CURRENT_VALUE_KEY)) ? CURRENT_VALUE_KEY->valueint : 0;
        
         cJSON *CURRENT_VALUE_POSITION_KEY =cJSON_GetObjectItem(entry, "CURRENT_VALUE_POSITION");
         
        REGISTER_READ->CURRENT_VALUE_POSITION = (CURRENT_VALUE_POSITION_KEY && cJSON_IsNumber(CURRENT_VALUE_POSITION_KEY)) ? CURRENT_VALUE_POSITION_KEY->valueint : 0;

        cJSON *UPDATED_VALUE_KEY = cJSON_GetObjectItem(entry, "UPDATED_VALUE");
        REGISTER_READ->UPDATED_VALUE = (UPDATED_VALUE_KEY && cJSON_IsNumber(UPDATED_VALUE_KEY)) ? UPDATED_VALUE_KEY->valueint : 0;
        
     
         
        
        // Debug output for each register
         //printf("Register %d:\n", register_index);
         //printf("  PARAMETER_ADDRESS: %lu\n", REGISTER_READ->PARAMETER_ADDRESS);
         //printf("  PARAMETER_NAME: %s\n", REGISTER_READ->PARAMETER_NAME);
         //printf("  MIN_VALUE: %d\n", REGISTER_READ->MIN_VALUE);
         //printf("  MAX_VALUE: %d\n", REGISTER_READ->MAX_VALUE);
         //printf("  CURRENT_VALUE: %d\n", REGISTER_READ->CURRENT_VALUE);
         //printf("  CURRENT_VALUE_POSITION: %d\n", REGISTER_READ->CURRENT_VALUE_POSITION);
         //printf("  UPDATED_VALUE: %d\n", REGISTER_READ->UPDATED_VALUE);
    }

    // Check if fewer registers were parsed than expected
    if (register_index < PID_UPDATED_SETTING->PARAMETER_COUNT) {
         //printf("Warning: Only %d registers parsed out of %d specified.\n", register_index, PID_UPDATED_SETTING->PARAMETER_COUNT);
    }


    if(root){	cJSON_Delete(root); }
     return register_index;
    
}

 esp_err_t UPDATED_PID_SETTING_DATA_handler(httpd_req_t *req){

 
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*" );
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");


	ESP_LOGI("UPDATED_PID_SETTING_HTTP"," GET_UPDATED_PID_SETTING_DATA_handler ");
    //REQUEST_HEADER(req);
  
 
  if(req->method ==HTTP_PUT){
	  
    SETTING_TRANSMISSION_STATUS_FLAG =false;
    
        	     if(FETCH_HTTP_POST_CONTENT(req, &HTTP_POST_CONTENT) == ESP_OK ){
	                ESP_LOGI("WIFI_CONFIGURATION_PARSE" ,"POST Data: %s\n", HTTP_POST_CONTENT);
        	       }

  		    ESP_LOGI("UPDATED_PID_SETTING_HTTP", "GET_UPDATED_PID_SETTING_DATA:%s\n", HTTP_POST_CONTENT);

          uint8_t c = Convert_UPDATED_PID_SETTING_DATA_JSON_TO_STRING(HTTP_POST_CONTENT, &UPDATED_PID_SETTING_REGISTER);
          if(HTTP_POST_CONTENT){
  		  free(HTTP_POST_CONTENT);
  		  HTTP_POST_CONTENT =NULL;
  		  }
          MODBUS_RTU_WRITE_PID_SETTING_OPERATION(c,&UPDATED_PID_SETTING_REGISTER);
          
                  
    if(RESPONSE_SUCCESS_FLAG){      
	  
	  RESPONSE_SUCCESS_FLAG =false;
  	  httpd_resp_send(req,  PID_SETTING_RESULT_STATUS_CONTENT, HTTPD_RESP_USE_STRLEN);
  	  SETTING_TRANSMISSION_STATUS_FLAG = true;
  	  
	 if (PID_SETTING_RESULT_STATUS_CONTENT != NULL){
        free(PID_SETTING_RESULT_STATUS_CONTENT);
        PID_SETTING_RESULT_STATUS_CONTENT = NULL;
    }
    
	 }else{ 
		 
	 httpd_resp_send(req,  "SYSTEM FAILED", HTTPD_RESP_USE_STRLEN);
	 SETTING_TRANSMISSION_STATUS_FLAG = true;
	}
	
   free(UPDATED_PID_SETTING_REGISTER.SETTING_REGISTER_OBJ); //free after send status 

	 
  }else{
	  
	  ESP_LOGI("UPDATED_PID_SETTING_DATA_handler", "Unsupported method");
	  httpd_resp_send_404(req);
	  
      }
  		       
    return ESP_OK;

}






/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


//void http_server_task(void *arg){

void API_http_server_task(){

static  const httpd_uri_t cors_handle_SYSTEM_DATE_TIME= {
		   
                            .uri       = "/SYSTEM_DATE_TIME",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_SYSTEM_DATE_TIME);


static const httpd_uri_t SYSTEM_DATE_TIME_URI = {
		   
                          .uri       = "/SYSTEM_DATE_TIME",
                          .method    = HTTP_POST,
                          .handler   = SYSTEM_DATE_TIME_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &SYSTEM_DATE_TIME_URI);
       
          
static const httpd_uri_t cors_handle_REPORT_FILE_NAME_GET = {
		   
                            .uri       = "/REPORT_FILE_NAME_GET",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_GET);

static const httpd_uri_t REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_GET",
                          .method    = HTTP_GET,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &REPORT_FILE_NAME_URI);

static const httpd_uri_t cors_handle_REPORT_FILE_NAME_DELETE = {
		   
                            .uri       = "/REPORT_FILE_NAME_DELETE",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_DELETE);


static const httpd_uri_t delete_REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_DELETE",
                          .method    = HTTP_DELETE,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &delete_REPORT_FILE_NAME_URI);

static const httpd_uri_t cors_handle_REPORT_FILE_NAME_PUT = {
		   
                            .uri       = "/REPORT_FILE_NAME_PUT",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_PUT);

static const httpd_uri_t PUT_REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_PUT",
                          .method    = HTTP_PUT,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &PUT_REPORT_FILE_NAME_URI);


static const httpd_uri_t POST_REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_POST",
                          .method    = HTTP_POST,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &POST_REPORT_FILE_NAME_URI);
      
static const httpd_uri_t  cors_handle_REPORT_FILE_LOGS = {
		   
                            .uri       = "/REPORT_LOGS",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_LOGS);

static const httpd_uri_t REPORT_FILE_LOGS_URI = {
		   
                          .uri       = "/REPORT_LOGS",
                          .method    = HTTP_GET,
                          .handler   = REPORT_FILE_LOGS_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &REPORT_FILE_LOGS_URI);
       
static const  httpd_uri_t report_download_cors_handle = {
       
         .uri       = "/REPORT_LOG_DOWNLOAD",
         .method    = HTTP_OPTIONS,
         .handler   = cors_handle,
    	 .user_ctx  = NULL

};httpd_register_uri_handler(server, &report_download_cors_handle);
    	  
    
static const  httpd_uri_t report_download_uri = {
       
         .uri       = "/REPORT_LOG_DOWNLOAD",
         .method    = HTTP_GET,
         .handler   = REPORT_LOG_DOWNLOAD_HANDLER,
         .user_ctx  = NULL
  
};httpd_register_uri_handler(server, &report_download_uri);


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
    	           
    	           
    	           
 static const httpd_uri_t cors_OTHER_CHANNEL_WRITE_MODBUS = {
		   
                            .uri       = "/OTHER_CHANNEL_WRITE_MODBUS",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
 };httpd_register_uri_handler(server, &cors_OTHER_CHANNEL_WRITE_MODBUS);


 static const httpd_uri_t OTHER_CHANNEL_WRITE_MODBUS_URI = {

    	     	        .uri       = "/OTHER_CHANNEL_WRITE_MODBUS",
    	     	        .method    = HTTP_POST,
    	     	        .handler   = OTHER_CHANNEL_WRITE_MODBUS_handler,
    	     	        .user_ctx  = NULL

};httpd_register_uri_handler(server, &OTHER_CHANNEL_WRITE_MODBUS_URI);


static const httpd_uri_t cors_4CONFIG_DATA = {
         .uri       = "/PID_LIVE_DATA",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
};httpd_register_uri_handler(server,&cors_4CONFIG_DATA);

   static const httpd_uri_t live_DATA  = {
         .uri       = "/PID_LIVE_DATA",
         .method    = HTTP_GET,
         .handler   =LIVE_DATA_GET_HANDLER,
         .user_ctx  = NULL,
         .is_websocket = true,
         .handle_ws_control_frames = true

};httpd_register_uri_handler(server, &live_DATA);


  
static const httpd_uri_t SOFT_SETTING_URI = {
	  
      .uri       = "/SOFT_SETTING",
      .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
      .handler   = SOFT_SETTING_handler,//CHANNEL_CONFIGURATION_handler,
      .user_ctx  = NULL
  

 };httpd_register_uri_handler(server, &SOFT_SETTING_URI);
 
 
  static const httpd_uri_t cors_SOFT_SETTING= {
       .uri       = "/SOFT_SETTING",
       .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   
 };httpd_register_uri_handler(server,&cors_SOFT_SETTING);

 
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




  static const httpd_uri_t cors_SLAVE_CONFIGURATION_DATA = {
         .uri       = "/SLAVE_CONFIGURATION_DATA",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
  };httpd_register_uri_handler(server,&cors_SLAVE_CONFIGURATION_DATA);


  static const httpd_uri_t  POST_SLAVE_CONFIGURATION_URI = {
      .uri       = "/SLAVE_CONFIGURATION_DATA",
      .method    =  HTTP_POST,  
      .handler   = SLAVE_CONFIGURATION_DATA_handler,
      .user_ctx  = NULL
  }; httpd_register_uri_handler(server, &POST_SLAVE_CONFIGURATION_URI);
  
  
  static const httpd_uri_t  GET_SLAVE_CONFIGURATION_URI = {
      .uri       = "/SLAVE_CONFIGURATION_DATA",
      .method    =  HTTP_GET, 
      .handler   = SLAVE_CONFIGURATION_DATA_handler,
      .user_ctx  = NULL
  }; httpd_register_uri_handler(server, &GET_SLAVE_CONFIGURATION_URI);
   
 
 

  static const httpd_uri_t cors_DEVICE_STATE = {
          .uri       = "/LIVE_DATA_DEVICE_STATE",
          .method    = HTTP_OPTIONS,
          .handler   =cors_handle,
          .user_ctx  = NULL

};httpd_register_uri_handler(server,&cors_DEVICE_STATE );



  static const httpd_uri_t LIVE_DATA_DEVICE_STATE = {
         .uri       = "/LIVE_DATA_DEVICE_STATE",
        .method    =  HTTP_POST,
        .handler   = PID_DATA_TEMPLATE_RUN_STOP_HTTP_handler,
      .user_ctx  = NULL

}; httpd_register_uri_handler(server, &LIVE_DATA_DEVICE_STATE);



 /*static const httpd_uri_t cors_LIVE_DATA_SET_VALUE = {
	  
         .uri       = "/LIVE_DATA_SET_VALUE",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
 
 };httpd_register_uri_handler(server,&cors_LIVE_DATA_SET_VALUE );


 static const httpd_uri_t LIVE_DATA_SET_VALUE = {
	  
      .uri       = "/LIVE_DATA_SET_VALUE",
      .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
      .handler   = LIVE_DATA_SET_VALUE_handler,//CHANNEL_CONFIGURATION_handler,
      .user_ctx  = NULL
 }; httpd_register_uri_handler(server, &LIVE_DATA_SET_VALUE);*/
  


  static const httpd_uri_t cors_BATCH_CONFIGURATION = {
	  
         .uri       = "/BATCH_CONFIGURATION",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
     };httpd_register_uri_handler(server,&cors_BATCH_CONFIGURATION );


  static const httpd_uri_t URI_BATCH_CONFIGURATION = {
	  
      .uri       = "/BATCH_CONFIGURATION",
      .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
      .handler   = BATCH_CONFIGURATION_handler,//CHANNEL_CONFIGURATION_handler,
      .user_ctx  = NULL
  }; httpd_register_uri_handler(server, &URI_BATCH_CONFIGURATION);
 
 
 
 
 static const httpd_uri_t cors_HOOTER_FEEDBACK = {
	  
         .uri       = "/HOOTER_FEEDBACK",
         .method    = HTTP_OPTIONS,
         .handler   =cors_handle,
         .user_ctx  = NULL
     };httpd_register_uri_handler(server,&cors_HOOTER_FEEDBACK );



  static const httpd_uri_t URI_HOOTER_FEEDBACK = {
	  
      .uri       = "/HOOTER_FEEDBACK",
      .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
      .handler   = HOOTER_FEEDBACK_handler,
      .user_ctx  = NULL
  }; httpd_register_uri_handler(server, &URI_HOOTER_FEEDBACK);
 
 

  static const httpd_uri_t GET_URI_HOOTER_FEEDBACK = {
	  
      .uri       = "/HOOTER_FEEDBACK",
      .method    =  HTTP_GET,  // HTTP_ACL,  //HTTP_ANY
      .handler   = HOOTER_FEEDBACK_handler,
      .user_ctx  = NULL
  }; httpd_register_uri_handler(server, &GET_URI_HOOTER_FEEDBACK);
 
 
 
  static const httpd_uri_t cors_SAVED_PID_SETTING_DATA_GET= {
	  
       .uri       = "/SAVED_DEVICE_SETTING_DATA_GET",
       .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   };httpd_register_uri_handler(server,&cors_SAVED_PID_SETTING_DATA_GET);

   static const httpd_uri_t SAVED_PID_SETTING_DATA = {
       .uri       = "/SAVED_DEVICE_SETTING_DATA_GET",
       .method    =  HTTP_GET,  // HTTP_ACL,  //HTTP_ANY
       .handler   =   GET_REQ_SAVED_PID_SETTING_DATA_handler,//CHANNEL_CONFIGURATION_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &SAVED_PID_SETTING_DATA);


  static const httpd_uri_t cors_SAVED_PID_SETTING_PUT = {
       .uri       = "/SAVED_DEVICE_SETTING_DATA_PUT",
        .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &cors_SAVED_PID_SETTING_PUT );
   
   
  static const httpd_uri_t PUT_SAVED_PID_SETTING_DATA = {
       .uri       = "/SAVED_DEVICE_SETTING_DATA_PUT",
       .method    =  HTTP_PUT,  // HTTP_ACL,  //HTTP_ANY
       .handler   =   GET_REQ_SAVED_PID_SETTING_DATA_handler,//CHANNEL_CONFIGURATION_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &PUT_SAVED_PID_SETTING_DATA);
   
   
    static const httpd_uri_t cors_POST_SAVED_DEVICE_SETTING_DATA= {
	  
       .uri       ="/POST_SAVED_DEVICE_SETTING_DATA",
       .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   };httpd_register_uri_handler(server,&cors_POST_SAVED_DEVICE_SETTING_DATA);
   
    static const httpd_uri_t POST_SAVED_PID_SETTING_DATA = {
       .uri       = "/POST_SAVED_DEVICE_SETTING_DATA",
       .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
       .handler   =   GET_REQ_SAVED_PID_SETTING_DATA_handler,//CHANNEL_CONFIGURATION_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &POST_SAVED_PID_SETTING_DATA);
   
   
/*   
     static const httpd_uri_t cors_SENSORS_SETTINGS= {
	  
       .uri       ="/SENSOR_CALIBRATION",
       .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   };httpd_register_uri_handler(server,&cors_SENSORS_SETTINGS);
   
    static const httpd_uri_t POST_SENSORS_SETTINGS = {
       .uri       = "/SENSOR_CALIBRATION",
       .method    =  HTTP_POST,  // HTTP_ACL,  //HTTP_ANY
       .handler   =   SENSORS_SETTINGS_handler,//CHANNEL_CONFIGURATION_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &POST_SENSORS_SETTINGS);
   
    static const httpd_uri_t GET_SENSORS_SETTINGS = {
       .uri       = "/SENSOR_CALIBRATION",
       .method    =  HTTP_GET,  // HTTP_ACL,  //HTTP_ANY
       .handler   =   SENSORS_SETTINGS_handler,//CHANNEL_CONFIGURATION_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, &GET_SENSORS_SETTINGS);
   
   
   */
  

  static const httpd_uri_t cors_UPDATED_PID_SETTING_DATA= {
	  
       .uri       = "/UPDATED_DEVICE_SETTING_DATA",
       .method    = HTTP_OPTIONS,
       .handler   =cors_handle,
       .user_ctx  = NULL
   };httpd_register_uri_handler(server,&cors_UPDATED_PID_SETTING_DATA);
   

  static const httpd_uri_t POST_UPDATED_PID_SETTING_DATA_URI = {
	  
       .uri       = "/UPDATED_DEVICE_SETTING_DATA",
       .method    =    HTTP_PUT,  // 
       .handler   =   UPDATED_PID_SETTING_DATA_handler,
       .user_ctx  = NULL
   }; httpd_register_uri_handler(server, & POST_UPDATED_PID_SETTING_DATA_URI);
   
  
    static const httpd_uri_t cors_SIREN_CONTROL = {
      
        .uri       = "/SIREN_CONTROL",
        .method    = HTTP_OPTIONS,
        .handler   =cors_handle,
        .user_ctx  = NULL
 };httpd_register_uri_handler(server,&cors_SIREN_CONTROL);

  
  static const httpd_uri_t POST_SIREN_CONTROL_URI = {
      
        .uri       = "/SIREN_CONTROL",
        .method    = HTTP_POST,
        .handler   = SIREN_CONTROL_HTTP_handler,
        .user_ctx  = NULL
 
 };httpd_register_uri_handler(server, &POST_SIREN_CONTROL_URI);

  
    
 INIT_SAMPLE_MANAGER_URI();

/*   }else{
         ESP_LOGE("HTTP SERVER", "Failed to start server");
         server = NULL;
        
        }

    vTaskDelete(NULL);  // Delete the task once server starts
  //  return server;
  */
  }





/*
 void MQTT_LIVE_DATA_TASK(void *pvParameters){
	 
  while (1){

     vTaskDelay(700 / portTICK_PERIOD_MS);   
    
    if(MQTT_REPORT_TASK_FLAG){
		 
	            if(MQTT_CONNECTED_FLAG){
	   			err = LIVE_DATA_CONVERT_JSON(); 
			    if(err == ESP_OK && LIVE_DATA_CONTENT){
                sprintf( MQTT_TOPIC_KEY,"topic/live/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
                PUBLISH_MQTT_DATA( MQTT_TOPIC_KEY,LIVE_DATA_CONTENT,0);
                // printf("LIVE_DATA_BUFFER....... %s\n",LIVE_DATA_CONTENT);
                  }
              }
    
  
     }else{
			   ESP_LOGW("MQTT_LIVE_DATA_TASK" ," SEND MQTT TASK PAUSED \n");
	           vTaskDelay(2000 / portTICK_PERIOD_MS); 
          }
          
       // REPORT_DATA_SYNC_TASK_FLAG=true; && MQTT_CONNECTED_FLAG 
       if(!REPORT_DATA_SYNC_TASK_FLAG && SD_CARD_INITALIZE_SUCCESS_FLAG && REPORT_TRANSMISSION_STATUS_FLAG && SLAVE_DEVICE_COUNT >= 1){
			if(xTaskCreatePinnedToCore( REPORT_DATA_SYNC_TASK, "REPORT_DATA_SYNC_TASK", 6192, NULL, tskIDLE_PRIORITY + 2,NULL,0) != pdPASS) {
               ESP_LOGE("MQTT_LIVE_DATA_TASK", "Failed to CREATE REPORT_DATA_SYNC_TASK");
              }	else{   REPORT_DATA_SYNC_TASK_FLAG = true;  }

		 }else{
			       if(!REPORT_DATA_SYNC_TASK_FLAG){  // ESP_LOGW("MQTT_LIVE_DATA_TASK", "REPORT_DATA_SYNC_TASK NOT INITIALIZED");  
			       }
			  }
	     
         
           if(REPORT_TRANSMISSION_STATUS_FLAG){
		    time(&CURRENT_TIME_REPORT);
		   
           for(uint8_t  REPORT_SLAVE_POS = 0; REPORT_SLAVE_POS < SLAVE_DEVICE_COUNT; REPORT_SLAVE_POS++){
                 
                    if(SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE < 15){
		               SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE = 15;
		             }
		         
		              if(SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP == 0){ 	//next_boundary
	                     SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP  = ((CURRENT_TIME_REPORT / SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE) + 1) * SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE;
                         ESP_LOGI("MQTT_LIVE_DATA_TASK REPORT", "FIRST INIT Slave[%d] LAST_TIME_FILE_STAMP: %s hh_mm_ss", REPORT_SLAVE_POS,  seconds_to_hms_STR(SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP,10));
                         } 
                         
                  LOG_CSV_REPORT_DATA_IN_SDCARD(REPORT_SLAVE_POS, SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE,CURRENT_TIME_REPORT, false);
		          
                  
                   
                   }//SD CARD FOR LOOP
	               
               }      
                                    	  
 
                                     
   	}///WHILE loop	
   	
   vTaskDelete(NULL);	
			          
   								          
}*/

void WEB_SOCKET_LIVE_TASK(){
	
	
 //  if(MQTT_REPORT_TASK_FLAG){
	   
	      err = LIVE_DATA_CONVERT_JSON();
	      
	      
	  if(MQTT_REPORT_TASK_FLAG && WEB_SOCKET_FLAG && ws_client_count > 0 && server  ){
		  //  printf("WEB_SOCKET_LIVE_TASK CLIENT COUNT %d \n",ws_client_count);
         if(err == ESP_OK && LIVE_DATA_CONTENT){
            WEBSOCKET_DATA_SEND(LIVE_DATA_CONTENT);
            vTaskDelay(100 / portTICK_PERIOD_MS); 
         }
           
     }
     
       
         
	     if(MQTT_REPORT_TASK_FLAG && MQTT_CONNECTED_FLAG){
			    if(err == ESP_OK && LIVE_DATA_CONTENT){
                sprintf( MQTT_TOPIC_KEY,"topic/live/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
                PUBLISH_MQTT_DATA( MQTT_TOPIC_KEY,LIVE_DATA_CONTENT,0);
                // printf("MQTT_CONNECTED_FLAG....... %s\n",LIVE_DATA_CONTENT);
               //  printf("MQTT_CONNECTED_FLAG..LIVE_DATA SEND ..... \n");
                 }
              }
    
  
  
   //  }else{ESP_LOGW("MQTT_LIVE_DATA_TASK" ," SEND MQTT TASK PAUSED \n");
	       //vTaskDelay(1000 / portTICK_PERIOD_MS); 
       //   }
          
          
            
		     if(REPORT_TRANSMISSION_STATUS_FLAG ){
				 
				 if(!SD_CARD_INITALIZE_SUCCESS_FLAG){
				//	if(REPORT_DEBUG) { 
            ESP_LOGW("MQTT_LIVE_DATA_TASK" ," SD_CARD_INITALIZE_SUCCESS_FLAG ERROR \n" ); 
        //  }
			      vTaskDelay(  300  / portTICK_PERIOD_MS);
             HANDLE_SD_CARD_ERROR();
             return;
		      }
		        
		      time(&CURRENT_TIME_REPORT);
		      
              for(uint8_t  REPORT_SLAVE_POS = 0; REPORT_SLAVE_POS < SLAVE_DEVICE_COUNT; REPORT_SLAVE_POS++){ 
				  
	              if(!SLAVE_DEVICE[REPORT_SLAVE_POS].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG && SLAVE_DEVICE[REPORT_SLAVE_POS].COMMUNICATION_ERROR_BLOCK == true && REPORT_TRANSMISSION_STATUS_FLAG && !SD_CARD_INITALIZE_SUCCESS_FLAG){
		              if(REPORT_DEBUG) {ESP_LOGW("MQTT_LIVE_DATA_TASK" ,"REPORT LOG BATCH_ID_FILE_WRITE_SET_FLAG 0R SD_CARD_INITALIZE_SUCCESS_FLAG ERROR \n" );}
		             return;
	                }
					   
                    if(SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE < 15){
		               SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE = 15;
		             }
		         
		            /*  if(SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP == 0){ 	//next_boundary
	                     SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP  = ((CURRENT_TIME_REPORT / SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE) + 1) * SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE;
                         ESP_LOGI("MQTT_LIVE_DATA_TASK REPORT", "FIRST INIT Slave[%d] LAST_TIME_FILE_STAMP: %s hh_mm_ss", REPORT_SLAVE_POS,  seconds_to_hms_STR(SLAVE_DEVICE[REPORT_SLAVE_POS].LAST_TIME_FILE_STAMP,10));
                         }*/ 
                         
                  LOG_CSV_REPORT_DATA_IN_SDCARD(REPORT_SLAVE_POS, SLAVE_DEVICE[REPORT_SLAVE_POS].STORAGE_LOG_SCAN_RATE,CURRENT_TIME_REPORT, false);

                    }//SD CARD FOR LOOP
	           }
                
         
            return;
	
}



 void SELECT_CONNECTION_TYPE(void *pvParameters){
	
	
	
 while (1){
	 
	    
	   //HEAP_STACK_MEMORY_PRINT("SELECT_CONNECTION_TYPE");
	   if(SETTING_TRANSMISSION_STATUS_FLAG && SLAVE_DEVICE_COUNT >= 1){
		   
		    //ESP_LOGW("SELECT_CONNECTION_TYPE", "SLAVE_DEVICE_COUNT : %d \n",SLAVE_DEVICE_COUNT);
		    
				    if(strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_RTU") == 0 || strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_ASCII") == 0 ){
						
						    for (uint8_t SLAVE_POS = 0; SLAVE_POS < SLAVE_DEVICE_COUNT; SLAVE_POS++){
								     
								
								      WEB_SOCKET_LIVE_TASK();
								      
								      if(DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT > 0){
										    SLAVE_DEVICE[SLAVE_POS].MIN_COMM_ERROR_CHECK = DEVICE_LOGGER.SLAVE_COMM_ERR_MAX_COUNT;
									  }else{SLAVE_DEVICE[SLAVE_POS].MIN_COMM_ERROR_CHECK = 15; }
									  
									  
								      if(!DEVICE_LOGGER.SLAVE_COMM_ERR_OFF_STATE){
										 SLAVE_DEVICE[SLAVE_POS].COMMUNICATION_ERROR_BLOCK = false ;
									  }
								     
								     if(SETTING_TRANSMISSION_STATUS_FLAG && SLAVE_DEVICE[SLAVE_POS].COMMUNICATION_ERROR_BLOCK == false && strlen(SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME) !=0 && strlen(SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE) !=0  && strlen(SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL)!=0  ){
									          
									           vTaskDelay(  100  / portTICK_PERIOD_MS); // imp for watchdog
									          if(SYSTEM_DEBUG){ printf("-----SEARCHING: [%d]%s : [%s:%s]  \n",SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME,SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE,SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL); }
								
								  	           GET_DEVICE_CHANNEL_ADDRESS( SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE ,SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL,"--",NULL,NULL,SLAVE_POS,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID );
								    
								     }else if(SETTING_TRANSMISSION_STATUS_FLAG && SLAVE_DEVICE[SLAVE_POS].COMMUNICATION_ERROR_BLOCK == true){
										 	 strncpy(SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE", sizeof(SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_STATE));
									 }
								     
				                      
                                vTaskDelay(  50  / portTICK_PERIOD_MS);       

				       
				       }
				       
						         
                     }else if(strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_ASCII") == 0){
                              
                              strcpy(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"MODBUS_RTU"); 
                  
                     }else if(strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"N/A") == 0 || strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"NOT CONFIGUARED") == 0|| strcmp(DEVICE_LOGGER.AUTOMATION_PROTOCOL,"") == 0){
						    
						      vTaskDelay(1000 / portTICK_PERIOD_MS); 
						      ESP_LOGW("SELECT_CONNECTION_TYPE", "EMPTY DEVICE DEVICE_LOGGER.AUTOMATION_PROTOCOL : %s",DEVICE_LOGGER.AUTOMATION_PROTOCOL);
                 
                    }else{
						
						 vTaskDelay(1000 / portTICK_PERIOD_MS); 
					     ESP_LOGE("SELECT_CONNECTION_TYPE", "AUTOMATION_PROTOCOL UNDEFINED \n");
					     
					     } 
      
           WEB_SOCKET_LIVE_TASK();
         
          }else{
			  
	        ESP_LOGW("SELECT_CONNECTION_TYPE", "READ TASK PAUSED OR SLAVE COUNT NOT INITALIZED \n");
			vTaskDelay(2000 / portTICK_PERIOD_MS); 
			WEB_SOCKET_LIVE_TASK();
			
		       }

     
           
            vTaskDelay(50 / portTICK_PERIOD_MS); 
             
      }///while
    
    vTaskDelete(NULL);
    
}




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
        
        

      FREE_HEAP_VAR =  esp_get_free_heap_size();
     if (FREE_HEAP_VAR < 30000){
        ESP_LOGE("WDT_DOG_TASK", "Heap critically low! less < 30000 ESP32 FREE heap : %llu bytes \n",FREE_HEAP_VAR);
       if(FREE_HEAP_VAR < 5000){
		 ESP_LOGE("WDT_DOG_TASK", "Heap critically low! < 5000 REBOOTING DEVICE : %llu bytes \n",FREE_HEAP_VAR);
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
              
 
   
       if( DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT == 5000){
		   
         ESP_LOGI("WDT_DOG_TASK","DCN_MAC:    %s  ",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
         ESP_LOGI("WDT_DOG_TASK","DCN_ENAME : %s || SR: DCN-%s",NVS_STORAGE.DEVICE_NAME_NVS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
         ESP_LOGW("WDT","FREE HEAP: %llu bytes || DATE_TIME : %s || DCN_UPTIME : %s ",FREE_HEAP_VAR,DATE_TIME_STR,   DEVICE_LOGGER.DCN_UPTIME_STR);
         ESP_LOGI("WDT_DOG_TASK", "DCN_MDNS HOSTNAME : %s.local  ",NVS_STORAGE.dcn_hostname_TOKEN);
         ESP_LOGI("WDT_DOG_TASK","SYSTEM DEFAULT_FOLDER : %s" , DEVICE_LOGGER.SLAVE_FOLDER_NAME);  

         if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ){GET_WIFI_RSSI_INFORMATION(); }
         if(MQTT_CONNECTED_FLAG){ ESP_LOGI("WDT_DOG_TASK", "MQTT_CONNECTED_FLAG SBC_IP : %s  ",SBC_IP); }
         
         }
         
   
     vTaskDelay(pdMS_TO_TICKS(500));
   
    }///WHILE 
}

 void READ_NVS_INIT_STRUCT(){
	  
	
       char *JSON_BODY_NVS_CONTENT = NULL;
      JSON_BODY_NVS_CONTENT = malloc(8000);
      if(JSON_BODY_NVS_CONTENT == NULL){
        ESP_LOGE("CONFIG", "7 KB heap allocation failed");
        return;
    }
    
          err = READ_BLOB_TO_NVS("SLAVE_CONF_NVS", "CONTENT_NVS", JSON_BODY_NVS_CONTENT, 0);
	     // err = READ_JSON_BODY_FROM_NVS("SLAVE_CONF_NVS", "LEN_NVS", "CONTENT_NVS", &JSON_BODY_NVS_CONTENT, NULL);        
          if (err == ESP_OK && JSON_BODY_NVS_CONTENT != NULL){
		      err = Parse_SLAVE_Configuration(JSON_BODY_NVS_CONTENT, NULL);  
		  if(err == ESP_OK && SLAVE_DEVICE_COUNT >= 1){
			  vTaskDelay(5 / portTICK_PERIOD_MS);
			  SOFT_ALARM_STR_NVS("ALARM_READ");
		  }
         
      }else{
		  
		    ESP_LOGE("NVS_STR_STRUCT", "Failed to read SLAVE_CONF_NVS JSON body from NVS");
		    
           }
           
         if(JSON_BODY_NVS_CONTENT){
		 free(JSON_BODY_NVS_CONTENT);
		 JSON_BODY_NVS_CONTENT = NULL;
	    }
 }




void main_event_handler(void *handler_arg,esp_event_base_t event_base,int32_t event_id,void *event_data){
	
   
   switch(event_id){
		
    case WIFI_STARTED:
    
        ESP_LOGI(EVENT_GROUP_TAG,"SYSTEM STARTED..........");
        ESP_LOGI(EVENT_GROUP_TAG,"Connecting to WiFi.........");
        WIFI_INIT();
      
        if(WIFI_MODE == WIFI_MODE_APSTA  || WIFI_MODE == WIFI_MODE_AP){
      
        start_mdns_service(); }
        break;
  
     case STA_WIFI_CONNECTED: 
     break;
     
     case STA_WIFI_DISCONNECTED: 
    
          MQTT_STOP_CLEAR();
              
		break;
		
    case IP_GET:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STATION IP_GET....... ");
        strncpy(NVS_STORAGE.DCN_IP_ADDRESS,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(NVS_STORAGE.DCN_IP_ADDRESS));
       
       
       if(strncmp(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR, sizeof(WIFI_CREDENTIAL.STA_IP_STR)) != 0){
			
		   ESP_LOGW(EVENT_GROUP_TAG, "LAST_STA_CONNECTED_IP  : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
		 
		   strncpy(WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP,WIFI_CREDENTIAL.STA_IP_STR ,sizeof(WIFI_CREDENTIAL.STA_IP_STR));
		
		
		   if(strlen(SBC_IP) > 12 ){
			memset(SBC_IP,0,sizeof(SBC_IP));
			ESP_LOGE(EVENT_GROUP_TAG, "RESENDING STA IP TO SBC ON CHANGE IP CHANGE : %s/%s",WIFI_CREDENTIAL.LAST_STA_CONNECTED_IP ,WIFI_CREDENTIAL.STA_IP_STR);
    	    esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
		   }
		   
		     
		 }
      
        MQTT_START_CLEAR();
          
        start_mdns_service();
        esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,FIND_SBC,NULL,0,portMAX_DELAY);
        break;
        
        
        
    case FIND_SBC:
        
        if(WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG){    
        query_mdns_service(SERVICE_TYPE,SERVICE_PROTOCOL);  
        }
        
        break;
        
    case SEND_ESP_DATA:
    
      if(strlen(MDNS_INFORMATION.IP_RESULT_IPV4) > 10 ){    
         strncpy(SBC_IP,MDNS_INFORMATION.IP_RESULT_IPV4,IP_ADDR_STR_MAX_LEN);
       
         SEND_DCN_INFO_SBC(SBC_IP , true); 
       }
         break;
        
    case CONNECT_MQTT:
    
     
        ESP_LOGI(EVENT_GROUP_TAG," INITIALING AND CONNECTING TO MQTT BROKER............r");
       // INITAILZE_MQTT(MQTT_MODE_SSL);
        INITAILZE_MQTT(MQTT_MODE_TCP);
        
        break;
         
     case SEND_MQTT_DATA:
    
        ESP_LOGI(EVENT_GROUP_TAG,"STAR SENDING MQTT DATA");
        MQTT_REPORT_TASK_FLAG = true;
        break;
        
      case AP_STA_WIFI_FALLBACK:
    
        ESP_LOGI(EVENT_GROUP_TAG," WIFI_AP_STA mode WIFI_FALLBACK");
        if(WIFI_MODE != WIFI_MODE_APSTA){
			 WIFI_MODE_APSTA_STA_ENABLE = true;
			 
		   STOP_START_HTTP_SERVER(&server, true, false);  // event cannot stop sttp server 
		    MQTT_STOP_CLEAR();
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



void app_main(void){
	
	      err = nvs_flash_init();
          if(err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND){
           nvs_flash_erase();
           nvs_flash_init();
       };
       
	
	 
	  INIT_DCN_SYSTEM();
	 	      
        //nvs_flash_erase();
        //print_nvs_info();
	 
	 // INIT_SAMPLE_MANAGER();
	 //   DEFAULT_SIREN_SYSTEM_CONFIGURATION();  // READ ONCE NOT EVEY TIME BEFORE NVS SIREN READ 

//  ESP_ERROR_CHECK(heap_trace_init_standalone(trace_record, NUM_RECORDS));
//  HEAP_STACK_MEMORY_PRINT("APP_MAIN_INIT_MEMORY_BEFORE_TASK");
//  HEAP_STACK_MEMORY_PRINT("APP_MAIN_INIT_MEMORY");

    
     
     if(i2c_master_init() == ESP_OK){
	  
      I2C_INIT_FLAG = true;
      ESP_LOGI("app_main", "I2C Initialized");
      vTaskDelay(100  / portTICK_PERIOD_MS);
      MCP79410_RTC_IC_INIT();
      vTaskDelay(100  / portTICK_PERIOD_MS);
      SYSTEM_TCA9555(); 
   }
     

     memset(&DEVICE_LOGGER,0,sizeof(DEVICE_LOGGER_STRUCT));
     strncpy(DEVICE_LOGGER.SLAVE_FOLDER_NAME,"DEFAULT_FOLDER", sizeof(DEVICE_LOGGER.SLAVE_FOLDER_NAME));             
     READ_NVS_INIT_STRUCT();/// DUE TO SLAVE_FOLDER_NAME 
     snprintf(DEVICE_LOGGER.DCN_FOLDER_NAME,sizeof(DEVICE_LOGGER.DCN_FOLDER_NAME), "%s",NVS_STORAGE.SERIAL_NUMBER_STRING);  /// COMPULSORY AFTER  READ_NVS_INIT_STRUCT(); 
      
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

 /*  slave_mutex = xSemaphoreCreateBinary();    
   if(slave_mutex == NULL){
    ESP_LOGE("app_main", "Failed to create modbus_mutex");
   }else{ xSemaphoreGive(slave_mutex);} 
  
  */
    live_data_mutex = xSemaphoreCreateMutex();
    if(live_data_mutex == NULL){
    ESP_LOGE("app_main", "Failed to create live_data_mutex ");
    }
 
 
  INIT_SPIFFS();  
  INIT_SD_CARD();

  if(SD_CARD_INITALIZE_SUCCESS_FLAG){
    // ESP_LAST_RESET_REASON();
    }
    
  INIT_UART_RS485();
  INIT_UART_NVS_DATA(); 

  FUNCT_CALL_DELAY = DEVICE_LOGGER.AUTOMATION_SCAN_RATE;
  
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

   
  if(xTaskCreatePinnedToCore(watchdog_task, "WATCH_DOG", 3 * 1024, NULL, tskIDLE_PRIORITY + 4, &WATCHDOG_TASK_HANDLE,1)!= pdPASS){
      ESP_LOGE("app_main", "Failed to create WATCH_DOG task");
    }     
  
  if(xTaskCreatePinnedToCore(SELECT_CONNECTION_TYPE, "SELECT_CONNECTION_TYPE",  6 * 1024, NULL, tskIDLE_PRIORITY + 3, &MODBUS_TASK_HANDLE,1) != pdPASS){
     ESP_LOGE("app_main", "Failed to create SELECT_CONNECTION_TYPE task");
   }

  //TaskHandle_t MQTT_TASK_HANDLE = NULL;
 //  if(xTaskCreatePinnedToCore( MQTT_LIVE_DATA_TASK, " MQTT_LIVE_DATA_TASK",   4 * 1024, NULL, tskIDLE_PRIORITY + 2, &MQTT_TASK_HANDLE,1) != pdPASS){ //0
   //  ESP_LOGE("app_main", "Failed to  CREATE MQTT task");
   //}  
           
}

//hemant 23:42 -12-07-2026