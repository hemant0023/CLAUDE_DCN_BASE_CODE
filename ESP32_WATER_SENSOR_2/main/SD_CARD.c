#include "PUMP_CONTROL.h"
#include "freertos/semphr.h"
/*
 * SD_CARD.c
 *
 *  Created on: 20-Aug-2026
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
#include "driver/gpio.h"
#include "driver/uart.h"

//#include <UART_CONFIGURATION.h>
#include "GLOBAL_VARIABLE.h"
#include "DCN_CONFIGURATION.h"
//#include "CUSTUM_EVENT.h"
//#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include "SD_CARD.h"
 #include "HEAP_DEBUG.h"
#include "MQTT.h"

//////////SD CARD
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include <dirent.h>

//#include <SAMPLES_CONFIGURATION.h>

#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"




sdmmc_host_t host = SDSPI_HOST_DEFAULT();
sdmmc_card_t *card = NULL;

esp_err_t MQTT_REPORT_SYNC_REQUEST_HANDLER(const char*content, int len );
esp_err_t LOG__FILE_FOLDER_SDCARD(uint8_t SLAVE_POS ,const char *DCN_MAIN_FOLDER,const  char *SLAVE_MAIN_FOLDER, const char *SUB_FOLDER_NAME, const char *FILE_NAME, const char *CREATE_DATE_TIME, const char *company_make, const char *make_model);
void LOG_CSV_REPORT_DATA_IN_SDCARD(uint8_t SLAVE_POS, time_t REPORT_TIME,time_t CURRENT_TIME_REPORT , bool force_write);
esp_err_t delete_directory(const char *path);
esp_err_t rename_file(const char *old_path,const char *old_name, const char *new_name);

bool REPORT_TRANSMISSION_STATUS_FLAG = false;
static SemaphoreHandle_t SD_CARD_MUTEX;
bool SD_CARD_Lock(void) {
    return SD_CARD_MUTEX && xSemaphoreTakeRecursive(SD_CARD_MUTEX,pdMS_TO_TICKS(500))==pdTRUE;
}
void SD_CARD_Unlock(void) { xSemaphoreGiveRecursive(SD_CARD_MUTEX); }
bool SD_CARD_INITALIZE_SUCCESS_FLAG = false;
bool FILE_WRITING_READING_FLAG      = false;
time_t CURRENT_TIME_REPORT           = 0;

 size_t   skip_header_size = 0; 	
 char     CSV_DATA[514] = {0}; 
 uint16_t CSV_DATA_LEN = 0;
 char     FILE_FOLDER_PATH[MAX_FILE_FOLDER_LEN] = {0};  

 static char line[514];
 static char path_temp[300] = {0};
char *REPORT_FOLDER_DATA_CONTENT =  NULL;

 #define FILES_PER_PAGE 5

////////////////////////////////////////////////////////////////////////////////////////////////SD CARD ////////////////////////////////////////////////////////////////////////

typedef struct{
	
    char  SLAVE_FOLDER_FILE_NAME[25];  
    char  SLAVE_FOLDER_FILE_TYPE[10];
    char  SLAVE_FOLDER_FILE_PATH[170];
    char  SLAVE_FOLDER_FILE_NEXT_TYPE[25];
    char  SLAVE_FOLDER_FILE_CREATE_DATE[25];
    char  SLAVE_FOLDER_FILE_MODIFICATION_DATE[25];
    char  SLAVE_FOLDER_FILE_COMPANY_MAKE[20];
    char  SLAVE_FOLDER_FILE_MAKE_MODEL[20];
    //char  SLAVE_FOLDER_FILE_COUNT[7];
    char  FILE_LOG_COUNT[7];
    char  FILE_SIZE_BYTES[10];
   
} SD_CARD_FOLDER_FILE_RECORD_STRUCT;
 
  SD_CARD_FOLDER_FILE_RECORD_STRUCT* FOLDER_ALLOC = NULL;
  uint8_t SLAVE_FOLDER_FILE_COUNT;

  
typedef struct{
	
	uint32_t SR_NO;
	char    DATE[16];
    char    TIME[16];
    char PARAMETER_1[22];
    char PARAMETER_2[22]; 
    char PARAMETER_3[22];
    char PARAMETER_4[22];
    char PARAMETER_5[51]; //  ref methof
    char PARAMETER_6[22];
    char PARAMETER_7[22];
    char PARAMETER_8[22];
    char PARAMETER_9[22]; // location 
    char PARAMETER_10[22];
    // char PARAMETER_11[22];
    // char PARAMETER_12[22];
    // char PARAMETER_13[22];
    // char PARAMETER_14[22];
    // char PARAMETER_15[22];
    // char PARAMETER_16[22];
   // char PARAMETER_17[22];
    
}STRCT_REPORT_PARAM;

typedef struct{
	
	uint16_t  TOTAL_LOG_COUNT;
    uint16_t  AVAILABLE_LOG_COUNT;
    uint16_t  CURRENT_LOG_COUNT;
    char      CREATED_DATE[35];
    
    uint16_t  LOG_COUNT;
    
    char      DCN_SR_NO[22];
    char      FOLDER_NAME[34];
    char      DCN_NAME[34];
    char      DCN_MAC[25];
    
    char      COMPANY_MAKE[26];
    char      MAKE_MODEL[26];
    uint8_t   DEVICE_ID;
    char      DEVICE_NAME[34];
    char      BATCH_ID[34];
    char    REPORT_TYPE[20];

    uint8_t REPORT_PAARAM_HEADER_COUNT;
    STRCT_REPORT_PARAM *REPORT_PARAM;
     
}REPORT_LOG_STRUCT;


REPORT_LOG_STRUCT REPORT_LOG;
  
  


typedef struct
{
    uint64_t TOTAL_BYTES;
    uint64_t USED_BYTES;
    uint64_t AVAILABLE_BYTES;

} SD_CARD_MEMORY_INFO_T;

SD_CARD_MEMORY_INFO_T SD_CARD_MEMORY_INFO;

esp_err_t SD_CARD_GET_MEMORY_INFO(SD_CARD_MEMORY_INFO_T *INFO){
   
    if (INFO == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    memset(INFO, 0, sizeof(*INFO));

    uint64_t TOTAL_BYTES = 0;
    uint64_t FREE_BYTES = 0;

    esp_err_t err = esp_vfs_fat_info(MOUNT_POINT,&TOTAL_BYTES,&FREE_BYTES);
    if (err != ESP_OK){
        ESP_LOGE("SD_CARD", "Failed to get SD card memory info: %s",esp_err_to_name(err));
        return err;
    }

    INFO->TOTAL_BYTES = TOTAL_BYTES ; // Convert to GB
    INFO->AVAILABLE_BYTES = FREE_BYTES ; // Convert to GB
    INFO->USED_BYTES = (TOTAL_BYTES >= FREE_BYTES)? TOTAL_BYTES - FREE_BYTES: 0;

    ESP_LOGI("SD_CARD","TOTAL: %" PRIu64 " | USED: %" PRIu64" | AVAILABLE: %" PRIu64,INFO->TOTAL_BYTES,INFO->USED_BYTES,INFO->AVAILABLE_BYTES);
    return ESP_OK;
}

 void INIT_SD_CARD_impl(void){
	  
  const char mount_point[] = MOUNT_POINT;
  uint8_t retry_count = 0;
    
    ESP_LOGI(SD_TAG, "Using SPI peripheral Initializing SD card...");
   
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        //.disk_status_check_enable
        //.use_one_fat
        .allocation_unit_size = 16 * 1024 // Must be power of 2
        
    };

   
   
 
  // sdmmc_host_t   host = SDSPI_HOST_DEFAULT();
    host.max_freq_khz = 5000; // Set SPI frequency to 5MHz
 
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = PIN_NUM_MOSI,
        .miso_io_num = PIN_NUM_MISO,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 2000,
        
    };

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = PIN_NUM_CS;
    slot_config.host_id = host.slot;

    while (retry_count < MAX_SD_CARD_RETRY_COUNT){

        err = spi_bus_initialize(host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
        if (err != ESP_OK){
            ESP_LOGE(SD_TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(err));
            retry_count++;
            vTaskDelay(SD_CARD_RETRY_DELAY_MS / portTICK_PERIOD_MS);
            continue;
        }

        ESP_LOGI(SD_TAG, "Mounting filesystem.....");
        err = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);
        if (err == ESP_OK) {
			
            ESP_LOGI(SD_TAG, "Filesystem mounted successfully!");
            SD_CARD_INITALIZE_SUCCESS_FLAG = true;
            sdmmc_card_print_info(stdout, card);
            return;
        } 

        // Error Handling
        ESP_LOGE(SD_TAG, "Failed to mount filesystem: %s", esp_err_to_name(err));
        if (err == ESP_FAIL) {
            ESP_LOGE(SD_TAG, "Filesystem mount failed. Format the card if necessary.");
        } else {
            ESP_LOGE(SD_TAG, "SD card initialization failed. Check pull-up resistors and connections.");
        }

        ESP_LOGE(SD_TAG, "Attempt %d/%d: Initializing SPI Bus", retry_count + 1, MAX_SD_CARD_RETRY_COUNT);
        retry_count++;
        vTaskDelay(SD_CARD_RETRY_DELAY_MS / portTICK_PERIOD_MS);
        spi_bus_free(host.slot);
    }

    ESP_LOGE(SD_TAG, "SD card initialization failed after %d attempts. Giving up.", MAX_SD_CARD_RETRY_COUNT);
    SD_CARD_INITALIZE_SUCCESS_FLAG = false;
    SD_CARD_GET_MEMORY_INFO(&SD_CARD_MEMORY_INFO); // Get memory info even if initialization failed
    
}






 void HANDLE_SD_CARD_ERROR_impl(void){
	  
   
    ESP_LOGE("HANDLE_SD_CARD_ERROR", "Unmounting and reinitializing SD card...");

      if (!SD_CARD_INITALIZE_SUCCESS_FLAG || !card) { INIT_SD_CARD(); return; }
      err = esp_vfs_fat_sdcard_unmount(MOUNT_POINT, card);// Unmount SD card
      if (err == ESP_OK) {
            ESP_LOGI(SD_TAG, "Filesystem Unmounting successfully!");
            SD_CARD_INITALIZE_SUCCESS_FLAG = false;
        } 
   // sdmmc_host_t host = SDSPI_HOST_DEFAULT();  // Corrected initialization

    spi_bus_free(host.slot);
    vTaskDelay(SD_CARD_RETRY_DELAY_MS / portTICK_PERIOD_MS);
    INIT_SD_CARD(); // Reinitialize SD card
    
} 
 char* get_file_extension(const char *path){
	 
     char *dot = strrchr(path, '.');
    if (!dot || dot == path) return ""; // No extension found
    return dot + 1; // Skip the '.'
    
    
}


 void trim_spaces(char *str)
{
    char *start;
    char *end;

    if (str == NULL) {
        return;
    }

    start = str;

    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n'){
        start++;
    }

    if (start != str){
        memmove(str, start, strlen(start) + 1);
    }

    if (*str == '\0') {
        return;
    }

    end = str + strlen(str) - 1;

    while (end >= str && (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) {
        *end = '\0';
        end--;
    }
}


// void trim_spaces(char *str){
  
//     char *start = str;
//     char *end;

   
//     while (*start == ' ' ) start++;
//     end = start + strlen(start) - 1;
//     while (end > start && *end == ' ') end--;
  
//     *(end + 1) = '\0';

//     if (start != str){
//         memmove(str, start, end - start + 2);
//     }
// }


char* sanitize_filename(const char *filename){

    static char  sanitized[MAX_FILE_FOLDER_LEN];  
    strncpy(sanitized, filename, sizeof(sanitized) - 1);
    sanitized[sizeof(sanitized) - 1] = '\0';

    char *ptr = sanitized;
    while (*ptr){
        if (strchr("/\\:*?\"<>|,", *ptr)){
            *ptr = '_';
        }
        ptr++;
    }
    
    return sanitized;
}

void SANITIZE_COMMA(char *str){
	  
    char *src = str;
    char *dst = str;
    
    while (*src) {

         if (*src == ',') {
            *dst = '-';
            src++;
        } else {
            *dst = *src++;
        }
        dst++;
    }
    *dst = '\0';
}


int hex_to_dec(char hex){

    if (hex >= '0' && hex <= '9') {
        return hex - '0';
    } else if (hex >= 'A' && hex <= 'F') {
        return hex - 'A' + 10;
    } else if (hex >= 'a' && hex <= 'f') {
        return hex - 'a' + 10;
    }
    return 0;
}

void url_decode(char *str){
	  
    char *src = str;
    char *dst = str;
    
    while (*src) {
		if (*src == '%' && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            *dst = (char)((hex_to_dec(src[1]) << 4) + hex_to_dec(src[2]));
            src += 3;
        } else if (*src == '+') {
            *dst = ' ';
            src++;
        } else {
            *dst = *src++;
        }
        dst++;
    }
    *dst = '\0';
}

bool file_exists(const char *path) {
	
    struct stat st;
    return (stat(path, &st) == 0);
    
}

esp_err_t  SD_FILE_DATA_SIZE(char FILE_FOLDER_PATH[160], long *size, int *RECORD_COUNT){
	
    struct stat file_stat;
    if (stat(FILE_FOLDER_PATH, &file_stat) != 0){
        ESP_LOGE("SD_FILE_DATA_SIZE", "File not found: %s", FILE_FOLDER_PATH);
        return ESP_FAIL;
    }

    int retry_count = 0;
    FILE *file = NULL;

   retry_open:
    if (retry_count >= MAX_SD_WRITE_READ_RETRIES) {
        ESP_LOGE("SD_FILE_DATA_SIZE", "Max retries reached. Aborting operation.");
        return ESP_FAIL;
    }

    file = fopen(FILE_FOLDER_PATH, "r");
    if (!file){
        ESP_LOGE("SD_FILE_DATA_SIZE", "Failed to open file: %s (Retry %d)", FILE_FOLDER_PATH, retry_count + 1);
        retry_count++;
        vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
        goto retry_open;
    }

    rewind(file);
    fseek(file, 0, SEEK_END);
    *size = ftell(file);  // Get total size
    printf("TOTAL File size: %ld bytes\n", *size);

    *RECORD_COUNT = (*size / 512);
    ESP_LOGI("SD_FILE_DATA_SIZE", "CSV_DATA_RECORD_COUNT: %d", *RECORD_COUNT);
    if (file) {fclose(file); }

    return ESP_OK;
}


bool SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(SD_CARD_FOLDER_FILE_RECORD_STRUCT *folders, int folder_count,const char* FOLDER_TYPE,int START_INDEX,int RECORDS_TO_READ,int SLAVE_FOLDER_FILE_COUNT,bool HAS_NEXT_PAGE_FLAG){
    

    if (!folders || folder_count == 0){
        ESP_LOGE("JSON", "Invalid or empty main folder data.");
        return false;
     }
   
    cJSON *root = cJSON_CreateObject();
    if (!root)  return false;
   
  //  ESP_LOGI("SD_CARD","TOTAL: %" PRIu64 " | USED: %" PRIu64" | AVAILABLE: %" PRIu64,&SD_CARD_MEMORY_INFO.TOTAL_BYTES,&SD_CARD_MEMORY_INFO.USED_BYTES,&SD_CARD_MEMORY_INFO.AVAILABLE_BYTES);
  
//   "SD_CARD_INFO": {
//         "TOTAL_SIZE_BYTES": SD_CARD_MEMORY_INFO.TOTAL_BYTES,
//         "USED_SIZE_BYTES": SD_CARD_MEMORY_INFO.USED_BYTES,
//         "AVAILABLE_SIZE_BYTES": SD_CARD_MEMORY_INFO.AVAILABLE_BYTES
//     },

//     "FOLDER_INFO": {
//         "TOTAL_FILE_COUNT": SLAVE_FOLDER_FILE_COUNT,
//         "START_INDEX": START_INDEX,
//         "RECORDS_REQUESTED": RECORDS_TO_READ,
//         "RECORDS_RETURNED": folder_count,
    //      "HAS_NEXT_PAGE":HAS_NEXT_PAGE_FLAG

//     },


    cJSON *sd_card_info = cJSON_CreateObject();
    if (!sd_card_info){
	    if(root){cJSON_Delete(root);}
	    return false;
	}

    char TEMP_FILE_SIZE[32];
     
    snprintf(TEMP_FILE_SIZE , sizeof(TEMP_FILE_SIZE ), "%.2f GB", SD_CARD_MEMORY_INFO.TOTAL_BYTES / (1024.0 * 1024.0 * 1024.0));
    cJSON_AddStringToObject(sd_card_info, "TOTAL_SIZE", TEMP_FILE_SIZE);
    snprintf(TEMP_FILE_SIZE , sizeof(TEMP_FILE_SIZE ), "%.2f KB", SD_CARD_MEMORY_INFO.USED_BYTES / 1024.0);
    cJSON_AddStringToObject(sd_card_info, "USED_SIZE", TEMP_FILE_SIZE);
    snprintf(TEMP_FILE_SIZE , sizeof(TEMP_FILE_SIZE ), "%.2f GB", SD_CARD_MEMORY_INFO.AVAILABLE_BYTES /(1024.0 * 1024.0 * 1024.0));
    cJSON_AddStringToObject(sd_card_info, "AVAILABLE_SIZE", TEMP_FILE_SIZE);
   
    cJSON_AddStringToObject(sd_card_info, "SD_CARD_STATUS", "DETECTED");


    cJSON_AddItemToObject(root, "SD_CARD_INFO", sd_card_info);
 
    cJSON *folder_info = cJSON_CreateObject();
    if (!folder_info){
        if(root){ cJSON_Delete(root);}   
        return false;
    }
   
    
     cJSON_AddStringToObject(folder_info, "FOLDER_TYPE", FOLDER_TYPE);
    cJSON_AddNumberToObject(folder_info, "TOTAL_FILE_COUNT", SLAVE_FOLDER_FILE_COUNT);
    cJSON_AddNumberToObject(folder_info, "START_INDEX", START_INDEX);
    cJSON_AddNumberToObject(folder_info, "RECORDS_REQUESTED", RECORDS_TO_READ);
    cJSON_AddNumberToObject(folder_info, "RECORDS_RETURNED", folder_count);
     cJSON_AddBoolToObject(folder_info, "HAS_NEXT_PAGE", HAS_NEXT_PAGE_FLAG);

    //  (A + B - 1) / B

    int total_pages = (SLAVE_FOLDER_FILE_COUNT == 0) ? 0 : 1 + ((SLAVE_FOLDER_FILE_COUNT - 1) / FILES_PER_PAGE);

    cJSON_AddNumberToObject(folder_info, "TOTAL_PAGES", total_pages);    
    
    cJSON_AddItemToObject(root, "FOLDER_INFO", folder_info);   

    cJSON *folder_record = cJSON_CreateObject();
    if (!folder_record){
        if(root){cJSON_Delete(root);}
        return false;
	}
    
    cJSON_AddNumberToObject(folder_record, "FOLDER_COUNT",folder_count);
    
    for (uint8_t i = 0; i < folder_count; i++){
        
        SD_CARD_FOLDER_FILE_RECORD_STRUCT *folder = &folders[i];
        
        cJSON *main_folder_data_array = cJSON_CreateArray();
        if (!main_folder_data_array){
            if(root){cJSON_Delete(folder_record); cJSON_Delete(root);}
            return false;
        }
        
        
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_NAME));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_PATH));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_NEXT_TYPE));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_CREATE_DATE));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_MODIFICATION_DATE));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString("N/A"));
        
        
        
        if (folder->SLAVE_FOLDER_FILE_COMPANY_MAKE[0] != '\0'){
            cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_COMPANY_MAKE));
        }
        
        if(folder->SLAVE_FOLDER_FILE_MAKE_MODEL[0] != '\0'){
            cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_MAKE_MODEL));
        }
        
        
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->FILE_LOG_COUNT));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString( folder->FILE_SIZE_BYTES));
        cJSON_AddItemToArray(main_folder_data_array, cJSON_CreateString(folder->SLAVE_FOLDER_FILE_TYPE));
        
        sprintf(TEMP_CHAR_20_STR, "FOLDER_DATA_%d", i + 1);
        
        cJSON_AddItemToObject(folder_record, TEMP_CHAR_20_STR, main_folder_data_array);
    }
    
    
    cJSON_AddItemToObject(root, "SD_CARD_FOLDER_RECORD", folder_record);
    
    
    char* TEMP_DATA = NULL;
    if(root){
        TEMP_DATA = cJSON_PrintUnformatted(root);
        if(!TEMP_DATA){
            ESP_LOGE("JSON","Failed to print JSON object");
            if(root){cJSON_Delete(root);}
            return 0;
        } 
    }
    
    if(root){cJSON_Delete(root);}
    
   uint16_t TEMP_DATA_LEN = strlen(TEMP_DATA);
  ESP_LOGI("SD_CARD_FOLDER_FILE_READ_GENERATE_JSON", "TEMP_DATA_LEN = %d \n", TEMP_DATA_LEN);
  
   
    if(REPORT_FOLDER_DATA_CONTENT){
	free(REPORT_FOLDER_DATA_CONTENT);
	REPORT_FOLDER_DATA_CONTENT =NULL;
  }
	
    REPORT_FOLDER_DATA_CONTENT = malloc(TEMP_DATA_LEN + 2);
    if(!REPORT_FOLDER_DATA_CONTENT){
       ESP_LOGE("SD_CARD_FOLDER_FILE_READ_GENERATE_JSON", "Memory allocation failed for JSON content");
       if(TEMP_DATA){free(TEMP_DATA);TEMP_DATA = NULL;}
       return 0;
    }
    
    if(REPORT_FOLDER_DATA_CONTENT && TEMP_DATA){
    strncpy(REPORT_FOLDER_DATA_CONTENT, TEMP_DATA, TEMP_DATA_LEN + 1);
    REPORT_FOLDER_DATA_CONTENT[TEMP_DATA_LEN] = '\n';
    REPORT_FOLDER_DATA_CONTENT[TEMP_DATA_LEN + 1] = '\0';
   }
   
 if(TEMP_DATA){free(TEMP_DATA);TEMP_DATA = NULL;}
   
    return true;
}



  


int SD_CARD_FOLDER_FILE_READ(const char *path, const char *FOLDER_TYPE,int START_INDEX,int RECORDS_TO_READ,const char *FILTER_TYPE){
   
    ESP_LOGI("SD_CARD_FOLDER_FILE_READ", "Reading PATH: %s | TYPE: %s", path, FOLDER_TYPE);

    if (!path || !FOLDER_TYPE || START_INDEX < 0 || RECORDS_TO_READ < 0){
        ESP_LOGE("SD_CARD_FOLDER_FILE_READ", "Invalid input arguments");
        return -1;
    }
    
   
    int CURRENT_INDEX = 0;

   
    
      SD_CARD_GET_MEMORY_INFO(&SD_CARD_MEMORY_INFO); 
    //  ESP_LOGI("SD_CARD","TOTAL: %" PRIu64 " | USED: %" PRIu64" | AVAILABLE: %" PRIu64,&SD_CARD_MEMORY_INFO.TOTAL_BYTES,&SD_CARD_MEMORY_INFO.USED_BYTES,&SD_CARD_MEMORY_INFO.AVAILABLE_BYTES);
    
      memset(line,0,sizeof(line));
      SLAVE_FOLDER_FILE_COUNT = 0;

    //char SLAVE_SUB_FOLDER_NAME[80] = {0};
    struct dirent *entry;
    struct stat st;
    char *token ;
    uint8_t retry_count =0;

   retry_scan:  
   
   if(retry_count > 2){
        return -1;
   }
   
    DIR *dir = opendir(path);
    if(!dir){
        ESP_LOGE("SD_CARD_FOLDER_FILE_READ", "Failed to open directory: %s", path);
         vTaskDelay(pdMS_TO_TICKS(50));
         HANDLE_SD_CARD_ERROR();
        retry_count++;
        goto retry_scan;
       
    }

    // First pass to count valid entries
    int count = 0;
    while ((entry = readdir(dir)) != NULL){
		
        if (entry->d_name[0] == '.') {continue;}// Skip hidden files and directories
         int len = snprintf(path_temp, sizeof(path_temp), "%s/%s",path, entry->d_name);
          if (len < 0 || len >= sizeof(path_temp)){ continue;}
            
        if(stat(path_temp, &st) != 0) continue;
         
        bool valid = false;
        if((strcmp(FOLDER_TYPE, "MAIN_FOLDER") == 0 || strcmp(FOLDER_TYPE, "DCN_FOLDER") == 0 || strcmp(FOLDER_TYPE, "SUB_FOLDER") == 0)){
          valid =    S_ISDIR(st.st_mode);
        }else if(strcmp(FOLDER_TYPE, "SUB_FILE") == 0 ){
             valid = S_ISREG(st.st_mode);
        }
        if (valid)count++;
    }/// WHILE LOOP 
      
    if(dir){closedir(dir);}
     ESP_LOGI("SD_CARD","TOTAL ENTRIES: %d | START: %d | REQUESTED: %d",count, START_INDEX, RECORDS_TO_READ);

     if (count <= 0){
	     ESP_LOGE("SD_CARD_FOLDER_FILE_READ", "No entries found for TYPE:  %s || PATH : %s", FOLDER_TYPE, path);
         retry_count++;
         vTaskDelay(50 / portTICK_PERIOD_MS);
         goto retry_scan;
        
    }
      
   
     if(FOLDER_ALLOC != NULL){
        free(FOLDER_ALLOC);
        FOLDER_ALLOC = NULL;
     }
     
    if (START_INDEX >= count || RECORDS_TO_READ == 0){
        ESP_LOGE("SD_CARD","ERROR START_INDEX >= count: %d/%d", START_INDEX,count);
        return -1;
    }

    int ACTUAL_RECORDS = count - START_INDEX;
    if (ACTUAL_RECORDS > RECORDS_TO_READ)
        ACTUAL_RECORDS = RECORDS_TO_READ;

    /*
     * Allocate memory ONLY for requested records.
     */
    // Allocate memory
    FOLDER_ALLOC = (SD_CARD_FOLDER_FILE_RECORD_STRUCT *)malloc(ACTUAL_RECORDS * sizeof(SD_CARD_FOLDER_FILE_RECORD_STRUCT));
    if (!FOLDER_ALLOC) {
          // retry_count++;
           ESP_LOGE("SD_CARD_FOLDER_FILE_READ", "Memory allocation failed");
          // vTaskDelay(50 / portTICK_PERIOD_MS);
          // goto retry_scan;
         return -1;
    }

    memset(FOLDER_ALLOC, 0, ACTUAL_RECORDS * sizeof(SD_CARD_FOLDER_FILE_RECORD_STRUCT));
    SLAVE_FOLDER_FILE_COUNT = count;
    
    vTaskDelay(pdMS_TO_TICKS(2));
    
    dir = opendir(path);
    if (!dir){
        ESP_LOGE("SD_CARD_FOLDER_FILE_READ", "Failed to reopen directory: %s", path);
        if(FOLDER_ALLOC){ free(FOLDER_ALLOC); FOLDER_ALLOC = NULL; }
        HANDLE_SD_CARD_ERROR();
        retry_count++;
        vTaskDelay(50 / portTICK_PERIOD_MS);
        goto retry_scan;
     
    }

    int index = 0;
    while((entry = readdir(dir)) != NULL && index < ACTUAL_RECORDS){
		
        if (entry->d_name[0] == '.'){ continue;}
        int len = snprintf(path_temp, sizeof(path_temp), "%s/%s", path, entry->d_name);
        if (len < 0 || len >= sizeof(path_temp)) {continue; }
      
         if(stat(path_temp, &st) != 0) continue;

        bool valid = false;
     
        if ((strcmp(FOLDER_TYPE, "MAIN_FOLDER") == 0 || strcmp(FOLDER_TYPE, "DCN_FOLDER") == 0 || strcmp(FOLDER_TYPE, "SUB_FOLDER") == 0) && S_ISDIR(st.st_mode)){
            valid = true;
        }else if(strcmp(FOLDER_TYPE, "SUB_FILE") == 0 && S_ISREG(st.st_mode)){
            valid = true;
        }

        if (!valid) continue;
        
    
     // Skip entries before requested START_INDEX.
         if (CURRENT_INDEX < START_INDEX){
             CURRENT_INDEX++;
             continue;
        }

       SD_CARD_FOLDER_FILE_RECORD_STRUCT *RECORD = &FOLDER_ALLOC[index];
          // Store name and path
             strncpy(path_temp, entry->d_name,sizeof( path_temp));
             strcpy(RECORD->SLAVE_FOLDER_FILE_NAME, path_temp);
             snprintf(RECORD->SLAVE_FOLDER_FILE_PATH, sizeof(RECORD->SLAVE_FOLDER_FILE_PATH),"%s/%s", path, RECORD->SLAVE_FOLDER_FILE_NAME);
           
         
        // Modified date
        struct tm *mod_time = localtime(&st.st_mtime);
        if (mod_time){
            strftime(RECORD->SLAVE_FOLDER_FILE_MODIFICATION_DATE, sizeof(RECORD->SLAVE_FOLDER_FILE_MODIFICATION_DATE), "%Y-%m-%d-%H:%M:%S", mod_time);
        } else{
            strcpy(RECORD->SLAVE_FOLDER_FILE_MODIFICATION_DATE, "---");
          }

  
        if(strcmp(FOLDER_TYPE, "MAIN_FOLDER") == 0 || strcmp(FOLDER_TYPE, "DCN_FOLDER") == 0){
			
			 retry_count = 0;
             RETRY_MAIN_FOLDER_META_DCN_FILE_FILE_OPEN:
             if(retry_count > 2){
                   break;
              }
                 
            snprintf(path_temp, sizeof(path_temp), "%s/META_DCN_FILE.txt", RECORD->SLAVE_FOLDER_FILE_PATH);
            FILE *file = fopen(path_temp, "r");
         
            if(file && fgets(line, sizeof(line), file)){
                strtok(line, ",");           
                token = strtok(NULL, ","); // Skip first token
                if (token){
                    strncpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, token, sizeof(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE) - 1);
                } else{
                    strcpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, "N/A");
                }

                if (file){ fclose(file); }
         
            }else{
				
                 strcpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, "N/A");
                 retry_count ++;
                 vTaskDelay(50 / portTICK_PERIOD_MS);
                 goto RETRY_MAIN_FOLDER_META_DCN_FILE_FILE_OPEN;
           
            }

           // strcpy(RECORD->SLAVE_FOLDER_FILE_COUNT, "N/A");
            strcpy(RECORD->SLAVE_FOLDER_FILE_TYPE, "FOLDER");

            strncpy(RECORD->SLAVE_FOLDER_FILE_NEXT_TYPE,strcmp(FOLDER_TYPE, "DCN_FOLDER") == 0 ? "SUB_FOLDER" : "SUB_FOLDER",sizeof(RECORD->SLAVE_FOLDER_FILE_NEXT_TYPE));
           
            strcpy(RECORD->SLAVE_FOLDER_FILE_COMPANY_MAKE, "N/A");
            strcpy(RECORD->SLAVE_FOLDER_FILE_MAKE_MODEL, "N/A");

            strcpy(RECORD->FILE_SIZE_BYTES, "N/A");
            strcpy(RECORD->FILE_LOG_COUNT, "N/A");
        
            
      }else if (strcmp(FOLDER_TYPE, "SUB_FOLDER") == 0){
			
            snprintf(path_temp, sizeof(path_temp),"%s/META_DCN_FILE.txt",path);

         if(REPORT_DEBUG) {  ESP_LOGI("SD_CARD", "Meta file PATH for SUB_FOLDER: %s", path_temp); }
         
           retry_count =0;
            RETRY_SUB_FOLDER_FILE_OPEN:  
		    
             if(retry_count > 2){
                strcpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, "N/A");
                strcpy(RECORD->SLAVE_FOLDER_FILE_COMPANY_MAKE, "N/A");
                strcpy(RECORD->SLAVE_FOLDER_FILE_MAKE_MODEL, "N/A");
                strcpy(RECORD->FILE_SIZE_BYTES, "N/A");
                strcpy(RECORD->FILE_LOG_COUNT, "N/A");
               // strcpy(RECORD->SLAVE_FOLDER_FILE_COUNT, "N/A");
                strcpy(RECORD->SLAVE_FOLDER_FILE_TYPE, "FOLDER");
                strcpy(RECORD->SLAVE_FOLDER_FILE_NEXT_TYPE, "SUB_FILE");
               break;
             }

            FILE *file = fopen(path_temp, "r");
            if (!file){
			    ESP_LOGE("SD_CARD", "Meta file open failed: %s (errno=%d: %s)", path_temp, errno, strerror(errno));
                retry_count ++;
                vTaskDelay(50 / portTICK_PERIOD_MS);
                goto RETRY_SUB_FOLDER_FILE_OPEN;
               
            }else{
             
                while (file && fgets(line, sizeof(line), file)){
					
                   if(REPORT_DEBUG) {  ESP_LOGI("SD_CARD_FOLDER_FILE_READ", "SUB_FOLDER META_SLAVE_FILE: %s", line);  }
                    token = strtok(line, ",");
                  
                    if(!token) continue;
                
                     // strncpy(SLAVE_SUB_FOLDER_NAME, token, sizeof(SLAVE_SUB_FOLDER_NAME) - 1);
                    
                    if (strncmp(token,RECORD->SLAVE_FOLDER_FILE_NAME, sizeof(RECORD->SLAVE_FOLDER_FILE_NAME)) == 0){
						
                        token = strtok(NULL, ","); // Skip MAIN_FOLDER_NAME
                        
                        token = strtok(NULL, ","); // DATE_TIME
                        if (token) strncpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, token, sizeof(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE) - 1);

                        token = strtok(NULL, ","); // COMPANY_MAKE
                        if (token) strncpy(RECORD->SLAVE_FOLDER_FILE_COMPANY_MAKE, token, sizeof(RECORD->SLAVE_FOLDER_FILE_COMPANY_MAKE) - 1);

                        token = strtok(NULL, ","); // MAKE_MODEL
                        if (token) strncpy(RECORD->SLAVE_FOLDER_FILE_MAKE_MODEL, token, sizeof(RECORD->SLAVE_FOLDER_FILE_MAKE_MODEL) - 1);

                        break;
                        
                    }else{ 
						 if(REPORT_DEBUG) { ESP_LOGW("SD_CARD", "Meta mismatch: read SLAVE_SUB_FOLDER_NAME='%s', expected='%s'. Full line: %s", token, RECORD->SLAVE_FOLDER_FILE_NAME,line); }
                         }
                }
                
                if(file){fclose(file);}
             }
             
             
            strcpy(RECORD->SLAVE_FOLDER_FILE_TYPE, "FOLDER");
            strcpy(RECORD->SLAVE_FOLDER_FILE_NEXT_TYPE, "SUB_FILE");
            strcpy(RECORD->FILE_SIZE_BYTES, "N/A");
            strcpy(RECORD->FILE_LOG_COUNT, "N/A");
           // strcpy(RECORD->SLAVE_FOLDER_FILE_COUNT, "N/A");
            
            
    
     }else if(strcmp(FOLDER_TYPE, "SUB_FILE") == 0){

        	retry_count =0;
		  
      RETRY_SUB_FILE_OPEN:  
		    
             if(retry_count > 2){
                index++;
                continue;
             }
    const char *EXTENSION = get_file_extension(RECORD->SLAVE_FOLDER_FILE_PATH);

   if(EXTENSION != NULL && strcmp(EXTENSION, "wav") != 0 && strcmp(EXTENSION, "mp4") != 0) {   
            FILE *file = fopen(RECORD->SLAVE_FOLDER_FILE_PATH, "r");
            if (!file) {
                ESP_LOGE("SD_CARD SUB_FILE ", "Failed to open file: %s", RECORD->SLAVE_FOLDER_FILE_PATH);
                retry_count++;
                vTaskDelay(50 / portTICK_PERIOD_MS);
                goto RETRY_SUB_FILE_OPEN;
            }

            rewind(file);
            fseek(file, 0, SEEK_END);
            long FILE_SIZE_BYTES = ftell(file);
            double FILE_SIZE_kb = 0;
             int    LOG_COUNT = 0;
            if(FILE_SIZE_BYTES > 0){

             FILE_SIZE_kb   =  FILE_SIZE_BYTES / 1024.0;
        
                  LOG_COUNT = (FILE_SIZE_BYTES / 512) - RECORD_META_DATA_COUNT;
                 // LOG_COUNT = (FILE_SIZE_BYTES / 512);
                  LOG_COUNT = (LOG_COUNT > DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT) ? DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT : LOG_COUNT ;
                
                
                  if(REPORT_DEBUG) { 
                  ESP_LOGW("SD_CARD SUB_FILE", " FILE_SIZE_BYTES : %ld ||  FILE_SIZE_kb : %.2f kb ||  LOG COUNT : %d",FILE_SIZE_BYTES, FILE_SIZE_kb,LOG_COUNT);
                  ESP_LOGW("SD_CARD SUB_FILE", " AUTOMATION_STORAGE_COUNT : %d ||  LOG COUNT : %d",DEVICE_LOGGER.AUTOMATION_STORAGE_COUNT,LOG_COUNT);
                  }


                }else{
					LOG_COUNT = 0;
					FILE_SIZE_kb = 0.00;
					}
            
              
                if(LOG_COUNT <= 0){ 
					  LOG_COUNT = 0;
				     }
              
               
               snprintf(RECORD->FILE_SIZE_BYTES , sizeof(RECORD->FILE_SIZE_BYTES ), "%.2f KB", FILE_SIZE_kb);
               snprintf(RECORD->FILE_LOG_COUNT, sizeof(RECORD->FILE_LOG_COUNT), "%d", LOG_COUNT);
                 
                rewind(file);
                if (file && fgets(line, sizeof(line), file)){
                token = strtok(line, ",");
                if(token){
                     strncpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE, token, sizeof(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE) - 1);
                }else{
                    strncpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE,RECORD->SLAVE_FOLDER_FILE_MODIFICATION_DATE, sizeof(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE) - 1);
                     }
              
               }
        
           if (file){fclose(file);}
            
            }else{ /// OTHER EXTENSION TYPE 

                ESP_LOGW("SD_CARD SUB_FILE ", "OTHER EXTENSION TYPE : %s",get_file_extension(RECORD->SLAVE_FOLDER_FILE_PATH));
                strncpy(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE,sanitize_filename(RECORD->SLAVE_FOLDER_FILE_MODIFICATION_DATE), sizeof(RECORD->SLAVE_FOLDER_FILE_CREATE_DATE) - 1);
                 
            }
                 
                
            strcpy(RECORD->SLAVE_FOLDER_FILE_TYPE, "FILE");
            strcpy(RECORD->SLAVE_FOLDER_FILE_NEXT_TYPE, "SUB_FILE");
            strcpy(RECORD->SLAVE_FOLDER_FILE_COMPANY_MAKE, "N/A");
            strcpy(RECORD->SLAVE_FOLDER_FILE_MAKE_MODEL, "N/A");
            //strcpy(RECORD->SLAVE_FOLDER_FILE_COUNT, "N/A");
    



    }else{ 

        ESP_LOGE("SD_CARD SUB_FILE ", "ERROR INVALID FOLDER_TYPE : %s",FOLDER_TYPE); 
        if(dir){closedir(dir);}
        token = NULL;
        ESP_LOGI("SD_CARD", "Folder scan complete. Total entries: %d", index);
         return -1;
         }
         CURRENT_INDEX++;
         index++;
        vTaskDelay(pdMS_TO_TICKS(2)); // Give SD card some idle time
    } //while loop 

    // ACTUAL_RECORDS_READS = index ;
     if(dir){closedir(dir);}
     token = NULL;
     ESP_LOGI("SD_CARD","PAGINATION COMPLETE | TOTAL: %d | RETURNED: %d | ACTUAL_RECORDS TO READ: %d",count, index, ACTUAL_RECORDS);
     return index; //ACTUAL_RECORDS_READS
     
}


esp_err_t REPORT_FILE_NAME_DATA_GET_HANDLER_impl(httpd_req_t *req){
	
	 if(SYSTEM_DEBUG){
    // heap_trace_start(HEAP_TRACE_LEAKS);  // Start leak trace mode
      HEAP_STACK_MEMORY_PRINT(" REPORT_FILE_NAME_DATA_GET_HANDLER SD card");
     }
     
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*" );
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    
    ESP_LOGI("REPORT_FILE_NAME_DATA", "REPORT_FILE_NAME_DATA_GET_HANDLER request received");
    
   

    AUTH_CONTEXT_t auth_ctx ;
     if(user_authentication_enabled_flag == true){
        err =  JWT_AUTHORIZE_REQUEST(req, USER_ROLE_NONE, &auth_ctx);
        if (err != ESP_OK) {
            ESP_LOGW("REPORT_FILE_NAME_DATA_GET_HANDLER", "JWT_AUTHORIZE_REQUEST ERROR: %s %s", req->uri, esp_err_to_name(err));
            send_unauthorized(req, err, true);
            return ESP_FAIL;
        }
     }else{  ESP_LOGW("REPORT_FILE_NAME_DATA_GET_HANDLER", "User authentication is disabled. Allowing access to all users."); }
 

char FOLDER_FILE_PATH[170] ="";
 char FOLDER_TYPE[20] = "";  
 char PAGE_NO_STR[5] = {0};      
 int PAGE_NO = 1;                

 if (req->method == HTTP_GET){
		
		 char REFRESH[7] ="FALSE";
         size_t buf_len = httpd_req_get_url_query_len(req) + 1;
        
        if (buf_len > 2){
            char *buf = malloc(buf_len);
            if (!buf){
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to allocate memory for query string.");
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Memory allocation failed");
                return ESP_FAIL;
            }

         
            if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK){
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to extract query string.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING QUERY STRING");
                return ESP_FAIL;
            }
            
            ESP_LOGI("REPORT_FILE_NAME_DATA", "Found URL query => %s", buf);

            err = httpd_query_key_value(buf, "REFRESH", REFRESH, sizeof(REFRESH));
            if (err != ESP_OK){
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to get REFRESH parameter.");
              //  free(buf);
              //  httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing REFRESH parameter");
              //  return ESP_FAIL;
            }
            
             err = httpd_query_key_value(buf, "PATH", FOLDER_FILE_PATH, sizeof(FOLDER_FILE_PATH));
             if (err != ESP_OK){
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to get PATH parameter.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING PATH");
                return ESP_FAIL;
            }
            
             err = httpd_query_key_value(buf, "PATH_TYPE", FOLDER_TYPE, sizeof(FOLDER_TYPE));
             if(err != ESP_OK){
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to get PATH_TYPE parameter");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING PATH_TYPE");
                return ESP_FAIL;
            }

            
            // Parse page / PAGE_NO parameter
            if (httpd_query_key_value(buf, "page", PAGE_NO_STR, sizeof(PAGE_NO_STR)) == ESP_OK ||
                httpd_query_key_value(buf, "PAGE_NO", PAGE_NO_STR, sizeof(PAGE_NO_STR)) == ESP_OK) {
                PAGE_NO = atoi(PAGE_NO_STR);
            } else {
                ESP_LOGW("REPORT_FILE_NAME_DATA_GET_HANDLER", "MISSING PAGE_NO, defaulting to 1");
                PAGE_NO = 1;
            }
            
            if(buf){
            free(buf);
            buf = NULL;
            }
      }

              // Validate PAGE_NO
        if (PAGE_NO < 1) {
            httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID PAGE NUMBER");
            return ESP_FAIL;
        }
	   
         if(!SD_CARD_INITALIZE_SUCCESS_FLAG){
		  ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER","SD CARD ERROR NOT INITALIZE\n");
	 	  httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SD CARD ERROR");
		  return ESP_FAIL;
		  
	    }
	
    if(strcmp(FOLDER_FILE_PATH,"DCN_FOLDER")== 0 && strcmp(FOLDER_TYPE,"DCN_FOLDER")== 0 ){
	    //snprintf(FOLDER_FILE_PATH, sizeof(FOLDER_FILE_PATH), "%s/%s", MOUNT_POINT, DEVICE_LOGGER.DCN_FOLDER_NAME);
         snprintf(FOLDER_FILE_PATH, sizeof(FOLDER_FILE_PATH), "%s/%s/%s", MOUNT_POINT, DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME);
         snprintf(FOLDER_TYPE, sizeof(FOLDER_TYPE), "%s","SUB_FOLDER");
        ///sdcard/260902-21000101/DEFAULT_FOLDER

	  }
	  

        int START_INDEX = 0;
        int RECORDS_TO_READ = FILES_PER_PAGE;
        START_INDEX = (PAGE_NO - 1) * FILES_PER_PAGE;

     if(strlen( REFRESH) > 2 && strcmp( REFRESH,"TRUE")== 0){

        if(FILE_WRITING_READING_FLAG == true){
	      vTaskDelay( 500 / portTICK_PERIOD_MS);
		} FILE_WRITING_READING_FLAG =  true;
		

       ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER", "PAGE=%d START=%d READ=%d",PAGE_NO, START_INDEX, RECORDS_TO_READ);
         
    //    if (strcmp(FOLDER_TYPE, "SUB_FOLDER") == 0) { 
                   
    //         // SORT_SD_CARD_FILES_BY_RECENT_DATE(FOLDER_ALLOC, SLAVE_FOLDER_FILE_COUNT); // [ADDED]
    //                 START_INDEX = (PAGE_NO - 1) * LOGS_PER_PAGE;
    //                 // if (START_INDEX >= SLAVE_FOLDER_FILE_COUNT){
    //                 //     httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "PAGE NUMBER OUT OF RANGE");
    //                 // }
    //                 // RECORDS_TO_READ = SLAVE_FOLDER_FILE_COUNT - START_INDEX;
    //                 // if (RECORDS_TO_READ > LOGS_PER_PAGE){
    //                 //     RECORDS_TO_READ = LOGS_PER_PAGE;
    //                 // }

    //                 ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER", "PAGE=%d START=%d READ=%d",PAGE_NO, START_INDEX, RECORDS_TO_READ);
    //             }
            

        int ACTUAL_RECORDS_result = SD_CARD_FOLDER_FILE_READ(FOLDER_FILE_PATH ,FOLDER_TYPE,START_INDEX,RECORDS_TO_READ,"LATEST");
          
       if (ACTUAL_RECORDS_result >= 0 && FOLDER_ALLOC && SLAVE_FOLDER_FILE_COUNT >= 1 ){
           
         int ACTUAL_RECORDS = ACTUAL_RECORDS_result; //SLAVE_FOLDER_FILE_COUNT - START_INDEX;
         if (ACTUAL_RECORDS > RECORDS_TO_READ)
             ACTUAL_RECORDS = RECORDS_TO_READ;

        
            bool HAS_NEXT_PAGE = (START_INDEX + ACTUAL_RECORDS_result) < SLAVE_FOLDER_FILE_COUNT;

           ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER", "PAGE=%d START=%d READ=%d TOTAL=%d ACTUAL_RECORDS=%d HAS_NEXT_PAGE=%s",PAGE_NO, START_INDEX, RECORDS_TO_READ, SLAVE_FOLDER_FILE_COUNT, ACTUAL_RECORDS, HAS_NEXT_PAGE ? "true" : "false");
           bool  result = SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(FOLDER_ALLOC,ACTUAL_RECORDS,FOLDER_TYPE,START_INDEX,RECORDS_TO_READ,SLAVE_FOLDER_FILE_COUNT,HAS_NEXT_PAGE);
           ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER", "Generated JSON: %s", result ? "Success" : "Failure");

           //  result = SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(FOLDER_ALLOC, SLAVE_FOLDER_FILE_COUNT , FOLDER_TYPE);
         if(result && REPORT_FOLDER_DATA_CONTENT){ 
		        if(REPORT_DEBUG) { ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER","REPORT_FOLDER_DATA_CONTENT LEN[%d] DATA: %s \n",strlen(REPORT_FOLDER_DATA_CONTENT),REPORT_FOLDER_DATA_CONTENT);   }
                httpd_resp_set_type(req, "application/json");
                httpd_resp_send(req, REPORT_FOLDER_DATA_CONTENT, HTTPD_RESP_USE_STRLEN);
          }else{ 
                 ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER","RECORD FOLDER NOT AVAILABLE RELOAD PAGE \n");   
		         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "RECORD FOLDER NOT AVAILABLE RELOAD PAGE");

		       }
 
        }else{ 
                ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to fetch SD CARD DETAILS");
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "CLEAR SD CARD OR TRY RELOAD PAGE");
              
		      }


   }else{
	  
	//   if (FOLDER_ALLOC && SLAVE_FOLDER_FILE_COUNT >= 1){

    //         bool result = SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(FOLDER_ALLOC, RECORDS_TO_READ , FOLDER_TYPE,START_INDEX,RECORDS_TO_READ,SLAVE_FOLDER_FILE_COUNT,true);
           
    //     // bool result = SD_CARD_FOLDER_FILE_READ_GENERATE_JSON(FOLDER_ALLOC, SLAVE_FOLDER_FILE_COUNT , FOLDER_TYPE);
    //     if(result && REPORT_FOLDER_DATA_CONTENT){ 
	// 	        if(REPORT_DEBUG) { ESP_LOGI("REPORT_FILE_NAME_DATA_GET_HANDLER","REPORT_FOLDER_DATA_CONTENT LEN[%d] DATA: %s \n",strlen(REPORT_FOLDER_DATA_CONTENT),REPORT_FOLDER_DATA_CONTENT);   }
    //             httpd_resp_set_type(req, "application/json");
    //             httpd_resp_send(req, REPORT_FOLDER_DATA_CONTENT, HTTPD_RESP_USE_STRLEN);
    //     }else{ 
    //              ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER","RECORD FOLDER NOT AVAILABLE RELOAD PAGE \n");   
	// 	         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "RECORD FOLDER NOT AVAILABLE RELOAD PAGE");

	// 	       }

    //     }else{  
    //             ESP_LOGE("REPORT_FILE_NAME_DATA_GET_HANDLER", "Failed to fetch SD CARD DETAILS FOLDER_ALLOC CLEAR ");
    //             SD_CARD_FOLDER_FILE_READ(FOLDER_FILE_PATH ,FOLDER_TYPE,START_INDEX,RECORDS_TO_READ,"LATEST");
    //             httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "CLEAR SD CARD OR TRY RELOAD PAGE");
            
    //         }

   }

	          if(FOLDER_ALLOC != NULL){   //FOR RERESH NOT EQUAL TO TRUE 
               free(FOLDER_ALLOC);
              FOLDER_ALLOC = NULL;
             }

         if(REPORT_FOLDER_DATA_CONTENT ){
          free(REPORT_FOLDER_DATA_CONTENT);
          REPORT_FOLDER_DATA_CONTENT = NULL;
        }
      

    if(SYSTEM_DEBUG){ HEAP_STACK_MEMORY_PRINT("after free REPORT_FOLDER_DATA_CONTENT "); }
 
 }else if (req->method == HTTP_DELETE){

    //#include "USERS_AUTH_AP

         if(user_authentication_enabled_flag == true){
            if( auth_ctx.role != USER_ROLE_MASTER_ADMIN){ //auth_ctx.role != USER_ROLE_ADMIN &&
            ESP_LOGW("REPORT_FILE_NAME_DATA_GET_HANDLER", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }

	    char FILE_DIRECTORY_PATH[130] ="";
        size_t buf_len = httpd_req_get_url_query_len(req) + 1;
        
        if (buf_len > 1) {
			
            char *buf = malloc(buf_len);
            if (!buf) {
                ESP_LOGE("REPORT_FILE_NAME_DATA", "Failed to allocate memory for query string.");
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Memory allocation failed");
               
                return ESP_FAIL;
            }

         
            if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA", "Failed to extract query string.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to extract query string");
             
                return ESP_FAIL;
            }
            ESP_LOGI("REPORT_FILE_NAME_DATA", "Found URL query => %s", buf);

          
            err = httpd_query_key_value(buf, "FILE_PATH",FILE_DIRECTORY_PATH, sizeof(FILE_DIRECTORY_PATH));
             if(err != ESP_OK) {
                ESP_LOGE("REPORT_FILE_NAME_DATA", "Failed to get REFRESH parameter.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing FILE_PATH ");
           
                return ESP_FAIL;
            }
            
             if(buf){
            free(buf);
            buf = NULL;
            }
            
      }
        url_decode(FILE_DIRECTORY_PATH);
       printf("DELETE Directory PATH : %s\n", FILE_DIRECTORY_PATH);
      
       if(FILE_WRITING_READING_FLAG == true){
		vTaskDelay(500 / portTICK_PERIOD_MS);	 
		}FILE_WRITING_READING_FLAG =  true;
     
     struct stat statbuf;
     if (stat(FILE_DIRECTORY_PATH, &statbuf) == 0){
		 
	  esp_err_t RESULT= delete_directory(FILE_DIRECTORY_PATH);
      if(RESULT== ESP_OK ){
		   
		   httpd_resp_send(req,"FILE DELETE SUCCESSFUL", HTTPD_RESP_USE_STRLEN);
		
	  }else{
		   
		   httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "FILE DELETE FAILED");
		
	    }
	    
	  }else{
		  
		  httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "FILE_PATH NOT EXIT");

	     }
	  
	  FILE_WRITING_READING_FLAG =  false;
	  

   }else if( req->method == HTTP_PUT){
	   
        if(user_authentication_enabled_flag == true){
            if( auth_ctx.role != USER_ROLE_MASTER_ADMIN){ //auth_ctx.role != USER_ROLE_ADMIN &&
            ESP_LOGW("REPORT_FILE_NAME_DATA_GET_HANDLER", "Unauthorized access attempt by user 403 user=%s role=%d required=%d uri=%s",auth_ctx.USER_ID, auth_ctx.role, auth_ctx.role, req->uri);
            send_forbidden(req, true);
            return ESP_ERR_INVALID_STATE;
            } 
         }

	   ESP_LOGI("REPORT_FILE_NAME_DATA", "REPORT_FILE_NAME_DATA HTTP_METHOD_POST ");
	   
	    char FILE_DIRECTORY_PATH[130] ="";
	    char  NEW_NAME_FILE_DIRECTORY[70];
	    char  OLD_NAME_FILE_DIRECTORY[70];
	    
        size_t buf_len = httpd_req_get_url_query_len(req) + 1;
        
        if (buf_len > 1) {
			
            char *buf = malloc(buf_len);
            if (!buf) {
                ESP_LOGE("REPORT_FILE_NAME_DATA", "Failed to allocate memory for query string.");
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Memory allocation failed");
                return ESP_FAIL;
            }

         
            if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK) {
                ESP_LOGE("PID_SETTING_DATA", "Failed to extract query string.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to extract query string");
                return ESP_FAIL;
            }
                 ESP_LOGI("REPORT_FILE_NAME_DATA", "Found URL query => %s", buf);

          
            err = httpd_query_key_value(buf, "FILE_PATH",FILE_DIRECTORY_PATH, sizeof(FILE_DIRECTORY_PATH));
           
            if (err != ESP_OK) {
                ESP_LOGI("REPORT_FILE_NAME_DATA", "Missing FILE_PATH");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing FILE_PATH");
                return ESP_FAIL;
            }
            
            err = httpd_query_key_value(buf, "NEW_NAME",NEW_NAME_FILE_DIRECTORY, sizeof(NEW_NAME_FILE_DIRECTORY));
           
            if (err != ESP_OK) {
                ESP_LOGI("REPORT_FILE_NAME_DATA","MISSING NEW_NAME PARAMETER.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING NEW_NAME PARAMETER");
                return ESP_FAIL;
            }
            
            err = httpd_query_key_value(buf, "OLD_NAME",OLD_NAME_FILE_DIRECTORY, sizeof(OLD_NAME_FILE_DIRECTORY));
           
            if (err != ESP_OK) {
                ESP_LOGI("REPORT_FILE_NAME_DATA","MISSING OLD_NAME PARAMETER.");
                free(buf);
                httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING OLD_NAME PARAMETER");
                return ESP_FAIL;
            }
            
              if(buf){
            free(buf);
            buf = NULL;
            }
            
      }
       //printf("DELETE Directory PATH : %s\n", FILE_DIRECTORY_PATH);
      
        struct stat statbuf;
     if (stat(FILE_DIRECTORY_PATH, &statbuf) == 0) {
		 
		 
      esp_err_t RESULT= rename_file(FILE_DIRECTORY_PATH ,OLD_NAME_FILE_DIRECTORY, NEW_NAME_FILE_DIRECTORY);
      if(RESULT== ESP_OK ){
		  
		   httpd_resp_send(req,"FILE RENAMED SUCCESSFUL", HTTPD_RESP_USE_STRLEN);
	 
	  }else{
		    //printf("Failed to delete file");
		   httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "RENAMED FAILED");
	    }
	    
	  
	    
   }else{
		  
		 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "FILE_PATH NOT EXIT");
		 
	    }
	   
      
   }else{
		  
			   httpd_resp_send_err(req, HTTPD_405_METHOD_NOT_ALLOWED, "METHOD_NOT_ALLOWED");
		 
	    }
   
   

//    SETTING_TRANSMISSION_STATUS_FLAG = true;
//    MQTT_REPORT_TASK_FLAG = true;
    
    FILE_WRITING_READING_FLAG =  false;
    return ESP_OK;
}

esp_err_t rename_file(const char *old_path,const char *old_name, const char *new_name){ 
	
	/*
	 static char line[1024];
    struct stat statbuf;
    char new_path[265];
    char directory[260];
    
    strcpy(directory, old_path);

    // Find the last '/' to separate the directory from the filename
    char *last_slash = strrchr(directory, '/');
    
    if (last_slash == NULL) {
         //printf("Error: Invalid file path '%s'.\n", old_path);
        return ESP_FAIL;
    }

    // Null-terminate to get just the directory
    *last_slash = '\0';
    // Construct new path with the same directory
    snprintf(new_path, sizeof(new_path), "%s/%s", directory, new_name);

    // Check if source file exists
    if (stat(old_path, &statbuf) != 0) {
		
         //printf("Error: Source file '%s' does not exist.\n", old_path);
        return ESP_ERR_NOT_FOUND;
        
    }

    // Check if destination file already exists
    if (stat(new_path, &statbuf) == 0) {
		
         //printf(" Warning: Target file '%s' already exists. Overwriting may cause data loss.\n", new_path);
        return ESP_FAIL;
    }

    // Rename the file
    if (rename(old_path, new_path) == 0) {
		
         //printf("File renamed successfully from '%s' to '%s'.\n", old_path, new_path);
        return ESP_OK;
        
      char  meta_old_path[130];
       char line[100];
       
         snprintf(meta_old_path, sizeof(old_path), "%s/%s.txt",old_path,"META_DCN_FILE");
         
		   FILE * file = fopen(old_path, "r");
		   if (file) {
				  
		    fgets(line, sizeof(line), file);
			while (fgets(line, sizeof(line), file)) {
    
           char *token = strtok(line, ","); 
           char SLAVE_SUB_FOLDER_NAME[50];  
          
            if (token) {
		   
           strncpy(SLAVE_SUB_FOLDER_NAME, token, sizeof(SLAVE_SUB_FOLDER_NAME) - 1);
           SLAVE_SUB_FOLDER_NAME[sizeof(SLAVE_SUB_FOLDER_NAME) - 1] = '\0';  // Ensure null-termination
      
           }
           
           if(strcmp(SLAVE_SUB_FOLDER_NAME,old_path)==0){
			   
			token = strtok(NULL, ",");  //  MAIN_FOLDER_NAME
           
            token = strtok(NULL, ",");  // DATE_TIME
            
            if (token) {
            strncpy(sub_folders[sub_index].SLAVE_CREATE_DATE, token, sizeof(sub_folders[sub_index].SLAVE_CREATE_DATE) - 1);
            sub_folders[sub_index].SLAVE_CREATE_DATE[sizeof(sub_folders[sub_index].SLAVE_CREATE_DATE) - 1] = '\0';
            }
      
             token = strtok(NULL, ",");  // COMPANY_MAKE
             if (token) {
             strncpy(sub_folders[sub_index].SLAVE_COMPANY_MAKE, token, sizeof(sub_folders[sub_index].SLAVE_COMPANY_MAKE) - 1);
             sub_folders[sub_index].SLAVE_COMPANY_MAKE[sizeof(sub_folders[sub_index].SLAVE_COMPANY_MAKE) - 1] = '\0';
           }

          token = strtok(NULL, ",");  // MAKE_MODEL
          if (token) {
            strncpy(sub_folders[sub_index].SLAVE_MAKE_MODEL, token, sizeof(sub_folders[sub_index].SLAVE_MAKE_MODEL) - 1);
            sub_folders[sub_index].SLAVE_MAKE_MODEL[sizeof(sub_folders[sub_index].SLAVE_MAKE_MODEL) - 1] = '\0';
          }
       
         
       
         }
       
           memset(line, 0, sizeof(line));
  
             }fclose(file);}
             
             
        
        
    } else{
		
         //printf(" Failed to rename file. Error: %s\n", strerror(errno));
        return ESP_FAIL;
        
         }*/
          return ESP_FAIL;
}




esp_err_t delete_directory(const char *path){

 struct dirent *entry;
  struct stat path_stat;
#define MAX_RETRIES 3


   
    if (stat(path, &path_stat) != 0) {
        ESP_LOGW( "DELETE_DIR", "Path does not exist: %s", path);
        return ESP_FAIL;
    }
DIR *dir ;
    // If it's a directory
    if (S_ISDIR(path_stat.st_mode)) {
		
		uint8_t retry = 0;
		retry_csv_open:
	   dir = opendir(path);     
        if (dir == NULL){
            ESP_LOGE( "DELETE_DIR", "Failed to open directory: %s", path);
            if(++retry < MAX_RETRIES) goto retry_csv_open;
             return ESP_FAIL;
        }


        char full_path[260];
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);

            struct stat entry_stat;
            if (stat(full_path, &entry_stat) == 0) {
                if (S_ISDIR(entry_stat.st_mode)) {
                    delete_directory(full_path);
                } else {
               
                    int retries = 0;
                    while (remove(full_path) != 0 && retries < MAX_RETRIES) {
                        ESP_LOGW( "DELETE_DIR", "Failed to delete file: %s, retrying... [%d]", full_path, retries + 1);
                        vTaskDelay(pdMS_TO_TICKS(100));
                        retries++;
                    }

                    if (retries == MAX_RETRIES) {
                        ESP_LOGE( "DELETE_DIR", "Failed to delete file after retries: %s", full_path);
                    } else {
                        ESP_LOGI( "DELETE_DIR", "Deleted file: %s", full_path);
                    }
                }
            }
        }

       if(dir){ closedir(dir); }

        // Retry deleting the now-empty directory
        int retries = 0;
        while (rmdir(path) != 0 && retries < MAX_RETRIES) {
            ESP_LOGW( "DELETE_DIR", "Failed to remove directory: %s, retrying... [%d]", path, retries + 1);
            vTaskDelay(pdMS_TO_TICKS(100));
            retries++;
        }

        if (retries == MAX_RETRIES) {
            ESP_LOGE( "DELETE_DIR", "Failed to delete directory after retries: %s", path);
            return ESP_FAIL;
        }

        ESP_LOGI( "DELETE_DIR", "Deleted directory: %s", path);
        return ESP_OK;
    } 
    
    // If it's a file, try to remove it
    int retries = 0;
    while (unlink(path) != 0 && retries < MAX_RETRIES) {
        ESP_LOGW( "DELETE_DIR", "Failed to delete file: %s, retrying... [%d]", path, retries + 1);
        vTaskDelay(pdMS_TO_TICKS(100));
        retries++;
    }

    if (retries == MAX_RETRIES) {
        ESP_LOGE( "DELETE_DIR", "Failed to delete file after retries: %s", path);
        return ESP_FAIL;
    }

    ESP_LOGI( "DELETE_DIR", "Deleted file: %s", path);
    return ESP_OK;
}

/*void list_folders(const char *base_path){
	
    DIR *dir;
    
    struct dirent *entry;
    
    struct stat st;
    
    char path[286];

    // Open the directory
    dir = opendir(base_path);
    if (!dir) {
         //printf("Failed to open directory: %s\n", base_path);
        return;
    }

     //printf("Scanning folder: %s\n", base_path);

    // Read directory entries
    while ((entry = readdir(dir)) != NULL) {
	     
		
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;  // Skip . and ..
        }

        snprintf(path, sizeof(path), "%s/%s", base_path, entry->d_name);

        // Get file/directory status
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
			
             //printf("Found Folder: %s\n", entry->d_name);
            list_folders(path);  // Recursively check subfolders
        } else {
             //printf("Found File: %s\n", entry->d_name);
        }
        
    }

    closedir(dir);
}
*/
bool OPEN_FILE_WRITE_DATA(FILE *file ,const char SD_FILE_PATH[150],char CSV_DATA[514] , uint16_t CSV_DATA_len){
   
    if(CSV_DATA == NULL || CSV_DATA_len <= 0 || file == NULL ||SD_FILE_PATH  == NULL ){
    ESP_LOGE("OPEN_FILE_WRITE_HEADER_DATA", "CSV_DATA OR FILE is null");
    return false;
    }


         if(CSV_DATA_len > 511){
           CSV_DATA_len = 511;
           }


        if(CSV_DATA_len < 511){
           memset(CSV_DATA + CSV_DATA_len , ' ', 511 - CSV_DATA_len);
         }
    
     CSV_DATA[511] = '\n';
     CSV_DATA[512] = '\0'; 
    
    if (strlen(CSV_DATA) < 500 || strlen(CSV_DATA) > 513){
	    ESP_LOGE("OPEN_FILE_WRITE_HEADER_DATA", "Unexpected CSV length: %d", strlen(CSV_DATA));
        ESP_LOGE("OPEN_FILE_WRITE_HEADER_DATA", "CSV data truncated or data is less data size than Original len param: %d", CSV_DATA_len);
        return false;
    }
   
  if(REPORT_DEBUG){   ESP_LOGI("OPEN_FILE_WRITE_HEADER_DATA", "ORIGINAL CSV Data[%d] : %s |",CSV_DATA_len,CSV_DATA); }
   
     int written_len = 0;
     uint8_t retry =0;
     rewrite:
     
         written_len = fprintf(file, "%s", CSV_DATA);
        if (written_len < 0){
            ESP_LOGE("OPEN_FILE_WRITE_DATA", "Failed to write data to file: %s | Error: %s", SD_FILE_PATH, strerror(errno));
           if(++retry <= MAX_SD_WRITE_READ_RETRIES){
           vTaskDelay(50  / portTICK_PERIOD_MS);
           goto rewrite;
           }else{return false;}
        }
        
       if(REPORT_DEBUG){ ESP_LOGI("OPEN_FILE_WRITE_HEADER_DATA", "Data written to Path %s || Bytes: %d", SD_FILE_PATH, written_len); }

        return true;
  
}


esp_err_t LOG__FILE_FOLDER_SDCARD_impl(uint8_t SLAVE_POS,const char *DCN_MAIN_FOLDER,const  char *SLAVE_MAIN_FOLDER, const char *SUB_FOLDER_NAME, const char *FILE_NAME, const char *CREATE_DATE_TIME, const char *company_make, const char *make_model) {
    

// MOUNT_POINT/ DCN_MAIN_FOLDER(sr no) / SLAVE_MAIN_FOLDER (created folder )/ SUB_FOLDER_NAME(slave- device) / FILE_NAME

  if(SD_CARD_INITALIZE_SUCCESS_FLAG){
	
	uint8_t retry = 0;
    FILE *  file;   	
    struct stat st;   
   static char folder_sub_path[70],FOLDER_path[120],SUB_FOLDER_path[170] ,FILE_path[180];
   char CSV_DATA_TEMP[514];    
   uint16_t CSV_DATA_len = 0;
 
    snprintf(folder_sub_path, sizeof(folder_sub_path),"%s/%s",MOUNT_POINT,sanitize_filename(DCN_MAIN_FOLDER));
    if(stat(folder_sub_path, &st) == 0){
       if(REPORT_DEBUG){ ESP_LOGI("LOG_FILE_FOLDER_SDCARD","DCN_MAIN_FOLDER already exists: %s", folder_sub_path); }
    }else{
		//vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);  
       if(REPORT_DEBUG){ ESP_LOGW("LOG_FILE_FOLDER_SDCARD","DCN_MAIN_FOLDER Folder DOES NOT EXIST: %s", FOLDER_path);}
        
       if(mkdir(folder_sub_path, 0755) == 0){	  
        if(REPORT_DEBUG){ ESP_LOGW("LOG_FILE_FOLDER_SDCARD","DCN_MAIN_FOLDER Folder CREATED: %s", FOLDER_path);   }
        }else{
        ESP_LOGW("LOG_FILE_FOLDER_SDCARD","Failed to create DCN MAIN folder: %s\nError: %s", folder_sub_path, strerror(errno));
        return ESP_FAIL;
        }
    }

      snprintf(FOLDER_path, sizeof(FOLDER_path), "%s/%s", folder_sub_path, sanitize_filename(SLAVE_MAIN_FOLDER)); 
      if(stat(FOLDER_path, &st) == 0){
		  
		 if(REPORT_DEBUG){  ESP_LOGI("LOG_FILE_FOLDER_SDCARD","MAIN Folder already exists: %s", FOLDER_path); }
		 
         //printf("------------------------------FOLDER DETAILS---------------------------------------------\n");
         //printf("FOLDER PATH: %s\n", folder_path);
         //printf("Size: %ld bytes\n", (long) st.st_size);
         //printf("Last Access Time: %s", ctime(&st.st_atime));
         //printf("Last Modification Time: %s", ctime(&st.st_mtime));
         //printf("Last Status Change Time: %s", ctime(&st.st_ctime));
       //  //printf("Permissions: %lo\n", (unsigned long) st.st_mode);
      //   //printf("Hard Links: %d\n", (int) st.st_nlink);
        
    }else{
		 //vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);  
        if(REPORT_DEBUG){ ESP_LOGW("LOG_FILE_FOLDER_SDCARD"," MAIN Folder DOES NOT EXIST:  %s\n", FOLDER_path);  }
        if(mkdir(FOLDER_path, 0777) == 0){
			
			 retry = 0;
             retry_folder_META_DCN_FILE_open:
             
             vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
             
			 snprintf(FILE_path, sizeof(FILE_path),"%s/%s.txt",FOLDER_path,"META_DCN_FILE");
		    
		     file = fopen(FILE_path, "a+");  ///META FILE
		      if(!file){
                  ESP_LOGE("LOG_FILE_FOLDER_SDCARD", "Failed to open file: %s (err: %s)", FILE_path, strerror(errno));
                  HANDLE_SD_CARD_ERROR();
                  if (++retry < MAX_RETRIES) goto retry_folder_META_DCN_FILE_open;
             
               }else{
				   
		         fseek(file, 0, SEEK_END);
                 if(ftell(file) == 0){
					  memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP));
                    //fprintf(file,"%s,%s,%s,%s\n",SLAVE_MAIN_FOLDER,CREATE_DATE_TIME,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
                    CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"%s,%s,%s,%s",SLAVE_MAIN_FOLDER,CREATE_DATE_TIME,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING);
			        OPEN_FILE_WRITE_DATA(file,FILE_path ,CSV_DATA_TEMP ,CSV_DATA_len);	
                 }
                 
                 if(file){  fclose(file);}
                 }
			
       }else{
			
           ESP_LOGW("LOG_FILE_FOLDER_SDCARD","Failed to create NEW SLAVE MAIN folder: %s Error: %s", FOLDER_path, strerror(errno));
           return ESP_FAIL;
          
            }
    }
   
 
    
    snprintf(SUB_FOLDER_path, sizeof(SUB_FOLDER_path), "%s/%s", FOLDER_path,sanitize_filename(SUB_FOLDER_NAME)); // Construct the subfolder path DEVICE FOLDER 
    if(stat(SUB_FOLDER_path, &st) == 0){	
   if(REPORT_DEBUG){    ESP_LOGI("LOG_FILE_FOLDER_SDCARD","SUB Folder already exists: %s", SUB_FOLDER_path);  } 
    }else{	
	   vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);  	
       ESP_LOGW("LOG_FILE_FOLDER_SDCARD","SUB Folder DOES NOT EXIST:  %s\n", SUB_FOLDER_path); 
        if (mkdir(SUB_FOLDER_path, 0777) == 0){
			
		    retry = 0;
           retry_META_DCN_FILE_open:
           
		 	  vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);  
			  snprintf(FILE_path, sizeof(FILE_path),"%s/%s.txt",FOLDER_path,"META_DCN_FILE");
         
              file = fopen(FILE_path, "a+");
		       if(!file){
                  ESP_LOGE("LOG_FILE_FOLDER_SDCARD", "Failed to open file: %s (err: %s)", FILE_path, strerror(errno));
                  HANDLE_SD_CARD_ERROR();
                  if (++retry < MAX_RETRIES) goto retry_META_DCN_FILE_open;
                   return ESP_FAIL;
               }else{
				  // fprintf(file,"%s,%s,%s,%s,%s\n",SUB_FOLDER_NAME,SLAVE_MAIN_FOLDER,CREATE_DATE_TIME,company_make,make_model);
				    memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP));
				    CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"%s,%s,%s,%s,%s",SUB_FOLDER_NAME,SLAVE_MAIN_FOLDER,CREATE_DATE_TIME,company_make,make_model); 
			        OPEN_FILE_WRITE_DATA(file,FILE_path ,CSV_DATA_TEMP ,CSV_DATA_len);	
                    if(file){  fclose(file);}
                   }
                   
                
                
        }else{
			
             ESP_LOGW("LOG_FILE_FOLDER_SDCARD","Failed to create NEW SLAVE SUB_FOLDER AND META_DCN_FILE : %s Error: %s\n", SUB_FOLDER_path, strerror(errno));
             return ESP_FAIL;
        }
    }
    
    
  
/*  static char CSV_DATA_TEMP[514];    
  uint16_t CSV_DATA_len = 0;*/
 // memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP));
   retry = 0;
   retry_csv_open:
   
         vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
         snprintf(FILE_path, sizeof(FILE_path), "%s/%s.csv", SUB_FOLDER_path,sanitize_filename(FILE_NAME));
         file = fopen(FILE_path, "a+");
         if(!file){
			   ESP_LOGE("LOG_FILE_FOLDER_SDCARD", "Failed to open  file: %s (err: %s)", FILE_path, strerror(errno));
			   HANDLE_SD_CARD_ERROR();
			    if (++retry < MAX_RETRIES) goto retry_csv_open;
                   return ESP_FAIL;
               }else{
				   
                 fseek(file, 0, SEEK_END);
                 if(ftell(file) == 0){
		
					 if(REPORT_DEBUG){  ESP_LOGI("LOG_FILE_FOLDER_SDCARD"," WRITTING HEADER  AT FILE PATH: %s",FILE_path); }
					 
                        memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP));
                    // CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"%s,%s,%s,%s,%s,%s,%d,%s,%s,%s,%s,%d",CREATE_DATE_TIME,SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL,SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE,SLAVE_MAIN_FOLDER,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING,SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_ID,SLAVE_DEVICE[SLAVE_POS].SLAVE_TYPE_STR,SLAVE_DEVICE[SLAVE_POS].SLAVE_REPORT_HEADER_COUNT);
					   CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"%s,%s,%s,%s,%s,%s,%d,%s,%s,%s,%s,%d",CREATE_DATE_TIME,make_model,company_make,SLAVE_MAIN_FOLDER,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,SUB_FOLDER_NAME,1,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING,FILE_NAME,SUB_FOLDER_NAME,9);
                      
				       OPEN_FILE_WRITE_DATA(file,FILE_path ,CSV_DATA_TEMP ,CSV_DATA_len);	
				       memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP)); 
                         
        

				      if(strcmp(SUB_FOLDER_NAME, "ELECTROCHEMISTRY") == 0 || strcmp(SUB_FOLDER_NAME, "1") == 0){
						
                         // CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"SR_NO,DATE,TIME,PROCESS,PARAMETER,DEFAULT,UNIT,REF METHOD,ANALYTICAL VALUE,R_LIMIT,L_LIMIT");
                  
                      }else if(strcmp(SUB_FOLDER_NAME, "PHOTOMETER") == 0 || strcmp(SUB_FOLDER_NAME, "2") == 0){
						
				      // CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"SR_NO,DATE,TIME,PROCESS,PARAMETER,DEFAULT,UNIT,REF METHOD,ANALYTICAL VALUE,R_LIMIT,L_LIMIT");
                  
                      }else if(strcmp(SUB_FOLDER_NAME, "SAMPLES") == 0 || strcmp(SUB_FOLDER_NAME, "SAMPLE") == 0){
						
				       //  CSV_DATA_len = snprintf(CSV_DATA_TEMP, sizeof(CSV_DATA_TEMP),"SR_NO,DATE,TIME,PROCESS,PARAMETER,DEFAULT,UNIT,REF METHOD,ANALYTICAL VALUE,R_LIMIT,L_LIMIT");
                  
                    }else{
						
						      ESP_LOGE("LOG_FILE_FOLDER_SDCARD"," UNMATCH SLAVE TYPE: %s || COMPANY :  %s || MAKE : %s  \n",SUB_FOLDER_NAME,company_make,make_model);
					          if(file){  fclose(file);}
					          return ESP_FAIL;
					     }
							
					 OPEN_FILE_WRITE_DATA(file,FILE_path ,CSV_DATA_TEMP ,CSV_DATA_len);	
				      
				     } /// CHECK FILE START SEEK =0 
				     
          memset(CSV_DATA_TEMP,0,sizeof(CSV_DATA_TEMP)); 
         if(file){  fclose(file);}
         }
        
   }else{
   
        ESP_LOGE("LOG_FILE_FOLDER_SDCARD"," SD_CARD_INITALIZE_FAILED \n");
         return  ESP_FAIL;
      }
      
       return  ESP_OK;
  }

void READ_META_DATA(FILE *file){ 



}

 int READ_DATA_FROM_FILE(const char *SD_FILE_PATH, const char *file_name, int START_INDEX , int REPORT_PARAMETER_COUNT, int READ_MAX_RECORD, REPORT_LOG_STRUCT *REPORT_LOG){
  
//  REPORT_DEBUG = 1;
     struct stat file_stat;
     int retry_count = 0;

    if(FILE_WRITING_READING_FLAG == true){
		vTaskDelay(SD_CARD_RETRY_DELAY_MS / portTICK_PERIOD_MS);
	    }FILE_WRITING_READING_FLAG =  true;
	    
      restart:
        
    if (retry_count >=  MAX_SD_WRITE_READ_RETRIES){
         ESP_LOGE("READ_DATA_FROM_FILE:"," Max retries reached. Aborting operation.\n");
           FILE_WRITING_READING_FLAG = false;
           return 0;
    }
    
      //vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
      
    if (stat(SD_FILE_PATH, &file_stat) != 0){
         ESP_LOGE("READ_DATA_FROM_FILE:","READ FILE NOT AVAILABLE: %s\n", SD_FILE_PATH);
         retry_count++;
         vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
         goto restart; 
       
    }
  
 
            
    FILE *file = fopen(SD_FILE_PATH, "r");
    if (!file){
          ESP_LOGE("READ_DATA_FROM_FILE:","Failed to open file: %s\n", SD_FILE_PATH);
          retry_count++;
          vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
          goto restart; 
        
       }
    
  
    static char TEMP_READ_LINE[514];
    char *token;
    int record_count = 0;
    memset(TEMP_READ_LINE,0,sizeof(TEMP_READ_LINE));
    
     rewind(file);
     fseek(file, 0, SEEK_END);
     long size = ftell(file);
   
     rewind(file);
     record_count = (size / 512) - RECORD_META_DATA_COUNT;
    if (REPORT_DEBUG){ 
     ESP_LOGI(" READ_DATA_FROM_FILE", "TOTAL FILE SIZE: %ld bytes\n", size);
     ESP_LOGI(" READ_DATA_FROM_FILE", "CSV_DATA_RECORD_COUNT: %d", record_count); }
  
      REPORT_LOG->TOTAL_LOG_COUNT =  record_count;
      fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file);  //  CREATED INFORMATION  
       if (REPORT_DEBUG){    ESP_LOGI("READ_DATA_FROM_FILE:","HEADER INFORMATION LINE 1: %s BYTES[%d]\n",TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
        
        token = strtok(TEMP_READ_LINE, ",");
        if(token){trim_spaces(token); strncpy(REPORT_LOG->CREATED_DATE, token, sizeof(REPORT_LOG->CREATED_DATE) - 1); REPORT_LOG->CREATED_DATE[sizeof(REPORT_LOG->CREATED_DATE) - 1] = '\0';}
        
        token = strtok(NULL, ",");
        if (token) {  trim_spaces(token);strncpy(REPORT_LOG->MAKE_MODEL, token, sizeof(REPORT_LOG->MAKE_MODEL) - 1); REPORT_LOG->MAKE_MODEL[sizeof(REPORT_LOG->MAKE_MODEL) - 1] = '\0'; }
       
        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG->COMPANY_MAKE, token, sizeof(REPORT_LOG->COMPANY_MAKE) - 1); REPORT_LOG->COMPANY_MAKE[sizeof(REPORT_LOG->COMPANY_MAKE) - 1] = '\0'; }
       
         token = strtok(NULL, ",");
        //  if (token) { trim_spaces(token); strncpy(REPORT_LOG->FOLDER_NAME, token, sizeof(REPORT_LOG->FOLDER_NAME) - 1); REPORT_LOG->DCN_NAME[sizeof(REPORT_LOG->FOLDER_NAME) - 1] = '\0'; }
        if (token) { trim_spaces(token); strncpy(REPORT_LOG->FOLDER_NAME, token, sizeof(REPORT_LOG->FOLDER_NAME) - 1); REPORT_LOG->FOLDER_NAME[sizeof(REPORT_LOG->FOLDER_NAME) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG->DCN_NAME, token, sizeof(REPORT_LOG->DCN_NAME) - 1); REPORT_LOG->DCN_NAME[sizeof(REPORT_LOG->DCN_NAME) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG->DEVICE_NAME, token, sizeof(REPORT_LOG->DEVICE_NAME) - 1); REPORT_LOG->DEVICE_NAME[sizeof(REPORT_LOG->DEVICE_NAME) - 1] = '\0'; }
      
        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); REPORT_LOG->DEVICE_ID = (uint8_t)atoi(token); }
     
         token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG->DCN_MAC, token, sizeof(REPORT_LOG->DCN_MAC) - 1); REPORT_LOG->DCN_MAC[sizeof(REPORT_LOG->DCN_MAC) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token);  strncpy(REPORT_LOG->DCN_SR_NO, token, sizeof(REPORT_LOG->DCN_SR_NO) - 1); REPORT_LOG->DCN_SR_NO[sizeof(REPORT_LOG->DCN_SR_NO) - 1] = '\0'; }
        
        token = strtok(NULL, ",");
        if(token) {trim_spaces(token);  strncpy(REPORT_LOG->BATCH_ID, token, sizeof(REPORT_LOG->BATCH_ID) - 1); REPORT_LOG->BATCH_ID[sizeof(REPORT_LOG->BATCH_ID) - 1] = '\0'; }
         
        token = strtok(NULL, ",");
        if(token){trim_spaces(token);  strncpy(REPORT_LOG->REPORT_TYPE, token, sizeof(REPORT_LOG->REPORT_TYPE) - 1); REPORT_LOG->REPORT_TYPE[sizeof(REPORT_LOG->REPORT_TYPE) - 1] = '\0'; }
       
        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); REPORT_LOG->REPORT_PAARAM_HEADER_COUNT = (uint8_t)atoi(token); }
    
        uint8_t REPORT_PARAMETER = REPORT_LOG->REPORT_PAARAM_HEADER_COUNT;

     
             //printf("REPORT_LOG->DCN_MAC:%s \n",REPORT_LOG->DCN_MAC);
             //printf("REPORT_LOG->DCN_SR_NO:%s \n",REPORT_LOG->DCN_SR_NO);
             //printf("REPORT_LOG->DCN_NAME :%s \n",REPORT_LOG->DCN_NAME);
             //printf("REPORT_LOG->COMPANY_MAKE :%s \n",REPORT_LOG->COMPANY_MAKE);
             //printf("REPORT_LOG->MAKE_MODEL :%s \n",REPORT_LOG->MAKE_MODEL);
             //printf("REPORT_LOG->DEVICE_NAME :%s \n",REPORT_LOG->DEVICE_NAME);
             //printf("REPORT_LOG->BATCH_ID :%s \n",log_entry->BATCH_ID);
//////////////////////////////////////////////////////////////////////////////////////////////////

    memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
   fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file);  //  CREATED INFORMATION  
    

   
 if (REPORT_DEBUG){   ESP_LOGI("READ_DATA_FROM_FILE:","HEADER LINE 2: %s BYTES[%d]\n",TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
   
    rewind(file);
   skip_header_size = 0;
   long file_position = 0;
   
   if(START_INDEX == 0 || START_INDEX == 1){   //// sKIPP
 
	 memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
 
   if(fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){    // Skip meta TEMP_READ_LINE
       skip_header_size += strlen(TEMP_READ_LINE);
    }
    
     memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
  
    if (fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){
        skip_header_size += strlen(TEMP_READ_LINE);
       }  
       //////////////////
       	 memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
 
   if(fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){    // Skip meta TEMP_READ_LINE
       skip_header_size += strlen(TEMP_READ_LINE);
    }
    
     memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
  
    if (fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){
        skip_header_size += strlen(TEMP_READ_LINE);
       }  
       
       	 memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
 
   if(fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){    // Skip meta TEMP_READ_LINE
       skip_header_size += strlen(TEMP_READ_LINE);
    }
    
     memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
  
    if (fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file)){
        skip_header_size += strlen(TEMP_READ_LINE);
       }  
       
          
    file_position =  skip_header_size; 
    if(REPORT_DEBUG){  ESP_LOGW("READ_DATA_FROM_FILE", "SKIPPED HEADR LINES TWO BYTES = %zu ", skip_header_size); }
   
   }else{ 
	   
	     skip_header_size = 1024;
	     file_position =  START_INDEX * 512 + skip_header_size; 
      
        }  

     
    if(file_position > 0 && file_position <= size ){
	       fseek(file, file_position ,SEEK_SET);
            ESP_LOGW("READ_DATA_FROM_FILE:"," STARTING READING FILE PSITION FROM: %ld\n", file_position);
   
    }else{
		 rewind(file);
		 }
	   
    if (REPORT_LOG == NULL || REPORT_LOG->REPORT_PARAM == NULL){
       ESP_LOGE("READ_DATA_FROM_FILE", "REPORT_LOG or REPORT_PARAM is NULL");
       if (file) { fclose(file); } 
       FILE_WRITING_READING_FLAG = false;
       return 0;
      }
      
   if (REPORT_DEBUG){   ESP_LOGI("READ_DATA_FROM_FILE", "TOTAL HEADER_PARAMETER %d",REPORT_PARAMETER); }

    record_count = 0;
    while(file !=  NULL && fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file) && record_count < READ_MAX_RECORD ){

	if (REPORT_DEBUG){  printf("LOG DATA TEMP_READ_LINE[%d] :%s BYTES:%d \n",record_count + 1,TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
	   
        STRCT_REPORT_PARAM *log_entry = &REPORT_LOG->REPORT_PARAM[record_count];
         
         token = strtok(TEMP_READ_LINE, ",");
       // if(token){   log_entry->SR_NO = (uint32_t)token;}


        if (token) {trim_spaces(token); log_entry->SR_NO = (uint32_t)strtoul(token, NULL, 10); }

        token = strtok(NULL, ",");
        if(token){trim_spaces(token); strncpy(log_entry->DATE, token, sizeof(log_entry->DATE) - 1); log_entry->DATE[sizeof(log_entry->DATE) - 1] = '\0';}

         token = strtok(NULL, ",");
        if(token){trim_spaces(token); strncpy(log_entry->TIME, token, sizeof(log_entry->TIME) - 1); log_entry->TIME[sizeof(log_entry->TIME) - 1] = '\0'; }
        

         // printf("log_entry->DATE :%s \n",log_entry->DATE);
        // printf("log_entry->TIME: %s \n",log_entry->TIME);

         token = strtok(NULL, ","); // SAMPLE ID  
        // printf("log_entry->DEVICE NAME :%s \n",token);
         token = strtok(NULL, ","); /// USER 
        // printf("log_entry->DEVICE BATCH :%s \n",token);
          
           for (int i = 0; i < REPORT_PARAMETER ; i++){
			
			token = strtok(NULL, ",");
            if(token && i <= REPORT_PARAMETER){
				
				trim_spaces(token);
                strncpy((&log_entry->PARAMETER_1)[i], token,  sizeof((&log_entry->PARAMETER_1)[i]) - 1);  
                (&log_entry->PARAMETER_1)[i][sizeof((&log_entry->PARAMETER_1)[i]) -1] = '\0';
                // printf("PARAMETER_%d :%s \n",i,(&log_entry->PARAMETER_1)[i]);
               
           }else{
			   
			    ESP_LOGE("READ_DATA_FROM_FILE","ERROR PARAMETER_%d :%s \n",i,(&log_entry->PARAMETER_1)[i]);
			    strncpy((&log_entry->PARAMETER_1)[i], "--",  sizeof((&log_entry->PARAMETER_1)[i]) - 1);  
                (&log_entry->PARAMETER_1)[i][sizeof((&log_entry->PARAMETER_1)[i]) -1] = '\0';
             }
        }
        
       
        record_count++;
        memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
     
      }//WHILE

      if(file){fclose(file);}

       
       REPORT_LOG->CURRENT_LOG_COUNT = record_count;
       REPORT_LOG->AVAILABLE_LOG_COUNT = START_INDEX - REPORT_LOG->CURRENT_LOG_COUNT ;
     
  if (REPORT_DEBUG){    ESP_LOGI("READ_DATA_FROM_FILE:","READ RECOURD LOG COUNT : %d",record_count ); }
  // REPORT_DEBUG = 0; 

      FILE_WRITING_READING_FLAG = false;
      return record_count;
}
     

static const char * const TEST_HEADERS[] ={
    "DATE",
    "TIME",
    "PROCESS DEVICE",
    "PARAMETER",
    "DEFAULT",
     "UNIT",
    "REF METHOD",
    "ANALYTICAL",
    "R_LIMIT",
    "L_LIMIT",
    "LOCATION"
};

cJSON  *READ_DATA_convert_to_json( int record_count,uint8_t  REPORT_PARAMETER, REPORT_LOG_STRUCT *REPORT_LOG){
	   
    ESP_LOGI("STACK","Free stack: %lu bytes",(unsigned long)uxTaskGetStackHighWaterMark(NULL));
     if(REPORT_LOG  == NULL || REPORT_PARAMETER <= 0 || record_count <= 0){
        ESP_LOGE("READ_DATA_convert_to_json:","REPORT_LOG NULL ERROR "); 
        return NULL;
     }
     if (REPORT_DEBUG){    ESP_LOGI("READ_DATA_convert_to_json:","READ RECOURD LOG COUNT : %d",record_count ); }
     if (REPORT_DEBUG){   ESP_LOGI("READ_DATA_convert_to_json", "TOTAL HEADER_PARAMETER %d",REPORT_LOG->REPORT_PAARAM_HEADER_COUNT); }

      if (REPORT_DEBUG){   ESP_LOGI("READ_DATA_convert_to_json", "TOTAL HEADER_PARAMETER : %s",  REPORT_LOG->REPORT_TYPE); }

	  cJSON *root   = cJSON_CreateObject();
	   if (!root) return NULL;
	   
	  cJSON *REPORT     = cJSON_CreateObject();
	   if (!REPORT) { if (root){  cJSON_Delete(root);} return NULL; }
	   
	  
	   char ** headers = NULL;
        int        header_count = 0;

       ESP_LOGW("READ_DATA_convert_to_json:","TEST 1 "); 
    
//      if(strcmp(REPORT_LOG->REPORT_TYPE,"ELECTROCHEMISTRY") == 0 || strcmp(REPORT_LOG->REPORT_TYPE,"1") == 0 ){

//           const char *ELECTROCHEMISTRY[] = {"DATE","TIME","PROCESS","PARAMETER","DEFAULT","REF METHOD","ANALYTICAL VALUE","UNIT","LOCATION"};
//            headers = ELECTROCHEMISTRY;
//           header_count = sizeof(ELECTROCHEMISTRY) / sizeof(ELECTROCHEMISTRY[0]);   
     
//       }else if(strcmp(REPORT_LOG->REPORT_TYPE,"PHOTOMETER") == 0 || strcmp(REPORT_LOG->REPORT_TYPE,"2") == 0  ){

//          const char *PHOTOMETER[] =  {"DATE","TIME","PROCESS","PARAMETER","DEFAULT","REF METHOD","ANALYTICAL VALUE","UNIT","LOCATION"};
//         headers = PHOTOMETER;
//         header_count = sizeof(PHOTOMETER) / sizeof(PHOTOMETER[0]);
 
//       }else if(strcmp(REPORT_LOG->REPORT_TYPE,"SAMPLES") == 0 || strcmp(REPORT_LOG->REPORT_TYPE,"SAMPLE") == 0  ){

//          const char *SAMPLES[] =  {"DATE","TIME","PROCESS","PARAMETER","DEFAULT","REF METHOD","ANALYTICAL VALUE","UNIT","LOCATION"};
//         headers = SAMPLES;
//         header_count = sizeof(SAMPLES) / sizeof(SAMPLES[0]);
 
//    }else{
		
//          ESP_LOGE("READ_DATA_convert_to_json","UNMATCH SLAVE TYPE: %s  COMPANY :%s MAKE :%s",REPORT_LOG->REPORT_TYPE ,REPORT_LOG->COMPANY_MAKE,REPORT_LOG->MAKE_MODEL);
//          const char *default_headers[] ={"DATE","TIME","PROCESS","PARAMETER","DEFAULT","REF METHOD","ANALYTICAL VALUE","UNIT","LOCATION"};
//          headers = default_headers;
//          header_count = sizeof(default_headers) / sizeof(default_headers[0]);
     
//          }

          headers = TEST_HEADERS;
          header_count = sizeof(TEST_HEADERS) / sizeof(TEST_HEADERS[0]);
         
         cJSON *log_header = cJSON_CreateArray();
	   if (!log_header) { ESP_LOGE("READ_DATA_convert_to_json:","log_header OBJ ERROR:");  if (root){  cJSON_Delete(REPORT); cJSON_Delete(root);} return NULL; }
	      
	   ESP_LOGW("READ_DATA_convert_to_json:","TEST 2 header_count : %d", header_count); 
         
    ESP_LOGI("STACK","Free stack: %lu bytes",(unsigned long)uxTaskGetStackHighWaterMark(NULL));
  
    for (uint8_t i = 0; i < header_count; i++){
     
        ESP_LOGW("READ_DATA_convert_to_json","ADDING HEADER [%d] : %s",i,headers[i]);
          cJSON *item = cJSON_CreateString(headers[i]);
      if (item == NULL){
        ESP_LOGE("READ_DATA_convert_to_json","HEADER CREATE FAILED [%d]",i);
        cJSON_Delete(log_header);
        cJSON_Delete(REPORT);
        cJSON_Delete(root);
        return NULL;
    }
		cJSON_AddItemToArray(log_header,item);
         
    }


	   ESP_LOGW("READ_DATA_convert_to_json:","TEST 2.1"); 

        cJSON_AddItemToObject(REPORT,"LOGS_HEADER", log_header);
       
       cJSON_AddNumberToObject(REPORT, "LOG_COUNT", record_count);
       cJSON_AddNumberToObject(REPORT, "CURRENT_REPORT_LOG", REPORT_LOG->CURRENT_LOG_COUNT);
       cJSON_AddNumberToObject(REPORT, "TOTAL_REPORT_LOG", REPORT_LOG->TOTAL_LOG_COUNT);
       cJSON_AddNumberToObject(REPORT, "AVAILABLE_REPORT_LOG", REPORT_LOG->AVAILABLE_LOG_COUNT);
	   cJSON_AddNumberToObject(REPORT, "HEADER_COUNT", REPORT_LOG->REPORT_PAARAM_HEADER_COUNT + 2);
	   cJSON_AddStringToObject(REPORT, "HEADER_TYPE", REPORT_LOG->REPORT_TYPE);
       cJSON_AddStringToObject(REPORT, "DCN_MAC", REPORT_LOG->DCN_MAC);
       cJSON_AddStringToObject(REPORT, "DCN_SR_NO", REPORT_LOG->DCN_SR_NO);
	   cJSON_AddStringToObject(REPORT, "DCN_NAME", REPORT_LOG->DCN_NAME);
   
          ESP_LOGW("READ_DATA_convert_to_json:","TEST 3 "); 
          
    //    cJSON *META_DETAILS_OBJ = cJSON_CreateObject();
	//    if (!META_DETAILS_OBJ) { ESP_LOGE("READ_DATA_convert_to_json:","META_DETAILS_OBJ OBJ ERROR:");  if (root){  cJSON_Delete(REPORT); cJSON_Delete(root);} return NULL; }  // cJSON_Delete(REPORT);  //cJSON_Delete(REPORT); cJSON_Delete(log_header);
	
    //     cJSON_AddItemToObject(REPORT,"META_DETAILS", META_DETAILS_OBJ);
     
        ESP_LOGW("READ_DATA_convert_to_json:","TEST 4 "); 

        cJSON *json_array = cJSON_CreateArray(); 
         if (!json_array) {  ESP_LOGE("READ_DATA_convert_to_json:","json_array OBJ ERROR:"); if (root){cJSON_Delete(REPORT); cJSON_Delete(root);} return NULL; } // 
     
         ESP_LOGW("READ_DATA_convert_to_json:","TEST 5 "); 

         for (int i = 0; i < record_count; i++){
		
         ESP_LOGW("READ_DATA_convert_to_json:","TEST 5 [%d]",i); 

       cJSON *log_entry = cJSON_CreateArray();  
       if (!log_entry) {  ESP_LOGE("READ_DATA_convert_to_json:","log_entry OBJ ERROR:"); if (root){ cJSON_Delete(REPORT); cJSON_Delete(json_array);  cJSON_Delete(root);} return NULL; }  // cJSON_Delete(REPORT);

       cJSON_AddItemToArray(log_entry, cJSON_CreateString(REPORT_LOG->REPORT_PARAM[i].DATE));
       cJSON_AddItemToArray(log_entry, cJSON_CreateString(REPORT_LOG->REPORT_PARAM[i].TIME));
       
       
           for(int j = 0; j < REPORT_LOG->REPORT_PAARAM_HEADER_COUNT; j++){
              ESP_LOGW("READ_DATA_convert_to_json:","TEST 6 [%d]",j); 
                 cJSON_AddItemToArray(log_entry, cJSON_CreateString((&REPORT_LOG->REPORT_PARAM[i].PARAMETER_1)[j]));  
            }
            ESP_LOGW("READ_DATA_convert_to_json:","TEST 7 ");
           cJSON_AddItemToArray(json_array, log_entry);
   }

        ESP_LOGW("READ_DATA_convert_to_json:","TEST 8 ");
        cJSON_AddItemToObject(REPORT,"REPORT_LOGS", json_array);
        cJSON_AddItemToObject(root,"SD_LOG_RECORD", REPORT);

     return root;
    
}


///192.168.0.114/REPORT_LOGS?FILE_PATH=/sdcard/260902-21000101/DEFAULT_FOLDER/ELECTROCHEMISTRY/HEMANT.csv&PATH_TYPE=SUB_FILE&PAGE_NO=1&LOG_START=1&MAX_LOG_COUNT=20&LOG_END=20
// {
//     "SD_LOG_RECORD": {
//         "LOGS_HEADER": [
//             "DATE",
//             "TIME",
//             "PARAMETER",
//             "DEFAULT",
//             "REF METHOD",
//             "ANALYTICAL VALUE",
//             "UNIT",
//             "LOCATION"
//         ],
//         "LOG_COUNT": 4,
//         "CURRENT_REPORT_LOG": 4,
//         "TOTAL_REPORT_LOG": 4,
//         "AVAILABLE_REPORT_LOG": 65532,
//         "TOTAL_REPORT_LOG": 4,
//         "HEADER_COUNT": 8,
//         "HEADER_TYPE": "ELECTROCHEMISTRY",
//         "META_DETAILS": {
//             "DCN_MAC": "08:3A:8D:0D:2E:AC",
//             "DCN_SR_NO": "260902-21000101",
//             "DCN_NAME": "DCN-260902-21000101",
//             "PROCESS_NAME": "ELECTROCHEMISTRY",
//             "CREATED_DATE": "2026/09/07-17:29:24",
//             "COMPANY_MAKE": "LOVIBOND",
//             "MAKE_MODEL": "SENSODIRECT_150",
//             "USER_ID": 1,
//             "SAMPLE_ID": "HEMANT"
//         },
//         "REPORT_LOGS": [
//             [
//                 "2026/09/07",
//                 "17:29:48",
//                 "PH",
//                 "30.00 (C)",
//                 "REF_METHOD",
//                 "2.85",
//                 "pH",
//                 "EMERTECH OFFICE     "
//             ],
//             [
//                 "2026/09/07",
//                 "17:29:53",
//                 "DO",
//                 "0.00 (C)",
//                 "REF_METHOD",
//                 "0.00",
//                 "% O2",
//                 "EMERTECH OFFICE     "
//             ],
//             [
//                 "2026/09/07",
//                 "17:30:03",
//                 "TDS",
//                 "0.00 (C)",
//                 "REF_METHOD",
//                 "0.00",
//                 "ppm",
//                 "EMERTECH OFFICE     "
//             ],
//             [
//                 "2026/09/07",
//                 "17:30:11",
//                 "PH",
//                 "30.00 (C)",
//                 "REF_METHOD",
//                 "0.00",]
//                 }}}

 esp_err_t REPORT_FILE_LOGS_GET_HANDLER_impl(httpd_req_t *req){
	
    #define MAX_FILE_PATH 100
    #define MAX_LOG_STR   10
    #define MAX_RECORDS   100
    #define LOGS_PER_PAGE 20

    char FILE_PATH[MAX_FILE_PATH] =   {0};
    char LOG_START_STR[MAX_LOG_STR] = {0};
    char LOG_END_STR[MAX_LOG_STR] =   {0};
     char PAGE_NO_STR[5];
     char MAX_LOG_COUNT_STR[6];
     
 //   int LOG_START, LOG_END, LOGS_COUNT;
     int  PAGE_NO,MAX_LOG_COUNT;
     

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    httpd_resp_set_hdr(req, "Connection", "keep-alive"); 



    AUTH_CONTEXT_t auth_ctx ;
     if(user_authentication_enabled_flag == true){
        err =  JWT_AUTHORIZE_REQUEST(req, USER_ROLE_NONE, &auth_ctx);
        if (err != ESP_OK) {
            ESP_LOGW("REPORT_FILE_LOGS_GET_HANDLER", "JWT_AUTHORIZE_REQUEST ERROR: %s %s", req->uri, esp_err_to_name(err));
            send_unauthorized(req, err, true);
            return ESP_FAIL;
        }
     }else{  ESP_LOGW("REPORT_FILE_LOGS_GET_HANDLER", "User authentication is disabled. Allowing access to all users."); }

    size_t buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len <= 5) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING QUERY PARAMETERS");
        return ESP_FAIL;
    }

    char *buf = malloc(buf_len);
    if (!buf) {
        ESP_LOGE("REPORT_LOG_DATA", "Memory allocation failed for query string.");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SERVER MEMORY ISSUE");
        return ESP_FAIL; 
    }


    if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK) {
		
        ESP_LOGE("REPORT_LOG_DATA", "Failed to extract query string.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "QUERY STRING PARSE ERROR");
        return ESP_FAIL;
    }

    ESP_LOGI("REPORT_LOG_DATA","Query String: %s", buf);
    
     if  (httpd_query_key_value(buf,"LOG_START", LOG_START_STR, sizeof(LOG_START_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "PAGE_NO", PAGE_NO_STR, sizeof(PAGE_NO_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "MAX_LOG_COUNT", MAX_LOG_COUNT_STR, sizeof(MAX_LOG_COUNT_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "LOG_END", LOG_END_STR, sizeof(LOG_END_STR)) != ESP_OK) {
			 
         ESP_LOGE("REPORT_LOG_DATA", "Missing LOG_START,LOG_END,MAX_LOG_COUNT  ");
         
       if(buf !=NULL){
		free(buf);
		buf = NULL;
	    }
         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING LOG RANGE OR PAGE NO QUERY");
         return ESP_FAIL;
    }

    if (httpd_query_key_value(buf, "FILE_PATH", FILE_PATH, sizeof(FILE_PATH)) != ESP_OK || strlen(FILE_PATH) == 0) {
		
        ESP_LOGE("REPORT_LOG_DATA", "Invalid or missing FILE_PATH parameter.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING FILE_PATH QUERY");
        return ESP_FAIL;
    }

    url_decode(FILE_PATH);  

    struct stat file_stat;
    
    if (stat(FILE_PATH, &file_stat) != 0) {
		
        ESP_LOGE("REPORT_LOG_DATA", "File does not exist: %s", FILE_PATH);
        if(buf !=NULL){
		free(buf);
		buf = NULL;
	    };
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "FILE NOT FOUND");
        return ESP_FAIL;
    }

  
    if(buf !=NULL){
		free(buf);
		buf = NULL;
	}

       
     MAX_LOG_COUNT= atoi(MAX_LOG_COUNT_STR)  ;
     PAGE_NO = atoi(PAGE_NO_STR); 
    
      if ( PAGE_NO < 1  || MAX_LOG_COUNT <= 0 ){
		
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID PAGE_NOOR MAX_LOG_COUNT");
        // SETTING_TRANSMISSION_STATUS_FLAG = true;
        //  MQTT_REPORT_TASK_FLAG =  true;
        return ESP_FAIL;
    }
    

//    SETTING_TRANSMISSION_STATUS_FLAG = false;
//    MQTT_REPORT_TASK_FLAG = false;
   
    if(! SD_CARD_INITALIZE_SUCCESS_FLAG){
		 httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SD CARD ERROR NOT INITALIZE");
	 	//  SETTING_TRANSMISSION_STATUS_FLAG = true;
	 	//   MQTT_REPORT_TASK_FLAG =  true;
		  return ESP_FAIL;
	}
	

	// Calculate file position based on page number
    
     int START_INDEX = (PAGE_NO - 1) * LOGS_PER_PAGE;
     
     int RECORDS_TO_READ = LOGS_PER_PAGE;
     
    if ( MAX_LOG_COUNT < START_INDEX + RECORDS_TO_READ){
		
        RECORDS_TO_READ = MAX_LOG_COUNT ;
  
    }else{  RECORDS_TO_READ = LOGS_PER_PAGE; }
    


 /*    //printf("START_INDEX :%d \n",START_INDEX);
    
     //printf("RECORDS_TO_READ :%d \n",RECORDS_TO_READ);
   
    LOG_START = atoi(LOG_START_STR);
     
     if (LOG_START <=0){
		 
    READ_FILE_RECORD_LAST_position = 0;
    
    }
    
    LOG_END = atoi(LOG_END_STR);

    if (LOG_START < 0 || LOG_END <= LOG_START) {
		
        ESP_LOGE("REPORT_LOG_DATA", "Invalid LOG_START or LOG_END values.");
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "INVALID LOG RANGE");
        
        return ESP_FAIL;
    }

    LOGS_COUNT = LOG_END - LOG_START;

    // ✅ Check available heap memory before allocation
    */
    
    size_t required_memory = (RECORDS_TO_READ + 1) * sizeof(STRCT_REPORT_PARAM);
    size_t free_heap = esp_get_free_heap_size(); 
    if (required_memory > free_heap){	
        ESP_LOGE("REPORT_LOG_DATA", "Insufficient memory. Needed: %zu bytes, Available: %zu bytes", required_memory, free_heap);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "MEMORY ALLOCATION FAILURE");
        //SETTING_TRANSMISSION_STATUS_FLAG = true;
         //MQTT_REPORT_TASK_FLAG =  true;
        return ESP_FAIL;
    }

  

    REPORT_LOG.REPORT_PARAM = malloc(required_memory);
    if(REPORT_LOG.REPORT_PARAM == NULL){
        ESP_LOGE("REPORT_LOG_DATA", "Failed to allocate memory for log records.");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "MEMORY ALLOCATION FAILURE");
       // SETTING_TRANSMISSION_STATUS_FLAG = true;
      //  MQTT_REPORT_TASK_FLAG =  true;
        return ESP_FAIL;
    }memset(REPORT_LOG.REPORT_PARAM, 0, required_memory);

   
    int records_read = READ_DATA_FROM_FILE(FILE_PATH, "hh",START_INDEX, 6,RECORDS_TO_READ , &REPORT_LOG);
    if (records_read <= 0){
        ESP_LOGE("REPORT_LOG_DATA", "NO RECORDS AVAILABLE read from file.");
        if (REPORT_LOG.REPORT_PARAM){
        free(REPORT_LOG.REPORT_PARAM);
        REPORT_LOG.REPORT_PARAM = NULL;
        }
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "NO RECORDS AVAILABLE");
       // SETTING_TRANSMISSION_STATUS_FLAG = true;
        FILE_WRITING_READING_FLAG =  false;
         //MQTT_REPORT_TASK_FLAG =  true;
         return ESP_FAIL;
    }
    
    
    cJSON *root = READ_DATA_convert_to_json(records_read, 7, &REPORT_LOG);
      if (REPORT_LOG.REPORT_PARAM){
        free(REPORT_LOG.REPORT_PARAM);
        REPORT_LOG.REPORT_PARAM = NULL;
      }
    
  
    if (!root){
	    ESP_LOGE("REPORT_LOG_DATA", "Failed to create JSON object.");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON CONVERSION ERROR");
       // SETTING_TRANSMISSION_STATUS_FLAG = true;
        FILE_WRITING_READING_FLAG =  false;
       // MQTT_REPORT_TASK_FLAG =  true;
        return ESP_FAIL;
      }
	
	 
   TEMP_CHAR_STR  = cJSON_PrintUnformatted(root);
    if (root){ cJSON_Delete(root);}
  if(TEMP_CHAR_STR){
	//ESP_LOGE("REPORT_LOG_DATA"," LOG_DATA : %s",TEMP_CHAR_STR);
	 httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, TEMP_CHAR_STR, HTTPD_RESP_USE_STRLEN);
     if (TEMP_CHAR_STR){free(TEMP_CHAR_STR);TEMP_CHAR_STR = NULL;}
    
    }else{
		  ESP_LOGE("REPORT_LOG_DATA", "Failed to  JSON data.");
          httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON SERIALIZATION ERROR");
         // SETTING_TRANSMISSION_STATUS_FLAG = true;
          FILE_WRITING_READING_FLAG =  false;
          //MQTT_REPORT_TASK_FLAG =  true;
          return ESP_FAIL;
	}
    
  
    
    
  // SETTING_TRANSMISSION_STATUS_FLAG = true;
   FILE_WRITING_READING_FLAG =  false;
   // MQTT_REPORT_TASK_FLAG =  true;
    
    return ESP_OK;
}



// HTTP handler to send file

esp_err_t REPORT_LOG_DOWNLOAD_HANDLER_impl(httpd_req_t *req){
   
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "*");
    httpd_resp_set_hdr(req, "Connection", "keep-alive"); 
    
    #define DOWNLOAD_FILE_BUFFER_SIZE 1024
    #define MAX_FILE_PATH 100
    #define MAX_LOG_STR 10
    #define MAX_RECORDS 100
    #define LOGS_PER_PAGE 20
    char FILE_TYPE[15];
     char FILE_NAME[45];
     char FILE_FORMAT[15];
    char FILE_PATH[MAX_FILE_PATH] =   {0};
    /*char LOG_START_STR[MAX_LOG_STR] = {0};
    char LOG_END_STR[MAX_LOG_STR] =   {0};
    char PAGE_NO_STR[5];
    char MAX_LOG_COUNT_STR[6];
    int  PAGE_NO,MAX_LOG_COUNT;*/

    
    
    size_t buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len <= 1) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING QUERY PARAMETERS");
        return ESP_FAIL;
    }

    char *buf = malloc(buf_len);
    if (!buf) {
        ESP_LOGE("REPORT_LOG_DATA", "Memory allocation failed for query string.");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "SERVER MEMORY ISSUE");
        return ESP_FAIL; 
    }


    if (httpd_req_get_url_query_str(req, buf, buf_len) != ESP_OK) {
		
        ESP_LOGE("REPORT_LOG_DATA", "Failed to extract query string.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "QUERY STRING PARSE ERROR");
        return ESP_FAIL;
    }

    ESP_LOGI("REPORT_LOG_DATA","Query String: %s", buf);
    
     /*if  (httpd_query_key_value(buf,"LOG_START", LOG_START_STR, sizeof(LOG_START_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "PAGE_NO", PAGE_NO_STR, sizeof(PAGE_NO_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "MAX_LOG_COUNT", MAX_LOG_COUNT_STR, sizeof(MAX_LOG_COUNT_STR)) != ESP_OK ||
         httpd_query_key_value(buf, "LOG_END", LOG_END_STR, sizeof(LOG_END_STR)) != ESP_OK) {
			 
         ESP_LOGE("REPORT_LOG_DATA", "Missing LOG_START,LOG_END,MAX_LOG_COUNT  ");
         
       if(buf !=NULL){
		free(buf);
		buf = NULL;
	    }
         httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING LOG RANGE OR PAGE NO QUERY");
         return ESP_FAIL;
    }*/

    if (httpd_query_key_value(buf, "FILE_PATH", FILE_PATH, sizeof(FILE_PATH)) != ESP_OK || strlen(FILE_PATH) == 0){
		
        ESP_LOGE("REPORT_LOG_DATA", "Invalid or missing FILE_PATH parameter.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING FILE_PATH QUERY");
        return ESP_FAIL;
    }
    
    if (httpd_query_key_value(buf, "FILE_NAME", FILE_NAME, sizeof(FILE_NAME)) != ESP_OK || strlen(FILE_NAME) == 0){
		
        ESP_LOGE("REPORT_LOG_DATA", "Invalid or missing FILE_NAME parameter.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING FILE_NAME QUERY");
        return ESP_FAIL;
    }
    
     if (httpd_query_key_value(buf, "FILE_FORMAT", FILE_FORMAT, sizeof(FILE_FORMAT)) != ESP_OK || strlen(FILE_FORMAT) == 0){
		
        ESP_LOGE("REPORT_LOG_DATA", "Invalid or missing FILE_FORMAT parameter.");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING FILE_FORMAT QUERY");
        return ESP_FAIL;
    }

   if (httpd_query_key_value(buf, "FILE_TYPE", FILE_TYPE, sizeof(FILE_TYPE)) != ESP_OK || strlen(FILE_TYPE) == 0) {
         ESP_LOGE("REPORT_LOG_DATA", "Invalid or missing FILE_TYPE parameter.");
  
         //httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "MISSING FILE_TYPE QUERY");
         strcpy(FILE_TYPE, "download");
  }
    url_decode(FILE_PATH);  

    struct stat file_stat;
    
    if (stat(FILE_PATH, &file_stat) != 0) {
		
        ESP_LOGE("REPORT_LOG_DATA", "File does not exist: %s", FILE_PATH);
        if(buf !=NULL){
		free(buf);
		buf = NULL;
	    };
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "FILE NOT FOUND");
        return ESP_FAIL;
    }

  
    if(buf !=NULL){
		free(buf);
		buf = NULL;
	}
	
     char FILE_CONTENT_TYPE[30];
    char     content_type[30];
    char disposition_header[105];
    
    
  if(strcmp(FILE_TYPE, "view") == 0){
	strcpy(FILE_CONTENT_TYPE, "inline");
   }else if (strcmp(FILE_TYPE, "download") == 0) {
   strcpy(FILE_CONTENT_TYPE, "attachment");
   }else{
	 strcpy(FILE_CONTENT_TYPE, "inline");
   }
  
  
  if(strcmp(FILE_FORMAT, "csv") == 0){
	  
       
    strcpy(content_type, "text/csv");
    
 }else if(strcmp(FILE_FORMAT, "pdf") == 0){
	 
   strcpy(content_type, "application/pdf");
 
   
 }else if(strcmp(FILE_FORMAT, "xls") == 0){
	 
   strcpy(content_type, "application/vnd.ms-excel");
    
 }else if(strcmp(FILE_FORMAT, "audio(wav)") == 0){

	   strcpy(FILE_NAME, "audio");
	   strcpy(FILE_FORMAT, "wav");
       strcpy(content_type, "audio/wav");
       
 }else if (strcmp(FILE_FORMAT, "audio(mp3)" )== 0){
	
	 strcpy(FILE_NAME, "audio");
	 strcpy(FILE_FORMAT, "mp3");
     strcpy(content_type, "audio/mpeg");
   
 }else{
	 
	  ESP_LOGE("REPORT_LOG_DATA", "invalid FILE_FORMAT %s: ",FILE_FORMAT);
      strcpy(content_type, "application/octet-stream");  // default fallback
      strcpy(FILE_FORMAT, "bin");
  }

 
  httpd_resp_set_type(req, content_type);


  snprintf(disposition_header, sizeof(disposition_header), "%s; filename=\"%s.%s\"",FILE_CONTENT_TYPE ,sanitize_filename(FILE_NAME), FILE_FORMAT);
  httpd_resp_set_hdr(req, "Content-Disposition", disposition_header);
   
  ESP_LOGW("REPORT_LOG_DATA", "====================disposition_header %s: ",disposition_header);
  
 
    
    // SETTING_TRANSMISSION_STATUS_FLAG = false;
    // MQTT_REPORT_TASK_FLAG = false;
    vTaskDelay(100/ portTICK_PERIOD_MS);
    FILE *file;
    uint8_t retry_count = 0;
    
    
    file_restart:
    
    if (retry_count >= 3){
		
          ESP_LOGE("DOWNLOAD REPORT FILE"," Max retries reached. Aborting operation");
          httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "FILE_PATH NOT FOUND");
        //   SETTING_TRANSMISSION_STATUS_FLAG = true;
        //   MQTT_REPORT_TASK_FLAG = true;
         return ESP_FAIL;
         
    }
    
    file = fopen(FILE_PATH, "rb");
    if (!file) {    
        ESP_LOGE("JSON_PARSE", "Failed to open file: %s", FILE_PATH);
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "FILE_PATH NOT FOUND");
        retry_count++;
        vTaskDelay(100 / portTICK_PERIOD_MS);
        goto file_restart;
           
    }
    
    retry_count =0;
    restart:
   
    if (retry_count >= 3){
		
		ESP_LOGE("DOWNLOAD REPORT FILE","2 Max retries reached. Aborting operation.\n");
        
        if (file) { fclose(file); file = NULL; }
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Memory allocation failed");

        // SETTING_TRANSMISSION_STATUS_FLAG = true;
        //MQTT_REPORT_TASK_FLAG = true;
        return ESP_FAIL;
    }

       char * buffer = malloc(DOWNLOAD_FILE_BUFFER_SIZE);
       if (buffer == NULL){
			ESP_LOGE("DOWNLOAD REPORT FILE", "Failed to allocate memory for file buffer");
            retry_count++;
            vTaskDelay(100/ portTICK_PERIOD_MS);
            goto restart;
           
        }
    


      
    size_t len;
    while ((len = fread(buffer, 1, 512, file)) > 0){ 
		
        if(httpd_resp_send_chunk(req, buffer, len) != ESP_OK){
            ESP_LOGE("JSON_PARSE", "Error sending file chunk");
            fclose(file);
          if(buffer !=NULL){
             free(buffer);
             buffer = NULL;
            }
            httpd_resp_send_404(req);
            httpd_resp_sendstr_chunk(req, NULL);  // End response
            // SETTING_TRANSMISSION_STATUS_FLAG = true;
            // MQTT_REPORT_TASK_FLAG = true;
            return ESP_FAIL;
        }
          memset(buffer,0,DOWNLOAD_FILE_BUFFER_SIZE);
    }
    
    httpd_resp_sendstr_chunk(req, NULL);  // End the HTTP response
    // Clean up
    if(buffer !=NULL){
    free(buffer);
    buffer = NULL;
    }
    
    fclose(file);
    ESP_LOGI("JSON_PARSE", "File %s served successfully", FILE_PATH);
    //SETTING_TRANSMISSION_STATUS_FLAG = true;
    //MQTT_REPORT_TASK_FLAG = true;
     
     return ESP_OK;
      
}


int WRITE_DATA_TO_SBC_MQTT(const char SD_FILE_PATH[160] ,const char *data ,int TOTAL_RECORDS, int START_INDEX, int READ_MAX_RECORD,int AVAILABLE_RECORDS, bool DATA_SYNC){
	
     struct stat file_stat;
     uint8_t retry_count = 0;
     
       if(FILE_WRITING_READING_FLAG == true){
	    ESP_LOGE("WRITE_DATA_TO_SBC_MQTT:","FILE_WRITING_READING_FLAG WAITING .....[: %d ms ]\n",SD_CARD_RETRY_DELAY_MS);
		vTaskDelay(SD_CARD_RETRY_DELAY_MS / portTICK_PERIOD_MS);
	    }FILE_WRITING_READING_FLAG =  true;
	    
      restart:
        
    if (retry_count >=  MAX_SD_WRITE_READ_RETRIES ){
         ESP_LOGE("WRITE_DATA_TO_SBC_MQTT:"," Max retries reached. Aborting operation.\n");
       
         if (REPORT_LOG.REPORT_PARAM){
            free(REPORT_LOG.REPORT_PARAM);
            REPORT_LOG.REPORT_PARAM = NULL;
          }
                 FILE_WRITING_READING_FLAG = false;
                 return ESP_FAIL;
       }
    
    
     if (stat(SD_FILE_PATH, &file_stat) != 0){
         ESP_LOGE("WRITE_DATA_TO_SBC_MQTT:","READ FILE NOT AVAILABLE: %s\n", SD_FILE_PATH);
         retry_count++;
         vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
         goto restart; 
       
    }
    
         if (REPORT_LOG.REPORT_PARAM != NULL ){
            free(REPORT_LOG.REPORT_PARAM);
            REPORT_LOG.REPORT_PARAM = NULL;
          }
  
    
    
     if ( READ_MAX_RECORD <= 0 &&  REPORT_LOG.REPORT_PARAM != NULL  && FREE_HEAP_VAR < (READ_MAX_RECORD * sizeof(STRCT_REPORT_PARAM)) ){
		  
		  ESP_LOGE("WRITE_DATA_TO_SBC_MQTT", "AVALIABLE_HEAP IS LESS ALLOCATE MEMORY REPORT_LOG.REPORT_PARAM ERROR READ_MAX_RECORD WAITING......for memory free re-atttempt  : %d",READ_MAX_RECORD);
	      vTaskDelay(SD_CARD_FILE_RETRY_MS  / portTICK_PERIOD_MS);
		  goto restart; 
	 }
		 
       REPORT_LOG.REPORT_PARAM = malloc(READ_MAX_RECORD * sizeof(STRCT_REPORT_PARAM));
       if(REPORT_LOG.REPORT_PARAM == NULL){
        ESP_LOGE("WRITE_DATA_TO_SBC_MQTT", "FAILED TO ALLOCATE MEMORY REPORT_LOG.REPORT_PARAM ");
        // SETTING_TRANSMISSION_STATUS_FLAG = true;
        // MQTT_REPORT_TASK_FLAG =  true;
        FILE_WRITING_READING_FLAG = false;
        return ESP_FAIL;
    }memset(REPORT_LOG.REPORT_PARAM, 0, READ_MAX_RECORD * sizeof(STRCT_REPORT_PARAM));
		  
  
 
    FILE *file = fopen(SD_FILE_PATH, "r");
    if (!file){
          ESP_LOGE("WRITE_DATA_TO_SBC_MQTT:","Failed to open file: %s\n", SD_FILE_PATH);
          retry_count++;
          vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS);
          goto restart;  
    }
    
    
    
 #define LINE_BUF_SIZE 514
// char line[LINE_BUF_SIZE];

    static char TEMP_READ_LINE[LINE_BUF_SIZE];
    char *token;
    int record_count = 0;
     long size =  0;
    memset(TEMP_READ_LINE,0,sizeof(TEMP_READ_LINE));
    
     if(DATA_SYNC == true){
     rewind(file);
     fseek(file, 0, SEEK_END);
      size = ftell(file);
     REPORT_LOG.LOG_COUNT = (size / 512) - RECORD_META_DATA_COUNT;
     rewind(file);
     }else{   
		 REPORT_LOG.LOG_COUNT = 1;
	 }
	 
    if (REPORT_DEBUG){ 
     ESP_LOGI(" WRITE_DATA_TO_SBC_MQTT", "TOTAL FILE SIZE: %ld bytes\n", size);
     ESP_LOGI(" WRITE_DATA_TO_SBC_MQTT", "CSV_DATA_RECORD_COUNT: %d",  REPORT_LOG.LOG_COUNT); 
     }

     
           
      memset(TEMP_READ_LINE, 0, sizeof(TEMP_READ_LINE));
      fgets(TEMP_READ_LINE, sizeof(TEMP_READ_LINE), file);  //  CREATED INFORMATION  
      
   if (REPORT_DEBUG){    ESP_LOGI("WRITE_DATA_TO_SBC_MQTT:","HEADER INFORMATION LINE 1: %s BYTES[%d]\n",TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
     
         
  // SEQUENCE   // fprintf(file,"%s,%s,%s,%s,%s,%d,%s,%s,%s\n",CREATE_DATE_TIME,SLAVE_DEVICE[SLAVE_POS].COMPANY_MAKE, SLAVE_DEVICE[SLAVE_POS].MAKE_MODEL,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME,SLAVE_DEVICE[SLAVE_POS].SLAVE_ID,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,NVS_STORAGE.SERIAL_NUMBER_STRING,FILE_NAME);
           token = strtok(TEMP_READ_LINE, ",");
        if(token){trim_spaces(token); strncpy(REPORT_LOG.CREATED_DATE, token, sizeof(REPORT_LOG.CREATED_DATE) - 1); REPORT_LOG.CREATED_DATE[sizeof(REPORT_LOG.CREATED_DATE) - 1] = '\0';}
        token = strtok(NULL, ",");
        if (token) {  trim_spaces(token);strncpy(REPORT_LOG.MAKE_MODEL, token, sizeof(REPORT_LOG.MAKE_MODEL) - 1); REPORT_LOG.MAKE_MODEL[sizeof(REPORT_LOG.MAKE_MODEL) - 1] = '\0'; }
        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG.COMPANY_MAKE, token, sizeof(REPORT_LOG.COMPANY_MAKE) - 1); REPORT_LOG.COMPANY_MAKE[sizeof(REPORT_LOG.COMPANY_MAKE) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG.FOLDER_NAME, token, sizeof(REPORT_LOG.FOLDER_NAME) - 1); REPORT_LOG.DCN_NAME[sizeof(REPORT_LOG.FOLDER_NAME) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG.DCN_NAME, token, sizeof(REPORT_LOG.DCN_NAME) - 1); REPORT_LOG.DCN_NAME[sizeof(REPORT_LOG.DCN_NAME) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG.DEVICE_NAME, token, sizeof(REPORT_LOG.DEVICE_NAME) - 1); REPORT_LOG.DEVICE_NAME[sizeof(REPORT_LOG.DEVICE_NAME) - 1] = '\0'; }
      
        token = strtok(NULL, ",");
        if (token) { trim_spaces(token); REPORT_LOG.DEVICE_ID = (uint8_t)atoi(token); }
     
         token = strtok(NULL, ",");
        if (token) { trim_spaces(token); strncpy(REPORT_LOG.DCN_MAC, token, sizeof(REPORT_LOG.DCN_MAC) - 1); REPORT_LOG.DCN_MAC[sizeof(REPORT_LOG.DCN_MAC) - 1] = '\0'; }

        token = strtok(NULL, ",");
        if (token) { trim_spaces(token);  strncpy(REPORT_LOG.DCN_SR_NO, token, sizeof(REPORT_LOG.DCN_SR_NO) - 1); REPORT_LOG.DCN_SR_NO[sizeof(REPORT_LOG.DCN_SR_NO) - 1] = '\0'; }
        
        token = strtok(NULL, ",");
         if (token) {trim_spaces(token);  strncpy(REPORT_LOG.BATCH_ID, token, sizeof(REPORT_LOG.BATCH_ID) - 1); REPORT_LOG.BATCH_ID[sizeof(REPORT_LOG.BATCH_ID) - 1] = '\0'; }
         
        token = strtok(NULL, ",");
        if(token){trim_spaces(token);  strncpy(REPORT_LOG.REPORT_TYPE, token, sizeof(REPORT_LOG.REPORT_TYPE) - 1); REPORT_LOG.REPORT_TYPE[sizeof(REPORT_LOG.REPORT_TYPE) - 1] = '\0'; }
        
         token = strtok(NULL, ",");
        if (token) { trim_spaces(token); REPORT_LOG.REPORT_PAARAM_HEADER_COUNT = (uint8_t)atoi(token); }
       
        uint8_t REPORT_PARAMETER = REPORT_LOG.REPORT_PAARAM_HEADER_COUNT;
            
            if (REPORT_DEBUG){ 
            printf("REPORT_LOG.DCN_MAC:%s \n",REPORT_LOG.DCN_MAC);
            printf("REPORT_LOG.DCN_SR_NO:%s \n",REPORT_LOG.DCN_SR_NO);
            printf("REPORT_LOG.DCN_NAME :%s \n",REPORT_LOG.DCN_NAME);
            printf("REPORT_LOG.COMPANY_MAKE :%s \n",REPORT_LOG.COMPANY_MAKE);
            printf("REPORT_LOG.MAKE_MODEL :%s \n",REPORT_LOG.MAKE_MODEL);
            printf("REPORT_LOG.DEVICE_NAME :%s \n",REPORT_LOG.DEVICE_NAME);
            printf("REPORT_LOG.BATCH_ID :%s \n",REPORT_LOG.BATCH_ID);
            printf("REPORT REPORT_TYPE :%s \n",REPORT_LOG.REPORT_TYPE);
            printf("REPORT REPORT_PARAMETER:%d \n",REPORT_LOG.REPORT_PAARAM_HEADER_COUNT);
         }
        
    if(DATA_SYNC == true){   
         
    memset(TEMP_READ_LINE, 0,LINE_BUF_SIZE);
   fgets(TEMP_READ_LINE, LINE_BUF_SIZE, file);  //  CREATED INFORMATION  
   if (REPORT_DEBUG){   ESP_LOGI("WRITE_DATA_TO_SBC_MQTT:","HEADER LINE 2: %s BYTES[%d]\n",TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
  
   rewind(file);
   skip_header_size =0;  
   if(START_INDEX == 0 || START_INDEX == 1){   //// ski
	 
    skip_header_size = 0;
	  memset(TEMP_READ_LINE, 0, LINE_BUF_SIZE);
    if (fgets(TEMP_READ_LINE,LINE_BUF_SIZE, file)){
        skip_header_size += strlen(TEMP_READ_LINE);
    }

      memset(TEMP_READ_LINE, 0,LINE_BUF_SIZE);
    if (fgets(TEMP_READ_LINE, LINE_BUF_SIZE, file)){
       skip_header_size += strlen(TEMP_READ_LINE);
      }
    
   ESP_LOGW("WRITE_DATA_TO_SBC_MQTT", "SKIPPED HEADR LINES TWO BYTES = %zu ", skip_header_size);
   }else{ 
	   
	   //skip_header_size = 1024;
       
        }  
   
   
   
  
    long file_position =  START_INDEX * 512 + skip_header_size;  
    if(file_position > 0 && file_position <= size ){
	      
	     fseek(file, file_position ,SEEK_SET);
        ESP_LOGW("WRITE_DATA_TO_SBC_MQTT:"," STARTING READING FILE PSITION FROM: %ld\n", file_position);

    }else{
		
		 rewind(file);
	    
	    }
	    
	}    
	

    if(REPORT_LOG.REPORT_PARAM == NULL){
       ESP_LOGE("WRITE_DATA_TO_SBC_MQTT", "REPORT_LOG or REPORT_PARAM is NULL");
          FILE_WRITING_READING_FLAG =  false;
        //  SETTING_TRANSMISSION_STATUS_FLAG = true;
        // MQTT_REPORT_TASK_FLAG =  true;
       if(file){fclose(file);}
      // if (line){ free(line); line = NULL; }
       return ESP_FAIL;
      }
      
  
   memset(TEMP_READ_LINE, 0,LINE_BUF_SIZE);
   record_count = 0;         // && line != NULL
   while( file != NULL   && record_count < READ_MAX_RECORD ){ //header
	 
	   STRCT_REPORT_PARAM *log_entry = &REPORT_LOG.REPORT_PARAM[record_count];
	  
	     if(DATA_SYNC == true){
	
		if (!fgets(TEMP_READ_LINE,LINE_BUF_SIZE - 1, file)){
             continue; // EOF or read error
            }
		
		}else{
		
		if(data != NULL){
		 strncpy(TEMP_READ_LINE, data, LINE_BUF_SIZE - 1);
         TEMP_READ_LINE[LINE_BUF_SIZE - 1] = '\0';
		 }
		
		 } 
	
         if (REPORT_DEBUG){  printf("LOG DATA line[%d] :%s BYTES:%d \n",record_count + 1,TEMP_READ_LINE , strlen(TEMP_READ_LINE)); }
		   
	 
	      token = strtok(TEMP_READ_LINE, ",");
          if(token){trim_spaces(token); strncpy(log_entry->DATE, token, sizeof(log_entry->DATE) - 1); log_entry->DATE[sizeof(log_entry->DATE) - 1] = '\0';}

          token = strtok(NULL, ",");
          if(token){trim_spaces(token); strncpy(log_entry->TIME, token, sizeof(log_entry->TIME) - 1); log_entry->TIME[sizeof(log_entry->TIME) - 1] = '\0'; }
        
        //   printf("log_entry->DATE :%s \n",log_entry->DATE);
          // printf("log_entry->TIME: %s \n",log_entry->TIME);
        
        
         token = strtok(NULL, ","); /// BATCH SKIP
        
         token = strtok(NULL, ","); // device name 
         
           
            for (int i = 0; i < REPORT_PARAMETER ; i++){
			token = strtok(NULL, ",");
           if(token && i <= REPORT_PARAMETER){
				trim_spaces(token);
                strncpy((&log_entry->PARAMETER_1)[i], token,  sizeof((&log_entry->PARAMETER_1)[i]) - 1);  
                (&log_entry->PARAMETER_1)[i][sizeof((&log_entry->PARAMETER_1)[i]) -1] = '\0';
                // printf("PARAMETER_%d :%s \n",i,(&log_entry->PARAMETER_1)[i]);
               
           }else{

			    ESP_LOGE("WRITE_DATA_TO_SBC_MQTT","LOG DATA ERROR line[%d] :%s BYTES:%d \n",record_count + 1,TEMP_READ_LINE , strlen(TEMP_READ_LINE));
			    printf("WRITE_DATA_TO_SBC_MQTT ERROR PARAMETER_%d :%s \n",i,(&log_entry->PARAMETER_1)[i]);
			   strncpy((&log_entry->PARAMETER_1)[i], "--",  sizeof((&log_entry->PARAMETER_1)[i]) - 1);  
                (&log_entry->PARAMETER_1)[i][sizeof((&log_entry->PARAMETER_1)[i]) -1] = '\0';
              }
        }
        
       
        record_count++;
        memset(TEMP_READ_LINE, 0,LINE_BUF_SIZE);
     
    }//while
     
     if(file){fclose(file);}
   //  if (line){ free(line); line = NULL; } 
     
     
     if (REPORT_DEBUG){   ESP_LOGW("WRITE_DATA_TO_SBC_MQTT:","READ RECOURD LOG COUNT : %d/%d",record_count,READ_MAX_RECORD); }
    
      if(record_count > READ_MAX_RECORD ){
		 record_count = READ_MAX_RECORD;
	 }
	 
	   REPORT_LOG.TOTAL_LOG_COUNT =   REPORT_LOG.LOG_COUNT;
       REPORT_LOG.CURRENT_LOG_COUNT = record_count;
       REPORT_LOG.AVAILABLE_LOG_COUNT = (REPORT_LOG.TOTAL_LOG_COUNT - START_INDEX) - REPORT_LOG.CURRENT_LOG_COUNT ;
   
       
       
	 
     cJSON *root = READ_DATA_convert_to_json(record_count, REPORT_PARAMETER, &REPORT_LOG);
      if(REPORT_LOG.REPORT_PARAM){
         free(REPORT_LOG.REPORT_PARAM);
        REPORT_LOG.REPORT_PARAM = NULL;
     }
    
    if (!root){
	    ESP_LOGE("WRITE_DATA_TO_SBC_MQTT", "Failed to create JSON object.");
         FILE_WRITING_READING_FLAG =  false;
        // SETTING_TRANSMISSION_STATUS_FLAG = true;
        // MQTT_REPORT_TASK_FLAG =  true;
        return ESP_FAIL;
      }


   char *TEMP_DATA  = cJSON_PrintUnformatted(root);
    if (root){ cJSON_Delete(root);}
 
 
  if(TEMP_DATA){
	  
       if(DATA_SYNC == true){ 
       sprintf( MQTT_TOPIC_KEY,"topic/report_data_sync/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);    
       }else{
	   sprintf( MQTT_TOPIC_KEY,"topic/report_data/%s",NVS_STORAGE.ESP32_MAC_ADDRESS_STR);    
	   }
	  
	   
	  
       if(MQTT_CONNECTED_FLAG){
		   MQTT_MESSAGE_ID = 0 ;		
		   	   MQTT_MESSAGE_ID =  PUBLISH_MQTT_DATA( MQTT_TOPIC_KEY, TEMP_DATA,0);
		   	   
		   if(MQTT_MESSAGE_ID == 254){		
            
		  ESP_LOGI("WRITE_DATA_TO_SBC_MQTT", " TOPIC: %s MQTT_MESSAGE_ID : %d",MQTT_TOPIC_KEY,MQTT_MESSAGE_ID);
	      if(REPORT_DEBUG){ ESP_LOGI("WRITE_DATA_TO_SBC_MQTT", "DATA[LEN:%d] : %s",strlen(TEMP_DATA),TEMP_DATA);}  
	       }
         }
                
                                      
	if(TEMP_DATA){
		
    free(TEMP_DATA);
    TEMP_DATA = NULL;
   }
   
      
  }
  
   if (REPORT_DEBUG){   ESP_LOGW("WRITE_DATA_TO_SBC_MQTT:","RETURN RESULT  : %d AVAILABLE_RECORDS:  %d  ",record_count ,AVAILABLE_RECORDS); }
   FILE_WRITING_READING_FLAG = false;
  // SETTING_TRANSMISSION_STATUS_FLAG = true;
  //  MQTT_REPORT_TASK_FLAG =  true;
   return record_count ;

}



/*esp_err_t delete_sent_lines_from_csv(const char *file_path, int num_lines_to_delete){
	
    FILE *fp = fopen(file_path, "r");
    if (!fp) {
        ESP_LOGE("CSV_DELETE", "Failed to open file for reading: %s", file_path);
        return ESP_FAIL;
    }

    char **remaining_lines = calloc(1000, sizeof(char *));  // Adjust for max expected lines
    if (!remaining_lines){
        fclose(fp);
        return ESP_ERR_NO_MEM;
    }

    char line_buffer[256];
    int line_index = 0;
    int kept_line_count = 0;

    // Read all lines
    while (fgets(line_buffer, sizeof(line_buffer), fp)) {
        if (line_index >= num_lines_to_delete) {
            remaining_lines[kept_line_count] = strdup(line_buffer);
            if (!remaining_lines[kept_line_count]) {
                // Memory error
                fclose(fp);
                for (int i = 0; i < kept_line_count; i++) free(remaining_lines[i]);
                free(remaining_lines);
                return ESP_ERR_NO_MEM;
            }
            kept_line_count++;
        }
        line_index++;
    }
    fclose(fp);

    // Now rewrite the file with only remaining lines
    fp = fopen(file_path, "w");
    if (!fp) {
        ESP_LOGE("CSV_DELETE", "Failed to open file for writing: %s", file_path);
        for (int i = 0; i < kept_line_count; i++) free(remaining_lines[i]);
        free(remaining_lines);
        return ESP_FAIL;
    }

    for (int i = 0; i < kept_line_count; i++) {
        fputs(remaining_lines[i], fp);
        free(remaining_lines[i]);
    }
    free(remaining_lines);
    fclose(fp);

    ESP_LOGI("CSV_DELETE", "Deleted %d lines from file: %s", num_lines_to_delete, file_path);
    return ESP_OK;
}*/


esp_err_t WRITE_DATA_IN_FILE_impl(const char SD_FILE_PATH[150], char CSV_DATA[514] , uint16_t CSV_DATA_len, uint16_t MAX_CSV_RECORDS){
   
   
     if(!SD_CARD_INITALIZE_SUCCESS_FLAG  ){
		  ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "SD_CARD_INITALIZE_SUCCESS_FLAG ERROR");
		  HANDLE_SD_CARD_ERROR();
		}
		
   if(CSV_DATA == NULL || CSV_DATA_len < 2 ){
    ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "CSV_DATA is null");
    return false;
    }
    
    uint8_t retry_count = 0;
    FILE *file = NULL;
    uint16_t CSV_DATA_RECORD_COUNT = 0;

    while (retry_count < MAX_SD_WRITE_READ_RETRIES){
       
        if (MAX_CSV_RECORDS > 0){
            file = fopen(SD_FILE_PATH, "r");
            if (!file) {
                ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "Failed to open file for count check: %s | Error: %s", SD_FILE_PATH, strerror(errno));
                HANDLE_SD_CARD_ERROR();
                retry_count++;
                vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
                continue;
            }

            fseek(file, 0, SEEK_END);
            long size = ftell(file);
            
            if (file){fclose(file);}
            
            vTaskDelay(10 / portTICK_PERIOD_MS);

            if (size < 0){
                ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "ftell failed for file: %s | Error: %s", SD_FILE_PATH, strerror(errno));
                retry_count++;
                vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
                continue;
            }

            CSV_DATA_RECORD_COUNT = size / 512;
             if(REPORT_DEBUG){
             // ESP_LOGI("SD_CARD WRITE_DATA_IN_FILE", "TOTAL LOG  COUNT: %d", CSV_DATA_RECORD_COUNT);
           }
        
        
        }
          vTaskDelay(50 / portTICK_PERIOD_MS); // WAIT TO OPEN FILE AGAIN 
          
        if (MAX_CSV_RECORDS > 0 && CSV_DATA_RECORD_COUNT >= MAX_CSV_RECORDS){
            ESP_LOGW("SD_CARD WRITE_DATA_IN_FILE", "TOTAL CSV_DATA_RECORD_COUNT: %d || Record limit reached. Overwriting file: %s",CSV_DATA_RECORD_COUNT, SD_FILE_PATH);
            file = fopen(SD_FILE_PATH, "r+");  // Use 'w' to truncate file and start over
      
        }else{
            file = fopen(SD_FILE_PATH, "a");  // Append new data
        }

        if (!file){
            ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "Failed to open file: %s | Mode: %s | Error: %s",SD_FILE_PATH,(CSV_DATA_RECORD_COUNT >= MAX_CSV_RECORDS) ? "r+" : "a",strerror(errno));
            retry_count++;
             vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
              continue;
        }
        
  
        if(CSV_DATA_len > 511){
           CSV_DATA_len = 511;
           }

    
        if(CSV_DATA_len < 511){
           memset(CSV_DATA + CSV_DATA_len , ' ', 511 - CSV_DATA_len);
         }
    
     CSV_DATA[511] = '\n';
     CSV_DATA[512] = '\0'; 
    
    if (strlen(CSV_DATA) < 500 || strlen(CSV_DATA) > 513){
	    ESP_LOGW("SD_CARD WRITE_DATA_IN_FILE", "Unexpected CSV length: %d", strlen(CSV_DATA));
        ESP_LOGW("SD_CARD WRITE_DATA_IN_FILE", "CSV data truncated or data is less data size than Original len param: %d", CSV_DATA_len);
        return ESP_OK;
    }
        
        // size_t written= fwrite(&data, 1, 512, FILE);
        int written = fprintf(file, "%s", CSV_DATA);
        if (written < 0){
            ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "Failed to write data to file: %s | Error: %s", SD_FILE_PATH, strerror(errno));
            if (file){fclose(file);}
            retry_count++;
            vTaskDelay(SD_CARD_FILE_RETRY_MS / portTICK_PERIOD_MS); 
            continue;
        }
        if(REPORT_DEBUG){
        ESP_LOGI("SD_CARD WRITE_DATA_IN_FILE", "Data written to Path %s || Bytes: %d ", SD_FILE_PATH, written);
       
        ESP_LOGI("WRITE_DATA_IN_FILE", "DATA LOG :%s ",CSV_DATA); }
        if (file){fclose(file);}
        return ESP_OK;
      }

    ESP_LOGE("SD_CARD WRITE_DATA_IN_FILE", "WRITE_DATA_IN_FILE: Max retries (%d) reached. Operation failed.", MAX_SD_WRITE_READ_RETRIES);
    return ESP_FAIL;
}


void SD_CARD_HTTPD_REGISTER_URI(httpd_handle_t server){

static const httpd_uri_t cors_handle_REPORT_FILE_NAME_DELETE = {
		   
                            .uri       = "/REPORT_FILE_NAME_DELETE",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_DELETE);

static const httpd_uri_t delete_REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_DELETE",
                          .method    = HTTP_DELETE,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &delete_REPORT_FILE_NAME_URI);

          
static const httpd_uri_t cors_handle_REPORT_FILE_NAME_GET = {
		   
                            .uri       = "/REPORT_FILE_NAME_GET",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_GET);


static const httpd_uri_t REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_GET",
                          .method    = HTTP_GET,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &REPORT_FILE_NAME_URI);



static const httpd_uri_t cors_handle_REPORT_FILE_NAME_PUT = {
		   
                            .uri       = "/REPORT_FILE_NAME_PUT",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_NAME_PUT);

static const httpd_uri_t PUT_REPORT_FILE_NAME_URI = {
		   
                          .uri       = "/REPORT_FILE_NAME_PUT",
                          .method    = HTTP_PUT,
                          .handler   = REPORT_FILE_NAME_DATA_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &PUT_REPORT_FILE_NAME_URI);




static const httpd_uri_t  cors_handle_REPORT_FILE_LOGS = {
		   
                            .uri       = "/REPORT_LOGS",
                            .method    = HTTP_OPTIONS,
                            .handler   = cors_handle,
                            .user_ctx  = NULL
                            
};httpd_register_uri_handler(server, &cors_handle_REPORT_FILE_LOGS);

static const httpd_uri_t REPORT_FILE_LOGS_URI = {
		   
                          .uri       = "/REPORT_LOGS",
                          .method    = HTTP_GET,
                          .handler   = REPORT_FILE_LOGS_GET_HANDLER,
                          .user_ctx  = NULL
};httpd_register_uri_handler(server, &REPORT_FILE_LOGS_URI);


// static const  httpd_uri_t report_download_cors_handle = {
       
//          .uri       = "/REPORT_LOG_DOWNLOAD",
//          .method    = HTTP_OPTIONS,
//          .handler   = cors_handle,
//     	 .user_ctx  = NULL

// };httpd_register_uri_handler(server, &report_download_cors_handle);
    	  
    
// static const  httpd_uri_t report_download_uri = {
       
//          .uri       = "/REPORT_LOG_DOWNLOAD",
//          .method    = HTTP_GET,
//          .handler   = REPORT_LOG_DOWNLOAD_HANDLER,
//          .user_ctx  = NULL
  
// };httpd_register_uri_handler(server, &report_download_uri);


}


// typedef struct {
	
//     bool     active;
//     char     DCN_SR_NO[32];
//     char     DEVICE_NAME[32];
//     char     BATCH_NAME[32];
//     char     START_BATCH_TIME[25];
//     char     LAST_UPDATE_TIME[25];

//     uint16_t LOG_SCAN_RATE;
//     uint16_t MAX_REPORT_LOG;
//     //uint16_t start_index;
//     //uint16_t chunk_size;

// } report_sync_ctx_t;

// report_sync_ctx_t REPORT_SYNC_CTX;

// TaskHandle_t REPORT_DATA_SYNC_TASK_HANDLE = NULL;
// bool REPORT_DATA_SYNC_TASK_FLAG = false;


void REPORT_DATA_SYNC_TASK(void *pvParameters){
	
// 	char FILE_FOLDER_PATH[160];
//    	struct stat st;
//    	int RECORD_COUNT = 0;
//      long size = 0; 
//     uint16_t START_INDEX =  0;
   
//     uint16_t CHUNK_SIZE = 50;
//     bool DELETE_FILE_FLAG = false;
    
//     uint8_t SLAVE_LOOP=0;
//       if (REPORT_SYNC_CTX.active){
// 	    SLAVE_LOOP = 1;
// 	    snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s/%s/%s/%s/%s_REPORT_SYNC.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,REPORT_SYNC_CTX.DEVICE_NAME,REPORT_SYNC_CTX.BATCH_NAME); 				 
    
// 	    }else{
// 		SLAVE_LOOP = SLAVE_DEVICE_COUNT;
// 		}
  
//    for(uint8_t SLAVE_POS = 0; SLAVE_POS < SLAVE_LOOP; SLAVE_POS++){
	   
// 	   if (!REPORT_SYNC_CTX.active){
			
// 		snprintf(FILE_FOLDER_PATH, sizeof(FILE_FOLDER_PATH), "%s/%s/%s/%s/%s_REPORT_SYNC.csv", MOUNT_POINT,DEVICE_LOGGER.DCN_FOLDER_NAME,DEVICE_LOGGER.SLAVE_FOLDER_NAME,SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME,SLAVE_DEVICE[SLAVE_POS].BATCH_STATE.SLAVE_BATCH_ID); 				 
//         printf("--------------------------------REPORT_DATA_SYNC_TASK  SLAVE:[%d]: %s  BATCH FILE NAME: %s  ----------------------\n",SLAVE_POS + 1,SLAVE_DEVICE[SLAVE_POS].SLAVE_NAME ,FILE_FOLDER_PATH);
   
// 		}else{
			
// 	    printf("--------------------------------REPORT_DATA_SYNC_TASK FROM SBC REQUEST  BATCH FILE NAME: %s  ----------------------\n",FILE_FOLDER_PATH);
   
// 		     }
	   
	       
//        if(stat(FILE_FOLDER_PATH, &st) == 0  && SD_CARD_INITALIZE_SUCCESS_FLAG){
		   
//          if (SD_FILE_DATA_SIZE(FILE_FOLDER_PATH, &size, &RECORD_COUNT) != ESP_OK){
// 		     ESP_LOGE("REPORT_DATA_SYNC_TASK", "ERROR SD_FILE_DATA_SIZE OF file: %s", FILE_FOLDER_PATH);
// 		     MQTT_RESPONSE_SEND("REPORT_DATA_SYNC FILE NOT AVAILABLE");
//              continue;
//           }
          
//          RECORD_COUNT = RECORD_COUNT  - 2;
//          if(RECORD_COUNT <= 0){
// 			 ESP_LOGE("REPORT_DATA_SYNC_TASK", "Deleted EXISTING REPORT_SYNC FILE ONLY HEADER FOUND");
// 			 err = delete_directory(FILE_FOLDER_PATH);
// 			 MQTT_RESPONSE_SEND("REPORT_DATA_SYNC NO DATA AVAILABLE");
// 			 continue;
		
// 		 } ESP_LOGI("REPORT_DATA_SYNC_TASK", "File found: %s | SIZE : %ld bytes | AVA Records: %d", FILE_FOLDER_PATH, size, RECORD_COUNT);
		   
         
// 	          START_INDEX = 0;
// 	          int TOTAL_RECORDS = RECORD_COUNT;
// 	          int AVAILABLE_RECORDS = RECORD_COUNT;
// 	         while(START_INDEX <= RECORD_COUNT ){
				 
// 			  vTaskDelay(300 / portTICK_PERIOD_MS);
			  
// 	          uint16_t REMAINING_RECORDS = RECORD_COUNT - START_INDEX;
//               uint16_t RECORDS_TO_SEND = (REMAINING_RECORDS >= CHUNK_SIZE) ? CHUNK_SIZE : REMAINING_RECORDS;
             
//               AVAILABLE_RECORDS = REMAINING_RECORDS - RECORDS_TO_SEND;
              
//               ESP_LOGI("REPORT_DATA_SYNC_TASK", "REMAINING_RECORDS : %d ",REMAINING_RECORDS);
//               ESP_LOGI("REPORT_DATA_SYNC_TASK", "=========TOTAL_RECORDS: %d || RECORDS_TO_SEND:%d ||START_INDEX :%d || AVAILABLE_RECORDS :%d =============== ", TOTAL_RECORDS ,RECORDS_TO_SEND, START_INDEX ,AVAILABLE_RECORDS);
            
//         if(RECORDS_TO_SEND > 0 ){
            
//              int DATA_SEND = WRITE_DATA_TO_SBC_MQTT(FILE_FOLDER_PATH,NULL,TOTAL_RECORDS ,START_INDEX,RECORDS_TO_SEND,AVAILABLE_RECORDS,true);
//               ESP_LOGI("REPORT_DATA_SYNC_TASK", "WRITE_DATA_TO_SBC_MQTT RESULT : %d", DATA_SEND);
//              if(DATA_SEND > 0){	 
//               DELETE_FILE_FLAG = true;  
//               START_INDEX += DATA_SEND;
              
//               }else if(DATA_SEND == -1){
// 			   ESP_LOGE("REPORT_DATA_SYNC_TASK", "FAILED TO SEND REPORT_DATA_SYNC TO SBC at index : %d", START_INDEX);
// 			   DELETE_FILE_FLAG = false;  
// 			   break; 
			   
// 			   }else{    
// 				ESP_LOGE("REPORT_DATA_SYNC_TASK", "unknown reason FAILED TO SEND REPORT_DATA_SYNC TO SBC at index : %d", START_INDEX);
// 			   DELETE_FILE_FLAG = false;  
// 			    break;    }
			 
// 	     }else{
// 			   ESP_LOGW("REPORT_DATA_SYNC_TASK", "NO RECORD LEFT TO RECORDS_TO_SEND : %d", RECORDS_TO_SEND);
// 			   DELETE_FILE_FLAG = true;  
// 			   //MQTT_RESPONSE_SEND("REPORT_DATA_SYNC COMMPLETED");
// 			   break;
// 		  }
                
//             }///while loop 
         
//         // DELETE_FILE_FLAG = false;
     
//       if(DELETE_FILE_FLAG){
// 		 vTaskDelay(100 / portTICK_PERIOD_MS);
// 	     err = delete_directory(FILE_FOLDER_PATH);
//         if(err == ESP_OK ){
//        ESP_LOGI("REPORT_DATA_SYNC_TASK", "Deleted report_data_sync stored data file after successful transmission.");
     
//         }else{
// 		   ESP_LOGE("REPORT_DATA_SYNC_TASK", "Failed report_data_sync to delete stored data file.");
//              }
        
//      }else{
// 		  	  ESP_LOGE("REPORT_DATA_SYNC_TASK", "DELETE_FILE_FLAG is false %s ",FILE_FOLDER_PATH);
//              }
       
    
//      }else{
// 		 ESP_LOGW("REPORT_DATA_SYNCT_TASK" ,"REPORT_DATA_SYNC FILE NOT FOUND OR NOT  SD_CARD_INITALIZE_SUCCESS_FLAG \n");
// 		 MQTT_RESPONSE_SEND("REPORT_DATA_SYNC FILE NOT FOUND");
		 
// 		 }
		 
		 
//        vTaskDelay(200 / portTICK_PERIOD_MS);
		 

// 	} // FOR LOOP 	 
	
//     REPORT_SYNC_CTX.active = false;
//     vTaskDelete(NULL);	

}



 esp_err_t MQTT_REPORT_SYNC_REQUEST_HANDLER_impl(const char*content, int len ){
	

// 	/*  snprintf(mqtt_topic_REPORT_SYNC_key, sizeof(mqtt_topic_REPORT_SYNC_key),"sbc/report_sync_req/%s", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
// 	{
		
//   "REPORT_SYNC": {
//     "DCN_SR_NO": "DCN00123",
//     "DEVICE_NAME": "FLOW_METER_1",
//     "BATCH_NAME": "BATCH_2026_01",
//     "START_BATCH_TIME": "2026-01-10 10:32:00",
//     "LOG_SCAN_RATE": 5,
//     "MAX_REPORT_LOG": 50,
//     "LAST_UPDATE_TIME": "2026-01-10 11:15:22"
//   }
// }

//    */
  
     
//     if (content == NULL){
//         MQTT_RESPONSE_SEND("Invalid JSON");
//         return ESP_FAIL;
//     }
    
//        cJSON *root = cJSON_Parse(content);
//        if(root == NULL) {
//         ESP_LOGE("REPORT_SYNC", "Error parsing JSON");
//         MQTT_RESPONSE_SEND("Invalid JSON");
//         return ESP_FAIL;
//     }
    
    
//     cJSON *obj = NULL;
//     obj = cJSON_GetObjectItem(root, "REPORT_SYNC");
//     if (obj == NULL || !cJSON_IsObject(obj)){
//         ESP_LOGE("REPORT_SYNC", "REPORT_SYNC object missing");
//          if(root){	cJSON_Delete(root); }
//            return ESP_FAIL;
//     }

//     memset(&REPORT_SYNC_CTX, 0, sizeof(REPORT_SYNC_CTX));


//      cJSON *temp;
//     temp   = cJSON_GetObjectItem(obj, "DCN_SR_NO");
//     if (temp && cJSON_IsString(temp) && strlen(temp->valuestring) != 0) {
//        strncpy(REPORT_SYNC_CTX.DCN_SR_NO,temp->valuestring,sizeof(REPORT_SYNC_CTX.DCN_SR_NO) - 1);    
//     }else{  
// 		 ESP_LOGE("REPORT_SYNC", "DCN_SR_NO invalid type");
//         //return; 
//         }
    
 
//     temp = cJSON_GetObjectItem(obj, "DEVICE_NAME");
//     if (temp && cJSON_IsString(temp) && strlen(temp->valuestring) != 0) {
//        strncpy(REPORT_SYNC_CTX.DEVICE_NAME,temp->valuestring, sizeof(REPORT_SYNC_CTX.DEVICE_NAME) - 1);
//     }else{  
// 		 ESP_LOGE("REPORT_SYNC", "DEVICE_NAME invalid type");
//         //return; 
//         }
        
        
//       temp = cJSON_GetObjectItem(obj, "BATCH_NAME");
//      if(temp && cJSON_IsString(temp) && strlen(temp->valuestring) != 0) {
//          strncpy(REPORT_SYNC_CTX.BATCH_NAME,temp->valuestring,sizeof(REPORT_SYNC_CTX.BATCH_NAME) - 1);
//     }else{  
// 		 ESP_LOGE("REPORT_SYNC", "BATCH_NAME invalid type");
//         //return; 
//         }
   

//    temp = cJSON_GetObjectItem(obj, "START_BATCH_TIME");
//     if(temp && cJSON_IsString(temp) && strlen(temp->valuestring) != 0) {
//          strncpy(REPORT_SYNC_CTX.START_BATCH_TIME,temp->valuestring,sizeof(REPORT_SYNC_CTX.START_BATCH_TIME) - 1);
//     }else{  
// 		 ESP_LOGE("REPORT_SYNC", "BATCH_NAME invalid type");
//         //return; 
//         }
   

//       temp = cJSON_GetObjectItem(obj, "LOG_SCAN_RATE");
//     if (temp && cJSON_IsNumber(temp) && temp->valueint > 0 ) {
//          REPORT_SYNC_CTX.LOG_SCAN_RATE = (uint16_t)temp->valueint;
//     }else {
//         ESP_LOGE("REPORT_SYNC", "LOG_SCAN_RATE invalid value");
//        // return;
//     }
   
//     temp = cJSON_GetObjectItem(obj, "MAX_REPORT_LOG");
//     if (temp && cJSON_IsNumber(temp) && temp->valueint > 0 ) {
//          REPORT_SYNC_CTX.MAX_REPORT_LOG = (uint16_t)temp->valueint;
//     }else {
//         ESP_LOGE("REPORT_SYNC", "MAX_REPORT_LOG invalid value");
//        // return;
//     }


//     temp = cJSON_GetObjectItem(obj, "LAST_UPDATE_TIME");
//     if (temp && cJSON_IsString(temp) && strlen(temp->valuestring) != 0){
//         strncpy(REPORT_SYNC_CTX.LAST_UPDATE_TIME,temp->valuestring,sizeof(REPORT_SYNC_CTX.LAST_UPDATE_TIME) - 1);
//     }else{  
// 		 ESP_LOGE("REPORT_SYNC", "DEVICE_NAME invalid type");
//         //return; 
//         }
  
//  if(root){	cJSON_Delete(root); }
//     //REPORT_SYNC_CTX.start_index = 0;
//     //REPORT_SYNC_CTX.chunk_size = REPORT_SYNC_CTX.MAX_REPORT_LOG;
//     REPORT_SYNC_CTX.active = true;

//     ESP_LOGI("REPORT_SYNC", "REPORT_SYNC request parsed successfully");
//     //!REPORT_DATA_SYNC_TASK_FLAG &&

//     if( SD_CARD_INITALIZE_SUCCESS_FLAG){
		
// 			if(xTaskCreatePinnedToCore( REPORT_DATA_SYNC_TASK, "REPORT_DATA_SYNC_TASK", 6192, NULL, tskIDLE_PRIORITY + 2,NULL,0) != pdPASS) {
//                REPORT_SYNC_CTX.active = false;
//                ESP_LOGE("REPORT_SYNC", "Failed to CREATE REPORT_DATA_SYNC_TASK");
//                MQTT_RESPONSE_SEND("SYSTEM TASK SERVER ERROR");
             
//               }	else{  
// 				  // REPORT_DATA_SYNC_TASK_FLAG = true; 
// 				    }

// 		 }else{
// 			      ESP_LOGE("REPORT_SYNC", "REPORT_DATA_SYNC_TASK NOT INITIALIZED :: %d/%d ",SD_CARD_INITALIZE_SUCCESS_FLAG,REPORT_TRANSMISSION_STATUS_FLAG);  
// 			       MQTT_RESPONSE_SEND("SD_CARD ERROR"); 
// 			  }
			  
	return ESP_OK;		  
}
void INIT_SD_CARD(void){ 

    if(!SD_CARD_MUTEX) SD_CARD_MUTEX=xSemaphoreCreateRecursiveMutex(); 
    if(!SD_CARD_Lock()) return; 
    INIT_SD_CARD_impl();

     SD_CARD_Unlock(); }

void HANDLE_SD_CARD_ERROR(void){  if(!SD_CARD_Lock()) return; HANDLE_SD_CARD_ERROR_impl(); SD_CARD_Unlock(); }

   esp_err_t REPORT_FILE_NAME_DATA_GET_HANDLER(httpd_req_t *req){ 
    AUTH_CONTEXT_t audit_ctx; if(JWT_AUTHORIZE_PERMISSION(req,PERM_VIEW_DEVICE,&audit_ctx)!=ESP_OK) return ESP_OK; 
    if(req->method==HTTP_DELETE||req->method==HTTP_PUT) return httpd_resp_send_err(req,HTTPD_400_BAD_REQUEST,"Report modification disabled on pump controller");
     if(!SD_CARD_Lock()) { return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"SD busy"); } 
     esp_err_t r=REPORT_FILE_NAME_DATA_GET_HANDLER_impl(req);
      SD_CARD_Unlock(); return r; 
    }

esp_err_t REPORT_FILE_LOGS_GET_HANDLER(httpd_req_t *req){ 
    AUTH_CONTEXT_t audit_ctx; if(JWT_AUTHORIZE_PERMISSION(req,PERM_VIEW_DEVICE,&audit_ctx)!=ESP_OK) return ESP_OK; 
    if(!SD_CARD_Lock()) { return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"SD busy"); } 
    esp_err_t r=REPORT_FILE_LOGS_GET_HANDLER_impl(req); 
    SD_CARD_Unlock(); return r; }

esp_err_t REPORT_LOG_DOWNLOAD_HANDLER(httpd_req_t *req){ 
    AUTH_CONTEXT_t audit_ctx; if(JWT_AUTHORIZE_PERMISSION(req,PERM_VIEW_DEVICE,&audit_ctx)!=ESP_OK) return ESP_OK; 
    if(!SD_CARD_Lock()) { return httpd_resp_send_err(req,HTTPD_500_INTERNAL_SERVER_ERROR,"SD busy"); }
     esp_err_t r=REPORT_LOG_DOWNLOAD_HANDLER_impl(req);
      SD_CARD_Unlock(); return r; }

esp_err_t WRITE_DATA_IN_FILE(const char SD_FILE_PATH[150], char CSV_DATA[514], uint16_t CSV_DATA_len, uint16_t MAX_CSV_RECORDS){ 
    if(!SD_CARD_Lock()) { return ESP_ERR_TIMEOUT; } 
    esp_err_t r=WRITE_DATA_IN_FILE_impl(SD_FILE_PATH,CSV_DATA,CSV_DATA_len,MAX_CSV_RECORDS); 
    SD_CARD_Unlock(); return r; }

esp_err_t LOG__FILE_FOLDER_SDCARD(uint8_t SLAVE_POS,const char *DCN_MAIN_FOLDER,const char *SLAVE_MAIN_FOLDER,const char *SUB_FOLDER_NAME,const char *FILE_NAME,const char *CREATE_DATE_TIME,const char *company_make,const char *make_model){
     if(!SD_CARD_Lock()) { return ESP_ERR_TIMEOUT; } 
     esp_err_t r=LOG__FILE_FOLDER_SDCARD_impl(SLAVE_POS,DCN_MAIN_FOLDER,SLAVE_MAIN_FOLDER,SUB_FOLDER_NAME,FILE_NAME,CREATE_DATE_TIME,company_make,make_model);
      SD_CARD_Unlock(); return r; }

esp_err_t MQTT_REPORT_SYNC_REQUEST_HANDLER(const char *content,int len){
     if(!SD_CARD_Lock()) { return ESP_ERR_TIMEOUT; } 
     esp_err_t r=MQTT_REPORT_SYNC_REQUEST_HANDLER_impl(content,len);
      SD_CARD_Unlock(); return r; }
