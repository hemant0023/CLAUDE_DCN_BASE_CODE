/*
 * MODBUS_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_MODBUS_CONFIGURATION_C_
#define MAIN_MODBUS_CONFIGURATION_C_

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
#include "freertos/semphr.h"


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"
#include "driver/gpio.h"
#include "driver/uart.h"

#include <UART_CONFIGURATION.h>
#include "GLOBAL_VARIABLE.h"
#include "SLAVE_SYSTEM_GLOBAL_VARIABLE.h"
#include "DCN_CONFIGURATION.h"
#include "MODBUS_CONFIGURATION.h"
//#include "CUSTUM_EVENT.h"
//#include <CUSTUM_NVS_CONFIGURATION.h>

#include "RTC_CONFIGURATION.h"
#include "esp_timer.h"
#include <time.h>

SemaphoreHandle_t modbus_mutex = NULL;
bool START_MODBUS_MUTEX = false;
char          MODBUS_ERROR_CHECK_STR[64]= {0}; 
char          PID_ERROR_CHECK_STR[64] = {0};
int      TX_BYTES   =0X00;
int      RX_BYTES  = 0X00;
uint8_t   REGISTER_FUNCTION        =  0x00;
uint8_t   REGISTER_QUANTITY        =  0X00;
uint8_t   CHANNEL_ADDRESS_MSB      =  0X00;
uint8_t   CHANNEL_ADDRESS_LSB      =  0X00;
uint16_t  WRITE_ADDRESS_REGISTER   =  0X0000;
uint16_t  CHANNEL_STARTING_ADDRESS =  0X0000;

uint8_t STARTING_ADDRESS_MSB =0X00;
uint8_t STARTING_ADDRESS_LSB =0X00;
uint8_t REGISTER_QUANTITY_MSB =0X00;
uint8_t REGISTER_QUANTITY_LSB =0X00; 

uint16_t EXPECTED_DATA_LENGTH =0X00;
uint8_t  SET_REGISTER_SIZE  = 8;
uint16_t   DATA_LENGTH= 0;

bool     RECIEVE_VALID_DATA_FLAG    = false;
bool     COMMUNICATION_EXECUTE_FLAG = false;
bool     RESPONSE_SUCCESS_FLAG      = false;
uint16_t FUNCT_CALL_DELAY = 400;


#define MODBUS_EXCEPTION_ILLEGAL_FUNCTION   0x01
#define MODBUS_EXCEPTION_ILLEGAL_DATA_ADDR  0x02
#define MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE 0x03
#define MODBUS_EXCEPTION_SLAVE_FAILURE      0x04
#define MODBUS_EXCEPTION_ACKNOWLEDGE        0x05
#define MODBUS_EXCEPTION_SLAVE_BUSY         0x06
#define MODBUS_EXCEPTION_MEMORY_PARITY_ERR  0x08

#define READ_COILS                0x01
#define READ_DISCRETE_INPUTS      0x02
#define READ_HOLDING_REGISTERS    0x03
#define READ_INPUT_REGISTERS      0x04
#define WRITE_SINGLE_COIL         0x05
#define WRITE_SINGLE_REGISTER     0x06
#define WRITE_MULTIPLE_COILS      0x0F
#define WRITE_MULTIPLE_REGISTERS  0x10


#define PID_ERROR_SENSOR_FAILURE             0x01
#define PID_ERROR_SENSOR_OUT_OF_RANGE        0x02
#define PID_ERROR_INVALID_CONTROL_VALUE      0x03
#define PID_ERROR_CALCULATION_FAILURE        0x04
#define PID_ERROR_INTEGRAL_WINDUP            0x05
#define PID_ERROR_TUNING_PARAMETERS_INVALID  0x06
#define PID_ERROR_OUTPUT_LIMIT_REACHED       0x07
#define PID_ERROR_SYSTEM_STABILITY           0x08
#define PID_ERROR_SENSOR_NO_UPDATE           0x09
#define PID_ERROR_COMMUNICATION_FAILURE      0x0A


uint16_t crc =0X00; 
uint8_t  crc_low =0X00; 
uint8_t  crc_high =0X00; 

uint16_t crc16_modbus(const uint8_t *data, uint16_t length) {

#define CRC_POLY 0xA001  // Polynomial used for CRC-16 (Modbus)
#define CRC_INITIAL 0xFFFF  // Initial value
uint16_t crc = CRC_INITIAL;

    for (uint16_t i = 0; i < length; i++) {
        crc ^= data[i];  // XOR byte into least significant byte of crc

        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ CRC_POLY;
            } else {
                crc >>= 1;  // If LSB is not set, just shift right
            }
        }
    }

    return crc;
}


uint8_t MODBUS_FUNCTION_CODE(uint8_t input) {
	
    switch (input) {
        case 1:
            return READ_COILS;                 // 0x01
        case 2:
            return READ_DISCRETE_INPUTS;       // 0x02
        case 3:
            return READ_HOLDING_REGISTERS;     // 0x03
        case 4:
            return READ_INPUT_REGISTERS;       // 0x04
        case 5:
            return WRITE_SINGLE_COIL;          // 0x05
        case 6:
            return WRITE_SINGLE_REGISTER;      // 0x06
        case 15:
            return WRITE_MULTIPLE_COILS;       // 0x0F
        case 16:
            return WRITE_MULTIPLE_REGISTERS;   // 0x10
        default:
            return 0x00; // Invalid or unsupported input
    }
}

modbus_address_result_t modbus_address_handler(uint32_t address){
	
    modbus_address_result_t result = {0, 0, false};

    if (address >= 1 && address <= 9999) {
        // Coils (0xxxx)
        result.FUNCTION_CODE = READ_COILS;
        result.offset = (uint16_t)(address - 1);
        result.valid = true;

    } else if (address >= 10001 && address <= 19999) {
        // Discrete Inputs (1xxxx)
        result.FUNCTION_CODE = READ_DISCRETE_INPUTS;
        result.offset = (uint16_t)(address - 10001);
        result.valid = true;

    } else if ((address >= 30001 && address <= 39999) || (address >= 300001 && address <= 309999)) {
        // Input Registers
        result.FUNCTION_CODE = READ_INPUT_REGISTERS;

        if (address < 100000) { // normal
            result.offset = (uint16_t)(address - 30001);
        } else { // extended
            result.offset = (uint16_t)(address - 300001);
        }

        result.valid = true;

    } else if ((address >= 40001 && address <= 49999) || (address >= 400001 && address <= 409999)) {
        // Holding Registers
        result.FUNCTION_CODE = READ_HOLDING_REGISTERS;

        if (address < 100000) {
            result.offset = (uint16_t)(address - 40001);
           // result.offset = (uint16_t)(address - 40000);
        } else {
            result.offset = (uint16_t)(address - 400001);
        }

        result.valid = true;

    } else {
        result.valid = false;
    }

    return result;
}


void MODBUS_ERROR_CHECK(uint8_t *response, size_t RX_BYTES, size_t EXPECTED_DATA_LENGTH){
  
    uint8_t  function_code = response[1];
    uint8_t exception_code = response[2];

    if (function_code & 0x80){
		
		    strcpy(PID_ERROR_CHECK_STR, "------");
        switch (exception_code){
            // Handle MODBUS exceptions
            case MODBUS_EXCEPTION_ILLEGAL_FUNCTION:
                strcpy(MODBUS_ERROR_CHECK_STR, "ILLEGAL FUNCTION");
                break;
            case MODBUS_EXCEPTION_ILLEGAL_DATA_ADDR:
                strcpy(MODBUS_ERROR_CHECK_STR, "ILLEGAL DATA ADDRESS");
                break;
            case MODBUS_EXCEPTION_ILLEGAL_DATA_VALUE:
                strcpy(MODBUS_ERROR_CHECK_STR, "ILLEGAL DATA VALUE");
                break;
            case MODBUS_EXCEPTION_SLAVE_FAILURE:
                strcpy(MODBUS_ERROR_CHECK_STR, "SLAVE DEVICE FAILURE");
                break;
            case MODBUS_EXCEPTION_ACKNOWLEDGE:
                strcpy(MODBUS_ERROR_CHECK_STR, "ACKNOWLEDGE");
                break;
            case MODBUS_EXCEPTION_SLAVE_BUSY:
                strcpy(MODBUS_ERROR_CHECK_STR, "SLAVE DEVICE BUSY");
                break;
            case MODBUS_EXCEPTION_MEMORY_PARITY_ERR:
                strcpy(MODBUS_ERROR_CHECK_STR, "MEMORY PARITY ERROR");
                break;
            default:
                strcpy(MODBUS_ERROR_CHECK_STR, "UNKNOWN EXCEPTION CODE");
        }

       
        if (function_code & 0x80) {
			
			     strcpy(PID_ERROR_CHECK_STR, "------");
			     
            switch (exception_code) {
				  
                case PID_ERROR_SENSOR_FAILURE:
                    strcpy(PID_ERROR_CHECK_STR, "PID SENSOR FAILURE");
                    break;
                case PID_ERROR_SENSOR_OUT_OF_RANGE:
                    strcpy(PID_ERROR_CHECK_STR, "PID SENSOR OUT OF RANGE");
                    break;
                case PID_ERROR_INVALID_CONTROL_VALUE:
                    strcpy(PID_ERROR_CHECK_STR, "PID INVALID CONTROL VALUE");
                    break;
                case PID_ERROR_CALCULATION_FAILURE:
                    strcpy(PID_ERROR_CHECK_STR, "PID CALCULATION FAILURE ");
                    break;
                case PID_ERROR_INTEGRAL_WINDUP:
                    strcpy(PID_ERROR_CHECK_STR, "PID INTEGRAL WINDUP");
                    break;
                case PID_ERROR_TUNING_PARAMETERS_INVALID:
                    strcpy(PID_ERROR_CHECK_STR, "PID TUNING PARAMETERS INVALID");
                    break;
                case PID_ERROR_OUTPUT_LIMIT_REACHED:
                    strcpy(PID_ERROR_CHECK_STR, "PID OUTPUT LIMIT REACHED");
                    break;
                case PID_ERROR_SYSTEM_STABILITY:
                    strcpy(PID_ERROR_CHECK_STR, "PID SYSTEM INSTABILITY");
                    break;
                case PID_ERROR_SENSOR_NO_UPDATE:
                    strcpy(PID_ERROR_CHECK_STR, "PID SENSOR NO UPDATE");
                    break;
                case PID_ERROR_COMMUNICATION_FAILURE:
                    strcpy(PID_ERROR_CHECK_STR, "PID COMMUNICATION FAILURE");
                    break;
                default:
                    strcpy(PID_ERROR_CHECK_STR, "UNKNOWN PID ERROR");
                    break;
            }
        }
    
    } else {
        
        strcpy(MODBUS_ERROR_CHECK_STR, "UNKNOWN COMMUNICATION ERROR");
    }


}

bool REGISTER_READ_MODBUS_RTU(uint8_t READ_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME,uint8_t DEVICE_ID, uint8_t REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t REGISTER_QUANTITY ) {

 bool GOT_MUTEX = false;
 if(START_MODBUS_MUTEX){
	  if(xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME)) != pdTRUE){
  //  if(xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME * READ_UART_MAX_RETRIES)) != pdTRUE){
        ESP_LOGW("REGISTER_READ_MODBUS_RTU", " ERROR COULD NOT GET MODBUS MUTEX SKIPPED READING");
        return false;
    }else{
        GOT_MUTEX = true;  // Remember you have the mutex now
    }
}

  EXPECTED_DATA_LENGTH =0;
  STARTING_ADDRESS_MSB =0;
  STARTING_ADDRESS_LSB =0;
  REGISTER_QUANTITY_MSB =0;
  STARTING_ADDRESS_LSB =0;
  

    STARTING_ADDRESS_MSB = (STARTING_ADDRESS >> 8) & 0xFF;
    STARTING_ADDRESS_LSB = STARTING_ADDRESS & 0xFF;
    
    REGISTER_QUANTITY_MSB = (REGISTER_QUANTITY >> 8) & 0xFF;
    REGISTER_QUANTITY_LSB = REGISTER_QUANTITY & 0xFF;

    uint8_t REGISTER_ADDRESS[6] = {DEVICE_ID, REGISTER_FUNCTION, STARTING_ADDRESS_MSB, STARTING_ADDRESS_LSB, REGISTER_QUANTITY_MSB, REGISTER_QUANTITY_LSB};
  
     crc = crc16_modbus(REGISTER_ADDRESS, sizeof(REGISTER_ADDRESS));
     crc_low = crc & 0xFF;
     crc_high = (crc >> 8) & 0xFF;

    uint8_t REGISTER_ADDRESS_CRC[8] = {DEVICE_ID, REGISTER_FUNCTION, STARTING_ADDRESS_MSB, STARTING_ADDRESS_LSB, REGISTER_QUANTITY_MSB, REGISTER_QUANTITY_LSB, crc_low, crc_high};

    
  uint16_t EXPECTED_DATA_LENGTH = 5 + 2 * REGISTER_QUANTITY;
  
   uint8_t SLAVE_INDEX = 0;
   for(uint8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
        if (REGISTER_ADDRESS_CRC[0] == SLAVE_DEVICE[i].SLAVE_ID){
            SLAVE_INDEX = i;
            break;
        }
    }
    
   

     
   for (uint8_t RETRY_COUNT = 0; RETRY_COUNT < READ_UART_MAX_RETRIES; RETRY_COUNT++){
    
     memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     uart_flush(RS485_UART_NUM);
     vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS);
     SLAVE_DEVICE[SLAVE_INDEX].TOTAL_COMMUNICATION++;
    
      RECIEVE_VALID_DATA_FLAG = false;
     COMMUNICATION_EXECUTE_FLAG = false;
     if(COMMUNICATION_EXECUTE_FLAG != true){  if(FUNCT_CALL_DELAY > 0)  {vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS); } }

       TX_BYTES =0;
       RX_BYTES = 0;
      TX_BYTES =  UART_SEND_DATA(RS485_UART_NUM,REGISTER_ADDRESS_CRC,SET_REGISTER_SIZE);
      if(TX_BYTES != SET_REGISTER_SIZE){
      if(TX_BYTES == -1 ){
		     SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;   
		     ESP_LOGE("MODBUS READ FUNC"," TX_BYTES TRANSMISSION  ERROR (Retry %d/%d)", RETRY_COUNT + 1, READ_UART_MAX_RETRIES);
             if(READ_UART_MAX_RETRIES > 1 || RETRY_COUNT < 2 ){continue; }
	  }else  if(TX_BYTES == 0 ){ 
		 strcpy(MODBUS_ERROR_CHECK_STR,"UART TX_BYTES TRANSMISSION  ERROR");
		 ESP_LOGE("MODBUS READ FUNC"," MODBUS RESPONSE = %s", MODBUS_ERROR_CHECK_STR);
	     COMMUNICATION_EXECUTE_FLAG = true;
         if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
         return false;
	  }
		
	}
	
	
      
       RX_BYTES = UART_RECIEVE_DATA(RS485_UART_NUM,EXPECTED_DATA_LENGTH,RX_WAIT_TIME);
      //  ESP_LOGW("MODBUS READ FUNC","RX_BYTES: %d",RX_BYTES);
       if(RX_BYTES < 3){
		    SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
			strcpy(MODBUS_ERROR_CHECK_STR,"RX_BYTES COMMUNICATION ERROR");
            ESP_LOGE("MODBUS_READ_FUNC","SLAVE : [%d-%s] RX ERROR COUNT :%lu  ERROR : %s",SLAVE_INDEX,SLAVE_DEVICE[SLAVE_INDEX].SLAVE_NAME , SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR ,MODBUS_ERROR_CHECK_STR );

             if(READ_UART_MAX_RETRIES > 1){
             ESP_LOGE("MODBUS_READ_FUNC","RX_BYTES COMMUNICATION ERROR (Retry %d/%d)", RETRY_COUNT + 1, READ_UART_MAX_RETRIES);
             continue; 
          
             }else{
				 
			 // SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		     // ESP_LOGE("MODBUS_READ_FUNC","RX MODBUS RESPONSE ERROR COUNT :%lu",SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR);
              memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
              COMMUNICATION_EXECUTE_FLAG = true;
              if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
              return false;
              
              }
             
             
          }  
          
      
        uint8_t RECIEVE_CRC_TEST[RX_BYTES - 2];
	    memcpy(RECIEVE_CRC_TEST, POS_UART_RX_BUFF, RX_BYTES - 2);
	   
	    crc = crc16_modbus( RECIEVE_CRC_TEST, sizeof(RECIEVE_CRC_TEST));
	   	crc_low = crc & 0xFF;
	    crc_high = (crc >> 8) & 0xFF;
	   	
     if( crc_low == POS_UART_RX_BUFF[RX_BYTES-2]  &&  crc_high == POS_UART_RX_BUFF[RX_BYTES - 1 ]){
	
           if(POS_UART_RX_BUFF[0] == DEVICE_ID && RX_BYTES == EXPECTED_DATA_LENGTH  &&  REGISTER_FUNCTION == POS_UART_RX_BUFF[1] ){          
            	
                if(UART_DEBUG){  ESP_LOGI("MODBUS READ FUNC","MODBUS COMMAND SUCCESSFUL");}
                SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR = 0;
            	RECIEVE_VALID_DATA_FLAG = true;
            	COMMUNICATION_EXECUTE_FLAG = true;
                if(START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
                return true; 
    
              }else if((POS_UART_RX_BUFF[1] & 0x80 ) && POS_UART_RX_BUFF[2] <=0x08 && POS_UART_RX_BUFF[2] >=0x01 ){
		
		       memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
			   MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
			   ESP_LOGE("MODBUS READ FUNC","RETURN MODBUS_CODE = %s || %s ",MODBUS_ERROR_CHECK_STR ,PID_ERROR_CHECK_STR);
			  
		     
              }else{    
		     // SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		      MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
		      ESP_LOGE("MODBUS READ FUNC ","%s", MODBUS_ERROR_CHECK_STR);
		      ESP_LOGE("MODBUS READ FUNC ","CURRENT/EXPECTED CHECK : SLAVEID :[%d/%d] || RX BYTES :[%d/%d] || FUNCTION[0x%X/0x%X]",POS_UART_RX_BUFF[0] ,DEVICE_ID, RX_BYTES,EXPECTED_DATA_LENGTH,REGISTER_FUNCTION,POS_UART_RX_BUFF[1]);
		        }
	     
	     
	  }else{ 
		     SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
	         strcpy(MODBUS_ERROR_CHECK_STR,"RX_BYTES CRC ERROR"); 
		     ESP_LOGE("MODBUS READ FUNC ","%s", MODBUS_ERROR_CHECK_STR);
		     }
		        
		      
  if(READ_UART_MAX_RETRIES > 1){  
	  ESP_LOGE("MODBUS READ FUNC","RETRY INVALID DATA (Retry %d/%d)MODBUS_ERROR : %s", RETRY_COUNT + 1, READ_UART_MAX_RETRIES ,MODBUS_ERROR_CHECK_STR); 
	    ESP_LOGE("MODBUS READ FUNC ","FUNCT_CALL_DELAY : %d", FUNCT_CALL_DELAY); }
  
  
    }//FORLOOP 
   
    
    memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     COMMUNICATION_EXECUTE_FLAG = true;
    if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
     return false;
    
}



bool REGISTER_WRITE_MODBUS_RTU(uint8_t WRITE_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME, uint8_t DEVICE_ID, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t REGISTER_DATA){
   
  
  bool GOT_MUTEX = false;
  

if (START_MODBUS_MUTEX) {
	  if(xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME)) != pdTRUE){
   // if (xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME * WRITE_UART_MAX_RETRIES)) != pdTRUE) {
        ESP_LOGW("REGISTER_WRITE_MODBUS_RTU", " ERROR COULD NOT GET MODBUS MUTEX SKIPPED READING");
        return false;
    } else {
        GOT_MUTEX = true;  // Remember you have the mutex now
    }
}


     STARTING_ADDRESS_MSB = (STARTING_ADDRESS >> 8) & 0xFF;
     STARTING_ADDRESS_LSB = STARTING_ADDRESS & 0xFF;
    
    uint8_t REGISTER_DATA_MSB = (REGISTER_DATA >> 8) & 0xFF;
    uint8_t REGISTER_DATA_LSB = REGISTER_DATA & 0xFF;

	uint8_t  WRITE_REGISTER_ADDRESS[6] = {DEVICE_ID,WRITE_REGISTER_FUNCTION, STARTING_ADDRESS_MSB, STARTING_ADDRESS_LSB ,REGISTER_DATA_MSB,REGISTER_DATA_LSB};
    crc = crc16_modbus(WRITE_REGISTER_ADDRESS, sizeof(WRITE_REGISTER_ADDRESS));
    crc_low = crc & 0xFF;
    crc_high = (crc >> 8) & 0xFF;

   uint8_t  WRITE_REGISTER_ADDRESS_CRC[8] ={DEVICE_ID,WRITE_REGISTER_FUNCTION, STARTING_ADDRESS_MSB, STARTING_ADDRESS_LSB ,REGISTER_DATA_MSB,REGISTER_DATA_LSB ,crc_low, crc_high};
   uint16_t EXPECTED_DATA_LENGTH = 6 + 2 * 1; // Fixed bytes + 2 bytes per register
    
     uint8_t SLAVE_INDEX = 0;
   for(uint8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
        if (WRITE_REGISTER_ADDRESS_CRC[0] == SLAVE_DEVICE[i].SLAVE_ID){
            SLAVE_INDEX = i;
            break;
        }
    }
    
     
	   
    for(uint8_t RETRY_COUNT = 0; RETRY_COUNT < WRITE_UART_MAX_RETRIES; RETRY_COUNT++){
		
     vTaskDelay(5 / portTICK_PERIOD_MS);
     memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     uart_flush(RS485_UART_NUM);
     vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS);
    SLAVE_DEVICE[SLAVE_INDEX].TOTAL_COMMUNICATION++;
    
     RECIEVE_VALID_DATA_FLAG = false;
     COMMUNICATION_EXECUTE_FLAG = false;
       if(COMMUNICATION_EXECUTE_FLAG != true){  if(FUNCT_CALL_DELAY > 0)  {vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS); } }

      TX_BYTES = 0;
      RX_BYTES = 0;
      TX_BYTES =  UART_SEND_DATA(RS485_UART_NUM,WRITE_REGISTER_ADDRESS_CRC,SET_REGISTER_SIZE);
      if(TX_BYTES != SET_REGISTER_SIZE ){
		     SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		     strcpy(MODBUS_ERROR_CHECK_STR,"UART TX_BYTES TRANSMISSION TIMEOUT ERROR");
		     ESP_LOGE("REGISTER_WRITE_MODBUS_RTU"," MODBUS RESPONSE = %s\n", MODBUS_ERROR_CHECK_STR);
		     ESP_LOGE("REGISTER_WRITE_MODBUS_RTU"," TX_BYTES TRANSMISSION TIMEOUT ERROR (Retry %d/%d)", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES);
             if(WRITE_UART_MAX_RETRIES> 1 || RETRY_COUNT < 2 ){continue;}
        }
  

        RX_BYTES = UART_RECIEVE_DATA(RS485_UART_NUM,EXPECTED_DATA_LENGTH,RX_WAIT_TIME);
        if(RX_BYTES < 3){
		    SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
			strcpy(MODBUS_ERROR_CHECK_STR,"TX_BYTES COMMUNICATION ERROR");
           ESP_LOGE("REGISTER_WRITE_MODBUS_RTU","SLAVE : [%d-%s]  TX ERROR COUNT :%lu ERROR : %s",SLAVE_INDEX,SLAVE_DEVICE[SLAVE_INDEX].SLAVE_NAME ,SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR ,MODBUS_ERROR_CHECK_STR );
        
          if(WRITE_UART_MAX_RETRIES > 1){
             ESP_LOGE("REGISTER_WRITE_MODBUS_RTU","TX_BYTES COMMUNICATION ERROR (Retry %d/%d)", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES);
             continue; 
             
             }else{
			  //SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		      //ESP_LOGE("REGISTER_WRITE_MODBUS_RTU","TX MODBUS RESPONSE ERROR COUNT : %lu ",SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR);
              memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
               COMMUNICATION_EXECUTE_FLAG = true;
                if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
                return false;}
             }    
             
         

      
          uint8_t RECIEVE_CRC_TEST[RX_BYTES - 2];
          memcpy(RECIEVE_CRC_TEST, POS_UART_RX_BUFF, RX_BYTES - 2);
          crc = crc16_modbus( RECIEVE_CRC_TEST, sizeof(RECIEVE_CRC_TEST));
	   	  crc_low = crc & 0xFF;
	      crc_high = (crc >> 8) & 0xFF;
	   	
     if( crc_low == POS_UART_RX_BUFF[RX_BYTES - 2]  &&  crc_high == POS_UART_RX_BUFF[RX_BYTES - 1 ]){
		   

            if(memcmp(WRITE_REGISTER_ADDRESS_CRC, POS_UART_RX_BUFF, EXPECTED_DATA_LENGTH) == 0){
          
                
               if(UART_DEBUG){  ESP_LOGI("REGISTER_WRITE_MODBUS_RTU","MODBUS COMMAND SUCCESSFUL"); }
                SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR = 0;
            	RECIEVE_VALID_DATA_FLAG = true;
            	COMMUNICATION_EXECUTE_FLAG = true;
                if(START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
                return true; 
    
            }else if((POS_UART_RX_BUFF[1] & 0x80 ) && POS_UART_RX_BUFF[2] <=0x08 && POS_UART_RX_BUFF[2] >=0x01 ){
		
		       memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
			   MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
			   ESP_LOGE("REGISTER_WRITE_MODBUS_RTU","RETURN MODBUS_CODE = %s || %s ",MODBUS_ERROR_CHECK_STR ,PID_ERROR_CHECK_STR);
			   
			     if(POS_UART_RX_BUFF[2] ==0x04 ){
				    COMMUNICATION_EXECUTE_FLAG = true;
				    if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
			        return 0;
            	  }
			  
		     
           }else{ 
			   // SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		    	MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
		      }
	     
	     
	      }else{ SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
			  strcpy(MODBUS_ERROR_CHECK_STR,"RX_BYTES CRC ERROR"); }  
                
          	      
  if(WRITE_UART_MAX_RETRIES > 1){   ESP_LOGE("REGISTER_WRITE_MODBUS_RTU","INVALID DATA (Retry %d/%d)MODBUS_ERROR : %s", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES ,MODBUS_ERROR_CHECK_STR); }
  
  
    }//FORLOOP 
   
    
    memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     COMMUNICATION_EXECUTE_FLAG = true;
    if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
     return false;
    
}


	

bool REGISTER_WRITE_MODBUS_RTU_MULTIPLE(uint8_t WRITE_UART_MAX_RETRIES, uint32_t RX_WAIT_TIME, uint8_t DEVICE_ID, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS, uint16_t *REGISTER_DATA_ARRAY, uint16_t TOTAL_REGISTERS_TO_WRITE) {
	
	 bool GOT_MUTEX = false;

   if(START_MODBUS_MUTEX) {
	     if(xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME)) != pdTRUE){
    //if (xSemaphoreTake(modbus_mutex, pdMS_TO_TICKS(RX_WAIT_TIME *WRITE_UART_MAX_RETRIES)) != pdTRUE) {
        ESP_LOGW("REGISTER_WRITE_MODBUS_RTU_MULTIPLE", "ERROR COULD NOT GET MODBUS MUTEX SKIPPED READING");
        return false;
    } else {
        GOT_MUTEX = true;  // Remember you have the mutex now
    }
  }
	
      
   STARTING_ADDRESS_MSB = (STARTING_ADDRESS >> 8) & 0xFF;
   STARTING_ADDRESS_LSB = STARTING_ADDRESS & 0xFF;

    uint8_t REGISTER_COUNT_MSB = (TOTAL_REGISTERS_TO_WRITE >> 8) & 0xFF;
    uint8_t REGISTER_COUNT_LSB = TOTAL_REGISTERS_TO_WRITE & 0xFF;

    uint8_t BYTE_COUNT = TOTAL_REGISTERS_TO_WRITE * 2;
    
    uint8_t WRITE_REGISTER_ADDRESS[7 + BYTE_COUNT]; // header + data
    uint8_t index = 0;

    // Building request packet
    WRITE_REGISTER_ADDRESS[index++] = DEVICE_ID;
    WRITE_REGISTER_ADDRESS[index++] = WRITE_REGISTER_FUNCTION; // 0x10
    WRITE_REGISTER_ADDRESS[index++] = STARTING_ADDRESS_MSB;
    WRITE_REGISTER_ADDRESS[index++] = STARTING_ADDRESS_LSB;
    WRITE_REGISTER_ADDRESS[index++] = REGISTER_COUNT_MSB;
    WRITE_REGISTER_ADDRESS[index++] = REGISTER_COUNT_LSB;
    WRITE_REGISTER_ADDRESS[index++] = BYTE_COUNT;

    for (int i = 0; i < TOTAL_REGISTERS_TO_WRITE; i++){
		
        WRITE_REGISTER_ADDRESS[index++] = (REGISTER_DATA_ARRAY[i] >> 8) & 0xFF;
        WRITE_REGISTER_ADDRESS[index++] = REGISTER_DATA_ARRAY[i] & 0xFF;
    }

    // Append CRC
     crc = crc16_modbus(WRITE_REGISTER_ADDRESS, index);
     crc_low = crc & 0xFF;
     crc_high = (crc >> 8) & 0xFF;

    uint8_t WRITE_REGISTER_ADDRESS_CRC[index + 2];
    memcpy(WRITE_REGISTER_ADDRESS_CRC, WRITE_REGISTER_ADDRESS, index);
    WRITE_REGISTER_ADDRESS_CRC[index++] = crc_low;
    WRITE_REGISTER_ADDRESS_CRC[index++] = crc_high;

 uint16_t EXPECTED_DATA_LENGTH  =  8; // Fixed for FC 0x10: ID + FUNC + ADDR_H + ADDR_L + COUNT_H + COUNT_L + CRC_L + CRC_H
  SET_REGISTER_SIZE = index;
  
   uint8_t SLAVE_INDEX = 0;
   for(uint8_t i = 0; i < SLAVE_DEVICE_COUNT; i++){
        if (WRITE_REGISTER_ADDRESS_CRC[0] == SLAVE_DEVICE[i].SLAVE_ID){
            SLAVE_INDEX = i;
            break;
        }
     }
     
       
      
     for (uint8_t RETRY_COUNT = 0; RETRY_COUNT < WRITE_UART_MAX_RETRIES; RETRY_COUNT++){
   
 
     memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     uart_flush(RS485_UART_NUM);
     vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS);
     SLAVE_DEVICE[SLAVE_INDEX].TOTAL_COMMUNICATION++;
     
     if(COMMUNICATION_EXECUTE_FLAG != true){  if(FUNCT_CALL_DELAY > 0)  {vTaskDelay((FUNCT_CALL_DELAY/2) / portTICK_PERIOD_MS); } }

       TX_BYTES =0;
       RX_BYTES = 0;
       RECIEVE_VALID_DATA_FLAG    = false;
       COMMUNICATION_EXECUTE_FLAG = false;
       
      TX_BYTES =  UART_SEND_DATA(RS485_UART_NUM,WRITE_REGISTER_ADDRESS_CRC,SET_REGISTER_SIZE);
      if(TX_BYTES != SET_REGISTER_SIZE){
	    	 SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		     strcpy(MODBUS_ERROR_CHECK_STR,"UART TX_BYTES TRANSMISSION TIMEOUT ERROR");
		     ESP_LOGE("REGISTER_WRITE_MODBUS_RTU_MULTIPLE"," MODBUS RESPONSE = %s\n", MODBUS_ERROR_CHECK_STR);
		     ESP_LOGE("REGISTER_WRITE_MODBUS_RTU_MULTIPLE"," TX_BYTES TRANSMISSION TIMEOUT ERROR (Retry %d/%d)", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES);
             if(WRITE_UART_MAX_RETRIES > 1 || RETRY_COUNT < 2 ){continue;}
        }
       
       RX_BYTES = UART_RECIEVE_DATA(RS485_UART_NUM,EXPECTED_DATA_LENGTH,RX_WAIT_TIME);
       if(RX_BYTES < 3){
		    SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
			strcpy(MODBUS_ERROR_CHECK_STR,"RX_BYTES COMMUNICATION ERROR");
           
          if(WRITE_UART_MAX_RETRIES > 1){
             ESP_LOGE("REGISTER_WRITE_MODBUS_RTU_MULTIPLE","RX_BYTES COMMUNICATION ERROR (Retry %d/%d)", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES);
             continue; 
            } else {
                memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
                COMMUNICATION_EXECUTE_FLAG = true;
                if (START_MODBUS_MUTEX && GOT_MUTEX) { xSemaphoreGive(modbus_mutex); }
                return false;
          }
         }  
         
      
        uint8_t RECIEVE_CRC_TEST[RX_BYTES - 2];
	    memcpy(RECIEVE_CRC_TEST, POS_UART_RX_BUFF, RX_BYTES - 2);
	    
	   
	    crc = crc16_modbus( RECIEVE_CRC_TEST, sizeof(RECIEVE_CRC_TEST));
	   	crc_low = crc & 0xFF;
	    crc_high = (crc >> 8) & 0xFF;
	   	
     if( crc_low == POS_UART_RX_BUFF[RX_BYTES-2]  &&  crc_high == POS_UART_RX_BUFF[RX_BYTES - 1 ]){
		   
                 
   if(POS_UART_RX_BUFF[0] == DEVICE_ID && RX_BYTES == EXPECTED_DATA_LENGTH  &&  REGISTER_FUNCTION == POS_UART_RX_BUFF[1]   ){          
            	
      if(UART_DEBUG){  ESP_LOGI("REGISTER_WRITE_MODBUS_RTU_MULTIPLE","MODBUS COMMAND SUCCESSFUL"); }
                SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR = 0;
            	RECIEVE_VALID_DATA_FLAG = true;
            	COMMUNICATION_EXECUTE_FLAG = true;
                if(START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
                return true; 
    
    }else if((POS_UART_RX_BUFF[1] & 0x80 ) && POS_UART_RX_BUFF[2] <=0x08 && POS_UART_RX_BUFF[2] >=0x01 ){
		
		       memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
			   MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
			   ESP_LOGE("REGISTER_WRITE_MODBUS_RTU_MULTIPLE","RETURN MODBUS_CODE = %s || %s ",MODBUS_ERROR_CHECK_STR ,PID_ERROR_CHECK_STR);
			  
		     
        }else{  
			//SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
		    	MODBUS_ERROR_CHECK(POS_UART_RX_BUFF,RX_BYTES, EXPECTED_DATA_LENGTH);
		     }
	     
	     
	    }else{ 
			SLAVE_DEVICE[SLAVE_INDEX].COMMUNICATION_ERROR++;
			 strcpy(MODBUS_ERROR_CHECK_STR,"RX_BYTES CRC ERROR"); }
		        
		      
  if(WRITE_UART_MAX_RETRIES > 1){  
	  ESP_LOGE("REGISTER_WRITE_MODBUS_RTU_MULTIPLE","INVALID DATA (Retry %d/%d)MODBUS_ERROR : %s", RETRY_COUNT + 1, WRITE_UART_MAX_RETRIES ,MODBUS_ERROR_CHECK_STR); }
   
    }//FORLOOP 
   
    
      memset(POS_UART_RX_BUFF, 0, sizeof(POS_UART_RX_BUFF));
     COMMUNICATION_EXECUTE_FLAG = true;
    if (START_MODBUS_MUTEX && GOT_MUTEX) {xSemaphoreGive(modbus_mutex);}
     return false;
    
}
 
 
void modbus_init(){

   if(modbus_mutex == NULL){
    
    modbus_mutex = xSemaphoreCreateBinary();    
    if(modbus_mutex == NULL){
    ESP_LOGE("app_main", "Failed to create modbus_mutex");
    START_MODBUS_MUTEX = false;
    }else{ 
   xSemaphoreGive(modbus_mutex);
   START_MODBUS_MUTEX = true ;
}            
   
    }

     if(DEVICE_LOGGER.AUTOMATION_SCAN_RATE > 0){
	    FUNCT_CALL_DELAY = DEVICE_LOGGER.AUTOMATION_SCAN_RATE;
    }else{
		FUNCT_CALL_DELAY = DEFAULT_UART_DELAY_MS;
	     } 
  //FUNCT_CALL_DELAY = DEVICE_LOGGER.AUTOMATION_SCAN_RATE;
}

#endif /* MAIN_MODBUS_CONFIGURATION_C_ */
