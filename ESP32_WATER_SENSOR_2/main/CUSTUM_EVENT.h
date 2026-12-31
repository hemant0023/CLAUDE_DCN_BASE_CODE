/*
 * CUSTUM_EVENT.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_CUSTUM_EVENT_H_
#define MAIN_CUSTUM_EVENT_H_



#include "esp_event.h"


/* ============================================================
 * MAIN EVENT LOOP HANDLE
 * ============================================================ */
ESP_EVENT_DECLARE_BASE(MAIN_EVENT_BASE);
extern esp_event_loop_handle_t main_event_handle;


/* ============================================================
 * MAIN EVENT IDs
 * ============================================================ */
#define EVENT_GROUP_TAG  "EVENT_GROUP" 
typedef enum
{
    WIFI_STARTED,
    STA_WIFI_CONNECTED,
    STA_WIFI_DISCONNECTED,
    IP_GET,
    FIND_SBC,
    SEND_ESP_DATA,
    CONNECT_MQTT,
    MQTT_CONNECTED,
    AP_STA_WIFI_FALLBACK,
    STA_MODE_WIFI_FALLBACK,
    SEND_MQTT_DATA,

} MAIN_EVENT_ID_t;




#endif /* MAIN_CUSTUM_EVENT_H_ */
