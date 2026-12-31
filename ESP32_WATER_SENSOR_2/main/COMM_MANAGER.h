/*
 * COMM_MANAGER.h
 *
 * Decides which way the MQTT messages go. The rest of the firmware only calls COMM_PUBLISH().
 *   WIFI  MQTT.c       esp-mqtt
 *   GSM   COMM_GSM.c   Quectel EC200U on the RS232 port
 *   LORA  COMM_LORA.c  short binary records, works as soon as a module is added (COMM_LORA.h)
 * AUTO uses WiFi and changes to GSM when WiFi or the broker is gone for FALLBACK_AFTER_S.
 * It uses LoRa when GSM is off or not connected either.
 */
#ifndef MAIN_COMM_MANAGER_H_
#define MAIN_COMM_MANAGER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "FCC_NETWORK.h"

typedef struct { bool CONNECTED; char TEXT[64]; } COMM_LINK_t;
typedef struct {
    uint8_t     ACTIVE;                            // COMM_WIFI, COMM_GSM, COMM_LORA, or 0 when nothing is connected
    COMM_LINK_t LINK[COMM_TYPE_COUNT];
    uint32_t    LAST_CONNECTED;
    char        LAST_ERROR[80];
} COMM_STATUS_t;

typedef struct {
    esp_err_t (*START)(void);                      // may be called again after STOP
    void      (*STOP)(void);
    bool      (*SEND)(const char *TOPIC, const char *DATA, int QOS, bool RETAIN);      // must not block
    size_t      MAX_DATA;
} COMM_DRIVER_t;
extern const COMM_DRIVER_t COMM_DRIVER_WIFI, COMM_DRIVER_GSM, COMM_DRIVER_LORA;

esp_err_t COMM_START(void);
void      COMM_RELOAD(void);                       // after the settings changed
void      COMM_STATUS(COMM_STATUS_t *OUT);
uint8_t   COMM_ACTIVE(void);
size_t    COMM_MAX_DATA(void);                     // largest message of the active link
bool      COMM_PUBLISH(const char *TOPIC, const char *DATA, int QOS, bool RETAIN);

/* Called by the links */
void      COMM_LINK_STATE(COMM_TYPE_t LINK, bool CONNECTED, bool IS_ERROR, const char *TEXT);

#endif /* MAIN_COMM_MANAGER_H_ */
