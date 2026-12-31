/*
 * UART_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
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
#include "freertos/semphr.h"


//#include "esp_wifi.h"
//#include "esp_mac.h"
//#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"

#include "driver/gpio.h"
#include "driver/uart.h"

#include <UART_CONFIGURATION.h>
#include "GLOBAL_VARIABLE.h"
#include "DCN_CONFIGURATION.h"
//#include "CUSTUM_EVENT.h"
//#include <WIFI_CONFIGURATION.h>
//#include <HTTP_SERVER.h>
//#include <CUSTUM_NVS_CONFIGURATION.h>
#include "RTC_CONFIGURATION.h"
#include "esp_timer.h"
#include <time.h>

//#include "SENSODIRECT_WM.h"



bool     UART_RECIEVE_VALID_DATA_FLAG    = false;

bool RS232_INIT_FLAG = false;
bool RS485_ENABLE_FLAG = false;

uint32_t           BAUD_RATE =  9600;
uart_parity_t      parity_mode;
uart_stop_bits_t   stop_bits;
uart_word_length_t data_bits;

uint8_t POS_UART_RX_BUFF[200] = {0};
#define BUF_SIZE (1024)



//////BAUD RATE/////////

#define BAUD_RATE_2400   0x00
#define BAUD_RATE_4800   0x01
#define BAUD_RATE_9600   0x02
#define BAUD_RATE_19200  0x03
#define BAUD_RATE_38400  0x04
#define BAUD_RATE_57600  0x05
#define BAUD_RATE_115200 0x06

///PARITY BIT
#define  PARITY_NONE 0x00
#define  PARITY_ODD  0x01
#define  PARITY_EVEN 0x03

//DATA FORMANT
#define DATA_FORMAT_ADDRESS 0X61
#define  O_81  0
//parity bit = odd, stop bit = 1)
#define  O_82  1
//parity bit = odd, stop bit = 2)
#define  E_81  2
//parity bit = even, stop bit = 1)
#define  E_82  3
///parity bit = even, stop bit = 2)
#define  N_81 4
//parity bit = none, stop bit = 1)
#define  N_82 5
//parity bit = none, stop bit = 2)

////stop bits
#define STOP_BITS_1   0x01
#define STOP_BITS_2   0x02
#define STOP_BITS_1_5 0x03
//DATA BITS
#define DATA_5_BITS 0X01
#define DATA_6_BITS 0X02
#define DATA_7_BITS 0X03
#define DATA_8_BITS 0X04



#define RS232_RX_BUFFER_SIZE 256

#define UART_QUEUE_SIZE 20
QueueHandle_t UART_RS232_queue = NULL;
QueueHandle_t UART_RS485_queue = NULL;


typedef struct

{   char uart_name[15];
    uart_port_t uart_num;
    QueueHandle_t uart_queue;

} UART_TASK_CONFIG_t;

static UART_TASK_CONFIG_t UART_RS232_CONFIG =
{   .uart_name = "UART_RS232",
    .uart_num = RS232_UART_NUM,
    .uart_queue = NULL
};

static UART_TASK_CONFIG_t UART_RS485_CONFIG =
{   .uart_name = "UART_RS485",
    .uart_num = RS485_UART_NUM,
    .uart_queue = NULL
};

TaskHandle_t UART_TASK_HANDLE = NULL;
#define RS232_TIME_SEC 40
time_t RS232_LAST_TIME_STAMP =0;

//#define PATTERN_CHR_NUM    (3)         /*!< Set the number of consecutive and identical characters received by receiver which defines a UART pattern*/



void BAUD_RATE_CONFIG(uart_port_t  UART_NUM ,uint32_t baud_rate_addr){

	switch(baud_rate_addr){

	case BAUD_RATE_2400:
	case 2400:
	   // //printf("SLAVE_BAUD_RATE :2400\n");
	   uart_set_baudrate(UART_NUM, 2400);
	  // BAUD_RATE = 2400;
	    break;
	case BAUD_RATE_4800:
	case 4800:
	 //   //printf("SLAVE_BAUD_RATE:4800\n");
	   uart_set_baudrate(UART_NUM, 4800);
	  //BAUD_RATE = 4800;
	    break;
	case BAUD_RATE_9600:
	case 9600:
	   // //printf("SLAVE_BAUD_RATE:9600\n");
	   uart_set_baudrate(UART_NUM,9600);
	  // SLAVE_BAUD_RATE = 9600;
	   break;
	case BAUD_RATE_19200:
	case 19200:
	   //  //printf("SLAVE_BAUD_RATE:19200\n");
	    uart_set_baudrate(UART_NUM, 19200);
	   // SLAVE_BAUD_RATE = 19200;
		 break;
	case BAUD_RATE_38400:
	case 38400:
		// //printf("SLAVE_BAUD_RATE:38400\n");
		uart_set_baudrate(UART_NUM, 38400);
		//SLAVE_BAUD_RATE = 38400;
		 break;
	case BAUD_RATE_57600:
	case 57600:
		// //printf("SLAVE_BAUD_RATE:57600\n");
		uart_set_baudrate(UART_NUM,57600);
	//	SLAVE_BAUD_RATE = 57600;
		 break;
	case BAUD_RATE_115200:
	case 115200:
	  // //printf("SLAVE_BAUD_RATE:115200\n");
		uart_set_baudrate(UART_NUM, 115200);
		//SYSTEM_BAUD_RATE = 115200;
		 break;

	 default:
	        ESP_LOGE("BAUD_RATE_CONFIG"," ERROR SET UNKNOWN_BAUD_RATE\n");
	         break;
}

  vTaskDelay(500 / portTICK_PERIOD_MS);
	uart_get_baudrate(UART_NUM, &BAUD_RATE);
   
switch(BAUD_RATE){

	case BAUD_RATE_2400:
	case 2400:
	  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",2400); 
	    break;
	case BAUD_RATE_4800:
	case 4800:
	  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",4800); 
	    break;
	case BAUD_RATE_9600:
	case 9600:
	    sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",9600); 
	    break;
	case BAUD_RATE_19200:   
	case 19200:
	  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",19200); 
		 break;
	case BAUD_RATE_38400:
	case 38400:
		  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",38400); 
		 break;
	case BAUD_RATE_57600:
	case 57600:
	  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",57600); 
		 break;
	case BAUD_RATE_115200:
	case 115200:
	  sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",115200); 
		 break;
	 default:
     ESP_LOGE("BAUD_RATE_CONFIG"," ERROR SET UNKNOWN_BAUD_RATE :%lu \n",BAUD_RATE);
     if (BAUD_RATE > 115190 && BAUD_RATE < 115210){
       sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",115200); 
    }else{	
        sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%u",9600);   
    }
	         break;
}

  
   // printf("UART SET BAUD_RATE: %lu \n",BAUD_RATE);

}

void PARITY_BIT_CONFIG(  uart_port_t  UART_NUM , const char* parity_bit ) {

    if (strcmp(parity_bit, "PARITY_NONE") == 0 || strcmp(parity_bit,"NONE") == 0){
      //  //printf(" GET PARITY_NONE\n");
        uart_set_parity(UART_NUM, UART_PARITY_DISABLE);


    } else if (strcmp(parity_bit, "PARITY_EVEN") == 0 || strcmp(parity_bit, "EVEN") == 0){
       //  //printf(" GET PARITY_EVEN\n");
        uart_set_parity(UART_NUM, UART_PARITY_EVEN);
        
    } else if (strcmp(parity_bit, "PARITY_ODD") == 0 || strcmp(parity_bit, "ODD") == 0){
      //   //printf(" GET PARITY_ODD\n");
        uart_set_parity(UART_NUM, UART_PARITY_ODD);

    } else {
           ESP_LOGE("PARITY_BIT_CONFIG","GET UNKNOWN_PARITY\n");
    }

    vTaskDelay(500 / portTICK_PERIOD_MS);
   uart_get_parity(UART_NUM, &parity_mode);
    
   switch (parity_mode) {
	   
        case UART_PARITY_DISABLE:
            strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");
            break;
        case UART_PARITY_EVEN:
            strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "EVEN");
            break;
        case UART_PARITY_ODD:
            strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "ODD");
            break;
        default:
         ESP_LOGE("PARITY_BIT_CONFIG", " ERRROR UNKNOWN_PARITY");
            strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");
            break;
    }
           
     //printf("AUTOMATION_PARITY :%s  || SET PARITY_MODE : %d \n",DEVICE_LOGGER.AUTOMATION_PARITY,parity_mode);
    
}


void STOP_BIT_CONFIG(uart_port_t  UART_NUM , uint8_t STOP_BIT) {

    switch (STOP_BIT) {

        case STOP_BITS_1:
        //case 1:
            // //printf("stop bit: 1 bit\n");
            uart_set_stop_bits(UART_NUM, UART_STOP_BITS_1);
            break;

        case STOP_BITS_2:
        //case 2:

            // //printf("stop bit: 2 bits\n");
            uart_set_stop_bits(UART_NUM, UART_STOP_BITS_2);
            break;

      case STOP_BITS_1_5:
     // case 3:
      
           //  //printf("stop bit: 1.5 bits\n");
            uart_set_stop_bits(UART_NUM, UART_STOP_BITS_1_5);
           break;

        default:
           ESP_LOGE("STOP_BIT_CONFIG", "ERRROR SET UNKNOWN_STOP_BIT :%d \n",STOP_BIT);
             //printf("UNKNOWN_STOP_BIT\n");
             break;
    }
 
   vTaskDelay(500 / portTICK_PERIOD_MS);
    uart_get_stop_bits(UART_NUM, &stop_bits);

    switch (stop_bits) {
        case STOP_BITS_1:
        //case 1:
            // //printf("stop bit: 1 bit\n");
            sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",1);
            break;

        case STOP_BITS_2:
        //case 2:

            // //printf("stop bit: 2 bits\n");
            sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",2);
            break;

      case STOP_BITS_1_5:
     // case 3:
      
          ESP_LOGE("STOP_BIT_CONFIG","stop bit: 1.5 bits\n");
          sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",1);
           break;

        default:
           ESP_LOGE("STOP_BIT_CONFIG", " ERRROR GET UNKNOWN_STOP_BIT:%d \n",stop_bits);

              sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",1);
             //printf("UNKNOWN_STOP_BIT\n");
             break;
    }

   
     //printf("UART SET STOP_BITS: %s\n", DEVICE_LOGGER.AUTOMATION_STOP_BITS);
}


void DATA_BIT_CONFIG(uart_port_t  UART_NUM , uint8_t DATA_BIT){


    switch(DATA_BIT){

	case DATA_5_BITS:
	case 5:
		  //  //printf("GET DATA BIT: DATA_5_BITS\n");
		   uart_set_word_length(UART_NUM,UART_DATA_5_BITS );
		    break;

	case DATA_6_BITS:
	case 6:
		   // //printf("GET DATA BIT: DATA_6_BITS\n");
		   uart_set_word_length(UART_NUM,UART_DATA_6_BITS );
		    break;

	case  DATA_7_BITS:
	case 7:
		  //  //printf("GET DATA BIT: DATA_7_BITS\n");
		   uart_set_word_length(UART_NUM,UART_DATA_7_BITS );
		   break;

	case DATA_8_BITS:
	case 8:
	     //  //printf("GET DATA BIT: DATA_8_BITS\n");
	      uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
	      break;

		 default:
		 ESP_LOGE("DATA_BIT_CONFIG", "UNKNOWN_DATA BIT\n");
		  break;
	}

	vTaskDelay(500 / portTICK_PERIOD_MS);
    uart_get_word_length(UART_NUM, &data_bits);
    
     switch (data_bits) {
		 
    case UART_DATA_5_BITS:
        strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "5");
        break;
    case UART_DATA_6_BITS:
        strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "6");
        break;
    case UART_DATA_7_BITS:
        strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "7");
        break;
    case UART_DATA_8_BITS:
        strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
        break;
    default:
       ESP_LOGE("DATA_BIT_CONFIG", " ERRROR Unknown data bits: %d", data_bits);
        strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
        break;
   }


     //printf("UART SET DATA_LENGTH: %s bits || data_bits: %d \n",DEVICE_LOGGER.AUTOMATION_DATA_BITS,data_bits);

   }
   
   
void DATA_FORMAT_CONFIG(uart_port_t  UART_NUM ){

	uint8_t DATA_FORMAT=0X07;

	switch(DATA_FORMAT ){

	case O_81:
	    //printf("parity bit = odd, stop bit = 1\n");
	   uart_set_parity(UART_NUM,UART_PARITY_ODD );
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_1);
	    break;
	case O_82:
	    //printf("parity bit = odd, stop bit = 2\n");
	   uart_set_parity(UART_NUM,UART_PARITY_ODD );
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_2);
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
	    break;
	case E_81:
	    //printf("parity bit = even, stop bit = 1\n");
	   uart_set_parity(UART_NUM, UART_PARITY_EVEN );
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_1);
       vTaskDelay(500 / portTICK_PERIOD_MS);
	   uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
	   break;

	case E_82:

	     //printf("parity bit = even, stop bit = 2\n");
	    uart_set_parity(UART_NUM, UART_PARITY_EVEN );
        vTaskDelay(500 / portTICK_PERIOD_MS);
	    uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_2);
        vTaskDelay(500 / portTICK_PERIOD_MS);
	    uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
		 break;

	case N_81:

		 //printf("parity bit = none, stop bit = 1\n");
		uart_set_parity(UART_NUM,UART_PARITY_DISABLE );
        vTaskDelay(500 / portTICK_PERIOD_MS);
		uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_1);
        vTaskDelay(500 / portTICK_PERIOD_MS);
		uart_set_word_length(UART_NUM,UART_DATA_8_BITS );
		 break;

	case N_82:

		 //printf("parity bit = none, stop bit = 2\n");
		uart_set_parity(UART_NUM,UART_PARITY_DISABLE );
		uart_set_stop_bits(UART_NUM,  UART_STOP_BITS_2);
		uart_set_word_length(UART_NUM,UART_DATA_8_BITS );

		 break;

    default:
	        //printf("UNKNOWN_DATA_FORMAT\n");
        break;

	}
	vTaskDelay(500 / portTICK_PERIOD_MS);
	 uart_parity_t parity_mode;
	 uart_get_parity(UART_NUM, &parity_mode);
	  //printf("UART SET PARITY_MODE:%d\n",parity_mode);
     vTaskDelay(500 / portTICK_PERIOD_MS);
	 uart_stop_bits_t stop_bits;
     uart_get_stop_bits(UART_NUM, &stop_bits);
      //printf("UART SET STOP_BITS:%d\n",stop_bits);

}

TickType_t calculate_uart_timeout(int num_bytes) {

    int total_bits = num_bytes * 10 ; // Total bits = num_bytes * (1 start + 8 data + 1 stop)

    // Time taken to send all bits (in seconds)
    float time_in_seconds = (float)total_bits / BAUD_RATE;
    // Convert seconds to milliseconds                                                                 
    float time_in_ms = time_in_seconds * 1000;
    float timeout_ms = time_in_ms * 2.5;
   
    float tick_duration_ms = 1000.0 / configTICK_RATE_HZ;


    // Convert milliseconds to ticks
    return (TickType_t)(timeout_ms/ tick_duration_ms);
}

int UART_SEND_DATA(uart_port_t  UART_NUM , uint8_t *REGISTER_ADDRESS ,uint16_t TX_DATA_LENGTH){
	
   if( UART_NUM == RS485_UART_NUM ){
    gpio_set_level(RS485_RE_PIN, 1);
    gpio_set_level(RS485_DE_PIN, 1);  }
    
   int TX_BYTES =0;
    TX_BYTES = uart_write_bytes(UART_NUM, REGISTER_ADDRESS, TX_DATA_LENGTH);
     if(UART_DEBUG){
    printf("SEND DATA:");
    for (int i = 0; i < TX_BYTES ; i++){
     printf(" 0x%X",REGISTER_ADDRESS[i]);
    }printf("....SEND BYTES:%d bytes \n", TX_BYTES);
    
   }
   // TickType_t timeout_ticks = calculate_uart_timeout(StxBytes);
     //printf("Calculated timeout in ticks: %lu\n", timeout_ticks);
   
    err = uart_wait_tx_done(UART_NUM, calculate_uart_timeout(TX_DATA_LENGTH));
    if (err == ESP_OK){
        if( UART_NUM == RS485_UART_NUM ){
        gpio_set_level(RS485_RE_PIN, 0);
        gpio_set_level(RS485_DE_PIN, 0); }
         return TX_BYTES;
    }else if(err == ESP_ERR_TIMEOUT){
      if(UART_DEBUG){ ESP_LOGE("UART_SEND_DATA","ERROR TRANSMISSION TIMEOUT"); }
    return 0;
    }else{
    ESP_LOGE("UART_SEND_DATA" ,"ERROR TRANSMISSION FAILED ");
    return -1;
    }

    return -2;
   
}

int UART_RECIEVE_DATA( uart_port_t  UART_NUM , uint16_t DATA_LENGTH, uint32_t RX_TIME){

    uint8_t UART_TEMP_RX_BUFF[DATA_LENGTH];
   
     memset(UART_TEMP_RX_BUFF, 0, sizeof(UART_TEMP_RX_BUFF));
    
    gpio_set_level(RS485_RE_PIN, 0);
    gpio_set_level(RS485_DE_PIN, 0);
    
    uint16_t FIFO_LENGTH = 0; 
   	uart_get_buffered_data_len(UART_NUM, (size_t*)&FIFO_LENGTH);
    if(UART_DEBUG){ printf("RX FIFO buffer LENGTH: %d\n",FIFO_LENGTH); }
   	
   int RX_BYTES =0;
   RX_BYTES = uart_read_bytes(UART_NUM, UART_TEMP_RX_BUFF,DATA_LENGTH, RX_TIME / portTICK_PERIOD_MS);
   if(UART_DEBUG){ printf("....RECIEVE BYTES:%d bytes\n",RX_BYTES); }
  
   if( RX_BYTES > 0){
	    if(UART_DEBUG){ printf("RECIEVE DATA:"); }
	   
	   for(int i=0;i < RX_BYTES;i++){
		   if(UART_DEBUG){  printf(" 0x%X",UART_TEMP_RX_BUFF[i]); 
                            printf(" %c",(char)UART_TEMP_RX_BUFF[i]);   }
           POS_UART_RX_BUFF[i]= UART_TEMP_RX_BUFF[i];
         }
 
    }
    return RX_BYTES;
}



static void UART_PROCESS_BYTE( int RX_BYTES , uart_port_t  UART_NUM , uint8_t *UART_TEMP_RX_BUFF,uint16_t TX_DATA_LENGTH){

    static  uint8_t frame_buffer[16];
     int frame_idx = 0;
     bool frame_started = false;
    
#define FRAME_SIZE            16
#define FRAME_START_BYTE      0x02
#define FRAME_END_BYTE        0x0D

	 for(int i=0;i < RX_BYTES;i++){

	  uint8_t byte = UART_TEMP_RX_BUFF[i];
             
            if (frame_started == false){

            if (byte == FRAME_START_BYTE && frame_idx < FRAME_SIZE ){
				if (UART_DEBUG){printf("\n NEW FRAME START DETECTED\n");}
                frame_started = true;
                frame_idx = 0;
                frame_buffer[frame_idx++] = byte;
              }continue;
            }

        //   if (byte == FRAME_START_BYTE && frame_idx < FRAME_SIZE){//START BYTE RECEIVED AGAIN BEFORE FRAME COMPLETE Restart frame synchronization
        //     frame_idx = 0;
        //     frame_buffer[frame_idx++] = byte;
        //     if (UART_DEBUG){printf("\nNEW FRAME START DETECTED\n");}
        //     continue;
        // }
            //STATE:  Store normal byte

          if(frame_idx < FRAME_SIZE){
            frame_buffer[frame_idx++] = byte;
        }
       
             //STATE: FRAME COMPLETE
             if (frame_idx == FRAME_SIZE){
                 if(UART_DEBUG){ printf("\nCOMPLETE 16 BYTE FRAME RX DATA :");
            if (frame_buffer[0] == FRAME_START_BYTE && frame_buffer[FRAME_SIZE - 1] == FRAME_END_BYTE) {

                for (int j = 0; j < FRAME_SIZE; j++){
                  printf("0x%02X ", frame_buffer[j]); 
                }
                printf("\n");

                }//UART_DEBUG

                /* Process complete frame */
                //     bool is_valid = parse_sensodirect_frame(frame_buffer, FRAME_SIZE);  
                //    if (is_valid) {
                //         UART_RECIEVE_VALID_DATA_FLAG = true;
                //         if(UART_DEBUG){ printf("VALID FRAME RECEIVED\n"); }
                //     } else {
                //        // UART_RECIEVE_VALID_DATA_FLAG = false;
                //         if(UART_DEBUG){ printf("INVALID FRAME RECEIVED\n"); }
                //     }             
            }else{
                  printf("\nINVALID FRAME: START=0x%02X END=0x%02X\n",frame_buffer[0],frame_buffer[FRAME_SIZE - 1]);
                  // UART_RECIEVE_VALID_DATA_FLAG = false;
                }

           frame_idx = 0;
           frame_started = false;      /* Reset and wait for next frame */

          memset(frame_buffer,0,sizeof(frame_buffer));
    
         }
	
	
	
	}///LOOP
	
	
}

int UART_RECIEVE_RS232_DATA( uart_port_t  UART_NUM ,uint16_t DATA_LENGTH, uint32_t RX_TIME,gpio_num_t GPIO_PIN,uint32_t level ){


static uint8_t UART_TEMP_RX_BUFF[RS232_RX_BUFFER_SIZE];
   if(UART_DEBUG){ ESP_LOGI("UART_RECIEVE_RS232_DATA", "UART_NUM:[%d] event | data size %d | RX_TIME : %lu", UART_NUM , DATA_LENGTH,RX_TIME); }

     memset(UART_TEMP_RX_BUFF, 0, sizeof(UART_TEMP_RX_BUFF));
     
        if (DATA_LENGTH > RS232_RX_BUFFER_SIZE){
            DATA_LENGTH = RS232_RX_BUFFER_SIZE;
     }
    
     // gpio_set_level(GPIO_PIN, level);
    
    // size_t  FIFO_LENGTH = 0; 
   	// uart_get_buffered_data_len(UART_NUM, (size_t*)&FIFO_LENGTH);
    // if(UART_DEBUG){ printf("RX FIFO buffer LENGTH: %d\n",FIFO_LENGTH); }
   	
  int RX_BYTES = 0;
  
   RX_BYTES = uart_read_bytes(UART_NUM, UART_TEMP_RX_BUFF,DATA_LENGTH, RX_TIME / portTICK_PERIOD_MS);
   if(UART_DEBUG){ printf("....RECIEVE BYTES:%d bytes\n",RX_BYTES); }
    
    if (RX_BYTES <= 0){
        return RX_BYTES;
    }
	   
	   // if(UART_DEBUG){ printf("UART_RECIEVE_RS232_DATA :"); }
	    
	      UART_PROCESS_BYTE(RX_BYTES,UART_NUM,UART_TEMP_RX_BUFF,RX_BYTES); /// FOR ELECTROCHEMISTRY  PROCESSING THE UART DATA BYTE BY BYTE AND CHECKING FOR FRAME START AND END BYTE
	     
          //uart_flush(config->uart_num);

		//for(int i=0;i < RX_BYTES;i++){
		//if(UART_DEBUG){  printf(" 0x%X",UART_TEMP_RX_BUFF[i]);  }
          // POS_UART_RX_BUFF[i]= UART_TEMP_RX_BUFF[i];
          //  }
          

    //printf("\n");   
    return RX_BYTES;
    
}





static void uart_event_task(void *pvParameters){
	 
	  UART_TASK_CONFIG_t *config =  (UART_TASK_CONFIG_t *)pvParameters;

	 char * TAG = "UART_EVENT_DCN";
   
      uart_event_t event;
    
   // size_t buffered_size;
   // uint8_t* dtmp = (uint8_t*) malloc(RD_BUF_SIZE);
   
   
    for (;;) {

         
          if (xQueueReceive( config->uart_queue, (void *)&event, (TickType_t)portMAX_DELAY)){
			
           // bzero(dtmp, RD_BUF_SIZE);
           if(UART_DEBUG){ ESP_LOGI(TAG, "uart[%d] event:", config->uart_num); }
           
           
         switch(event.type){
				
            case UART_DATA:
            
              //  ESP_LOGI(TAG, "[UART DATA]: %d", event.size);
                //uart_read_bytes(EX_UART_NUM, dtmp, event.size, portMAX_DELAY);

                if(strcmp(config->uart_name,"UART_RS232") == 0){
					
					  if(UART_DEBUG){ ESP_LOGI(TAG, "UART_DATA EVENT size = %d", event.size ); }
                      UART_RECIEVE_VALID_DATA_FLAG = false;

					     UART_RECIEVE_RS232_DATA( config->uart_num ,event.size,2000,RS232_DTR_PIN,1);
                         if(UART_RECIEVE_VALID_DATA_FLAG == true){
                            RS232_LAST_TIME_STAMP = CURRENT_TIME;
                        // if(UART_DEBUG){ESP_LOGI(TAG,"RS232 VALID DATA received");}
                          }else{
                          // ESP_LOGW(TAG,"RS232 INVALID DATA RECIEVE");
                          }

					   
                         //RS232_LAST_TIME_STAMP = CURRENT_TIME;
			
				}else if(strcmp(config->uart_name,"UART_RS485") == 0){ 
					  
					 if(UART_DEBUG){   ESP_LOGI(TAG,"[UART_DATA EVENT UART_RS485 size = %d", event.size); }
                        UART_RECIEVE_DATA( config->uart_num ,event.size,2000);
					
				}else{  ESP_LOGI(TAG,"[UNKNOWN UART_DATA EVENT]: size = %d", event.size);    } 
                
                
                break;
     
            case UART_FIFO_OVF:  //Event of HW FIFO overflow detected

                ESP_LOGI(TAG, "hw fifo overflow");
              
                // If fifo overflow happened, you should consider adding flow control for your application.
                // The ISR has already reset the rx FIFO,
                // As an example, we directly flush the rx buffer here in order to read more data.
               uart_flush_input(config->uart_num);
                //uart_flush(config->uart_num);
                xQueueReset(config->uart_queue);
                break;
          
            case UART_BUFFER_FULL:   //Event of UART ring buffer full
            
                ESP_LOGE(TAG, "ring buffer full");
                // If buffer full happened, you should consider increasing your buffer size
                // As an example, we directly flush the rx buffer here in order to read more data.
                uart_flush_input(config->uart_num);
                //uart_flush(config->uart_num);
                xQueueReset(config->uart_queue);
                break;
         
            case UART_BREAK:    //Event of UART RX break detected
                ESP_LOGE(TAG, "uart rx break");
                break;
            
            case UART_DATA_BREAK:
                ESP_LOGI(TAG, "UART TX data and break event UART_DATA_BREAK");
                break;  
                
           
            case UART_PARITY_ERR:  //Event of UART parity check error
                ESP_LOGE(TAG, "uart parity error");
                break;
           
            case UART_FRAME_ERR:  //Event of UART frame error
            
                ESP_LOGE(TAG, "uart frame error");
                break;
                
            //UART_PATTERN_DET
            case UART_PATTERN_DET:
           /* 
                uart_get_buffered_data_len(EX_UART_NUM, &buffered_size);
                int pos = uart_pattern_pop_pos(EX_UART_NUM);
                ESP_LOGI(TAG, "[UART PATTERN DETECTED] pos: %d, buffered size: %d", pos, buffered_size);
                if (pos == -1) {
                    // There used to be a UART_PATTERN_DET event, but the pattern position queue is full so that it can not
                    // record the position. We should set a larger queue size.
                    // As an example, we directly flush the rx buffer here.
                    uart_flush_input(EX_UART_NUM);
                } else {
                    uart_read_bytes(EX_UART_NUM, dtmp, pos, 100 / portTICK_PERIOD_MS);
                    uint8_t pat[PATTERN_CHR_NUM + 1];
                    memset(pat, 0, sizeof(pat));
                    uart_read_bytes(EX_UART_NUM, pat, PATTERN_CHR_NUM, 100 / portTICK_PERIOD_MS);
                    ESP_LOGI(TAG, "read data: %s", dtmp);
                    ESP_LOGI(TAG, "read pat : %s", pat);
                }*/
                
                break;
                
           
            default:
                ESP_LOGI(TAG, "uart event type: %d", event.type);
                break;
                
            }// switch 
        
        } // queue 

        

        
    }//LOOP
    
   // if(dtmp){free(dtmp);dtmp = NULL; }
     UART_TASK_HANDLE = NULL;
    vTaskDelete(NULL);
}


//UART_NUM_MAX -1




void INIT_UART_RS485(){

 const uart_config_t uart_config = {

        .baud_rate =  BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
		.source_clk = UART_SCLK_DEFAULT,
    	//.rx_flow_ctrl_thresh = 122,
    };
  esp_err_t ret = ESP_FAIL;
   ret =  uart_param_config(RS485_UART_NUM, &uart_config);
     if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS485","uart_param_config failed: %s",esp_err_to_name(ret));
        return;
    }
   ret =  uart_set_pin(RS485_UART_NUM, RS485_TXD_PIN, RS485_RXD_PIN, RS485_DE_PIN, UART_PIN_NO_CHANGE);
     if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS485","uart_set_pin failed: %s",esp_err_to_name(ret));
        return;
    }

   ret =  uart_driver_install(RS485_UART_NUM, BUF_SIZE * 2 , 0, UART_QUEUE_SIZE,  &UART_RS485_queue, 0);
     if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS485","uart_driver_install failed: %s",esp_err_to_name(ret));
        return;
    }
   
    UART_RS485_CONFIG.uart_queue = UART_RS485_queue;
    uart_set_mode(RS485_UART_NUM, UART_MODE_RS485_HALF_DUPLEX);
     //Install UART driver, and get the queue.
  
     gpio_set_direction(RS485_RE_PIN, GPIO_MODE_OUTPUT);
     gpio_set_direction(RS485_DE_PIN, GPIO_MODE_OUTPUT);

     gpio_set_level(RS485_RE_PIN, 1);
     gpio_set_level(RS485_DE_PIN, 0);
     
    BaseType_t task_ret = xTaskCreate(uart_event_task, "RS485_UART_TASK", 3048, &UART_RS485_CONFIG, 4,  &UART_TASK_HANDLE);
    if (task_ret != pdPASS){
    ESP_LOGE("INIT_UART_RS485","Failed to create UART task");
    uart_driver_delete(RS485_UART_NUM);
    UART_RS485_queue = NULL;
    return;
  }

     RS485_ENABLE_FLAG = true;
     sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%lu",BAUD_RATE);
     sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",1);
     strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
     strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");
   
}

bool RS485_PIN_TEST(void){
        
    if(RS485_ENABLE_FLAG == false){
        ESP_LOGE("RS485_PIN_TEST","RS485 UART NOT INITIALIZED ......INITIALIZING NOW");
         INIT_UART_RS485();  
          vTaskDelay(2000 / portTICK_PERIOD_MS);
           sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE," %s","9600");
          sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS," %s","1");
          strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
          strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");
          UART_CONFIGURATION();
         }

     printf("RS485_PIN_TEST: DEVICE_LOGGER.AUTOMATION_BAUD_RATE: %lu\n", BAUD_RATE);
     printf("RS485_PIN_TEST: DEVICE_LOGGER.AUTOMATION_STOP_BITS: %d\n", 1);
     printf("RS485_PIN_TEST: DEVICE_LOGGER.AUTOMATION_DATA_BITS: %s\n", "8");
     printf("RS485_PIN_TEST: DEVICE_LOGGER.AUTOMATION_PARITY: %s\n", "NONE");
     
     UART_SEND_DATA(RS485_UART_NUM,(uint8_t*)"HEMANT_RS485" ,strlen("HEMANT_RS485") + 1);
    UART_RECIEVE_DATA( RS485_UART_NUM,strlen("HEMANT_RS485"),2000);
  return true;

}

void INIT_UART_RS232(){
	
  esp_err_t ret = ESP_FAIL;
    uart_config_t uart_config = {
		
        .baud_rate =  BAUD_RATE,//BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
		.source_clk = UART_SCLK_DEFAULT,
    };
    
     ret =  uart_param_config(RS232_UART_NUM, &uart_config);
    if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS232","uart_param_config failed: %s",esp_err_to_name(ret));
        return;
    }

    ret = uart_set_pin(RS232_UART_NUM, RS232_TXD_PIN, RS232_RXD_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS232","uart_set_pin failed: %s",esp_err_to_name(ret));
        return;
    }

       //Install UART driver, and get the queue.
    ret = uart_driver_install(RS232_UART_NUM, BUF_SIZE * 2, 0, UART_QUEUE_SIZE, &UART_RS232_queue, 0);
    if (ret != ESP_OK){
        ESP_LOGE("INIT_UART_RS232","uart_driver_install failed: %s",esp_err_to_name(ret));
        return;
    }
    
      UART_RS232_CONFIG.uart_queue = UART_RS232_queue;
   
    //Set uart pattern detect function.
   // uart_enable_pattern_det_baud_intr(RS232_UART_NUM, '+', PATTERN_CHR_NUM, 9, 0, 0);
    //Reset the pattern queue length to record at most 20 pattern positions.
   // uart_pattern_queue_reset(RS232_UART_NUM, 20);
   
     gpio_reset_pin(RS232_DTR_PIN);
     gpio_set_direction(RS232_DTR_PIN, GPIO_MODE_OUTPUT);
     gpio_set_level(RS232_DTR_PIN, 0);
     
     uart_flush(RS232_UART_NUM);
    //uart_flush(RS232_UART_NUM);
   // xQueueReset(RS232_UART_NUM);

   BaseType_t task_ret =   xTaskCreate(uart_event_task, "RS232_UART_TASK", 3048, &UART_RS232_CONFIG, 10, &UART_TASK_HANDLE); //Create a task to handler UART event from ISR
    if (task_ret != pdPASS){
    ESP_LOGE("INIT_UART_RS232","Failed to create UART task");
    uart_driver_delete(RS232_UART_NUM);
    UART_RS232_queue = NULL;
    RS232_INIT_FLAG = false;
    return;
}

   
     sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE,"%lu",BAUD_RATE);
     sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS,"%d",1);
     strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
     strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");
     RS232_INIT_FLAG = true;



      ESP_LOGI("INIT_UART_RS232","RS232 UART initialized successfully");
}

bool RS232_DATA_VALIDATE(void){

    if(RS232_INIT_FLAG == false || RS232_LAST_TIME_STAMP <=  0){ //|| gpio_get_level(RS232_DTR_PIN) == 0
        // ESP_LOGE("RS232_DATA_VALIDATE","No valid RS232 data received for    %d ||  %llu  ||  %llu seconds",RS232_TIME_SEC,CURRENT_TIME,RS232_LAST_TIME_STAMP);
        RS232_LAST_TIME_STAMP = CURRENT_TIME;
        return false;
    }

    time_t elapsed_time = CURRENT_TIME - RS232_LAST_TIME_STAMP;

     if(elapsed_time >= RS232_TIME_SEC){
        ESP_LOGE("RS232_DATA_VALIDATE","No valid RS232 data received for %llu   %d ||  %llu  ||  %llu seconds",elapsed_time,RS232_TIME_SEC,CURRENT_TIME,RS232_LAST_TIME_STAMP);
         UART_DTR_ENABLE(false);
         RS232_LAST_TIME_STAMP = 0;
        return false;

    }else{
        if(UART_DEBUG){ ESP_LOGI("RS232_DATA_VALIDATE","RS232 data received within %llu seconds",elapsed_time); }
        return true;
    }

    return false;
}

// void UART_DTR_ENABLE(bool level){   

//     uart_flush(RS232_UART_NUM);
//     vTaskDelay(10 / portTICK_PERIOD_MS);
//     xQueueReset(UART_RS232_queue);
//     vTaskDelay(100 / portTICK_PERIOD_MS);
//     gpio_set_level(RS232_DTR_PIN, level);

// }

bool RS232_PIN_TEST(void){
     
  
     if( RS232_INIT_FLAG == false){
        ESP_LOGE("RS232_PIN_TEST","RS232 UART NOT INITIALIZED ......INITIALIZING NOW");
     INIT_UART_RS232();
     vTaskDelay(2000 / portTICK_PERIOD_MS);
     sprintf(DEVICE_LOGGER.AUTOMATION_BAUD_RATE," %s","9600");
     sprintf(DEVICE_LOGGER.AUTOMATION_STOP_BITS," %s","1");
     strcpy(DEVICE_LOGGER.AUTOMATION_DATA_BITS, "8");
     strcpy(DEVICE_LOGGER.AUTOMATION_PARITY, "NONE");

     UART_CONFIGURATION();
     uart_flush(RS232_UART_NUM);
     vTaskDelay(10 / portTICK_PERIOD_MS);
     if(UART_RS232_queue) {xQueueReset(UART_RS232_queue);}
     gpio_set_level(RS232_DTR_PIN, 1);
     RS232_LAST_TIME_STAMP = CURRENT_TIME;

     }

     printf("RS232_PIN_TEST: DEVICE_LOGGER.AUTOMATION_BAUD_RATE: %lu\n", BAUD_RATE);
     printf("RS232_PIN_TEST: DEVICE_LOGGER.AUTOMATION_STOP_BITS: %d\n", 1);
     printf("RS232_PIN_TEST: DEVICE_LOGGER.AUTOMATION_DATA_BITS: %s\n", "8");
     printf("RS232_PIN_TEST: DEVICE_LOGGER.AUTOMATION_PARITY: %s\n", "NONE");

      UART_SEND_DATA(RS232_UART_NUM,(uint8_t*)"HEMANT_RS232" ,strlen("HEMANT_RS232"));  
      //  UART_RECIEVE_DATA(RS232_UART_NUM,strlen("HEMANT_RS232"),3000);
  return true;

}

void UART_DTR_ENABLE(bool level){   

    if(level == true && RS232_INIT_FLAG == false){
    
     INIT_UART_RS232();
     vTaskDelay(2000 / portTICK_PERIOD_MS);
     uart_flush(RS232_UART_NUM);
     vTaskDelay(10 / portTICK_PERIOD_MS);
      if(UART_RS232_queue) {xQueueReset(UART_RS232_queue);}
     vTaskDelay(100 / portTICK_PERIOD_MS);
     gpio_set_level(RS232_DTR_PIN, level);
     RS232_LAST_TIME_STAMP = CURRENT_TIME;

    }else if(level == true && RS232_INIT_FLAG == true){ 

     uart_flush(RS232_UART_NUM);
     vTaskDelay(10 / portTICK_PERIOD_MS);
     if(UART_RS232_queue) {xQueueReset(UART_RS232_queue);}
     vTaskDelay(100 / portTICK_PERIOD_MS);
     gpio_set_level(RS232_DTR_PIN, level);
     RS232_LAST_TIME_STAMP = CURRENT_TIME;
    }else if(level == false && RS232_INIT_FLAG == true){
     
        RS232_INIT_FLAG = false;

       gpio_set_level(RS232_DTR_PIN, level);
       uart_flush(RS232_UART_NUM);
      vTaskDelay(10 / portTICK_PERIOD_MS);
      if(UART_RS232_queue) {xQueueReset(UART_RS232_queue);}

      vTaskDelay(500 / portTICK_PERIOD_MS);
     
       if (UART_TASK_HANDLE != NULL){
             vTaskDelete(UART_TASK_HANDLE);
             UART_TASK_HANDLE = NULL;
            }

      /// DESTROY UART CALL CLEAR ALL EVENT
      uart_driver_delete(RS232_UART_NUM);
      UART_RS232_queue = NULL;
       RS232_LAST_TIME_STAMP = CURRENT_TIME;

      ESP_LOGI("UART_DTR_ENABLE","DEINIT_UART_RS232 RS232 UART deinitialized");


    }else if(level == false && RS232_INIT_FLAG == false){
         RS232_LAST_TIME_STAMP = CURRENT_TIME;
       ESP_LOGE("UART_DTR_ENABLE","FAIED TO DISCOUNT RS232 UART ALREADY deinitialized");
        
    }else{   
           ESP_LOGE("UART_DTR_ENABLE","UNKNOW UART METHOD");
          }

}



void UART_CONFIGURATION(){

    if(RS232_UART_NUM != RS485_UART_NUM && RS485_ENABLE_FLAG == true){ 

//	uint32_t UART_CONFIG_BAUD_RATE = (uint32_t)atoi(DEVICE_LOGGER.AUTOMATION_BAUD_RATE);
	BAUD_RATE_CONFIG(RS485_UART_NUM,(uint32_t)atoi(DEVICE_LOGGER.AUTOMATION_BAUD_RATE));
    vTaskDelay(500 / portTICK_PERIOD_MS);
    //uint8_t UART_CONFIG_STOP_BIT = (uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_STOP_BITS);
	STOP_BIT_CONFIG(RS485_UART_NUM,(uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_STOP_BITS));
	vTaskDelay(500 / portTICK_PERIOD_MS);
	//uint8_t UART_CONFIG_DATA_BIT=(uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_DATA_BITS);
	
	DATA_BIT_CONFIG(RS485_UART_NUM,(uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_DATA_BITS));
   	vTaskDelay(500 / portTICK_PERIOD_MS);
    PARITY_BIT_CONFIG(RS485_UART_NUM,DEVICE_LOGGER.AUTOMATION_PARITY);
      
}

    if(RS232_UART_NUM != RS485_UART_NUM && RS232_INIT_FLAG == true){ 

     	vTaskDelay(500 / portTICK_PERIOD_MS);
    	BAUD_RATE_CONFIG(RS232_UART_NUM,(uint32_t)atoi(DEVICE_LOGGER.AUTOMATION_BAUD_RATE));
        vTaskDelay(500 / portTICK_PERIOD_MS);
    	STOP_BIT_CONFIG(RS232_UART_NUM,(uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_STOP_BITS));
        vTaskDelay(500 / portTICK_PERIOD_MS);
    	DATA_BIT_CONFIG(RS232_UART_NUM,(uint8_t)atoi(DEVICE_LOGGER.AUTOMATION_DATA_BITS));
        vTaskDelay(500 / portTICK_PERIOD_MS);
    	PARITY_BIT_CONFIG(RS232_UART_NUM,DEVICE_LOGGER.AUTOMATION_PARITY);
    
    }

    }







static SemaphoreHandle_t dcn_rtu_lock;
static bool dcn_rtu_ready;
esp_err_t DCN_RS485_BusInit(void) {
    if(!dcn_rtu_lock) dcn_rtu_lock=xSemaphoreCreateMutex();
    return dcn_rtu_lock?ESP_OK:ESP_ERR_NO_MEM;
}
static uint16_t DCN_RTU_CRC(const uint8_t *bytes,size_t length) {
    uint16_t crc=0xffff;
    for(size_t i=0;i<length;i++){
        crc^=bytes[i];
        for(int j=0;j<8;j++) crc=(crc&1)?(crc>>1)^0xa001:crc>>1;
    }
    return crc;
}
esp_err_t DCN_RS485_ReadRegisters(uint8_t address,uint8_t function,uint16_t start,uint16_t count,uint16_t *registers,uint32_t baud,uint8_t parity,uint8_t stop_bits) {
   
    if(!registers||address<1||address>247||(function!=3&&function!=4)||  count<1||count>125||(uint32_t)start+count>65536||baud<1200||baud>115200|| parity>2||(stop_bits!=1&&stop_bits!=2)) return ESP_ERR_INVALID_ARG;
    
    /* Called only via the new single slave polling task; initialize once.
       No raw RS485 test/legacy UART init is invoked in the pump build. */

    if(!dcn_rtu_lock) return ESP_ERR_INVALID_STATE;
    if(xSemaphoreTake(dcn_rtu_lock,pdMS_TO_TICKS(1200))!=pdTRUE) return ESP_ERR_TIMEOUT;
    esp_err_t ret=ESP_FAIL;
    uart_config_t cfg={
        .baud_rate=baud,
        .data_bits=UART_DATA_8_BITS,
        .parity=parity==1?UART_PARITY_EVEN:parity==2?UART_PARITY_ODD:UART_PARITY_DISABLE,
        .stop_bits=stop_bits==2?UART_STOP_BITS_2:UART_STOP_BITS_1,
        .flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
 
        if(!dcn_rtu_ready) {
        if(uart_is_driver_installed(RS485_UART_NUM)) {ret=ESP_ERR_INVALID_STATE;goto done;}
        if((ret=uart_param_config(RS485_UART_NUM,&cfg))!=ESP_OK)goto done;
        if((ret=uart_set_pin(RS485_UART_NUM,RS485_TXD_PIN,RS485_RXD_PIN,RS485_DE_PIN,UART_PIN_NO_CHANGE))!=ESP_OK)goto done;
        if((ret=gpio_set_direction(RS485_RE_PIN,GPIO_MODE_OUTPUT))!=ESP_OK)goto done;
        if((ret=gpio_set_level(RS485_RE_PIN,0))!=ESP_OK)goto done;
        if((ret=uart_driver_install(RS485_UART_NUM,512,0,0,NULL,0))!=ESP_OK)goto done;
        if((ret=uart_set_mode(RS485_UART_NUM,UART_MODE_RS485_HALF_DUPLEX))!=ESP_OK) {
            uart_driver_delete(RS485_UART_NUM);goto done;
        }
        dcn_rtu_ready=true;
    } else {
        if((ret=uart_param_config(RS485_UART_NUM,&cfg))!=ESP_OK)goto done;
        if((ret=uart_set_mode(RS485_UART_NUM,UART_MODE_RS485_HALF_DUPLEX))!=ESP_OK)goto done;
    }
    /* At least 3.5 character times of silence, even at lowest baud. */
    vTaskDelay(pdMS_TO_TICKS((44000u+baud-1)/baud+2)+1);
    uart_flush_input(RS485_UART_NUM);
    uint8_t frame[8]={address,function,start>>8,start&255,count>>8,count&255,0,0};
    uint16_t crc=DCN_RTU_CRC(frame,6);frame[6]=crc&255;frame[7]=crc>>8;
    if(uart_write_bytes(RS485_UART_NUM,frame,sizeof(frame))!=(int)sizeof(frame)) {ret=ESP_FAIL;goto done;}
    if((ret=uart_wait_tx_done(RS485_UART_NUM,pdMS_TO_TICKS(250)))!=ESP_OK)goto done;
    uint8_t reply[255];
    size_t n=0,want=3;
    int64_t deadline=esp_timer_get_time()+1200000;
    while(n<want && esp_timer_get_time()<deadline) {
        int got=uart_read_bytes(RS485_UART_NUM,reply+n,want-n,pdMS_TO_TICKS(40)+1);
        if(got<0){ret=ESP_FAIL;goto done;}
        n+=got;
        if(n==3 && want==3) {
            if(reply[0]!=address){ret=ESP_ERR_INVALID_RESPONSE;goto done;}
            if(reply[1]==(function|0x80)){want=5;}
            else if(reply[1]!=function||reply[2]!=count*2){ret=ESP_ERR_INVALID_RESPONSE;goto done;}
            else want=5+count*2;
        }
    }
    if(n!=want){ret=ESP_ERR_TIMEOUT;goto done;}
    if(DCN_RTU_CRC(reply,n-2)!=((uint16_t)reply[n-2]|((uint16_t)reply[n-1]<<8))) {
        ret=ESP_ERR_INVALID_CRC;goto done;
    }
    if(reply[1]!=(uint8_t)function){ret=ESP_ERR_INVALID_RESPONSE;goto done;}
    for(unsigned i=0;i<count;i++)registers[i]=((uint16_t)reply[3+2*i]<<8)|reply[4+2*i];
    ret=ESP_OK;
done:
    xSemaphoreGive(dcn_rtu_lock);return ret;
}
