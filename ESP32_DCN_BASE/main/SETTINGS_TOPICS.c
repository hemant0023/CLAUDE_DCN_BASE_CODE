/*
 * SETTINGS_TOPICS.c
 *
 * One table for each topic, see SETTINGS_TABLE.h. The lists of choices are saved by place:
 * add new choices only at the end. docs/SETTINGS.md describes the same fields.
 */
#include "SETTINGS_TOPICS.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <esp_mac.h>
#include "BOARD_CONFIG.h"
#include "COMM_LORA.h"
#include "DEVICE_IDENTITY.h"
#include "FCC_NETWORK.h"
#include "FCC_SYSTEM.h"
#include "GPIO_CONFIGURATION.h"
#include "PUMP_CONTROL.h"
#include "SETTINGS_TABLE.h"

/* CHANGE 2026-12-29: the key of LoRa is in the code, so it needs a file that is not part of the project.
 * REASON: Czarai wants no LoRa key on the page, and no key may be in the project files. LORA_KEY.h has one line:
 * #define LORA_KEY_TEXT "32 characters, 0 to 9 and A to F". Without the file LoRa cannot be switched on. */
#if __has_include("LORA_KEY.h")
#include "LORA_KEY.h"
#else
#define LORA_KEY_TEXT NULL
#endif

#define COUNT_OF(X) (sizeof(X) / sizeof((X)[0]))
#define MEMBER(S, F) (((S *)0)->F)
#define WHERE(S, F) .NAME = #F, .OFFSET = offsetof(S, F), .REPEAT = 1

#define WHERE_LIST(S, F, COUNT) .NAME = #F, .OFFSET = offsetof(S, F), .REPEAT = COUNT, .SIZE = sizeof(MEMBER(S, F)[0])

/* One line in a table. More can follow, for example .SECRET = true or .RESTART = true. */
#define BOOL(S, F, DEF, ...) {WHERE(S, F), .SIZE = sizeof(bool), .TYPE = FIELD_BOOL, .DEFAULT = DEF, __VA_ARGS__}
#define NUMBER(S, F, FROM, TO, DEF, ...) \
    {WHERE(S, F), .SIZE = sizeof(MEMBER(S, F)), .MIN = FROM, .MAX = TO, .DEFAULT = DEF, \
     .TYPE = _Generic(MEMBER(S, F), uint8_t: FIELD_U8, int8_t: FIELD_I8, uint16_t: FIELD_U16, uint32_t: FIELD_U32), \
     __VA_ARGS__}
#define CHOICE(S, F, LIST, DEF, ...) \
    {WHERE(S, F), .SIZE = 1, .TYPE = FIELD_CHOICE, .CHOICES = LIST, .CHOICE_COUNT = COUNT_OF(LIST), .DEFAULT = DEF, __VA_ARGS__}
#define TEXT(S, F, SHORTEST, ALLOWED, DEF, ...) \
    {WHERE(S, F), .SIZE = sizeof(MEMBER(S, F)), .TYPE = FIELD_TEXT, .MIN = SHORTEST, .RULE = ALLOWED, .DEFAULT_TEXT = DEF, \
     __VA_ARGS__}
#define TEXT_LIST(S, F, ALLOWED) \
    {.NAME = #F, .OFFSET = offsetof(S, F), .REPEAT = COUNT_OF(MEMBER(S, F)), .SIZE = sizeof(MEMBER(S, F)[0]), \
     .TYPE = FIELD_TEXT, .RULE = ALLOWED}

#define NO(...) \
    do { \
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), __VA_ARGS__); \
        return false; \
    } while (0)

static const char *const IP_MODES[] = {"DHCP", "STATIC"};

static void MAC_TEXT(char *OUT, size_t SIZE, const char *FORMAT) {
    uint8_t M[6] = {0};
    esp_read_mac(M, ESP_MAC_WIFI_STA);
    snprintf(OUT, SIZE, FORMAT, M[0], M[1], M[2], M[3], M[4], M[5]);
}

/* ==================== device ==================== */
static const FIELD_t DEVICE_FIELDS[] = {
    TEXT(DEVICE_SET_t, OPERATION, 1, RULE_CODE, "MODBUS", .RESTART = true),
    TEXT(DEVICE_SET_t, DEVICE_NAME, 2, RULE_NAME, NULL),
    TEXT(DEVICE_SET_t, SERIAL_NUMBER, 12, RULE_CODE, NULL, .RESTART = true, .KEEP = true),
    TEXT(DEVICE_SET_t, ZONE_NAME, 0, RULE_NAME, NULL),
    TEXT(DEVICE_SET_t, AREA_NAME, 0, RULE_NAME, NULL),
    TEXT(DEVICE_SET_t, GROUP_NAME, 0, RULE_NAME, NULL),
};
/* TODO: CONFIRM. The list says "DCN- and the serial number". The serial number is empty at first, so the MAC address. */
static void DEVICE_DEFAULTS(void *P) {
    DEVICE_SET_t *S = P;
    MAC_TEXT(S->DEVICE_NAME, sizeof(S->DEVICE_NAME), "DCN-%02X%02X%02X%02X%02X%02X");
}
static bool DEVICE_CHECK(const void *P, JSON_WHY_t *WHY) {
    const DEVICE_SET_t *S = P;
    DEVICE_SET_t OLD;
    if (S->DEVICE_NAME[0] == '\0') {
        NO("DEVICE_NAME IS EMPTY");
    }
    SETTINGS_GET(SET_DEVICE, &OLD);
    if (OLD.SERIAL_NUMBER[0] != '\0' && strcmp(OLD.SERIAL_NUMBER, S->SERIAL_NUMBER) != 0) {
        NO("SERIAL_NUMBER MUST NOT BE CHANGED, IT IS SET ONCE");
    }
    return true;
}

/* ==================== logging ==================== */
static const char *const SD_FULL_ACTIONS[] = {"OVERWRITE_OLDEST", "STOP_AND_WARN"};
/* TODO: CONFIRM the units of DEVICE_DATA_SCAN_RATE and SERVER_SYNC_TIME, and the smallest DEVICE_STORAGE_COUNT. */
static const FIELD_t LOGGING_FIELDS[] = {
    NUMBER(LOGGING_SET_t, DEVICE_DATA_SCAN_RATE, 300, 65535, 800, .UNIT = "ms", .FIXED = true),
    NUMBER(LOGGING_SET_t, DEVICE_STORAGE_RATE, 15, 65535, 30, .UNIT = "s"),
    NUMBER(LOGGING_SET_t, DEVICE_STORAGE_COUNT, 1, 65535, 5000, .FIXED = true),
    NUMBER(LOGGING_SET_t, SERVER_SYNC_TIME, 0, 65535, 0),
    TEXT(LOGGING_SET_t, SAMPLE_LIFE_TIME, 0, RULE_NAME, NULL, .FIXED = true),
    CHOICE(LOGGING_SET_t, SD_FULL_ACTION, SD_FULL_ACTIONS, SD_FULL_OVERWRITE_OLDEST),
};

/* ==================== communication with the slaves ==================== */
static const FIELD_t SLAVE_COMM_FIELDS[] = {
    BOOL(SLAVE_COMM_SET_t, COMM_ERROR_BLOCK, false),
    NUMBER(SLAVE_COMM_SET_t, MAX_ERROR_COUNT, 1, 65535, 15),
    NUMBER(SLAVE_COMM_SET_t, TEST_AGAIN_S, 0, 65535, 60, .UNIT = "s"),
};

/* ==================== clock ==================== */
/* Both lists have the same order. Saved is the name. */
static const char *const TIME_ZONES[] = {
    "India (UTC+5:30)",
    "UTC",
    "Hawaii (UTC-10)",
    "Alaska (UTC-9)",
    "US Pacific (UTC-8)",
    "US Mountain (UTC-7)",
    "US Central (UTC-6)",
    "US Eastern (UTC-5)",
    "Atlantic Canada (UTC-4)",
    "Brazil, Argentina (UTC-3)",
    "UK, Ireland (UTC+0)",
    "West Africa (UTC+1)",
    "Central Europe (UTC+1)",
    "Eastern Europe (UTC+2)",
    "South Africa (UTC+2)",
    "East Africa (UTC+3)",
    "Saudi Arabia, Turkey, Moscow (UTC+3)",
    "Iran (UTC+3:30)",
    "UAE, Oman (UTC+4)",
    "Afghanistan (UTC+4:30)",
    "Pakistan (UTC+5)",
    "Sri Lanka (UTC+5:30)",
    "Nepal (UTC+5:45)",
    "Bangladesh, Bhutan (UTC+6)",
    "Myanmar (UTC+6:30)",
    "Thailand, Vietnam, Jakarta (UTC+7)",
    "China, Singapore, Malaysia (UTC+8)",
    "Japan, Korea (UTC+9)",
    "Central Australia (UTC+9:30)",
    "Brisbane (UTC+10)",
    "Sydney, Melbourne (UTC+10)",
    "New Zealand (UTC+12)",
};
static const char *const TIME_ZONE_TEXTS[] = {
    "IST-5:30",
    "UTC0",
    "HST10",
    "AKST9AKDT,M3.2.0,M11.1.0",
    "PST8PDT,M3.2.0,M11.1.0",
    "MST7MDT,M3.2.0,M11.1.0",
    "CST6CDT,M3.2.0,M11.1.0",
    "EST5EDT,M3.2.0,M11.1.0",
    "AST4ADT,M3.2.0,M11.1.0",
    "<-03>3",
    "GMT0BST,M3.5.0/1,M10.5.0",
    "WAT-1",
    "CET-1CEST,M3.5.0,M10.5.0/3",
    "EET-2EEST,M3.5.0/3,M10.5.0/4",
    "SAST-2",
    "EAT-3",
    "<+03>-3",
    "<+0330>-3:30",
    "<+04>-4",
    "<+0430>-4:30",
    "PKT-5",
    "<+0530>-5:30",
    "<+0545>-5:45",
    "<+06>-6",
    "<+0630>-6:30",
    "<+07>-7",
    "<+08>-8",
    "<+09>-9",
    "ACST-9:30ACDT,M10.1.0,M4.1.0/3",
    "AEST-10",
    "AEST-10AEDT,M10.1.0,M4.1.0/3",
    "NZST-12NZDT,M9.5.0,M4.1.0/3",
};
_Static_assert(COUNT_OF(TIME_ZONES) == COUNT_OF(TIME_ZONE_TEXTS), "time zones");

const char *TIME_ZONE_TEXT(const char *NAME) {
    for (size_t i = 0; i < COUNT_OF(TIME_ZONES); i++) {
        if (strcmp(TIME_ZONES[i], NAME) == 0) {
            return TIME_ZONE_TEXTS[i];
        }
    }
    return TIME_ZONE_TEXTS[0];
}

/* TODO: CONFIRM the NTP server. */
static const FIELD_t CLOCK_FIELDS[] = {
    TEXT(CLOCK_SET_t, TIME_ZONE, 0, RULE_ANY, "India (UTC+5:30)", .CHOICES = TIME_ZONES, .CHOICE_COUNT = COUNT_OF(TIME_ZONES)),
    BOOL(CLOCK_SET_t, NTP_ENABLED, true),
    TEXT(CLOCK_SET_t, NTP_SERVER, 0, RULE_HOST, "pool.ntp.org"),
};
static bool CLOCK_CHECK(const void *P, JSON_WHY_t *WHY) {
    const CLOCK_SET_t *S = P;
    if (S->NTP_ENABLED && S->NTP_SERVER[0] == '\0') {
        NO("NTP_SERVER IS EMPTY");
    }
    return true;
}

/* ==================== WiFi and Ethernet ==================== */
static const char *const WIFI_MODES[] = {"STATION", "HOTSPOT", "BOTH"};
/* The weakest security that the network may have. A better one is always taken. */
static const char *const WIFI_SECURITIES[] = {"OPEN", "WPA", "WPA2", "WPA_WPA2", "WPA3", "WPA2_WPA3"};
static const FIELD_t WIFI_FIELDS[] = {
    CHOICE(WIFI_SET_t, WIFI_MODE, WIFI_MODES, WIFI_USE_BOTH),
    TEXT(WIFI_SET_t, SSID, 1, RULE_ANY, NULL),
    TEXT(WIFI_SET_t, PASSWORD, 8, RULE_ANY, NULL, .SECRET = true),
    CHOICE(WIFI_SET_t, WIFI_SECURITY, WIFI_SECURITIES, SECURITY_WPA3),
    CHOICE(WIFI_SET_t, STATIC_DYNAMIC_IP, IP_MODES, IP_AUTOMATIC),
    TEXT(WIFI_SET_t, STATIC_IP, 0, RULE_IP, "192.168.0.50"),
    TEXT(WIFI_SET_t, GATEWAY_IP, 0, RULE_IP, "192.168.0.1"),
    TEXT(WIFI_SET_t, SUBNET_MASK, 0, RULE_IP, "255.255.255.0"),
    TEXT(WIFI_SET_t, DNS_1, 0, RULE_IP, "0.0.0.0"), // the gateway
    TEXT(WIFI_SET_t, DNS_2, 0, RULE_IP, "8.8.8.8"),
    NUMBER(WIFI_SET_t, MAX_CONN_RETRY, 0, 255, 5),
    BOOL(WIFI_SET_t, STA_AUTO_SWITCHING, false),
    NUMBER(WIFI_SET_t, STA_AUTO_SWITCHING_SCAN_RATE, 800, 32767, 8000, .UNIT = "ms"),
    TEXT(WIFI_SET_t, AP_SSID, 1, RULE_ANY, NULL),
    TEXT(WIFI_SET_t, AP_PASSWORD, 8, RULE_ANY, NULL, .SECRET = true),
    NUMBER(WIFI_SET_t, CHANNEL_AP, 1, 13, 1),
    NUMBER(WIFI_SET_t, MAX_STA_CONN_AP, 1, 10, 10),
};
static void WIFI_DEFAULTS(void *P) {
    WIFI_SET_t *S = P;
    MAC_TEXT(S->AP_SSID, sizeof(S->AP_SSID), "DCN-%02X%02X%02X%02X%02X%02X");
    strlcpy(S->AP_PASSWORD, DEVICE_HOTSPOT_PASSWORD(), sizeof(S->AP_PASSWORD));
}
static bool FIXED_IP_CHECK(const char *IP, const char *MASK, const char *GATEWAY, JSON_WHY_t *WHY) {
    unsigned A = 0, B = 0, C = 0, D = 0;
    if (IP[0] == '\0') {
        NO("STATIC_IP IS MISSING");
    }
    if (GATEWAY[0] == '\0') {
        NO("GATEWAY_IP IS MISSING");
    }
    sscanf(MASK, "%u.%u.%u.%u", &A, &B, &C, &D);
    uint32_t REST = ~(A << 24 | B << 16 | C << 8 | D);
    if (REST == UINT32_MAX || (REST & (REST + 1)) != 0) {
        NO("SUBNET_MASK MUST BE A MASK LIKE 255.255.255.0");
    }
    return true;
}
static bool WIFI_CHECK(const void *P, JSON_WHY_t *WHY) {
    const WIFI_SET_t *S = P;
    if (S->WIFI_MODE != WIFI_USE_STATION && S->AP_SSID[0] == '\0') {
        NO("AP_SSID IS EMPTY");
    }
    if (S->WIFI_MODE != WIFI_USE_STATION && S->AP_PASSWORD[0] == '\0') {
        NO("AP_PASSWORD IS EMPTY");
    }
    if (S->WIFI_MODE == WIFI_USE_STATION && S->SSID[0] == '\0') {
        NO("SSID IS MISSING");
    }
    return S->STATIC_DYNAMIC_IP != IP_FIXED || FIXED_IP_CHECK(S->STATIC_IP, S->SUBNET_MASK, S->GATEWAY_IP, WHY);
}

static const FIELD_t ETHERNET_FIELDS[] = {
    BOOL(ETHERNET_SET_t, ENABLED, false),
    CHOICE(ETHERNET_SET_t, IP_MODE, IP_MODES, IP_AUTOMATIC),
    TEXT(ETHERNET_SET_t, STATIC_IP, 0, RULE_IP, NULL),
    TEXT(ETHERNET_SET_t, SUBNET_MASK, 0, RULE_IP, "255.255.255.0"),
    TEXT(ETHERNET_SET_t, GATEWAY_IP, 0, RULE_IP, NULL),
    TEXT(ETHERNET_SET_t, DNS_1, 0, RULE_IP, "8.8.8.8"),
    TEXT(ETHERNET_SET_t, DNS_2, 0, RULE_IP, "1.1.1.1"),
    TEXT(ETHERNET_SET_t, HOST_NAME, 0, RULE_CODE, NULL),
};
static bool ETHERNET_CHECK(const void *P, JSON_WHY_t *WHY) {
    const ETHERNET_SET_t *S = P;
    return S->IP_MODE != IP_FIXED || FIXED_IP_CHECK(S->STATIC_IP, S->SUBNET_MASK, S->GATEWAY_IP, WHY);
}

/* ==================== communication, GSM, LoRa ==================== */
static const char *const COMM_TYPES[] = {"AUTO", "WIFI", "GSM", "LORA", "ETHERNET"};
static const char *const UART2_USES[] = {"NONE", "GSM", "LORA"};
static const FIELD_t COMMUNICATION_FIELDS[] = {
    CHOICE(COMMUNICATION_SET_t, TYPE, COMM_TYPES, COMM_AUTO),
    BOOL(COMMUNICATION_SET_t, ETHERNET_IN_AUTO, true),
    NUMBER(COMMUNICATION_SET_t, FALLBACK_AFTER_S, 10, 3600, 60, .UNIT = "s"),
    BOOL(COMMUNICATION_SET_t, STORE_AND_SEND, false),
    CHOICE(COMMUNICATION_SET_t, UART2_USE, UART2_USES, UART2_NONE),
};
/* The three topics use one port, so each of them is checked with the other two. */
static bool MODULES_CHECK(const COMMUNICATION_SET_t *C, const GSM_SET_t *G, const LORA_SET_t *L, JSON_WHY_t *WHY) {
    const int8_t GSM_PINS[] = {G->GSM_TX_PIN, G->GSM_RX_PIN, G->GSM_POWER_PIN, G->GSM_RESET_PIN};
    static const int8_t LORA_PINS[] = {LORA_CS_PIN, LORA_BUSY_PIN, LORA_DIO1_PIN, LORA_RESET_PIN};
    bool LORA_UART = L->LORA_ENABLED && L->LORA_CONNECTION == LORA_ON_UART;
    if (G->GSM_ENABLED && LORA_UART) {
        NO("GSM AND LORA CANNOT BOTH USE UART2, SWITCH ONE OFF OR CONNECT LORA OVER SPI");
    }
    if (G->GSM_ENABLED && C->UART2_USE != UART2_GSM) {
        NO("UART2_USE MUST BE GSM WHILE THE GSM MODULE IS ON");
    }
    if (LORA_UART && C->UART2_USE != UART2_LORA) {
        NO("UART2_USE MUST BE LORA WHILE A LORA MODULE ON UART IS ON");
    }
    if (C->TYPE == COMM_GSM && !G->GSM_ENABLED) {
        NO("TYPE MUST NOT BE GSM WHILE THE GSM MODULE IS OFF");
    }
    if (C->TYPE == COMM_LORA && !L->LORA_ENABLED) {
        NO("TYPE MUST NOT BE LORA WHILE LORA IS OFF");
    }
    if (!G->GSM_ENABLED || !L->LORA_ENABLED) {
        return true;
    }
    for (size_t i = 0; i < COUNT_OF(GSM_PINS); i++) {
        for (size_t k = 0; k < COUNT_OF(LORA_PINS); k++) {
            if (GSM_PINS[i] >= 0 && GSM_PINS[i] == LORA_PINS[k]) {
                NO("GSM AND LORA ON SPI USE THE SAME PINS, CHOOSE OTHER PINS FOR GSM");
            }
        }
    }
    return true;
}
static bool COMMUNICATION_CHECK(const void *P, JSON_WHY_t *WHY) {
    GSM_SET_t G;
    LORA_SET_t L;
    SETTINGS_GET(SET_GSM, &G);
    SETTINGS_GET(SET_LORA, &L);
    return MODULES_CHECK(P, &G, &L, WHY);
}

/* TODO: CONFIRM the pins, see BOARD_CONFIG.h. -1: not connected. */
static const FIELD_t GSM_FIELDS[] = {
    BOOL(GSM_SET_t, GSM_ENABLED, false),
    TEXT(GSM_SET_t, GSM_APN, 0, RULE_HOST, NULL),
    TEXT(GSM_SET_t, GSM_USER, 0, RULE_NO_QUOTES, NULL),
    TEXT(GSM_SET_t, GSM_SECRET, 0, RULE_NO_QUOTES, NULL, .SECRET = true),
    TEXT(GSM_SET_t, GSM_PIN, 4, RULE_DIGITS, NULL, .SECRET = true),
    NUMBER(GSM_SET_t, GSM_BAUD_RATE, 9600, 921600, 115200, .UNIT = "baud", .FIXED = true),
    NUMBER(GSM_SET_t, GSM_TX_PIN, -1, BOARD_PIN_COUNT - 1, GSM_TXD_PIN, .FIXED = true),
    NUMBER(GSM_SET_t, GSM_RX_PIN, -1, BOARD_PIN_COUNT - 1, GSM_RXD_PIN, .FIXED = true),
    NUMBER(GSM_SET_t, GSM_POWER_PIN, -1, BOARD_PIN_COUNT - 1, GSM_POWER_KEY_PIN, .FIXED = true),
    NUMBER(GSM_SET_t, GSM_RESET_PIN, -1, BOARD_PIN_COUNT - 1, GSM_RESET_N_PIN, .FIXED = true),
};
static bool GSM_CHECK(const void *P, JSON_WHY_t *WHY) {
    static const char *const NAMES[] = {"GSM_TX_PIN", "GSM_RX_PIN", "GSM_POWER_PIN", "GSM_RESET_PIN"};
    const GSM_SET_t *S = P;
    const int8_t PINS[] = {S->GSM_TX_PIN, S->GSM_RX_PIN, S->GSM_POWER_PIN, S->GSM_RESET_PIN};
    COMMUNICATION_SET_t C;
    LORA_SET_t L;
    for (size_t i = 0; i < COUNT_OF(PINS); i++) {
        if (PINS[i] >= 0 && !PIN_SELECTABLE(PINS[i], i != 1)) {
            NO("%s MUST NOT BE %d, THAT PIN IS USED OR DOES NOT EXIST", NAMES[i], PINS[i]);
        }
        for (size_t k = 0; k < i; k++) {
            if (PINS[i] >= 0 && PINS[i] == PINS[k]) {
                NO("%s MUST NOT BE THE SAME AS %s", NAMES[i], NAMES[k]);
            }
        }
    }
    if (S->GSM_ENABLED && (S->GSM_TX_PIN < 0 || S->GSM_RX_PIN < 0)) {
        NO("%s IS MISSING", S->GSM_TX_PIN < 0 ? NAMES[0] : NAMES[1]);
    }
    SETTINGS_GET(SET_COMMUNICATION, &C);
    SETTINGS_GET(SET_LORA, &L);
    return MODULES_CHECK(&C, S, &L, WHY);
}

static const char *const LORA_CONNECTIONS[] = {"SPI", "UART"};
static const char *const LORA_RANGE_LIST[] = {"NEAR", "MEDIUM", "FAR", "CUSTOM"};
/* TODO: CONFIRM the LoRa module and its connection. */
static const FIELD_t LORA_FIELDS[] = {
    BOOL(LORA_SET_t, LORA_ENABLED, false),
    CHOICE(LORA_SET_t, LORA_CONNECTION, LORA_CONNECTIONS, LORA_ON_SPI, .FIXED = true),
    CHOICE(LORA_SET_t, LORA_RANGE, LORA_RANGE_LIST, LORA_MEDIUM),
    NUMBER(LORA_SET_t, LORA_FREQUENCY_KHZ, 410000, 928000, 865403, .UNIT = "kHz"),
    NUMBER(LORA_SET_t, LORA_SPREADING_FACTOR, 7, 12, 9),
    NUMBER(LORA_SET_t, LORA_BANDWIDTH_KHZ, 125, 500, 125, .UNIT = "kHz"),
    NUMBER(LORA_SET_t, LORA_CODING_RATE, 5, 8, 5, .UNIT = "4/x"),
    NUMBER(LORA_SET_t, LORA_POWER_DBM, 2, 22, 14, .UNIT = "dBm"),
    NUMBER(LORA_SET_t, LORA_NETWORK_ID, 1, 65534, 1),
    NUMBER(LORA_SET_t, LORA_DEVICE_ID, 1, 65534, 1),
    NUMBER(LORA_SET_t, LORA_GATEWAY_ID, 1, 65534, 1000),
    NUMBER(LORA_SET_t, LORA_SEND_INTERVAL_S, 30, 43200, 300, .UNIT = "s"),
    NUMBER(LORA_SET_t, LORA_BAUD_RATE, 1200, 115200, 9600, .UNIT = "baud", .FIXED = true),
    TEXT(LORA_SET_t, LORA_KEY, 32, RULE_HEX, LORA_KEY_TEXT, .SECRET = true, .FIXED = true),
};
static bool LORA_CHECK(const void *P, JSON_WHY_t *WHY) {
    const LORA_SET_t *S = P;
    COMMUNICATION_SET_t C;
    GSM_SET_t G;
    if (S->LORA_BANDWIDTH_KHZ != 125 && S->LORA_BANDWIDTH_KHZ != 250 && S->LORA_BANDWIDTH_KHZ != 500) {
        NO("LORA_BANDWIDTH_KHZ MUST BE 125 OR 250 OR 500");
    }
    if (S->LORA_DEVICE_ID == S->LORA_GATEWAY_ID) {
        NO("LORA_DEVICE_ID MUST NOT BE THE SAME AS LORA_GATEWAY_ID");
    }
    if (S->LORA_ENABLED && S->LORA_KEY[0] == '\0') {
        NO("LORA_ENABLED MUST BE OFF, THIS PROGRAM WAS BUILT WITHOUT A LORA KEY");
    }
    SETTINGS_GET(SET_COMMUNICATION, &C);
    SETTINGS_GET(SET_GSM, &G);
    return MODULES_CHECK(&C, &G, S, WHY);
}

/* ==================== serial ports ==================== */
static const char *const PROTOCOLS[] = {"NONE", "MODBUS_RTU", "ESC_POS", "PLAIN_TEXT", "CUSTOM", "MODBUS_ASCII"};
static const char *const PARITIES[] = {"NONE", "EVEN", "ODD"};
#define PORT_COMMON \
    CHOICE(PORT_SET_t, PROTOCOL, PROTOCOLS, PROTOCOL_NONE), \
        NUMBER(PORT_SET_t, BAUD_RATE, 1200, 921600, 9600, .UNIT = "baud"), \
        NUMBER(PORT_SET_t, DATA_BITS, 7, 8, 8), \
        CHOICE(PORT_SET_t, PARITY, PARITIES, 0), \
        NUMBER(PORT_SET_t, STOP_BITS, 1, 2, 1), \
        NUMBER(PORT_SET_t, RESPONSE_TIMEOUT_MS, 50, 60000, 1000, .UNIT = "ms"), \
        NUMBER(PORT_SET_t, POLLING_INTERVAL_MS, 50, 3600000, 1000, .UNIT = "ms"), \
        NUMBER(PORT_SET_t, MAX_RETRY, 0, 10, 3)
static const FIELD_t RS232_FIELDS[] = {
    BOOL(PORT_SET_t, ENABLED, false),
    PORT_COMMON,
    BOOL(PORT_SET_t, FLOW_CONTROL, false),
};
static const FIELD_t RS485_PORT_FIELDS[] = {
    BOOL(PORT_SET_t, ENABLED, false),
    PORT_COMMON,
};

/* ==================== display ==================== */
/* CHANGE 2026-12-29: the display is set here, no longer on a web page.
 * REASON: Czarai: it is defined in the code. For the LCD set DISPLAY_TYPE to FCC_DISPLAY_LCD_20X4, address 0x20 to 0x27 or
 * 0x38 to 0x3F. For the OLED FCC_DISPLAY_OLED and 0x3C or 0x3D. The address must not be that of a TCA9555.
 * TODO: CONFIRM which display is fitted. */
static const char *const DISPLAY_TYPES[] = {"NONE", "LCD_20X4", "OLED"};
static const char *const DISPLAY_VALUES[] = {
    "EMPTY",   "DEVICE_NAME", "SERIAL_NUMBER", "DATE_TIME",    "IP_ADDRESS",   "CONNECTION",   "UPTIME",
    "SD_CARD", "FREE_MEMORY", "WATER_LEVEL",   "WATER_FLOATS", "WATER_MOTORS", "WATER_STATUS",
};
static const FIELD_t DISPLAY_FIELDS[] = {
    CHOICE(DISPLAY_SET_t, DISPLAY_TYPE, DISPLAY_TYPES, FCC_DISPLAY_NONE, .RESTART = true),
    NUMBER(DISPLAY_SET_t, DISPLAY_I2C_ADDRESS, 0x21, 0x3F, 0x27, .RESTART = true),
    {.NAME = "DISPLAY_PAGES",
     .OFFSET = offsetof(DISPLAY_SET_t, DISPLAY_PAGES),
     .REPEAT = DISPLAY_PAGES_MAX * DISPLAY_LINES,
     .SIZE = 1,
     .TYPE = FIELD_CHOICE,
     .CHOICES = DISPLAY_VALUES,
     .CHOICE_COUNT = COUNT_OF(DISPLAY_VALUES)},
    NUMBER(DISPLAY_SET_t, PAGE_TIME_S, 1, 60, 5, .UNIT = "s"),
    NUMBER(DISPLAY_SET_t, OLED_BRIGHTNESS, 0, 100, 100, .UNIT = "%"),
};
static void DISPLAY_DEFAULTS(void *P) {
    static const uint8_t DEVICE_PAGE[DISPLAY_LINES] = {1, 3, 4, 5}; // places in DISPLAY_VALUES, up to 4 pages
    DISPLAY_SET_t *S = P;
    memcpy(S->DISPLAY_PAGES, DEVICE_PAGE, sizeof(DEVICE_PAGE));
}
/* ==================== MQTT and HTTP ==================== */
static const char *const TRANSPORTS[] = {"TCP", "TLS", "WS", "WSS"};
static const FIELD_t MQTT_FIELDS[] = {
    BOOL(MQTT_SET_t, ENABLED, false),
    TEXT(MQTT_SET_t, HOST, 0, RULE_HOST, NULL),
    CHOICE(MQTT_SET_t, TRANSPORT, TRANSPORTS, MQTT_TLS),
    NUMBER(MQTT_SET_t, PORT, 1, 65535, 8883),
    TEXT(MQTT_SET_t, CLIENT_ID, 0, RULE_HOST, NULL),
    TEXT(MQTT_SET_t, USER_NAME, 0, RULE_NO_QUOTES, NULL),
    TEXT(MQTT_SET_t, SECRET, 0, RULE_NO_QUOTES, NULL, .SECRET = true),
    TEXT(MQTT_SET_t, BASE_TOPIC, 0, RULE_NO_QUOTES, NULL),
    NUMBER(MQTT_SET_t, QOS, 0, 1, 1),
    NUMBER(MQTT_SET_t, KEEP_ALIVE_S, 10, 3600, 60, .UNIT = "s"),
    NUMBER(MQTT_SET_t, PUBLISH_INTERVAL_S, 1, 3600, 5, .UNIT = "s"),
    BOOL(MQTT_SET_t, CLEAN_SESSION, true),
    BOOL(MQTT_SET_t, RETAIN, false),
    BOOL(MQTT_SET_t, VERIFY_SERVER, false),
    BOOL(MQTT_SET_t, ONLINE_STATE, true),
    NUMBER(MQTT_SET_t, TIMEOUT_MS, 1000, 60000, 10000, .UNIT = "ms"),
    NUMBER(MQTT_SET_t, BUFFER_BYTES, 1024, 16384, 2048, .UNIT = "bytes"),
    TEXT(MQTT_SET_t, WS_PATH, 1, RULE_NO_QUOTES, "/mqtt"),
};
/* TODO: CONFIRM the base topic. The list says "dcn/ and the serial number, to confirm". */
static void MQTT_DEFAULTS(void *P) {
    MQTT_SET_t *S = P;
    MAC_TEXT(S->CLIENT_ID, sizeof(S->CLIENT_ID), "DCN_%02X%02X%02X%02X%02X%02X");
    MAC_TEXT(S->BASE_TOPIC, sizeof(S->BASE_TOPIC), "dcn/%02x%02x%02x%02x%02x%02x");
}
static bool MQTT_CHECK(const void *P, JSON_WHY_t *WHY) {
    const MQTT_SET_t *S = P;
    size_t N = strlen(S->BASE_TOPIC);
    if (N == 0) {
        NO("BASE_TOPIC IS EMPTY");
    }
    if (S->CLIENT_ID[0] == '\0') {
        NO("CLIENT_ID IS EMPTY");
    }
    if (strpbrk(S->BASE_TOPIC, "#+ ") != NULL || S->BASE_TOPIC[N - 1] == '/') {
        NO("BASE_TOPIC MAY ONLY HAVE CHARACTERS OTHER THAN # + AND SPACE, AND NO / AT THE END");
    }
    if (S->ENABLED && S->HOST[0] == '\0') {
        NO("HOST IS MISSING");
    }
    if (S->WS_PATH[0] != '/' || strchr(S->WS_PATH, ' ') != NULL) {
        NO("WS_PATH MUST BEGIN WITH / AND HAVE NO SPACE");
    }
    return true;
}

static const char *const METHODS[] = {"POST", "PUT"};
static const char *const AUTHS[] = {"NONE", "BASIC", "BEARER"};
static const FIELD_t HTTP_FIELDS[] = {
    TEXT(HTTP_SET_t, SERVER_URL, 0, RULE_NO_QUOTES, NULL),
    CHOICE(HTTP_SET_t, METHOD, METHODS, 0),
    CHOICE(HTTP_SET_t, AUTH_TYPE, AUTHS, 0),
    TEXT(HTTP_SET_t, USER_NAME, 0, RULE_ANY, NULL),
    TEXT(HTTP_SET_t, SECRET, 0, RULE_ANY, NULL, .SECRET = true),
    NUMBER(HTTP_SET_t, TIMEOUT_MS, 1000, 60000, 10000, .UNIT = "ms"),
    NUMBER(HTTP_SET_t, SYNC_INTERVAL_S, 5, 86400, 60, .UNIT = "s"),
    NUMBER(HTTP_SET_t, MAX_RETRY, 0, 10, 3),
    BOOL(HTTP_SET_t, VERIFY_SERVER, true),
    BOOL(HTTP_SET_t, KEEP_ALIVE, false),
    NUMBER(HTTP_SET_t, HEADER_BYTES, 512, 4096, 1024, .UNIT = "bytes"),
};
static bool HTTP_CHECK(const void *P, JSON_WHY_t *WHY) {
    const HTTP_SET_t *S = P;
    const char *U = S->SERVER_URL;
    if (U[0] != '\0' && ((strncmp(U, "http://", 7) != 0 && strncmp(U, "https://", 8) != 0) || strchr(U, ' ') != NULL)) {
        NO("SERVER_URL MUST BE AN ADDRESS LIKE https://server.com/api");
    }
    return true;
}

/* ==================== web server of this device ==================== */
static const FIELD_t WEB_FIELDS[] = {
    NUMBER(WEB_SET_t, HTTPS_PORT, 1, 65535, 443),
    BOOL(WEB_SET_t, HTTP_REDIRECT, false),
    NUMBER(WEB_SET_t, HTTP_PORT, 1, 65535, 80),
    NUMBER(WEB_SET_t, WAIT_S, 5, 60, 10, .UNIT = "s"),
    BOOL(WEB_SET_t, CLIENT_CHECK, false),
    BOOL(WEB_SET_t, KEEP_ALIVE, true),
    NUMBER(WEB_SET_t, KEEP_ALIVE_S, 5, 600, 30, .UNIT = "s"),
};
static bool WEB_CHECK_SET(const void *P, JSON_WHY_t *WHY) {
    const WEB_SET_t *S = P;
    if (S->HTTP_REDIRECT && S->HTTP_PORT == S->HTTPS_PORT) {
        NO("HTTP_PORT MUST NOT BE THE SAME AS HTTPS_PORT");
    }
    return true;
}

/* ==================== cloud server ==================== */
static const char *const CLOUD_PROTOCOLS[] = {"HTTPS", "MQTTS"};
static const FIELD_t CLOUD_FIELDS[] = {
    BOOL(CLOUD_SET_t, ENABLED, false),
    CHOICE(CLOUD_SET_t, PROTOCOL, CLOUD_PROTOCOLS, CLOUD_HTTPS),
    TEXT(CLOUD_SET_t, SERVER_URL, 0, RULE_NO_QUOTES, NULL),
    NUMBER(CLOUD_SET_t, PORT, 1, 65535, 443),
    TEXT(CLOUD_SET_t, CLIENT_ID, 0, RULE_HOST, NULL),
    TEXT(CLOUD_SET_t, CLOUD_DEVICE_ID, 0, RULE_HOST, NULL),
    TEXT(CLOUD_SET_t, USER_NAME, 0, RULE_NO_QUOTES, NULL),
    TEXT(CLOUD_SET_t, SECRET, 0, RULE_NO_QUOTES, NULL, .SECRET = true),
    TEXT(CLOUD_SET_t, BASE_TOPIC, 0, RULE_NO_QUOTES, "dcn"),
    NUMBER(CLOUD_SET_t, SYNC_INTERVAL_S, 5, 86400, 60, .UNIT = "s"),
    NUMBER(CLOUD_SET_t, TIMEOUT_MS, 1000, 60000, 10000, .UNIT = "ms"),
    NUMBER(CLOUD_SET_t, MAX_RETRY, 0, 10, 3),
    BOOL(CLOUD_SET_t, VERIFY_SERVER, true),
    NUMBER(CLOUD_SET_t, KEEP_ALIVE_S, 10, 3600, 60, .UNIT = "s"),
    TEXT(CLOUD_SET_t, REMOTE_USER, 0, RULE_NO_QUOTES, NULL),
};
static void CLOUD_DEFAULTS(void *P) {
    CLOUD_SET_t *S = P;
    MAC_TEXT(S->CLOUD_DEVICE_ID, sizeof(S->CLOUD_DEVICE_ID), "DCN_%02X%02X%02X%02X%02X%02X");
}
static bool CLOUD_CHECK(const void *P, JSON_WHY_t *WHY) {
    const CLOUD_SET_t *S = P;
    const char *SCHEME = S->PROTOCOL == CLOUD_MQTTS ? "mqtts://" : "https://";
    const char *AT = strstr(S->SERVER_URL, "://");
    const char *NAME = AT != NULL ? AT + 3 : S->SERVER_URL;
    size_t N = strlen(S->BASE_TOPIC);
    if (AT != NULL && strncmp(S->SERVER_URL, SCHEME, strlen(SCHEME)) != 0) {
        NO("SERVER_URL MUST BEGIN WITH %s OR WITH THE NAME OF THE SERVER", SCHEME);
    }
    if (strchr(NAME, ' ') != NULL || memchr(NAME, ':', strcspn(NAME, "/")) != NULL) {
        NO("SERVER_URL MUST BE A NAME WITHOUT SPACE AND PORT, THE PORT IS IN PORT");
    }
    if (S->PROTOCOL == CLOUD_MQTTS && strchr(NAME, '/') != NULL) {
        NO("SERVER_URL MUST BE ONLY THE NAME OF THE SERVER FOR MQTTS");
    }
    if (S->ENABLED && NAME[0] == '\0') {
        NO("SERVER_URL IS MISSING");
    }
    if (S->ENABLED && S->CLIENT_ID[0] == '\0') {
        NO("CLIENT_ID IS MISSING");
    }
    if (S->CLOUD_DEVICE_ID[0] == '\0') {
        NO("CLOUD_DEVICE_ID IS EMPTY");
    }
    if (N == 0 || strpbrk(S->BASE_TOPIC, "#+ ") != NULL || S->BASE_TOPIC[N - 1] == '/') {
        NO("BASE_TOPIC MAY ONLY HAVE CHARACTERS OTHER THAN # + AND SPACE, AND NO / AT THE END");
    }
    return true;
}

/* ==================== update ==================== */
static const FIELD_t UPDATE_FIELDS[] = {
    TEXT(UPDATE_SET_t, SERVER_URL, 0, RULE_NO_QUOTES, NULL),
    BOOL(UPDATE_SET_t, AUTO_SEARCH, true), // TODO: CONFIRM. Without SERVER_URL nothing is asked
    NUMBER(UPDATE_SET_t, SEARCH_HOURS, 1, 168, 24, .UNIT = "h"),
};
static bool UPDATE_CHECK(const void *P, JSON_WHY_t *WHY) {
    const UPDATE_SET_t *S = P;
    if (S->SERVER_URL[0] != '\0' && (strncmp(S->SERVER_URL, "https://", 8) != 0 || strlen(S->SERVER_URL) < 12)) {
        NO("SERVER_URL MUST BEGIN WITH https://");
    }
    if (strchr(S->SERVER_URL, ' ') != NULL) {
        NO("SERVER_URL MUST NOT HAVE A SPACE");
    }
    return true;
}

/* ==================== branding ==================== */
static const char *const THEMES[] = {"LIGHT", "DARK", "SYSTEM"};
/* Empty HEADER_TEXT: the product name. Empty FOOTER_TEXT: the company name. */
static const FIELD_t BRANDING_FIELDS[] = {
    TEXT(BRANDING_SET_t, COMPANY_NAME, 0, RULE_ANY, NULL),
    TEXT(BRANDING_SET_t, PRODUCT_NAME, 0, RULE_ANY, "ESP32 DCN"),
    TEXT(BRANDING_SET_t, HEADER_TEXT, 0, RULE_ANY, NULL),
    TEXT(BRANDING_SET_t, FOOTER_TEXT, 0, RULE_ANY, NULL),
    TEXT(BRANDING_SET_t, HEADER_COLOUR, 7, RULE_COLOUR, "#1F2937"),
    TEXT(BRANDING_SET_t, ACCENT_COLOUR, 7, RULE_COLOUR, "#2563EB"),
    CHOICE(BRANDING_SET_t, DEFAULT_THEME, THEMES, 2),
    TEXT(BRANDING_SET_t, SUPPORT_PHONE, 0, RULE_PHONE, NULL),
    TEXT(BRANDING_SET_t, SUPPORT_EMAIL, 0, RULE_EMAIL, NULL),
};

/* ==================== report ==================== */
static const char *const REPORT_LOGOS[] = {"NONE", "SAME_AS_PAGES", "OWN"};
static const char *const LOGO_PLACES[] = {"LEFT", "RIGHT"};
static const FIELD_t REPORT_FIELDS[] = {
    CHOICE(REPORT_SET_t, LOGO, REPORT_LOGOS, 1),
    CHOICE(REPORT_SET_t, LOGO_PLACE, LOGO_PLACES, 0),
    TEXT(REPORT_SET_t, HEADER_NAME, 0, RULE_ANY, NULL),
    TEXT(REPORT_SET_t, HEADER_LINE_1, 0, RULE_ANY, NULL),
    TEXT(REPORT_SET_t, HEADER_LINE_2, 0, RULE_ANY, NULL),
    TEXT(REPORT_SET_t, COLOUR, 7, RULE_COLOUR, "#1F4E9E"),
    BOOL(REPORT_SET_t, SHOW_DEVICE, 1),
    TEXT(REPORT_SET_t, FOOTER_TEXT, 0, RULE_ANY, NULL),
    BOOL(REPORT_SET_t, SHOW_USER, 1),
    BOOL(REPORT_SET_t, SHOW_PAGE_NUMBERS, 1),
    TEXT_LIST(REPORT_SET_t, SIGNATURES, RULE_ANY),
    NUMBER(REPORT_SET_t, ENERGY_PRICE, 0, 1000000, 0, .UNIT = "per kWh", .DECIMALS = 2),
    TEXT(REPORT_SET_t, CURRENCY, 0, RULE_ANY, "INR"), // TODO: CONFIRM
};

/* ==================== login, activity log, debug ==================== */
static const FIELD_t LOGIN_FIELDS[] = {
    NUMBER(LOGIN_SET_t, IDLE_LOGOUT_MIN, 1, 1440, 30, .UNIT = "min"),
    NUMBER(LOGIN_SET_t, MAX_WRONG_LOGINS, 3, 10, 5),
    NUMBER(LOGIN_SET_t, MIN_PASSWORD_LEN, 8, 32, 8),
};
static const FIELD_t ACTIVITY_LOG_FIELDS[] = {
    NUMBER(ACTIVITY_LOG_SET_t, LOG_SIZE_MB, 1, 50, 1, .UNIT = "MB"),
};
static const char *const LEVELS[] = {"ERROR", "WARNING", "INFO", "DEBUG", "VERBOSE"};
static const FIELD_t DEBUG_FIELDS[] = {
    BOOL(DEBUG_SET_t, ENABLED, false),
    CHOICE(DEBUG_SET_t, LEVEL, LEVELS, 2),
    BOOL(DEBUG_SET_t, UART_DEBUG, true),
    BOOL(DEBUG_SET_t, HTTP_SERVER_DEBUG, true),
    BOOL(DEBUG_SET_t, MQTT_DEBUG, false),
    BOOL(DEBUG_SET_t, REPORT_DEBUG, true),
    BOOL(DEBUG_SET_t, HEAP_DEBUG, true),
    BOOL(DEBUG_SET_t, SYSTEM_DEBUG, false),
    BOOL(DEBUG_SET_t, WDT_DEBUG, false),
    BOOL(DEBUG_SET_t, MDNS_DEBUG, false),
    BOOL(DEBUG_SET_t, PROFILE_DEBUG, false),
    BOOL(DEBUG_SET_t, SOFT_ALARM_DEBUG, false),
    BOOL(DEBUG_SET_t, DATE_TIME_DEBUG, false),
    BOOL(DEBUG_SET_t, TCA_DEBUG, false),
    BOOL(DEBUG_SET_t, MODBUS_DEBUG, false),
};

/* ==================== alarms ==================== */
static const char *const HOOTERS[] = {"NONE", "C15", "C16"}; // C1 to C14 are for the alarms of the slaves
static const FIELD_t ALARMS_FIELDS[] = {
    BOOL(ALARMS_SET_t, ALARM_CONNECTION, true),
    BOOL(ALARMS_SET_t, ALARM_STORAGE, true),
    BOOL(ALARMS_SET_t, ALARM_WATER, true, .FIXED = true), // only counts while the water controller runs
    CHOICE(ALARMS_SET_t, HOOTER, HOOTERS, 0), // one output for the alarms of all slaves, see SLAVE_ALARM.h
    CHOICE(ALARMS_SET_t, HOOTER_BUTTON, HOOTERS, 0, .RESTART = true), // feedback button, an input to ground
    TEXT_LIST(ALARMS_SET_t, SMS_NUMBERS, RULE_PHONE),
    TEXT_LIST(ALARMS_SET_t, EMAIL_ADDRESSES, RULE_EMAIL),
    TEXT(ALARMS_SET_t, SMTP_HOST, 0, RULE_HOST, NULL),
    NUMBER(ALARMS_SET_t, SMTP_PORT, 1, 65535, 587),
    TEXT(ALARMS_SET_t, SMTP_USER, 0, RULE_ANY, NULL),
    TEXT(ALARMS_SET_t, SMTP_SECRET, 0, RULE_ANY, NULL, .SECRET = true),
    TEXT(ALARMS_SET_t, SMTP_FROM, 0, RULE_EMAIL, NULL),
};

static bool ALARMS_CHECK(const void *P, JSON_WHY_t *WHY) {
    const ALARMS_SET_t *S = P;
    if (S->HOOTER > 0 && S->HOOTER == S->HOOTER_BUTTON) {
        strlcpy(WHY->TEXT, "HOOTER_BUTTON MUST BE ANOTHER PIN THAN HOOTER", sizeof(WHY->TEXT));
        return false;
    }
    return true;
}

/* ==================== water controller ==================== */
static const char *const WATER_SOURCES[] = {"FLOAT_ONLY", "ULTRASONIC_ONLY", "COMBINED"};
static const char *const LEVEL_FROMS[] = {"ULTRASONIC", "DEVICE"};
#define LEVEL_LIST(F, COUNT, FROM)                                                                                     \
    {                                                                                                                  \
        WHERE_LIST(WATER_SET_t, F, COUNT), .TYPE = FIELD_U16, .MIN = FROM, .MAX = 3000, .DECIMALS = 2, .UNIT = "ft",   \
            .RESTART = true                                                                                            \
    }
#define PIN_LIST(F, COUNT)                                                                                             \
    { WHERE_LIST(WATER_SET_t, F, COUNT), .TYPE = FIELD_U8, .MIN = 0, .MAX = 16, .RESTART = true }
#define LEVEL_FT(F, FROM, DEF) NUMBER(WATER_SET_t, F, FROM, 3000, DEF, .DECIMALS = 2, .UNIT = "ft", .RESTART = true)
#define GPIO_OF(F) NUMBER(WATER_SET_t, F, -1, BOARD_PIN_COUNT - 1, -1, .RESTART = true)

/* The values are those of the old project. All except the first two, REMOTE_TIME_S and MOTOR_METERS work after a restart, so a running
 * controller keeps its rules. */
static const FIELD_t WATER_FIELDS[] = {
    BOOL(WATER_SET_t, MOTORS_ENABLED, false),
    BOOL(WATER_SET_t, REMOTE_ENABLED, false),
    CHOICE(WATER_SET_t, SOURCE, WATER_SOURCES, PUMP_FLOAT_ONLY, .RESTART = true),
    NUMBER(WATER_SET_t, SENSOR_COUNT, 2, PUMP_MAX_SENSORS, 4, .RESTART = true),
    NUMBER(WATER_SET_t, MOTOR_COUNT, 1, PUMP_MAX_MOTORS, 3, .RESTART = true),
    NUMBER(WATER_SET_t, EXPANDER_ADDRESS, 0x20, 0x27, 0x20, .RESTART = true),
    PIN_LIST(SENSOR_PINS, PUMP_MAX_SENSORS),
    LEVEL_LIST(SENSOR_LEVELS, PUMP_MAX_SENSORS, 1),
    PIN_LIST(RELAY_PINS, PUMP_MAX_MOTORS),
    PIN_LIST(SWITCH_PINS, PUMP_MAX_MOTORS),
    {WHERE_LIST(WATER_SET_t, ON_SENSORS, PUMP_MAX_MOTORS), .TYPE = FIELD_U8, .MIN = 2, .MAX = 4, .RESTART = true},
    LEVEL_LIST(OFF_LEVELS, PUMP_MAX_MOTORS, 1),
    NUMBER(WATER_SET_t, SELECTOR_MANUAL_PIN, 1, 16, 5, .RESTART = true),
    NUMBER(WATER_SET_t, SELECTOR_AUTO_PIN, 1, 16, 16, .RESTART = true),
    NUMBER(WATER_SET_t, ALARM_PIN, 1, 16, 15, .RESTART = true),
    BOOL(WATER_SET_t, INPUT_ACTIVE_LOW, true, .RESTART = true),
    BOOL(WATER_SET_t, RELAY_ACTIVE_LOW, true, .RESTART = true),
    BOOL(WATER_SET_t, ALARM_ACTIVE_LOW, true, .RESTART = true),
    BOOL(WATER_SET_t, HARDWIRED_MANUAL, false, .RESTART = true),
    LEVEL_FT(HIGH_LEVEL, 1, 600),
    LEVEL_FT(CRITICAL_LEVEL, 1, 700),
    LEVEL_FT(MAX_LEVEL, 1, 800),
    LEVEL_FT(MISMATCH_LEVEL, 0, 35),
    NUMBER(WATER_SET_t, MIN_OFF_S, 1, 3600, 60, .UNIT = "s", .RESTART = true),
    NUMBER(WATER_SET_t, START_GAP_S, 1, 600, 10, .UNIT = "s", .RESTART = true),
    NUMBER(WATER_SET_t, REMOTE_TIME_S, 10, 3600, 300, .UNIT = "s"),
    CHOICE(WATER_SET_t, LEVEL_FROM, LEVEL_FROMS, LEVEL_FROM_ULTRASONIC, .RESTART = true),
    NUMBER(WATER_SET_t, LEVEL_DEVICE, 0, DEVICES_MAX, 0, .RESTART = true),
    TEXT(WATER_SET_t, LEVEL_POINT, 0, RULE_CODE, NULL, .RESTART = true),
    NUMBER(WATER_SET_t, LEVEL_TIMEOUT_S, 2, 600, 3, .UNIT = "s", .RESTART = true),
    GPIO_OF(TRIG_PIN),
    GPIO_OF(ECHO_PIN),
    LEVEL_FT(SENSOR_HEIGHT, 1, 900),
    NUMBER(WATER_SET_t, SAMPLE_COUNT, 3, 15, 5, .RESTART = true),
    NUMBER(WATER_SET_t, MIN_VALID_SAMPLES, 2, 15, 3, .RESTART = true),
    NUMBER(WATER_SET_t, OUTLIER_CM, 1, 50, 5, .UNIT = "cm", .RESTART = true),
    NUMBER(WATER_SET_t, SOUND_SPEED, 300, 380, 343, .UNIT = "m/s", .RESTART = true),
    GPIO_OF(GATE_PIN),
    GPIO_OF(HEARTBEAT_PIN),
    GPIO_OF(SAFETY_PIN),
    {WHERE_LIST(WATER_SET_t, MOTOR_METERS, PUMP_MAX_MOTORS), .TYPE = FIELD_U8, .MIN = 0, .MAX = DEVICES_MAX},
};
static void WATER_DEFAULTS(void *P) {
    WATER_SET_t *S = P;
    memcpy(S->SENSOR_PINS, (const uint8_t[]){1, 2, 3, 4}, sizeof(S->SENSOR_PINS));
    memcpy(S->SENSOR_LEVELS, (const uint16_t[]){200, 300, 400, 500}, sizeof(S->SENSOR_LEVELS));
    memcpy(S->RELAY_PINS, (const uint8_t[]){9, 10, 11}, sizeof(S->RELAY_PINS));
    memcpy(S->SWITCH_PINS, (const uint8_t[]){6, 7, 8}, sizeof(S->SWITCH_PINS));
    memcpy(S->ON_SENSORS, (const uint8_t[]){2, 3, 4}, sizeof(S->ON_SENSORS));
    memcpy(S->OFF_LEVELS, (const uint16_t[]){300, 350, 450}, sizeof(S->OFF_LEVELS));
}
static bool WATER_CHECK(const void *P, JSON_WHY_t *WHY) {
    return PUMP_SETTINGS_CHECK(P, WHY);
}

/* ==================== pins of the board ==================== */
static const char *const IO_USES[] = {"OFF", "INPUT", "OUTPUT"};
static const char *const IO_TRIGGERS[] = {"LEVEL", "RISING_EDGE", "FALLING_EDGE", "BOTH_EDGES"};
static const FIELD_t IO_FIELDS[] = {
    NUMBER(IO_SET_t, EXPANDER_ADDRESS, 0x20, 0x27, 0x20, .RESTART = true),
    {WHERE_LIST(IO_SET_t, PIN_USE, IO_PIN_COUNT), .TYPE = FIELD_CHOICE, .CHOICES = IO_USES, .CHOICE_COUNT = COUNT_OF(IO_USES), .RESTART = true},
    {WHERE_LIST(IO_SET_t, PIN_TRIGGER, IO_PIN_COUNT), .TYPE = FIELD_CHOICE, .CHOICES = IO_TRIGGERS, .CHOICE_COUNT = COUNT_OF(IO_TRIGGERS), .RESTART = true},
    {WHERE_LIST(IO_SET_t, PIN_ACTIVE_LOW, IO_PIN_COUNT), .TYPE = FIELD_BOOL, .DEFAULT = true, .RESTART = true},
    TEXT_LIST(IO_SET_t, PIN_NAMES, RULE_NAME),
};
/* CHANGE 2026-12-29: the use of the 16 pins is set here, no longer on a web page.
 * REASON: Czarai: it is defined in the code. One line for each pin, C1 first. Example: {IO_INPUT, IO_RISING_EDGE, true, "Door"}
 * TODO: CONFIRM what is connected to the pins. */
static void IO_DEFAULTS(void *P) {
    static const struct {
        IO_USE_t USE;         // IO_OFF, IO_INPUT, IO_OUTPUT
        IO_TRIGGER_t TRIGGER; // of an input: IO_LEVEL, IO_RISING_EDGE, IO_FALLING_EDGE, IO_BOTH_EDGES
        bool ACTIVE_LOW;      // on at level 0
        char NAME[20];
    } PINS[IO_PIN_COUNT] = {
        {IO_OFF, IO_LEVEL, true, ""}, // C1
        {IO_OFF, IO_LEVEL, true, ""}, // C2
        {IO_OFF, IO_LEVEL, true, ""}, // C3
        {IO_OFF, IO_LEVEL, true, ""}, // C4
        {IO_OFF, IO_LEVEL, true, ""}, // C5
        {IO_OFF, IO_LEVEL, true, ""}, // C6
        {IO_OFF, IO_LEVEL, true, ""}, // C7
        {IO_OFF, IO_LEVEL, true, ""}, // C8
        {IO_OFF, IO_LEVEL, true, ""}, // C9
        {IO_OFF, IO_LEVEL, true, ""}, // C10
        {IO_OFF, IO_LEVEL, true, ""}, // C11
        {IO_OFF, IO_LEVEL, true, ""}, // C12
        {IO_OFF, IO_LEVEL, true, ""}, // C13
        {IO_OFF, IO_LEVEL, true, ""}, // C14
        {IO_OFF, IO_LEVEL, true, ""}, // C15
        {IO_OFF, IO_LEVEL, true, ""}, // C16
    };
    IO_SET_t *S = P;
    for (int i = 0; i < IO_PIN_COUNT; i++) {
        S->PIN_USE[i] = PINS[i].USE;
        S->PIN_TRIGGER[i] = PINS[i].TRIGGER;
        S->PIN_ACTIVE_LOW[i] = PINS[i].ACTIVE_LOW;
        strlcpy(S->PIN_NAMES[i], PINS[i].NAME, sizeof(S->PIN_NAMES[i]));
    }
}

/* ==================== all topics ==================== */
#define TOPIC(TITLE, STRUCT, TABLE, ...) \
    {.NAME = TITLE, .KEY = TITLE, .VERSION = 1, .SIZE = sizeof(STRUCT), .FIELDS = TABLE, .COUNT = COUNT_OF(TABLE), __VA_ARGS__}

const SETTINGS_TOPIC_t SETTINGS_TOPICS[SETTINGS_COUNT] = {
    [SET_DEVICE] = TOPIC("DEVICE", DEVICE_SET_t, DEVICE_FIELDS, .DEFAULTS = DEVICE_DEFAULTS, .CHECK = DEVICE_CHECK),
    [SET_LOGGING] = TOPIC("LOGGING", LOGGING_SET_t, LOGGING_FIELDS),
    [SET_CLOCK] = TOPIC("CLOCK", CLOCK_SET_t, CLOCK_FIELDS, .CHECK = CLOCK_CHECK),
    [SET_WIFI] = TOPIC("WIFI", WIFI_SET_t, WIFI_FIELDS, .DEFAULTS = WIFI_DEFAULTS, .CHECK = WIFI_CHECK),
    [SET_ETHERNET] = TOPIC("ETHERNET", ETHERNET_SET_t, ETHERNET_FIELDS, .CHECK = ETHERNET_CHECK),
    [SET_COMMUNICATION] =
        TOPIC("COMMUNICATION", COMMUNICATION_SET_t, COMMUNICATION_FIELDS, .CHECK = COMMUNICATION_CHECK),
    [SET_GSM] = TOPIC("GSM", GSM_SET_t, GSM_FIELDS, .CHECK = GSM_CHECK),
    [SET_LORA] = TOPIC("LORA", LORA_SET_t, LORA_FIELDS, .CHECK = LORA_CHECK),
    [SET_RS232] = TOPIC("RS232", PORT_SET_t, RS232_FIELDS),
    [SET_RS485_1] = TOPIC("RS485_1", PORT_SET_t, RS485_PORT_FIELDS),
    [SET_RS485_2] = TOPIC("RS485_2", PORT_SET_t, RS485_PORT_FIELDS),
    [SET_RS485_3] = TOPIC("RS485_3", PORT_SET_t, RS485_PORT_FIELDS),
    [SET_RS485_4] = TOPIC("RS485_4", PORT_SET_t, RS485_PORT_FIELDS),
    [SET_DISPLAY] =
        TOPIC("DISPLAY", DISPLAY_SET_t, DISPLAY_FIELDS, .DEFAULTS = DISPLAY_DEFAULTS, .FIXED = true),
    [SET_MQTT] = TOPIC("MQTT", MQTT_SET_t, MQTT_FIELDS, .DEFAULTS = MQTT_DEFAULTS, .CHECK = MQTT_CHECK),
    [SET_HTTP] = TOPIC("HTTP", HTTP_SET_t, HTTP_FIELDS, .CHECK = HTTP_CHECK),
    [SET_WEB] = TOPIC("WEB_SERVER", WEB_SET_t, WEB_FIELDS, .CHECK = WEB_CHECK_SET),
    [SET_CLOUD] = TOPIC("CLOUD_SERVER", CLOUD_SET_t, CLOUD_FIELDS, .DEFAULTS = CLOUD_DEFAULTS, .CHECK = CLOUD_CHECK),
    [SET_UPDATE] = TOPIC("UPDATE", UPDATE_SET_t, UPDATE_FIELDS, .CHECK = UPDATE_CHECK),
    [SET_SLAVE_COMM] = TOPIC("SLAVE_COMM", SLAVE_COMM_SET_t, SLAVE_COMM_FIELDS),
    [SET_BRANDING] = TOPIC("BRANDING", BRANDING_SET_t, BRANDING_FIELDS),
    [SET_LOGIN] = TOPIC("LOGIN", LOGIN_SET_t, LOGIN_FIELDS),
    [SET_ACTIVITY_LOG] = TOPIC("ACTIVITY_LOG", ACTIVITY_LOG_SET_t, ACTIVITY_LOG_FIELDS),
    [SET_DEBUG] = TOPIC("DEBUG", DEBUG_SET_t, DEBUG_FIELDS),
    [SET_ALARMS] = TOPIC("ALARMS", ALARMS_SET_t, ALARMS_FIELDS, .CHECK = ALARMS_CHECK),
    [SET_REPORT] = TOPIC("REPORT", REPORT_SET_t, REPORT_FIELDS),
    [SET_IO] = TOPIC("IO", IO_SET_t, IO_FIELDS, .DEFAULTS = IO_DEFAULTS, .FIXED = true),
    [SET_WATER] = TOPIC("WATER", WATER_SET_t, WATER_FIELDS, .DEFAULTS = WATER_DEFAULTS, .CHECK = WATER_CHECK),
};
