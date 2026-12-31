/*
 * MQTT.h
 *
 *  Created on: 08-Aug-2026
 *      Author: Acer
 *
 * MQTT over Ethernet and WiFi (COMM_DRIVER_ETHERNET and COMM_DRIVER_WIFI in COMM_MANAGER.h). Broker, user and
 * certificates come from /api/v1/mqtt and /api/v1/certificates. Topics are handled in CLOUD_ROUTER.c.
 */
#ifndef MAIN_MQTT_H_
#define MAIN_MQTT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern bool MQTT_CONNECTED_FLAG; // connected over Ethernet or WiFi
extern int16_t     MQTT_MESSAGE_ID;
extern char        MQTT_TOPIC_KEY[80];

/* Older callers. Both go over the link that is active, WiFi or GSM. 254 = accepted, -1 = not sent. */
int16_t     PUBLISH_MQTT_DATA(const char *topic, const char *data, uint8_t QOS);
void MQTT_TRY_NOW(void);              // a network is back, the grown wait ends
bool MQTT_TEST(char *TEXT, size_t N); // connects once with the saved settings, up to 20 s, TEXT is the result
struct esp_mqtt_error_codes;
void MQTT_ERROR_TEXT(const struct esp_mqtt_error_codes *E, char *TEXT, size_t N);
void        MQTT_RESPONSE_SEND(const char *response_data);

#endif /* MAIN_MQTT_H_ */
