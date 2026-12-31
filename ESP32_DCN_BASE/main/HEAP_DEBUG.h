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
#include <stdbool.h>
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

/* CHANGE 2026-12-28: one function for all allocations.
 * REASON: a large block must not take the memory that WiFi and TLS need.
 *
 * The block is filled with 0. NULL: no memory, logged with the name of the function. Release it with free().
 * Above 1 KB it is taken from PSRAM when there is one, else only if BOARD_MEMORY_RESERVE stays free inside. */
#define MEMORY_GET(SIZE) MEMORY_GET_FOR((SIZE), __func__)
void *MEMORY_GET_FOR(size_t SIZE, const char *WHO);
bool MEMORY_OK(size_t SIZE, const char *WHO);      // would a block of this size be given?

 void print_task_info(TaskHandle_t taskHandle, const char *taskName);
#endif /* MAIN_HEAP_DEBUG_H_ */
