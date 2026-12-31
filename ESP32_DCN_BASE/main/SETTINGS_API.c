/*
 * SETTINGS_API.c - see SETTINGS_API.h
 */
#include "SETTINGS_API.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include "ACTIVITY_LOG.h"
#include "ALARMS.h"
#include "LOGO.h"
#include "CLOUD_HTTP.h"
#include "CLOUD_SERVER.h"
#include "COMM_GSM.h"
#include "COMM_LORA.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_EVENT.h"
#include "DCN_CONFIGURATION.h"
#include "ETHERNET_CONFIGURATION.h"
#include "BOARD_CONFIG.h"
#include "CERT_FILES.h"
#include "FCC_NETWORK.h"
#include "FCC_SYSTEM.h"
#include "GLOBAL_VARIABLE.h"
#include "GPIO_CONFIGURATION.h"
#include "APP_DEVICE.h"
#include "IO_PINS.h"
#include "PUMP_CONTROL.h"
#include "HEAP_DEBUG.h"
#include "HTTP_SERVER.h"
#include "REMOTE_DEBUG.h"
#include "RTC_CONFIGURATION.h"
#include "SETTINGS_TABLE.h"
#include "STORE_DATA.h"
#include "UART_CONFIGURATION.h"
#include "WIFI_CONFIGURATION.h"

#define COUNT_OF(X) (sizeof(X) / sizeof((X)[0]))

/* ==================== one page ==================== */
/* CHANGE 2026-12-30: the type of operation needs the right for the DCN configuration, also as part of the defaults.
 * REASON: Czarai opens the page Device for other logins too, but the DCN configuration has a right of its own. */
static bool OPERATION_LOCKED(const DCN_CHANGE_t *C, SETTINGS_ID_t ID) {
    bool TOUCHED = C->METHOD[0] == 'D' || cJSON_GetObjectItemCaseSensitive(C->BODY, "OPERATION") != NULL;
    return ID == SET_DEVICE && TOUCHED && !USER_MAY(C->USER, MODULE_CONFIGURATION, RIGHT_CONFIGURE);
}

esp_err_t SETTINGS_PAGE_GET(httpd_req_t *req) {
    const SETTINGS_PAGE_t *P = DCN_API_ROUTE(req)->MORE;
    if (DCN_API_QUERY_IS(req, "SCHEMA")) {
        return DCN_API_DATA(req, SETTINGS_SCHEMA(P->ID));
    }
    size_t SIZE = SETTINGS_TOPIC(P->ID)->SIZE;
    void *S = MEMORY_GET(SIZE);
    if (S == NULL) {
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    bool STANDARD = DCN_API_QUERY_IS(req, "DEFAULTS");
    if (STANDARD) {
        SETTINGS_DEFAULTS(P->ID, S);
    } else {
        SETTINGS_GET(P->ID, S);
    }
    cJSON *DATA = SETTINGS_JSON(P->ID, S);
    memset(S, 0, SIZE); // it may hold a password
    free(S);
    cJSON *STATE = STANDARD || P->STATE == NULL ? NULL : P->STATE();
    return DCN_API_SETTINGS(req, DATA, STATE, !STANDARD && SETTINGS_SAVED(P->ID));
}

void SETTINGS_PAGE_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const SETTINGS_PAGE_t *P = C->ROUTE->MORE;
    SETTINGS_RESULT_t R = {0};
    JSON_WHY_t WHY = {0};
    esp_err_t r;
    if (OPERATION_LOCKED(C, P->ID)) {
        DCN_REFUSE(A, 403, "YOU NEED THE RIGHT CONFIGURE FOR CONFIGURATION TO CHANGE THE TYPE OF OPERATION OR SET THE DEFAULTS HERE");
        return;
    }
    if (C->METHOD[0] == 'D') {
        r = SETTINGS_RESET(P->ID, &R);
    } else {
        const char *NO = C->BODY != NULL && P->REFUSE != NULL ? P->REFUSE(C->BODY) : NULL;
        if (C->BODY == NULL || C->BODY->child == NULL) {
            DCN_REFUSE(A, 400, "THE SETTINGS ARE MISSING IN THE REQUEST");
            return;
        }
        if (NO != NULL) {
            DCN_REFUSE(A, P->ID == SET_CLOUD ? 400 : 501, "%s", NO); // the cloud page: a wrong value, not missing hardware
            return;
        }
        r = SETTINGS_CHANGE(P->ID, C->BODY, &R, &WHY);
    }
    if (r == ESP_ERR_INVALID_ARG) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT[0] != '\0' ? WHY.TEXT : "THE DEFAULTS DO NOT FIT THE OTHER SETTINGS");
        return;
    }
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", esp_err_to_name(r));
        return;
    }
    A->RESTART = R.RESTART;
    strlcpy(A->FIELDS, R.FIELDS, sizeof(A->FIELDS));
    DCN_SAY(A, "%s", R.CHANGED ? "SAVED" : "NOTHING CHANGED");
}

/* ==================== what the parts do now ==================== */
static void TIME_OR_NULL(cJSON *O, const char *KEY, uint32_t WHEN) {
    if (WHEN != 0) {
        cJSON_AddNumberToObject(O, KEY, WHEN);
    } else {
        cJSON_AddNullToObject(O, KEY);
    }
}

static cJSON *CLOCK_STATE(void) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "DATE_TIME", DATE_TIME_STR);
    cJSON_AddNumberToObject(O, "UNIX_TIME", (double)time(NULL));
    cJSON_AddBoolToObject(O, "TIME_VALID", CLOCK_VALID(time(NULL)));
    cJSON_AddStringToObject(O, "SOURCE", CLOCK_SOURCE());
    cJSON_AddBoolToObject(O, "CLOCK_CHIP", mcp79410_RTC_INIT_FLAG);
    TIME_OR_NULL(O, "LAST_INTERNET_TIME", CLOCK_LAST_SYNC());
    return O;
}

static cJSON *WIFI_STATE(void) {
    static const char *const MODES[] = {"OFF", "STATION", "HOTSPOT", "BOTH"};
    const WIFI_CREDENTIAL_STRCT *W = &WIFI_CREDENTIAL;
    bool UP = W->WIFI_CONNECTED_FLAG;
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "MODE", (unsigned)WIFI_MODE < COUNT_OF(MODES) ? MODES[WIFI_MODE] : "OTHER");
    cJSON_AddBoolToObject(O, "CONNECTED", UP);
    cJSON_AddStringToObject(O, "IP_ADDRESS", UP ? W->STA_IP_STR : "");
    cJSON_AddStringToObject(O, "HOTSPOT_IP_ADDRESS", W->AP_LOCAL_IP_STR);
    cJSON_AddStringToObject(O, "MAC_ADDRESS", W->MAC_ADDRESS_STR);
    cJSON_AddNumberToObject(O, "SIGNAL_DBM", UP ? W->RSSI_DBI : 0);
    cJSON_AddNumberToObject(O, "SIGNAL_PERCENT", UP ? W->RSSI_PER : 0);
    cJSON_AddStringToObject(O, "SIGNAL", UP ? W->RSSI_EVA_STR : "");
    cJSON_AddStringToObject(O, "WHY", W->AP_SSID_STA_MODE[0] != '\0' ? WIFI_WHY() : "");
    return O;
}

static cJSON *ETHERNET_STATE(void) {
    ETHERNET_STATE_t E;
    ETHERNET_STATE_GET(&E);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddBoolToObject(O, "FITTED", E.FITTED);
    cJSON_AddBoolToObject(O, "RUNNING", E.RUNNING);
    cJSON_AddBoolToObject(O, "LINK_UP", E.LINK_UP);
    cJSON_AddBoolToObject(O, "CONNECTED", E.CONNECTED);
    cJSON_AddStringToObject(O, "IP_ADDRESS", E.IP_ADDRESS);
    cJSON_AddStringToObject(O, "STATUS", E.STATUS);
    return O;
}

static void LINK_OUT(cJSON *O, const COMM_LINK_t *L) {
    cJSON_AddBoolToObject(O, "CONNECTED", L->CONNECTED);
    cJSON_AddStringToObject(O, "STATUS", L->TEXT);
}

/* Messages on the SD card that wait for a network. */
static cJSON *STORED_STATE(STORE_LIST_t LIST) {
    STORE_STATE_t S;
    STORE_STATE(LIST, &S);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "STATUS", !S.CARD ? "NO SD CARD" : S.BYTES > 0 ? "WAITING TO BE SENT" : "EMPTY");
    cJSON_AddNumberToObject(O, "BYTES", S.BYTES);
    cJSON_AddNumberToObject(O, "KEPT", S.KEPT);
    cJSON_AddNumberToObject(O, "SENT", S.SENT);
    cJSON_AddNumberToObject(O, "LOST", S.LOST);
    return O;
}

/* Is there a network, and how strong is it? CONNECTED says only whether messages go this way. */
static void NETWORK_OUT(cJSON *O, int LINK) {
    int DBM = 0, PERCENT = 0;
    bool UP = false;
    if (LINK == COMM_WIFI) {
        UP = WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG;
        DBM = UP ? WIFI_CREDENTIAL.RSSI_DBI : 0;
        PERCENT = UP ? WIFI_CREDENTIAL.RSSI_PER : 0;
    } else if (LINK == COMM_GSM) {
        GSM_STATE_t G;
        GSM_STATE_GET(&G);
        UP = G.REGISTERED;
        DBM = G.SIGNAL_DBM;
        PERCENT = DBM != 0 ? (DBM + 113) * 100 / 62 : 0; // -113 dBm is no signal, -51 dBm the best
    } else if (LINK == COMM_ETHERNET) {
        ETHERNET_STATE_t E;
        ETHERNET_STATE_GET(&E);
        UP = E.CONNECTED;
    } else {
        return;
    }
    cJSON_AddBoolToObject(O, "NETWORK", UP);
    if (DBM != 0) {
        cJSON_AddNumberToObject(O, "SIGNAL_DBM", DBM);
        cJSON_AddNumberToObject(O, "SIGNAL_PERCENT", PERCENT);
    }
}

static cJSON *COMMUNICATION_STATE(void) {
    COMM_STATUS_t T;
    COMM_STATUS(&T);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "ACTIVE", COMM_NAME(T.ACTIVE));
    cJSON *L = cJSON_AddArrayToObject(O, "LINKS");
    for (int i = COMM_WIFI; i < COMM_TYPE_COUNT; i++) {
        cJSON *X = cJSON_CreateObject();
        cJSON_AddStringToObject(X, "TYPE", COMM_NAME(i));
        LINK_OUT(X, &T.LINK[i]);
        NETWORK_OUT(X, i);
        cJSON_AddItemToArray(L, X);
    }
    cJSON_AddItemToObject(O, "STORED_MQTT", STORED_STATE(STORE_MQTT));
    cJSON_AddItemToObject(O, "STORED_HTTP", STORED_STATE(STORE_HTTP));
    cJSON_AddItemToObject(O, "STORED_CLOUD", STORED_STATE(STORE_CLOUD));
    return O;
}

static cJSON *GSM_STATE(void) {
    COMM_STATUS_t T;
    COMM_STATUS(&T);
    cJSON *O = cJSON_CreateObject();
    LINK_OUT(O, &T.LINK[COMM_GSM]);
    return O;
}

static cJSON *LORA_STATE(void) {
    COMM_STATUS_t T;
    COMM_SETTINGS_t S;
    COMM_STATUS(&T);
    COMM_SETTINGS(&S);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddBoolToObject(O, "FITTED", LORA_RADIO(S.LORA_CONNECTION) != NULL);
    LINK_OUT(O, &T.LINK[COMM_LORA]);
    cJSON_AddNumberToObject(O, "FRAME_BYTES", LORA_FRAME_SIZE(&S.LORA)); // longest frame and its time on the air
    cJSON_AddNumberToObject(O, "FRAME_MS", LORA_FRAME_MS(&S.LORA));
    memset(&S, 0, sizeof(S));
    return O;
}

static cJSON *PORT_STATE(SERIAL_PORT_t PORT) {
    UART_COUNT_t C;
    const char *STATUS = UART_PORT_STATUS(PORT);
    UART_COUNT_GET(PORT, &C);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddBoolToObject(O, "FITTED", strcmp(STATUS, "NOT FITTED") != 0);
    cJSON_AddStringToObject(O, "STATUS", STATUS);
    cJSON_AddNumberToObject(O, "TX_COUNT", C.TX);
    cJSON_AddNumberToObject(O, "RX_COUNT", C.RX);
    cJSON_AddNumberToObject(O, "ERROR_COUNT", C.ERRORS);
    TIME_OR_NULL(O, "LAST_RX", C.LAST_RX);
    return O;
}
static cJSON *RS232_STATE(void) {
    return PORT_STATE(SERIAL_RS232);
}
static cJSON *RS485_1_STATE(void) {
    return PORT_STATE(SERIAL_RS485_1);
}
static cJSON *RS485_2_STATE(void) {
    return PORT_STATE(SERIAL_RS485_2);
}
static cJSON *RS485_3_STATE(void) {
    return PORT_STATE(SERIAL_RS485_3);
}
static cJSON *RS485_4_STATE(void) {
    return PORT_STATE(SERIAL_RS485_4);
}

static cJSON *MQTT_STATE(void) {
    COMM_STATUS_t T;
    COMM_STATUS(&T);
    cJSON *O = cJSON_CreateObject();
    bool CABLE = T.LINK[COMM_ETHERNET].CONNECTED || strcmp(T.LINK[COMM_WIFI].TEXT, "OFF") == 0;
    uint8_t L = T.ACTIVE != COMM_AUTO ? T.ACTIVE : CABLE ? COMM_ETHERNET : COMM_WIFI;
    cJSON_AddStringToObject(O, "OVER", COMM_NAME(T.ACTIVE));
    LINK_OUT(O, &T.LINK[L]);
    TIME_OR_NULL(O, "LAST_CONNECTED", T.LAST_CONNECTED);
    cJSON_AddStringToObject(O, "LAST_ERROR", T.LAST_ERROR);
    return O;
}

static cJSON *SENDER_JSON(const SENDER_STATUS_t *T) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "STATUS", T->TEXT);
    TIME_OR_NULL(O, "LAST_SYNC", T->LAST_SYNC);
    cJSON_AddStringToObject(O, "LAST_ERROR", T->LAST_ERROR);
    return O;
}

static cJSON *HTTP_STATE(void) {
    SENDER_STATUS_t T;
    CLOUD_HTTP_STATUS(&T);
    return SENDER_JSON(&T);
}

static cJSON *CLOUD_STATE(void) {
    SENDER_STATUS_t T;
    CLOUD_SERVER_STATUS(&T);
    return SENDER_JSON(&T);
}

static cJSON *WEB_STATE(void) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "CLIENT_CHECK", WEB_CHECK_TEXT());
    size_t OPEN = MAX_HTTPS_OPEN_SOCKETS;
    int FDS[MAX_HTTPS_OPEN_SOCKETS];
    if (httpd_get_client_list(server, &OPEN, FDS) == ESP_OK) {
        cJSON_AddNumberToObject(O, "CONNECTIONS", OPEN);
    }
    cJSON_AddNumberToObject(O, "CONNECTIONS_MAX", MAX_HTTPS_OPEN_SOCKETS);
    cJSON_AddNumberToObject(O, "HEADER_MAX_BYTES", CONFIG_HTTPD_MAX_REQ_HDR_LEN);
    return O;
}

/* ==================== what is not fitted ==================== */
/* The settings of a missing part can be saved, but it cannot be switched on. */
static const char *ETHERNET_REFUSE(const cJSON *B) {
    ETHERNET_STATE_t E;
    ETHERNET_STATE_GET(&E);
    bool ON = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "ENABLED"));
    return ON && !E.FITTED ? "THIS BOARD HAS NO ETHERNET CONTROLLER" : NULL;
}
static const char *LORA_REFUSE(const cJSON *B) {
    bool ON = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "LORA_ENABLED"));
    COMM_SETTINGS_t S;
    COMM_SETTINGS(&S);
    bool FITTED = LORA_RADIO(S.LORA_CONNECTION) != NULL;
    memset(&S, 0, sizeof(S)); // holds the key
    return ON && !FITTED ? "THIS BOARD HAS NO PINS FOR A LORA MODULE ON SPI" : NULL;
}
static const char *WEB_REFUSE(const cJSON *B) {
    if (!cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "CLIENT_CHECK"))) {
        return NULL;
    }
    char *CA = CERT_FILE_READ(CERT_FILE_CLIENT_CA);
    bool STORED = CA != NULL;
    free(CA);
    return STORED ? NULL : "CLIENT_CHECK NEEDS THE CERTIFICATE CLIENT_CA, STORE IT FIRST";
}
static const char *CLOUD_REFUSE(const cJSON *B) {
    const cJSON *U = cJSON_GetObjectItemCaseSensitive(B, "REMOTE_USER");
    AUTH_CONTEXT_t USER;
    bool OK = !cJSON_IsString(U) || U->valuestring[0] == '\0' || USERS_REMOTE(U->valuestring, &USER);
    return OK ? NULL : "REMOTE_USER MUST BE THE ID OF AN ACTIVE USER OF THIS DEVICE";
}
static const char *RS485_OTHER_REFUSE(const cJSON *B) {
    bool ON = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "ENABLED"));
    return ON && RS485_PORT_COUNT == 1 ? "THIS PORT IS NOT FITTED ON THIS BOARD" : NULL;
}
/* Text for an LCD would switch the relays when both chips have one address. */
static const char *I2C_CLASH_REFUSE(const cJSON *B) {
    DISPLAY_SET_t D;
    SETTINGS_GET(SET_DISPLAY, &D);
    const cJSON *CHIP = cJSON_GetObjectItemCaseSensitive(B, "EXPANDER_ADDRESS");
    bool SAME = cJSON_IsNumber(CHIP) && CHIP->valueint == D.DISPLAY_I2C_ADDRESS;
    return D.DISPLAY_TYPE != FCC_DISPLAY_NONE && SAME ? "EXPANDER_ADDRESS MUST NOT BE THE ADDRESS OF THE DISPLAY" : NULL;
}
static const char *RS232_REFUSE(const cJSON *B) {
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "ENABLED")) && !PINS_OK(PINS_RS232)) {
        return "RS232 CANNOT START, ANOTHER PART USES ONE OF ITS PINS";
    }
    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(B, "FLOW_CONTROL")) && RS232_CTS_PIN < 0
               ? "THIS BOARD HAS NO RTS AND CTS PINS"
               : NULL;
}

/* ==================== addresses ==================== */
#define PAGE(ADDRESS, NAME, TOPIC_ID, RIGHTS, ...)                                                                     \
    {                                                                                                                  \
        .URI = ADDRESS, .PLACE = NAME, .GET = SETTINGS_PAGE_GET, .APPLY = SETTINGS_PAGE_APPLY,                         \
        .METHODS = DCN_PUT | DCN_DELETE, .MODULE = RIGHTS, .MORE = &(const SETTINGS_PAGE_t) {                          \
            .ID = TOPIC_ID, __VA_ARGS__                                                                                \
        }                                                                                                              \
    }

static const DCN_ROUTE_t ROUTES[] = {
    /* CHANGE 2026-12-30: a module for each page. REASON: Czarai: "IN ROLE AND ACCESS KEEP OPTION FOR ALL". */
    PAGE("/device", "DEVICE", SET_DEVICE, MODULE_DEVICE, .REFUSE = SETUP_MENU_REFUSE),
    /* CHANGE 2026-12-29: /display and /io-pins are gone, their values are in SETTINGS_TOPICS.c.
     * REASON: Czarai: configuration in the code. */
    PAGE("/slave-communication", "SLAVE_COMM", SET_SLAVE_COMM, MODULE_CONFIGURATION),
    PAGE("/logging", "LOGGING", SET_LOGGING, MODULE_LOGGING),
    PAGE("/clock", "CLOCK", SET_CLOCK, MODULE_CLOCK, .STATE = CLOCK_STATE),
    PAGE("/wifi", "WIFI", SET_WIFI, MODULE_WIFI, .STATE = WIFI_STATE),
    PAGE("/ethernet", "ETHERNET", SET_ETHERNET, MODULE_ETHERNET, .STATE = ETHERNET_STATE, .REFUSE = ETHERNET_REFUSE),
    PAGE("/communication", "COMMUNICATION", SET_COMMUNICATION, MODULE_COMMUNICATION, .STATE = COMMUNICATION_STATE),
    PAGE("/gsm", "GSM", SET_GSM, MODULE_GSM, .STATE = GSM_STATE),
    PAGE("/lora", "LORA", SET_LORA, MODULE_LORA, .STATE = LORA_STATE, .REFUSE = LORA_REFUSE),
    PAGE("/rs232", "RS232", SET_RS232, MODULE_RS232, .STATE = RS232_STATE, .REFUSE = RS232_REFUSE),
    PAGE("/rs485/1", "RS485_1", SET_RS485_1, MODULE_RS485, .STATE = RS485_1_STATE),
    PAGE("/rs485/2", "RS485_2", SET_RS485_2, MODULE_RS485, .STATE = RS485_2_STATE, .REFUSE = RS485_OTHER_REFUSE),
    PAGE("/rs485/3", "RS485_3", SET_RS485_3, MODULE_RS485, .STATE = RS485_3_STATE, .REFUSE = RS485_OTHER_REFUSE),
    PAGE("/rs485/4", "RS485_4", SET_RS485_4, MODULE_RS485, .STATE = RS485_4_STATE, .REFUSE = RS485_OTHER_REFUSE),
    PAGE("/mqtt", "MQTT", SET_MQTT, MODULE_MQTT, .STATE = MQTT_STATE),
    PAGE("/http", "HTTP", SET_HTTP, MODULE_HTTP, .STATE = HTTP_STATE),
    PAGE("/web-server", "WEB_SERVER", SET_WEB, MODULE_HTTP, .STATE = WEB_STATE, .REFUSE = WEB_REFUSE),
    PAGE("/update/settings", "UPDATE", SET_UPDATE, MODULE_UPDATE),
    PAGE("/cloud-server", "CLOUD_SERVER", SET_CLOUD, MODULE_CLOUD_SERVER, .STATE = CLOUD_STATE, .REFUSE = CLOUD_REFUSE),
    PAGE("/debug", "DEBUG", SET_DEBUG, MODULE_DEBUG),
    PAGE("/water", "WATER", SET_WATER, MODULE_WATER, .STATE = PUMP_STATE, .REFUSE = I2C_CLASH_REFUSE),
    PAGE("/alarms", "ALARMS", SET_ALARMS, MODULE_ALARMS, .STATE = ALARMS_STATE),
    /* The login page shows the name, colours and contact, so everybody may read them. */
    {.URI = "/branding",
     .PLACE = "BRANDING",
     .GET = SETTINGS_PAGE_GET,
     .APPLY = SETTINGS_PAGE_APPLY,
     .METHODS = DCN_PUT | DCN_DELETE,
     .ACCESS = ACCESS_PUBLIC_READ,
     .MODULE = MODULE_BRANDING,
     .MORE = &(const SETTINGS_PAGE_t){.ID = SET_BRANDING, .STATE = LOGO_STATE}},
    /* Everybody who may make a report needs them. */
    {.URI = "/report-settings",
     .PLACE = "REPORT",
     .GET = SETTINGS_PAGE_GET,
     .APPLY = SETTINGS_PAGE_APPLY,
     .METHODS = DCN_PUT | DCN_DELETE,
     .ACCESS = ACCESS_LOGIN_READ,
     .MODULE = MODULE_REPORT_HEADER,
     .MORE = &(const SETTINGS_PAGE_t){.ID = SET_REPORT, .STATE = LOGO_STATE}},
};

void SETTINGS_API_REGISTER(void) {
    DCN_API_REGISTER(ROUTES, COUNT_OF(ROUTES));
}

bool SETTINGS_API_MAY(const AUTH_CONTEXT_t *U, SETTINGS_ID_t ID, uint8_t RIGHT) {
    bool YES = U->ROLE == ROLE_MASTER_ADMIN; // also topics without a page
    for (size_t i = 0; !YES && i < COUNT_OF(ROUTES); i++) {
        const SETTINGS_PAGE_t *P = ROUTES[i].MORE;
        YES = P->ID == ID && USER_MAY(U, ROUTES[i].MODULE, RIGHT);
    }
    return YES;
}

/* ==================== new values for the modules ==================== */
static void DEBUG_USE(void) {
    static const char LETTERS[] = "EWIDV";
    DEBUG_SET_t S;
    SETTINGS_GET(SET_DEBUG, &S);
    UART_DEBUG = S.UART_DEBUG;
    HTTP_SERVER_DEBUG = S.HTTP_SERVER_DEBUG;
    MQTT_DEBUG = S.MQTT_DEBUG;
    REPORT_DEBUG = S.REPORT_DEBUG;
    HEAP_DEBUG = S.HEAP_DEBUG;
    SYSTEM_DEBUG = S.SYSTEM_DEBUG;
    WDT_DEBUG = S.WDT_DEBUG;
    MDNS_DEBUG = S.MDNS_DEBUG;
    PROFILE_DEBUG = S.PROFILE_DEBUG;
    SOFT_ALARM_DEBUG = S.SOFT_ALARM_DEBUG;
    DATE_TIME_DEBUG = S.DATE_TIME_DEBUG;
    TCA_DEBUG = S.TCA_DEBUG;
    MODBUS_DEBUG = S.MODBUS_DEBUG;
    REMOTE_DEBUG_SET(S.ENABLED, LETTERS[S.LEVEL % (sizeof(LETTERS) - 1)]);
}

/* The start calls it before the clock chip is read, then there is no valid time and no network yet. */
static void CLOCK_USE(void) {
    CLOCK_SET_t S;
    SETTINGS_GET(SET_CLOCK, &S);
    setenv("TZ", TIME_ZONE_TEXT(S.TIME_ZONE), 1);
    tzset();
    CLOCK_CHIP_WRITE();
    CLOCK_NTP_USE();
}

/* A busy port is tried again: the event comes back at the end of the list. */
static void SERIAL_USE(int32_t ID) {
    esp_err_t r = UART_SETTINGS_USE(ID);
    if (r == ESP_OK) {
        return;
    }
    ACTIVITY_LOGF("ERROR", "SYSTEM", "%s: new settings not used: %s", SETTINGS_TOPIC(ID)->NAME, esp_err_to_name(r));
    if (r == ESP_ERR_TIMEOUT && main_event_handle != NULL) {
        esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SETTINGS_CHANGED, &ID, sizeof(ID), 0);
    }
}

void SETTINGS_USE(SETTINGS_ID_t ID) {
    switch (ID) {
    case SET_DEVICE:
        DEVICES_OPERATION_USE();
        DEVICE_LOGGER_USE();
        break;
    case SET_LOGGING:
        DEVICE_LOGGER_USE();
        break;
    case SET_SLAVE_COMM:
        DEVICES_COMM_USE();
        break;
    case SET_CLOCK:
        CLOCK_USE();
        break;
    case SET_WIFI:
        WIFI_SETTINGS_USE();
        break;
    case SET_ETHERNET:
        vTaskDelay(pdMS_TO_TICKS(500)); // the browser gets its answer first
        ETHERNET_SETTINGS_USE();
        break;
    case SET_COMMUNICATION:
    case SET_GSM:
    case SET_LORA:
    case SET_MQTT:
        COMM_RELOAD();
        break;
    case SET_WEB:
        WEB_SERVER_AGAIN();
        break;
    case SET_RS232:
    case SET_RS485_1:
    case SET_RS485_2:
    case SET_RS485_3:
    case SET_RS485_4:
        SERIAL_USE(ID);
        break;
    case SET_DEBUG:
        DEBUG_USE();
        break;
    default: // read by the module when it needs them, or after a restart
        break;
    }
}
