/*
 * COMM_MANAGER.h
 *
 * Decides which way the MQTT messages go. The rest of the firmware only calls COMM_PUBLISH().
 *   ETHERNET, WIFI  MQTT.c       esp-mqtt, one connection for each network
 *   GSM             COMM_GSM.c   Quectel EC200U on UART2
 *   LORA            COMM_LORA.c  short binary records
 * AUTO uses them in this order. A way without network is left out at once. When a way has a network but no broker,
 * and before GSM or LoRa is used, FALLBACK_AFTER_S must be over. The better way is tried all the time, and 15 s after
 * it works again the other one is switched off.
 *
 * CHANGE 2026-12-28: Ethernet is a way of its own, and one rule is used for all ways.
 * REASON: PROMPT.md part 6, automatic choice.
 */
#ifndef MAIN_COMM_MANAGER_H_
#define MAIN_COMM_MANAGER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "FCC_NETWORK.h"

typedef struct {
    bool CONNECTED;
    char TEXT[64];
} COMM_LINK_t;

typedef struct {
    uint8_t ACTIVE; // COMM_ETHERNET, COMM_WIFI, COMM_GSM, COMM_LORA, or 0 when nothing is connected
    COMM_LINK_t LINK[COMM_TYPE_COUNT];
    uint32_t LAST_CONNECTED;
    char LAST_ERROR[80];
} COMM_STATUS_t;

typedef struct {
    esp_err_t (*START)(void); // may be called again after STOP
    void (*STOP)(void);
    bool (*SEND)(const char *TOPIC, const char *DATA, int QOS, bool RETAIN); // must not block
    bool (*SEND_SURE)(const char *TOPIC, const char *DATA, bool RETAIN);     // waits for the broker. NULL: not possible
    size_t MAX_DATA;
} COMM_DRIVER_t;
extern const COMM_DRIVER_t COMM_DRIVER_ETHERNET, COMM_DRIVER_WIFI, COMM_DRIVER_GSM, COMM_DRIVER_LORA;

esp_err_t COMM_START(void);
void COMM_RELOAD(void); // after the settings changed
void COMM_STATUS(COMM_STATUS_t *OUT);
uint8_t COMM_ACTIVE(void);
const char *COMM_NAME(uint8_t LINK); // "NONE", "ETHERNET", ...
size_t COMM_MAX_DATA(void);          // largest message of the active link
bool COMM_PUBLISH(const char *TOPIC, const char *DATA, int QOS, bool RETAIN);
/* true: the broker has the message. Waits up to a minute, only for the task of CLOUD_ROUTER.c that sends stored data.
 */
bool COMM_PUBLISH_SURE(const char *TOPIC, const char *DATA, bool RETAIN);

/* Called by the links */
void COMM_LINK_STATE(COMM_TYPE_t LINK, bool CONNECTED, bool IS_ERROR, const char *TEXT);

#endif /* MAIN_COMM_MANAGER_H_ */
