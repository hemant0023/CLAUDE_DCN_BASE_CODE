/*
 * CUSTUM_NVS_CONFIGURATION.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_CUSTUM_NVS_CONFIGURATION_H_
#define MAIN_CUSTUM_NVS_CONFIGURATION_H_


#include <nvs_flash.h>
#include <nvs.h>
#include <stdbool.h>

#define NVS_MAX_RETRIES  3

esp_err_t STORE_JSON_BODY_TO_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, int32_t content_length, const char *content,char ** SYSTEM_ERROR_MSG);
esp_err_t READ_JSON_BODY_FROM_NVS(const char *nvs_namespace, const char *key_length, const char *key_content, char * *JSON_BODY_NVS_CONTENT,char ** SYSTEM_ERROR_MSG);

/* true when something is stored under KEY. */
bool NVS_SAVED(const char *nvs_namespace, const char *key);
size_t NVS_BLOB_SIZE(const char *nvs_namespace, const char *key);      // 0: nothing stored
esp_err_t STORE_BLOB_TO_NVS(const char *nvs_namespace, const char *key, const void *data, size_t length);
esp_err_t READ_BLOB_TO_NVS(const char *nvs_namespace, const char *key,  void *data, size_t length);

void print_nvs_info();
esp_err_t NVS_CLEAR_NAMESPACE(const char *NVS_NAMESPACE);
esp_err_t NVS_CLEAR_NAMESPACE_KEY(const char *NVS_NAMESPACE , const char *key);
esp_err_t ERASE_KEY_FROM_NVS(const char *namespace_name,const char *key);
#endif /* MAIN_CUSTUM_NVS_CONFIGURATION_H_ */
