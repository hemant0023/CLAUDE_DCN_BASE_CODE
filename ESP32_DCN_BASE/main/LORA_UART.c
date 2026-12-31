/*
 * LORA_UART.c
 *
 * LoRa module on UART2 for COMM_LORA.c: RAKwireless RAK3172 with its RUI3 firmware, in P2P mode.
 * TODO: CONFIRM the module. The UART2 pins are the settings GSM_TX_PIN and GSM_RX_PIN.
 *   AT+P2P=<Hz>:<SF>:<kHz>:<CR 0 to 3>:<preamble>:<dBm>
 *   AT+PSEND=<hex>            answer OK, then +EVT:TXP2P DONE
 *   AT+PRECV=65534            always receive: +EVT:RXP2P:<RSSI>:<SNR>:<hex>
 * Not tested with a module. Only the LoRa task calls these functions, so they need no lock.
 */
#include "COMM_LORA.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "BOARD_CONFIG.h"
#include "GPIO_CONFIGURATION.h"
#include "LORA_PAYLOAD.h"

#define LORA_UART_NUM MODULE_UART_NUM
#define FACTORY_BAUD_RATE 115200 // of a new RAK3172
#define EVENT_RX "+EVT:RXP2P:"
#define EVENT_TX "+EVT:TXP2P DONE"
static const char *TAG = "LORA_UART";
static char LINE[2 * LORA_FRAME_MAX + 48];
static size_t FILLED;
static uint8_t WAITING[LORA_FRAME_MAX]; // a frame that came while an answer was expected
static int WAITING_N, WAITING_RSSI;
static int8_t TX_PIN = -1, RX_PIN = -1;
static uint32_t LONGEST_MS;

static uint32_t MS(void) {
    return esp_timer_get_time() / 1000;
}

/* "+EVT:RXP2P:-112:1:1234" to WAITING. */
static void FRAME_READ(void) {
    int RSSI, SNR, AT = 0;
    if (sscanf(LINE, EVENT_RX "%d:%d:%n", &RSSI, &SNR, &AT) != 2 || AT == 0) {
        return;
    }
    size_t N = strlen(LINE + AT);
    if (N == 0 || N % 2 != 0 || N / 2 > sizeof(WAITING)) {
        return;
    }
    for (size_t i = 0; i < N / 2; i++) {
        char T[3] = {LINE[AT + 2 * i], LINE[AT + 2 * i + 1], '\0'}, *END;
        WAITING[i] = (uint8_t)strtoul(T, &END, 16);
        if (*END != '\0') {
            return;
        }
    }
    WAITING_N = N / 2;
    WAITING_RSSI = RSSI;
}

/* One line without its end. false: none came in this time. A received frame goes to WAITING. */
static bool READ(uint32_t WAIT) {
    const uint32_t T0 = MS();
    uint8_t C;
    do {
        while (uart_read_bytes(LORA_UART_NUM, &C, 1, pdMS_TO_TICKS(20)) == 1) {
            if (C != '\r' && C != '\n') {
                if (FILLED < sizeof(LINE) - 1) {
                    LINE[FILLED++] = C;
                }
                continue;
            }
            LINE[FILLED] = '\0';
            bool FULL = FILLED > 0;
            FILLED = 0;
            if (FULL) {
                if (strncmp(LINE, EVENT_RX, strlen(EVENT_RX)) == 0) {
                    FRAME_READ();
                }
                return true;
            }
        }
    } while (MS() - T0 < WAIT);
    return false;
}

/* Reads until a line starts with WANT. "AT_...ERROR" ends it too. */
static bool EXPECT(const char *WANT, uint32_t WAIT) {
    const uint32_t T0 = MS();
    while (MS() - T0 < WAIT) {
        if (!READ(100)) {
            continue;
        }
        if (strncmp(LINE, WANT, strlen(WANT)) == 0) {
            return true;
        }
        if (strncmp(LINE, "AT_", 3) == 0) {
            ESP_LOGW(TAG, "%s", LINE);
            return false;
        }
    }
    return false;
}

static void WRITE(const char *TEXT) {
    uart_write_bytes(LORA_UART_NUM, TEXT, strlen(TEXT));
}

static bool ASK(const char *COMMAND) {
    WRITE(COMMAND);
    WRITE("\r\n");
    bool OK = EXPECT("OK", 2000);
    if (!OK) {
        ESP_LOGW(TAG, "%s: not accepted", COMMAND);
    }
    return OK;
}

static bool ANSWERS(int TRIES) {
    for (int i = 0; i < TRIES; i++) {
        uart_flush_input(LORA_UART_NUM); // the start text of the module, or answers to noise on the line
        FILLED = 0;
        WRITE("AT\r\n");
        if (EXPECT("OK", 500)) {
            return true;
        }
    }
    return false;
}

static void STOP(void) {
    if (TX_PIN < 0) {
        return;
    }
    if (uart_is_driver_installed(LORA_UART_NUM)) {
        WRITE("AT+PRECV=0\r\n");
        uart_wait_tx_done(LORA_UART_NUM, pdMS_TO_TICKS(500));
        uart_driver_delete(LORA_UART_NUM);
    }
    gpio_reset_pin(TX_PIN);
    gpio_reset_pin(RX_PIN);
    PINS_GIVE(PINS_LORA);
    TX_PIN = -1;
    RX_PIN = -1;
}

static esp_err_t PORT_OPEN(const LORA_SETTINGS_t *S) {
    const uart_config_t U = {.baud_rate = S->BAUD_RATE,
                             .data_bits = UART_DATA_8_BITS,
                             .parity = UART_PARITY_DISABLE,
                             .stop_bits = UART_STOP_BITS_1,
                             .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
                             .source_clk = UART_SCLK_DEFAULT};
    const int8_t PINS[] = {S->TX_PIN, S->RX_PIN};
    if (S->TX_PIN < 0 || S->RX_PIN < 0) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (uart_is_driver_installed(LORA_UART_NUM)) {
        return ESP_ERR_INVALID_STATE; // the GSM task has not given the port back yet
    }
    esp_err_t r = PINS_TAKE(PINS_LORA, PINS, sizeof(PINS));
    if (r != ESP_OK) {
        return r;
    }
    TX_PIN = S->TX_PIN;
    RX_PIN = S->RX_PIN;
    r = uart_param_config(LORA_UART_NUM, &U);
    if (r == ESP_OK) {
        r = uart_set_pin(LORA_UART_NUM, TX_PIN, RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    }
    return r == ESP_OK ? uart_driver_install(LORA_UART_NUM, 2048, 0, 0, NULL, 0) : r;
}

/* The module may still have its factory baud rate. */
static bool MODULE_FIND(const LORA_SETTINGS_t *S) {
    if (ANSWERS(4)) {
        return true;
    }
    if (S->BAUD_RATE == FACTORY_BAUD_RATE || uart_set_baudrate(LORA_UART_NUM, FACTORY_BAUD_RATE) != ESP_OK) {
        return false;
    }
    bool OK = ANSWERS(4);
    if (OK) {
        ESP_LOGW(TAG, "the module uses %d baud, not LORA_BAUD_RATE", FACTORY_BAUD_RATE);
    }
    return OK;
}

static esp_err_t START(const LORA_SETTINGS_t *S) {
    char T[80];
    LONGEST_MS = LORA_FRAME_MS(S);
    FILLED = 0;
    WAITING_N = 0;
    esp_err_t r = PORT_OPEN(S);
    if (r == ESP_OK && !MODULE_FIND(S)) {
        r = ESP_ERR_NOT_FOUND;
    }
    if (r == ESP_OK) {
        ASK("AT+PRECV=0"); // else the module refuses new settings
        WRITE("AT+NWM=?\r\n");
        if (EXPECT("AT+NWM=", 1000) && strcmp(LINE, "AT+NWM=0") != 0) {
            ASK("AT+NWM=0"); // P2P in place of LoRaWAN, the module starts again
            vTaskDelay(pdMS_TO_TICKS(2000));
            ANSWERS(5);
        } else {
            EXPECT("OK", 500);
        }
        snprintf(T, sizeof(T), "AT+P2P=%lu000:%u:%u:%u:8:%d", (unsigned long)S->FREQUENCY_KHZ, S->SPREADING_FACTOR,
                 S->BANDWIDTH_KHZ, S->CODING_RATE - 5, S->POWER_DBM);
        if (!ASK(T)) {
            r = ESP_ERR_NOT_SUPPORTED;
        }
        ASK("AT+SYNCWORD=1424"); // the same as LORA_SX1262.c. An older firmware does not know it
    }
    if (r == ESP_OK && !ASK("AT+PRECV=65534")) {
        r = ESP_ERR_INVALID_RESPONSE;
    }
    ESP_LOGI(TAG, "start: %s", esp_err_to_name(r));
    if (r != ESP_OK) {
        STOP();
    }
    return r;
}

static bool SEND(const uint8_t *FRAME, size_t N) {
    if (N == 0 || N > LORA_FRAME_MAX - 5) { // the limit of the command is 500 characters
        return false;
    }
    ASK("AT+PRECV=0"); // the module does not send while it receives
    WRITE("AT+PSEND=");
    for (size_t i = 0; i < N; i++) {
        char T[3];
        snprintf(T, sizeof(T), "%02X", FRAME[i]);
        WRITE(T);
    }
    WRITE("\r\n");
    bool OK = EXPECT("OK", 2000) && EXPECT(EVENT_TX, LONGEST_MS + 2000);
    ASK("AT+PRECV=65534");
    return OK;
}

static int RECEIVE(uint8_t *FRAME, size_t MAX_N, uint32_t WAIT_MS, int *RSSI) {
    if (WAITING_N == 0) {
        READ(WAIT_MS);
    }
    int N = WAITING_N;
    WAITING_N = 0;
    if (N == 0 || N > (int)MAX_N) {
        return 0;
    }
    memcpy(FRAME, WAITING, N);
    *RSSI = WAITING_RSSI;
    return N;
}

const LORA_RADIO_t LORA_RADIO_UART = {"RAK3172", START, STOP, SEND, RECEIVE};
