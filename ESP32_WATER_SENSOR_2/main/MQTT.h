/*
 * MQTT.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 */

#ifndef MAIN_MQTT_H_
#define MAIN_MQTT_H_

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

#include "mqtt_client.h"

//#include "freertos/FreeRTOS.h"
//#include "freertos/task.h"


extern bool        MQTT_STOP_FLAG ;
extern bool        MQTT_INNITIALIZED_FLAG ;
extern bool        MQTT_CONNECTED_FLAG ;
extern int16_t     MQTT_MESSAGE_ID ;
extern char        MQTT_TOPIC_KEY[80];
typedef enum {
    MQTT_MODE_AUTO = 0,
    MQTT_MODE_TCP,   // plain mqtt:// host:1883
    MQTT_MODE_SSL,   // mqtts (TLS) host:8883
} mqtt_mode_t;

void        INITAILZE_MQTT(mqtt_mode_t mode);
void        MQTT_RESPONSE_SEND(const char* response_data);
void        MQTT_SUBSCRIBE_TOPIC(const char *topic, const char *PRE_TOPIC ,uint8_t QOS);
int16_t     PUBLISH_MQTT_DATA(const char *topic, const char *data,uint8_t QOS);
void        mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);
void        mqtt_error_handler(esp_mqtt_event_handle_t event);
void        MQTT_STOP_CLEAR();
void        MQTT_START_CLEAR();
void        MQTT_STOP_CLEAR_DESTROY();
#endif /* MAIN_MQTT_H_ */
