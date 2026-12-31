/*
 * CLOUD_ROUTER.h
 *
 * The MQTT topics of the Fuel Connect topic document. BASE = BASE_TOPIC of the MQTT settings, for
 * example czar/001 (001 = site). mac = WiFi MAC of this device in small letters with colons.
 *   out  BASE/{mac}/{dispenser}/live_info            BASE/{mac}/atg/{atg}/live_info
 *   in   BASE/dcn_all/{product}/set-price            BASE/{mac}/dcn_all/{product}/set-price
 *        BASE/{mac}/{dispenser}/{pump}/{nozzle}/{product}/set-price      pump and nozzle may be ALL
 *        BASE/{mac}/{dispenser}/{pump}/{nozzle}/{product}/get-price
 *        BASE/{mac}/atg/{atg}/set-config             BASE/{mac}/atg/{atg}/get-config
 *   out  BASE/pts_ack/{message_id}                   status RECEIVED PROCESSING SUCCESS FAILED TIMEOUT
 * dispenser = its serial number, pump = DISPLAY_POS_ID, nozzle = NOZZLE_POS_ID, atg = serial number of the probe.
 */
#ifndef MAIN_CLOUD_ROUTER_H_
#define MAIN_CLOUD_ROUTER_H_

#include <stdbool.h>
#include <stddef.h>
#include <esp_err.h>

struct cJSON;
esp_err_t CLOUD_START(void);
bool      CLOUD_TOPIC(int INDEX, char *OUT, size_t SIZE);                         // topics to subscribe, false: no more
void      CLOUD_MESSAGE(const char *TOPIC, const char *DATA, bool RETAINED);      // copies and returns at once
struct cJSON *CLOUD_DISPENSER_LIVE(void);                                         // NULL while no dispenser is connected
struct cJSON *CLOUD_HEADER(void);                                                 // dcn_mac and time

#endif /* MAIN_CLOUD_ROUTER_H_ */
