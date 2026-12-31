/*
 * GPIO_CONFIGURATION.h
 *
 *  Created on: 21-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_GPIO_CONFIGURATION_H_
#define MAIN_GPIO_CONFIGURATION_H_

#define ESP_INTR_FLAG_DEFAULT 0
void GPIO_PIN_INIT();

#include "hal/gpio_types.h"
#include "driver/gpio.h"

#include "GLOBAL_VARIABLE.h"


/// INPUT/OUTPUT
#define OUT_PIN_1     GPIO_NUM_25 
#define OUT_PIN_2     GPIO_NUM_33 
#define OUT_PIN_3     GPIO_NUM_32 

// Input pin ONLY 
    // GPIOs 34 to 39 are GPIs – input only pins. These pins don’t have internal pull-up or pull-down resistors. 
   // They can’t be used as outputs, so use these pins only as inputs:
   
#define IN_PIN_1      GPIO_NUM_34     //#INPUT_ONLY
#define IN_PIN_2      GPIO_NUM_35     //#INPUT_ONLY
#define IN_PIN_3      GPIO_NUM_36     //#INPUT_ONLY
#define IN_PIN_4      GPIO_NUM_39     //#INPUT_ONLY


#define OUT_PIN_4     GPIO_NUM_4
#define OUT_PIN_5     GPIO_NUM_15 //#LOW DURING FLASHING BOOT ( strapped GPIOs)
#define OUT_PIN_6     GPIO_NUM_2  //#LOW DURING FLASHING BOOT ( strapped GPIOs)
#define OUT_PIN_7     GPIO_NUM_19

//#define OUT_PIN_8     GPIO_NUM_23 // allocated to TCA9555_FEEDBACK_GPIO
//#define OUT_PIN_9    GPIO_NUM_0 //#LOW DURING FLASHING BOOT ( strapped GPIOs)
//#define OUT_PIN_10    GPIO_NUM_12  //#boot fails if pulled high, strapping pin( strapped GPIOs)


#define GPIO_LEVEL_LOW    1
#define GPIO_LEVEL_HIGH   0


// ESP32 WRROM 

// #define LED_OUTPUT_WIFI_STA  GPIO_NUM_13
// #define LED_OUTPUT_WIFI_AP   GPIO_NUM_13
// #define LED_OUTPUT_BOOT      GPIO_NUM_27
// #define LED_OUTPUT_BLUTOOTH  GPIO_NUM_14
// #define LED_OUTPUT_RS232     GPIO_NUM_26
//#define  RS232_OUTPUT_DTR     0

//  ESP32 S3 WRROM


// #define ESP32_S3_PINOUT_ENABLE

#ifdef ESP32_S3_PINOUT_ENABLE

  #define LED_OUTPUT_WIFI_STA  NONE
  #define LED_OUTPUT_WIFI_AP   NONE
  #define LED_OUTPUT_BOOT      GPIO_NUM_40
  #define LED_OUTPUT_BLUTOOTH  NONE
  #define LED_OUTPUT_RS232     NONE
  #define LED_OUTPUT_SYSTEM_STATUS NONE

  // #define TCA9555_FEEDBACK_GPIO   GPIO_NUM_42


 
    // #define SD_PIN_NUM_MISO GPIO_NUM_13
    // #define SD_PIN_NUM_MOSI GPIO_NUM_11
    // #define SD_PIN_NUM_CLK  GPIO_NUM_12
    // #define SD_PIN_NUM_CS   GPIO_NUM_10
    
    //#define I2C_MASTER_SDA GPIO_NUM_38
    //#define I2C_MASTER_SCL GPIO_NUM_39

    // #define RS485_TXD_PIN    GPIO_NUM_17
    // #define RS485_RXD_PIN    GPIO_NUM_18
    // #define RS485_UART_NUM    UART_NUM_2
    // #define RS485_DE_PIN     GPIO_NUM_9  //GPIO_NUM_18
    // #define RS485_RE_PIN     GPIO_NUM_8  // NOT USE 

    // #define RS232_TXD_PIN    GPIO_NUM_1
    // #define RS232_RXD_PIN    GPIO_NUM_2
    // #define RS232_UART_NUM   UART_NUM_1
    // #define RS232_DTR_PIN    GPIO_NUM_16
    #define LED_OUTPUT_BOOT     GPIO_NUM_40
    #define GPIO_DTR            GPIO_NUM_16
 //  #define GPIO_OUTPUT_PIN_SEL     (1ULL << GPIO_DTR) 
                                    
 #define GPIO_OUTPUT_PIN_SEL  ( \
               (1ULL << GPIO_DTR) | \
               (1ULL << LED_OUTPUT_BOOT) \
)
#else

    // #define PIN_NUM_MISO  GPIO_NUM_27
    // #define PIN_NUM_MOSI  GPIO_NUM_13
    // #define PIN_NUM_CLK   GPIO_NUM_14
    // #define PIN_NUM_CS    GPIO_NUM_26

    // #define I2C_MASTER_SDA 21
    // #define I2C_MASTER_SCL 22
    // #define TCA9555_FEEDBACK_GPIO   GPIO_NUM_23

    // #define RS485_TXD_PIN    GPIO_NUM_17
    // #define RS485_RXD_PIN    GPIO_NUM_16
    // #define RS485_UART_NUM    UART_NUM_2

    // #define RS485_DE_PIN     GPIO_NUM_4  //GPIO_NUM_18
    // #define RS485_RE_PIN     GPIO_NUM_5  // NOT USE 

    // #define RS232_TXD_PIN    GPIO_NUM_32
    // #define RS232_RXD_PIN    GPIO_NUM_33
    // #define RS232_UART_NUM   UART_NUM_1
    // #define RS232_DTR_PIN    GPIO_NUM_26

  #define LED_OUTPUT_BOOT      GPIO_NUM_25
   #define GPIO_OUTPUT_PIN_SEL  (1ULL << LED_OUTPUT_BOOT)  
  // // 1. Define the 4 GPIO pins you want to use
  // #define GPIO_LED_1  GPIO_NUM_26  //   DTR 
  // #define GPIO_LED_2  GPIO_NUM_27  //   MAIN 
  // #define GPIO_LED_3  GPIO_NUM_13  //  WIFIF
  // #define GPIO_LED_4  GPIO_NUM_14  //  BLE
  // #define GPIO_DTR    GPIO_NUM_26

//  #define GPIO_OUTPUT_PIN_SEL  ((1ULL << GPIO_LED_2)  | 
//                                 (1ULL << GPIO_LED_3) | 
//                                 (1ULL << GPIO_LED_4) | 
//                                (1ULL << GPIO_DTR))


#endif


/*#define TXD_PIN    GPIO_NUM_17
#define RXD_PIN    GPIO_NUM_16
#define DE_PIN     GPIO_NUM_18
#define RE_PIN     GPIO_NUM_5*/

//HSPI 20000KHZ
/*#define PIN_NUM_MISO  GPIO_NUM_27
#define PIN_NUM_MOSI  GPIO_NUM_13
#define PIN_NUM_CLK   GPIO_NUM_14
#define PIN_NUM_CS    GPIO_NUM_26

#define TCA9555_FEEDBACK_GPIO   GPIO_NUM_23  

#define PIN_NUM_MISO GPIO_NUM_19
#define PIN_NUM_MOSI GPIO_NUM_23
#define PIN_NUM_CLK  GPIO_NUM_18
#define PIN_NUM_CS   GPIO_NUM_5

#define RS485_TXD_PIN    GPIO_NUM_17
#define RS485_RXD_PIN    GPIO_NUM_16
#define RS485_UART_NUM       UART_NUM_2
#define RS485_DE_PIN     GPIO_NUM_4  //GPIO_NUM_18
#define RS485_RE_PIN     GPIO_NUM_5  // NOT USE 

#define RS232_TXD_PIN    GPIO_NUM_32
#define RS232_RXD_PIN    GPIO_NUM_33
#define RS232_UART_NUM         UART_NUM_1
#define RS232_DTR_PIN     GPIO_NUM_26



*/


void GPIO_OUTPUT(gpio_num_t GPIO_NO , uint32_t level );
extern bool WIFI_RESET_BUTTON_DIASBLE_FLAG ;
int GPIO_READ_LEVEL_PIN(gpio_num_t GPIO_PIN);
void IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(int current_state);
#endif /* MAIN_GPIO_CONFIGURATION_H_ */
