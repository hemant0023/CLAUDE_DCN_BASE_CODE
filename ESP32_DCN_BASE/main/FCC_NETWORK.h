/*
 * FCC_NETWORK.h
 *
 * The settings of the connections in the form that the modules use, and the certificates.
 * The values come from SETTINGS_TABLE.h, topics COMMUNICATION, GSM, LORA, MQTT, HTTP and RS485_1.
 *
 *   GET    /api/v1/certificates            what is stored, never the text itself
 *   POST   /api/v1/certificates            {"DCN_CERT":"-----BEGIN ...", "DCN_KEY":..., ...}
 *   DELETE /api/v1/certificates?NAME=CLIENT_CA
 *
 * CHANGE 2026-12-28: own storage and own settings pages removed.
 * REASON: one settings table and one page for each topic, see SETTINGS_API.h.
 */
#ifndef MAIN_FCC_NETWORK_H_
#define MAIN_FCC_NETWORK_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include "COMM_LORA.h"

typedef enum { COMM_AUTO, COMM_WIFI, COMM_GSM, COMM_LORA, COMM_ETHERNET, COMM_TYPE_COUNT } COMM_TYPE_t;

typedef enum { UART2_NONE, UART2_GSM, UART2_LORA, UART2_USE_COUNT } UART2_USE_t;
typedef enum { LORA_ON_SPI, LORA_ON_UART, LORA_CONNECTION_COUNT } LORA_CONNECTION_t;
typedef struct {
    uint8_t TYPE; // COMM_TYPE_t. AUTO: Ethernet, WiFi, GSM, LoRa
    bool GSM_ENABLED, LORA_ENABLED;
    char GSM_APN[40], GSM_USER[32], GSM_SECRET[32], GSM_PIN[9];
    uint32_t GSM_BAUD_RATE, LORA_BAUD_RATE;
    uint16_t FALLBACK_AFTER_S;           // the better way must be gone this long before AUTO changes
    int8_t GSM_TX_PIN, GSM_RX_PIN;       // GPIO of this device: TX goes to RXD of the module
    int8_t GSM_POWER_PIN, GSM_RESET_PIN; // PWRKEY and RESET_N over a transistor, high = pressed. -1: not connected
    LORA_SETTINGS_t LORA;
    bool ETHERNET_IN_AUTO, STORE_AND_SEND;
    uint8_t UART2_USE;       // UART2_USE_t: one of the two modules at a time
    uint8_t LORA_CONNECTION; // LORA_CONNECTION_t: LoRa on SPI leaves UART2 free
} COMM_SETTINGS_t;

typedef enum { MQTT_TCP, MQTT_TLS, MQTT_WS, MQTT_WSS } MQTT_TRANSPORT_t;
typedef struct {
    bool ENABLED, RETAIN, CLEAN_SESSION, VERIFY_SERVER, ONLINE_STATE;
    uint8_t TRANSPORT, QOS;
    uint16_t PORT, KEEP_ALIVE_S, PUBLISH_INTERVAL_S, TIMEOUT_MS, BUFFER_BYTES;
    char HOST[80], CLIENT_ID[40], USER_NAME[40], SECRET[64], BASE_TOPIC[40], WS_PATH[40];
} MQTT_SETTINGS_t;

typedef struct {
    bool ENABLED, VERIFY_SERVER;
    uint8_t AUTH_TYPE; // 0 none, 1 basic, 2 bearer
    uint8_t MAX_RETRY;
    bool CLOUD;    // the cloud server: CLOUD_CA checks it, and it does not get the certificate of this device
    bool MQTTS;    // cloud server only
    uint16_t PORT; // MQTTS only, else it is in SERVER_URL
    /* cloud server only */
    char CLIENT_ID[40], DEVICE_ID[40], BASE_TOPIC[40], REMOTE_USER[16];
    uint16_t KEEP_ALIVE_S;
    /* local server only */
    bool KEEP_ALIVE;
    uint16_t HEADER_BYTES;
    char METHOD[8], SERVER_URL[184], USER_NAME[40], SECRET[256];
    uint32_t TIMEOUT_MS, SYNC_INTERVAL_S;
} HTTP_SETTINGS_t;

typedef enum {
    CERT_DCN,       // of this device: for its web server, and for MQTT and HTTP. See DEVICE_IDENTITY.h
    CERT_DCN_KEY,
    CERT_DCN_CA,    // the certificates above CERT_DCN, sent with it. Optional
    CERT_CLIENT_CA, // checks the other side, for MQTT and HTTP, and the browsers with CLIENT_CHECK
    CERT_CLOUD_CA,  // checks the cloud server. Not stored: the public list decides
    CERT_UPDATE_CA, // checks the server with the updates, the same way
    CERT_COUNT
} FCC_CERT_t;

void FCC_NETWORK_HTTP_REGISTER(void);

void COMM_SETTINGS(COMM_SETTINGS_t *OUT);
void MQTT_SETTINGS(MQTT_SETTINGS_t *OUT);
void HTTP_SETTINGS(HTTP_SETTINGS_t *OUT);
void CLOUD_SETTINGS(HTTP_SETTINGS_t *OUT);
char *FCC_CERT_LOAD(FCC_CERT_t WHICH); // PEM text, free() it. NULL: nothing was uploaded

#endif /* MAIN_FCC_NETWORK_H_ */
