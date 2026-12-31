/*
 * COMM_GSM.c
 *
 * The same MQTT messages over a Quectel EC200U (or a sister module) on the RS232 port. The pins are settings. The module
 * has its own MQTT client, used with the AT+QMT commands of Quectel's MQTT application note.
 * Not tested with a module yet. One task owns the port; other tasks only fill its queue.
 */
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
#include "freertos/task.h"
#include "CLOUD_ROUTER.h"
#include "FCC_NETWORK.h"
#include "UART_CONFIGURATION.h"

#define GSM_UART     RS232_UART_NUM
#define DATA_MAX 1500                                  // payload limit of the module, larger live data is split
#define LINE_MAX_ 256
#define IN_MAX   4096
static const char *TAG = "GSM";

typedef struct { char *TOPIC, *DATA; uint8_t QOS; bool RETAIN; } ITEM_t;
static QueueHandle_t QUEUE;
static TaskHandle_t TASK_HANDLE;
static volatile bool WANTED, CONNECTED, STOPPED = true;
static char LINE[LINE_MAX_];

static uint32_t MS(void){ return esp_timer_get_time() / 1000; }
static void STATE(bool ON, bool BAD, const char *T){ CONNECTED = ON; COMM_LINK_STATE(COMM_GSM, ON, BAD, T); }

static int BYTE(uint32_t WAIT){ uint8_t C; return uart_read_bytes(GSM_UART, &C, 1, pdMS_TO_TICKS(WAIT)) == 1 ? C : -1; }

/* +QMTRECV: 0,<id>,"<topic>",<length>,"<payload>"  LINE holds everything up to the quote before the payload. */
static bool RECEIVED(void){
    int A, ID; unsigned N; char T[128], Q;
    if (sscanf(LINE, "+QMTRECV: %d,%d,\"%127[^\"]\",%u,%c", &A, &ID, T, &N, &Q) != 5 || Q != '"') return false;
    char *D = N <= IN_MAX ? malloc(N + 1) : NULL;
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
    while (MS() - T0 < WAIT && WANTED) if (READ(1000)){
        if (strncmp(LINE, WANT, strlen(WANT)) == 0) return true;
        if (strcmp(LINE, "ERROR") == 0 || strncmp(LINE, "+CME ERROR", 10) == 0) return false;
    }
    return false;
}

static void WRITE(const char *F, ...){
    char B[320];
    va_list a; va_start(a, F);
    int n = vsnprintf(B, sizeof(B) - 2, F, a);
    va_end(a);
    if (n < 0 || n >= (int)sizeof(B) - 2){ ESP_LOGE(TAG, "command too long"); return; }
    strcpy(B + n, "\r\n");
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
    for (int i = 0; i < TRIES && !OK && WANTED; i++){ WRITE("AT"); OK = EXPECT("OK", 1000); }
    return OK;
}

/* A module that is on answers and is left alone. Else it is switched on, and at the next failure reset. */
static bool WAKE(const COMM_SETTINGS_t *C){
    static bool RESET;
    if (ANSWERS(5)){ RESET = false; return true; }
    if (C->GSM_POWER_PIN < 0 && C->GSM_RESET_PIN < 0) return ANSWERS(5);
    bool USE_RESET = C->GSM_POWER_PIN < 0 || (RESET && C->GSM_RESET_PIN >= 0);
    STATE(false, false, USE_RESET ? "RESETTING THE MODULE" : "SWITCHING THE MODULE ON");
    if (USE_RESET) PRESS(C->GSM_RESET_PIN, 300); else PRESS(C->GSM_POWER_PIN, 2500);           // PWRKEY of the EC200U needs at least 2 s
    RESET = !USE_RESET;
    return ANSWERS(20);
}

/* NULL when connected, else what went wrong. */
static const char *CONNECT(void){
    COMM_SETTINGS_t C; COMM_SETTINGS(&C);
    MQTT_SETTINGS_t M; MQTT_SETTINGS(&M);
    bool TLS = M.TRANSPORT == MQTT_TLS;
    if (M.TRANSPORT == MQTT_WS || M.TRANSPORT == MQTT_WSS) return "WEBSOCKET NOT POSSIBLE OVER GSM, USE TCP OR TLS";
    if (!M.HOST[0]) return "BROKER ADDRESS MISSING";
    if (strpbrk(M.USER_NAME, "\"\\") || strpbrk(M.SECRET, "\"\\") || strpbrk(M.CLIENT_ID, "\"\\")) return "NO QUOTES IN USER, PASSWORD OR CLIENT ID OVER GSM";
    STATE(false, false, "SEARCHING THE MODULE");
    bool OK = false;
    if (!WAKE(&C)) return "MODULE GIVES NO ANSWER";
    AT("ATE0");
    AT("AT+QMTCLOSE=0");                                                  // left over from before; an error is fine
    WRITE("AT+CPIN?");
    if (!EXPECT("+CPIN:", 10000)) return "SIM CARD NOT FOUND";
    bool NEED_PIN = strstr(LINE, "SIM PIN") != NULL, READY = strstr(LINE, "READY") != NULL;
    EXPECT("OK", 3000);
    if (NEED_PIN){
        static char TRIED[9];                                             // a wrong PIN is sent once only, or the SIM card locks
        if (!C.GSM_PIN[0]) return "SIM CARD NEEDS A PIN";
        if (strcmp(TRIED, C.GSM_PIN) == 0) return "SIM PIN WRONG";
        strlcpy(TRIED, C.GSM_PIN, sizeof(TRIED));
        if (!AT("AT+CPIN=\"%s\"", C.GSM_PIN)) return "SIM PIN WRONG";
        TRIED[0] = '\0';
    } else if (!READY) return "SIM CARD LOCKED";
    STATE(false, false, "SEARCHING THE NETWORK");
    OK = false;
    for (int i = 0; i < 60 && !OK && WANTED; i++){
        int a, s = 0;
        WRITE("AT+CEREG?");
        if (EXPECT("+CEREG:", 3000) && sscanf(LINE, "+CEREG: %d,%d", &a, &s) == 2) EXPECT("OK", 3000);
        if (s != 1 && s != 5){ WRITE("AT+CREG?"); if (EXPECT("+CREG:", 3000) && sscanf(LINE, "+CREG: %d,%d", &a, &s) == 2) EXPECT("OK", 3000); }
        OK = s == 1 || s == 5;
        if (!OK) vTaskDelay(pdMS_TO_TICKS(2000));
    }
    if (!OK) return "NO MOBILE NETWORK";
    if (!AT("AT+QICSGP=1,1,\"%s\",\"%s\",\"%s\",%d", C.GSM_APN, C.GSM_USER, C.GSM_SECRET, C.GSM_USER[0] ? 1 : 0)) return "APN NOT ACCEPTED";
    if (TLS){
        STATE(false, false, "LOADING THE CERTIFICATE");
        if (!UPLOAD(CERT_MQTT_CA, "ca.pem", "cacert")) return "CA CERTIFICATE MISSING OR NOT ACCEPTED";      // the module has no list of its own
        bool CLIENT = UPLOAD(CERT_MQTT_CLIENT, "client.pem", "clientcert") && UPLOAD(CERT_MQTT_KEY, "key.pem", "clientkey");
        if (!AT("AT+QSSLCFG=\"seclevel\",2,%d", CLIENT ? 2 : 1) || !AT("AT+QSSLCFG=\"sslversion\",2,4") || !AT("AT+QSSLCFG=\"ciphersuite\",2,0xFFFF")) return "TLS SETTINGS NOT ACCEPTED";
        AT("AT+QSSLCFG=\"ignorelocaltime\",2,1");                       // the clock of the module may be wrong
        if (!AT("AT+QMTCFG=\"ssl\",0,1,2")) return "TLS SETTINGS NOT ACCEPTED";
    } else AT("AT+QMTCFG=\"ssl\",0,0");
    if (!AT("AT+QMTCFG=\"recv/mode\",0,0,1")) return "MODULE FIRMWARE TOO OLD";
    AT("AT+QMTCFG=\"keepalive\",0,%u", M.KEEP_ALIVE_S);
    AT("AT+QMTCFG=\"session\",0,%d", M.CLEAN_SESSION);
    STATE(false, false, "CONNECTING");
    int a, r = -1, c = -1;
    WRITE("AT+QMTOPEN=0,\"%s\",%u", M.HOST, M.PORT);
    if (!EXPECT("+QMTOPEN:", 125000) || sscanf(LINE, "+QMTOPEN: %d,%d", &a, &r) != 2 || r != 0) return r == 4 ? "BROKER NAME NOT FOUND" : r == 3 ? "NO DATA CONNECTION, CHECK THE APN" : "BROKER NOT REACHED";
    if (M.USER_NAME[0]) WRITE("AT+QMTCONN=0,\"%s\",\"%s\",\"%s\"", M.CLIENT_ID, M.USER_NAME, M.SECRET); else WRITE("AT+QMTCONN=0,\"%s\"", M.CLIENT_ID);
    if (!EXPECT("+QMTCONN:", 40000) || sscanf(LINE, "+QMTCONN: %d,%d,%d", &a, &r, &c) != 3 || r != 0 || c != 0) return c == 4 || c == 5 ? "WRONG USER NAME OR PASSWORD" : "BROKER REFUSED THE CONNECTION";
    CONNECTED = true;
    char T[128];
    for (int i = 0; CLOUD_TOPIC(i, T, sizeof(T)); i++){
        WRITE("AT+QMTSUB=0,%d,\"%s\",1", i + 1, T);
        if (!EXPECT("+QMTSUB:", 20000) || (sscanf(LINE, "+QMTSUB: %*d,%*d,%d", &r) == 1 && r == 2)) return "TOPICS NOT ACCEPTED";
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

static void EMPTY(void){ ITEM_t I; while (xQueueReceive(QUEUE, &I, 0) == pdTRUE){ free(I.TOPIC); free(I.DATA); } }

static void TASK(void *arg){
    (void)arg;
    for (;;){
        while (!WANTED){ STOPPED = true; vTaskDelay(pdMS_TO_TICKS(200)); }
        COMM_SETTINGS_t C; COMM_SETTINGS(&C);
        uart_config_t U = {.baud_rate = C.GSM_BAUD_RATE, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
        const char *BAD = NULL;
        STOPPED = false;
        if (uart_is_driver_installed(GSM_UART)) BAD = "RS232 PORT IS USED BY ANOTHER PART";
        else if (uart_param_config(GSM_UART, &U) != ESP_OK || uart_set_pin(GSM_UART, C.GSM_TX_PIN, C.GSM_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK || uart_driver_install(GSM_UART, 4096, 0, 0, NULL, 0) != ESP_OK) BAD = "RS232 PORT NOT STARTED";
        else {
            BAD = CONNECT();
            while (!BAD && WANTED && CONNECTED){
                ITEM_t I;
                if (xQueueReceive(QUEUE, &I, 0) == pdTRUE){
                    bool OK = PUBLISH(&I) || (CONNECTED && I.QOS && PUBLISH(&I));             // once more for an acknowledgement
                    if (!OK) ESP_LOGW(TAG, "not sent: %s", I.TOPIC);
                    free(I.TOPIC); free(I.DATA);
                } else READ(200);
            }
            if (!BAD && WANTED) BAD = "CONNECTION LOST, TRYING AGAIN";
            uart_write_bytes(GSM_UART, "AT+QMTDISC=0\r\n", 14);
            uart_wait_tx_done(GSM_UART, pdMS_TO_TICKS(1000));
            uart_driver_delete(GSM_UART);
        }
        CONNECTED = false;
        EMPTY();
        if (BAD && WANTED) STATE(false, true, BAD);
        for (int i = 0; i < 150 && WANTED; i++) vTaskDelay(pdMS_TO_TICKS(200));                // 30 s until the next try
    }
}

static esp_err_t START(void){
    if (!QUEUE) QUEUE = xQueueCreate(8, sizeof(ITEM_t));
    if (!QUEUE) return ESP_ERR_NO_MEM;
    WANTED = true;
    if (!TASK_HANDLE && xTaskCreate(TASK, "GSM", 6144, NULL, tskIDLE_PRIORITY + 3, &TASK_HANDLE) != pdPASS){ WANTED = false; return ESP_ERR_NO_MEM; }
    return ESP_OK;
}

static void STOP(void){
    WANTED = false;
    for (int i = 0; i < 100 && !STOPPED; i++) vTaskDelay(pdMS_TO_TICKS(100));
}

static bool SEND(const char *TOPIC, const char *DATA, int QOS, bool RETAIN){
    ITEM_t I = {.TOPIC = strdup(TOPIC), .DATA = strdup(DATA), .QOS = QOS, .RETAIN = RETAIN};
    if (I.TOPIC && I.DATA && CONNECTED && xQueueSend(QUEUE, &I, 0) == pdTRUE) return true;
    free(I.TOPIC); free(I.DATA);
    return false;
}
const COMM_DRIVER_t COMM_DRIVER_GSM = {START, STOP, SEND, DATA_MAX};
