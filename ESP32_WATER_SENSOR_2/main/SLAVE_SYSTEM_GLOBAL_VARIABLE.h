/*
 * SLAVE_SYSTEM_GLOBAL_VARIABLE.h
 
 *  Created on: 29-Nov-2025
 *      Author: Acer
 */

#pragma once

#include <time.h>
#include <stdbool.h>
#include <stdint.h>
#include <esp_err.h>
// 🔹 all your typedefs go here (enum, structs, union, etc.)
// (I’m just showing the last one for brevity)

//// PASSWORD


 #define ONLY_SIREN_SYSTEM_RUN_FLAG false

#define EXTRACT_AND_SCALE(high, low,scale) (((high) << 8) | (low))




extern bool   START_PROFILE_TASK;
extern char *  RESPOND_STATUS_STATUS_CONTENT;
extern mem_val_struct mem_val;
extern bool          SETTING_TRANSMISSION_STATUS_FLAG ;
extern bool         MQTT_REPORT_TASK_FLAG ;
extern uint16_t LIVE_DATA_CONTENT_prev_alloc_size ;
extern char* LIVE_DATA_CONTENT ;
 extern size_t LIVE_TEMP_DATA_LEN ;
 extern char * LIVE_TEMP_DATA ;

 esp_err_t LIVE_DATA_CONVERT_JSON();
 

extern bool PROFILE_DEBUG;
extern bool SOFT_ALARM_DEBUG;
extern bool REPORT_DATA_SYNC;



extern time_t  display_time ;
extern time_t  elapsed_time ;
extern char    elapsed_time_hms [10];
extern char    duration_time_hms[10] ;

extern char  RESPOND_STATUS_CONTENT[50];

typedef enum {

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
       
} DEVICE_BATCH_STATE_ENUM_STRCT;

extern DEVICE_BATCH_STATE_ENUM_STRCT DEVICE_BATCH_STATE_ENUM;

typedef struct {
	
	char ALARM_CHECK_ALERT[10]; //ENABLE/DISABLE
	char ALARM_PARAMETER_NAME[32]; // ALARM_KEY
	
    char ALARM_MIN_ALERT[5];
    char ALARM_MAX_ALERT[5];  
    
    bool ALARM_HYS_THRESHOLD_CHECK;
    char ALARM_HYS_THRESHOLD_PARAMETER_NAME[32];
	char ALARM_THRESHOLD[5];
	
    char SOFT_ALARM_ALERT_STR[25]; //ALERT_LOW/ALERT_HIGH/ALERT_NORMAL/ALERT_DISABLE
    char SOFT_ALARM_THRESHOLD_STR[35];    // FULL SEND MESAGE 
    bool ALARM_OUTPUT_ACTIVE_HIGH;
    bool HOOTER_TURN_OFF_ACK_FEEDBAK;
    bool HOOTER_TURN_ON_SLAVE;
    
} SOFT_ALARM_SETTING_STRUCT;
 

// typedef union{
	
// 	struct{
		
// 	bool BIT_0:1;
// 	bool BIT_1:1;
// 	bool BIT_2:1;
// 	bool BIT_3:1;
// 	bool BIT_4:1;
// 	bool BIT_5:1;
// 	bool BIT_6:1;
// 	bool BIT_7:1;
// 	bool BIT_8:1;
// 	bool BIT_9:1;
// 	bool BIT_10:1;
// 	bool BIT_11:1;
// 	bool BIT_12:1;
// 	bool BIT_13:1;
// 	bool BIT_15:1;
// 	//bool BIT_16:1;
// 	unsigned remaning: 15;
// 	};
	
//   uint16_t BIT_16_MAPPING;
  
// }BIT_MAPPING_STRUCT;


// typedef union{
	

//    struct {
	  
// 	  bool C_UINT:1;
// 	  bool F_UINT:1;
// 	  bool MOD_UINT:1;
// 	  bool OUT_1:1;
// 	  bool OUT_2:1;
// 	  bool AT:1;
// 	  bool SV1:1;
// 	  bool SV2:1;
// 	  bool SV3:1;
// 	  bool AL1:1;
// 	  bool AL2:1;
// 	  bool MAN:1;
// 	  bool DI_1:1;
// 	  bool DI_2:1;
// 	  bool AL3 :1;
// 	  bool PRO :1;
// 	  unsigned remaning: 2;
//   };
 
//  uint16_t INDICATOR_DATA;
 
// } PID_INDICATOR_DATA;


typedef struct{
	
    char  NAME [32];
    char* VALUE;
    char  UNIT[10];
    uint8_t slide_no;
    
    
}SLIDE_PARAMETER_STRUCT;


typedef struct{
	
    int slide_no;
    char* header;
    
} SlideHeader_STRUCT;


typedef struct {
	
	float NEXT_SET_POINT;
	float TIME_ELAPSED;
	
}TIME_ELAPSED_SET_POINT_STRUCT;

typedef struct {
	
	float     CURRENT_SET_POINT;
	float     TARGET_SET_POINT;
	float     TARGET_DELAY_SEC;
    float     RAMP_RATE;
    uint16_t  U16_RAMP_RATE;
    uint16_t  U16_SET_POINT;
    
    //uint16_t  TIME_ELAPSED_SET_POINT_COUNT;
    TIME_ELAPSED_SET_POINT_STRUCT *TIME_ELAPSED_SET_POINT;
    
}PROFILE_STEP_STRUCT;



 typedef struct{
	
	
    char PARAMETER_1[11];
    char PARAMETER_2[11]; 
    char PARAMETER_3[11];
    char PARAMETER_4[11];
    char PARAMETER_5[11];
    char PARAMETER_6[11];
    char PARAMETER_7[11];
    char PARAMETER_8[11];
    char PARAMETER_9[11];
    char PARAMETER_10[11];
    char PARAMETER_11[11];
    char PARAMETER_12[11];
    char PARAMETER_13[11];
    char PARAMETER_14[11];
    char PARAMETER_15[11];
    char PARAMETER_16[11];
    char PARAMETER_17[11];
    char PARAMETER_18[11];
    char PARAMETER_19[11];
    char PARAMETER_20[11];
    char PARAMETER_21[11];
    char PARAMETER_22[11];
    char PARAMETER_23[11];
    char PARAMETER_24[11];
    char PARAMETER_25[11];
    char PARAMETER_26[11];
    char PARAMETER_27[11];
    char PARAMETER_28[11];
    char PARAMETER_29[11];
    char PARAMETER_30[11];
    char PARAMETER_31[11];
    char PARAMETER_32[11];
    char PARAMETER_33[11];
    char PARAMETER_34[11];
    char PARAMETER_35[11];
 
   
 
}SENSORS_DATA_STRUCT;


//  typedef struct {

// 	 char  TEMP_INPUT_TYPE_STR[30];
// 	 float TEMP_INPUT_TYPE_LOW_V;
//      float TEMP_INPUT_TYPE_HIGH_V;
     
// 	 uint16_t MANIPULATED_VALUE;  
// 	 char     MANIPULATED_VALUE_STR[6];   
//      uint16_t SUB_PROCESS_VALUE;
// 	 uint16_t REMO;
	
	
//      uint16_t PARAMETER_VALUE;
//      char     PARAMETER_VALUE_STR[9];
     
//      uint16_t DECIMAL_POINT_LOCATION;
     
//      uint16_t INDICATOR_UNIT;
//      char     INDICATOR_UNIT_STR[5];  
     
//      uint16_t SET_VALUE;
//      char     SET_VALUE_STR[9];
     
//        uint16_t SET_VALUE_LOW;
//        char     SET_VALUE_LOW_STR[10];
//       uint16_t  SET_VALUE_HIGH;
//        char     SET_VALUE_HIGH_STR[10];
     
//      uint16_t  ALARM_ON_TIME_DELAY;
//      char      ALARM_ON_TIME_DELAY_STR[7];
     
//       uint16_t ALARM_LOW_LIMIT;
//      char      ALARM_LOW_LIMIT_STR[6];
     
//      uint16_t  ALARM_HIGH_LIMIT;
//      char      ALARM_HIGH_LIMIT_STR[6];
     
     
     
//      uint16_t HEATING_SIDE_MV;
//      char     HEATING_SIDE_MV_STR[8];
     
//      uint16_t COOLING_SIDE_MV;
//      char     COOLING_SIDE_MV_STR[8];
     
//      uint16_t HEATER_CURRENT_VALUE_MONITORING;
//      char     HEATER_CURRENT_VALUE_MONITORING_STR[8];
     
     
//      uint16_t RUN_STOP_STATE;
//      bool     RUN_STOP_STATE_CONDITION;
//      uint8_t  AUTO_TUNING_RUN;

//       uint16_t INPUT_TYPE_VALUE;
     
//       PID_INDICATOR_DATA INDICATOR;
    
//       uint16_t PROFILE_TIME_UP;
//       uint16_t RAMP_TIME_UNIT;
//       uint16_t RAMP_UP;
//       uint16_t RAMP_DOWN;
//       char     RAMP_UP_STR[8];
//       char     RAMP_DOWN_STR[8];
      
      
//       char     RUNNING_STEP_TIME_ELAPSE_STR[25];
//       char     PROFILE_TIME_ELAPSE_STR[25];
//       char     PROFILE_STATUS_STR[35];
//       char     PROFILE_STEP_COUNT_STR[20];
//       char     PROFILE_CYCLE_COUNT_STR[32];
//       char     PROFILE_TARGET_SV_STR[15];
//       uint8_t PROFILE_CYCLE_COUNT;
//       uint8_t PROFILE_STEP_COUNT;
      
//       PROFILE_STEP_STRUCT *profile;
  
  
//       uint16_t  END_PROCESS_DELAY;
//       uint8_t   CURRENT_STEP;
//       uint8_t   PROFILE_TOT_STEP_COUNT;
//       uint64_t  TOTAL_STEP_DURATION;
//       uint16_t  TOTAL_TIME_ELAPSED_SET_POINT_COUNT;
//       bool     PROFILE_INIT_DEVICE;
//       bool      START_PROFILE;
//       bool      PROFILE_STOP ;
//       bool      PROFILE_COMPLETED;
//       bool      PROFILE_STATUS;
//       bool      END_PROCESS_DELAY_FLAG; 
      
//       bool      START_PROFILE_STAMP_READ_FLAG;
//       time_t    LAST_TIME_STAMP;
//       time_t    START_TIME_STAMP;
//       time_t    CURRENT_TIME_DIFFERENCE_NVS;
      
//       bool   LAST_TIME_ALARM_STOP_STAMP_FLAG;
      
//       bool     SV_POINT_RUNNING_STATUS;
//       bool     SV_POINT_START_STATUS;
//       bool     SV_POINT_COMPLETED_STATE;
//       uint16_t SV_POINT_TARGETED_SV;
//       uint16_t SV_POINT_DELAY_DURATION;
//       time_t   SV_POINT_LAST_TIME_STAMP;
//       bool     SV_POINT_TIME_STAMP_READ_FLAG;
     
//  }PID_DATA_STRUCT; 
 
 
/* typedef struct {
	
	//float VOLTAGE;
	char  VOLTAGE_AVG_STR[11];
	char  VOLTAGE_P1_STR[11];
	char  VOLTAGE_P2_STR[11];
	char  VOLTAGE_P3_STR[11];
	
    char VOLT_THD_P1_STR[11];
	char VOLT_THD_P2_STR[11];
	char VOLT_THD_P3_STR[11];

    char  VOLTAGE_P1_P2_STR[11];
	char  VOLTAGE_P2_P3_STR[11];
	char  VOLTAGE_P3_P1_STR[11];
	
	//float CURRENT;
	char  CURRENT_AVG_STR[11];
    char  CURRENT_P1_STR[11];
    char  CURRENT_P2_STR[11];
    char  CURRENT_P3_STR[11];
    
    char  CURRENT_THD_P1_STR[11];
    char  CURRENT_THD_P2_STR[11];
    char  CURRENT_THD_P3_STR[11];
    //17
	//float POWER_FACTOR;
	char  POWER_FACTOR_STR[11];
	
	//float POWER_FACTOR_PHASE_1;
	char  POWER_FACTOR_PHASE_1_STR[11];
	
	//float POWER_FACTOR_PHASE_2;
	char  POWER_FACTOR_PHASE_2_STR[11];
	
	//float POWER_FACTOR_PHASE_3;
	char  POWER_FACTOR_PHASE_3_STR[11];
	
	//float FREQUNCY;
	char  FREQUNCY_STR[11];
	
	
	//float ACTIVE_POWER;
	char  ACTIVE_POWER_STR[11];
	
	//float REACTIVE_POWER;
	char  REACTIVE_POWER_STR[11];
	
	//float APPARRENT_POWER;
	char  APPARRENT_POWER_STR[11];
	

	//float DEMAND_ACTIVE_POWER;
	char  DEMAND_ACTIVE_POWER_STR[11];
	
	//float DEMAND_REACTIVE_POWER;
	char  DEMAND_REACTIVE_POWER_STR[11];
	
	//float DEMAND_APPARRENT_POWER;
	char  DEMAND_APPARRENT_POWER_STR[11];
	
	
   // float  TOTAL_ACTIVE_ENERGY;
	char   TOTAL_ACTIVE_ENERGY_STR[11];
	
	//float  IMPORT_ACTIVE_ENERGY;
	char   IMPORT_ACTIVE_ENERGY_STR[11];
	
	//float EXPORT_ACTIVE_ENERGY;
	char  EXPORT_ACTIVE_ENERGY_STR[11];
	
	
	//float TOTAL_REACTIVE_ENERGY;
	char  TOTAL_REACTIVE_ENERGY_STR[11];
	
	//float  IMPORT_REACTIVE_ENERGY;
	char   IMPORT_REACTIVE_ENERGY_STR[11];
	
	//float EXPORT_REACTIVE_ENERGY;
	char  EXPORT_REACTIVE_ENERGY_STR[11];
	
	
	//float  TOTAL_APPARRENT_ENERGY;	
	char   TOTAL_APPARRENT_ENERGY_STR[11];

}ENERGY_METER_DATA_STRCT;*/


typedef struct{
	 
     char CHANNEL_NAME[25];
     uint8_t CHANNEL_ADDRESS_TYPE;
     char CHANNEL_ADDRESS[10];  
     uint8_t CHANNEL_REGISTER_TYPE;
     uint8_t CHANNEL_REGISTER_FUNCTION;
     uint8_t CHANNEL_SCALING_DECIMAL;
     char CHANNEL_UNIT[15];
     uint32_t CHANNEL_VALUE;
     char CHANNEL_VALUE_STR[15];
    
  }OTHER_CHANNEL_STRUCT;


 typedef struct{
		
    char PARAMETER_1[11];
    char PARAMETER_2[11]; 
    char PARAMETER_3[11];
    char PARAMETER_4[11];
    char PARAMETER_5[11];
    char PARAMETER_6[11];
   
}BATCH_DATA_STRUCT;

typedef struct{

     char      SLAVE_BATCH_STATE[15];
     //char      SLAVE_BATCH_STATUS[20];
     char      SLAVE_BATCH_ID[20];
     uint16_t  STORAGE_LOG_SCAN_RATE;
     uint8_t   BATCH_CURRENT_STEP;
     bool      BATCH_IS_RUNNING_FLAG;
     time_t    START_BATCH_TIME;
     time_t    END_BATCH_TIME;
     time_t    LAST_BATCH_TIME;
     char      PRODUCT_NAME[15];
     char      PRODUCT_CODE[15];
     bool      BATCH_ID_FILE_WRITE_SET_FLAG;
     char      BATCH_ACTION[15];
     bool      BATCH_SETTING_WRITE_DONE_FLAG;
     BATCH_DATA_STRUCT BATCH_STATE_PARAMETER;

}BATCH_STATE_STRUCT;

typedef struct{
	
     char      SLAVE_NAME[32];
     char      SLAVE_TYPE_STR[24];
     char      COMPANY_MAKE[24];
     char      MAKE_MODEL[24];
     char      PROTOCOL[15];
     uint8_t   SLAVE_ID;
     
     /// REPORT
     time_t    LAST_TIME_FILE_STAMP;
     uint8_t   SLAVE_REPORT_HEADER_COUNT;
     uint16_t  STORAGE_COUNT;
     uint16_t  STORAGE_LOG_SCAN_RATE;
     
        
     uint16_t DECIMAL_POINT_INTEGER;
     uint8_t  DECIMAL_SCALING_POINT;
    
     bool RUN_STOP_STATE;
     bool RUN_STOP_STATE_CONDITION;
    
     BATCH_STATE_STRUCT BATCH_STATE;
     
     char ALARM_OUTPUT_PIN_STR[5];
     SOFT_ALARM_SETTING_STRUCT  SOFT_ALARM_SETTING;
 
 
   bool        SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FLAG;
   uint8_t     SETTING_PARAMETER_READ_COUNT;
   
   /// COMMUNICATION
     uint8_t   MIN_COMM_ERROR_CHECK;
     uint32_t  COMMUNICATION_ERROR;
     uint32_t  TOTAL_COMMUNICATION;
     bool      COMMUNICATION_ERROR_BLOCK; 
   
     bool      INITIAL_DEVICE_READ_FLAG;
     bool      MODEL_READ_SETTING_DONE_FLAG;
         
      uint8_t SLIDE_COUNT;
      uint8_t SLIDE_PARAMETER_COUNT; 
      uint8_t SLIDE_HEADER_COUNT;
      
      SlideHeader_STRUCT     SlideHeader[10];
      SLIDE_PARAMETER_STRUCT SLIDE_PARAMETER[30];
      
      uint8_t  CHANNEL_COUNT; 
      OTHER_CHANNEL_STRUCT *OTHER_CHANNEL;
      
      //PID_DATA_STRUCT PID_DATA;
     // ENERGY_METER_DATA_STRCT  ENERGY_METER_DATA;
      SENSORS_DATA_STRUCT      SENSORS_DATA_PARAM;
    
} SLAVE_DEVICE_STRUCT;


extern SLAVE_DEVICE_STRUCT *SLAVE_DEVICE;
//extern BIT_MAPPING_STRUCT BIT_MAPPING;
extern uint8_t SLAVE_DEVICE_COUNT;
extern uint32_t SLAVE_DEVICE_SCAN_COUNT;

typedef struct {
	
int8_t	SCALING_DECIMAL_POINT; // FOIR SETTING PAGE 
//int16_t SETTING_PARAMETER[125];
 int16_t *SETTING_PARAMETER;   // pointer instead of fixed array
 uint8_t SETTING_PARAMETER_COUNT;
}SETTING_PARAMETER_READ_STRUCT;

extern SETTING_PARAMETER_READ_STRUCT *SETTING_PARAMETER_READ;


 
void      GET_DEVICE_CHANNEL_ADDRESS(const char* COMPANY_MAKE, const char* MAKE_MODEL ,const char* PARAMETER_1,const char* PARAMETER_2,const char* PARAMETER_3, uint8_t SLAVE_POS,uint8_t SLAVE_ID);
esp_err_t BATCH_CONFIGURATION_NVS(const char* BATCH_NVS_STATE , uint8_t SLAVE_COUNT );
esp_err_t SETTING_PARAMETER_READ_MEMORY_INITIALIZED_FUNC( uint8_t SLAVE_POS);
esp_err_t SETTING_PARAMETER_READ_MEMORY_CLEAR_FUNC( uint8_t SLAVE_POS);
void      DECIMAL_POSITION(uint16_t DECIMAL_POINT_LOCATION ,uint8_t SLAVE_NO_COUNT);
esp_err_t BATCH_CONFIGURATION_MQTT_handler(  char *content ,uint16_t content_len);
void LOG_CSV_REPORT_DATA_IN_SDCARD(uint8_t i,time_t WRITE_THRESHOLD ,time_t CURRENT_TIME_REPORT , bool force_write);  // TEMP D CARD 




