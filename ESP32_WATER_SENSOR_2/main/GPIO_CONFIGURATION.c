#include "PUMP_BOARD.h"
#include "PUMP_CONTROL.h"
/*
 * GPIO_CONFIGURATION.c
 *
 *  Created on: 21-Aug-2026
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


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"

//#include "I2C_CONFIGURATION.h"
//#include "RTC_CONFIGURATION.h"
//#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
#include <RTC_CONFIGURATION.h>
//#include <WIFI_CONFIGURATION.h>
//#include <HTTP_SERVER.h>
//#include <CUSTUM_NVS_CONFIGURATION.h>
//#include "SIREN_SYSTEM.h"
//#include "TCA9555_GPIO_EXT.h"
//#include "DCN_CONFIGURATION.h"
#include <GPIO_CONFIGURATION.h>
bool WIFI_RESET_BUTTON_DIASBLE_FLAG  =  true;
///GPIO///////
#include "hal/gpio_types.h"
#include "driver/gpio.h"

#include "esp_timer.h"
#include <time.h>
#include <sys/time.h>



bool IN_PIN_1_FEEDBACK_BUTTON = false;
bool IN_PIN_2_FEEDBACK_BUTTON = false;
bool IN_PIN_3_FEEDBACK_BUTTON = false;
bool IN_PIN_4_FEEDBACK_BUTTON = false;
	  		
//const gpio_num_t OUT_PINS[] = { OUT_PIN_1, OUT_PIN_2, OUT_PIN_3, OUT_PIN_4, OUT_PIN_5 ,OUT_PIN_6,OUT_PIN_7};

 void IRAM_ATTR INPUT_BUTTON_1_isr_handler(void* arg){

	if(gpio_get_level(IN_PIN_1) == 0){
       IN_PIN_1_FEEDBACK_BUTTON  = true;
       }

}

 int GPIO_READ_LEVEL_PIN(gpio_num_t GPIO_PIN){

    return gpio_get_level(GPIO_PIN);
	
	
	
	
}



void GPIO_PIN_INIT(){
	
     /*gpio_config_t io_conf_out = {
		.pin_bit_mask = (1ULL << OUT_PIN_1) |
                        (1ULL << OUT_PIN_2) |
                        (1ULL << OUT_PIN_3) |
                        (1ULL << OUT_PIN_4) |
                        (1ULL << OUT_PIN_5) |
                        (1ULL << OUT_PIN_6) |
                        (1ULL << OUT_PIN_7) |
                      //(1ULL << OUT_PIN_8),
                    
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
     };gpio_config(&io_conf_out);*/
   
/*   
      for(int i = 0; i < sizeof(OUT_PINS)/sizeof(OUT_PINS[0]); i++){
	  gpio_set_level(OUT_PINS[i], GPIO_LEVEL_LOW); 
   }
  
    gpio_set_level(OUT_PIN_1, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_2, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_3, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_4, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_5, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_6, GPIO_LEVEL_LOW);
    gpio_set_level(OUT_PIN_7, GPIO_LEVEL_LOW); */
   

    
  /*  gpio_config_t hotter_fb_conf = {
        .pin_bit_mask = (1ULL << ),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE // Trigger on button press (LOW)
    };
    
    gpio_config(&hotter_fb_conf);
    gpio_install_isr_service(ESP_INTR_FLAG_DEFAULT);  // Default ISR service
    gpio_isr_handler_add(HOOTER_FEEDBACK_GPIO, hotter_feedback_isr_handler, NULL);
  */
 
// 2. Create a bit mask containing all 4 GPIO pins


// 4. Apply configuration to the chosen pins

 gpio_config_t io_conf_out = {
		.pin_bit_mask = GPIO_OUTPUT_PIN_SEL,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
     };gpio_config(&io_conf_out);

    // gpio_set_level(GPIO_DTR,   0);
    // 5. Drive all 4 GPIO pins HIGH
     gpio_set_level(LED_OUTPUT_BOOT, 0);
    // gpio_set_level(GPIO_LED_2, 0);
    // gpio_set_level(GPIO_LED_3, 0);
    // gpio_set_level(GPIO_LED_4, 0);
    
   

    
//     gpio_config_t io_conf_in = {
//         .pin_bit_mask = 1ULL << IN_PIN_1, //|(1ULL << IN_PIN_2
//         .mode = GPIO_MODE_INPUT,
//         .pull_up_en =   GPIO_PULLUP_ENABLE,      // Not supported on GPIO34–39
//         .pull_down_en = GPIO_PULLDOWN_DISABLE,      
//         .intr_type = GPIO_INTR_DISABLE
//    };
//       gpio_config(&io_conf_in);



}

 void GPIO_OUTPUT(gpio_num_t GPIO_NO , uint32_t level ){

//    // gpio_reset_pin(GPIO_NO);
     //gpio_set_direction(GPIO_NO, level);     
       gpio_set_level(GPIO_NO, level);

 }

   
   void IN_PIN_1_FEEDBACK_BUTTON_FUNCTION(int current_state)
{
    static uint64_t press_start_time = 0;
    static bool button_prev_state = false;

    uint64_t now = esp_timer_get_time();
 
  //  ESP_LOGW("BUTTON", "State: %d Prev: %d", current_state, button_prev_state);
   
    // Detect press
    if (current_state && !button_prev_state)
    {
        press_start_time = now;
        ESP_LOGW("BUTTON", "Pressed");
    }

    // While holding (optional debug)
    if (current_state && button_prev_state)
    {
        uint64_t duration = now - press_start_time;
        if (duration > 15000000){
			press_start_time  = 0;
			button_prev_state  = false;
	        ESP_LOGW("BUTTON", "State: %d Prev: %d", current_state, button_prev_state);
	        ESP_LOGE("BUTTON", "Holding ERROR  %llu ms", duration / 1000);
	        WIFI_RESET_BUTTON_DIASBLE_FLAG = true;
		 }
         
        ESP_LOGW("BUTTON", "Holding: %llu ms", duration / 1000);
    }
    

    // Detect release
    if (!current_state && button_prev_state)
    {
        uint64_t press_duration = now - press_start_time;

        ESP_LOGE("BUTTON", "Released: %llu ms", press_duration / 1000);

        if (press_duration >= 5000000)
        {
            ESP_LOGE("BUTTON", "Long Press  WiFi fallback");

            esp_event_post_to(
                main_event_handle,
                MAIN_EVENT_BASE,
                AP_STA_WIFI_FALLBACK,
                NULL,
                0,
                portMAX_DELAY
            );
        }
        else if (press_duration > 100000) // 100ms debounce
        {
            ESP_LOGE("BUTTON", "Short Press → Restart");

             PUMP_BOARD_Inhibit();
             PUMP_ACTIVITY_LOG("RESET_REQUEST","LOCAL","Physical reset button");
             vTaskDelay(pdMS_TO_TICKS(300));
             (void)PUMP_SYSTEM_FlushLogs(1500);
             esp_restart();
        }
    }

    button_prev_state = current_state;
    

}


