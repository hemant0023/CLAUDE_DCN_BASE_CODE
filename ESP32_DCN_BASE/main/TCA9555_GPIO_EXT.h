/*
 * TCA9555_GPIO_EXT.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_TCA9555_GPIO_EXT_H_
#define MAIN_TCA9555_GPIO_EXT_H_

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

#include "GLOBAL_VARIABLE.h"
#include "BOARD_CONFIG.h"               // TCA9555_FEEDBACK_GPIO

extern SemaphoreHandle_t TCA9555_isr_semaphore ;
#define TCA9555_MAX_PIN          16
#define TCA9555_ADDR 0x20 // A0, A1, A2 to GND. 0x21 to 0x27 for a second module: water setting EXPANDER_ADDRESS
#define TCA9555_REG_INPUT_0     0x00
#define TCA9555_REG_INPUT_1     0x01
#define TCA9555_REG_OUTPUT_0    0x02
#define TCA9555_REG_OUTPUT_1    0x03
#define TCA9555_Polarity_Inversion_Port_0          0x04
#define TCA9555_Polarity_Inversion_Port_1          0x05
#define TCA9555_REG_CONFIG_0    0x06
#define TCA9555_REG_CONFIG_1    0x07


/* 1 = the signal is active when the TCA9555 pin is low */
#define TCA_INPUT_ACTIVE_LOW    1   /* contact to ground + external pull-up */
#define TCA_RELAY_ACTIVE_LOW    1
#define TCA_LED_ACTIVE_LOW      0
#define TCA_ALARM_ACTIVE_LOW    1
typedef enum {
    C1 = 1, C2, C3, C4, C5, C6, C7, C8,
    C9, C10, C11, C12, C13, C14, C15, C16
} TCA_PIN_t;

typedef enum
{
    FUNC_NONE = 0,

    FUNC_FIRE,
    FUNC_DISASTER,
    FUNC_TEST,
    FUNC_EMERGENCY_STOP,
    FUNC_ACKNOWLEDGE,
    
    FUNC_SPARE,
    FUNC_SENSOR,
    
    FUNC_SENSOR_1,
    FUNC_SENSOR_2,
    FUNC_SENSOR_3,
    FUNC_SENSOR_4,
    
    FUNC_SENSOR_ALARM_LED,
    FUNC_LED_OUTPUT,
    OUTPUT,
    INPUT,
    FUNC_EXT_GPIO

} IO_FUNCTION;


typedef enum
{
    PIN_NOT_USED = 0,
    PIN_INPUT,
    PIN_OUTPUT,
    PIN_INPUT_OUTPUT

} PIN_MODE;

typedef enum {

    INPUT_TYPE_NONE = 0,

    /* Momentary button */
    INPUT_TYPE_PUSH_BUTTON,

    /* Maintained ON/OFF switch */
    INPUT_TYPE_TOGGLE_SWITCH,

    /* Emergency stop */
    INPUT_TYPE_ESTOP,

    /* Sensor with continuous state */
    INPUT_TYPE_LEVEL_SENSOR,

    /* Generic digital sensor */
    INPUT_TYPE_DIGITAL_SENSOR

} INPUT_TYPE;


typedef enum {

    TRIGGER_NONE = 0,

    TRIGGER_ON_RISING_EDGE,
    TRIGGER_ON_FALLING_EDGE,
    TRIGGER_ON_ANY_EDGE,

    TRIGGER_WHILE_HIGH,
    TRIGGER_WHILE_LOW

} TRIGGER_MODE;

typedef struct{
	
    uint8_t     PIN_NO;                 // C1-C16

    bool        ENABLED;                // Enable/Disable pin

    PIN_MODE    MODE;                   // Input/Output/InputOutput

    IO_FUNCTION FUNCTION;               // Fire/Test/Sensor/LED...
    
       /* NEW */
    INPUT_TYPE INPUT_TYPE;

    /* NEW */
    TRIGGER_MODE TRIGGER_MODE;
    
     uint32_t DEBOUNCE_MS;

    char        PIN_NAME[32];           // "Fire Key"

    char        CUSTOM_NAME[32];        // User-defined name

    bool        DEFAULT_LEVEL;          // Default output state

    bool        CURRENT_LEVEL;          // Current input/output state

    bool        PREVIOUS_LEVEL;         // Previous input state

    bool        INTERRUPT_ENABLE;       // Generate events

    bool        INVERT_LOGIC;           // Active Low/High
    
    bool        EDGE_DETECTED;

} TCA9555_PIN_CONFIG;

typedef struct{
	
    bool     INITIALIZED;
    uint16_t DELAY_TIME;
    uint8_t  CONFIG0;
    uint8_t  CONFIG1;

    uint8_t INPUT0;
    uint8_t INPUT1;

    uint8_t OUTPUT0;
    uint8_t OUTPUT1;
    
    uint8_t  POLARITY0;
    uint8_t  POLARITY1;
    
    uint8_t LAST_INPUT0;
    uint8_t LAST_INPUT1;
    
    bool DEVICE_ONLINE;
    bool    INTERRUPT_PENDING;
    uint32_t LAST_INTERRUPT_TIME;
    bool TCA9555_INTERRUPT_PIN_ISR_FLAG;
     uint32_t TCA_ISR_TOTAL_COUNT;
    uint32_t TCA_ISR_ERROR_COUNT;
   uint32_t TCA_ISR_SUCCESS_COUNT;
    uint8_t DEVICE_ADDRESS;
    uint32_t ERROR_COUNT;
   uint32_t  TCA_ISR_COUNT;
   
    TCA9555_PIN_CONFIG PIN[TCA9555_MAX_PIN];


} TCA9555_RUNTIME;


extern TCA9555_RUNTIME TCA;
bool TCA9555_Lock(void);
void TCA9555_Unlock(void);
void TCA9555_Verify_POLARITY();
void    TCA9555_Verify_output();
void   TCA9555_Verify_Config();
esp_err_t TCA9555_VERIFY_ALL();
void    TCA9555_DefaultConfig();
esp_err_t   TCA9555_Init();
int TCA9555_CheckChanges();
esp_err_t TCA9555_ReadInputs(void);
void SYSTEM_TCA9555();
esp_err_t TCA9555_WITE_OUTPUT(uint8_t pin,bool level);
esp_err_t TCA9555_PIN_TO_INPUT(uint8_t PIN);
esp_err_t TCA9555_PIN_TO_OUTPUT(uint8_t PIN); /* an unused pin becomes an output, switched off */
//extern SemaphoreHandle_t TCA9555_isr_semaphore;
int TCA_get_pin_from_string(const char *pin_str);
void TCA9555_PrintPinConfiguration(void);
 bool TCA9555_READ_INPUT_PIN(uint8_t pin);
 bool TCA9555_READ_OUTPUT_PIN(uint8_t pin);
#endif /* MAIN_TCA9555_GPIO_EXT_H_ */
