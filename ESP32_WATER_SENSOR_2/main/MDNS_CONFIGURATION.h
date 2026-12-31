/*
 * MDNS_CONFIGURATION.h
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_MDNS_CONFIGURATION_H_
#define MAIN_MDNS_CONFIGURATION_H_

#include <stdint.h>
#include "stdbool.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include "unistd.h"
#include <math.h>
#include <inttypes.h>

#include <esp_err.h>

#define dcn_hostname "DCN"
#define dcn_instance_name "DCN_SERVER"
#define dcn_SERVICE_TYPE "_http"
#define dcn_SERVICE_PROTOCOL "_tcp"
#define dcn_PORT 80

//#define SBC_HOST_NAME           "sensewell"
#define SBC_INSTANCE_NAME       "SBC-server"
#define SERVICE_TYPE            "_server"
#define SERVICE_PROTOCOL        "_tcp"

#define MDNS_MONITOR_INTERVAL_MS 300  
#define MAX_MDNS_RETRIES 3 
#define IP_ADDR_STR_MAX_LEN 16
typedef struct{

 bool MDNS_INIT;
 char IP_RESULT_IPV4[IP_ADDR_STR_MAX_LEN];
 bool MDNS_INITIALIZED_FLAG;
 bool  MDNS_SEARCH_FLAG;
 
}MDNS_INFOMATION_STRUCT;

extern MDNS_INFOMATION_STRUCT MDNS_INFORMATION ;

esp_err_t start_mdns_service();
esp_err_t query_mdns_service(const char *service_TYPE, const char *proto);

#endif /* MAIN_MDNS_CONFIGURATION_H_ */
