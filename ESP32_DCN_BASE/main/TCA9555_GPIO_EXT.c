#include "ACTIVITY_LOG.h"
/*
 * TCA9555_GPIO_EXT.c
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

#include "GLOBAL_VARIABLE.h"

#include "I2C_CONFIGURATION.h"
#include "RTC_CONFIGURATION.h"
#include "TCA9555_GPIO_EXT.h"
#include "IO_PINS.h"
#include "PUMP_CONTROL.h"
#include "freertos/semphr.h"

#include <GPIO_CONFIGURATION.h>

///GPIO///////
#include "hal/gpio_types.h"
#include "esp_attr.h"
#include "driver/gpio.h"

/* CHANGE 2026-12-29: these lines only with the debug setting TCA_DEBUG. Errors are always shown.
 * REASON: Czarai wants TCA as a line of the debug settings. */
#define TCA_LOGI(...) do { if (TCA_DEBUG) { ESP_LOGI(__VA_ARGS__); } } while (0)
#define TCA_LOGW(...) do { if (TCA_DEBUG) { ESP_LOGW(__VA_ARGS__); } } while (0)


// &
// Bitwise AND — read or mask bits
// A result bit is 1 only when both input bits are 1.
// Example: 1010 & 1100 = 1000
// |
// Bitwise OR — set a bit
// A result bit is 1 when either input bit is 1.
// Example: 1010 | 0100 = 1110
// ~
// Bitwise NOT — invert every bit
// Every 0 becomes 1, and every 1 becomes 0.
// Example: ~0000 0100 begins with ...1111 1011 in a 32-bit unsigned representation.
// <<
// Left shift — create a bit mask
// 1U << 3 produces 0000 1000 in the low eight bits, which is 0x08.
// >>
// Right shift — move a target bit to bit 0
// 1010 0000 >> 5 produces 0000 0101. AND with 1 extracts the original bit 5.


SemaphoreHandle_t TCA9555_isr_semaphore = NULL;
TCA9555_RUNTIME TCA = {0};
static SemaphoreHandle_t tca_mutex;
bool TCA9555_Lock(void) { return tca_mutex && xSemaphoreTakeRecursive(tca_mutex,pdMS_TO_TICKS(250))==pdTRUE; }
void TCA9555_Unlock(void) { xSemaphoreGiveRecursive(tca_mutex); }


void TCA9555_DefaultConfig(void) {
    /* CHANGE 2026-12-29: the address is a value, the water settings can change it.
     * REASON: the board DCN_ESP32 V1.0 has its own chip at 0x20, so a second module needs another address. */
    TCA.DEVICE_ADDRESS = TCA9555_ADDR;
    const char *names[16]={"S1_2FT","S2_3FT","S3_4FT","S4_5FT","MANUAL",
        "M1_SWITCH","M2_SWITCH","M3_SWITCH","M1_RELAY","M2_RELAY","M3_RELAY",
        "WIFI_AP","UPLINK_STA","SYSTEM_BOOT","ALARM","AUTO"};
    for(int i=0;i<16;i++) {
        bool input=i<8||i==15;
        TCA.PIN[i]=(TCA9555_PIN_CONFIG){.PIN_NO=i+1,.ENABLED=true,
            .MODE=input?PIN_INPUT:PIN_OUTPUT,.FUNCTION=input?FUNC_SENSOR:(i<11?OUTPUT:FUNC_LED_OUTPUT),
            .INPUT_TYPE=input?(i<4?INPUT_TYPE_LEVEL_SENSOR:INPUT_TYPE_TOGGLE_SWITCH):INPUT_TYPE_NONE,
            .TRIGGER_MODE=input?TRIGGER_ON_ANY_EDGE:TRIGGER_NONE,.DEBOUNCE_MS=100,
            .DEFAULT_LEVEL=false,.INTERRUPT_ENABLE=false,
            .INVERT_LOGIC=input?TCA_INPUT_ACTIVE_LOW:(i<11?TCA_RELAY_ACTIVE_LOW:
                          (i==14?TCA_ALARM_ACTIVE_LOW:TCA_LED_ACTIVE_LOW))};
        snprintf(TCA.PIN[i].PIN_NAME,sizeof(TCA.PIN[i].PIN_NAME),"C%d",i+1);
        snprintf(TCA.PIN[i].CUSTOM_NAME,sizeof(TCA.PIN[i].CUSTOM_NAME),"%s",names[i]);
    }
}


int TCA_get_pin_from_string(const char *pin_str){
	
    if (pin_str == NULL) return -1;

    if (pin_str[0] != 'C') return -1;

    int num = atoi(&pin_str[1]);

    if (num < 1 || num > 16) return -1;

    return num;
}


void TCA9555_soft_reset(){
	   

    // force known state
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_0, 0xFF); // all input
    vTaskDelay(TCA.DELAY_TIME / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_1, 0xFF);
    vTaskDelay(TCA.DELAY_TIME / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_0, 0xFF);
    vTaskDelay(TCA.DELAY_TIME / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_1, 0xFF);
    vTaskDelay(TCA.DELAY_TIME / portTICK_PERIOD_MS);

    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_0, 0x00);
    vTaskDelay(TCA.DELAY_TIME / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_0, 0x00);
}

void TCA9555_Verify_POLARITY(){
	
	if( TCA.INITIALIZED   !=  true){
		 ESP_LOGW("TCA9555_Verify_POLARITY","TCA.INITIALIZED FAILED");
		return;
	}
	
	uint8_t reg;
	   vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
	 err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_0, &reg, 1);
	    if(err == ESP_OK && reg!=TCA.POLARITY0){
			 ESP_LOGE("TCA9555_VERIFY_POLARITY","POLARITY0 CORRUPTED");
     ESP_LOGW("TCA9555_VERIFY_POLARITY","OUT0=%02X Expected=%02X",reg,TCA.POLARITY0);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_0, TCA.POLARITY0);
    }
     vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
   reg =0X00;
   err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_1,  &reg, 1);
      if(err == ESP_OK && reg!=TCA.POLARITY1){
		    ESP_LOGE("TCA9555_VERIFY_POLARITY","POLARITY1 CORRUPTED");
    ESP_LOGW("TCA9555_VERIFY_POLARITY","OUT1=%02X Expected=%02X",reg,TCA.POLARITY1);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_Polarity_Inversion_Port_1, TCA.POLARITY1);
    }
}	
	
void TCA9555_Verify_Config(void){
	
	if( TCA.INITIALIZED   !=  true){
		 ESP_LOGW("TCA9555_Verify_Config","TCA.INITIALIZED FAILED");
		return;
	}
	
    uint8_t reg;
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_0, &reg, 1);
    if(err == ESP_OK && reg!=TCA.CONFIG0){
		  ESP_LOGE("TCA9555_VERIFY_CONFIG","CONFIG0 CORRUPTED");
      ESP_LOGW("TCA9555_VERIFY_OUTPUT","CONFIG0=%02X Expected=%02X",reg,TCA.CONFIG0);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_0, TCA.CONFIG0);
    }
   reg =0X00;
   
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);

    err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_1, &reg, 1);
    if(err == ESP_OK &&reg!=TCA.CONFIG1){
        ESP_LOGE("TCA9555_VERIFY_CONFIG","CONFIG1 CORRUPTED");
              ESP_LOGW("TCA9555_VERIFY_OUTPUT","CONFIG1=%02X Expected=%02X",reg,TCA.CONFIG1);
        vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
        I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_CONFIG_1, TCA.CONFIG1);
    }
    
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    TCA9555_Verify_POLARITY();
  
}
void TCA9555_Verify_output(void){
	
	if (!TCA.INITIALIZED ){
	    ESP_LOGW("TCA9555_Verify_output", "TCA9555_IC_INIT_SUCCESS_FLAG ERROR ");
        return ;
    }
	
	uint8_t reg;
	   vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
	  err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_0, &reg, 1);
	    if(err == ESP_OK && reg!=TCA.OUTPUT0){
			 ESP_LOGE("TCA9555_VERIFY_OUTPUT","OUTPUT0 CORRUPTED");
     ESP_LOGW("TCA9555_VERIFY_OUTPUT","OUT0=%02X Expected=%02X",reg,TCA.OUTPUT0);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_0, TCA.OUTPUT0);
    }
   reg =0X00;
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    
    err = I2C__read(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_1,  &reg, 1);
      if(err == ESP_OK && reg!=TCA.OUTPUT1){
		    ESP_LOGE("TCA9555_VERIFY_OUTPUT","OUTPUT1 CORRUPTED");
    ESP_LOGW("TCA9555_VERIFY_OUTPUT","OUT1=%02X Expected=%02X",reg,TCA.OUTPUT1);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_1, TCA.OUTPUT1);
    }


}	
	

void TCA9555_GenerateConfig(void){
	
    TCA.CONFIG0=0x00;
    TCA.CONFIG1=0x00;

    for(int i=0;i<TCA9555_MAX_PIN;i++){
		
        if(!TCA.PIN[i].ENABLED)
            continue;

        if(TCA.PIN[i].MODE==PIN_INPUT || TCA.PIN[i].MODE==PIN_INPUT_OUTPUT){
			
            if(i<8){ 
                TCA.CONFIG0|=(1<<i);
             }else{
                TCA.CONFIG1|=(1<<(i-8));
             }
        }
    }
}


esp_err_t TCA9555_VERIFY_ALL(){

    if(TCA.INITIALIZED){
         TCA9555_Verify_Config();  
         TCA9555_Verify_output();
         TCA9555_Verify_POLARITY();
     }

       return ESP_OK;
}

esp_err_t TCA9555_ReadInputs(void) {
    if(!TCA9555_Lock()) return ESP_ERR_TIMEOUT;
    uint8_t val[2];
    esp_err_t r=TCA.INITIALIZED?I2C__read(TCA.DEVICE_ADDRESS,TCA9555_REG_INPUT_0,val,2):ESP_ERR_INVALID_STATE;
    if(r==ESP_OK) {
        TCA.LAST_INPUT0=TCA.INPUT0;TCA.LAST_INPUT1=TCA.INPUT1;
        TCA.INPUT0=val[0];TCA.INPUT1=val[1];TCA.DEVICE_ONLINE=true;
    } else {TCA.ERROR_COUNT++;TCA.DEVICE_ONLINE=false;}
    TCA9555_Unlock();return r;
}


bool TCA9555_READ_INPUT_PIN(uint8_t pin){

    if(pin<1 || pin>16){
     return false;
    }
       
bool level;

    if(pin<=8){
          level = (TCA.INPUT0>>(pin-1))   & 1;
    }else{
          level =  (TCA.INPUT1>>(pin-9))  & 1;
    }

       if (TCA.PIN[pin - 1].INVERT_LOGIC) {  /// pin serial wise 
        level = !level;
    }

      return level;
}

void TCA9555_LOAD_DEFAULT_INPPUT(void){
	
    TCA.INPUT0=0XFF;
    TCA.INPUT0=0XFF;

     for(uint8_t i = 0; i < TCA9555_MAX_PIN; i++){

    
        if(!TCA.PIN[i].ENABLED){ continue; }
    
        if(TCA.PIN[i].MODE != PIN_INPUT){continue;}
    
        /* Desired logical output */
        bool level = TCA.PIN[i].DEFAULT_LEVEL;
       
        /* Apply active LOW/HIGH configuration */
        if(TCA.PIN[i].INVERT_LOGIC){
            level = !level;
        }

        TCA.PIN[i].PREVIOUS_LEVEL = level;
        TCA.PIN[i].CURRENT_LEVEL =  level;
    }
        
  }


esp_err_t TCA9555_WITE_OUTPUT(uint8_t pin, bool level) {
    if(pin<1||pin>16) return ESP_ERR_INVALID_ARG;
    if(!TCA9555_Lock()) return ESP_ERR_TIMEOUT;
    esp_err_t r=ESP_ERR_INVALID_STATE;
    if(TCA.INITIALIZED&&TCA.PIN[pin-1].ENABLED&&TCA.PIN[pin-1].MODE==PIN_OUTPUT) {
        uint8_t *shadow=pin<=8?&TCA.OUTPUT0:&TCA.OUTPUT1;
        uint8_t mask=1u<<((pin-1)%8);
        uint8_t next=(level!=TCA.PIN[pin-1].INVERT_LOGIC)?(*shadow|mask):(*shadow&~mask);
        r=I2C_write(TCA.DEVICE_ADDRESS,pin<=8?TCA9555_REG_OUTPUT_0:TCA9555_REG_OUTPUT_1,next);
        if(r==ESP_OK) {*shadow=next;TCA.PIN[pin-1].CURRENT_LEVEL=level;}
        else {
            /* Unknown write outcome: prohibit subsequent whole-port writes
               with stale shadow, including unrelated network LEDs. */
            TCA.INITIALIZED=false;TCA.DEVICE_ONLINE=false;TCA.ERROR_COUNT++;
            ACTIVITY_LOG("IO_ERROR","SYSTEM","TCA9555 output write failed");
        }
    }
    TCA9555_Unlock();return r;
}


/* CHANGE 2026-12-29: new. REASON: an alarm of a slave can use a pin that no setting made an output.
 * The latch gets the level "off" before the pin drives, so nothing switches for a moment. */
esp_err_t TCA9555_PIN_TO_OUTPUT(uint8_t PIN) {
    if (PIN < 1 || PIN > 16) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!TCA9555_Lock()) {
        return ESP_ERR_TIMEOUT;
    }
    TCA9555_PIN_CONFIG *P = &TCA.PIN[PIN - 1];
    PIN_MODE OLD = P->MODE;
    P->ENABLED = true;
    P->MODE = PIN_OUTPUT;
    P->FUNCTION = OUTPUT;
    esp_err_t r = TCA9555_WITE_OUTPUT(PIN, false);
    if (r == ESP_OK) {
        TCA9555_GenerateConfig();
        r = I2C_write(TCA.DEVICE_ADDRESS, PIN <= 8 ? 6 : 7, PIN <= 8 ? TCA.CONFIG0 : TCA.CONFIG1);
    }
    if (r != ESP_OK) {
        P->MODE = OLD;
    }
    TCA9555_Unlock();
    return r;
}

/* CHANGE 2026-12-30: an output can become an input again while the device runs.
 * REASON: a logic program can be changed or deleted at any time, see LOGIC_IO.c. */
esp_err_t TCA9555_PIN_TO_INPUT(uint8_t PIN) {
    if (PIN < 1 || PIN > 16) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!TCA9555_Lock()) {
        return ESP_ERR_TIMEOUT;
    }
    TCA9555_PIN_CONFIG *P = &TCA.PIN[PIN - 1];
    P->ENABLED = true;
    P->MODE = PIN_INPUT;
    P->FUNCTION = INPUT;
    P->INPUT_TYPE = INPUT_TYPE_DIGITAL_SENSOR;
    TCA9555_GenerateConfig();
    esp_err_t r = I2C_write(TCA.DEVICE_ADDRESS, PIN <= 8 ? 6 : 7, PIN <= 8 ? TCA.CONFIG0 : TCA.CONFIG1);
    TCA9555_Unlock();
    return r;
}

bool TCA9555_READ_OUTPUT_PIN(uint8_t pin){

    if (pin < 1 || pin > 16) {
        return false;
    }

    bool level;

    if (pin <= 8U) {
        level = (TCA.OUTPUT0 >> (pin - 1)) & 1;
    } 
    else {
        level = (TCA.OUTPUT1 >> (pin - 9)) & 1;
    }

    // Convert physical level back to logical level
    if (TCA.PIN[pin - 1].INVERT_LOGIC) {    /// pin serial wise 
        level = !level;
    }

    return level;
}


void TCA9555_LoadDefaultOutputs(void){
	
    TCA.OUTPUT0=0X00;
    TCA.OUTPUT1=0X00;

     for(uint8_t i = 0; i < TCA9555_MAX_PIN; i++){


        if(!TCA.PIN[i].ENABLED){ continue; }
          

        if(TCA.PIN[i].MODE != PIN_OUTPUT){continue;}
    
        /* Desired logical output */
        bool level = TCA.PIN[i].DEFAULT_LEVEL;
       
        /* Apply active LOW/HIGH configuration */
        if(TCA.PIN[i].INVERT_LOGIC){
            level = !level;
        }

        TCA.PIN[i].PREVIOUS_LEVEL = level;
        TCA.PIN[i].CURRENT_LEVEL =  level;

        if(i < 8U){

            if(level){
                TCA.OUTPUT0 |= (1U << i);
            }else{
                TCA.OUTPUT0 &= ~(1U << i);
                }
       
            }else{
            if(level){
                TCA.OUTPUT1 |= (1U << (i-8U));
            }else{
                TCA.OUTPUT1 &= ~(1U << (i-8U));
                }
        }
    }
    
    TCA_LOGI("TCA9555_OUTPUT_DEFAULT", "REG_OUTPUT_0 = 0x%X | 0x%X | 0x%X", TCA.DEVICE_ADDRESS , TCA9555_REG_OUTPUT_0 , TCA.OUTPUT0);    
    TCA_LOGI("TCA9555_OUTPUT_DEFAULT", "REG_OUTPUT_1 = 0x%X | 0x%X | 0x%X", TCA.DEVICE_ADDRESS , TCA9555_REG_OUTPUT_1 , TCA.OUTPUT1);  
      
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_0, TCA.OUTPUT0);
    vTaskDelay(TCA.DELAY_TIME  / portTICK_PERIOD_MS);
    I2C_write(TCA.DEVICE_ADDRESS, TCA9555_REG_OUTPUT_1, TCA.OUTPUT1);

    
}


esp_err_t TCA9555_Init(void) {

    if(!TCA9555_Lock()) return ESP_ERR_TIMEOUT;
    esp_err_t r=ESP_OK;
    TCA.INITIALIZED=false;
     TCA.DEVICE_ONLINE=false;
    TCA.DELAY_TIME=0;
    TCA9555_GenerateConfig();

    TCA.POLARITY0=0;
    TCA.POLARITY1=0;
    TCA.OUTPUT0=0xff;
    TCA.OUTPUT1=0xff;

    for(int i=0;i<16;i++) if(TCA.PIN[i].MODE==PIN_OUTPUT){
        uint8_t *reg=i<8?&TCA.OUTPUT0:&TCA.OUTPUT1;
        uint8_t mask=1u<<(i%8);
        if(TCA.PIN[i].INVERT_LOGIC) *reg|=mask; else *reg&=~mask;
    }
    /* Gate is already disabled. Set ALL input before changing latches;
       preload relay OFF levels BEFORE enabling any output direction. */
    const uint8_t regs[]={6,7,2,3,4,5,6,7};
    const uint8_t vals[]={0xff,0xff,TCA.OUTPUT0,TCA.OUTPUT1,0,0,TCA.CONFIG0,TCA.CONFIG1};
    for(unsigned i=0;i<sizeof(regs);i++) {
        r=I2C_write(TCA.DEVICE_ADDRESS,regs[i],vals[i]);
        if(r!=ESP_OK) goto done;
    }
    for(int i=2;i<8;i++) {
        uint8_t v;
        r=I2C__read(TCA.DEVICE_ADDRESS,i,&v,1);
        if(r!=ESP_OK) goto done;
        if(v!=vals[i]) {r=ESP_FAIL;goto done;}
    }
    TCA.INITIALIZED=true;TCA.DEVICE_ONLINE=true;
done:
    TCA9555_Unlock();
    if(r!=ESP_OK) ACTIVITY_LOG("IO_ERROR","SYSTEM","TCA9555 initialisation failed");
    return r;

}


void TCA9555_SetPinMode(uint8_t pin,PIN_MODE mode, IO_FUNCTION function,bool enable ){

    TCA.PIN[pin-1].MODE =     mode;
    TCA.PIN[pin-1].FUNCTION = function;
    TCA.PIN[pin-1].ENABLED =  enable;
       
    TCA9555_GenerateConfig();
    TCA9555_Verify_Config();
    
}


const char *TCA9555_GetPinModeName(PIN_MODE mode)
{
    switch (mode)
    {
        case PIN_INPUT:
            return "PIN_INPUT";

        case PIN_OUTPUT:
            return "PIN_OUTPUT";

        case PIN_INPUT_OUTPUT:
            return "PIN_INPUT_OUTPUT";

        default:
            return "UNKNOWN_PIN_MODE";
    }
}

const char *TCA9555_GetFunctionName(IO_FUNCTION function)
{
    switch (function)
    {
        case FUNC_SPARE:
            return "FUNC_SPARE";

        case FUNC_FIRE:
            return "FUNC_FIRE";

        case FUNC_DISASTER:
            return "FUNC_DISASTER";

        case FUNC_TEST:
            return "FUNC_TEST";

        case FUNC_EMERGENCY_STOP:
            return "FUNC_EMERGENCY_STOP";

        case FUNC_ACKNOWLEDGE:
            return "FUNC_ACKNOWLEDGE";

        case FUNC_SENSOR_1:
            return "FUNC_SENSOR_1";

        case FUNC_SENSOR_2:
            return "FUNC_SENSOR_2";

        case FUNC_SENSOR_3:
            return "FUNC_SENSOR_3";

        case FUNC_LED_OUTPUT:
            return "FUNC_LED_OUTPUT";


        case FUNC_SENSOR_ALARM_LED:
            return "FUNC_SENSOR_ALARM_LED";

            
           case OUTPUT:
            return "FUNC_OUTPUT";
            
               case INPUT:
            return "FUNC_INPUT";

        default:
            return "UNKNOWN_FUNCTION";
    }
}

const char *TCA9555_GetInputTypeName(INPUT_TYPE input_type)
{
    switch (input_type)
    {
        case INPUT_TYPE_NONE:
            return "INPUT_TYPE_NONE";

        case INPUT_TYPE_PUSH_BUTTON:
            return "INPUT_TYPE_PUSH_BUTTON";

        case INPUT_TYPE_TOGGLE_SWITCH:
            return "INPUT_TYPE_TOGGLE_SWITCH";

        case INPUT_TYPE_ESTOP:
            return "INPUT_TYPE_ESTOP";

        case INPUT_TYPE_LEVEL_SENSOR:
            return "INPUT_TYPE_LEVEL_SENSOR";

        case INPUT_TYPE_DIGITAL_SENSOR:
            return "INPUT_TYPE_DIGITAL_SENSOR";

        default:
            return "UNKNOWN_INPUT_TYPE";
    }
}

const char *TCA9555_GetTriggerModeName(TRIGGER_MODE trigger_mode)
{
    switch (trigger_mode)
    {
        case TRIGGER_NONE:
            return "TRIGGER_NONE";

        case TRIGGER_ON_RISING_EDGE:
            return "TRIGGER_ON_RISING_EDGE";

        case TRIGGER_ON_FALLING_EDGE:
            return "TRIGGER_ON_FALLING_EDGE";

        case TRIGGER_ON_ANY_EDGE:
            return "TRIGGER_ON_ANY_EDGE";

        case TRIGGER_WHILE_HIGH:
            return "TRIGGER_WHILE_HIGH";

        case TRIGGER_WHILE_LOW:
            return "TRIGGER_WHILE_LOW";

        default:
            return "UNKNOWN_TRIGGER_MODE";
    }
}

void TCA9555_PrintPinConfiguration(void){

    TCA_LOGI("TCA9555_PIN_CONFIG","TCA9555 ALL PIN CONFIGURATION");
    for (uint8_t i = 0; i < TCA9555_MAX_PIN; i++){
		
        TCA9555_PIN_CONFIG *pin = &TCA.PIN[i];
        TCA_LOGI("TCA9555_PIN","-------------------- PIN C%d --------------------",pin->PIN_NO);

        TCA_LOGI("TCA9555_PIN","PIN_NO              : C%d",pin->PIN_NO);

        TCA_LOGI("TCA9555_PIN","PIN_NAME            : %s",pin->PIN_NAME);

        TCA_LOGI("TCA9555_PIN", "CUSTOM_NAME         : %s",pin->CUSTOM_NAME);

        TCA_LOGI("TCA9555_PIN", "ENABLED             : %s",pin->ENABLED ? "TRUE" : "FALSE");

        TCA_LOGI("TCA9555_PIN","MODE                : %s (%d)",TCA9555_GetPinModeName(pin->MODE),pin->MODE);

        TCA_LOGI("TCA9555_PIN","FUNCTION            : %s (%d)",TCA9555_GetFunctionName(pin->FUNCTION), pin->FUNCTION);

        TCA_LOGI("TCA9555_PIN","INPUT_TYPE          : %s (%d)",TCA9555_GetInputTypeName(pin->INPUT_TYPE),pin->INPUT_TYPE);

        TCA_LOGI("TCA9555_PIN","TRIGGER_MODE        : %s (%d)",TCA9555_GetTriggerModeName(pin->TRIGGER_MODE),pin->TRIGGER_MODE);

        TCA_LOGI("TCA9555_PIN","DEBOUNCE_MS         : %" PRIu32 " ms",pin->DEBOUNCE_MS);

        TCA_LOGI("TCA9555_PIN", "DEFAULT_LEVEL       : %d",pin->DEFAULT_LEVEL);

        TCA_LOGI("TCA9555_PIN","CURRENT_LEVEL       : %d",pin->CURRENT_LEVEL);

        TCA_LOGI("TCA9555_PIN","PREVIOUS_LEVEL      : %d",pin->PREVIOUS_LEVEL);

        TCA_LOGI("TCA9555_PIN","INTERRUPT_ENABLE    : %s",pin->INTERRUPT_ENABLE ? "TRUE" : "FALSE");

        TCA_LOGI("TCA9555_PIN","INVERT_LOGIC        : %s",pin->INVERT_LOGIC ? "TRUE" : "FALSE");

        TCA_LOGI("TCA9555_PIN", "EDGE_DETECTED       : %s",pin->EDGE_DETECTED ? "TRUE" : "FALSE");
    }

 
}


bool INUPT_TRIGGER_EDGE_BUTTON_CHECK(TCA9555_PIN_CONFIG *pin){
   
    bool previous = pin->PREVIOUS_LEVEL;
    bool current  = pin->CURRENT_LEVEL;

    switch (pin->INPUT_TYPE){

      case  INPUT_TYPE_NONE:
            return false;
		
        case INPUT_TYPE_PUSH_BUTTON:    /* Momentary push button */

            switch (pin->TRIGGER_MODE){

                case TRIGGER_ON_RISING_EDGE:
                    return (!previous && current);

                case TRIGGER_ON_FALLING_EDGE:
                    return (previous && !current);

                case TRIGGER_ON_ANY_EDGE:
                    return (previous != current);

                default:
                    return false;
            }


        case INPUT_TYPE_TOGGLE_SWITCH:  /* Maintained switch */

              return (previous != current);   /* Both ON and OFF states are meaningful */

  
        case INPUT_TYPE_ESTOP:   /* Emergency switch/button */

            return (previous != current);


        case INPUT_TYPE_DIGITAL_SENSOR:     /* Generic digital sensor */

            return (previous != current);


        default:
            return false;
    }
}


int TCA9555_CheckChanges(){
	
	if( TCA.INITIALIZED  !=  true){
		 ESP_LOGW("TCA9555 PIN CHECK","TCA.INITIALIZED FAILED");
		return -1;
	}
	
    uint16_t current;
    uint16_t previous;

    current  = ((uint16_t)TCA.INPUT1 << 8) | TCA.INPUT0 ;
    previous = ((uint16_t)TCA.LAST_INPUT1 << 8) | TCA.LAST_INPUT0;

       if(current == previous){
		 TCA_LOGW("TCA9555 PIN CHECK","CURRENT PIN == PREVIOUS PIN");
		 return -1;
	   }

    TCA.INTERRUPT_PENDING = true;
    TCA.LAST_INTERRUPT_TIME = CURRENT_TIME;

    for(uint8_t i = 0; i < TCA9555_MAX_PIN; i++){

        TCA9555_PIN_CONFIG *pin = &TCA.PIN[i];

        if(!pin->ENABLED){  continue; }
        if(pin->MODE == PIN_OUTPUT){  continue; }
        if (!pin->INTERRUPT_ENABLE) {continue;}


        bool newLevel = (current >> i) & 0x01;

        if(pin->INVERT_LOGIC){
           newLevel = !newLevel;
        }
          
        pin->EDGE_DETECTED = false;

        if(newLevel != pin->CURRENT_LEVEL){
            
            pin->PREVIOUS_LEVEL = pin->CURRENT_LEVEL;
            pin->CURRENT_LEVEL  = newLevel;
            pin->EDGE_DETECTED  = true;

            TCA_LOGW("TCA9555_CheckChanges","TCA9555 ALL INPUT PIN CHANGE CHECK :PIN_NAME :PIN_NAME: %s || CUSTOM_NAME:(%s) || PREVIOUS_LEVEL : %d -> CURRENT_LEVEL : %d \n",pin->PIN_NAME,pin->CUSTOM_NAME,pin->PREVIOUS_LEVEL,pin->CURRENT_LEVEL);

            if(INUPT_TRIGGER_EDGE_BUTTON_CHECK(pin) == false){ TCA_LOGW("TCA9555_CheckChanges","=====TCA9555 TRIGGER_EDGE STATE ERROR  PREVIOUS_LEVEL : %d -> CURRENT_LEVEL : %d ========\n",pin->PREVIOUS_LEVEL,pin->CURRENT_LEVEL);
            continue;}

       
        }
    }

 return 1;

}

void Alarm_ProcessInputs(void){

    for(uint8_t pinIndex = 0; pinIndex < TCA9555_MAX_PIN; pinIndex++){
		
        if(!TCA.PIN[pinIndex].ENABLED){continue;}
        if(TCA.PIN[pinIndex].MODE == PIN_OUTPUT){continue; }
        if(!TCA.PIN[pinIndex].INTERRUPT_ENABLE){continue; } 

        if(TCA.PIN[pinIndex].EDGE_DETECTED == false){continue;}
             
          
        TCA.PIN[pinIndex].EDGE_DETECTED = false;   /* Clear edge immediately */
         
        TCA_LOGI("Alarm_ProcessInputs","TCA9555 FINAL INPUT  :PIN_NAME: %s || CUSTOM_NAME:(%s) || PREVIOUS_LEVEL : %d -> CURRENT_LEVEL : %d", TCA.PIN[pinIndex].PIN_NAME, TCA.PIN[pinIndex].CUSTOM_NAME, TCA.PIN[pinIndex].PREVIOUS_LEVEL,TCA.PIN[pinIndex].CURRENT_LEVEL);


  }//loop

}


void TCA9555_Task(void *arg){
	
    while (1){
		
        if (xSemaphoreTake(TCA9555_isr_semaphore, portMAX_DELAY) == pdTRUE ){
              
            TCA.TCA_ISR_TOTAL_COUNT++;

         TCA_LOGW("TCA9555_Task","============ INTERRUPT OCCURRED ============\n""ISR SUCCESS COUNT = %lu ISR ERROR COUNT  = %lu ISR TOTAL COUNT   = %lu",
          TCA.TCA_ISR_SUCCESS_COUNT,
          TCA.TCA_ISR_ERROR_COUNT,
         TCA.TCA_ISR_TOTAL_COUNT);

             vTaskDelay(pdMS_TO_TICKS(5));    /* Let short glitch disappear */
            
            int int_level = gpio_get_level(TCA9555_FEEDBACK_GPIO);  
            if (int_level != 0){
                TCA_LOGW("TCA9555_Task","FALSE/ GLITCH INTERRUPT - /INT already HIGH: %d",int_level);
                 TCA.TCA_ISR_ERROR_COUNT++;
                continue;
            }

               TCA.TCA_ISR_SUCCESS_COUNT++;
               TCA.TCA9555_INTERRUPT_PIN_ISR_FLAG  = false;
               TCA_LOGW("TCA9555_Task","INTERRUPT OCCUR | INT before read = %d", int_level);
             
        
            if (TCA9555_ReadInputs() != ESP_OK){
                 TCA.ERROR_COUNT++;
                  ESP_LOGW("TCA9555_Task","==============TCA9555_READ_INPUT_FAILED :%lu ========================",TCA.ERROR_COUNT);
                  continue;
            }
    

            int_level = gpio_get_level(TCA9555_FEEDBACK_GPIO);
            TCA_LOGW("TCA9555_Task","INT after read = %d",int_level);


       if(TCA.INTERRUPT_PENDING == false){
          TCA9555_CheckChanges();
	    TCA.INTERRUPT_PENDING = false; 
	   }
         
        }//BINARY SEMAPHORE 

    }//// LOOP 
      
    
    vTaskDelete(NULL);

}


 void IRAM_ATTR TCA9555_INTERRUPT_isr_handler(void* arg){
    
    if (TCA9555_isr_semaphore == NULL){  return; }
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    TCA.TCA_ISR_COUNT++;
      TCA.TCA9555_INTERRUPT_PIN_ISR_FLAG  = true;
     xSemaphoreGiveFromISR(TCA9555_isr_semaphore, &xHigherPriorityTaskWoken);

    if (xHigherPriorityTaskWoken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
    
}


void TCA9555_GPIO_PIN_INIT(){
    if (!PINS_OK(PINS_TCA9555)) {
        return;
    }
	
    gpio_config_t io_conf = {

    .pin_bit_mask = 1ULL << TCA9555_FEEDBACK_GPIO,
    .mode = GPIO_MODE_INPUT,
    .pull_up_en = GPIO_PULLUP_ENABLE,  // external pull-up required
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_NEGEDGE      // INT is active LOW
    };

      gpio_config(&io_conf);
      gpio_install_isr_service(0);  // Default ISR service //ESP_INTR_FLAG_DEFAULT 0
      gpio_isr_handler_add(TCA9555_FEEDBACK_GPIO, TCA9555_INTERRUPT_isr_handler, NULL); //  TCA9555_INTERRUPT_isr_handler


}

void SYSTEM_TCA9555(void) {
    if(tca_mutex) return;
    tca_mutex=xSemaphoreCreateRecursiveMutex();
    if(!tca_mutex) {ESP_LOGE("TCA9555","Mutex creation failed");return;}
    memset(&TCA,0,sizeof(TCA));
    TCA9555_GPIO_PIN_INIT();
    TCA9555_DefaultConfig();
    /* CHANGE 2026-12-29: the water controller sets its pins. REASON: they are settings now. */
    PUMP_PINS_PREPARE();
    IO_PINS_PREPARE();
    if(TCA9555_Init()!=ESP_OK) {ESP_LOGE("TCA9555","Safe initialization failed");return;}
    TCA9555_ReadInputs();
    TCA9555_PrintPinConfiguration();
    /* Pump task owns input sampling. Reading both ports clears INT;
       no competing legacy alarm interrupt reader/task is started. */
}
