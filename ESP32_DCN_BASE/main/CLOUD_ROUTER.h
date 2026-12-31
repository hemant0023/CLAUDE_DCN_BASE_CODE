/*
 * CLOUD_ROUTER.h
 *
 * The MQTT topics of this device. BASE = BASE_TOPIC of the MQTT settings. mac = WiFi MAC of this
 * device in small letters with colons. The same messages go over WiFi, GSM or LoRa, see COMM_MANAGER.h.
 *   out  BASE/{mac}/live_info            live data, every PUBLISH_INTERVAL_S. "stored":true: kept on the SD card
 *                                        and sent later, "time_valid":false: the clock was not set
 *   out  BASE/{mac}/data                 measured values of one device, see DATA_LOG.h
 *   out  BASE/{mac}/status               ONLINE or OFFLINE, retained. The broker sends OFFLINE when the device is gone
 *   in   BASE/{mac}/get-info             {"message_id":"..."}  answer: ack with the live data
 *   in   BASE/{mac}/command              {"message_id":"...","command":"..."}
 *   out  BASE/ack/{message_id}           status RECEIVED PROCESSING SUCCESS FAILED TIMEOUT
 * Used by main.c, COMM_LORA.c, CLOUD_HTTP.c and the communication drivers. No lock is needed:
 * incoming messages go through a queue to one task.
 */
#ifndef MAIN_CLOUD_ROUTER_H_
#define MAIN_CLOUD_ROUTER_H_

#include <stdbool.h>
#include <stddef.h>
#include <esp_err.h>
#include "STORE_DATA.h"

struct cJSON;
esp_err_t CLOUD_START(void);
bool      CLOUD_TOPIC(int INDEX, char *OUT, size_t SIZE);                         // topics to subscribe, false: no more
void CLOUD_STATUS_MESSAGE(bool ONLINE, char TOPIC[80], char DATA[80]); // BASE/{mac}/status, retained
void      CLOUD_MESSAGE(const char *TOPIC, const char *DATA, bool RETAINED);      // copies and returns at once
struct cJSON *CLOUD_LIVE(void);                                                   // dcn_mac, time and the live data; the caller deletes it
bool CLOUD_KEEP(STORE_LIST_t LIST, const char *JSON); // to the SD card, marked with "stored":true
void CLOUD_HEADER_ADD(struct cJSON *O);               // the same into O
/* Sends measured values, or keeps them on the SD card. Copies and returns at once. */
void CLOUD_DATA(const char *JSON);
struct cJSON *CLOUD_HEADER(void);                                                 // dcn_mac and time

#endif /* MAIN_CLOUD_ROUTER_H_ */
