/*
 * FCC_NETWORK.c - see FCC_NETWORK.h
 */
#include "FCC_NETWORK.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <nvs.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mbedtls/pk.h"
#include "mbedtls/x509_crt.h"
#include "cJSON.h"
#include "CLOUD_HTTP.h"
#include "COMM_MANAGER.h"
#include "GPIO_CONFIGURATION.h"
#include "I2C_CONFIGURATION.h"
#include "SD_CARD.h"
#include <nvs.h>
#include <stddef.h>
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DISPENSER_FCC.h"
#include "FCC_API.h"
#include "JSON_HELPER.h"
#include "UART_CONFIGURATION.h"

#define NS "FCC_NET"
#define CERT_MAX 6000

typedef struct {
    bool     ENABLED, DHCP;
    char     STATIC_IP[16], SUBNET_MASK[16], GATEWAY_IP[16], DNS_1[16], DNS_2[16], HOST_NAME[32];
} ETH_SETTINGS_t;

typedef struct {
    bool     ENABLED, FLOW_CONTROL;
    uint8_t  USED_FOR, DATA_BITS, PARITY, STOP_BITS, MAX_RETRY;
    uint16_t DEVICE_ADDRESS;
    uint32_t BAUD_RATE, RESPONSE_TIMEOUT_MS, POLLING_INTERVAL_MS;
    char     PROTOCOL[20];
} PORT_SETTINGS_t;
enum { USE_UNUSED, USE_DISPENSER, USE_TANK_PROBE, USE_PRINTER, USE_MODBUS, USE_POS, USE_COUNT };
enum { PORTS = 5, PORT_RS232 = 0, PORT_RS485_1 = 1 };
static const char *const PORT_NAMES[PORTS] = {"RS232", "RS485_1", "RS485_2", "RS485_3", "RS485_4"};
static const char *const USES[] = {"UNUSED", "DISPENSER", "TANK_PROBE", "PRINTER", "MODBUS_DEVICE", "POS"};
static const char *const PARITIES[] = {"NONE", "EVEN", "ODD"};
static const char *const COMM_NAMES[] = {"AUTO", "WIFI", "GSM", "LORA"};
static const char *const TRANSPORTS[] = {"TCP", "TLS", "WS", "WSS"};
static const char *const AUTHS[] = {"NONE", "BASIC", "BEARER"};
static const char *const CERT_NAMES[CERT_COUNT] = {"HTTP_CA", "HTTP_CLIENT_CERT", "HTTP_CLIENT_KEY", "MQTT_CA", "MQTT_CLIENT_CERT", "MQTT_CLIENT_KEY"};

static SemaphoreHandle_t LOCK;
/* The standard values, used until something is saved. */
static const COMM_SETTINGS_t COMM_STANDARD = {.TYPE = COMM_AUTO, .GSM_BAUD_RATE = 115200, .LORA_BAUD_RATE = 9600, .FALLBACK_AFTER_S = 60, .GSM_TX_PIN = 1, .GSM_RX_PIN = 2, .GSM_POWER_PIN = -1, .GSM_RESET_PIN = -1};       // 1 and 2: the RS232 port in the ESP32-S3 pin list
static const MQTT_SETTINGS_t MQ_STANDARD = {.CLEAN_SESSION = true, .VERIFY_SERVER = true, .TRANSPORT = MQTT_TLS, .QOS = 1, .PORT = 8883, .KEEP_ALIVE_S = 60, .PUBLISH_INTERVAL_S = 10, .BASE_TOPIC = "czar/001"};
static const HTTP_SETTINGS_t HT_STANDARD = {.VERIFY_SERVER = true, .MAX_RETRY = 3, .METHOD = "POST", .TIMEOUT_MS = 10000, .SYNC_INTERVAL_S = 60};
static const ETH_SETTINGS_t ETH_STANDARD = {.DHCP = true};
static PORT_SETTINGS_t PORT_STANDARD(int i){
    bool MAIN = i == PORT_RS485_1;                         // the port with the dispensers
    return (PORT_SETTINGS_t){.ENABLED = MAIN, .USED_FOR = MAIN ? USE_DISPENSER : USE_UNUSED, .DATA_BITS = 8, .STOP_BITS = 1, .MAX_RETRY = 3, .DEVICE_ADDRESS = 1, .BAUD_RATE = MAIN ? 115200 : 9600, .RESPONSE_TIMEOUT_MS = 1000, .POLLING_INTERVAL_MS = 1000};
}
/* The values in use. */
static COMM_SETTINGS_t COMM;
static MQTT_SETTINGS_t MQ;
static HTTP_SETTINGS_t HT;
static ETH_SETTINGS_t ETH;
static PORT_SETTINGS_t PORT[PORTS];

static void TAKE(void){ if (LOCK) xSemaphoreTake(LOCK, portMAX_DELAY); }
static void GIVE(void){ if (LOCK) xSemaphoreGive(LOCK); }

/* A blob with its size in front of the key, so a changed structure is not misread. */
static void LOAD(const char *KEY, void *P, size_t N){
    void *B = malloc(N);
    if (B && READ_BLOB_TO_NVS(NS, KEY, B, N) == ESP_OK) memcpy(P, B, N);
    free(B);
}

/* Settings stored before the pins and LoRa were added are shorter; the new fields then keep their standard values. */
static void COMM_LOAD(void){
    const size_t OLD = offsetof(COMM_SETTINGS_t, GSM_TX_PIN);
    size_t N = 0;
    nvs_handle_t H;
    COMM.LORA = LORA_STANDARD;
    if (nvs_open(NS, NVS_READONLY, &H) != ESP_OK) return;
    if (nvs_get_blob(H, "COMM", NULL, &N) != ESP_OK) N = 0;
    nvs_close(H);
    if (N == sizeof(COMM) || N == OLD) LOAD("COMM", &COMM, N);
}

void COMM_SETTINGS(COMM_SETTINGS_t *O){ TAKE(); *O = COMM; GIVE(); }
void HTTP_SETTINGS(HTTP_SETTINGS_t *O){ TAKE(); *O = HT; GIVE(); }
static void CLIENT_NAME(MQTT_SETTINGS_t *O);
void MQTT_SETTINGS(MQTT_SETTINGS_t *O){
    TAKE(); *O = MQ; GIVE();
    CLIENT_NAME(O);
}
static void CLIENT_NAME(MQTT_SETTINGS_t *O){
    uint8_t M[6] = {0};
    esp_read_mac(M, ESP_MAC_WIFI_STA);
    if (!O->CLIENT_ID[0]) snprintf(O->CLIENT_ID, sizeof(O->CLIENT_ID), "FCC_%02X%02X%02X%02X%02X%02X", M[0], M[1], M[2], M[3], M[4], M[5]);
}

static uart_parity_t PARITY(uint8_t P){ return P == 1 ? UART_PARITY_EVEN : P == 2 ? UART_PARITY_ODD : UART_PARITY_DISABLE; }
static esp_err_t PORT_APPLY(int i){
    if (i != PORT_RS485_1) return ESP_OK;
    const PORT_SETTINGS_t *P = &PORT[i];
    RS485_BUS_SETTINGS_t S = {.BAUD_RATE = P->BAUD_RATE, .PARITY = PARITY(P->PARITY), .STOP_BITS = P->STOP_BITS == 2 ? UART_STOP_BITS_2 : UART_STOP_BITS_1, .DATA_BITS = P->DATA_BITS == 7 ? UART_DATA_7_BITS : UART_DATA_8_BITS};
    return UART_RS485_DISPENSER_SET(&S);
}

void FCC_NETWORK_LOAD(void){
    if (!LOCK) LOCK = xSemaphoreCreateMutex();
    COMM = COMM_STANDARD; MQ = MQ_STANDARD; HT = HT_STANDARD; ETH = ETH_STANDARD;
    for (int i = 0; i < PORTS; i++) PORT[i] = PORT_STANDARD(i);
    COMM_LOAD();
    LOAD("MQTT", &MQ, sizeof(MQ)); LOAD("HTTP", &HT, sizeof(HT)); LOAD("ETH", &ETH, sizeof(ETH)); LOAD("PORTS", PORT, sizeof(PORT));
    PORT_APPLY(PORT_RS485_1);
}

/* ==================== reading JSON ==================== */
/* Reads field after field. After the first wrong one the rest is skipped and WHY has the reason. */
typedef struct { const cJSON *O; bool BAD; JSON_WHY_t WHY; } IN_t;
static void NO(IN_t *I, const char *REASON){ if (!I->BAD){ I->BAD = true; strlcpy(I->WHY.TEXT, REASON, sizeof(I->WHY.TEXT)); } }
static void T_(IN_t *I, const char *K, char *OUT, size_t N, JSON_RULE_t RULE){ if (!I->BAD) I->BAD = !JSON_FIELD_RULE(I->O, K, OUT, N, false, RULE, &I->WHY); }
static void B_(IN_t *I, const char *K, bool *OUT){ if (!I->BAD) I->BAD = !JSON_FIELD_BOOL(I->O, K, OUT, &I->WHY); }
static uint32_t N_(IN_t *I, const char *K, uint32_t OLD, uint32_t MIN_V, uint32_t MAX_V){
    if (!I->BAD) I->BAD = !JSON_FIELD_U32(I->O, K, MIN_V, MAX_V, false, &OLD, &I->WHY);
    return OLD;
}
static int I_(IN_t *I, const char *K, int OLD, int MIN_V, int MAX_V){
    if (!I->BAD) I->BAD = !JSON_FIELD_INT(I->O, K, MIN_V, MAX_V, false, &OLD, &I->WHY);
    return OLD;
}
static uint8_t E_(IN_t *I, const char *K, uint8_t OLD, const char *const *LIST, int COUNT){
    int V = OLD;
    if (!I->BAD) I->BAD = !JSON_FIELD_CHOICE(I->O, K, LIST, COUNT, &V, &I->WHY);
    return V;
}
#define TEXT_IN(S, F, RULE) T_(&I, #F, (S).F, sizeof((S).F), RULE)
#define COUNT_OF(X) (sizeof(X) / sizeof((X)[0]))

/* Common end of all pages. KEY is the name in the flash. */
static esp_err_t PAGE(httpd_req_t *req, cJSON *R, const char *KEY, bool STANDARD){ return FCC_API_SETTINGS(req, R, !STANDARD && NVS_SAVED(NS, KEY)); }

/* Common end of all changes: the flash first, then the running copy. */
static esp_err_t FINISH(cJSON *R, const IN_t *I, const char *KEY, void *LIVE, const void *NEW, size_t N, char *MSG, size_t SIZE){
    esp_err_t r = ESP_ERR_INVALID_ARG;
    if (!cJSON_IsObject(I->O)) strlcpy(MSG, R ? "THE SETTINGS ARE MISSING IN THE REQUEST" : "THE REQUEST IS NOT VALID JSON", SIZE);
    else if (I->BAD) strlcpy(MSG, I->WHY.TEXT, SIZE);
    else if ((r = STORE_BLOB_TO_NVS(NS, KEY, NEW, N)) == ESP_OK){ TAKE(); memcpy(LIVE, NEW, N); GIVE(); strlcpy(MSG, "SAVED", SIZE); }
    cJSON_Delete(R);
    return r;
}

/* ==================== communication type ==================== */
/*
 * May the GSM module use this pin? Not free on an ESP32-S3 with 16 MB flash and 8 MB PSRAM: 22 to 25 do not
 * exist, 26 to 37 flash and PSRAM, 19 and 20 USB, 43 and 44 log and flashing, 0, 3, 45 and 46 decide how the chip starts.
 */
static bool PIN_FREE(int P){
    static const int8_t USED[] = {RS485_TXD_PIN, RS485_RXD_PIN, RS485_DE_PIN, I2C_MASTER_SDA, I2C_MASTER_SCL, PIN_NUM_MISO, PIN_NUM_MOSI, PIN_NUM_CLK, PIN_NUM_CS, RS485_RE_PIN, RS232_DTR_PIN, LED_OUTPUT_BOOT};
    if (P < 1 || P > 48 || P == 3 || (P >= 19 && P <= 20) || (P >= 22 && P <= 37) || (P >= 43 && P <= 46)) return false;
    for (size_t i = 0; i < COUNT_OF(USED); i++) if (USED[i] == P) return false;
    return true;
}

static void PINS_IN(IN_t *I, COMM_SETTINGS_t *S){
    static const char *const K[] = {"GSM_TX_PIN", "GSM_RX_PIN", "GSM_POWER_PIN", "GSM_RESET_PIN"};
    int8_t *P[] = {&S->GSM_TX_PIN, &S->GSM_RX_PIN, &S->GSM_POWER_PIN, &S->GSM_RESET_PIN};
    char T[96];
    for (int i = 0; i < 4; i++){
        *P[i] = I_(I, K[i], *P[i], i < 2 ? 1 : -1, 48);
        if (*P[i] >= 0 && !PIN_FREE(*P[i])){ snprintf(T, sizeof(T), "%s MUST NOT BE %d, THAT PIN IS USED OR DOES NOT EXIST", K[i], *P[i]); NO(I, T); }
        for (int k = 0; k < i; k++) if (*P[i] >= 0 && *P[i] == *P[k]){ snprintf(T, sizeof(T), "%s MUST NOT BE THE SAME AS %s", K[i], K[k]); NO(I, T); }
    }
}

static void LORA_IN(IN_t *I, LORA_SETTINGS_t *L){
    char KEY[33] = "";
    L->RANGE = E_(I, "LORA_RANGE", L->RANGE, LORA_RANGE_NAMES, LORA_RANGES);
    L->FREQUENCY_KHZ = N_(I, "LORA_FREQUENCY_KHZ", L->FREQUENCY_KHZ, 410000, 928000);
    L->SPREADING_FACTOR = N_(I, "LORA_SPREADING_FACTOR", L->SPREADING_FACTOR, 7, 12);
    L->BANDWIDTH_KHZ = N_(I, "LORA_BANDWIDTH_KHZ", L->BANDWIDTH_KHZ, 125, 500);
    L->CODING_RATE = N_(I, "LORA_CODING_RATE", L->CODING_RATE, 5, 8);
    L->POWER_DBM = I_(I, "LORA_POWER_DBM", L->POWER_DBM, 2, 30);
    L->NETWORK_ID = N_(I, "LORA_NETWORK_ID", L->NETWORK_ID, 1, 65534);
    L->DEVICE_ID = N_(I, "LORA_DEVICE_ID", L->DEVICE_ID, 1, 65534);
    L->GATEWAY_ID = N_(I, "LORA_GATEWAY_ID", L->GATEWAY_ID, 1, 65534);
    L->SEND_INTERVAL_S = N_(I, "LORA_SEND_INTERVAL_S", L->SEND_INTERVAL_S, 30, 43200);
    if (L->BANDWIDTH_KHZ != 125 && L->BANDWIDTH_KHZ != 250 && L->BANDWIDTH_KHZ != 500) NO(I, "LORA_BANDWIDTH_KHZ MUST BE 125 OR 250 OR 500");
    if (L->DEVICE_ID == L->GATEWAY_ID) NO(I, "LORA_DEVICE_ID MUST NOT BE THE SAME AS LORA_GATEWAY_ID");
    T_(I, "LORA_KEY", KEY, sizeof(KEY), RULE_CODE);
    if (!I->BAD && KEY[0]){
        if (strlen(KEY) != 32 || strspn(KEY, "0123456789abcdefABCDEF") != 32){ NO(I, "LORA_KEY MUST BE 32 CHARACTERS FROM 0 TO 9 AND A TO F"); return; }
        for (int i = 0; i < 16; i++){ char B[3] = {KEY[2 * i], KEY[2 * i + 1], 0}; L->KEY[i] = strtoul(B, NULL, 16); }
        L->KEY_SET = true;
    }
    LORA_RANGE_USE(L);
}

static void PINS_AND_LORA_OUT(cJSON *O, const COMM_SETTINGS_t *S){
    const LORA_SETTINGS_t *L = &S->LORA;
    cJSON_AddNumberToObject(O, "GSM_TX_PIN", S->GSM_TX_PIN);
    cJSON_AddNumberToObject(O, "GSM_RX_PIN", S->GSM_RX_PIN);
    cJSON_AddNumberToObject(O, "GSM_POWER_PIN", S->GSM_POWER_PIN);
    cJSON_AddNumberToObject(O, "GSM_RESET_PIN", S->GSM_RESET_PIN);
    cJSON *A = cJSON_AddArrayToObject(O, "GSM_PIN_OPTIONS");
    for (int P = 1; P <= 48; P++) if (PIN_FREE(P)) cJSON_AddItemToArray(A, cJSON_CreateNumber(P));
    cJSON_AddBoolToObject(O, "LORA_SUPPORTED", LORA_RADIO() != NULL);          // false: no module added yet
    cJSON_AddStringToObject(O, "LORA_RANGE", LORA_RANGE_NAMES[L->RANGE % LORA_RANGES]);
    cJSON_AddNumberToObject(O, "LORA_FREQUENCY_KHZ", L->FREQUENCY_KHZ);
    cJSON_AddNumberToObject(O, "LORA_SPREADING_FACTOR", L->SPREADING_FACTOR);
    cJSON_AddNumberToObject(O, "LORA_BANDWIDTH_KHZ", L->BANDWIDTH_KHZ);
    cJSON_AddNumberToObject(O, "LORA_CODING_RATE", L->CODING_RATE);
    cJSON_AddNumberToObject(O, "LORA_POWER_DBM", L->POWER_DBM);
    cJSON_AddNumberToObject(O, "LORA_NETWORK_ID", L->NETWORK_ID);
    cJSON_AddNumberToObject(O, "LORA_DEVICE_ID", L->DEVICE_ID);
    cJSON_AddNumberToObject(O, "LORA_GATEWAY_ID", L->GATEWAY_ID);
    cJSON_AddNumberToObject(O, "LORA_SEND_INTERVAL_S", L->SEND_INTERVAL_S);
    cJSON_AddBoolToObject(O, "LORA_KEY_SET", L->KEY_SET);
    cJSON_AddNumberToObject(O, "LORA_FRAME_BYTES", LORA_FRAME_SIZE(L));        // information: longest frame and its time on the air
    cJSON_AddNumberToObject(O, "LORA_FRAME_MS", LORA_FRAME_MS(L));
}
static esp_err_t COMM_GET(httpd_req_t *req){
    bool STANDARD = FCC_API_DEFAULTS(req);
    COMM_SETTINGS_t S; COMM_SETTINGS(&S);
    COMM_STATUS_t T; COMM_STATUS(&T);
    if (STANDARD){ S = COMM_STANDARD; S.LORA = LORA_STANDARD; }
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "COMMUNICATION"), *L;
    cJSON_AddStringToObject(O, "TYPE", COMM_NAMES[S.TYPE]);
    cJSON_AddNumberToObject(O, "FALLBACK_AFTER_S", S.FALLBACK_AFTER_S);
    cJSON_AddBoolToObject(O, "GSM_ENABLED", S.GSM_ENABLED);
    cJSON_AddStringToObject(O, "GSM_APN", S.GSM_APN);
    cJSON_AddStringToObject(O, "GSM_USER", S.GSM_USER);
    cJSON_AddBoolToObject(O, "GSM_SECRET_SET", S.GSM_SECRET[0] != '\0');
    cJSON_AddBoolToObject(O, "GSM_PIN_SET", S.GSM_PIN[0] != '\0');
    cJSON_AddNumberToObject(O, "GSM_BAUD_RATE", S.GSM_BAUD_RATE);
    cJSON_AddBoolToObject(O, "LORA_ENABLED", S.LORA_ENABLED);
    cJSON_AddNumberToObject(O, "LORA_BAUD_RATE", S.LORA_BAUD_RATE);
    PINS_AND_LORA_OUT(O, &S);
    if (T.ACTIVE) cJSON_AddStringToObject(O, "ACTIVE", COMM_NAMES[T.ACTIVE]); else cJSON_AddNullToObject(O, "ACTIVE");
    L = cJSON_AddArrayToObject(O, "LINKS");
    for (int i = COMM_WIFI; i < COMM_TYPE_COUNT; i++){
        cJSON *X = cJSON_CreateObject();
        cJSON_AddStringToObject(X, "TYPE", COMM_NAMES[i]);
        cJSON_AddBoolToObject(X, "CONNECTED", T.LINK[i].CONNECTED);
        cJSON_AddStringToObject(X, "STATUS", T.LINK[i].TEXT);
        cJSON_AddItemToArray(L, X);
    }
    return PAGE(req, R, "COMM", STANDARD);
}

static esp_err_t COMM_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    cJSON *R = cJSON_Parse(C->BODY);
    IN_t I = {cJSON_GetObjectItem(R, "COMMUNICATION")};
    COMM_SETTINGS_t S; COMM_SETTINGS(&S);
    S.TYPE = E_(&I, "TYPE", S.TYPE, COMM_NAMES, COMM_TYPE_COUNT);
    S.FALLBACK_AFTER_S = N_(&I, "FALLBACK_AFTER_S", S.FALLBACK_AFTER_S, 10, 3600);
    B_(&I, "GSM_ENABLED", &S.GSM_ENABLED); B_(&I, "LORA_ENABLED", &S.LORA_ENABLED);
    TEXT_IN(S, GSM_APN, RULE_HOST); TEXT_IN(S, GSM_USER, RULE_NO_QUOTES); TEXT_IN(S, GSM_SECRET, RULE_NO_QUOTES); TEXT_IN(S, GSM_PIN, RULE_DIGITS);      // they go into AT commands
    if (S.GSM_PIN[0] && strlen(S.GSM_PIN) < 4) NO(&I, "GSM_PIN MUST BE 4 TO 8 DIGITS");
    S.GSM_BAUD_RATE = N_(&I, "GSM_BAUD_RATE", S.GSM_BAUD_RATE, 9600, 921600);
    S.LORA_BAUD_RATE = N_(&I, "LORA_BAUD_RATE", S.LORA_BAUD_RATE, 1200, 115200);
    PINS_IN(&I, &S);
    LORA_IN(&I, &S.LORA);
    if (S.TYPE == COMM_LORA && !S.LORA_ENABLED) NO(&I, "LORA_ENABLED MUST BE TRUE FOR TYPE LORA");
    if (S.TYPE == COMM_GSM && !S.GSM_ENABLED) NO(&I, "GSM_ENABLED MUST BE TRUE FOR TYPE GSM");
    if (!I.BAD && S.LORA_ENABLED && !LORA_RADIO()){ cJSON_Delete(R); strlcpy(MSG, "LORA MODULE IS NOT ADDED YET. ITS SETTINGS CAN BE SAVED WHILE LORA IS OFF", N); return ESP_ERR_NOT_SUPPORTED; }     // see COMM_LORA.h
    if (S.LORA_ENABLED && !S.LORA.KEY_SET) NO(&I, "LORA_KEY IS MISSING");
    if ((S.GSM_ENABLED || S.LORA_ENABLED) && PORT[PORT_RS232].ENABLED && PORT[PORT_RS232].USED_FOR != USE_UNUSED) NO(&I, "THE RS232 PORT IS USED FOR ANOTHER DEVICE, SWITCH THAT OFF FIRST");
    esp_err_t r = FINISH(R, &I, "COMM", &COMM, &S, sizeof(S), MSG, N);
    if (r == ESP_OK) COMM_RELOAD();
    return r;
}

/* ==================== MQTT ==================== */
static esp_err_t MQTT_GET(httpd_req_t *req){
    bool STANDARD = FCC_API_DEFAULTS(req);
    MQTT_SETTINGS_t S; MQTT_SETTINGS(&S);
    if (STANDARD){ S = MQ_STANDARD; CLIENT_NAME(&S); }
    COMM_STATUS_t T; COMM_STATUS(&T);
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "MQTT_CONFIGURATION");
    cJSON_AddBoolToObject(O, "ENABLED", S.ENABLED);
    cJSON_AddStringToObject(O, "HOST", S.HOST);
    cJSON_AddNumberToObject(O, "PORT", S.PORT);
    cJSON_AddStringToObject(O, "TRANSPORT", TRANSPORTS[S.TRANSPORT & 3]);
    cJSON_AddStringToObject(O, "CLIENT_ID", S.CLIENT_ID);
    cJSON_AddStringToObject(O, "USER_NAME", S.USER_NAME);
    cJSON_AddBoolToObject(O, "SECRET_SET", S.SECRET[0] != '\0');
    cJSON_AddStringToObject(O, "BASE_TOPIC", S.BASE_TOPIC);
    cJSON_AddNumberToObject(O, "QOS", S.QOS);
    cJSON_AddBoolToObject(O, "RETAIN", S.RETAIN);
    cJSON_AddNumberToObject(O, "KEEP_ALIVE_S", S.KEEP_ALIVE_S);
    cJSON_AddBoolToObject(O, "CLEAN_SESSION", S.CLEAN_SESSION);
    cJSON_AddNumberToObject(O, "PUBLISH_INTERVAL_S", S.PUBLISH_INTERVAL_S);
    cJSON_AddBoolToObject(O, "VERIFY_SERVER", S.VERIFY_SERVER);
    cJSON_AddStringToObject(O, "STATUS", T.LINK[COMM_WIFI].TEXT);
    if (T.LAST_CONNECTED) cJSON_AddNumberToObject(O, "LAST_CONNECTED", T.LAST_CONNECTED); else cJSON_AddNullToObject(O, "LAST_CONNECTED");
    cJSON_AddStringToObject(O, "LAST_ERROR", T.LAST_ERROR);
    return PAGE(req, R, "MQTT", STANDARD);
}

static esp_err_t MQTT_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    cJSON *R = cJSON_Parse(C->BODY);
    IN_t I = {cJSON_GetObjectItem(R, "MQTT_CONFIGURATION")};
    MQTT_SETTINGS_t S;
    TAKE(); S = MQ; GIVE();
    B_(&I, "ENABLED", &S.ENABLED); B_(&I, "RETAIN", &S.RETAIN); B_(&I, "CLEAN_SESSION", &S.CLEAN_SESSION); B_(&I, "VERIFY_SERVER", &S.VERIFY_SERVER);
    TEXT_IN(S, HOST, RULE_HOST); TEXT_IN(S, CLIENT_ID, RULE_HOST); TEXT_IN(S, USER_NAME, RULE_NO_QUOTES); TEXT_IN(S, SECRET, RULE_NO_QUOTES); TEXT_IN(S, BASE_TOPIC, RULE_NO_QUOTES);
    S.TRANSPORT = E_(&I, "TRANSPORT", S.TRANSPORT, TRANSPORTS, 4);
    S.PORT = N_(&I, "PORT", S.PORT, 1, 65535);
    S.QOS = N_(&I, "QOS", S.QOS, 0, 1);                       // GSM module and router work with 0 and 1
    S.KEEP_ALIVE_S = N_(&I, "KEEP_ALIVE_S", S.KEEP_ALIVE_S, 10, 3600);
    S.PUBLISH_INTERVAL_S = N_(&I, "PUBLISH_INTERVAL_S", S.PUBLISH_INTERVAL_S, 1, 3600);
    size_t L = strlen(S.BASE_TOPIC);
    while (L && S.BASE_TOPIC[L - 1] == '/') S.BASE_TOPIC[--L] = '\0';
    if (!L) NO(&I, "BASE_TOPIC IS MISSING");
    if (strpbrk(S.BASE_TOPIC, "#+ ")) NO(&I, "BASE_TOPIC MAY ONLY HAVE CHARACTERS OTHER THAN # + AND SPACE");
    if (S.ENABLED && !S.HOST[0]) NO(&I, "HOST IS MISSING");
    esp_err_t r = FINISH(R, &I, "MQTT", &MQ, &S, sizeof(S), MSG, N);
    if (r == ESP_OK) COMM_RELOAD();
    return r;
}

/* ==================== HTTP ==================== */
static esp_err_t HTTP_GET_(httpd_req_t *req){
    HTTP_SETTINGS_t *S = malloc(sizeof(*S));
    if (!S) return FCC_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    bool STANDARD = FCC_API_DEFAULTS(req);
    if (STANDARD) *S = HT_STANDARD; else HTTP_SETTINGS(S);
    CLOUD_HTTP_STATUS_t T; CLOUD_HTTP_STATUS(&T);
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "HTTP_CONFIGURATION");
    cJSON_AddBoolToObject(O, "ENABLED", S->ENABLED);
    cJSON_AddStringToObject(O, "SERVER_URL", S->SERVER_URL);
    cJSON_AddStringToObject(O, "METHOD", S->METHOD);
    cJSON_AddStringToObject(O, "AUTH_TYPE", AUTHS[S->AUTH_TYPE % 3]);
    cJSON_AddStringToObject(O, "USER_NAME", S->USER_NAME);
    cJSON_AddBoolToObject(O, "SECRET_SET", S->SECRET[0] != '\0');
    cJSON_AddNumberToObject(O, "TIMEOUT_MS", S->TIMEOUT_MS);
    cJSON_AddNumberToObject(O, "SYNC_INTERVAL_S", S->SYNC_INTERVAL_S);
    cJSON_AddNumberToObject(O, "MAX_RETRY", S->MAX_RETRY);
    cJSON_AddBoolToObject(O, "VERIFY_SERVER", S->VERIFY_SERVER);
    cJSON_AddStringToObject(O, "STATUS", T.TEXT);
    if (T.LAST_SYNC) cJSON_AddNumberToObject(O, "LAST_SYNC", T.LAST_SYNC); else cJSON_AddNullToObject(O, "LAST_SYNC");
    cJSON_AddStringToObject(O, "LAST_ERROR", T.LAST_ERROR);
    free(S);
    return PAGE(req, R, "HTTP", STANDARD);
}

static esp_err_t HTTP_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    cJSON *R = cJSON_Parse(C->BODY);
    IN_t I = {cJSON_GetObjectItem(R, "HTTP_CONFIGURATION")};
    HTTP_SETTINGS_t S; HTTP_SETTINGS(&S);
    B_(&I, "ENABLED", &S.ENABLED); B_(&I, "VERIFY_SERVER", &S.VERIFY_SERVER);
    TEXT_IN(S, SERVER_URL, RULE_NO_QUOTES); TEXT_IN(S, METHOD, RULE_CODE); TEXT_IN(S, USER_NAME, RULE_ANY); TEXT_IN(S, SECRET, RULE_ANY);
    S.AUTH_TYPE = E_(&I, "AUTH_TYPE", S.AUTH_TYPE, AUTHS, 3);
    S.TIMEOUT_MS = N_(&I, "TIMEOUT_MS", S.TIMEOUT_MS, 1000, 60000);
    S.SYNC_INTERVAL_S = N_(&I, "SYNC_INTERVAL_S", S.SYNC_INTERVAL_S, 5, 86400);
    S.MAX_RETRY = N_(&I, "MAX_RETRY", S.MAX_RETRY, 0, 10);
    if (strcmp(S.METHOD, "POST") != 0 && strcmp(S.METHOD, "PUT") != 0) NO(&I, "METHOD MUST BE POST OR PUT");
    if (S.SERVER_URL[0] && ((strncmp(S.SERVER_URL, "http://", 7) != 0 && strncmp(S.SERVER_URL, "https://", 8) != 0) || strchr(S.SERVER_URL, ' '))) NO(&I, "SERVER_URL MUST BE AN ADDRESS LIKE https://server.com/api");
    if (S.ENABLED && !S.SERVER_URL[0]) NO(&I, "SERVER_URL IS MISSING");
    return FINISH(R, &I, "HTTP", &HT, &S, sizeof(S), MSG, N);
}

/* ==================== Ethernet ==================== */
static esp_err_t ETH_GET(httpd_req_t *req){
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "ETHERNET_CONFIGURATION");
    bool STANDARD = FCC_API_DEFAULTS(req);
    ETH_SETTINGS_t S; TAKE(); S = STANDARD ? ETH_STANDARD : ETH; GIVE();
    cJSON_AddBoolToObject(O, "ENABLED", S.ENABLED);
    cJSON_AddStringToObject(O, "IP_MODE", S.DHCP ? "DHCP" : "STATIC");
    cJSON_AddStringToObject(O, "STATIC_IP", S.STATIC_IP);
    cJSON_AddStringToObject(O, "SUBNET_MASK", S.SUBNET_MASK);
    cJSON_AddStringToObject(O, "GATEWAY_IP", S.GATEWAY_IP);
    cJSON_AddStringToObject(O, "DNS_1", S.DNS_1);
    cJSON_AddStringToObject(O, "DNS_2", S.DNS_2);
    cJSON_AddStringToObject(O, "HOST_NAME", S.HOST_NAME);
    cJSON_AddBoolToObject(O, "LINK_UP", false);
    cJSON_AddNullToObject(O, "IP_ADDRESS"); cJSON_AddNullToObject(O, "MAC_ADDRESS"); cJSON_AddNullToObject(O, "SPEED_MBPS"); cJSON_AddNullToObject(O, "FULL_DUPLEX");
    cJSON_AddStringToObject(O, "CONTROLLER", "NONE");
    return PAGE(req, R, "ETH", STANDARD);
}

static esp_err_t ETH_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    static const char *const MODES[] = {"DHCP", "STATIC"};
    cJSON *R = cJSON_Parse(C->BODY);
    IN_t I = {cJSON_GetObjectItem(R, "ETHERNET_CONFIGURATION")};
    ETH_SETTINGS_t S; TAKE(); S = ETH; GIVE();
    B_(&I, "ENABLED", &S.ENABLED);
    S.DHCP = E_(&I, "IP_MODE", S.DHCP ? 0 : 1, MODES, 2) == 0;
    TEXT_IN(S, STATIC_IP, RULE_IP); TEXT_IN(S, SUBNET_MASK, RULE_IP); TEXT_IN(S, GATEWAY_IP, RULE_IP); TEXT_IN(S, DNS_1, RULE_IP); TEXT_IN(S, DNS_2, RULE_IP); TEXT_IN(S, HOST_NAME, RULE_CODE);
    if (!S.DHCP){
        if (!S.STATIC_IP[0]) NO(&I, "STATIC_IP IS MISSING");
        if (!S.SUBNET_MASK[0]) NO(&I, "SUBNET_MASK IS MISSING");
        if (!S.GATEWAY_IP[0]) NO(&I, "GATEWAY_IP IS MISSING");
    }
    if (S.ENABLED && !I.BAD && cJSON_IsObject(I.O)){ cJSON_Delete(R); strlcpy(MSG, "NO ETHERNET CONTROLLER IS FITTED", N); return ESP_ERR_NOT_SUPPORTED; }
    return FINISH(R, &I, "ETH", &ETH, &S, sizeof(S), MSG, N);
}

/* ==================== serial ports ==================== */
static esp_err_t UART_GET(httpd_req_t *req){
    cJSON *R = cJSON_CreateObject(), *A = cJSON_AddArrayToObject(cJSON_AddObjectToObject(R, "UART_CONFIGURATION"), "PORTS");
    bool STANDARD = FCC_API_DEFAULTS(req);
    COMM_SETTINGS_t CS; COMM_SETTINGS(&CS);
    for (int i = 0; i < PORTS; i++){
        PORT_SETTINGS_t P; TAKE(); P = STANDARD ? PORT_STANDARD(i) : PORT[i]; GIVE();
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "PORT", PORT_NAMES[i]);
        cJSON_AddBoolToObject(O, "ENABLED", P.ENABLED);
        cJSON_AddStringToObject(O, "USED_FOR", USES[P.USED_FOR % USE_COUNT]);
        cJSON_AddStringToObject(O, "PROTOCOL", P.PROTOCOL);
        cJSON_AddNumberToObject(O, "DEVICE_ADDRESS", P.DEVICE_ADDRESS);
        cJSON_AddNumberToObject(O, "BAUD_RATE", P.BAUD_RATE);
        cJSON_AddNumberToObject(O, "DATA_BITS", P.DATA_BITS);
        cJSON_AddStringToObject(O, "PARITY", PARITIES[P.PARITY % 3]);
        cJSON_AddNumberToObject(O, "STOP_BITS", P.STOP_BITS);
        if (i == PORT_RS232) cJSON_AddBoolToObject(O, "FLOW_CONTROL", P.FLOW_CONTROL);
        cJSON_AddNumberToObject(O, "RESPONSE_TIMEOUT_MS", P.RESPONSE_TIMEOUT_MS);
        cJSON_AddNumberToObject(O, "POLLING_INTERVAL_MS", P.POLLING_INTERVAL_MS);
        cJSON_AddNumberToObject(O, "MAX_RETRY", P.MAX_RETRY);
        const char *ST = i > PORT_RS485_1 ? "NOT FITTED" : i == PORT_RS485_1 ? (RS485_ENABLE_FLAG ? "RUNNING" : "NOT STARTED") : CS.GSM_ENABLED ? "USED BY GSM" : CS.LORA_ENABLED ? "USED BY LORA" : "NOT USED";
        cJSON_AddStringToObject(O, "STATUS", ST);
        if (i <= PORT_RS485_1){
            cJSON_AddNumberToObject(O, "TX_COUNT", UART_COUNT[i].TX);
            cJSON_AddNumberToObject(O, "RX_COUNT", UART_COUNT[i].RX);
            cJSON_AddNumberToObject(O, "ERROR_COUNT", UART_COUNT[i].ERRORS);
        } else { cJSON_AddNullToObject(O, "TX_COUNT"); cJSON_AddNullToObject(O, "RX_COUNT"); cJSON_AddNullToObject(O, "ERROR_COUNT"); }
        if (i <= PORT_RS485_1 && UART_COUNT[i].LAST_RX) cJSON_AddNumberToObject(O, "LAST_RX", UART_COUNT[i].LAST_RX); else cJSON_AddNullToObject(O, "LAST_RX");
        cJSON_AddItemToArray(A, O);
    }
    return PAGE(req, R, "PORTS", STANDARD);
}

static esp_err_t UART_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    cJSON *R = cJSON_Parse(C->BODY), *W = cJSON_GetObjectItem(R, "UART_CONFIGURATION");
    IN_t I = {cJSON_GetObjectItem(W ? W : R, "PORT")};
    int i = E_(&I, "PORT", PORTS, PORT_NAMES, PORTS);
    if (i >= PORTS || I.BAD){ cJSON_Delete(R); strlcpy(MSG, I.BAD ? I.WHY.TEXT : "PORT IS MISSING", N); return ESP_ERR_INVALID_ARG; }
    PORT_SETTINGS_t S[PORTS]; TAKE(); memcpy(S, PORT, sizeof(S)); GIVE();
    PORT_SETTINGS_t *P = &S[i], OLD = S[i];
    B_(&I, "ENABLED", &P->ENABLED);
    if (i == PORT_RS232) B_(&I, "FLOW_CONTROL", &P->FLOW_CONTROL);
    P->USED_FOR = E_(&I, "USED_FOR", P->USED_FOR, USES, USE_COUNT);
    P->PARITY = E_(&I, "PARITY", P->PARITY, PARITIES, 3);
    T_(&I, "PROTOCOL", P->PROTOCOL, sizeof(P->PROTOCOL), RULE_NAME);
    P->DEVICE_ADDRESS = N_(&I, "DEVICE_ADDRESS", P->DEVICE_ADDRESS, 0, 65535);
    P->BAUD_RATE = N_(&I, "BAUD_RATE", P->BAUD_RATE, 1200, 921600);
    P->DATA_BITS = N_(&I, "DATA_BITS", P->DATA_BITS, 7, 8);
    P->STOP_BITS = N_(&I, "STOP_BITS", P->STOP_BITS, 1, 2);
    P->RESPONSE_TIMEOUT_MS = N_(&I, "RESPONSE_TIMEOUT_MS", P->RESPONSE_TIMEOUT_MS, 50, 60000);
    P->POLLING_INTERVAL_MS = N_(&I, "POLLING_INTERVAL_MS", P->POLLING_INTERVAL_MS, 50, 3600000);
    P->MAX_RETRY = N_(&I, "MAX_RETRY", P->MAX_RETRY, 0, 10);
    COMM_SETTINGS_t CS; COMM_SETTINGS(&CS);
    if (!I.BAD && P->ENABLED && i > PORT_RS485_1){ cJSON_Delete(R); strlcpy(MSG, "THIS PORT IS NOT FITTED YET", N); return ESP_ERR_NOT_SUPPORTED; }
    if (i == PORT_RS232 && P->ENABLED && P->USED_FOR != USE_UNUSED && (CS.GSM_ENABLED || CS.LORA_ENABLED)) NO(&I, "THE RS232 PORT IS USED BY GSM OR LORA, SWITCH THAT OFF FIRST");
    esp_err_t r = FINISH(R, &I, "PORTS", PORT, S, sizeof(S), MSG, N);
    if (r == ESP_OK && (r = PORT_APPLY(i)) != ESP_OK){
        S[i] = OLD;
        TAKE(); PORT[i] = OLD; GIVE();
        STORE_BLOB_TO_NVS(NS, "PORTS", S, sizeof(S));
        strlcpy(MSG, "PORT BUSY, NOTHING CHANGED", N);
    }
    return r;
}

/* ==================== certificates ==================== */
static void CERT_KEY(FCC_CERT_t W, char K[8]){ snprintf(K, 8, "CERT_%d", (int)W); }          // NVS names have 15 characters at most

char *FCC_CERT_LOAD(FCC_CERT_t W){
    char K[8], *B = NULL;
    size_t N = 0;
    nvs_handle_t h;
    CERT_KEY(W, K);
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return NULL;
    if (nvs_get_blob(h, K, NULL, &N) == ESP_OK && N && N <= CERT_MAX + 1 && (B = malloc(N + 1))){
        if (nvs_get_blob(h, K, B, &N) == ESP_OK) B[N] = '\0'; else { free(B); B = NULL; }
    }
    nvs_close(h);
    return B;
}

static bool IS_KEY(int W){ return W == CERT_HTTP_KEY || W == CERT_MQTT_KEY; }
static int CERT_FROM(const char *QUERY){
    char V[24];
    if (FCC_API_QUERY(QUERY, "NAME", V, sizeof(V))) for (int i = 0; i < CERT_COUNT; i++) if (strcmp(V, CERT_NAMES[i]) == 0) return i;
    return -1;
}

static int RANDOM(void *C, unsigned char *O, size_t N){ (void)C; esp_fill_random(O, N); return 0; }

static esp_err_t CERT_GET(httpd_req_t *req){
    cJSON *R = cJSON_CreateObject(), *A = cJSON_AddArrayToObject(R, "CERTIFICATES");
    for (int i = 0; i < CERT_COUNT; i++){
        char *P = FCC_CERT_LOAD(i);
        cJSON *O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "NAME", CERT_NAMES[i]);
        cJSON_AddBoolToObject(O, "SET", P != NULL);
        cJSON_AddNumberToObject(O, "SIZE", P ? strlen(P) : 0);
        mbedtls_x509_crt X;
        mbedtls_x509_crt_init(&X);
        if (P && !IS_KEY(i) && mbedtls_x509_crt_parse(&X, (const uint8_t *)P, strlen(P) + 1) == 0){
            char T[160];
            if (mbedtls_x509_dn_gets(T, sizeof(T), &X.subject) < 0) T[0] = '\0';
            cJSON_AddStringToObject(O, "SUBJECT", T);
            struct tm M = {.tm_year = X.valid_to.year - 1900, .tm_mon = X.valid_to.mon - 1, .tm_mday = X.valid_to.day, .tm_hour = X.valid_to.hour, .tm_min = X.valid_to.min, .tm_sec = X.valid_to.sec};
            cJSON_AddNumberToObject(O, "EXPIRES", (double)(mktime(&M) + 19800));              // UTC in the certificate, the clock runs on IST
        } else { cJSON_AddStringToObject(O, "SUBJECT", ""); cJSON_AddNullToObject(O, "EXPIRES"); }
        mbedtls_x509_crt_free(&X);
        free(P);
        cJSON_AddItemToArray(A, O);
    }
    return FCC_API_JSON(req, R);
}

static esp_err_t CERT_APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){
    int W = CERT_FROM(C->QUERY);
    if (W < 0){ strlcpy(MSG, "NAME MUST BE HTTP_CA, HTTP_CLIENT_CERT, HTTP_CLIENT_KEY, MQTT_CA, MQTT_CLIENT_CERT OR MQTT_CLIENT_KEY", N); return ESP_ERR_INVALID_ARG; }
    char K[8];
    CERT_KEY(W, K);
    if (DISPENSER_ANY_SALE_RUNNING()){ strlcpy(MSG, "A SALE IS RUNNING", N); return ESP_ERR_INVALID_STATE; }
    esp_err_t r;
    if (strcmp(C->METHOD, "DELETE") == 0){
        r = ERASE_KEY_FROM_NVS(NS, K);
        if (r == ESP_ERR_NVS_NOT_FOUND) r = ESP_ERR_NOT_FOUND;
        snprintf(MSG, N, r == ESP_OK ? "%s DELETED" : "%s NOT STORED", CERT_NAMES[W]);
    } else {
        size_t L = strlen(C->BODY);
        if (L < 50 || L > CERT_MAX){ strlcpy(MSG, "THE PEM TEXT NEEDS 50 TO 6000 CHARACTERS", N); return ESP_ERR_INVALID_SIZE; }
        int e;
        if (IS_KEY(W)){
            mbedtls_pk_context P;
            mbedtls_pk_init(&P);
            e = mbedtls_pk_parse_key(&P, (const uint8_t *)C->BODY, L + 1, NULL, 0, RANDOM, NULL);
            mbedtls_pk_free(&P);
        } else {
            mbedtls_x509_crt X;
            mbedtls_x509_crt_init(&X);
            e = mbedtls_x509_crt_parse(&X, (const uint8_t *)C->BODY, L + 1);
            mbedtls_x509_crt_free(&X);
        }
        if (e != 0){ strlcpy(MSG, IS_KEY(W) ? "NOT A PEM PRIVATE KEY WITHOUT PASSWORD" : "NOT A PEM CERTIFICATE", N); return ESP_ERR_INVALID_ARG; }
        r = STORE_BLOB_TO_NVS(NS, K, C->BODY, L + 1);
        if (r == ESP_OK) snprintf(MSG, N, "%s SAVED", CERT_NAMES[W]);
    }
    if (r == ESP_OK && W >= CERT_MQTT_CA) COMM_RELOAD();
    return r;
}

void FCC_NETWORK_HTTP_REGISTER(httpd_handle_t server){
    static const FCC_ROUTE_t R[] = {
        {.URI = "/FCC_COMMUNICATION", .GET = COMM_GET, .APPLY = COMM_APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_MQTT_CONFIGURATION", .GET = MQTT_GET, .APPLY = MQTT_APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_HTTP_CONFIGURATION", .GET = HTTP_GET_, .APPLY = HTTP_APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_ETHERNET_CONFIGURATION", .GET = ETH_GET, .APPLY = ETH_APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_UART_CONFIGURATION", .GET = UART_GET, .APPLY = UART_APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_CERTIFICATE", .GET = CERT_GET, .APPLY = CERT_APPLY, .METHODS = FCC_POST | FCC_DELETE, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
    };
    FCC_API_REGISTER(server, R, COUNT_OF(R));
}
