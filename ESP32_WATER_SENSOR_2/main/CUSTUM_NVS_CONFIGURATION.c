/*
 * CUSTUM_NVS_CONFIGURATION.c
 *
 *  Created on: 08-Aug-2026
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

#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"

#include <esp_log.h>
#include <esp_err.h>
//esp_err_t err;
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
///NVS
#include <nvs_flash.h>
#include <nvs.h>

#include "GLOBAL_VARIABLE.h"

nvs_handle_t JSON_BODY_NVS_HANDLE;
nvs_handle_t NVS_SOFT_SETTING_HANDLE;
#include <CUSTUM_NVS_CONFIGURATION.h>


/*#define NVS_MAX_RETRIES  3
esp_err_t STORE_JSON_BODY_TO_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, int32_t content_length, const char *content,char ** RESPOND_STATUS_CONTENT);
esp_err_t READ_JSON_BODY_FROM_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, char * *JSON_BODY_NVS_CONTENT,char ** RESPOND_STATUS_CONTENT);
*/



esp_err_t NVS_CLEAR_NAMESPACE(const char *NVS_NAMESPACE){
	
     nvs_handle_t handle;
       esp_err_t err;

    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK){
		 ESP_LOGE("NVS_CLEAR_NAMESPACE", "DATABASE NVS FAILED OPEN NVS_NAMESPACE: %s",NVS_NAMESPACE);
		return err;
 
	} 
       err = nvs_erase_all(handle);
        if (err == ESP_OK) {
	  //  ESP_LOGE("NVS_CLEAR_NAMESPACE", "DATABASE NVS FAILED DELETE NVS_NAMESPACE : %s",NVS_NAMESPACE);
        nvs_commit(handle);
        }
        
  
        nvs_close(handle);
       
   return err;
}
esp_err_t ERASE_KEY_FROM_NVS(const char *namespace_name,const char *key){
    nvs_handle_t handle;
    esp_err_t err;

    err = nvs_open(namespace_name, NVS_READWRITE, &handle);
    if (err != ESP_OK){
         ESP_LOGE("NVS_CLEAR_NAMESPACE", "DATABASE NVS FAILED OPEN NVS_NAMESPACE: %s || KEY : %s",namespace_name,key);
          return err;
    }
       

    err = nvs_erase_key(handle, key);
    if (err == ESP_OK){
        nvs_commit(handle);
    }

    nvs_close(handle);

    return ESP_OK;
}

esp_err_t NVS_CLEAR_NAMESPACE_KEY(const char *NVS_NAMESPACE , const char *key){
	
    nvs_handle_t handle;
   
    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK){
		 ESP_LOGE("NVS_CLEAR_NAMESPACE_KEY", "DATABASE NVS FAILED OPEN KEY: %s",key);
		return err;
 
	} 
    err = nvs_erase_key(handle, key);
     if (err != ESP_OK) {
	 ESP_LOGE("NVS_CLEAR_NAMESPACE_KEY", "DATABASE NVS FAILED DELETE NVS_NAMESPACE - KEY: %s- %s",NVS_NAMESPACE ,key);
     nvs_close(handle);
     return err;}
   
    ESP_LOGI("NVS_CLEAR_NAMESPACE_KEY", "DATABASE NVS SUCCESS DELETE NVS_NAMESPACE -  KEY: %s-%s",NVS_NAMESPACE,key);
    nvs_commit(handle);
    nvs_close(handle);
    
    return err;
}

void print_nvs_info(){
	
    nvs_stats_t stats;
    // Get default NVS partition stats
    err = nvs_get_stats(NULL, &stats);  // NULL = default partition
    if (err == ESP_OK){
        ESP_LOGI("NVS_INFORMATION", "  NVS Stats (Default Partition):");
        ESP_LOGI("NVS_INFORMATION", "  Used entries: %d", stats.used_entries);
        ESP_LOGI("NVS_INFORMATION", "  Free entries: %d", stats.free_entries);
        ESP_LOGI("NVS_INFORMATION", "  Total entries: %d", stats.total_entries);
        ESP_LOGI("NVS_INFORMATION", "  Namespace count: %d", stats.namespace_count);
    } else {
        ESP_LOGE("NVS_INFORMATION", "Failed to get NVS stats: %s", esp_err_to_name(err));
    }
    
  nvs_iterator_t it = NULL;
  err = nvs_entry_find("nvs", NULL, NVS_TYPE_ANY, &it);
  // err = nvs_entry_find_in_handle(<nvs_handle>, NVS_TYPE_ANY, &it);

 while(err == ESP_OK) {
     nvs_entry_info_t info;
     nvs_entry_info(it, &info); // Can omit error check if parameters are guaranteed to be non-NULL
      ESP_LOGI("NVS_INFORMATION","Namespace: %s, Key: %s, Type: %d\n", info.namespace_name, info.key, info.type);
     err = nvs_entry_next(&it);
 }
 nvs_release_iterator(it);
 
     
    // You can also get flash stats (raw partition usage)
   const esp_partition_t *nvs_part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA,
        ESP_PARTITION_SUBTYPE_DATA_NVS,
        "nvs"
    );

    if (nvs_part) {
        ESP_LOGI("NVS_INFO", "Partition label   : %s", nvs_part->label);
      //  ESP_LOGI("NVS_INFO", "Partition address : 0x%X", nvs_part->address);
        ESP_LOGI("NVS_INFO", "Partition size    : %lu bytes", nvs_part->size);
    } else {
        ESP_LOGE("NVS_INFO", "Default NVS partition not found!");
    }
     

   
}

esp_err_t STORE_JSON_BODY_TO_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, int32_t content_length, const char *content,char ** SYSTEM_MSG) {
 
   
 uint8_t retry_count = 0;
 
    if (strlen(nvs_namespace) > 15 || strlen(key_length) > 15 || strlen(key_content) > 15) {
        strcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long");
        ESP_LOGE("STORE_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_FAIL;
    }

    if (content == NULL) {
        strcpy(RESPOND_STATUS_CONTENT, "Missing content");
        ESP_LOGE("STORE_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_FAIL;
    }

retry_nvs_open:
    err = nvs_open(nvs_namespace, NVS_READWRITE, &JSON_BODY_NVS_HANDLE);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_nvs_open;
        }
        strcpy(RESPOND_STATUS_CONTENT,esp_err_to_name(err));
        ESP_LOGE("STORE_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        return ESP_FAIL;
    }

    retry_count = 0;

retry_set_length:
    err = nvs_set_i32(JSON_BODY_NVS_HANDLE, key_length, content_length);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
             vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_set_length;
        }
        strcpy(RESPOND_STATUS_CONTENT, "Failed to store length");
        ESP_LOGE("STORE_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        nvs_close(JSON_BODY_NVS_HANDLE);
        return ESP_FAIL;
    }

    retry_count = 0;

retry_set_content:

    err = nvs_set_str(JSON_BODY_NVS_HANDLE, key_content, content);
    if (err != ESP_OK){
		
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_set_content;
        }
        
        snprintf(RESPOND_STATUS_CONTENT,sizeof(RESPOND_STATUS_CONTENT),"Failed to store %s",esp_err_to_name(err));
        ESP_LOGE("STORE_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        nvs_close(JSON_BODY_NVS_HANDLE);
        return ESP_FAIL;
    }

    retry_count = 0;

   retry_commit:

    err = nvs_commit(JSON_BODY_NVS_HANDLE);
    if (err != ESP_OK){
        if (++retry_count <= NVS_MAX_RETRIES){
             vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_commit;
        }
        
        strcpy(RESPOND_STATUS_CONTENT, "Failed to commit");
        ESP_LOGE("STORE_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        nvs_close(JSON_BODY_NVS_HANDLE);
        return ESP_FAIL;
    }

    nvs_close(JSON_BODY_NVS_HANDLE);
    ESP_LOGI("STORE_JSON_NVS", "Content stored successfully in NVS");
    return ESP_OK;
}


esp_err_t STORE_BLOB_TO_NVS(const char *nvs_namespace, const char *key, const void *data, size_t length){
    
    esp_err_t err = ESP_FAIL;
    nvs_handle_t handle;
    uint8_t retry_count = 0;

    if (!nvs_namespace || !key || !data || length == 0){
        strcpy(RESPOND_STATUS_CONTENT, "Invalid input arguments");
        ESP_LOGE("STORE_BLOB_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

    if (strlen(nvs_namespace) > 15 || strlen(key) > 15){
        strcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long");
        ESP_LOGE("STORE_BLOB_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_FAIL;
    }


retry_nvs_open:
    err = nvs_open(nvs_namespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_nvs_open;
        }
        ESP_LOGE("STORE_BLOB_NVS", "Failed to open NVS: %s", esp_err_to_name(err));
        return err;
    }

    retry_count = 0;

retry_set_blob:
    err = nvs_set_blob(handle, key, data, length);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_set_blob;
        }
        ESP_LOGE("STORE_BLOB_NVS", "Failed to set blob: %s", esp_err_to_name(err));
        nvs_close(handle);
        return err;
    }

    retry_count = 0;

    retry_commit:
    err = nvs_commit(handle);
    if (err != ESP_OK){
        if (++retry_count <= NVS_MAX_RETRIES){
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_commit;
        }
        
        ESP_LOGE("STORE_BLOB_NVS", "Failed to commit: %s", esp_err_to_name(err));
        nvs_close(handle);
        return err;  
     }

    nvs_close(handle);
    ESP_LOGI("STORE_BLOB_NVS", "Blob stored successfully (key=%s, len=%d)", key, length);
    return ESP_OK;
    
    
}



esp_err_t READ_JSON_BODY_FROM_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, char* *JSON_BODY_NVS_CONTENT,char ** SYSTEM_MSG){
   
    uint8_t retry_count = 0;
    nvs_handle_t handle;
    
    
       ESP_LOGI("READ_JSON_NVS", "namespace : %s - key : %s", nvs_namespace,key_content);
       
    if (strlen(nvs_namespace) > 15 || strlen(key_length) > 15 || strlen(key_content) > 15){
        strcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long");
        ESP_LOGE("READ_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_FAIL;
      }
      
    retry_nvs_open:
    err = nvs_open(nvs_namespace, NVS_READONLY, &handle);
    if (err != ESP_OK){
        if (++retry_count <= NVS_MAX_RETRIES){
            vTaskDelay(pdMS_TO_TICKS(200));
            goto retry_nvs_open;
        }
        
        strcpy(RESPOND_STATUS_CONTENT, "Failed to open NVS");
        ESP_LOGE("READ_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        return ESP_FAIL;
    }

   int32_t content_length = 0;
   retry_count = 0;

  retry_nvs_get_length:

    err = nvs_get_i32(handle, key_length, &content_length);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        strcpy(RESPOND_STATUS_CONTENT, "Length key not found");
        ESP_LOGE("READ_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        nvs_close(handle);
        return err;
        
    }else if(err != ESP_OK){
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(200));
            goto retry_nvs_get_length;
        }
        
        strcpy(RESPOND_STATUS_CONTENT, "Failed to read length");
        ESP_LOGE("READ_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        nvs_close(handle);
        return ESP_FAIL;
    }


     size_t size = content_length + 1;
    *JSON_BODY_NVS_CONTENT = malloc(size);
    if (*JSON_BODY_NVS_CONTENT == NULL){
		
        strcpy(RESPOND_STATUS_CONTENT, "Memory allocation failed");
        ESP_LOGE("READ_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        nvs_close(handle);
        return ESP_FAIL;
    }


 retry_count = 0;

  retry_nvs_get_content:
  
    err = nvs_get_str(handle, key_content, *JSON_BODY_NVS_CONTENT, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        strcpy(RESPOND_STATUS_CONTENT, "Content key not found");
        ESP_LOGE("READ_JSON_NVS", "%s", RESPOND_STATUS_CONTENT);
        if (*JSON_BODY_NVS_CONTENT) {
            free(*JSON_BODY_NVS_CONTENT);
            *JSON_BODY_NVS_CONTENT = NULL;
        }
        nvs_close(handle);
        return err;
    } else if (err != ESP_OK){
        if (++retry_count <= NVS_MAX_RETRIES){
            vTaskDelay(pdMS_TO_TICKS(200));
            goto retry_nvs_get_content;
        }
        
        strcpy(RESPOND_STATUS_CONTENT, "Failed to read content");
        ESP_LOGE("READ_JSON_NVS", "%s: %s", RESPOND_STATUS_CONTENT, esp_err_to_name(err));
        if (*JSON_BODY_NVS_CONTENT){
            free(*JSON_BODY_NVS_CONTENT);
            *JSON_BODY_NVS_CONTENT = NULL;
        }
        
        nvs_close(handle);
        return ESP_FAIL;
    }

    nvs_close(handle);
    ESP_LOGI("READ_JSON_NVS", "Successfully read content from NVS");
    return ESP_OK;
}

esp_err_t READ_BLOB_TO_NVS(const char *nvs_namespace, const char *key,  void *data, size_t length){
    
    
     ESP_LOGI("READ_BLOB_TO_NVS", "NAMESPACE : %s KEY : %s", nvs_namespace ,key );
     
    esp_err_t err = ESP_FAIL;
    nvs_handle_t handle;
    uint8_t retry_count = 0;

    if (!nvs_namespace || !key || !data ) {//|| length < 0
        strcpy(RESPOND_STATUS_CONTENT, "Invalid input arguments");
        ESP_LOGE("READ_BLOB_TO_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

    if (strlen(nvs_namespace) > 15 || strlen(key) > 15) {
        strcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long");
        ESP_LOGE("READ_BLOB_TO_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

retry_nvs_open:
    err = nvs_open(nvs_namespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_nvs_open;
        }
        
        ESP_LOGE("READ_BLOB_TO_NVS", "Failed to open NVS: %s", esp_err_to_name(err));
        return err;
    }

   
    
    size_t required_size = 0;
     // 🔥 Step 1: Get required size
    err = nvs_get_blob(handle, key, NULL, &required_size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW("READ_BLOB_NVS", "Key not found: %s", key);
        nvs_close(handle);
        return err;
        
    } else if (err != ESP_OK) {
         ESP_LOGE("READ_BLOB_NVS", "Failed to get blob size: %s", esp_err_to_name(err));
         nvs_close(handle);
         return err;
    }
    
     /*else if (err != ESP_OK) {
		
        if (++retry_count <= NVS_MAX_RETRIES){
            vTaskDelay(pdMS_TO_TICKS(300));
           // goto err;
        }
        
        ESP_LOGE("READ_BLOB_NVS", "Failed to get blob size: %s", esp_err_to_name(err));
        nvs_close(handle);
        return err;
    }*/

    if ( length != 0 && required_size != length){
        ESP_LOGE("READ_BLOB_NVS","Size mismatch: expected=%d, actual=%d",length, required_size);
        nvs_close(handle);
        return ESP_FAIL;
    }else{length = required_size;}
    
 retry_count = 0;
 retry_set_blob:
 
    err = nvs_get_blob(handle, key, data, &length);
    if (err != ESP_OK) {
        if (++retry_count <= NVS_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(300));
            goto retry_set_blob;
        }
        ESP_LOGE("READ_BLOB_TO_NVS", "Failed to set blob: %s", esp_err_to_name(err));
        nvs_close(handle);
        return err;
    }

    // retry_count = 0;

    // retry_commit:
    // err = nvs_commit(handle);
    // if (err != ESP_OK){
    //     if (++retry_count <= NVS_MAX_RETRIES){
    //         vTaskDelay(pdMS_TO_TICKS(300));
    //         goto retry_commit;
    //     }
        
    //     ESP_LOGE("READ_BLOB_TO_NVS", "Failed to commit: %s", esp_err_to_name(err));
    //     nvs_close(handle);
    //     return err;  
    //  }

    nvs_close(handle);
    ESP_LOGI("READ_BLOB_TO_NVS", "Blob stored successfully (key=%s, len=%d)", key, length);
    return ESP_OK;
    
    
}