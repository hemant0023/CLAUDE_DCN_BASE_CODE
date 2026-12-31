/*
 * WIFI_CONFIGURATION.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

/*Wi-Fi global variables
RSSI functions
AP scan / best-BSSID selection
STA connection
STA event handler
AP event handler
Wi-Fi fallback
cJSON generation
cJSON configuration parsing
HTTP configuration handler
NVS read/write integration*/

#ifndef MAIN_WIFI_CONFIGURATION_H_
#define MAIN_WIFI_CONFIGURATION_H_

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

#include <esp_http_server.h>

//#include <HTTP_SERVER.h>

//#include "esp_wifi_default.h"
//#include "esp_wifi_types_generic.h"
//#include "lwip/err.h"
//#include "lwip/sockets.h"
//#include "lwip/sys.h"
//#include "lwip/netdb.h"
//#include "lwip/dns.h"

typedef struct  {
    
    char AP_SSID_AP_MODE[32];
	char AP_PASSWORD_AP_MODE[32];
	
	char AP_SSID_STA_MODE[32];
	char AP_PASSWORD_STA_MODE[32];
	
    char MAC_ADDRESS_STR[20];
    char ESP_SERIAL_NUMBER_STR[20];
   
     char HOST_NAME_STR[20];
     char STA_IP_STR[20];
     char STA_CONNETED_MAC_STR[7];
     char AP_IP_STR[20];
     char AP_LOCAL_IP_STR[20];
     uint8_t WIFI_DISCOUNT_REASON_CODE;
     char LAST_STA_CONNECTED_IP[20];
	bool WIFI_CONNECTED_FLAG ;
	int16_t STA_AUTO_SWITCHING_SCAN_RATE;
	bool STA_AUTO_SWITCHING;
	char STATIC_IP[20];
	char GATEWAY_IP[20];
	bool STATIC_DYNAMIC_IP;
	char RSSI_EVA_STR[20];
	int RSSI_DBI;
	int RSSI_PER;
	uint8_t CHANNEL_AP;
	uint8_t MAX_STA_CONN_AP;
	uint8_t MAX_AP_LIST;
	uint8_t MAX_CONN_RETRY;
	char INIT_WIFI_MODE_STR[20];  // ACCESS_POINT_MODE || STATION_MODE
	char SYSTEM_ERROR_MSG[50];
	
}WIFI_CREDENTIAL_STRCT;


extern WIFI_CREDENTIAL_STRCT WIFI_CREDENTIAL;


extern bool WIFI_MODE_APSTA_STA_ENABLE;
extern bool ESP_WIFI_PASS_AP_ENABLE;

extern uint16_t STA_RETRY_COUNT;
extern uint16_t ap_count;

extern wifi_mode_t WIFI_MODE;
extern wifi_ap_record_t ap_info;
wifi_ap_record_t *wifi_scan(uint16_t *found_ap_count);

void wifi_init_sta(void);
void wifi_init_ap(void);
void wifi_init_ap_sta(void);
void WIFI_FALLBACK(char* MODE);
void WIFI_INIT();
int rssi_to_percent(int rssi);
const char *evaluate_rssi(int rssi);
void GET_WIFI_RSSI_INFORMATION(void);
void nvs_read_wifi();
void WIFI_HTTPD_REGISTER_URI(httpd_handle_t server);
esp_err_t WIFI_CONFIGURATION_HANDLER(httpd_req_t *req);
esp_err_t WIFI_AVAILABLE_NETWORK_HANDLER(httpd_req_t *req);
esp_err_t serve_WIFI_CONFIG_html(httpd_req_t *req);


#endif /* MAIN_WIFI_CONFIGURATION_H_ */
