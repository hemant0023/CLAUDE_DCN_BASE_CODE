/*
 * ETHERNET_CONFIGURATION.h
 *
 * Network cable over a W5500 controller on the SPI bus of the SD card, and what WiFi and Ethernet share.
 * Settings: /api/v1/ethernet. Pins: BOARD_CONFIG.h. TODO: CONFIRM the controller and its pins.
 * Used by CUSTUM_EVENT.c (start), SETTINGS_API.c (state and changes), COMM_MANAGER.c and CLOUD_HTTP.c (NETWORK_UP).
 *
 * ETHERNET_SETTINGS_USE runs only in the task of the main event loop, so it needs no lock.
 */
#ifndef MAIN_ETHERNET_CONFIGURATION_H_
#define MAIN_ETHERNET_CONFIGURATION_H_

#include <stdbool.h>
#include <stddef.h>
#include <esp_err.h>
#include <esp_netif.h>

typedef struct {
    const char *IP;
    const char *MASK;
    const char *GATEWAY;
    const char *DNS_1; // empty: from the router, or the gateway with a fixed address
    const char *DNS_2;
} NET_ADDRESS_t;

typedef struct {
    bool FITTED;    // the board has the pins, and this program has the driver
    bool RUNNING;   // the controller answered
    bool LINK_UP;   // cable connected
    bool CONNECTED; // has an address
    char IP_ADDRESS[16];
    char STATUS[40];
} ETHERNET_STATE_t;

/* Starts, stops or starts again with the saved settings. A missing controller is only a status, not an error. */
void ETHERNET_SETTINGS_USE(void);
void ETHERNET_STATE_GET(ETHERNET_STATE_t *OUT);

/* true: WiFi or Ethernet has an address. */
bool NETWORK_UP(void);
/* The address of the device, Ethernet first. Empty text when there is none. */
void NETWORK_IP(char *OUT, size_t SIZE);

/* Fixed address and DNS for one interface. ESP_ERR_INVALID_ARG: a text is not an address. */
esp_err_t NET_FIXED_ADDRESS_SET(esp_netif_t *N, const NET_ADDRESS_t *A);
/* The DNS servers of the settings. Call it again when the address arrives, because DHCP brings its own. */
void NET_DNS_SET(esp_netif_t *N, const NET_ADDRESS_t *A);

#endif /* MAIN_ETHERNET_CONFIGURATION_H_ */
