/*
 * ETHERNET_CONFIGURATION.c - see ETHERNET_CONFIGURATION.h
 */
#include "ETHERNET_CONFIGURATION.h"

#include <stdio.h>
#include <string.h>

#include <driver/spi_master.h>
#include <esp_eth.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_mac.h>

#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "CUSTUM_EVENT.h"
#include "GPIO_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "WIFI_CONFIGURATION.h"

#define ETH_SPI_HOST SPI2_HOST // the bus of the SD card, see SDSPI_HOST_DEFAULT
#define ETH_SPI_MHZ 20
#define ETH_ROUTE_PRIORITY 200 // above WiFi (100), so the cable is used first

static const char *TAG = "ETHERNET";
static esp_netif_t *NETIF;
static esp_eth_handle_t DRIVER;
static esp_eth_mac_t *MAC;
static esp_eth_phy_t *PHY;
static esp_eth_netif_glue_handle_t GLUE;
static ETHERNET_SET_t SET; // the settings that are in use
static ETHERNET_STATE_t STATE = {.STATUS = "OFF"};

/* ==================== both networks ==================== */
bool NETWORK_UP(void) {
    return STATE.CONNECTED || WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG;
}

void NETWORK_IP(char *OUT, size_t SIZE) {
    strlcpy(OUT,
            STATE.CONNECTED                       ? STATE.IP_ADDRESS
            : WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ? WIFI_CREDENTIAL.STA_IP_STR
                                                  : "",
            SIZE);
}

static bool DNS_ONE(esp_netif_t *N, const char *TEXT, esp_netif_dns_type_t PLACE) {
    esp_netif_dns_info_t D = {.ip.type = ESP_IPADDR_TYPE_V4};
    if (TEXT == NULL || TEXT[0] == '\0' || esp_netif_str_to_ip4(TEXT, &D.ip.u_addr.ip4) != ESP_OK ||
        D.ip.u_addr.ip4.addr == 0) {
        return false;
    }
    esp_err_t r = esp_netif_set_dns_info(N, PLACE, &D);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "DNS %s not used: %s", TEXT, esp_err_to_name(r));
    }
    return r == ESP_OK;
}

void NET_DNS_SET(esp_netif_t *N, const NET_ADDRESS_t *A) {
    DNS_ONE(N, A->DNS_1, ESP_NETIF_DNS_MAIN);
    DNS_ONE(N, A->DNS_2, ESP_NETIF_DNS_BACKUP);
}

esp_err_t NET_FIXED_ADDRESS_SET(esp_netif_t *N, const NET_ADDRESS_t *A) {
    esp_netif_ip_info_t I = {0};
    if (N == NULL || esp_netif_str_to_ip4(A->IP, &I.ip) != ESP_OK ||
        esp_netif_str_to_ip4(A->MASK, &I.netmask) != ESP_OK || esp_netif_str_to_ip4(A->GATEWAY, &I.gw) != ESP_OK) {
        ESP_LOGE(TAG, "fixed address %s, mask %s, gateway %s cannot be used", A->IP, A->MASK, A->GATEWAY);
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t r = esp_netif_dhcpc_stop(N);
    if (r == ESP_OK || r == ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
        r = esp_netif_set_ip_info(N, &I);
    }
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "fixed address %s not set: %s", A->IP, esp_err_to_name(r));
        return r;
    }
    if (!DNS_ONE(N, A->DNS_1, ESP_NETIF_DNS_MAIN)) {
        DNS_ONE(N, A->GATEWAY, ESP_NETIF_DNS_MAIN);
    }
    DNS_ONE(N, A->DNS_2, ESP_NETIF_DNS_BACKUP);
    ESP_LOGI(TAG, "fixed address %s, mask %s, gateway %s", A->IP, A->MASK, A->GATEWAY);
    return ESP_OK;
}

/* ==================== Ethernet ==================== */
static void STATUS_SET(const char *TEXT) {
    strlcpy(STATE.STATUS, TEXT, sizeof(STATE.STATUS));
    ESP_LOGI(TAG, "%s", TEXT);
}

static NET_ADDRESS_t ADDRESS(void) {
    return (NET_ADDRESS_t){SET.STATIC_IP, SET.SUBNET_MASK, SET.GATEWAY_IP, SET.DNS_1, SET.DNS_2};
}

/* Runs in the system event task. */
static void ON_ETHERNET(void *ARG, esp_event_base_t BASE, int32_t ID, void *DATA) {
    (void)ARG;
    if (BASE == ETH_EVENT && ID == ETHERNET_EVENT_CONNECTED) {
        STATE.LINK_UP = true;
        STATUS_SET("WAITING FOR AN ADDRESS");
    } else if (BASE == ETH_EVENT && ID == ETHERNET_EVENT_DISCONNECTED) {
        STATE.LINK_UP = false;
        STATE.CONNECTED = false;
        STATUS_SET("NO CABLE");
        ACTIVITY_LOG("NETWORK_CHANGE", "SYSTEM", "Ethernet cable disconnected");
    } else if (BASE == IP_EVENT && ID == IP_EVENT_ETH_LOST_IP) {
        STATE.CONNECTED = false;
        STATUS_SET("ADDRESS LOST");
    } else if (BASE == IP_EVENT && ID == IP_EVENT_ETH_GOT_IP) {
        NET_ADDRESS_t A = ADDRESS();
        snprintf(STATE.IP_ADDRESS, sizeof(STATE.IP_ADDRESS), IPSTR, IP2STR(&((ip_event_got_ip_t *)DATA)->ip_info.ip));
        /* CHANGE 2026-12-29: only with a fixed address.
         * REASON: the DNS fields have standard values now, they would replace the servers of the router. */
        if (SET.IP_MODE == IP_FIXED) {
            NET_DNS_SET(NETIF, &A);
        }
        STATE.CONNECTED = true;
        STATUS_SET("CONNECTED");
        ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "Ethernet connected, address %s", STATE.IP_ADDRESS);
        esp_err_t r =
            esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, ETHERNET_CONNECTED, NULL, 0, pdMS_TO_TICKS(1000));
        if (r != ESP_OK) {
            ESP_LOGE(TAG, "event not sent: %s", esp_err_to_name(r));
        }
    }
}

#if CONFIG_ETH_SPI_ETHERNET_W5500
/* Makes MAC and PHY of the controller. The bus may be started already by the SD card. */
static esp_err_t CHIP_NEW(void) {
    static const int8_t PINS[] = {ETH_CS_PIN, ETH_INT_PIN, ETH_RESET_PIN};
    spi_bus_config_t BUS = {.mosi_io_num = PIN_NUM_MOSI,
                            .miso_io_num = PIN_NUM_MISO,
                            .sclk_io_num = PIN_NUM_CLK,
                            .quadwp_io_num = -1,
                            .quadhd_io_num = -1,
                            .max_transfer_sz = 2000};
    spi_device_interface_config_t DEVICE = {
        .mode = 0, .clock_speed_hz = ETH_SPI_MHZ * 1000 * 1000, .spics_io_num = ETH_CS_PIN, .queue_size = 20};
    esp_err_t r = PINS_TAKE(PINS_ETHERNET, PINS, sizeof(PINS));
    if (r != ESP_OK) {
        STATUS_SET("PIN USED BY ANOTHER PART");
        return r;
    }
    r = gpio_install_isr_service(0);
    if (r == ESP_OK || r == ESP_ERR_INVALID_STATE) {
        r = spi_bus_initialize(ETH_SPI_HOST, &BUS, SPI_DMA_CH_AUTO);
    }
    if (r != ESP_OK && r != ESP_ERR_INVALID_STATE) {
        STATUS_SET("SPI BUS NOT STARTED");
        return r;
    }
    eth_mac_config_t M = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t P = ETH_PHY_DEFAULT_CONFIG();
    eth_w5500_config_t W = ETH_W5500_DEFAULT_CONFIG(ETH_SPI_HOST, &DEVICE);
    W.int_gpio_num = ETH_INT_PIN;
    P.reset_gpio_num = ETH_RESET_PIN;
    MAC = esp_eth_mac_new_w5500(&W, &M);
    PHY = esp_eth_phy_new_w5500(&P);
    return MAC != NULL && PHY != NULL ? ESP_OK : ESP_ERR_NO_MEM;
}
#define DRIVER_BUILT (ETH_CS_PIN >= 0)
#else
static esp_err_t CHIP_NEW(void) {
    return ESP_ERR_NOT_SUPPORTED;
}
#define DRIVER_BUILT false
#endif

/* Also cleans up after a start that failed in the middle. */
static void ETHERNET_STOP(void) {
    if (DRIVER != NULL) {
        esp_eth_stop(DRIVER);
    }
    esp_event_handler_unregister(ETH_EVENT, ESP_EVENT_ANY_ID, ON_ETHERNET);
    esp_event_handler_unregister(IP_EVENT, IP_EVENT_ETH_GOT_IP, ON_ETHERNET);
    esp_event_handler_unregister(IP_EVENT, IP_EVENT_ETH_LOST_IP, ON_ETHERNET);
    if (GLUE != NULL) {
        esp_eth_del_netif_glue(GLUE);
        GLUE = NULL;
    }
    if (DRIVER != NULL) {
        esp_eth_driver_uninstall(DRIVER);
        DRIVER = NULL;
    }
    if (NETIF != NULL) {
        esp_netif_destroy(NETIF);
        NETIF = NULL;
    }
    if (MAC != NULL) {
        MAC->del(MAC);
        MAC = NULL;
    }
    if (PHY != NULL) {
        PHY->del(PHY);
        PHY = NULL;
    }
    PINS_GIVE(PINS_ETHERNET);
    STATE.RUNNING = false;
    STATE.LINK_UP = false;
    STATE.CONNECTED = false;
    STATE.IP_ADDRESS[0] = '\0';
}

static esp_err_t NETIF_START(void) {
    esp_netif_inherent_config_t I = ESP_NETIF_INHERENT_DEFAULT_ETH();
    I.route_prio = ETH_ROUTE_PRIORITY;
    esp_netif_config_t C = {.base = &I, .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH};
    uint8_t ADDRESS_MAC[6];
    NETIF = esp_netif_new(&C);
    if (NETIF == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t r = esp_read_mac(ADDRESS_MAC, ESP_MAC_ETH);
    if (r == ESP_OK) {
        r = esp_eth_ioctl(DRIVER, ETH_CMD_S_MAC_ADDR, ADDRESS_MAC);
    }
    GLUE = esp_eth_new_netif_glue(DRIVER);
    if (r == ESP_OK) {
        r = GLUE != NULL ? esp_netif_attach(NETIF, GLUE) : ESP_ERR_NO_MEM;
    }
    if (r == ESP_OK && SET.HOST_NAME[0] != '\0') {
        r = esp_netif_set_hostname(NETIF, SET.HOST_NAME);
    }
    if (r == ESP_OK && SET.IP_MODE == IP_FIXED) {
        NET_ADDRESS_t A = ADDRESS();
        r = NET_FIXED_ADDRESS_SET(NETIF, &A);
    }
    return r;
}

static esp_err_t ETHERNET_START(void) {
    esp_err_t r = CHIP_NEW();
    if (r != ESP_OK) {
        return r;
    }
    esp_eth_config_t C = ETH_DEFAULT_CONFIG(MAC, PHY);
    r = esp_eth_driver_install(&C, &DRIVER); // reads the version of the chip
    if (r != ESP_OK) {
        DRIVER = NULL;
        STATUS_SET("CONTROLLER DOES NOT ANSWER");
        return r;
    }
    STATE.RUNNING = true;
    STATUS_SET("NO CABLE");
    r = NETIF_START();
    if (r == ESP_OK) {
        r = esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, ON_ETHERNET, NULL);
    }
    if (r == ESP_OK) {
        r = esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, ON_ETHERNET, NULL);
    }
    if (r == ESP_OK) {
        r = esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_LOST_IP, ON_ETHERNET, NULL);
    }
    if (r == ESP_OK) {
        r = esp_eth_start(DRIVER);
    }
    if (r != ESP_OK) {
        STATUS_SET("NOT STARTED");
    }
    return r;
}

void ETHERNET_SETTINGS_USE(void) {
    ETHERNET_STOP();
    SETTINGS_GET(SET_ETHERNET, &SET);
    STATUS_SET("OFF");
    if (!SET.ENABLED) {
        return;
    }
    if (!DRIVER_BUILT) {
        STATUS_SET("NOT FITTED ON THIS BOARD");
        return;
    }
    esp_err_t r = ETHERNET_START();
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "not started: %s", esp_err_to_name(r));
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Ethernet: %s", STATE.STATUS);
        ETHERNET_STOP();
    }
}

void ETHERNET_STATE_GET(ETHERNET_STATE_t *OUT) {
    *OUT = STATE;
    OUT->FITTED = DRIVER_BUILT;
}
