/*
 * SETTINGS_TOPICS.h
 *
 * The struct of each settings topic. The tables with limits and defaults are in SETTINGS_TOPICS.c.
 *
 * A new setting: one line in the struct, one line in the table. Nothing else.
 * A new topic: an ID, a struct, a table and one line in SETTINGS_TOPICS[].
 *
 *   MQTT_SET_t S;
 *   SETTINGS_GET(SET_MQTT, &S);
 */
#ifndef MAIN_SETTINGS_TOPICS_H_
#define MAIN_SETTINGS_TOPICS_H_

#include <stdbool.h>
#include <stdint.h>
#include "SETUP_MENU.h"

/* Lengths of the texts, without the end of the text. */
#define DEVICE_NAME_LEN 31
#define SERIAL_NUMBER_LEN 15
#define SSID_LEN 32
#define WIFI_PASSWORD_LEN 63
#define IP_LEN 15
#define HOST_LEN 79
#define EMAIL_LEN 63
#define PHONE_LEN 15
#define BRAND_LEN 39

#define RS485_PORTS_MAX 4
#define DISPLAY_PAGES_MAX 4
#define DISPLAY_LINES 4
#define ALARM_RECEIVERS 5
#define REPORT_SIGNATURES 3
#define PUMP_MAX_SENSORS 4
#define PUMP_MAX_MOTORS 3
#define LEVEL_POINT_LEN 15 // name of a value, as in a template

typedef enum {
    SET_DEVICE,
    SET_LOGGING,
    SET_CLOCK,
    SET_WIFI,
    SET_ETHERNET,
    SET_COMMUNICATION,
    SET_GSM,
    SET_LORA,
    SET_RS232,
    SET_RS485_1,
    SET_RS485_2,
    SET_RS485_3,
    SET_RS485_4,
    SET_DISPLAY,
    SET_MQTT,
    SET_HTTP,
    SET_BRANDING,
    SET_LOGIN,
    SET_ACTIVITY_LOG,
    SET_DEBUG,
    SET_ALARMS,
    SET_WATER,
    SET_REPORT,
    SET_IO,
    SET_WEB,
    SET_CLOUD,
    SET_UPDATE,
    SET_SLAVE_COMM,
    SETTINGS_COUNT
} SETTINGS_ID_t;

/* CHANGE 2026-12-29: OPERATION in place of DEVICE_MODE.
 * REASON: one type of operation works at a time, and the types are files that can be added, see SETUP_MENU.h. */
#define OPERATION_WATER "WATER_CONTROLLER"
typedef struct {
    char OPERATION[OPERATION_LEN + 1]; // ID of a file of the setup menu
    char DEVICE_NAME[DEVICE_NAME_LEN + 1];
    char SERIAL_NUMBER[SERIAL_NUMBER_LEN + 1];
    char ZONE_NAME[DEVICE_NAME_LEN + 1];
    char AREA_NAME[DEVICE_NAME_LEN + 1];
    char GROUP_NAME[DEVICE_NAME_LEN + 1];
} DEVICE_SET_t;

typedef enum { SD_FULL_OVERWRITE_OLDEST, SD_FULL_STOP_AND_WARN } SD_FULL_ACTION_t;
typedef struct {
    uint16_t DEVICE_DATA_SCAN_RATE;
    uint16_t DEVICE_STORAGE_RATE;
    uint16_t DEVICE_STORAGE_COUNT;
    uint16_t SERVER_SYNC_TIME;
    char SAMPLE_LIFE_TIME[45];
    uint8_t SD_FULL_ACTION;
} LOGGING_SET_t;

/* CHANGE 2026-12-30: DEVICE_COMM_ERR_COUNT of LOGGING is MAX_ERROR_COUNT here, with the block of a slave.
 * REASON: Czarai: "ADD FLAG FOR COMMUNCATION ERROR BLOCK ... MAX ERROR COUNT". */
typedef struct {
    bool COMM_ERROR_BLOCK;    // true: a slave with MAX_ERROR_COUNT errors is not asked any more
    uint16_t MAX_ERROR_COUNT; // errors one after the other, for each slave. Then its state is LOST
    uint16_t TEST_AGAIN_S;    // a blocked slave gets one request after this time. 0: only after COMM RESET
} SLAVE_COMM_SET_t;

typedef struct {
    char TIME_ZONE[48];              // name in TIME_ZONES
    bool NTP_ENABLED;
    char NTP_SERVER[64];
} CLOCK_SET_t;

typedef enum { WIFI_USE_STATION, WIFI_USE_HOTSPOT, WIFI_USE_BOTH } WIFI_USE_t;
typedef enum { SECURITY_OPEN, SECURITY_WPA, SECURITY_WPA2, SECURITY_WPA_WPA2, SECURITY_WPA3, SECURITY_WPA2_WPA3 } WIFI_SECURITY_t;
typedef enum { IP_AUTOMATIC, IP_FIXED } IP_USE_t;
typedef struct {
    uint8_t WIFI_MODE;               // WIFI_USE_t
    char SSID[SSID_LEN + 1];
    char PASSWORD[WIFI_PASSWORD_LEN + 1];
    uint8_t WIFI_SECURITY;           // WIFI_SECURITY_t, of the network to join
    uint8_t STATIC_DYNAMIC_IP;       // IP_USE_t
    char STATIC_IP[IP_LEN + 1];
    char GATEWAY_IP[IP_LEN + 1];
    char SUBNET_MASK[IP_LEN + 1];
    char DNS_1[IP_LEN + 1];
    char DNS_2[IP_LEN + 1];
    uint8_t MAX_CONN_RETRY;
    bool STA_AUTO_SWITCHING;
    uint16_t STA_AUTO_SWITCHING_SCAN_RATE;
    char AP_SSID[SSID_LEN + 1];
    char AP_PASSWORD[WIFI_PASSWORD_LEN + 1];
    uint8_t CHANNEL_AP;
    uint8_t MAX_STA_CONN_AP;
} WIFI_SET_t;

typedef struct {
    bool ENABLED;
    uint8_t IP_MODE;                 // IP_USE_t
    char STATIC_IP[IP_LEN + 1];
    char SUBNET_MASK[IP_LEN + 1];
    char GATEWAY_IP[IP_LEN + 1];
    char DNS_1[IP_LEN + 1];
    char DNS_2[IP_LEN + 1];
    char HOST_NAME[32];
} ETHERNET_SET_t;

typedef struct {
    uint8_t TYPE;                    // COMM_TYPE_t
    bool ETHERNET_IN_AUTO;
    uint16_t FALLBACK_AFTER_S;
    bool STORE_AND_SEND;
    uint8_t UART2_USE;               // UART2_USE_t
} COMMUNICATION_SET_t;

typedef struct {
    bool GSM_ENABLED;
    char GSM_APN[40];
    char GSM_USER[32];
    char GSM_SECRET[32];
    char GSM_PIN[9];
    uint32_t GSM_BAUD_RATE;
    int8_t GSM_TX_PIN;
    int8_t GSM_RX_PIN;
    int8_t GSM_POWER_PIN;
    int8_t GSM_RESET_PIN;
} GSM_SET_t;

typedef struct {
    bool LORA_ENABLED;
    uint8_t LORA_CONNECTION;         // LORA_CONNECTION_t
    uint8_t LORA_RANGE;              // LORA_RANGE_t
    uint32_t LORA_FREQUENCY_KHZ;
    uint8_t LORA_SPREADING_FACTOR;
    uint16_t LORA_BANDWIDTH_KHZ;
    uint8_t LORA_CODING_RATE;
    uint8_t LORA_POWER_DBM;
    uint16_t LORA_NETWORK_ID;
    uint16_t LORA_DEVICE_ID;
    uint16_t LORA_GATEWAY_ID;
    uint16_t LORA_SEND_INTERVAL_S;
    uint32_t LORA_BAUD_RATE;
    char LORA_KEY[33];
} LORA_SET_t;

typedef enum { PROTOCOL_NONE, PROTOCOL_MODBUS_RTU, PROTOCOL_ESC_POS, PROTOCOL_PLAIN_TEXT, PROTOCOL_CUSTOM, PROTOCOL_MODBUS_ASCII } PROTOCOL_t;
/* CHANGE 2026-12-29: USED_FOR and RS485_PORT_COUNT removed.
 * REASON: Czarai: they are defined in the code. The number of ports is in BOARD_CONFIG.h.
 * One serial port. FLOW_CONTROL is only in the table of RS232. */
typedef struct {
    bool ENABLED;
    uint8_t PROTOCOL;                // PROTOCOL_t
    uint32_t BAUD_RATE;
    uint8_t DATA_BITS;
    uint8_t PARITY;                  // 0 none, 1 even, 2 odd
    uint8_t STOP_BITS;
    uint16_t RESPONSE_TIMEOUT_MS;
    uint32_t POLLING_INTERVAL_MS;
    uint8_t MAX_RETRY;
    bool FLOW_CONTROL;
} PORT_SET_t;

typedef struct {
    uint8_t DISPLAY_TYPE;            // FCC_DISPLAY_t
    uint8_t DISPLAY_I2C_ADDRESS;
    uint8_t DISPLAY_PAGES[DISPLAY_PAGES_MAX * DISPLAY_LINES];      // DISPLAY_VALUE_t
    uint8_t PAGE_TIME_S;
    uint8_t OLED_BRIGHTNESS;
} DISPLAY_SET_t;

typedef struct {
    bool ENABLED;
    char HOST[HOST_LEN + 1];
    uint8_t TRANSPORT;               // MQTT_TRANSPORT_t
    uint16_t PORT;
    char CLIENT_ID[40];
    char USER_NAME[40];
    char SECRET[64];
    char BASE_TOPIC[40];
    uint8_t QOS;
    uint16_t KEEP_ALIVE_S;
    uint16_t PUBLISH_INTERVAL_S;
    bool CLEAN_SESSION;
    bool RETAIN;
    bool VERIFY_SERVER;
    bool ONLINE_STATE;               // ONLINE and OFFLINE on the topic status, also when the power is lost
    uint16_t TIMEOUT_MS;
    uint16_t BUFFER_BYTES;           // for sending and for receiving. A longer message goes in parts
    char WS_PATH[40];                // WS and WSS only
} MQTT_SET_t;

/* CHANGE 2026-12-29: ENABLED removed.
 * REASON: Czarai: the values are sent when SERVER_URL is not empty. */
typedef struct {
    char SERVER_URL[160];
    uint8_t METHOD;                  // 0 POST, 1 PUT
    uint8_t AUTH_TYPE;               // 0 none, 1 basic, 2 bearer
    char USER_NAME[40];
    char SECRET[256];
    uint16_t TIMEOUT_MS;
    uint32_t SYNC_INTERVAL_S;
    uint8_t MAX_RETRY;
    bool VERIFY_SERVER;
    bool KEEP_ALIVE;                 // the connection stays open between two messages
    uint16_t HEADER_BYTES;           // the longest header of a request, with address and login
} HTTP_SET_t;

/* The web server of this device. */
typedef struct {
    uint16_t HTTPS_PORT;
    bool HTTP_REDIRECT; // a second small server without TLS that only sends the browser to HTTPS_PORT
    uint16_t HTTP_PORT;
    uint8_t WAIT_S;     // a client that stops in the middle of a request keeps the others waiting this long
    bool CLIENT_CHECK;  // only clients with a certificate of CLIENT_CA, see WEB_CHECK in HTTP_SERVER.c
    bool KEEP_ALIVE;    // asks silent clients whether they are still there, and closes lost connections
    uint16_t KEEP_ALIVE_S;
} WEB_SET_t;

/* The cloud server, beside the MQTT broker and the web service that belong to the DCN. See CLOUD_SERVER.h. */
typedef enum { CLOUD_HTTPS, CLOUD_MQTTS } CLOUD_PROTOCOL_t;
typedef struct {
    bool ENABLED;
    uint8_t PROTOCOL;     // CLOUD_PROTOCOL_t
    char SERVER_URL[160]; // name and path, without the port
    uint16_t PORT;
    char CLIENT_ID[40];       // the customer. One server has many of them, each with own nodes
    char CLOUD_DEVICE_ID[40]; // this node
    char USER_NAME[40];
    char SECRET[256];
    char BASE_TOPIC[40];      // MQTTS only
    uint32_t SYNC_INTERVAL_S;
    uint16_t TIMEOUT_MS;
    uint8_t MAX_RETRY;
    bool VERIFY_SERVER;
    uint16_t KEEP_ALIVE_S;
    char REMOTE_USER[16]; // USER_ID. Requests of the server get the rights of this user. Empty: none
} CLOUD_SET_t;

/* The server that has new versions, see FCC_OTA.h. */
typedef struct {
    char SERVER_URL[160]; // of the file that describes the newest version
    bool AUTO_SEARCH;
    uint8_t SEARCH_HOURS;
} UPDATE_SET_t;

typedef struct {
    char COMPANY_NAME[BRAND_LEN + 1];
    char PRODUCT_NAME[BRAND_LEN + 1];
    char HEADER_TEXT[60];
    char FOOTER_TEXT[80];
    char HEADER_COLOUR[8];
    char ACCENT_COLOUR[8];
    uint8_t DEFAULT_THEME;           // 0 light, 1 dark, 2 same as the computer
    char SUPPORT_PHONE[PHONE_LEN + 1];
    char SUPPORT_EMAIL[BRAND_LEN + 1];
} BRANDING_SET_t;

/* Heading and footer of the PDF reports. The web page makes the report. */
typedef struct {
    uint8_t LOGO;         // 0 none, 1 the logo of the pages, 2 a picture only for reports
    uint8_t LOGO_PLACE;   // 0 left, 1 right
    char HEADER_NAME[60]; // empty: the company name
    char HEADER_LINE_1[80];
    char HEADER_LINE_2[80];
    char COLOUR[8];
    bool SHOW_DEVICE;      // name and serial number of this device in the heading
    char FOOTER_TEXT[100]; // empty: the footer text of the pages
    bool SHOW_USER;        // who made it, and when
    bool SHOW_PAGE_NUMBERS;
    char SIGNATURES[REPORT_SIGNATURES][32]; // such as Prepared by, Checked by. Empty: none
    uint32_t ENERGY_PRICE; // of 1 kWh, 250 is 2.50. 0: no cost is shown
    char CURRENCY[8];
} REPORT_SET_t;

typedef struct {
    uint16_t IDLE_LOGOUT_MIN;
    uint8_t MAX_WRONG_LOGINS;
    uint8_t MIN_PASSWORD_LEN;
} LOGIN_SET_t;

typedef struct {
    uint8_t LOG_SIZE_MB;
} ACTIVITY_LOG_SET_t;

typedef struct {
    bool ENABLED;
    uint8_t LEVEL;                   // 0 error to 4 verbose
    bool UART_DEBUG;
    bool HTTP_SERVER_DEBUG;
    bool MQTT_DEBUG;
    bool REPORT_DEBUG;
    bool HEAP_DEBUG;
    bool SYSTEM_DEBUG;
    bool WDT_DEBUG;
    bool MDNS_DEBUG;
    bool PROFILE_DEBUG;
    bool SOFT_ALARM_DEBUG;
    bool DATE_TIME_DEBUG;
    bool TCA_DEBUG;
    bool MODBUS_DEBUG;
} DEBUG_SET_t;

typedef struct {
    bool ALARM_CONNECTION;
    bool ALARM_STORAGE;
    bool ALARM_WATER;
    uint8_t HOOTER;        // 0: none, 1: C15, 2: C16
    uint8_t HOOTER_BUTTON; // the same
    char SMS_NUMBERS[ALARM_RECEIVERS][PHONE_LEN + 1];
    char EMAIL_ADDRESSES[ALARM_RECEIVERS][EMAIL_LEN + 1];
    char SMTP_HOST[HOST_LEN + 1];
    uint16_t SMTP_PORT;
    char SMTP_USER[64];
    char SMTP_SECRET[64];
    char SMTP_FROM[64];
} ALARMS_SET_t;

/* The 16 pins of the TCA9555 when the water controller does not use them. */
#define IO_PIN_COUNT 16
typedef enum { IO_OFF, IO_INPUT, IO_OUTPUT } IO_USE_t;
typedef enum { IO_LEVEL, IO_RISING_EDGE, IO_FALLING_EDGE, IO_BOTH_EDGES } IO_TRIGGER_t;
typedef struct {
    uint8_t EXPANDER_ADDRESS;
    uint8_t PIN_USE[IO_PIN_COUNT];     // IO_USE_t
    uint8_t PIN_TRIGGER[IO_PIN_COUNT]; // IO_TRIGGER_t, for inputs
    bool PIN_ACTIVE_LOW[IO_PIN_COUNT];
    char PIN_NAMES[IO_PIN_COUNT][20];
} IO_SET_t;

/* POSIX text for setenv("TZ"). The standard zone when NAME is unknown. */
const char *TIME_ZONE_TEXT(const char *NAME);

/* Water controller. All levels in 0.01 ft. Pins of the TCA9555: 1 to 16 for C1 to C16, 0: not used. */
typedef enum { PUMP_FLOAT_ONLY, PUMP_ULTRASONIC_ONLY, PUMP_COMBINED } PUMP_SOURCE_t;
typedef enum { LEVEL_FROM_ULTRASONIC, LEVEL_FROM_DEVICE } LEVEL_FROM_t;
typedef struct {
    bool MOTORS_ENABLED; // false: the relays stay off, for the first tests
    bool REMOTE_ENABLED; // may the web page set the selector and switch the motors
    uint8_t SOURCE;      // PUMP_SOURCE_t
    uint8_t SENSOR_COUNT;
    uint8_t MOTOR_COUNT;
    uint8_t EXPANDER_ADDRESS; // I2C address of the TCA9555 with the sensors and relays
    uint8_t SENSOR_PINS[PUMP_MAX_SENSORS];
    uint16_t SENSOR_LEVELS[PUMP_MAX_SENSORS];
    uint8_t RELAY_PINS[PUMP_MAX_MOTORS];
    uint8_t SWITCH_PINS[PUMP_MAX_MOTORS];
    uint8_t ON_SENSORS[PUMP_MAX_MOTORS]; // 2: starts at sensor 2. Sensor 1 is the protection against running dry
    uint16_t OFF_LEVELS[PUMP_MAX_MOTORS];
    uint8_t SELECTOR_MANUAL_PIN;
    uint8_t SELECTOR_AUTO_PIN;
    uint8_t ALARM_PIN;
    bool INPUT_ACTIVE_LOW;
    bool RELAY_ACTIVE_LOW;
    bool ALARM_ACTIVE_LOW;
    bool HARDWIRED_MANUAL; // the switches work without this device, it only shows them
    uint16_t HIGH_LEVEL;
    uint16_t CRITICAL_LEVEL;
    uint16_t MAX_LEVEL;
    uint16_t MISMATCH_LEVEL;
    uint16_t MIN_OFF_S;
    uint16_t START_GAP_S;
    uint16_t REMOTE_TIME_S;
    uint8_t LEVEL_FROM;   // LEVEL_FROM_t
    uint8_t LEVEL_DEVICE; // number of a connected device
    char LEVEL_POINT[LEVEL_POINT_LEN + 1];
    uint16_t LEVEL_TIMEOUT_S;
    int8_t TRIG_PIN; // GPIO of the chip, -1: not connected
    int8_t ECHO_PIN;
    uint16_t SENSOR_HEIGHT;
    uint8_t SAMPLE_COUNT;
    uint8_t MIN_VALID_SAMPLES;
    uint8_t OUTLIER_CM;
    uint16_t SOUND_SPEED; // m/s
    int8_t GATE_PIN;      // GPIO of the chip, -1: not connected
    int8_t HEARTBEAT_PIN;
    int8_t SAFETY_PIN;
    uint8_t MOTOR_METERS[PUMP_MAX_MOTORS]; // number of the energy meter of each motor, only for the pages. 0: none
} WATER_SET_t;

#endif /* MAIN_SETTINGS_TOPICS_H_ */
