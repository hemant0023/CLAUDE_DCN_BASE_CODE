/*
 * HEAP_DEBUG.h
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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifndef MAIN_HEAP_DEBUG_H_
#define MAIN_HEAP_DEBUG_H_
extern uint64_t FREE_HEAP_VAR;
void HEAP_STACK_MEMORY_PRINT(const char* FUNCTION_NAME);
 void print_task_info(TaskHandle_t taskHandle, const char *taskName);
#endif /* MAIN_HEAP_DEBUG_H_ */
