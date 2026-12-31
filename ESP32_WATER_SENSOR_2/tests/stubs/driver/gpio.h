#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef int gpio_num_t;
#define GPIO_NUM_MAX 49
#define GPIO_NUM_42 42
#define GPIO_NUM_38 38
#define GPIO_NUM_39 39
#define GPIO_IS_VALID_GPIO(n) ((n)>=0&&(n)<49)
#define GPIO_IS_VALID_OUTPUT_GPIO(n) GPIO_IS_VALID_GPIO(n)
enum {GPIO_MODE_OUTPUT,GPIO_MODE_INPUT,GPIO_INTR_DISABLE,GPIO_INTR_ANYEDGE,GPIO_INTR_NEGEDGE,GPIO_PULLUP_ENABLE,GPIO_PULLUP_DISABLE,GPIO_PULLDOWN_ENABLE,GPIO_PULLDOWN_DISABLE};
typedef struct {uint64_t pin_bit_mask; int mode,intr_type,pull_up_en,pull_down_en;} gpio_config_t;
esp_err_t gpio_config(const gpio_config_t*);
esp_err_t gpio_set_level(int,int);
esp_err_t gpio_set_direction(int,int);
int gpio_get_level(int);
esp_err_t gpio_install_isr_service(int);
esp_err_t gpio_isr_handler_add(int,void(*)(void*),void*);
esp_err_t gpio_isr_handler_remove(int);
#define GPIO_NUM_8 8
#define GPIO_NUM_9 9
#define GPIO_NUM_17 17
#define GPIO_NUM_18 18
