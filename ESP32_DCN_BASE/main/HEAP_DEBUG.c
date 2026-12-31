/*
 * HEAP_DEBUG.c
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


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"

#include "GLOBAL_VARIABLE.h"

#include "BOARD_CONFIG.h"
#include "HEAP_DEBUG.h"

// HEAP DEBUG
#define TAG_MEMORY "DCN_MEMORY"
uint64_t FREE_HEAP_VAR = 0;
#include "esp_heap_caps.h" 


 void print_task_info(TaskHandle_t taskHandle, const char *taskName) {
	 
	 if(taskHandle == NULL){
		 return;
	 }
	 
    eTaskState state = eTaskGetState(taskHandle);
    

    ESP_LOGI("TASK INFO","Task: %s | State: ", taskName);

    switch (state) {
        case eRunning:
            ESP_LOGI("TASK INFO","RUNNING\n");
            break;
        case eReady:
            ESP_LOGI("TASK INFO","READY\n");
            break;
        case eBlocked:
            ESP_LOGI("TASK INFO","BLOCKED (Waiting for Event/Semaphore/Delay)\n");
            break;
        case eSuspended:
            ESP_LOGI("TASK INFO","SUSPENDED (Manually Paused)\n");
            break;
        case eDeleted:
            ESP_LOGI("TASK INFO","DELETED (Not Cleaned Up Yet)\n");
            break;
        default:
            ESP_LOGI("TASK INFO","UNKNOWN STATE\n");
            break;
    }

}


// MALLOC_CAP_DEFAULT: memory available to normal malloc() allocations.
// MALLOC_CAP_8BIT: byte-addressable memory, important for strings, JSON, buffers and structures.
// MALLOC_CAP_INTERNAL: internal RAM.
// MALLOC_CAP_DMA: RAM suitable for DMA operations.
// MALLOC_CAP_32BIT: memory suitable for 32-bit aligned access.
static void HEAP_CAPABILITY_PRINT(const char *name, uint32_t caps)
{
    size_t total = heap_caps_get_total_size(caps);
    size_t free_size = heap_caps_get_free_size(caps);
    size_t largest = heap_caps_get_largest_free_block(caps);
    size_t minimum = heap_caps_get_minimum_free_size(caps);

    ESP_LOGW(TAG_MEMORY,
             "%s | Total: %zu | Free: %zu (%.2f KB) | Largest: %zu (%.2f KB) | Min-ever: %zu (%.2f KB)",
             name,
             total,
             free_size, free_size / 1024.0f,
             largest, largest / 1024.0f,
             minimum, minimum / 1024.0f);
}

void HEAP_STACK_MEMORY_PRINT(const char *FUNCTION_NAME)
{
    if (!HEAP_DEBUG) {
        return;
    }
    const char *function =(FUNCTION_NAME != NULL) ? FUNCTION_NAME : "UNKNOWN";
    UBaseType_t stack_remaining =uxTaskGetStackHighWaterMark(NULL);

    ESP_LOGW(TAG_MEMORY,"\n========== MEMORY REPORT: %s ==========",function);
    ESP_LOGW(TAG_MEMORY,"STACK minimum-ever remaining: %u bytes",(unsigned int)stack_remaining);

    HEAP_CAPABILITY_PRINT("DEFAULT", MALLOC_CAP_DEFAULT);

    HEAP_CAPABILITY_PRINT("8BIT", MALLOC_CAP_8BIT);

    HEAP_CAPABILITY_PRINT("INTERNAL", MALLOC_CAP_INTERNAL);

    HEAP_CAPABILITY_PRINT("DMA", MALLOC_CAP_DMA);

    HEAP_CAPABILITY_PRINT("32BIT", MALLOC_CAP_32BIT);

    HEAP_CAPABILITY_PRINT("RTC", MALLOC_CAP_RTCRAM);

    ESP_LOGW(TAG_MEMORY,"==============================================\n");
}

#define LARGE_BLOCK 1024

static bool IN_PSRAM(size_t SIZE) {
    return heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) >= SIZE;
}

bool MEMORY_OK(size_t SIZE, const char *WHO) {
    if (SIZE <= LARGE_BLOCK || IN_PSRAM(SIZE)) {
        return true;
    }
    size_t LARGEST = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    size_t FREE = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (LARGEST >= SIZE && FREE >= SIZE + BOARD_MEMORY_RESERVE) {
        return true;
    }
    ESP_LOGE(TAG_MEMORY, "%s: no memory for %u bytes. Free %u, largest block %u, reserve %u", WHO, (unsigned)SIZE, (unsigned)FREE,
             (unsigned)LARGEST, BOARD_MEMORY_RESERVE);
    return false;
}

void *MEMORY_GET_FOR(size_t SIZE, const char *WHO) {
    void *P = NULL;
    if (SIZE == 0 || !MEMORY_OK(SIZE, WHO)) {
        return NULL;
    }
    if (SIZE > LARGE_BLOCK && IN_PSRAM(SIZE)) {
        P = heap_caps_calloc(1, SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (P == NULL) {
        P = calloc(1, SIZE);
    }
    if (P == NULL) {
        ESP_LOGE(TAG_MEMORY, "%s: no memory for %u bytes", WHO, (unsigned)SIZE);
    }
    return P;
}
