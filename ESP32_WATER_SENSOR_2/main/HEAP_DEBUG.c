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
//#include "CUSTUM_EVENT.h"
//#include <WIFI_CONFIGURATION.h>
//#include <HTTP_SERVER.h>
//#include <CUSTUM_NVS_CONFIGURATION.h>

#include "HEAP_DEBUG.h"

// HEAP DEBUG
#define TAG_MEMORY "DCN_MEMORY"
uint64_t FREE_HEAP_VAR = 0;
#include "esp_heap_caps.h" 
//stack
//#define configCHECK_FOR_STACK_OVERFLOW 1




//#include "esp_heap_trace.h"
//#include "esp_wifi_types_generic.h"
//#include "arch/sys_arch.h"


//#define NUM_RECORDS 100
// heap_trace_record_t trace_record[NUM_RECORDS];
 
 /*void PrintTaskInfo() {
	 
    char taskListBuffer[1024];  // Buffer to store task list output
    char runtimeStatsBuffer[1024]; // Buffer for runtime statistics

     //printf("\n========================================\n");
     //printf("        FreeRTOS Task Debug Info        \n");
     //printf("========================================\n");

    // Fetch and print task list (State, Priority, Stack, Task Number)
     //printf("\n[ Task List Information ]\n");
     //printf("Task Name\tState\tPriority\tStackLeft\tTaskNum\n");
   // vTaskList(taskListBuffer);
   //  //printf("%s\n", taskListBuffer);

    // Fetch and print runtime stats (Task execution time)
     //printf("\n[ Task Execution Statistics ]\n");
     //printf("Task Name\t\tExec Time (Ticks)\tPercentage\n");
    vTaskGetRunTimeStats(runtimeStatsBuffer);
     //printf("%s\n", runtimeStatsBuffer);

    // Get scheduler state
     //printf("\n[ Scheduler State ]\n");
    switch (xTaskGetSchedulerState()) {
        case taskSCHEDULER_NOT_STARTED:
             //printf("Scheduler Not Started\n");
            break;
        case taskSCHEDULER_RUNNING:
             //printf("Scheduler Running\n");
            break;
        case taskSCHEDULER_SUSPENDED:
             //printf("Scheduler Suspended\n");
            break;
        default:
             //printf("Unknown Scheduler State\n");
    }

    // Get total number of tasks
     //printf("\n[ System Info ]\n");
     //printf("Total Tasks: %d\n", uxTaskGetNumberOfTasks());
     //printf("Free Heap Size: %d bytes\n", xPortGetFreeHeapSize());

     //printf("\n========================================\n");

}*/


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

/*void DeleteAndRecreateTask(){

	  
      if(PIDProfileTaskHandle != NULL  ){ /// READY STATE 
      
       eTaskState taskState = eTaskGetState(PIDProfileTaskHandle);
	     
        if (taskState != eDeleted && taskState  != 1 ){ 
			
            vTaskDelay(pdMS_TO_TICKS(5));  
             //printf("Task State Before S: %d\n", taskState);
            
            vTaskSuspend(PIDProfileTaskHandle); 
            
            taskState = eTaskGetState(PIDProfileTaskHandle); 
             //printf("Task State After Suspend: %d\n", taskState);
            
            if (taskState != eRunning){ 
				// Only delete if it's not running
                 //printf("Deleting Task..eRunning) .\n");
                vTaskDelay(pdMS_TO_TICKS(5));
                
               if (PIDProfileTaskHandle != NULL){ 
                vTaskDelete(PIDProfileTaskHandle);
                PIDProfileTaskHandle = NULL;
                }
          
            }else{
				
				 vTaskDelay(pdMS_TO_TICKS(5));
				
				if (PIDProfileTaskHandle != NULL) {
                vTaskDelete(PIDProfileTaskHandle);
                PIDProfileTaskHandle = NULL;
                }
                
			     }
        }
        
        

        PIDProfileTaskHandle = NULL; // Reset handle after deletion
    }


  
}*/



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

#define TAG_MEMORY "DCN_MEMORY"

void HEAP_STACK_MEMORY_PRINT1(const char *FUNCTION_NAME){
    if (!HEAP_DEBUG) {
        return;
    }

    const char *function = (FUNCTION_NAME != NULL) ?
                           FUNCTION_NAME : "UNKNOWN";

    /* Stack monitoring */
    UBaseType_t stack_remaining = uxTaskGetStackHighWaterMark(NULL);

    /* Default heap */
    size_t free_heap = esp_get_free_heap_size();
    size_t largest_block =
        heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
    size_t minimum_heap =
        heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT);

    /* Internal RAM heap */
    size_t free_internal =
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t largest_internal =
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    size_t minimum_internal =
        heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);

    ESP_LOGW(TAG_MEMORY,"\n========== MEMORY REPORT: %s ==========", function);

    ESP_LOGW(TAG_MEMORY, "STACK remaining (minimum-ever): %u bytes",(unsigned int)stack_remaining);
    ESP_LOGW(TAG_MEMORY,"DEFAULT HEAP: Free=%zu bytes (%.2f KB) | Largest=%zu bytes (%.2f KB) | Minimum-ever=%zu bytes (%.2f KB)",
             free_heap, free_heap / 1024.0f,
             largest_block, largest_block / 1024.0f,
             minimum_heap, minimum_heap / 1024.0f);

    ESP_LOGW(TAG_MEMORY,
             "INTERNAL RAM: Free=%zu bytes (%.2f KB) | Largest=%zu bytes (%.2f KB) | Minimum-ever=%zu bytes (%.2f KB)",
             free_internal, free_internal / 1024.0f,
             largest_internal, largest_internal / 1024.0f,
             minimum_internal, minimum_internal / 1024.0f);

    ESP_LOGW(TAG_MEMORY,"==============================================");
}

void HEAP_STACK_MEMORY_PRINT2(const char* FUNCTION_NAME){
	
	 if(HEAP_DEBUG){
		 
		ESP_LOGW("DCN_MEMORY", "---------------------%s--------------- \n", FUNCTION_NAME );
	    ESP_LOGW("DCN_MEMORY", "STACK: %u",uxTaskGetStackHighWaterMark(NULL));
        ESP_LOGW("DCN_MEMORY ","HEAP:  %lu %.2f KB ",esp_get_free_heap_size(),(esp_get_free_heap_size() / 1024.0f) );
        ESP_LOGW("DCN_MEMORY", "Largest free block: %u bytes",  heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT));
        ESP_LOGW("DCN_MEMORY", "Lowest ever free heap: %u bytes",  heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT));
     
      //  multi_heap_info_t info;
     //   memset(&info, 0, sizeof(info)); 
     //   heap_caps_get_info(&info, MALLOC_CAP_DEFAULT);
      
       // ESP_LOGW("HEAP BLOCK","TOTAL Free: %u bytes \n Largest block: %u bytes \n   MIN free %u bytes\n",info.total_free_bytes, info.largest_free_block,info.minimum_free_bytes);
        //ESP_LOGW("HEAP BLOCK","TOTAL BLOCK: %u  \n  Allocated blocks: %u  \n Free blocks: %u  Bytes \n in use: %u\n",info.total_blocks ,info.allocated_blocks,info.free_blocks,info.total_allocated_bytes);
        //  heap_caps_print_heap_info(MALLOC_CAP_DEFAULT);

   
/*     if(!heap_caps_check_integrity(MALLOC_CAP_DEFAULT, true)) {
         ESP_LOGE("HEAP", "Heap corruption detected");
      }else{
          ESP_LOGW("DCN_MEMORY", "Heap is OK ");
        }
        
        if(!heap_caps_check_integrity_all( true)) {
          ESP_LOGE("HDCN_MEMORY", "ALL CAPACITY FLAG CHECK Heap corruption detected");
      }else{
         ESP_LOGW("DCN_MEMORY", "ALL CAPACITY FLAG CHECK Heap is OK");
        }
        */
       
       // heap_caps_dump(MALLOC_CAP_DEFAULT);
        
       // heap_caps_dump_all();
        
         ESP_LOGW("DCN_MEMORY", "------------------------------------------------------------------------------\n" );
        
        }
        
}

  /*
  if(PRINT_DEBUG){
	  
    if(MODBUS_TASK_HANDLE){
    print_task_info(MODBUS_TASK_HANDLE, "SELECT_CONNECTION_TYPE");
    }
    
    if(PIDProfileTaskHandle){
    print_task_info(PIDProfileTaskHandle, "PIDProfileTaskHandle");
    }
    
    if(MQTT_TASK_HANDLE){
    print_task_info(MQTT_TASK_HANDLE, "MQTT_TASK_HANDLE");
    }
   }//PRINT_DEBUG*/

     /* if(PIDProfileTaskHandle){
		  
	    if (eTaskGetState(PIDProfileTaskHandle) == eSuspended){
			 ESP_LOGW("WDT_DOG_TASK", "Resuming MODBUS task");
             vTaskResume(PIDProfileTaskHandle);
          }
           
        }
           
       if(MODBUS_TASK_HANDLE){
		   
        if (eTaskGetState(MODBUS_TASK_HANDLE) == eSuspended){
            ESP_LOGW("WDT_DOG_TASK", "Resuming MODBUS task");
            vTaskResume(MODBUS_TASK_HANDLE);
             
               }
         }
         
        if(MQTT_TASK_HANDLE){
       
        if(eTaskGetState(MQTT_TASK_HANDLE) == eSuspended){
            ESP_LOGW("WDT_DOG_TASK", "Resuming MODBUS task");
            vTaskResume(MQTT_TASK_HANDLE);
             
              }
          }*/




 