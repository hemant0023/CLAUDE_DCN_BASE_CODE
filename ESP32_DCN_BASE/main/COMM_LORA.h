/*
 * COMM_LORA.h
 *
 * LoRa for places without WiFi and mobile network. The data format is in LORA_PAYLOAD.h.
 *
 * LORA_CONNECTION chooses the driver: LORA_SX1262.c on SPI or LORA_UART.c on UART2. For another module write a
 * file with the four functions of LORA_RADIO_t and add it to LORA_RADIO() in COMM_LORA.c. Nothing else changes.
 */
#ifndef MAIN_COMM_LORA_H_
#define MAIN_COMM_LORA_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

/* NEAR, MEDIUM and FAR set spreading factor, bandwidth and coding rate. CUSTOM uses the entered ones. */
typedef enum { LORA_NEAR, LORA_MEDIUM, LORA_FAR, LORA_CUSTOM, LORA_RANGES } LORA_RANGE_t;
extern const char *const LORA_RANGE_NAMES[LORA_RANGES];

typedef struct {
    uint8_t  RANGE, SPREADING_FACTOR, CODING_RATE;       // 7 to 12, 5 to 8 (4/5 to 4/8)
    int8_t   POWER_DBM;
    uint16_t BANDWIDTH_KHZ;                              // 125, 250, 500
    uint16_t NETWORK_ID, DEVICE_ID, GATEWAY_ID, SEND_INTERVAL_S;
    uint32_t FREQUENCY_KHZ, BAUD_RATE; // baud rate, TX and RX: only for a module on UART2
    int8_t TX_PIN, RX_PIN;
    uint8_t  KEY[16];
    bool     KEY_SET;
} LORA_SETTINGS_t;

typedef struct {
    const char *NAME;
    esp_err_t (*START)(const LORA_SETTINGS_t *S);        // sets frequency, SF, bandwidth, coding rate and power
    void      (*STOP)(void);
    bool      (*SEND)(const uint8_t *FRAME, size_t N);   // returns when it is on the air
    int       (*RECEIVE)(uint8_t *FRAME, size_t MAX_N, uint32_t WAIT_MS, int *RSSI_DBM);      // bytes, 0 = nothing came
} LORA_RADIO_t;
extern const LORA_RADIO_t LORA_RADIO_SX1262, LORA_RADIO_UART;
const LORA_RADIO_t *LORA_RADIO(uint8_t CONNECTION); // LORA_CONNECTION_t. NULL: the board has no pins for it

void     LORA_RANGE_USE(LORA_SETTINGS_t *S);             // fills SF, bandwidth and coding rate for NEAR, MEDIUM, FAR
size_t   LORA_FRAME_SIZE(const LORA_SETTINGS_t *S);      // longest frame, shorter for a slow setting
uint32_t LORA_FRAME_MS(const LORA_SETTINGS_t *S);        // time on the air of the longest frame

#endif
