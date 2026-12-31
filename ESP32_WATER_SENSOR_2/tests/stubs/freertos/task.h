#pragma once
#include "FreeRTOS.h"
int xTaskCreate(void (*)(void*),const char*,unsigned,void*,unsigned,TaskHandle_t*);
int xTaskCreatePinnedToCore(void (*)(void*),const char*,unsigned,void*,unsigned,TaskHandle_t*,int);
void vTaskDelay(TickType_t);
void vTaskDelete(TaskHandle_t);
