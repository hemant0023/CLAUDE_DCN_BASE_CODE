/*
 * CUSTUM_EVENT.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_CUSTUM_EVENT_H_
#define MAIN_CUSTUM_EVENT_H_


#include <stdbool.h>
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
typedef enum {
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
    WIFI_TRY_AGAIN,     // the wait after the failed tries is over
    ETHERNET_CONNECTED, // the cable has an address
    CLOCK_SYNCED,       // the time came from the internet
    WEB_CHECK_TIME_OVER, // no client with a certificate came
    WEB_CERT_CHANGED,   // the web server must start again
    SETTINGS_CHANGED,   // data: int32_t, the SETTINGS_ID_t of the topic

} MAIN_EVENT_ID_t;

esp_err_t MAIN_EVENT_CREATE(void);     // makes the loop, before any task posts an event
esp_err_t MAIN_EVENT_START(void);      // starts the handler and with it the WiFi


extern bool MQTT_REPORT_TASK_FLAG;             // live data may be sent, main.c
extern bool SETTING_TRANSMISSION_STATUS_FLAG;  // main.c

#endif /* MAIN_CUSTUM_EVENT_H_ */
