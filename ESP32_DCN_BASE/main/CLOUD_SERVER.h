/*
 * CLOUD_SERVER.h
 *
 * Sends the live data and the measured values to the cloud server, settings in /api/v1/cloud-server. It works beside the
 * MQTT broker and the web service that belong to the DCN, with its own task and its own list on the SD card.
 *   HTTPS: POST to SERVER_URL. The answer of the server can hold requests
 *   MQTTS: topics BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID/type, requests on .../request
 * Each message is {"type":"...","client":"CLIENT_ID","node":"CLOUD_DEVICE_ID",...}. All types: docs/CLOUD_SERVER.md
 * With USER_NAME and SECRET it logs in with Basic, with SECRET alone it sends "Authorization: Bearer SECRET" (HTTPS).
 *
 * CHANGE 2026-12-29: new file.
 * REASON: Czarai wants a cloud server with fields of its own, only for the master admin.
 */
#ifndef MAIN_CLOUD_SERVER_H_
#define MAIN_CLOUD_SERVER_H_

#include <stdbool.h>
#include <stddef.h>
#include <esp_err.h>
#include "CLOUD_HTTP.h"

esp_err_t CLOUD_SERVER_START(void);
void CLOUD_SERVER_DATA(const char *JSON);        // sends or keeps measured values. Copies and returns at once
bool CLOUD_SERVER_TEST(char *TEXT, size_t N);    // sends once with the saved settings, TEXT is the result
void CLOUD_SERVER_STATUS(SENDER_STATUS_t *OUT);

#endif /* MAIN_CLOUD_SERVER_H_ */
