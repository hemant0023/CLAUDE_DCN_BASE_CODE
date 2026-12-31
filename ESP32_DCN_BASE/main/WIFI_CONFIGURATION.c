#include "HEAP_DEBUG.h"
#include "ACTIVITY_LOG.h"
/*
 * WIFI_CONFIGURATION.c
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

#include <esp_log.h>
#include <esp_err.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_netif.h"


#include "esp_event.h"
#include "cJSON.h"
#include "DCN_API.h"

#include "GLOBAL_VARIABLE.h"
#include "CUSTUM_EVENT.h"
#include <WIFI_CONFIGURATION.h>
#include <HTTP_SERVER.h>
#include "DCN_CONFIGURATION.h"
#include "ETHERNET_CONFIGURATION.h"
#include "esp_timer.h"
#include "SETTINGS_TABLE.h"
#include "freertos/semphr.h"


static const char *WIFI_TAG = "WIFI";  


WIFI_CREDENTIAL_STRCT WIFI_CREDENTIAL = {0};

bool      WIFI_MODE_APSTA_STA_ENABLE = true;
uint16_t  STA_RETRY_COUNT = 0;
uint16_t  ap_count = 0;

wifi_mode_t WIFI_MODE = WIFI_MODE_NULL;
wifi_ap_record_t ap_info = {0};


#define RSSI_CONNECT_MIN           -80   // minimum RSSI to consider connecting
#define RSSI_SWITCH_DELTA          8     // must be this much better to consider switching
#define HYSTERESIS_COUNT           3     // consecutive scans required to confirm switch
#define TRY_AGAIN_FIRST_S 5              // doubles after each round of tries
#define TRY_AGAIN_LONGEST_S 60

static wifi_ap_record_t *SCAN_FOR(const char *SSID, uint16_t *COUNT);
static void TRY_AGAIN_LATER(void);
static void ROAM_START(void);

static volatile bool ROAMING; // the change to a stronger access point, no new try in the event handler
static uint32_t TRY_AGAIN_S = TRY_AGAIN_FIRST_S;

/* true: a network to join is set. */
static bool HAS_NETWORK(void) {
    return WIFI_CREDENTIAL.AP_SSID_STA_MODE[0] != '\0';
}

static NET_ADDRESS_t ADDRESS(void) {
    WIFI_CREDENTIAL_STRCT *W = &WIFI_CREDENTIAL;
    return (NET_ADDRESS_t){W->STATIC_IP, W->SUBNET_MASK, W->GATEWAY_IP, W->DNS_1, W->DNS_2};
}

/* CHANGE 2026-12-28: a network without a password and short names can be joined.
 * REASON: names shorter than 4 characters and open networks were refused.
 * CHANGE 2026-12-29: the weakest security comes from the setting WIFI_SECURITY. A network in a mixed mode counts as the
 * weaker one of the two. REASON: Czarai wants to choose it. */
static wifi_auth_mode_t WEAKEST_ALLOWED(void) {
    static const wifi_auth_mode_t MODES[] = {
        [SECURITY_OPEN] = WIFI_AUTH_OPEN,         [SECURITY_WPA] = WIFI_AUTH_WPA_PSK,
        [SECURITY_WPA2] = WIFI_AUTH_WPA2_PSK,     [SECURITY_WPA_WPA2] = WIFI_AUTH_WPA_PSK,
        [SECURITY_WPA3] = WIFI_AUTH_WPA3_PSK,     [SECURITY_WPA2_WPA3] = WIFI_AUTH_WPA2_PSK,
    };
    return WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE[0] == '\0' ? WIFI_AUTH_OPEN : MODES[WIFI_CREDENTIAL.SECURITY];
}

/* The choice of WIFI_SECURITY for a network that was found. "OTHER": this device cannot join it. */
static const char *SECURITY_NAME(wifi_auth_mode_t M) {
    switch (M) {
    case WIFI_AUTH_OPEN:
        return "OPEN";
    case WIFI_AUTH_WPA_PSK:
        return "WPA";
    case WIFI_AUTH_WPA2_PSK:
        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:
        return "WPA_WPA2";
    case WIFI_AUTH_WPA3_PSK:
        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:
        return "WPA2_WPA3";
    default:
        return "OTHER";
    }
}

const char *WIFI_WHY(void) {
    switch (WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ? 0 : WIFI_CREDENTIAL.WIFI_DISCOUNT_REASON_CODE) {
    case 0:
        return "";
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return "THE NETWORK HAS A WEAKER SECURITY THAN WIFI_SECURITY ALLOWS";
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        return "NETWORK NOT FOUND";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
        return "PASSWORD WRONG, OR THE NETWORK DID NOT ANSWER";
    default:
        return "CONNECTION LOST OR NOT POSSIBLE, TRYING AGAIN";
    }
}

int rssi_to_percent(int rssi){
	
    // Typical range: -100 (very weak) to -50 (excellent)
    int percent = 2 * (rssi + 100); // Map -100 to 0%, -50 to 100%
    if (percent > 100) percent = 100;
    if (percent < 0) percent = 0;
    return percent;
    
}

// Evaluate signal quality as text
const char* evaluate_rssi(int rssi) {
	
    if (rssi >= -45)    
     return "Excellent";
    else if (rssi >= -60) 
    return "Very Good";
    else if (rssi >= -65)
     return "Good";
    else if (rssi >= -75) 
    return "Fair";
    else if (rssi >= -80) 
    return "Poor";
    else return "Very Poor";
    
}


void GET_WIFI_RSSI_INFORMATION(){
	  
      if(WIFI_MODE == WIFI_MODE_STA || WIFI_MODE == WIFI_MODE_APSTA){
       err = esp_wifi_sta_get_ap_info(&ap_info);
       if(err == ESP_OK){
		   
          err = esp_wifi_sta_get_rssi(&WIFI_CREDENTIAL.RSSI_DBI);   
          if(err == ESP_OK){
             WIFI_CREDENTIAL.RSSI_PER  = rssi_to_percent(WIFI_CREDENTIAL.RSSI_DBI);
             strncpy(WIFI_CREDENTIAL.RSSI_EVA_STR, evaluate_rssi(WIFI_CREDENTIAL.RSSI_DBI),sizeof(WIFI_CREDENTIAL.RSSI_EVA_STR));
              ESP_LOGI("WIFI_INFO", "RSSI:%d dBm[%d%%]|%s|IP:%s|%s", WIFI_CREDENTIAL.RSSI_DBI, WIFI_CREDENTIAL.RSSI_PER , WIFI_CREDENTIAL.RSSI_EVA_STR ,WIFI_CREDENTIAL.STA_IP_STR ,WIFI_CREDENTIAL.AP_SSID_STA_MODE);
        }else{ESP_LOGW("GET_WIFI_RSSI_INFORMATION","RSSI SCANFailed to get RSSI: %s", esp_err_to_name(err));}
       }else{
             ESP_LOGE("GET_WIFI_RSSI_INFORMATION","RSSI SCAN Not connected to any AP:%s", esp_err_to_name(err));
            
       }
    }
	
	
}


 bool pick_best_bssid_for_ssid(const char *target_ssid, int16_t rssi_min, uint8_t bssid_out[6], int *out_rssi){
   
   
    uint16_t ap_count = 0;
    wifi_ap_record_t *list = SCAN_FOR(target_ssid, &ap_count);
    if(!list || ap_count == 0){
        if (list) {free(list);}
        return false;
    }

    int best_rssi = -127;
    int best_idx = -1;
    for (int i = 0; i < ap_count; ++i){
		
        if (strcmp((const char*)list[i].ssid, target_ssid) == 0){
			
            if (list[i].rssi > best_rssi && list[i].rssi >= rssi_min){
                best_rssi = list[i].rssi;
                best_idx = i;
            }
        }
    }

    if (best_idx >= 0){
        memcpy(bssid_out, list[best_idx].bssid, 6);
        if (out_rssi) *out_rssi = list[best_idx].rssi;
        if (list) { free(list);}
        return true;
    }

     if (list) { free(list); }
    return false;
}

 esp_err_t wifi_sta_connect_best_ap(void){
	
    const char *ssid  = WIFI_CREDENTIAL.AP_SSID_STA_MODE;
    const char *pass  = WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE;

    if (!HAS_NETWORK()) {
        return ESP_FAIL;
    }

    uint8_t best_bssid[6];
    int best_rssi = -127;

    /* CHANGE 2026-12-28: without a strong access point the network is tried without a fixed one.
     * REASON: the device kept the address of an access point that was switched off. */
    bool FOUND = pick_best_bssid_for_ssid(ssid, RSSI_CONNECT_MIN, best_bssid, &best_rssi);
    if (!FOUND) {
        ESP_LOGW("wifi_sta_connect_best_ap", "No strong access point found for SSID: %s", ssid);
    }

    wifi_config_t wifi_config = {0};

    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid));
    strncpy((char *)wifi_config.sta.password, pass, sizeof(wifi_config.sta.password) - 1);

    wifi_config.sta.threshold.authmode = WEAKEST_ALLOWED();
    wifi_config.sta.pmf_cfg.capable = true; // WPA3 needs it
    wifi_config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    wifi_config.sta.pmf_cfg.required = false;

    wifi_config.sta.bssid_set = FOUND;
    if (FOUND) {
        memcpy(wifi_config.sta.bssid, best_bssid, 6);
    }

    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if(err != ESP_OK){
        ESP_LOGE("wifi_sta_connect_best_ap", "esp_wifi_set_config failed: %s", esp_err_to_name(err));
        return err;
       }
 
     
   ESP_LOGI("wifi_sta_connect_best_ap", "COMPLETE");
    return err;
    
}

 void wifi_event_handler_sta(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data){

       const char*  TAG = "WIFI EVENT STA";
   
	  
	if (event_base == WIFI_EVENT){

        if (event_id == WIFI_EVENT_STA_START){
			  STA_RETRY_COUNT = 0; 
			  ESP_LOGI(TAG, "Wi-Fi STA Started");
			  
		    wifi_sta_connect_best_ap();
			  
		     ESP_LOGI("wifi_sta_connect_best_ap", "DISCONNECTING WIFI FOR CLEAR CHECK");
		     esp_wifi_disconnect();
		     vTaskDelay(pdMS_TO_TICKS(5));
		     err = esp_wifi_connect();
		    if (err != ESP_OK) {  ESP_LOGW(TAG, "ON WIFI_EVENT_STA_START esp_wifi_connect failed: %s", esp_err_to_name(err));}
			
        }else if(event_id == WIFI_EVENT_STA_DISCONNECTED){
			
			 ESP_LOGW(TAG, "Wi-Fi STA Disconnected!");
			 wifi_event_sta_disconnected_t *AP = (wifi_event_sta_disconnected_t *) event_data;
             ESP_LOGI(TAG, "Disconnected from SSID: %.*s", AP->ssid_len, (char *)AP->ssid);
             ESP_LOGI(TAG, "BSSID: %02x:%02x:%02x:%02x:%02x:%02x",AP->bssid[0], AP->bssid[1], AP->bssid[2],AP->bssid[3], AP->bssid[4], AP->bssid[5]);
             ESP_LOGI(TAG, "RSSI before disconnection: %d", AP->rssi);
             WIFI_CREDENTIAL.WIFI_DISCOUNT_REASON_CODE = AP->reason;
             WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
             /* CHANGE 2026-12-31: the reason in words. REASON: a too high WIFI_SECURITY could not be seen in the log. */
             ESP_LOGW(TAG, "Reason %d: %s", AP->reason, WIFI_WHY());
             
               esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,STA_WIFI_DISCONNECTED,NULL,0,portMAX_DELAY);

               if (ROAMING) {
                   return; // ROAM_TASK connects to the stronger access point
               }
                 if (STA_RETRY_COUNT < WIFI_CREDENTIAL.MAX_CONN_RETRY){
		               err = esp_wifi_connect();
		               if (err != ESP_OK) {  ESP_LOGW(TAG, "esp_wifi_connect failed: %s", esp_err_to_name(err));
		               }else{
		                STA_RETRY_COUNT++;
		               ESP_LOGI(TAG, "Retry to connect to  AP [%d/%d] ",STA_RETRY_COUNT,WIFI_CREDENTIAL.MAX_CONN_RETRY); }

                 } else {
                     /* CHANGE 2026-12-28: after the tries the device goes on, with a growing wait.
                      * REASON: with the hotspot on it never tried again until a restart. */
                     STA_RETRY_COUNT = 0;
                     if (WIFI_MODE != WIFI_MODE_APSTA) {
                         WIFI_MODE_APSTA_STA_ENABLE = false;
                         ESP_LOGE(TAG, " WIFI STATION FAILED TO CONNECT, THE HOTSPOT STARTS TOO");
                         esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, AP_STA_WIFI_FALLBACK, NULL, 0,
                                           portMAX_DELAY);
                     } else {
                         TRY_AGAIN_LATER();
                     }
                 }

                 /* CHANGE 2026-12-28: compared with event_id.
                  * REASON: the condition was always true, so every other event, also of the hotspot, cleared the retry
                  * count. */
        } else if (event_id == WIFI_EVENT_STA_CONNECTED) {
            ESP_LOGI(TAG, "WIFI_EVENT_STA_CONNECTED TO  ACCESS POINT..........");
        } else if (event_id == WIFI_EVENT_STA_STOP) {
            ESP_LOGI(TAG, "Wi-Fi STA Stopped");
        }

   }else if(event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP){
	
	    ESP_LOGI(TAG, "WIFI STATION GET  IP .............");
	    STA_RETRY_COUNT = 0;
        TRY_AGAIN_S = TRY_AGAIN_FIRST_S;
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        if (WIFI_CREDENTIAL.STATIC_DYNAMIC_IP) { // else the DNS servers of the router
            NET_ADDRESS_t A = ADDRESS();
            NET_DNS_SET(event->esp_netif, &A);
        }
        ESP_LOGI(WIFI_TAG, "WIFI STATION IP: " IPSTR, IP2STR(&event->ip_info.ip));
        snprintf(WIFI_CREDENTIAL.STA_IP_STR, sizeof(WIFI_CREDENTIAL.STA_IP_STR), IPSTR, IP2STR(&event->ip_info.ip));
        WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = true;
        GET_WIFI_RSSI_INFORMATION();
        
        esp_event_post_to(main_event_handle,MAIN_EVENT_BASE,IP_GET,NULL,0,portMAX_DELAY);


     }else if(event_base == IP_EVENT && event_id == IP_EVENT_STA_LOST_IP){   
		  WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
		  ESP_LOGE(TAG, "WIFI STATION IP_EVENT_STA_LOST_IP IPV4 address lost timer expires.");
		 
	  } 
    
}

 void wifi_event_handler_ap(void* arg, esp_event_base_t event_base,int32_t event_id, void* event_data){

 const char*  TAG = "WIFI EVENT AP";
 
if (event_base == WIFI_EVENT){
	
    switch (event_id) {
		
        case WIFI_EVENT_AP_START:
            ESP_LOGI(TAG, "WIFI AP Started");
        
            break;

        case WIFI_EVENT_AP_STOP:
            ESP_LOGI(TAG, "WIFI AP Stopped");
           
            break;

        case WIFI_EVENT_AP_STACONNECTED: {
            wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
            ESP_LOGI(TAG, "WIFI AP-Station connected: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
            break;
        }

        case WIFI_EVENT_AP_STADISCONNECTED: {
            wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
            ESP_LOGI(TAG, "WIFI AP-Station disconnected: "MACSTR", AID=%d", MAC2STR(event->mac), event->aid);
            break;
        }

          default:
            break;
    }
   
   } else if (event_base == IP_EVENT){
	   
	    switch (event_id) {
        case IP_EVENT_AP_STAIPASSIGNED: {
            ip_event_ap_staipassigned_t* event = (ip_event_ap_staipassigned_t*) event_data;
           
              snprintf(WIFI_CREDENTIAL.AP_LOCAL_IP_STR, sizeof(WIFI_CREDENTIAL.AP_LOCAL_IP_STR),"192.168.4.1");
              snprintf(WIFI_CREDENTIAL.AP_IP_STR, sizeof(WIFI_CREDENTIAL.AP_IP_STR), IPSTR, IP2STR(&event->ip));
             ESP_LOGI(TAG, "Station assigned IP: %s" ,WIFI_CREDENTIAL.AP_IP_STR);
            break;
        }

        default:
            break;
    }
	   
	   }
}

/* CHANGE 2026-12-28: one place starts the three modes, for the first start and for a change.
 * REASON: WIFI_INIT and WIFI_FALLBACK registered different handlers. In station mode the web server stopped
 * with each short loss of the network.
 * false: MODE is not one of the three. */
static bool WIFI_BEGIN(const char *MODE) {
    bool HOTSPOT = strcmp(MODE, "WIFI_AP_STA") == 0 || strcmp(MODE, "WIFI_AP") == 0;
    if (HOTSPOT) {
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler, &server);
        esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler, &server);
    } else if (strcmp(MODE, "WIFI_STA") == 0) {
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler, &server);
        wifi_init_sta();
        return true;
    } else {
        return false;
    }
    if (strcmp(MODE, "WIFI_AP") == 0) {
        wifi_init_ap();
    } else {
        wifi_init_ap_sta();
    }
    return true;
}

/* The start text for the setting WIFI_MODE. Without a network to join the hotspot must be there. */
static const char *MODE_WANTED(void) {
    WIFI_MODE_APSTA_STA_ENABLE = HAS_NETWORK() && WIFI_CREDENTIAL.MODE != WIFI_USE_HOTSPOT;
    if (WIFI_CREDENTIAL.MODE == WIFI_USE_HOTSPOT) {
        return "WIFI_AP";
    }
    return WIFI_CREDENTIAL.MODE == WIFI_USE_STATION && HAS_NETWORK() ? "WIFI_STA" : "WIFI_AP_STA";
}

void WIFI_FALLBACK(const char *MODE) {

    esp_wifi_get_mode(&WIFI_MODE);
    ESP_LOGI("WIFI_FALLBACK", "IN WIFI_FALLBACK");

    if (WIFI_MODE == WIFI_MODE_STA) {

        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &HTTP_connect_handler);

        ESP_LOGI("WIFI_FALLBACK", "CURRENT MODE :STA MODE");
        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_sta);
        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta);
        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_LOST_IP, &wifi_event_handler_sta);
        esp_wifi_disconnect();

    } else if (WIFI_MODE == WIFI_MODE_AP) {

        ESP_LOGI("WIFI_FALLBACK", "CURRENT MODE :AP MODE");

        esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler);
        esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler);

        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_ap);
        esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_ap);

    } else if (WIFI_MODE == WIFI_MODE_APSTA) {

        ESP_LOGI("WIFI_FALLBACK", "CURRENT MODE :AP+STA MODE");
        esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_START, &HTTP_connect_handler);
        esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_AP_STOP, &HTTP_disconnect_handler);

        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_ap);
        esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_ap);

        { // always: the flag already has the value for the next start
            esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler_sta);
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta);
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_LOST_IP, &wifi_event_handler_sta);
            esp_wifi_disconnect();
        }

    } else {

        ESP_LOGE("WIFI_FALLBACK", "WIFI_MODE INVALID MODE: %s", MODE);
    }

    WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG = false;
    ESP_LOGI("WIFI_FALLBACK", "FORCE STOP WIFI ");
    esp_wifi_stop();
    vTaskDelay(5 / portTICK_PERIOD_MS);
    ESP_LOGI("WIFI_FALLBACK", "FORCE DE-INIT WIFI ");
    esp_wifi_deinit();

    esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta_netif) {
        ESP_LOGI("WIFI_FALLBACK", "Destroying existing STA netif");
        esp_netif_destroy_default_wifi(sta_netif);
    }

    esp_netif_t *AP_netif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (AP_netif) {
        ESP_LOGI("WIFI_FALLBACK", "Destroying existing AP netif");
        esp_netif_destroy_default_wifi(AP_netif);
    }

    memset(WIFI_CREDENTIAL.STA_IP_STR, 0, sizeof(WIFI_CREDENTIAL.STA_IP_STR));
    memset(WIFI_CREDENTIAL.AP_IP_STR, 0, sizeof(WIFI_CREDENTIAL.AP_IP_STR));

    if (WIFI_BEGIN(MODE)) {
        ESP_LOGI("WIFI_FALLBACK", "STARTED %s", MODE);
    } else if (strcmp(MODE, "ESP_RESTART") == 0) {
        ESP_LOGI("WIFI_FALLBACK", "ESP_RESTART......");
        ACTIVITY_LOG("RESET_REQUEST", "SYSTEM", "Software restart requested");
        vTaskDelay(pdMS_TO_TICKS(300));
        (void)ACTIVITY_LOG_FLUSH(1500);
        esp_restart();

    } else {

        ESP_LOGE("WIFI_FALLBACK", "NOTHING MATCH INVALID MODE: %s", MODE);
        return;
    }

    esp_wifi_get_mode(&WIFI_MODE);
	return;
}

/* Copies the settings topic WIFI into WIFI_CREDENTIAL. */
static void WIFI_SETTINGS_READ(void) {
    WIFI_CREDENTIAL_STRCT *W = &WIFI_CREDENTIAL;
    WIFI_SET_t S;
    SETTINGS_GET(SET_WIFI, &S);
    strlcpy(W->AP_SSID_STA_MODE, S.SSID, sizeof(W->AP_SSID_STA_MODE));
    strlcpy(W->AP_PASSWORD_STA_MODE, S.PASSWORD, sizeof(W->AP_PASSWORD_STA_MODE));
    strlcpy(W->AP_SSID_AP_MODE, S.AP_SSID, sizeof(W->AP_SSID_AP_MODE));
    strlcpy(W->AP_PASSWORD_AP_MODE, S.AP_PASSWORD, sizeof(W->AP_PASSWORD_AP_MODE));
    strlcpy(W->STATIC_IP, S.STATIC_IP, sizeof(W->STATIC_IP));
    strlcpy(W->GATEWAY_IP, S.GATEWAY_IP, sizeof(W->GATEWAY_IP));
    strlcpy(W->SUBNET_MASK, S.SUBNET_MASK, sizeof(W->SUBNET_MASK));
    strlcpy(W->DNS_1, S.DNS_1, sizeof(W->DNS_1));
    strlcpy(W->DNS_2, S.DNS_2, sizeof(W->DNS_2));
    W->SECURITY = S.WIFI_SECURITY;
    W->MODE = S.WIFI_MODE;
    W->STATIC_DYNAMIC_IP = S.STATIC_DYNAMIC_IP == IP_FIXED;
    W->MAX_CONN_RETRY = S.MAX_CONN_RETRY;
    W->STA_AUTO_SWITCHING = S.STA_AUTO_SWITCHING;
    W->STA_AUTO_SWITCHING_SCAN_RATE = S.STA_AUTO_SWITCHING_SCAN_RATE;
    W->CHANNEL_AP = S.CHANNEL_AP;
    W->MAX_STA_CONN_AP = S.MAX_STA_CONN_AP;
    W->MAX_AP_LIST = 16;
    memset(&S, 0, sizeof(S));
}

/* CHANGE 2026-12-28: every change starts the WiFi again.
 * REASON: in dual mode the new values were only used after a restart of the device. */
void WIFI_SETTINGS_USE(void) {
    vTaskDelay(pdMS_TO_TICKS(500));                         // the browser gets its answer first
    WIFI_SETTINGS_READ();
    if (WIFI_MODE == WIFI_MODE_NULL) {
        return;                                             // WIFI_INIT comes later
    }
    STOP_START_HTTP_SERVER(&server, true, false);
    STA_RETRY_COUNT = 0;
    TRY_AGAIN_S = TRY_AGAIN_FIRST_S;
    WIFI_FALLBACK(MODE_WANTED());
    if (NETWORK_UP()) {
        STOP_START_HTTP_SERVER(&server, false, true); // the cable still works while the WiFi is joining
    }
    ROAM_START();
}

/* ==================== new tries ==================== */
/* A timer only sends the event, because the search for access points takes seconds. */
static void TRY_AGAIN_NOW(void *ARG) {
    (void)ARG;
    if (esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, WIFI_TRY_AGAIN, NULL, 0, 0) != ESP_OK) {
        TRY_AGAIN_LATER();
    }
}

static void TRY_AGAIN_LATER(void) {
    static esp_timer_handle_t TIMER;
    const esp_timer_create_args_t T = {.callback = TRY_AGAIN_NOW, .name = "WIFI_TRY"};
    if (TIMER == NULL && esp_timer_create(&T, &TIMER) != ESP_OK) {
        ESP_LOGE(WIFI_TAG, "no timer for the next try");
        return;
    }
    esp_timer_stop(TIMER); // an error only says that it was not running
    esp_err_t r = esp_timer_start_once(TIMER, TRY_AGAIN_S * 1000000ULL);
    ESP_LOGI(WIFI_TAG, "next try in %lu s: %s", (unsigned long)TRY_AGAIN_S, esp_err_to_name(r));
    TRY_AGAIN_S = TRY_AGAIN_S * 2 < TRY_AGAIN_LONGEST_S ? TRY_AGAIN_S * 2 : TRY_AGAIN_LONGEST_S;
}

void WIFI_CONNECT_AGAIN(void) {
    if (!WIFI_MODE_APSTA_STA_ENABLE || WIFI_MODE == WIFI_MODE_AP || WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG) {
        return;
    }
    wifi_sta_connect_best_ap();
    esp_err_t r = esp_wifi_connect();
    if (r != ESP_OK) {
        ESP_LOGW(WIFI_TAG, "new try failed: %s", esp_err_to_name(r));
        TRY_AGAIN_LATER();
    }
}

/* Every network, for the web page. */
wifi_ap_record_t *wifi_scan(uint16_t *found_ap_count){
    return SCAN_FOR(NULL, found_ap_count);
}

/* Only the access points of SSID, or all with NULL. NULL: none or an error. The caller frees the list. */
static wifi_ap_record_t *SCAN_FOR(const char *SSID, uint16_t *found_ap_count) {

    wifi_scan_config_t scan_config = {
        .ssid = (uint8_t *)SSID,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true,
        .scan_type = SSID != NULL ? WIFI_SCAN_TYPE_ACTIVE : WIFI_SCAN_TYPE_PASSIVE,
        .scan_time.active.min = 150,
        .scan_time.active.max = 200,

    };

    ESP_LOGI("WIFI_SCAN_TAG", "Starting Wi-Fi scan......");
    err = esp_wifi_scan_start(&scan_config, true);
    if(err != ESP_OK){ 
	  ESP_LOGE("WIFI_SCAN_TAG", "Scan start failed: %s", esp_err_to_name(err));
        return NULL;
     }

    uint16_t ap_count = 0;
    err = esp_wifi_scan_get_ap_num(&ap_count);
    if (err != ESP_OK){
        ESP_LOGE("WIFI_SCAN", "Failed to get AP count: %s", esp_err_to_name(err));
        return NULL;
    }ESP_LOGI("WIFI_SCAN", "Number of Access Points found: %d", ap_count);

    if (ap_count == 0){
        ESP_LOGW("WIFI_SCAN", "Number of Access Points found: %d", ap_count);
        return NULL;
      }
     
     if(ap_count > WIFI_CREDENTIAL.MAX_AP_LIST){
        ap_count = WIFI_CREDENTIAL.MAX_AP_LIST;
    }
    
    *found_ap_count = ap_count;  // Return the number of APs found
    wifi_ap_record_t *ap_records = (wifi_ap_record_t *)MEMORY_GET(ap_count * sizeof(wifi_ap_record_t));
    if (ap_records == NULL) {
        ESP_LOGE("WIFI_SCAN_TAG", "Memory allocation failed");
        return NULL;
    }


  if(esp_wifi_scan_get_ap_records(&ap_count, ap_records) != ESP_OK){
    ESP_LOGE("WIFI_SCAN_TAG", "Failed to get AP records");
      if (ap_records){
         free(ap_records);
         ap_records = NULL;
      }
    return NULL;
}

             for(int i = 0; i < ap_count; i++){		
              printf("SCAN NETWORK:%s |RSSI: %ddBm |CHANNEL: %d", ap_records[i].ssid, ap_records[i].rssi, ap_records[i].primary);
              printf("|MAC: %02x:%02x:%02x:%02x:%02x:%02x \n",ap_records[i].bssid[0], ap_records[i].bssid[1], ap_records[i].bssid[2],ap_records[i].bssid[3], ap_records[i].bssid[4], ap_records[i].bssid[5]);
            }

   
     return ap_records;
}

/* ==================== /wifi/scan ==================== */
/* POST starts the search as a job, GET gives the last result. */
static cJSON *LAST_SCAN;
static SemaphoreHandle_t SCAN_LOCK;

static cJSON *NETWORKS_JSON(const wifi_ap_record_t *AP, int COUNT) {
    cJSON *R = cJSON_CreateObject();
    cJSON *L = cJSON_AddArrayToObject(R, "NETWORKS");
    for (int i = 0; i < COUNT; i++) {
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "SSID", (const char *)AP[i].ssid);
        cJSON_AddNumberToObject(O, "SIGNAL_DBM", AP[i].rssi);
        cJSON_AddNumberToObject(O, "SIGNAL_PERCENT", rssi_to_percent(AP[i].rssi));
        cJSON_AddStringToObject(O, "SIGNAL", evaluate_rssi(AP[i].rssi));
        cJSON_AddNumberToObject(O, "CHANNEL", AP[i].primary);
        cJSON_AddBoolToObject(O, "PASSWORD_NEEDED", AP[i].authmode != WIFI_AUTH_OPEN);
        cJSON_AddStringToObject(O, "SECURITY", SECURITY_NAME(AP[i].authmode));
        cJSON_AddItemToArray(L, O);
    }
    cJSON_AddNumberToObject(R, "TOTAL", COUNT);
    return R;
}

static void SCAN_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    uint16_t COUNT = 0;
    (void)C;
    wifi_ap_record_t *AP = wifi_scan(&COUNT);
    if (AP == NULL && (err != ESP_OK || COUNT > 0)) {
        DCN_REFUSE(A, 409, "THE WIFI SCAN FAILED, TRY AGAIN");
        return;
    }
    cJSON *R = NETWORKS_JSON(AP, COUNT);
    esp_wifi_clear_ap_list();
    free(AP);
    if (SCAN_LOCK != NULL && xSemaphoreTake(SCAN_LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        cJSON_Delete(LAST_SCAN);
        LAST_SCAN = cJSON_Duplicate(R, true);
        xSemaphoreGive(SCAN_LOCK);
    }
    A->DATA = R;
    DCN_SAY(A, "%u NETWORKS FOUND", COUNT);
}

static esp_err_t SCAN_GET(httpd_req_t *req) {
    cJSON *R = NULL;
    if (SCAN_LOCK != NULL && xSemaphoreTake(SCAN_LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        R = LAST_SCAN != NULL ? cJSON_Duplicate(LAST_SCAN, true) : NETWORKS_JSON(NULL, 0);
        xSemaphoreGive(SCAN_LOCK);
    }
    return DCN_API_DATA(req, R);
}

/* ==================== stronger network ==================== */
/* CHANGE 2026-12-28: ROAM_TASK instead of STA_SSID_SCAN_TASK.
 * REASON: the old task only looked for the network while the hotspot was on alone. It never changed to a
 * stronger access point. New tries are now in WIFI_CONNECT_AGAIN.
 * Looks for a stronger access point with the same name. It must be stronger in several searches, one after
 * the other, so the device does not jump between two that are about the same. */
static bool STRONGER_FOUND(uint8_t BSSID[6]) {
    wifi_ap_record_t NOW;
    int BEST = 0;
    if (esp_wifi_sta_get_ap_info(&NOW) != ESP_OK ||
        !pick_best_bssid_for_ssid(WIFI_CREDENTIAL.AP_SSID_STA_MODE, RSSI_CONNECT_MIN, BSSID, &BEST)) {
        return false;
    }
    return memcmp(NOW.bssid, BSSID, 6) != 0 && BEST >= NOW.rssi + RSSI_SWITCH_DELTA;
}

static void ROAM_TO(const uint8_t BSSID[6]) {
    wifi_config_t C;
    ROAMING = true;
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(200)); // the event of the disconnect comes first
    esp_err_t r = esp_wifi_get_config(WIFI_IF_STA, &C);
    if (r == ESP_OK) {
        C.sta.bssid_set = true;
        memcpy(C.sta.bssid, BSSID, 6);
        r = esp_wifi_set_config(WIFI_IF_STA, &C);
    }
    memset(&C, 0, sizeof(C)); // holds the password
    ROAMING = false;
    if (r == ESP_OK) {
        r = esp_wifi_connect();
    }
    if (r != ESP_OK) {
        TRY_AGAIN_LATER();
    }
    ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "WiFi changes to a stronger access point: %s", esp_err_to_name(r));
}

static void ROAM_TASK(void *ARG) {
    uint8_t LAST[6] = {0};
    uint8_t BSSID[6];
    int COUNT = 0;
    (void)ARG;
    for (;;) {
        uint32_t WAIT_MS = WIFI_CREDENTIAL.STA_AUTO_SWITCHING_SCAN_RATE;
        vTaskDelay(pdMS_TO_TICKS(WAIT_MS >= 800 ? WAIT_MS : 8000));
        if (!WIFI_CREDENTIAL.STA_AUTO_SWITCHING || !WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG || !STRONGER_FOUND(BSSID)) {
            COUNT = 0;
            continue;
        }
        COUNT = memcmp(LAST, BSSID, 6) == 0 ? COUNT + 1 : 1;
        memcpy(LAST, BSSID, 6);
        if (COUNT >= HYSTERESIS_COUNT) {
            COUNT = 0;
            ROAM_TO(BSSID);
        }
    }
}

/* The task starts with the first use of the setting and then stays. */
static void ROAM_START(void) {
    static TaskHandle_t TASK;
    if (TASK == NULL && WIFI_CREDENTIAL.STA_AUTO_SWITCHING &&
        xTaskCreate(ROAM_TASK, "WIFI_ROAM", 4096, NULL, tskIDLE_PRIORITY + 1, &TASK) != pdPASS) {
        ESP_LOGE(WIFI_TAG, "no memory for the search for a stronger network");
    }
}

/* Name and password of the network to join. The driver needs no \0 when all places are used. */
static void NETWORK_FILL(wifi_config_t *C) {
    strncpy((char *)C->sta.ssid, WIFI_CREDENTIAL.AP_SSID_STA_MODE, sizeof(C->sta.ssid));
    strncpy((char *)C->sta.password, WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE, sizeof(C->sta.password));
    C->sta.threshold.authmode = WEAKEST_ALLOWED();
    C->sta.pmf_cfg.capable = true;
    C->sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
}

/* India: channels 1 to 13. */
static void COUNTRY_SET(void) {
    wifi_country_t C = {.cc = "IN", .schan = 1, .nchan = 13, .policy = WIFI_COUNTRY_POLICY_MANUAL};
    esp_err_t r = esp_wifi_set_country(&C);
    if (r != ESP_OK) {
        ESP_LOGE(WIFI_TAG, "country not set: %s", esp_err_to_name(r));
    }
}

void wifi_init_sta(void){

	
    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
     if (sta_netif == NULL) {
        ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
       }

       if (WIFI_CREDENTIAL.STATIC_DYNAMIC_IP) {
           NET_ADDRESS_t A = ADDRESS();
           NET_FIXED_ADDRESS_SET(sta_netif, &A);
       }

   esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,    &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT,   IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, &wifi_event_handler_sta, NULL);

   esp_netif_set_hostname(sta_netif, WIFI_CREDENTIAL.HOST_NAME_STR);
    
    wifi_config_t wifi_config = {
        .sta = {
			//.failure_retry_cnt
	
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
           
            .pmf_cfg = {
                .capable = false,
              
                .required = false
               
            },
        },
    };

    NETWORK_FILL(&wifi_config);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_max_tx_power(78);  // Set maximum TX power (78 = 19.5 dBm)
    esp_wifi_set_ps(WIFI_PS_NONE);  // Disable Wi-Fi power saving mode for max performance


    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
    
 }

/* CHANGE 2026-12-28: name and password of the hotspot come from the settings.
 * REASON: the name was fixed in the code. */
static void HOTSPOT_FILL(wifi_config_t *C) {
    size_t N = strlen(WIFI_CREDENTIAL.AP_SSID_AP_MODE);
    N = N < sizeof(C->ap.ssid) ? N : sizeof(C->ap.ssid);
    memcpy(C->ap.ssid, WIFI_CREDENTIAL.AP_SSID_AP_MODE, N);
    C->ap.ssid_len = N;
    strlcpy((char *)C->ap.password, WIFI_CREDENTIAL.AP_PASSWORD_AP_MODE, sizeof(C->ap.password));
}

void wifi_init_ap(){

    esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();
     if (ap_netif == NULL) {
        ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
       } 	  
	
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

   esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap,NULL);
   esp_event_handler_register(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap, NULL);
 
    wifi_config_t wifi_config_ap = {
        .ap = {
            .channel = WIFI_CREDENTIAL.CHANNEL_AP ,
            .max_connection = WIFI_CREDENTIAL.MAX_STA_CONN_AP,
			.authmode = WIFI_AUTH_WPA_WPA2_PSK,
			.pmf_cfg = {                            // Protected Management Frames 
            .capable = false,  // Enable PMF support
            .required = false // PMF is not mandatory
            }
        },
    };
           
           
HOTSPOT_FILL(&wifi_config_ap);
    wifi_config_ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
   
   
           esp_wifi_set_ps(WIFI_PS_NONE);
           COUNTRY_SET();
           esp_wifi_set_mode(WIFI_MODE_AP);
           esp_wifi_set_config(WIFI_IF_AP, &wifi_config_ap);
           esp_wifi_start();
    
           
}


esp_netif_t * WIFI_APSTA_MODE_STA_CONFIG(void){
	
      esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
     if (sta_netif == NULL) {
        ESP_LOGW("WIFI_APSTA_MODE_STA_CONFIG", "Failed to create default Wi-Fi AP netif");
       }

       if (WIFI_CREDENTIAL.STATIC_DYNAMIC_IP) {
           NET_ADDRESS_t A = ADDRESS();
           NET_FIXED_ADDRESS_SET(sta_netif, &A);
       }

   esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,    &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT,   IP_EVENT_STA_GOT_IP, &wifi_event_handler_sta, NULL);
   esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, &wifi_event_handler_sta, NULL);

   wifi_config_t wifi_config = {
       .sta =
           {
               //.failure_retry_cnt

               .threshold.authmode = WIFI_AUTH_WPA2_PSK,
               .pmf_cfg = {.capable = false,.required = false},
           },
   };

   NETWORK_FILL(&wifi_config);
   esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
   esp_wifi_set_max_tx_power(78); // Set maximum TX power (78 = 19.5 dBm)
   return sta_netif;
  
  }
 
 esp_netif_t * WIFI_APSTA_MODE_AP_CONFIG(void){
	 
	 esp_netif_t *esp_ap_netif = esp_netif_create_default_wifi_ap();
    if (esp_ap_netif == NULL){
    ESP_LOGW("WIFI", "Failed to create default Wi-Fi AP netif");
    
   } 
  
    esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,&wifi_event_handler_ap,NULL);
    esp_event_handler_register(IP_EVENT,   ESP_EVENT_ANY_ID, &wifi_event_handler_ap, NULL);


    wifi_config_t wifi_config_ap = {
           .ap = {
			    
               .channel = WIFI_CREDENTIAL.CHANNEL_AP , //6//1//11    
               .ssid_hidden= 0,
               .max_connection = WIFI_CREDENTIAL.MAX_STA_CONN_AP,
   			   .authmode = WIFI_AUTH_WPA2_PSK,
               .beacon_interval= 50, //100 
               .pairwise_cipher = WIFI_CIPHER_TYPE_CCMP ,// Use AES-CCMP encryption
               .csa_count = 5 ,//Channel Switch Announcement (CSA)  //4-10 (Medium)	Balanced approach: Allows clients time to prepare
           
             // .sae_pwe_h2e
            //.ftm_responder
            //.dtim_period
               .pmf_cfg = {      // Protected Management Frames   If true, ESP32 supports PMF, but does not force clients to use it.If true, PMF is required, and clients must support PMF to connect.
               .capable = false,  // Enable PMF support
               .required = false // PMF is optional for clients
            
            }
            
           },

   
    };


HOTSPOT_FILL(&wifi_config_ap);
  ESP_LOGW(WIFI_TAG, "wifi_config_ap.ap.ssid_len : %d",wifi_config_ap.ap.ssid_len);   


    wifi_config_ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
   
     esp_wifi_set_config(WIFI_IF_AP, &wifi_config_ap);
	
	  return esp_ap_netif;
	  
}

void wifi_init_ap_sta(void){
	
   
   wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
   esp_wifi_init(&cfg);

   COUNTRY_SET();

   esp_wifi_set_ps(WIFI_PS_NONE);
   esp_wifi_set_mode(WIFI_MODE_APSTA);

   ESP_LOGI(WIFI_TAG, "ESP_WIFI_MODE_AP_CONFIGURING......");
   WIFI_APSTA_MODE_AP_CONFIG();

   if (WIFI_MODE_APSTA_STA_ENABLE) {
       ESP_LOGI(WIFI_TAG, "ESP_WIFI_MODE_STA_CONFIGURING......");
       WIFI_APSTA_MODE_STA_CONFIG(); // the way to the internet is chosen by priority: cable, WiFi
     }
   
    esp_wifi_start();
    esp_wifi_get_mode(&WIFI_MODE); 		


}

void WIFI_HTTPD_REGISTER_URI(void) {

    static const DCN_ROUTE_t R[] = {
        {.URI = "/wifi/scan", .PLACE = "WIFI", .GET = SCAN_GET, .APPLY = SCAN_APPLY, .METHODS = DCN_POST, .MODULE = MODULE_WIFI,
         .RIGHT = RIGHT_CONTROL, .JOB = true},
    };
    if (SCAN_LOCK == NULL) {
        SCAN_LOCK = xSemaphoreCreateMutex();
    }
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}

void WIFI_INIT(){
	
	err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_NO_MEM){
       ESP_LOGE("WIFI_INIT", "esp_netif_init failed: %s", esp_err_to_name(err));
      }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE("WIFI_INIT", "esp_event_loop_create_default failed: %s", esp_err_to_name(err));
    }
	 
	 
	strlcpy(WIFI_CREDENTIAL.HOST_NAME_STR,DEVICE_LOGGER.AUTOMATION_DEVICE_NAME,sizeof(WIFI_CREDENTIAL.HOST_NAME_STR));
	WIFI_CREDENTIAL.RSSI_DBI = 0;
	WIFI_CREDENTIAL.RSSI_PER = 0;

     strncpy(WIFI_CREDENTIAL.MAC_ADDRESS_STR,NVS_STORAGE.ESP32_MAC_ADDRESS_STR,sizeof(WIFI_CREDENTIAL.MAC_ADDRESS_STR));
    
    if(strlen(NVS_STORAGE.SERIAL_NUMBER_STRING) >= 12 && strcmp(NVS_STORAGE.SERIAL_NUMBER_STRING,"NOT_CONFIGUARED") != 0){
		
    strlcpy(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR, NVS_STORAGE.SERIAL_NUMBER_STRING, sizeof(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR));
    
    }else{strlcpy(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR, "NOT_CONFIGUARED", sizeof(WIFI_CREDENTIAL.ESP_SERIAL_NUMBER_STR));}
  
    WIFI_SETTINGS_READ();

    /* CHANGE 2026-12-28: the mode comes from the setting WIFI_MODE.
     * REASON: "DUAL_MODE" was fixed in the code. */
    const char *MODE = MODE_WANTED();
    
    ESP_LOGI("WIFI_INIT", "mode %s, network \"%s\", password %s", MODE, WIFI_CREDENTIAL.AP_SSID_STA_MODE,WIFI_CREDENTIAL.AP_PASSWORD_STA_MODE[0] != '\0' ? "set" : "empty");
    WIFI_BEGIN(MODE);
    ROAM_START();
    esp_wifi_get_mode(&WIFI_MODE);      
            
}
