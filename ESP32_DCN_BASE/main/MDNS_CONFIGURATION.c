/*
 * MDNS_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */
#include <stdint.h>
#include "SETTINGS_TABLE.h"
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
#include "CUSTUM_EVENT.h"


//MDNS 
#include "mdns.h"
#include "MDNS_CONFIGURATION.h"
#define MDNS_TAG                 "MDNS"




MDNS_INFOMATION_STRUCT MDNS_INFORMATION = {0};

#include <WIFI_CONFIGURATION.h>
//#include <HTTP_SERVER.h>
//#include <CUSTUM_NVS_CONFIGURATION.h>
#include "DCN_CONFIGURATION.h"
#include "GLOBAL_VARIABLE.h"

esp_err_t start_mdns_service(){
	
    if (MDNS_INFORMATION.MDNS_INITIALIZED_FLAG){
        mdns_free();  // Free previous instance if running
        MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = false;
        ESP_LOGI(MDNS_TAG, "mDNS service stopped and will be reinitialized.");
      }

    
    err = mdns_init(); // Initialize mDNS
    if (err != ESP_OK) {
        ESP_LOGE(MDNS_TAG, "Failed to initialize mDNS: %s", esp_err_to_name(err));
         return ESP_FAIL;
    }
    
   
    ESP_LOGI(MDNS_TAG, "mDNS SERVICE INITIALIZED.......");
    
     esp_wifi_get_mode(&WIFI_MODE);

    if(WIFI_MODE == WIFI_MODE_STA){
       esp_netif_t *esp_netif_sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (esp_netif_sta) {
        mdns_register_netif(esp_netif_sta);
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ENABLE_IP4);
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ANNOUNCE_IP4);
    }
  }

  if (WIFI_MODE == WIFI_MODE_AP || WIFI_MODE == WIFI_MODE_APSTA) {
    esp_netif_t *esp_netif_ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (esp_netif_ap) {
        mdns_register_netif(esp_netif_ap);
        mdns_netif_action(esp_netif_ap, MDNS_EVENT_ENABLE_IP4);
        mdns_netif_action(esp_netif_ap, MDNS_EVENT_ANNOUNCE_IP4);
    }
  }


 /*      esp_netif_t *esp_netif_sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        mdns_register_netif(esp_netif_sta);
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ENABLE_IP4);
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ANNOUNCE_IP4);  */
        
      /*esp_netif_t *esp_netif_ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
        mdns_register_netif(esp_netif_sta); // Station
        mdns_register_netif(esp_netif_ap);  // Access Point
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ENABLE_IP4);
        mdns_netif_action(esp_netif_ap,  MDNS_EVENT_ENABLE_IP4);
        mdns_netif_action(esp_netif_sta, MDNS_EVENT_ANNOUNCE_IP4);
        mdns_netif_action(esp_netif_ap,  MDNS_EVENT_ANNOUNCE_IP4);*/
      
        
       /* char *TOKEN;
        TOKEN = strtok(NVS_STORAGE.SERIAL_NUMBER_STRING, "-"); // first part (before dash)
        TOKEN = strtok(NULL, "-");  // second part (after dash)
        if (TOKEN != NULL) {
          //printf("hostname_TOKEN: %s \n",TOKEN);  // Output: 21000101
       }*/
     
     
        // char before[10], after[10];
        // sscanf(NVS_STORAGE.SERIAL_NUMBER_STRING, "%[^-]-%s", before, after);
        // sprintf(NVS_STORAGE.dcn_hostname_TOKEN,"%s-%s",dcn_hostname,after);

        char before[20] = {0}, after[20] = {0};
        
         if (sscanf(NVS_STORAGE.SERIAL_NUMBER_STRING, "%19[^-]-%19s", before, after) == 2 && after[0] != '\0') {
            snprintf(NVS_STORAGE.dcn_hostname_TOKEN, sizeof(NVS_STORAGE.dcn_hostname_TOKEN), "%s-%s", dcn_hostname, after);
        } else {
            snprintf(NVS_STORAGE.dcn_hostname_TOKEN, sizeof(NVS_STORAGE.dcn_hostname_TOKEN), "%s", dcn_hostname);
        }

       if(MDNS_DEBUG){ ESP_LOGI(MDNS_TAG,"dcn_hostname: %s \n",NVS_STORAGE.dcn_hostname_TOKEN); }
    
    err = mdns_hostname_set(NVS_STORAGE.dcn_hostname_TOKEN);
    if (err != ESP_OK){
        ESP_LOGE(MDNS_TAG, "Failed to set mDNS hostname: %s", esp_err_to_name(err));
        mdns_free();
        MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = false;
        return ESP_FAIL;
    }
    
    err = mdns_instance_name_set(dcn_instance_name);
    if (err != ESP_OK) {
        ESP_LOGE(MDNS_TAG, "Failed to set mDNS instance name: %s", esp_err_to_name(err));
        mdns_free();
        MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = false;
         return ESP_FAIL;
    }
   
 
    mdns_txt_item_t serviceTxtData[5] ={
       // {"DCN_IP", NVS_STORAGE.DEVICE_NAME_NVS_STR},
        {"DCN_NAME", NVS_STORAGE.DEVICE_NAME_NVS_STR},
        {"DCN_SERIAL_ID", NVS_STORAGE.SERIAL_NUMBER_STRING},
        {"DCN_MAC_ADDR", NVS_STORAGE.ESP32_MAC_ADDRESS_STR},
        {"DCN_APP_VER",NVS_STORAGE.DCN_APP_VERSION},
        {"DCN_HAR_VER",NVS_STORAGE.DCN_HAR_VERSION},
    };


    WEB_SET_t WEB;
    SETTINGS_GET(SET_WEB, &WEB);
    err = mdns_service_add(dcn_instance_name, dcn_SERVICE_TYPE, dcn_SERVICE_PROTOCOL, WEB.HTTPS_PORT, serviceTxtData, 5);
    if (err != ESP_OK){
        ESP_LOGE(MDNS_TAG, "Failed to add mDNS service: %s", esp_err_to_name(err));
        mdns_free();
        MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = false;
         return ESP_FAIL;
    }
    
    
     MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = true;
     ESP_LOGI(MDNS_TAG, "mDNS service added successfully.");
   
     return ESP_OK;
}


 esp_err_t query_mdns_service(const char *service_TYPE, const char *proto){
   
// const char * if_str[] = {"STA", "AP", "ETH", "MAX"};
 const char * ip_protocol_str[] = {"V4", "V6", "MAX"};
   

     if (!MDNS_INFORMATION.MDNS_INITIALIZED_FLAG){
		  ESP_LOGI(MDNS_TAG, "query_mdns_service MDNS NOT INIT Initializing mDNS...");
		  err = start_mdns_service();
        if (err != ESP_OK) {
            ESP_LOGE(MDNS_TAG, "mDNS initialization failed: %s", esp_err_to_name(err));
          return ESP_FAIL;
        }
        
       
    }
    vTaskDelay( MDNS_MONITOR_INTERVAL_MS / portTICK_PERIOD_MS);
    MDNS_INFORMATION.MDNS_SEARCH_FLAG = false;
    
  if(MDNS_DEBUG){ESP_LOGI(MDNS_TAG, " MDNS QUERYING  INSTANCE NAME:%s Service Type:%s || Protocol:%s.local",SBC_INSTANCE_NAME ,service_TYPE, proto); }
   
    mdns_result_t *results = NULL;
    
    err =  mdns_query(SBC_INSTANCE_NAME, service_TYPE, proto, MDNS_TYPE_PTR, 2000, 20, &results);
    if (err == ESP_ERR_INVALID_STATE || err != ESP_OK ){
		  err = mdns_query_ptr(service_TYPE, proto, 2000, 20, &results);
          if (err != ESP_OK ){
               ESP_LOGE(MDNS_TAG, "MDNS QUERY POINTER FAILED: %s", esp_err_to_name(err));
              //mdns_free();
             // MDNS_INFORMATION.MDNS_INITIALIZED_FLAG = false;  // Mark as not initialized for next call
              //MDNS_INFORMATION.MDNS_INFORMATION.MDNS_SEARCH_FLAG = false;
              esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
             return ESP_FAIL;
             }
    }
    
    
    if(!results){
        if(MDNS_DEBUG){ ESP_LOGI(MDNS_TAG, "NO MDNS SEARCH RESULT FOUND"); }
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
       return ESP_FAIL;
    }
  
    mdns_result_t *r = results;
    while (r != NULL){
		
		if(MDNS_DEBUG){
			
         ESP_LOGI(MDNS_TAG, "---- MDNS SEARCH RESULT INFORMATION ----");
         ESP_LOGI(MDNS_TAG, "Interface:  Type: %s\n", ip_protocol_str[r->ip_protocol]);
         ESP_LOGI(MDNS_TAG, "Hostname       : %s", r->hostname ? r->hostname : "N/A");
         ESP_LOGI(MDNS_TAG, "Instance Name  : %s", r->instance_name ? r->instance_name : "N/A");
         ESP_LOGI(MDNS_TAG, "Service Type   : %s", r->service_type ? r->service_type : "N/A");
         ESP_LOGI(MDNS_TAG, "Protocol       : %s", r->proto ? r->proto : "N/A");
         ESP_LOGI(MDNS_TAG, "Port           : %u", r->port);
        // ESP_LOGI(MDNS_TAG, "TIME TO LIVE :   %lu", r->ttl);
        // ESP_LOGI(MDNS_TAG, "ESP NET_IF :   %d", r->esp_netif);      
        }
          
      // ESP_LOGI(MDNS_TAG, "ESP NET_IF :   %d", r->addr);  // SYSTEM ERROR 
      
        mdns_ip_addr_t *a = r->addr;
          if (!a) {
              ESP_LOGE(MDNS_TAG, "MDNS No IP address found in results");
              mdns_query_results_free(results);
              esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);
             return ESP_FAIL;
             }
             
             
        while (a){
			
            if (a->addr.type == ESP_IPADDR_TYPE_V6){
                ESP_LOGI(MDNS_TAG, "IPv6 Address   : " IPV6STR, IPV62STR(a->addr.u_addr.ip6));
            }else{
                ESP_LOGI(MDNS_TAG, "IPv4 Address   : " IPSTR, IP2STR(&(a->addr.u_addr.ip4)));
               
                snprintf(MDNS_INFORMATION.IP_RESULT_IPV4,IP_ADDR_STR_MAX_LEN, IPSTR, IP2STR(&(a->addr.u_addr.ip4)));
            }
            a = a->next;
         }

        // TXT records
        if (r->txt_count > 0) {
			
            ESP_LOGI(MDNS_TAG, "TXT Records    : %d", r->txt_count);
            for (int i = 0; i < r->txt_count; i++) {
			     if (r->txt[i].key &&  r->txt[i].value ) {
				ESP_LOGI(MDNS_TAG, "%s=%s", r->txt[i].key, r->txt[i].value); 
				}
            }
            
        }else{
            ESP_LOGI(MDNS_TAG, "No TXT records.");
        }

        r = r->next;
    }
    
    
   
    if(results){
    mdns_query_results_free(results);
    results = NULL;
    }
    
    // if(r){
    // mdns_query_results_free(r);
    // }
    
    MDNS_INFORMATION.MDNS_SEARCH_FLAG = true;
    
    if(strlen(MDNS_INFORMATION.IP_RESULT_IPV4) > 12 ){
    esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, portMAX_DELAY);
    return ESP_OK;
    
    }else{
    MDNS_INFORMATION.MDNS_SEARCH_FLAG = false;
	ESP_LOGE(MDNS_TAG, "query_mdns_service SBC_IP ERROR");
    esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, FIND_SBC, NULL, 0, portMAX_DELAY);        
	return ESP_FAIL;
	
	 }
	 
    return ESP_OK;
  }

