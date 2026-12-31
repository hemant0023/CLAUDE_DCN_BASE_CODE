/*
 * FCC_NETWORK.h
 *
 * Settings of the connections, kept in flash, and their web pages:
 *   /FCC_COMMUNICATION            which way the MQTT messages go: AUTO, WIFI, GSM or LORA
 *   /FCC_MQTT_CONFIGURATION       broker
 *   /FCC_HTTP_CONFIGURATION       own web service that gets the live data
 *   /FCC_ETHERNET_CONFIGURATION   stored only, no controller is fitted
 *   /FCC_UART_CONFIGURATION       RS232 and RS485_1..4 (only RS485_1 is fitted)
 *   /FCC_CERTIFICATE              CA, client certificate and key for HTTPS and MQTTS
 * Secrets and private keys are never sent back.
 */
#ifndef MAIN_FCC_NETWORK_H_
#define MAIN_FCC_NETWORK_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>
#include "COMM_LORA.h"

typedef enum { COMM_AUTO, COMM_WIFI, COMM_GSM, COMM_LORA, COMM_TYPE_COUNT } COMM_TYPE_t;

typedef struct {
    uint8_t  TYPE;                    // COMM_TYPE_t. AUTO: WiFi, then GSM, then LoRa
    bool     GSM_ENABLED, LORA_ENABLED;
    char     GSM_APN[40], GSM_USER[32], GSM_SECRET[32], GSM_PIN[9];
    uint32_t GSM_BAUD_RATE, LORA_BAUD_RATE;
    uint16_t FALLBACK_AFTER_S;        // WiFi must be gone this long before AUTO changes
    uint16_t NOT_USED;                // stored settings of the firmware before end here; new fields only below
    int8_t   GSM_TX_PIN, GSM_RX_PIN;  // GPIO of this device: TX goes to RXD of the module
    int8_t   GSM_POWER_PIN, GSM_RESET_PIN;          // PWRKEY and RESET_N over a transistor, high = pressed. -1: not connected
    LORA_SETTINGS_t LORA;
} COMM_SETTINGS_t;

typedef enum { MQTT_TCP, MQTT_TLS, MQTT_WS, MQTT_WSS } MQTT_TRANSPORT_t;
typedef struct {
    bool     ENABLED, RETAIN, CLEAN_SESSION, VERIFY_SERVER;
    uint8_t  TRANSPORT, QOS;
    uint16_t PORT, KEEP_ALIVE_S, PUBLISH_INTERVAL_S;
    char     HOST[80], CLIENT_ID[40], USER_NAME[40], SECRET[64], BASE_TOPIC[40];
} MQTT_SETTINGS_t;

typedef struct {
    bool     ENABLED, VERIFY_SERVER;
    uint8_t  AUTH_TYPE;               // 0 none, 1 basic, 2 bearer
    uint8_t  MAX_RETRY;
    char     METHOD[8], SERVER_URL[160], USER_NAME[40], SECRET[256];
    uint32_t TIMEOUT_MS, SYNC_INTERVAL_S;
} HTTP_SETTINGS_t;

typedef enum { CERT_HTTP_CA, CERT_HTTP_CLIENT, CERT_HTTP_KEY, CERT_MQTT_CA, CERT_MQTT_CLIENT, CERT_MQTT_KEY, CERT_COUNT } FCC_CERT_t;

void  FCC_NETWORK_LOAD(void);         // after NVS, before the serial ports and the cloud start
void  FCC_NETWORK_HTTP_REGISTER(httpd_handle_t server);

void  COMM_SETTINGS(COMM_SETTINGS_t *OUT);
void  MQTT_SETTINGS(MQTT_SETTINGS_t *OUT);       // BASE_TOPIC and CLIENT_ID are never empty
void  HTTP_SETTINGS(HTTP_SETTINGS_t *OUT);
char *FCC_CERT_LOAD(FCC_CERT_t WHICH);           // PEM text, free() it; NULL when not stored

#endif /* MAIN_FCC_NETWORK_H_ */
