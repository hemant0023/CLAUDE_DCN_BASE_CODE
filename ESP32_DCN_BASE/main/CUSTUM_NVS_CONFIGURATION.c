/*
 * CUSTUM_NVS_CONFIGURATION.c
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */


#include <stdint.h>
#include "HEAP_DEBUG.h"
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
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
///NVS
#include <nvs_flash.h>
#include <nvs.h>

#include "GLOBAL_VARIABLE.h"

nvs_handle_t JSON_BODY_NVS_HANDLE;
nvs_handle_t NVS_SOFT_SETTING_HANDLE;
#include <CUSTUM_NVS_CONFIGURATION.h>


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
        nvs_commit(handle);
        }
        
  
        nvs_close(handle);
       
   return err;
}
#define NVS_TEXT_MAX 4000                              // the most bytes of one text in the flash memory
static bool LONG_KEY(char OUT[16], const char *KEY){ return snprintf(OUT, 16, "%s_B", KEY) < 16; }

bool NVS_SAVED(const char *nvs_namespace, const char *key){
    nvs_handle_t handle;
    if (nvs_open(nvs_namespace, NVS_READONLY, &handle) != ESP_OK) return false;       // the namespace is made with the first save
    char KEY_B[16];
    bool FOUND = nvs_find_key(handle, key, NULL) == ESP_OK || (LONG_KEY(KEY_B, key) && nvs_find_key(handle, KEY_B, NULL) == ESP_OK);
    nvs_close(handle);
    return FOUND;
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
   
    /* CHANGE 2026-12-28: the result of the commit is checked.
     * REASON: "deleted" was logged before the flash was written. */
    err = nvs_commit(handle);
    ESP_LOGI("NVS_CLEAR_NAMESPACE_KEY", "KEY: %s-%s deleted: %s", NVS_NAMESPACE, key, esp_err_to_name(err));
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
        ESP_LOGI("NVS_INFO", "Partition size    : %lu bytes", nvs_part->size);
    } else {
        ESP_LOGE("NVS_INFO", "Default NVS partition not found!");
    }


}

/*
 * CHANGED: a text of the flash memory may have at most 4000 bytes. Large settings
 * are longer and could not be saved. A longer text is now kept as a blob under KEY_B. The true reason
 * comes back instead of ESP_FAIL. The old text stays valid until the new one is written.
 */

esp_err_t STORE_JSON_BODY_TO_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, int32_t content_length, const char *content,char ** SYSTEM_MSG) {
    (void)content_length; (void)SYSTEM_MSG;
    if (!content || strlen(nvs_namespace) > 15 || strlen(key_length) > 15 || strlen(key_content) > 15){
        ESP_LOGE("STORE_JSON_NVS", "missing content, or a name longer than 15 characters");
        return ESP_ERR_INVALID_ARG;
    }
    char KEY_B[16];
    bool HAS_B = LONG_KEY(KEY_B, key_content);
    size_t N = strlen(content) + 1;
    if (N > NVS_TEXT_MAX && !HAS_B) return ESP_ERR_NVS_VALUE_TOO_LONG;
    esp_err_t r = ESP_FAIL;
    for (int TRY = 0; TRY <= NVS_MAX_RETRIES; TRY++){
        if (TRY) vTaskDelay(pdMS_TO_TICKS(300));
        nvs_handle_t H;
        if ((r = nvs_open(nvs_namespace, NVS_READWRITE, &H)) != ESP_OK) continue;
        r = N > NVS_TEXT_MAX ? nvs_set_blob(H, KEY_B, content, N) : nvs_set_str(H, key_content, content);
        if (r == ESP_OK) r = nvs_set_i32(H, key_length, (int32_t)N);                 // written last: it says which of the two is valid
        if (r == ESP_OK) r = nvs_commit(H);
        if (r == ESP_OK && HAS_B && nvs_erase_key(H, N > NVS_TEXT_MAX ? key_content : KEY_B) == ESP_OK) nvs_commit(H);     // free the space of the other one
        nvs_close(H);
        if (r == ESP_OK || r == ESP_ERR_NVS_NOT_ENOUGH_SPACE) break;                 // waiting does not make space
    }
    if (r == ESP_OK) ESP_LOGI("STORE_JSON_NVS", "%s: %u bytes stored", nvs_namespace, (unsigned)N);
    else ESP_LOGE("STORE_JSON_NVS", "%s: %u bytes not stored: %s", nvs_namespace, (unsigned)N, esp_err_to_name(r));
    return r;
}


size_t NVS_BLOB_SIZE(const char *nvs_namespace, const char *key) {
    nvs_handle_t handle;
    size_t N = 0;
    if (nvs_open(nvs_namespace, NVS_READONLY, &handle) != ESP_OK) {
        return 0;
    }
    if (nvs_get_blob(handle, key, NULL, &N) != ESP_OK) {
        N = 0;
    }
    nvs_close(handle);
    return N;
}

esp_err_t STORE_BLOB_TO_NVS(const char *nvs_namespace, const char *key, const void *data, size_t length){
    
    esp_err_t err = ESP_FAIL;
    nvs_handle_t handle;
    uint8_t retry_count = 0;

    if (!nvs_namespace || !key || !data || length == 0){
        strlcpy(RESPOND_STATUS_CONTENT, "Invalid input arguments", sizeof(RESPOND_STATUS_CONTENT));
        ESP_LOGE("STORE_BLOB_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

    if (strlen(nvs_namespace) > 15 || strlen(key) > 15){
        strlcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long", sizeof(RESPOND_STATUS_CONTENT));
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


/* The caller frees the text. ESP_ERR_NVS_NOT_FOUND: nothing stored yet. The size comes from the stored text itself. */
esp_err_t READ_JSON_BODY_FROM_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, char* *JSON_BODY_NVS_CONTENT,char ** SYSTEM_MSG){
    (void)SYSTEM_MSG;
    *JSON_BODY_NVS_CONTENT = NULL;
    char KEY_B[16];
    bool HAS_B = LONG_KEY(KEY_B, key_content);
    esp_err_t r = ESP_FAIL;
    for (int TRY = 0; TRY <= NVS_MAX_RETRIES; TRY++){
        if (TRY) vTaskDelay(pdMS_TO_TICKS(200));
        nvs_handle_t H;
        if ((r = nvs_open(nvs_namespace, NVS_READONLY, &H)) == ESP_ERR_NVS_NOT_FOUND) break;
        if (r != ESP_OK) continue;
        int32_t LEN = 0;
        size_t N = 0;
        nvs_get_i32(H, key_length, &LEN);
        bool BLOB = HAS_B && LEN > NVS_TEXT_MAX;
        r = BLOB ? nvs_get_blob(H, KEY_B, NULL, &N) : nvs_get_str(H, key_content, NULL, &N);
        char *T = r == ESP_OK ? MEMORY_GET(N + 1) : NULL;
        if (r == ESP_OK && !T) r = ESP_ERR_NO_MEM;
        if (r == ESP_OK) r = BLOB ? nvs_get_blob(H, KEY_B, T, &N) : nvs_get_str(H, key_content, T, &N);
        nvs_close(H);
        if (r == ESP_OK){ T[N] = '\0'; *JSON_BODY_NVS_CONTENT = T; return ESP_OK; }
        free(T);
        if (r == ESP_ERR_NVS_NOT_FOUND) break;
    }
    if (r == ESP_ERR_NVS_NOT_FOUND) ESP_LOGI("READ_JSON_NVS", "%s: nothing stored yet", nvs_namespace);
    else ESP_LOGE("READ_JSON_NVS", "%s: %s", nvs_namespace, esp_err_to_name(r));
    return r;
}

esp_err_t READ_BLOB_TO_NVS(const char *nvs_namespace, const char *key,  void *data, size_t length){
    
    
     ESP_LOGI("READ_BLOB_TO_NVS", "NAMESPACE : %s KEY : %s", nvs_namespace ,key );
     
    esp_err_t err = ESP_FAIL;
    nvs_handle_t handle;
    uint8_t retry_count = 0;

    if (!nvs_namespace || !key || !data ) {//|| length < 0
        strlcpy(RESPOND_STATUS_CONTENT, "Invalid input arguments", sizeof(RESPOND_STATUS_CONTENT));
        ESP_LOGE("READ_BLOB_TO_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

    if (strlen(nvs_namespace) > 15 || strlen(key) > 15) {
        strlcpy(RESPOND_STATUS_CONTENT, "NVS key or namespace too long", sizeof(RESPOND_STATUS_CONTENT));
        ESP_LOGE("READ_BLOB_TO_NVS", "%s", RESPOND_STATUS_CONTENT);
        return ESP_ERR_INVALID_ARG;
    }

retry_nvs_open:
    err = nvs_open(nvs_namespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        if (err != ESP_ERR_NVS_NOT_FOUND && ++retry_count <= NVS_MAX_RETRIES)      /* nothing stored yet: waiting does not help */ {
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
    

    if ( length != 0 && required_size != length){
        ESP_LOGE("READ_BLOB_NVS","Size mismatch: expected=%d, actual=%d",length, required_size);
        nvs_close(handle);
        return ESP_FAIL;
}
    /* CHANGE 2026-12-28: a stored block that is larger than the buffer is refused.
     * REASON: the length of the caller was ignored, so an older, larger block was written past its buffer.
     *         Callers that pass 0 give a buffer of the stored size. */
    if (length != 0 && required_size > length){
        ESP_LOGE("READ_BLOB_TO_NVS", "%s: %u bytes stored, only %u fit", key, (unsigned)required_size, (unsigned)length);
        nvs_close(handle);
        return ESP_ERR_INVALID_SIZE;
    }
    length = required_size;
    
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


    nvs_close(handle);
    ESP_LOGI("READ_BLOB_TO_NVS", "Blob stored successfully (key=%s, len=%d)", key, length);
    return ESP_OK;
    
    
}