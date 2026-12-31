/*
 * ENERGY_METER.c
 *
 *  Created on: 24-Aug-2026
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


#include "esp_event.h"
#include "cJSON.h"

//#include "I2C_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"
//#include "CUSTUM_EVENT.h"
//#include <RTC_CONFIGURATION.h>
//#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include "MQTT.h"
//#include <CUSTUM_NVS_CONFIGURATION.h>
#include "SYSTEM_ALARM_CONFIGURATION.h"
//#include "SIREN_SYSTEM.h"
//#include "TCA9555_GPIO_EXT.h"
//#include "DCN_CONFIGURATION.h"
//#include <GPIO_CONFIGURATION.h>
#include <UART_CONFIGURATION.h>
//#include <AUTONICS_PID.h>
//#include <PID_PROCESS.h>

//#include "esp_timer.h"
//#include <time.h>
//#include <sys/time.h>


#include "SLAVE_SYSTEM_GLOBAL_VARIABLE.h"

uint32_t parse_trinity(uint8_t *buf, int idx)
{
	
	
	mem_val.val_char[0] = buf[idx + 3];
    mem_val.val_char[1] = buf[idx + 2];
    mem_val.val_char[2] = buf[idx + 1];
    mem_val.val_char[3] = buf[idx];

   // printf("parse_trinity  %x|%x|%x|%x ",buf[idx],buf[idx + 1],buf[idx + 2],buf[idx + 3]);
    //printf("parse_trinity [%d]--%lu  \n ",idx ,mem_val.val_long );
 

    return mem_val.val_long;
}

uint32_t extract_modbus_value(uint8_t *buffer, uint8_t index){
	
    union {
		
        uint32_t val_long;
        uint8_t val_char[4];
        
    } mem_val;
    
    mem_val.val_char[3] = buffer[index];
    mem_val.val_char[2] = buffer[index + 1];
    mem_val.val_char[1] = buffer[index + 2];
    mem_val.val_char[0] = buffer[index + 3];
    
    return mem_val.val_long;
}


/*

 TOTAL_ACTIVE_ENERGY_STR  = PARAMETER_1
 IMPORT_ACTIVE_ENERGY_STR = PARAMETER_2
 EXPORT_ACTIVE_ENERGY_STR = PARAMETER_3

 TOTAL_REACTIVE_ENERGY_STR  = PARAMETER_4
 IMPORT_REACTIVE_ENERGY_STR = PARAMETER_5
 EXPORT_REACTIVE_ENERGY_STR = PARAMETER_6

 TOTAL_APPARRENT_ENERGY_STR = PARAMETER_7

 ACTIVE_POWER_STR   = PARAMETER_8
 REACTIVE_POWER_STR  = PARAMETER_9
 APPARRENT_POWER_STR = PARAMETER_10

 DEMAND_ACTIVE_POWER_STR   = PARAMETER_11
 DEMAND_REACTIVE_POWER_STR  = PARAMETER_12
 DEMAND_APPARRENT_POWER_STR = PARAMETER_13


VOLTAGE_AVG_STR   = PARAMETER_14



VOLTAGE_P1_P2_STR = PARAMETER_15
VOLTAGE_P2_P3_STR = PARAMETER_16
VOLTAGE_P3_P1_STR = PARAMETER_17

CURRENT_AVG_STR   = PARAMETER_18

POWER_FACTOR_STR    = PARAMETER_19
POWER_FACTOR_PHASE_1_STR = PARAMETER_20
POWER_FACTOR_PHASE_2_STR = PARAMETER_21
POWER_FACTOR_PHASE_3_STR = PARAMETER_22

FREQUNCY_STR   = PARAMETER_23

VOLTAGE_P1_STR   = PARAMETER_24
VOLTAGE_P2_STR   = PARAMETER_25
VOLTAGE_P3_STR    = PARAMETER_26

CURRENT_P1_STR    = PARAMETER_27
CURRENT_P2_STR     = PARAMETER_28
CURRENT_P3_STR     = PARAMETER_29

VOLT_THD_P1_STR    = PARAMETER_30
VOLT_THD_P2_STR    = PARAMETER_31
VOLT_THD_P3_STR    = PARAMETER_32

CURRENT_THD_P1_STR   = PARAMETER_33
CURRENT_THD_P2_STR    = PARAMETER_34
CURRENT_THD_P3_STR   = PARAMETER_35

*/
 
 /*

TOTAL_ACTIVE_ENERGY_STR  = PARAMETER_1
IMPORT_ACTIVE_ENERGY_STR = PARAMETER_2
EXPORT_ACTIVE_ENERGY_STR = PARAMETER_3

TOTAL_REACTIVE_ENERGY_STR  = PARAMETER_4
IMPORT_REACTIVE_ENERGY_STR = PARAMETER_5
EXPORT_REACTIVE_ENERGY_STR = PARAMETER_6

TOTAL_APPARRENT_ENERGY_STR = PARAMETER_7

ACTIVE_POWER_STR   = PARAMETER_8
REACTIVE_POWER_STR  = PARAMETER_9
APPARRENT_POWER_STR = PARAMETER_10

DEMAND_ACTIVE_POWER_STR   = PARAMETER_11
DEMAND_REACTIVE_POWER_STR  = PARAMETER_12
DEMAND_APPARRENT_POWER_STR = PARAMETER_13


VOLTAGE_AVG_STR   = PARAMETER_14



VOLTAGE_P1_P2_STR = PARAMETER_15
VOLTAGE_P2_P3_STR = PARAMETER_16
VOLTAGE_P3_P1_STR = PARAMETER_17

CURRENT_AVG_STR   = PARAMETER_18

POWER_FACTOR_STR    = PARAMETER_19
POWER_FACTOR_PHASE_1_STR = PARAMETER_20
POWER_FACTOR_PHASE_2_STR = PARAMETER_21
POWER_FACTOR_PHASE_3_STR = PARAMETER_22

FREQUNCY_STR   = PARAMETER_23

VOLTAGE_P1_STR   = PARAMETER_24
VOLTAGE_P2_STR   = PARAMETER_25
VOLTAGE_P3_STR    = PARAMETER_26

CURRENT_P1_STR    = PARAMETER_27
CURRENT_P2_STR     = PARAMETER_28
CURRENT_P3_STR     = PARAMETER_29

VOLT_THD_P1_STR    = PARAMETER_30
VOLT_THD_P2_STR    = PARAMETER_31
VOLT_THD_P3_STR    = PARAMETER_32

CURRENT_THD_P1_STR   = PARAMETER_33
CURRENT_THD_P2_STR    = PARAMETER_34
CURRENT_THD_P3_STR   = PARAMETER_35

*/
  
  




void READ_UNITECH_UT_1403_TEMP_HUMIDITY_MODULE(uint8_t i){
	
	   // printf(" READ_UNITECH_UT_1403_TEMP_HUMIDITY_MODULE \n");
	    
	     SLAVE_DEVICE[i].DECIMAL_SCALING_POINT    =  1;
	     SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER=      10;
	     DECIMAL_POSITION(SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,i);

	    TEMP_UINT16 = 0X00;
	    TEMP_FLOAT = 0.0;
	  
	REGISTER_READ_MODBUS_RTU(1,2000,SLAVE_DEVICE[i].SLAVE_ID, 3, 0x0000, 20);
	
	if(RECIEVE_VALID_DATA_FLAG ==true){
		 SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = false;
        SLAVE_DEVICE[i].INITIAL_DEVICE_READ_FLAG = true;
        if(strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0 || strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "INITIALIZING") == 0 ){
		   BATCH_CONFIGURATION_NVS("BATCH_READ",i);  
		 }

       
	    TEMP_UINT16   = (POS_UART_RX_BUFF[3] << 8)  | POS_UART_RX_BUFF[4];
	    TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	    sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1[7] = '\0';
	    
	    TEMP_UINT16 =0X00;
		TEMP_UINT16 = (POS_UART_RX_BUFF[5] << 8) | POS_UART_RX_BUFF[6];    // HUMIDITY 
        TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	    sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2[7] = '\0';
	      
	    TEMP_UINT16 =0X00;
		TEMP_UINT16 = (POS_UART_RX_BUFF[7] << 8) | POS_UART_RX_BUFF[8];    // ADC_COUNT_TEMP 
        TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	    sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3[7] = '\0';  
	      
	      TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[9] << 8) | POS_UART_RX_BUFF[10];    // ADC_COUNT_HUMIDITY
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4[7] = '\0';  


          TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[11] << 8) | POS_UART_RX_BUFF[12];    // OFFSET_TEMPERATURE
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5[7] = '\0';	      
	      
	      
	      TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[13] << 8) | POS_UART_RX_BUFF[14];    // OFFSET_HUMIDITY
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6[7] = '\0';	      
	      
	       TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[13] << 8) | POS_UART_RX_BUFF[14];    // GAIN_TEMP
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7[7] = '\0';
	      
	      	       TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[13] << 8) | POS_UART_RX_BUFF[14];    // GAIN__HUMIDITY
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8[7] = '\0';
	      
	       TEMP_UINT16 =0X00;
		  TEMP_UINT16 = (POS_UART_RX_BUFF[13] << 8) | POS_UART_RX_BUFF[14];    // FAULT_TEMP_HUMIDITY
          TEMP_FLOAT=(float)TEMP_UINT16/ SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	      sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT); 
	      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9[7] = '\0';
	       
	
	        
	 }else{
		 if( SLAVE_DEVICE[i].COMMUNICATION_ERROR >= SLAVE_DEVICE[i].MIN_COMM_ERROR_CHECK){  
			  SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = true;
	     strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "OFF", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1) - 1);
	     strncpy( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2, "OFF", sizeof( SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2) - 1);
		 strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE) - 1) ; 
		 strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT) - 1);
	     strncpy(  SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR,"ALERT_DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR) - 1);
	    }
	  }

			
	       
	      
	
      SLIDE_PARAMETER_STRUCT TEMP_PARAMETERS[7] = {
	 
	//	{"DEFAULT", "--", "--", 1},
	    {"TEMPRATURE",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "", 1},
        {"HUMIDITY",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,  "", 1},
        
      //  {"ADC_C_TEMP",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3, "", 1},
      //  {"ADC_C_HUMI",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4,  "", 1},
        
        {"OFFSET_TEMPR",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5, "", 2},
        {"OFFSET_HUMI",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6,  "", 2},      
        {"GAIN_TEMP",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, "", 2},
        {"GAIN_HUMI",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,  "", 2},
        {"FAULT_TEMP_HUM",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,  "", 2},
     
    };
    
   
 SlideHeader_STRUCT headers[] = {
		 
       {1, "DEFAULT"},
       {2, "SENSOR_VALUE"},
     
    };
    
     SLAVE_DEVICE[i].SLIDE_COUNT = 2;
     SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT =  sizeof(TEMP_PARAMETERS) / sizeof(TEMP_PARAMETERS[0]);
     SLAVE_DEVICE[i].SLIDE_HEADER_COUNT = sizeof(headers) / sizeof(headers[0]);
     
     for (int H = 0; H < SLAVE_DEVICE[i].SLIDE_HEADER_COUNT; H++) {
         SLAVE_DEVICE[i].SlideHeader[H] = headers[H];
    }
    
    for (int P = 0; P <   SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT; P++) {
        SLAVE_DEVICE[i].SLIDE_PARAMETER[P] =  TEMP_PARAMETERS[P];
    }
    
	CHECK_SOFT_ALARM(i);     	 		 	
}



void READ_SELEC_ENERGY_METER_EM368_C_LIVE__DATA(uint8_t i){
	
	 //printf("SELEC_ENERGY_METER _EM368\n");

	TEMP_FLOAT = 0.0;
	 SLAVE_DEVICE[i].DECIMAL_SCALING_POINT = 2;
     SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER= 1;
	DECIMAL_POSITION(SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,i);
	    
	   
   REGISTER_READ_MODBUS_RTU(2,1000,SLAVE_DEVICE[i].SLAVE_ID, 4, 0x0000, 18);
	
   if(RECIEVE_VALID_DATA_FLAG ==true){
	   
	    // snprintf(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID),"DEFAULT_EM368_METER");
		// SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG  = true;
		SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = false;
	     SLAVE_DEVICE[i].INITIAL_DEVICE_READ_FLAG = true;
		if(strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0 || strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "INITIALIZING") == 0 ){
			 BATCH_CONFIGURATION_NVS("BATCH_READ",i);  
		 }	
		   RECIEVE_VALID_DATA_FLAG=false;
		   
	                  	 mem_val.val_char[3]=POS_UART_RX_BUFF[5];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[6];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[3];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[4];
	    	             
	    	       
	    	              
	    	 // SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_ACTIVE_ENERGY   = mem_val.val_float;
	    	 // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_ACTIVE_ENERGY ;
	          TEMP_FLOAT = mem_val.val_float;
	    	 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	         SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1[10] = '\0';
	        
	       
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[9];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[10];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[7];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[8];
	    	             
	    	 //SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_APPARRENT_ENERGY =mem_val.val_float;
	    	// TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_APPARRENT_ENERGY ;
	    	 TEMP_FLOAT = mem_val.val_float;
	          sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	          SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7[10] = '\0';
	                 
	                 
	
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[13];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[14];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[11];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[12];
	    	             
	    	             
	    	   // SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_REACTIVE_ENERGY = mem_val.val_float;
	    	   // TEMP_FLOAT =   SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_REACTIVE_ENERGY ;
	    	   TEMP_FLOAT = mem_val.val_float;
	            sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	            SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4[10] = '\0';
	     
	     
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[17];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[18];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[15];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[16];
	    	             
	    	             
	    	    //  SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_1 = mem_val.val_float;
	    	    //  TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_1 ;
	    	    TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20[10] = '\0';
	                          
	    	       
	    
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[21];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[22];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[19];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[20];
	    	             
	    	              
	    	    //  SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_2 = mem_val.val_float;
	    	    //  TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_2 ;
	    	    TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21[10] = '\0';
	              
	                          
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[25];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[26];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[23];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[24];
	    	             
	    	               
	    	    //  SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_3 = mem_val.val_float;
	    	     // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR_PHASE_3;
	    	   
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22[10] = '\0';
	              
	              
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[29];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[30];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[27];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[28];
	              
	             // SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR ;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19[10] = '\0';
	    	             
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[33];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[34];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[31];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[32];
	    	             
	    	
	    	     // SLAVE_DEVICE[i].ENERGY_METER_DATA.ACTIVE_POWER = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.ACTIVE_POWER;
	    	     
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8[10] = '\0';
	    	                     
	    	             
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[37];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[38];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[35];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[36];
	    	             
	    	     //  SLAVE_DEVICE[i].ENERGY_METER_DATA.REACTIVE_POWER = mem_val.val_float;
	    	      // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.REACTIVE_POWER ;
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9[10] = '\0';
	    	             
	                  
	 
	 	 //printf("TOTAL ACTIVE_ENERGY: %s \n ",   SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1);
	 	 //printf("TOTAL APPARRENT ENERGY: %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7); 
	     //printf("TOTAL REACTIVE ENERGY : %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4);
	     //printf("POWER_FACTOR_PHASE_1: %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20);
	     //printf("POWER_FACTOR_PHASE_2: %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21);
	     //printf("POWER_FACTOR_PHASE_3: %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22);
	 	 //printf("AVERAGE POWER_FACTOR: %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19);
	 	 //printf("TOTAL ACTIVE POWER: %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8);
	 	 //printf("REACTIVE POWER : %s \n ",     SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9);
	 	
	 	
	 	 }else{
		    if( SLAVE_DEVICE[i].COMMUNICATION_ERROR >= SLAVE_DEVICE[i].MIN_COMM_ERROR_CHECK){
				  SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = true;
	        #define STR_OFF(field) snprintf(field, sizeof(field), "OFF")
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20);
             #undef STR_OFF
              
		
		 strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE) - 1) ; 	
		 strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT) - 1);
	     strncpy(  SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR,"ALERT_DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR) - 1);
	    }
	  }  


	 	
/*	 	
MEASUREMENT
Total active Energy (kWh)
Total reactive Energy (kVArh)
Total apparent Energy (kVAh)
Total active power (kW)
Total reactive power (kVAr)
Power factor (Individual and Average*/



	   SLIDE_PARAMETER_STRUCT   TEMP_PARAMETERS[9] = {
			
        {"ACTIVE_ENG",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "kWh", 1},
        {"APPARRENT_ENG", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, "kVAh", 1},
        {"REACTIVE_ENG", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4, "kVAh", 1},
        
        {"PHASE_1",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20, " ", 2},
        {"PHASE_2",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21, " ", 2},
        {"PHASE_3",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22, " ", 2},
        {"AVERAGE",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19, " ", 2},
        
        {"ACTIVE_POW",     SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8, "kW", 3},
        {"REACTIVE_POW",   SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9, "kVAr", 3},
      
    };
    
    

    
    SlideHeader_STRUCT headers[3] = {
		
        {1, " TOTAL ENERGY"},
        {2, "POWER FACTOR"},
        {3, "TOTAL POWER"}
        
    };
    
    
     SLAVE_DEVICE[i].SLIDE_COUNT = 3;
     SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT =  sizeof(TEMP_PARAMETERS) / sizeof(TEMP_PARAMETERS[0]);
     SLAVE_DEVICE[i].SLIDE_HEADER_COUNT = sizeof(headers) / sizeof(headers[0]);
     
     for (uint8_t H = 0; H < SLAVE_DEVICE[i].SLIDE_HEADER_COUNT; H++){
         SLAVE_DEVICE[i].SlideHeader[H] = headers[H];
    }
    
    for (uint8_t P = 0; P <   SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT; P++){
        SLAVE_DEVICE[i].SLIDE_PARAMETER[P] =  TEMP_PARAMETERS[P];
    }
    
      CHECK_SOFT_ALARM(i);  	
}






void READ_SELEC_ENERGY_METER_EM2M_LIVE_DATA(uint8_t i){
	
/*BADC (Mixed Endian Format)
Correct pattern:

Register1: B A
Register2: D C
→ Final: B A D C*/
	
		  TEMP_FLOAT =0.0;
	     SLAVE_DEVICE[i].DECIMAL_SCALING_POINT    =  2;
	    //  SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER=10;
	DECIMAL_POSITION(SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,i);

  REGISTER_READ_MODBUS_RTU(1,1000,SLAVE_DEVICE[i].SLAVE_ID, 4, 0x0000, 34);
	
   if(RECIEVE_VALID_DATA_FLAG == true){
	   
         SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = false;
	     SLAVE_DEVICE[i].INITIAL_DEVICE_READ_FLAG = true;
	     
         if(strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0 || strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "INITIALIZING") == 0 ){
			 BATCH_CONFIGURATION_NVS("BATCH_READ",i);  
		 }	
		 
	    // snprintf(	SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID),"DEFAULT_EM2M_METER");
		// SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG  = true;
		
	                  	 mem_val.val_char[3]=POS_UART_RX_BUFF[5];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[6];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[3];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[4];
	    	             
	    	// SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_ACTIVE_ENERGY   =  mem_val.val_float;
	        // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_ACTIVE_ENERGY;
	        TEMP_FLOAT = mem_val.val_float;
	    	 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	         SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1[10] = '\0';
	        
	       
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[9];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[10];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[7];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[8];
	    	             
	    	 //SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_ACTIVE_ENERGY = mem_val.val_float;
	    	 //TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_ACTIVE_ENERGY ;
	    	 TEMP_FLOAT = mem_val.val_float;
	    	 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	         SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2[10] = '\0';
	       
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[13];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[14];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[11];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[12];
	    	             
	    	 // SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_ACTIVE_ENERGY =  mem_val.val_float;
	    	 // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_ACTIVE_ENERGY;
	    	 TEMP_FLOAT = mem_val.val_float;
	    	  sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	          SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3[10] = '\0';
	     
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[17];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[18];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[15];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[16];
	    	             
	    	             
	    	     
	    	         //SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_REACTIVE_ENERGY =  mem_val.val_float;
	    	         //TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_REACTIVE_ENERGY ;
	    	         TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4[10] = '\0';
	     
	  
	  
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[21];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[22];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[19];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[20];
	    	             
	    	        // SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_REACTIVE_ENERGY =  mem_val.val_float;
	    	        // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.IMPORT_REACTIVE_ENERGY ;
	    	         TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5[10] = '\0';
	                 
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[25];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[26];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[23];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[24];
	    	             
	    	             
	    	          //SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_REACTIVE_ENERGY =  mem_val.val_float;
	    	         // TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.EXPORT_REACTIVE_ENERGY ;
	    	          TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6[10] = '\0';
	    	             
	    	          
	                 
	                     mem_val.val_char[3]=POS_UART_RX_BUFF[29];
	    	             mem_val.val_char[2]=POS_UART_RX_BUFF[30];
	    	             mem_val.val_char[1]=POS_UART_RX_BUFF[27];
	    	             mem_val.val_char[0]=POS_UART_RX_BUFF[28];
	    	             
	    	             
	    	         //SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_APPARRENT_ENERGY =  mem_val.val_float;
	    	         //TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.TOTAL_APPARRENT_ENERGY ;
	    	         TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7[10] = '\0';     
	    	             
	    	             
	    	             
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[33];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[34];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[31];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[32];
	    	             
	    	             
	    	             
	    	             
	    	         //SLAVE_DEVICE[i].ENERGY_METER_DATA.ACTIVE_POWER =  mem_val.val_float;
	    	         //TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.ACTIVE_POWER ;
	    	         TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8[10] = '\0';
	                 
	              

	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[37];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[38];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[35];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[36];
	    	              
	    	              
	    	         //SLAVE_DEVICE[i].ENERGY_METER_DATA.REACTIVE_POWER =  mem_val.val_float;
	    	         //TEMP_FLOAT = SLAVE_DEVICE[i].ENERGY_METER_DATA.REACTIVE_POWER /  SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER;
	    	         TEMP_FLOAT = mem_val.val_float;
	                 sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	                 SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9[10] = '\0';
	                 
	                 
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[41];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[42];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[39];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[40];
	    	             
	                 
	    	     // SLAVE_DEVICE[i].ENERGY_METER_DATA.APPARRENT_POWER = mem_val.val_float;
	    	      //TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.APPARRENT_POWER;
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10[10] = '\0';
	    	                     
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[45];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[46];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[43];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[44];
	    	              
	    	     //  SLAVE_DEVICE[i].ENERGY_METER_DATA.VOLTAGE = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.VOLTAGE;
	    	      TEMP_FLOAT = mem_val.val_float;
	              snprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24,sizeof(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24),"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              snprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14,sizeof(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14),"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24[10] = '\0';
	    	     
	    	    
	    	              
	    	           
    
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[49];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[50];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[47];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[48];
	    	              
	    	     // SLAVE_DEVICE[i].ENERGY_METER_DATA.CURRENT = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.CURRENT;
	    	      TEMP_FLOAT = mem_val.val_float;
	              snprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27,sizeof(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18),"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              snprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18,sizeof(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18),"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27[10] = '\0';
	    	              
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[53];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[54];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[51];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[52];
	    	              
	    	      //SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR;
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19[10] = '\0';       
	    	              
	    	    
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[57];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[58];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[55];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[56];
	    	              
	    	    //  SLAVE_DEVICE[i].ENERGY_METER_DATA.FREQUNCY = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.FREQUNCY;
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23[10] = '\0';
	              
	                      mem_val.val_char[3]=POS_UART_RX_BUFF[61];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[62];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[59];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[60];
	    	                        
	    	     // SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_ACTIVE_POWER = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_ACTIVE_POWER;
	    	     TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11[10] = '\0';
	    	              
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[65];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[66];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[63];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[64];
	    	              
	    	                                
	    	     // SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_REACTIVE_POWER = mem_val.val_float;
	    	     // TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_REACTIVE_POWER;
	    	     TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12[10] = '\0';
	    	              
	    	              
	    	              mem_val.val_char[3]=POS_UART_RX_BUFF[69];
	    	              mem_val.val_char[2]=POS_UART_RX_BUFF[70];
	    	              mem_val.val_char[1]=POS_UART_RX_BUFF[67];
	    	              mem_val.val_char[0]=POS_UART_RX_BUFF[68];
	    	              
	    	                                
	    	      //SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_APPARRENT_POWER = mem_val.val_float;
	    	      //TEMP_FLOAT =SLAVE_DEVICE[i].ENERGY_METER_DATA.DEMAND_APPARRENT_POWER;
	    	      TEMP_FLOAT = mem_val.val_float;
	              sprintf(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13,"%.*f",SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,TEMP_FLOAT);
	              SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13[10] = '\0';
	    	                 
	    	       
	    	             
	 	 //printf("TOTAL  ACTIVE_ENERGY    %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1);
	 	 //printf("IMPORT ACTIVE_ENERGY    %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2); 
	 	 //printf("EXPORT ACTIVE_ENERGY    %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3);
	 	 //printf("TOTAL APPARRENT ENERGY: %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7); 
	     //printf("TOTAL REACTIVE ENERGY : %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4);
	 	 //printf("ACTIVE POWER:           %s \n ",  SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8);
	 	 //printf("REACTIVE POWER :        %s \n ",     SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9);
	     //printf("VOLTAGE :               %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24);
	 	 //printf("CURRENT                :%s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27); 
	 	 //printf("FREQUENCY              : %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23);
	 	 //printf("POWER FACTOR : %s \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19);
	  
	
	        
	 }else{


	   if( SLAVE_DEVICE[i].COMMUNICATION_ERROR >= SLAVE_DEVICE[i].MIN_COMM_ERROR_CHECK){
		   SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = true;
           #define STR_OFF(field) snprintf(field, sizeof(field), "OFF")
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8);
             #undef STR_OFF
	    

	
		 strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE) - 1) ;	
		 strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT) - 1);
	     strncpy(  SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR,"ALERT_DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR) - 1);
	     }
	  } 
	
	 	
     SLIDE_PARAMETER_STRUCT TEMP_PARAMETERS[17] = {

    {"ACTIVE_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "kWh", 1},
    {"AVG_VOLTAGE",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14, "V", 1},
    {"AVG_CURRENT",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18, "A", 1},
    {"POWER_FACTOR", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19, "", 1},  // Power factor is unitless
    {"FREQUENCY",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23, "Hz", 1},

   
    {"REACTIVE_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4, "kVARh", 2},
    {"APPARENT_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, "kVAh", 2},

    {"ACTIVE_IMPORT", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_2, "kWh", 3},
    {"REACTIVE_IMPORT", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_5, "kVARh", 3},

    {"ACTIVE_EXPORT", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_3, "kWh", 4},
    {"REACTIVE_EXPORT", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_6, "kVARh", 4},

    {"ACTIVE_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8, "kW", 5},
    {"REACTIVE_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9, "kVAR", 5},
    {"APPARENT_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10, "kVA", 5},

    {"ACTIVE_DEMAND", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11, "kW", 6},
    {"REACTIVE_DEMAND", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12, "kVAR", 6},
    {"APPARENT_DEMAND", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_13, "kVA", 6},
    
    };
    
    

       
    SlideHeader_STRUCT headers[6] = {
		
        {1, "DEFAULT"},        
        {2, "TOTAL ENERGY"},
        {3, "IMPORT ENERGY"},
        {4, "EXPORT ENERGY"},
        {5, "POWER"},
        {6, " MAX DEMAND"},
        
    }; 
    
     SLAVE_DEVICE[i].SLIDE_COUNT = 6;
     SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT =  sizeof(TEMP_PARAMETERS) / sizeof(TEMP_PARAMETERS[0]);
     SLAVE_DEVICE[i].SLIDE_HEADER_COUNT = sizeof(headers) / sizeof(headers[0]);
     
     for (int H = 0; H < SLAVE_DEVICE[i].SLIDE_HEADER_COUNT; H++){
         SLAVE_DEVICE[i].SlideHeader[H] = headers[H];             }
    
    for (int P = 0; P <   SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT; P++){
        SLAVE_DEVICE[i].SLIDE_PARAMETER[P] =  TEMP_PARAMETERS[P];    }
        
    
      printf("SELECT_METER : %s[%d] \n ",SLAVE_DEVICE[i].SLAVE_TYPE_STR,i);
      CHECK_SOFT_ALARM(i);    
 
}



void READ_ENERGY_METER_TRINITY_POWER_PRO_LIVE_DATA(uint8_t i){
	
	
	   /* 🔥 Read full block (34 registers) */
    REGISTER_READ_MODBUS_RTU(1, 1000, SLAVE_DEVICE[i].SLAVE_ID, 3, 0x00C7, 56);
    

    
    if (RECIEVE_VALID_DATA_FLAG == true){

     SLAVE_DEVICE[i].INITIAL_DEVICE_READ_FLAG = true;
     SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = false;
    //  SLAVE_DEVICE[i].BATCH_STATE.BATCH_ID_FILE_WRITE_SET_FLAG  = true;
   //	snprintf(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID,sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_ID),"DEFAULT_TRINITY_METER");
   
        if(strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE") == 0 || strcmp(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "INITIALIZING") == 0 ){
			 BATCH_CONFIGURATION_NVS("BATCH_READ",i);  
		 }	
  
    uint8_t *buf = POS_UART_RX_BUFF;
    SLAVE_DEVICE[i].DECIMAL_SCALING_POINT = 2;
    SLAVE_DEVICE[i].DECIMAL_POINT_INTEGER=100;
    DECIMAL_POSITION(SLAVE_DEVICE[i].DECIMAL_SCALING_POINT,i);
    

#define STR(field, val, prec)                                      \
do {                                                               \
    if ((field) != NULL) {                                         \
        float scale = powf(10.0f, (prec));                         \
        float __v = (float)(val) / scale;                          \
                                                                   \
        if (isnan(__v) || isinf(__v)) {                            \
            snprintf((field), sizeof(field), "ERR");                          \
        } else {                                                   \
            snprintf((field), sizeof(field), "%.*f", (prec), __v);            \
        }                                                          \
                                                                   \
        (field)[10] = '\0';                                        \
    }                                                              \
} while(0)




       /* ================= POWER ================= */
   

    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8,parse_trinity(buf, 3),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9,parse_trinity(buf, 7),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10, parse_trinity(buf, 11),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);

    /* ================= PF ================= */

    //SLAVE_DEVICE[i].ENERGY_METER_DATA.POWER_FACTOR = parse_trinity(buf, 15);
    
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19,parse_trinity(buf, 15),3);

   /* STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_20, parse_trinity(buf, 79),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_21, parse_trinity(buf, 83),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_22, parse_trinity(buf, 87),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);*/
    

     
     STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14,parse_trinity(buf, 19),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
     
 
   //  STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14, parse_trinity(buf, 23),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
     
     STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18, parse_trinity(buf, 27),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
     
     
      /* ================= ENERGY ================= */
  

    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, parse_trinity(buf, 31),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4, parse_trinity(buf, 35),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, parse_trinity(buf, 39),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);


     /* ================= FREQUENCY ================= */

   
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23,parse_trinity(buf, 43),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    
    /* ================= VOLTAGE ================= */
    /* L-L Voltage */
  
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_15, parse_trinity(buf, 47),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_16, parse_trinity(buf, 51),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_17, parse_trinity(buf, 55),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
   
   
    /* L-N Voltage */
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24, parse_trinity(buf, 59),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_25, parse_trinity(buf, 63),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_26, parse_trinity(buf, 67),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
   
    /* ================= CURRENT ================= */

    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27, parse_trinity(buf, 71),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_28, parse_trinity(buf, 75),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_29, parse_trinity(buf, 79),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
   
   
   STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11, parse_trinity(buf, 83),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
   STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12, parse_trinity(buf, 87),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
   
    /* ================= THD ================= */

  /*  STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_30, parse_trinity(buf, 91),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_31, parse_trinity(buf, 95),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_32, parse_trinity(buf, 99),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);

    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_33, parse_trinity(buf, 103),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_34, parse_trinity(buf, 107),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);
    STR(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_35, parse_trinity(buf, 111),SLAVE_DEVICE[i].DECIMAL_SCALING_POINT);*/

  #undef STR   
  
   //   printf("parse_trinity VOLTAGE_AVG_STR : %s  \n ",SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14);
  

 }else{
	      if( SLAVE_DEVICE[i].COMMUNICATION_ERROR >= SLAVE_DEVICE[i].MIN_COMM_ERROR_CHECK){
			  SLAVE_DEVICE[i].COMMUNICATION_ERROR_BLOCK = true;
		    #define STR_OFF(field) snprintf(field, sizeof(field), "OFF")
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23);
             STR_OFF(SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8);
             #undef STR_OFF

	     strncpy(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE, "CONFIG_DISABLE", sizeof(SLAVE_DEVICE[i].BATCH_STATE.SLAVE_BATCH_STATE) - 1) ; 
		 strncpy(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT,"DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.ALARM_CHECK_ALERT) - 1);
	     strncpy(  SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR,"ALERT_DISABLE", sizeof(SLAVE_DEVICE[i].SOFT_ALARM_SETTING.SOFT_ALARM_ALERT_STR) - 1);
	    }	
	  } 

	 	
     SLIDE_PARAMETER_STRUCT TEMP_PARAMETERS[26] = {
		 
    {"ACTIVE_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_1, "kWh", 1},
    {"AVG_VOLTAGE",       SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_14, "V", 1},
    {"AVG_CURRENT",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_18, "A", 1},  
    {"POWER_FACTOR", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_19, "", 1},  // Power factor is unitless
    {"FREQUENCY",    SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_23, "Hz", 1},    
  
    
    {"REACTIVE_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_4, "kVARh", 2},
    {"APPARENT_ENERGY", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_7, "kVAh", 2},
   
   
    {"ACTIVE_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_8, "kW", 2},
    {"REACTIVE_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_9, "kVAR", 2},
    {"APPARENT_POWER", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_10, "kVA", 2},

		
    {"VOLT_P1",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_24, "V", 3},
    {"VOLT_P2",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_25, "V", 3},
   {"VOLT_P3",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_26, "V", 3},
   
   {"VOLT P1-P2",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_15, "V", 3},
   {"VOLT P2-P3",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_16, "V", 3},
   
     //  {"VOLT P3-P1:",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_17, "V", 3},
  
    
    {"CURR_P1",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_27, "A", 4},
    {"CURR_P2",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_28, "A", 4},
    {"CURR_P3",      SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_29, "A", 4},
  
    

    {"ACTIVE_DEMAND", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_11, "kWh", 5},
    {"REACTIVE_DEMAND", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_12, "kVARh", 5},

   /* {"V_THD_P1", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_30, "P", 6},
    {"V_THD_P2", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_31, "P", 6},
    {"V_THD_P3", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_32, "P", 6},
    
    {"C_THD_P1", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_33, "P", 7},
    {"C_THD_P2", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_34, "P", 7},
    {"C_THD_P3", SLAVE_DEVICE[i].SENSORS_DATA_PARAM.PARAMETER_35, "P", 7},*/
    
    };
    

       
    SlideHeader_STRUCT headers[7] = {
		
		 {1, "DEFAULT"},
		 {2, "POWER"},
         {3, "VOLTAGE"},        
         {4, "CURRENT"},
         {5, "DEMAND ENERGY"},
         {6, "VOLT_HARMONIS"},  
         {7, "CURR_HARMONIS"}
    }; 
    
     SLAVE_DEVICE[i].SLIDE_COUNT = 7;
     SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT =  sizeof(TEMP_PARAMETERS) / sizeof(TEMP_PARAMETERS[0]);
     SLAVE_DEVICE[i].SLIDE_HEADER_COUNT = sizeof(headers) / sizeof(headers[0]);
     
     for (int H = 0; H < SLAVE_DEVICE[i].SLIDE_HEADER_COUNT; H++){
         SLAVE_DEVICE[i].SlideHeader[H] = headers[H];             }
    
    for (int P = 0; P <   SLAVE_DEVICE[i].SLIDE_PARAMETER_COUNT; P++){
        SLAVE_DEVICE[i].SLIDE_PARAMETER[P] =  TEMP_PARAMETERS[P];    }
        
        CHECK_SOFT_ALARM(i);    
 
}

  
