/*
 * COMM_GSM.c - see COMM_GSM.h
 *
 * The same MQTT messages over a Quectel EC200U (or a sister module) on UART2. The pins are settings. The module
 * has its own MQTT client, used with the AT+QMT commands of Quectel's MQTT application note.
 * Not tested with a module yet. One task owns the port; other tasks only fill its queues.
 */
#include "HEAP_DEBUG.h"
#include "COMM_GSM.h"
#include "COMM_MANAGER.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ACTIVITY_LOG.h"
#include "cJSON.h"
#include "CLOUD_ROUTER.h"
#include "DCN_API.h"
#include "JSON_HELPER.h"
#include "FCC_NETWORK.h"
#include "GPIO_CONFIGURATION.h"
#include "UART_CONFIGURATION.h"

/* CHANGE 2026-12-28: UART2 instead of the RS232 port.
 * REASON: RS232 must work at the same time as GSM. */
#define GSM_UART     MODULE_UART_NUM
#define DATA_MAX 1500                                  // payload limit of the module, larger live data is split
#define LINE_MAX_ 256
#define IN_MAX   4096
#define TRY_AGAIN_MS 30000
#define LOOK_EVERY_MS 60000 // signal, operator, registration
#define SMS_TIME_MS 60000
static const char *TAG = "GSM";

/* CHANGE 2026-12-28: the task works for the whole time the module is on, MQTT is only one part of its work.
 * REASON: signal, SIM card and SMS are needed too while the messages go over WiFi. */
typedef struct {
    char *TOPIC, *DATA;
    uint8_t QOS;
    bool RETAIN;
    uint32_t TICKET; // not 0: somebody waits for the result
} ITEM_t;
typedef struct {
    char NUMBER[GSM_NUMBER_MAX + 1], TEXT[GSM_SMS_MAX + 1];
    uint32_t TICKET;
} SMS_t;
/* The result of the last ticket. The one who waits compares the number, so a late result is not mixed up. */
typedef struct {
    volatile uint32_t ASKED, DONE;
    volatile bool GOOD;
} RESULT_t;
static QueueHandle_t QUEUE, SMS_QUEUE;
static SemaphoreHandle_t LOCK; // for ST
static GSM_STATE_t ST = {.TEXT = "OFF"};
static RESULT_t SURE, SMS;
static volatile bool WANTED, CONNECTED; // MQTT over this module: asked for by COMM_MANAGER.c, and working
static volatile bool IN_MQTT;           // the task is connecting, or connected
static volatile bool RESTART;           // the settings changed
static char LINE[LINE_MAX_];

static uint32_t MS(void){ return esp_timer_get_time() / 1000; }
static void STATE(bool ON, bool BAD, const char *T) {
    CONNECTED = ON;
    COMM_LINK_STATE(COMM_GSM, ON, BAD, T);
}

/* A long wait ends when the settings changed or when MQTT over the module is not needed any more. */
static bool GO_ON(void) {
    return !RESTART && (!IN_MQTT || WANTED);
}

static void ST_SET(const GSM_STATE_t *NEW) {
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        ST = *NEW;
        xSemaphoreGive(LOCK);
    }
}

void GSM_STATE_GET(GSM_STATE_t *OUT) {
    bool MINE = LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE;
    *OUT = ST;
    if (MINE) {
        xSemaphoreGive(LOCK);
    }
}

static void TEXT_SET(const char *TEXT) {
    GSM_STATE_t S;
    GSM_STATE_GET(&S);
    if (strcmp(S.TEXT, TEXT) != 0) {
        ESP_LOGI(TAG, "%s", TEXT);
        strlcpy(S.TEXT, TEXT, sizeof(S.TEXT));
        ST_SET(&S);
    }
}

static int BYTE(uint32_t WAIT){ uint8_t C; return uart_read_bytes(GSM_UART, &C, 1, pdMS_TO_TICKS(WAIT)) == 1 ? C : -1; }

/* +QMTRECV: 0,<id>,"<topic>",<length>,"<payload>"  LINE holds everything up to the quote before the payload. */
static bool RECEIVED(void){
    int A, ID; unsigned N; char T[128], Q;
    if (sscanf(LINE, "+QMTRECV: %d,%d,\"%127[^\"]\",%u,%c", &A, &ID, T, &N, &Q) != 5 || Q != '"') return false;
    char *D = N <= IN_MAX ? MEMORY_GET(N + 1) : NULL;
    unsigned i = 0;
    for (int c; i < N && (c = BYTE(1000)) >= 0; i++) if (D) D[i] = c;
    if (D && i == N){ D[N] = '\0'; CLOUD_MESSAGE(T, D, false); }         // the module does not tell if it was retained; CLOUD_ROUTER knows old message ids
    else ESP_LOGE(TAG, "message lost, %u bytes", N);
    free(D);
    return true;
}

/* Next line without CR LF. Messages and connection changes are handled here. False: nothing came. */
static bool READ(uint32_t WAIT){
    uint32_t T0 = MS();
    size_t N = 0;
    LINE[0] = '\0';
    while (MS() - T0 < WAIT){
        int c = BYTE(50);
        if (c < 0) continue;
        if (c == '\r') continue;
        if (c == '\n'){
            if (!N || strcmp(LINE, "\"") == 0){ N = 0; LINE[0] = '\0'; continue; }      // empty, or the quote after a payload
            if (strncmp(LINE, "+QMTSTAT:", 9) == 0){ CONNECTED = false; ESP_LOGW(TAG, "%s", LINE); N = 0; LINE[0] = '\0'; continue; }
            return true;
        }
        if (N < sizeof(LINE) - 1){ LINE[N++] = c; LINE[N] = '\0'; }
        if (N == 1 && c == '>') return true;                               // ready for the payload
        if (c == '"' && strncmp(LINE, "+QMTRECV:", 9) == 0 && RECEIVED()){ N = 0; LINE[0] = '\0'; }
    }
    return false;
}

/* Reads until a line starts with WANT. "ERROR" ends it too. */
static bool EXPECT(const char *WANT, uint32_t WAIT){
    uint32_t T0 = MS();
    while (MS() - T0 < WAIT && GO_ON())
        if (READ(1000)) {
            if (strncmp(LINE, WANT, strlen(WANT)) == 0) return true;
            if (strcmp(LINE, "ERROR") == 0 || strncmp(LINE, "+CME ERROR", 10) == 0 ||
                strncmp(LINE, "+CMS ERROR", 10) == 0)
                return false;
        }
    return false;
}

static void WRITE(const char *F, ...){
    char B[320];
    va_list a; va_start(a, F);
    int n = vsnprintf(B, sizeof(B) - 2, F, a);
    va_end(a);
    if (n < 0 || n >= (int)sizeof(B) - 2){ ESP_LOGE(TAG, "command too long"); return; }
    memcpy(B + n, "\r\n", 2);
    uart_write_bytes(GSM_UART, B, n + 2);                                      // not shown in the debug monitor: it may hold a password
}
#define AT(...) (WRITE(__VA_ARGS__), EXPECT("OK", 10000))

static bool UPLOAD(FCC_CERT_t WHICH, const char *FILE_NAME, const char *SETTING){
    char *P = FCC_CERT_LOAD(WHICH);
    if (!P) return false;
    size_t N = strlen(P);
    WRITE("AT+QFUPL=\"RAM:%s\",%u,20", FILE_NAME, (unsigned)N);
    bool OK = EXPECT("CONNECT", 10000);
    if (OK){ uart_write_bytes(GSM_UART, P, N); OK = EXPECT("+QFUPL:", 25000) && EXPECT("OK", 5000); }
    free(P);
    return OK && AT("AT+QSSLCFG=\"%s\",2,\"RAM:%s\"", SETTING, FILE_NAME);
}

/* Holds a button of the module for MS_. The pin drives a transistor: high pulls PWRKEY or RESET_N down. */
static void PRESS(int8_t PIN, uint32_t MS_){
    if (PIN < 0) return;
    gpio_reset_pin(PIN);
    gpio_set_level(PIN, 0);
    gpio_set_direction(PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(MS_));
    gpio_set_level(PIN, 0);
}

static bool ANSWERS(int TRIES){
    bool OK = false;
    for (int i = 0; i < TRIES && !OK && GO_ON(); i++) {
        uart_flush_input(GSM_UART); // the start text of the module
        WRITE("AT");
        OK = EXPECT("OK", 1000);
    }
    return OK;
}

/* A module that is on answers and is left alone. Else it is switched on, and at the next failure reset. */
static bool WAKE(const COMM_SETTINGS_t *C){
    static bool RESET;
    if (ANSWERS(5)){ RESET = false; return true; }
    if (C->GSM_POWER_PIN < 0 && C->GSM_RESET_PIN < 0) return ANSWERS(5);
    bool USE_RESET = C->GSM_POWER_PIN < 0 || (RESET && C->GSM_RESET_PIN >= 0);
    TEXT_SET(USE_RESET ? "RESETTING THE MODULE" : "SWITCHING THE MODULE ON");
    if (USE_RESET) PRESS(C->GSM_RESET_PIN, 300); else PRESS(C->GSM_POWER_PIN, 2500);           // PWRKEY of the EC200U needs at least 2 s
    RESET = !USE_RESET;
    return ANSWERS(20);
}

/* Unlocks the SIM card if needed. NULL: good, else what is wrong. */
static const char *SIM_CHECK(const COMM_SETTINGS_t *C) {
    static char TRIED[9]; // a wrong PIN is sent once only, or the SIM card locks
    bool CARD = false;
    for (int i = 0; i < 5 && !CARD && GO_ON(); i++) { // the card needs some seconds after the start
        WRITE("AT+CPIN?");
        CARD = EXPECT("+CPIN:", 5000);
        if (!CARD) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    if (!CARD) {
        return "SIM CARD NOT FOUND";
    }
    bool NEED_PIN = strstr(LINE, "SIM PIN") != NULL, READY = strstr(LINE, "READY") != NULL;
    EXPECT("OK", 3000);
    if (!NEED_PIN) {
        return READY ? NULL : "SIM CARD LOCKED";
    }
    if (C->GSM_PIN[0] == '\0') {
        return "SIM CARD NEEDS A PIN";
    }
    if (strcmp(TRIED, C->GSM_PIN) == 0) {
        return "SIM PIN WRONG";
    }
    strlcpy(TRIED, C->GSM_PIN, sizeof(TRIED));
    if (!AT("AT+CPIN=\"%s\"", C->GSM_PIN)) {
        return "SIM PIN WRONG";
    }
    TRIED[0] = '\0';
    vTaskDelay(pdMS_TO_TICKS(1000));
    return NULL;
}

/* 1 at home, 5 roaming, others: not in the network. */
static int REGISTRATION(void) {
    static const char *const ASK[] = {"CEREG", "CREG"};
    int S = 0;
    for (int i = 0; i < 2 && S != 1 && S != 5; i++) {
        char START_[12];
        snprintf(START_, sizeof(START_), "+%s:", ASK[i]);
        WRITE("AT+%s?", ASK[i]);
        if (EXPECT(START_, 3000)) {
            if (sscanf(LINE + strlen(START_), "%*d,%d", &S) != 1) {
                S = 0;
            }
            EXPECT("OK", 3000);
        }
    }
    return S;
}

/* Signal, operator and registration. false: the module does not answer or has no network. */
static bool LOOK(void) {
    GSM_STATE_t S;
    int RSSI = 99, R = REGISTRATION();
    GSM_STATE_GET(&S);
    WRITE("AT+CSQ");
    if (EXPECT("+CSQ:", 3000)) {
        if (sscanf(LINE, "+CSQ: %d", &RSSI) != 1) {
            RSSI = 99;
        }
        EXPECT("OK", 3000);
    }
    S.SIGNAL_DBM = RSSI >= 0 && RSSI <= 31 ? -113 + 2 * RSSI : 0;
    S.OPERATOR[0] = '\0';
    WRITE("AT+COPS?");
    if (EXPECT("+COPS:", 5000)) {
        if (sscanf(LINE, "+COPS: %*d,%*d,\"%31[^\"]", S.OPERATOR) != 1) {
            S.OPERATOR[0] = '\0';
        }
        EXPECT("OK", 3000);
    }
    S.REGISTERED = R == 1 || R == 5;
    S.ROAMING = R == 5;
    if (S.REGISTERED) {
        strlcpy(S.TEXT, "READY", sizeof(S.TEXT));
    }
    ST_SET(&S);
    ESP_LOGI(TAG, "%s%s, %s, %d dBm", S.REGISTERED ? "in the network" : "no network", S.ROAMING ? " (roaming)" : "",
             S.OPERATOR, S.SIGNAL_DBM);
    return S.REGISTERED;
}

/* From switched off to a mobile network. NULL: good, else what is wrong. */
static const char *MODULE_READY(const COMM_SETTINGS_t *C) {
    TEXT_SET("SEARCHING THE MODULE");
    if (!WAKE(C)) {
        return "MODULE GIVES NO ANSWER";
    }
    AT("ATE0");
    AT("AT+QMTCLOSE=0"); // left over from before; an error is fine
    const char *BAD = SIM_CHECK(C);
    if (BAD != NULL) {
        return BAD;
    }
    AT("AT+CMGF=1"); // SMS as text
    AT("AT+CSCS=\"IRA\"");
    TEXT_SET("SEARCHING THE NETWORK");
    for (int i = 0; i < 60 && GO_ON(); i++) {
        int R = REGISTRATION();
        if (R == 1 || R == 5) {
            return NULL;
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    return "NO MOBILE NETWORK";
}

static const char *TLS_READY(void) {
    STATE(false, false, "LOADING THE CERTIFICATE");
    if (!UPLOAD(CERT_CLIENT_CA, "ca.pem", "cacert")) {
        return "CA CERTIFICATE MISSING OR NOT ACCEPTED"; // the module has no list of its own
    }
    bool CLIENT = UPLOAD(CERT_DCN, "client.pem", "clientcert") && UPLOAD(CERT_DCN_KEY, "key.pem", "clientkey");
    if (!AT("AT+QSSLCFG=\"seclevel\",2,%d", CLIENT ? 2 : 1) || !AT("AT+QSSLCFG=\"sslversion\",2,4") ||
        !AT("AT+QSSLCFG=\"ciphersuite\",2,0xFFFF")) {
        return "TLS SETTINGS NOT ACCEPTED";
    }
    AT("AT+QSSLCFG=\"ignorelocaltime\",2,1"); // the clock of the module may be wrong
    return AT("AT+QMTCFG=\"ssl\",0,1,2") ? NULL : "TLS SETTINGS NOT ACCEPTED";
}

/* Opens the connection to the broker and logs in. */
static const char *BROKER_OPEN(const MQTT_SETTINGS_t *M) {
    int a, r = -1, c = -1;
    STATE(false, false, "CONNECTING");
    WRITE("AT+QMTOPEN=0,\"%s\",%u", M->HOST, M->PORT);
    if (!EXPECT("+QMTOPEN:", 125000) || sscanf(LINE, "+QMTOPEN: %d,%d", &a, &r) != 2 || r != 0) {
        return r == 4 ? "BROKER NAME NOT FOUND" : r == 3 ? "NO DATA CONNECTION, CHECK THE APN" : "BROKER NOT REACHED";
    }
    if (M->USER_NAME[0] != '\0') {
        WRITE("AT+QMTCONN=0,\"%s\",\"%s\",\"%s\"", M->CLIENT_ID, M->USER_NAME, M->SECRET);
    } else {
        WRITE("AT+QMTCONN=0,\"%s\"", M->CLIENT_ID);
    }
    if (!EXPECT("+QMTCONN:", 40000) || sscanf(LINE, "+QMTCONN: %d,%d,%d", &a, &r, &c) != 3 || r != 0 || c != 0) {
        return c == 4 || c == 5 ? "WRONG USER NAME OR PASSWORD" : "BROKER REFUSED THE CONNECTION";
    }
    return NULL;
}

/* NULL when connected, else what went wrong. */
static const char *CONNECT(const COMM_SETTINGS_t *C, const MQTT_SETTINGS_t *M) {
    char T[128];
    int r;
    if (M->TRANSPORT == MQTT_WS || M->TRANSPORT == MQTT_WSS) {
        return "WEBSOCKET NOT POSSIBLE OVER GSM, USE TCP OR TLS";
    }
    if (M->HOST[0] == '\0') {
        return "BROKER ADDRESS MISSING";
    }
    if (strpbrk(M->USER_NAME, "\"\\") || strpbrk(M->SECRET, "\"\\") || strpbrk(M->CLIENT_ID, "\"\\")) {
        return "NO QUOTES IN USER, PASSWORD OR CLIENT ID OVER GSM";
    }
    AT("AT+QMTCLOSE=0"); // an error is fine
    if (!AT("AT+QICSGP=1,1,\"%s\",\"%s\",\"%s\",%d", C->GSM_APN, C->GSM_USER, C->GSM_SECRET, C->GSM_USER[0] ? 1 : 0)) {
        return "APN NOT ACCEPTED";
    }
    const char *BAD = NULL;
    if (M->TRANSPORT == MQTT_TLS) {
        BAD = TLS_READY();
    } else {
        AT("AT+QMTCFG=\"ssl\",0,0");
    }
    if (BAD != NULL) {
        return BAD;
    }
    if (!AT("AT+QMTCFG=\"recv/mode\",0,0,1")) {
        return "MODULE FIRMWARE TOO OLD";
    }
    AT("AT+QMTCFG=\"keepalive\",0,%u", M->KEEP_ALIVE_S);
    AT("AT+QMTCFG=\"session\",0,%d", M->CLEAN_SESSION);
    BAD = BROKER_OPEN(M);
    if (BAD != NULL) {
        return BAD;
    }
    CONNECTED = true;
    for (int i = 0; CLOUD_TOPIC(i, T, sizeof(T)); i++) {
        WRITE("AT+QMTSUB=0,%d,\"%s\",1", i + 1, T);
        if (!EXPECT("+QMTSUB:", 20000) || (sscanf(LINE, "+QMTSUB: %*d,%*d,%d", &r) == 1 && r == 2)) {
            return "TOPICS NOT ACCEPTED";
        }
    }
    if (!CONNECTED) { // +QMTSTAT came in between
        return "BROKER CLOSED THE CONNECTION";
    }
    STATE(true, false, "CONNECTED");
    return NULL;
}

static bool PUBLISH(const ITEM_t *I){
    static uint16_t ID;
    if (++ID == 0) ID = 1;
    int a, m, r = -1;
    WRITE("AT+QMTPUBEX=0,%u,%u,%d,\"%s\",%u", I->QOS ? ID : 0, I->QOS, I->RETAIN, I->TOPIC, (unsigned)strlen(I->DATA));
    if (!EXPECT(">", 5000)) return false;
    uart_write_bytes(GSM_UART, I->DATA, strlen(I->DATA));
    while (EXPECT("+QMTPUBEX:", 20000)) if (sscanf(LINE, "+QMTPUBEX: %d,%d,%d", &a, &m, &r) == 3 && r != 1) return r == 0;      // 1: sent again, wait on
    return false;
}

static void RESULT_SET(RESULT_t *R, uint32_t TICKET, bool GOOD) {
    if (TICKET != 0) {
        R->GOOD = GOOD;
        R->DONE = TICKET;
    }
}

static bool RESULT_WAIT(RESULT_t *R, uint32_t TICKET, uint32_t WAIT) {
    const uint32_t T0 = MS();
    while (R->DONE != TICKET && MS() - T0 < WAIT) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return R->DONE == TICKET && R->GOOD;
}

static uint32_t TICKET_NEW(RESULT_t *R) {
    R->ASKED = R->ASKED + 1 != 0 ? R->ASKED + 1 : 1;
    return R->ASKED;
}

static void ITEM_FREE(ITEM_t *I) {
    free(I->TOPIC);
    free(I->DATA);
    I->TOPIC = NULL;
    I->DATA = NULL;
}

static void EMPTY(void) {
    ITEM_t I;
    while (xQueueReceive(QUEUE, &I, 0) == pdTRUE) {
        RESULT_SET(&SURE, I.TICKET, false);
        ITEM_FREE(&I);
    }
}

/* ==================== SMS ==================== */
static void SMS_WORK(void) {
    SMS_t M;
    if (xQueueReceive(SMS_QUEUE, &M, 0) != pdTRUE) {
        return;
    }
    bool OK = false;
    WRITE("AT+CMGS=\"%s\"", M.NUMBER);
    if (EXPECT(">", 5000)) {
        uart_write_bytes(GSM_UART, M.TEXT, strlen(M.TEXT));
        uart_write_bytes(GSM_UART, "\x1A", 1);
        OK = EXPECT("+CMGS:", SMS_TIME_MS) && EXPECT("OK", 5000);
    } else {
        uart_write_bytes(GSM_UART, "\x1B", 1); // leaves the text input, in case it opens late
    }
    GSM_STATE_t S;
    GSM_STATE_GET(&S);
    if (OK) {
        S.SMS_SENT++;
    } else {
        S.SMS_FAILED++;
    }
    ST_SET(&S);
    const size_t L = strlen(M.NUMBER);
    ACTIVITY_LOGF(OK ? "SMS" : "ERROR", "GSM", "SMS to ...%s %s", M.NUMBER + (L > 3 ? L - 3 : 0),
                  OK ? "sent" : "not sent");
    RESULT_SET(&SMS, M.TICKET, OK);
}

bool GSM_SMS_SEND(const char *NUMBER, const char *TEXT, char *WHY, size_t N) {
    SMS_t M;
    GSM_STATE_t S;
    const char *BAD = NULL;
    GSM_STATE_GET(&S);
    size_t DIGITS = strspn(NUMBER + (NUMBER[0] == '+'), "0123456789") + (NUMBER[0] == '+');
    if (strlen(NUMBER) != DIGITS || DIGITS < 3 || DIGITS > GSM_NUMBER_MAX) {
        BAD = "NUMBER IS NOT VALID, EXAMPLE: +919812345678";
    } else if (TEXT[0] == '\0' || strlen(TEXT) > GSM_SMS_MAX) {
        BAD = "TEXT MUST HAVE 1 TO 160 CHARACTERS";
    } else if (!S.REGISTERED) {
        BAD = S.TEXT;
    }
    for (const char *P = TEXT; BAD == NULL && *P != '\0'; P++) {
        if (*P < ' ' || *P > '~') {
            BAD = "ONLY ENGLISH LETTERS, DIGITS AND SIGNS ARE POSSIBLE";
        }
    }
    if (BAD == NULL) {
        strlcpy(M.NUMBER, NUMBER, sizeof(M.NUMBER));
        strlcpy(M.TEXT, TEXT, sizeof(M.TEXT));
        M.TICKET = TICKET_NEW(&SMS);
        BAD = xQueueSend(SMS_QUEUE, &M, 0) != pdTRUE             ? "TOO MANY SMS AT ONCE"
              : RESULT_WAIT(&SMS, M.TICKET, SMS_TIME_MS + 20000) ? NULL
                                                                 : "THE NETWORK DID NOT TAKE THE SMS";
    }
    strlcpy(WHY, BAD != NULL ? BAD : "SMS SENT", N);
    return BAD == NULL;
}

/* ==================== the task ==================== */
static const char *PORT_OPEN(const COMM_SETTINGS_t *C) {
    const uart_config_t U = {.baud_rate = C->GSM_BAUD_RATE,
                             .data_bits = UART_DATA_8_BITS,
                             .parity = UART_PARITY_DISABLE,
                             .stop_bits = UART_STOP_BITS_1,
                             .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
                             .source_clk = UART_SCLK_DEFAULT};
    const int8_t PINS[] = {C->GSM_TX_PIN, C->GSM_RX_PIN, C->GSM_POWER_PIN, C->GSM_RESET_PIN};
    if (C->GSM_TX_PIN < 0 || C->GSM_RX_PIN < 0) {
        return "GSM_TX_PIN OR GSM_RX_PIN IS NOT SET";
    }
    if (uart_is_driver_installed(GSM_UART)) {
        return "UART2 IS USED BY ANOTHER PART";
    }
    if (PINS_TAKE(PINS_GSM, PINS, sizeof(PINS)) != ESP_OK) {
        return "A PIN OF THE MODULE IS USED BY ANOTHER PART";
    }
    if (uart_param_config(GSM_UART, &U) != ESP_OK ||
        uart_set_pin(GSM_UART, C->GSM_TX_PIN, C->GSM_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK ||
        uart_driver_install(GSM_UART, 4096, 0, 0, NULL, 0) != ESP_OK) {
        PINS_GIVE(PINS_GSM);
        return "UART2 NOT STARTED";
    }
    return NULL;
}

static void PORT_CLOSE(const COMM_SETTINGS_t *C) {
    uart_wait_tx_done(GSM_UART, pdMS_TO_TICKS(1000));
    uart_driver_delete(GSM_UART);
    gpio_reset_pin(C->GSM_TX_PIN);
    gpio_reset_pin(C->GSM_RX_PIN);
    PINS_GIVE(PINS_GSM);
}

static void MQTT_END(const char *BAD) {
    if (IN_MQTT) {
        uart_write_bytes(GSM_UART, "AT+QMTDISC=0\r\n", 14);
        CONNECTED = false;
        IN_MQTT = false;
        EMPTY();
        if (WANTED) {
            STATE(false, BAD != NULL, BAD != NULL ? BAD : "OFF");
        }
    }
}

/* Connects, sends one message or reads for a moment. */
static void MQTT_WORK(const COMM_SETTINGS_t *C, uint32_t *TRY_AT) {
    ITEM_t I;
    if (!WANTED || (IN_MQTT && !CONNECTED)) {
        MQTT_END(WANTED ? "CONNECTION LOST, TRYING AGAIN" : NULL);
    }
    if (WANTED && !IN_MQTT && (int32_t)(MS() - *TRY_AT) >= 0) {
        MQTT_SETTINGS_t *M = MEMORY_GET(sizeof(*M));
        const char *BAD = "NOT ENOUGH MEMORY";
        if (M != NULL) {
            IN_MQTT = true;
            MQTT_SETTINGS(M);
            BAD = CONNECT(C, M);
            memset(M, 0, sizeof(*M)); // holds the password
            free(M);
        }
        if (BAD != NULL) {
            MQTT_END(BAD);
        }
        *TRY_AT = MS() + TRY_AGAIN_MS;
    }
    if (CONNECTED && xQueueReceive(QUEUE, &I, 0) == pdTRUE) {
        bool OK = PUBLISH(&I) || (CONNECTED && I.QOS && PUBLISH(&I)); // once more for an acknowledgement
        if (!OK) {
            ESP_LOGW(TAG, "not sent: %s", I.TOPIC);
        }
        RESULT_SET(&SURE, I.TICKET, OK);
        ITEM_FREE(&I);
    } else {
        READ(200);
    }
}

static const char *WORK(const COMM_SETTINGS_t *C) {
    uint32_t LOOK_AT = MS(), TRY_AT = MS();
    int LOST = 0;
    while (!RESTART) {
        if ((int32_t)(MS() - LOOK_AT) >= 0) {
            LOST = LOOK() ? 0 : LOST + 1;
            LOOK_AT = MS() + (LOST > 0 ? 10000 : LOOK_EVERY_MS);
            if (LOST >= 3) {
                return "MOBILE NETWORK OR MODULE LOST";
            }
        }
        SMS_WORK();
        MQTT_WORK(C, &TRY_AT);
    }
    return "OFF";
}

static void TASK(void *arg) {
    COMM_SETTINGS_t *C = arg;
    for (;;) {
        RESTART = false;
        COMM_SETTINGS(C);
        if (!C->GSM_ENABLED || C->UART2_USE != UART2_GSM) {
            TEXT_SET(C->GSM_ENABLED ? "UART2_USE IS NOT GSM" : "OFF");
            while (!RESTART) {
                vTaskDelay(pdMS_TO_TICKS(500));
            }
            continue;
        }
        const char *BAD = PORT_OPEN(C);
        if (BAD == NULL) {
            BAD = MODULE_READY(C);
            if (BAD == NULL) {
                BAD = WORK(C);
            }
            MQTT_END(BAD);
            PORT_CLOSE(C);
        }
        GSM_STATE_t S = {.SMS_SENT = ST.SMS_SENT, .SMS_FAILED = ST.SMS_FAILED};
        strlcpy(S.TEXT, RESTART ? "OFF" : BAD, sizeof(S.TEXT));
        ST_SET(&S);
        if (!RESTART) {
            ACTIVITY_LOGF("ERROR", "GSM", "Module: %s", BAD);
            if (WANTED) {
                STATE(false, true, BAD);
            }
        }
        for (uint32_t i = 0; i < TRY_AGAIN_MS / 200 && !RESTART; i++) {
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }
}

esp_err_t GSM_START(void) {
    static COMM_SETTINGS_t *C;
    if (C != NULL) {
        return ESP_OK;
    }
    LOCK = xSemaphoreCreateMutex();
    QUEUE = xQueueCreate(8, sizeof(ITEM_t));
    SMS_QUEUE = xQueueCreate(4, sizeof(SMS_t));
    C = MEMORY_GET(sizeof(*C));
    if (LOCK == NULL || QUEUE == NULL || SMS_QUEUE == NULL || C == NULL) {
        return ESP_ERR_NO_MEM;
    }
    return xTaskCreate(TASK, "GSM", 6144, C, tskIDLE_PRIORITY + 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

void GSM_RELOAD(void) {
    RESTART = true;
}

/* ==================== web ==================== */
static cJSON *STATE_JSON(void) {
    GSM_STATE_t S;
    GSM_STATE_GET(&S);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "MODULE", S.TEXT);
    cJSON_AddBoolToObject(O, "REGISTERED", S.REGISTERED);
    cJSON_AddBoolToObject(O, "ROAMING", S.ROAMING);
    cJSON_AddStringToObject(O, "OPERATOR", S.OPERATOR);
    if (S.SIGNAL_DBM != 0) {
        cJSON_AddNumberToObject(O, "SIGNAL_DBM", S.SIGNAL_DBM);
    } else {
        cJSON_AddNullToObject(O, "SIGNAL_DBM");
    }
    cJSON_AddNumberToObject(O, "SMS_SENT", S.SMS_SENT);
    cJSON_AddNumberToObject(O, "SMS_FAILED", S.SMS_FAILED);
    return O;
}

static esp_err_t STATE_GET(httpd_req_t *req) {
    return DCN_API_DATA(req, STATE_JSON());
}

/* {"NUMBER":"+919812345678","TEXT":"..."} */
static void SMS_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char NUMBER[GSM_NUMBER_MAX + 1] = "", TEXT[GSM_SMS_MAX + 1] = "", WHY[80];
    JSON_WHY_t E;
    if (!JSON_FIELD_TEXT(C->BODY, "NUMBER", NUMBER, sizeof(NUMBER), true, &E) ||
        !JSON_FIELD_TEXT(C->BODY, "TEXT", TEXT, sizeof(TEXT), true, &E)) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
    } else if (GSM_SMS_SEND(NUMBER, TEXT, WHY, sizeof(WHY))) {
        DCN_SAY(A, "%s", WHY);
    } else {
        DCN_REFUSE(A, 409, "%s", WHY);
    }
}

void GSM_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/gsm/state", .PLACE = "GSM", .GET = STATE_GET, .MODULE = MODULE_GSM},
        /* An SMS costs money, so the test needs the right to change the network. */
        {.URI = "/gsm/sms",
         .PLACE = "GSM",
         .APPLY = SMS_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_GSM,
         .JOB = true},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}

/* ==================== the link for COMM_MANAGER.c ==================== */
static esp_err_t START(void) {
    if (QUEUE == NULL) {
        return ESP_ERR_NO_MEM;
    }
    COMM_LINK_STATE(COMM_GSM, false, false, ST.REGISTERED ? "CONNECTING" : ST.TEXT);
    WANTED = true;
    return ESP_OK;
}

static void STOP(void) {
    WANTED = false;
    for (int i = 0; i < 100 && IN_MQTT; i++) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static bool PUT(const char *TOPIC, const char *DATA, int QOS, bool RETAIN, uint32_t TICKET) {
    ITEM_t I = {.TOPIC = strdup(TOPIC), .DATA = strdup(DATA), .QOS = QOS, .RETAIN = RETAIN, .TICKET = TICKET};
    if (I.TOPIC != NULL && I.DATA != NULL && CONNECTED && xQueueSend(QUEUE, &I, 0) == pdTRUE) {
        return true;
    }
    ITEM_FREE(&I);
    return false;
}

static bool SEND(const char *TOPIC, const char *DATA, int QOS, bool RETAIN) {
    return PUT(TOPIC, DATA, QOS, RETAIN, 0);
}

static bool SEND_SURE(const char *TOPIC, const char *DATA, bool RETAIN) {
    uint32_t TICKET = TICKET_NEW(&SURE);
    return PUT(TOPIC, DATA, 1, RETAIN, TICKET) && RESULT_WAIT(&SURE, TICKET, 60000);
}

const COMM_DRIVER_t COMM_DRIVER_GSM = {START, STOP, SEND, SEND_SURE, DATA_MAX};
