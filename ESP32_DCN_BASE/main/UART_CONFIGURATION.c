/*
 * UART_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 *
 * See UART_CONFIGURATION.h.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>

#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include "cJSON.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "DCN_API.h"
#include "GLOBAL_VARIABLE.h"
#include "GPIO_CONFIGURATION.h"
#include "REMOTE_DEBUG.h"
#include "SETTINGS_TABLE.h"
#include "UART_CONFIGURATION.h"

#define BUF_SIZE 1024
#define UART_QUEUE_SIZE 20
#define SILENCE_MS 60    // an answer is complete after this silence. Radio and USB converters make short pauses
#define QUIET_CHARS 4    // silence before a request, Modbus asks for 3.5 characters
#define BITS_PER_CHAR 12 // start, 8 data, parity, 2 stop
#define SEND_TEST_MAX 128

static const char *TAG = "SERIAL";
static const char *const NAMES[SERIAL_PORT_COUNT] = {"RS232", "RS485_1", "RS485_2", "RS485_3", "RS485_4"};

/* One line is one UART with one lock. Everything in it is used only by the owner of the lock. */
typedef struct {
    const uart_port_t UART;
    SemaphoreHandle_t LOCK; // recursive
    bool RUNNING;
    uint8_t DEPTH;
    SERIAL_PORT_t PORT; // the port that is selected
    bool SELECTED;      // false: nothing was selected yet
    SERIAL_FORMAT_t FORMAT;
    int64_t LAST_BYTE_US;
} LINE_t;
static LINE_t RS232 = {.UART = RS232_UART_NUM, .PORT = SERIAL_RS232};
static LINE_t RS485 = {.UART = RS485_UART_NUM, .PORT = SERIAL_RS485_1};

static PORT_SET_t SET[SERIAL_PORT_COUNT]; // copies of the settings, changed under the lock of the line
static uint8_t RS485_COUNT = 1;           // 1 or 4
static UART_COUNT_t COUNTS[SERIAL_PORT_COUNT];

static QueueHandle_t RS232_EVENTS = NULL;
static SemaphoreHandle_t RS232_TASK_ENDED = NULL;
static volatile bool RS232_STOP_FLAG = false;
static void (*RS232_LISTENER)(const uint8_t *DATA, size_t LENGTH) = NULL;

static LINE_t *LINE_OF(SERIAL_PORT_t PORT) {
    return PORT == SERIAL_RS232 ? &RS232 : &RS485;
}

static bool IS_MINE(SERIAL_PORT_t PORT) {
    LINE_t *L = LINE_OF(PORT);
    return PORT < SERIAL_PORT_COUNT && L->LOCK != NULL &&
           xSemaphoreGetMutexHolder(L->LOCK) == xTaskGetCurrentTaskHandle() && L->DEPTH > 0 && L->PORT == PORT;
}

/* ==================== names and states ==================== */
const char *UART_PORT_NAME(SERIAL_PORT_t PORT) {
    return PORT < SERIAL_PORT_COUNT ? NAMES[PORT] : "";
}

bool UART_PORT_FIND(const char *NAME, SERIAL_PORT_t *OUT) {
    for (int i = 0; NAME != NULL && i < SERIAL_PORT_COUNT; i++) {
        if (strcmp(NAME, NAMES[i]) == 0) {
            *OUT = i;
            return true;
        }
    }
    return false;
}

SETTINGS_ID_t UART_PORT_TOPIC(SERIAL_PORT_t PORT) {
    return PORT == SERIAL_RS232 ? SET_RS232 : SET_RS485_1 + (PORT - SERIAL_RS485_1);
}

static bool IS_FITTED(SERIAL_PORT_t PORT) {
    return PORT == SERIAL_RS232 || PORT <= RS485_COUNT;
}

const char *UART_PORT_STATUS(SERIAL_PORT_t PORT) {
    if (!IS_FITTED(PORT)) {
        return "NOT FITTED";
    }
    if (!PINS_OK(PORT == SERIAL_RS232 ? PINS_RS232 : PINS_RS485)) {
        return "PIN USED BY ANOTHER PART";
    }
    if (!SET[PORT].ENABLED) {
        return "OFF";
    }
    return LINE_OF(PORT)->RUNNING ? "RUNNING" : "NOT STARTED";
}

void UART_COUNT_GET(SERIAL_PORT_t PORT, UART_COUNT_t *OUT) {
    *OUT = PORT < SERIAL_PORT_COUNT ? COUNTS[PORT] : (UART_COUNT_t){0};
}

const char *UART_BUS_TEXT(esp_err_t e) {
    switch (e) {
    case ESP_OK:
        return "OK";
    case ESP_ERR_NOT_SUPPORTED:
        return "PORT NOT FITTED";
    case ESP_ERR_NOT_ALLOWED:
        return "PORT IS SWITCHED OFF";
    case ESP_ERR_TIMEOUT:
        return "PORT BUSY";
    case ESP_ERR_INVALID_STATE:
        return "PORT NOT STARTED";
    default:
        return "PORT ERROR";
    }
}

/* ==================== format and port select ==================== */
static SERIAL_FORMAT_t FORMAT_OF(const PORT_SET_t *S) {
    static const uart_parity_t PARITIES[] = {UART_PARITY_DISABLE, UART_PARITY_EVEN, UART_PARITY_ODD};
    return (SERIAL_FORMAT_t){
        .BAUD_RATE = S->BAUD_RATE,
        .PARITY = PARITIES[S->PARITY % 3],
        .STOP_BITS = S->STOP_BITS == 2 ? UART_STOP_BITS_2 : UART_STOP_BITS_1,
        .DATA_BITS = S->DATA_BITS == 7 ? UART_DATA_7_BITS : UART_DATA_8_BITS,
    };
}

static bool SAME_FORMAT(const SERIAL_FORMAT_t *A, const SERIAL_FORMAT_t *B) {
    return A->BAUD_RATE == B->BAUD_RATE && A->PARITY == B->PARITY && A->STOP_BITS == B->STOP_BITS &&
           A->DATA_BITS == B->DATA_BITS;
}

static uint32_t CHARS_MS(const LINE_t *L, uint32_t CHARS) {
    return CHARS * BITS_PER_CHAR * 1000 / (L->FORMAT.BAUD_RATE > 0 ? L->FORMAT.BAUD_RATE : 9600) + 1;
}

static esp_err_t FORMAT_APPLY(LINE_t *L, const SERIAL_FORMAT_t *F) {
    esp_err_t r = uart_set_baudrate(L->UART, F->BAUD_RATE);
    if (r == ESP_OK) {
        r = uart_set_parity(L->UART, F->PARITY);
    }
    if (r == ESP_OK) {
        r = uart_set_stop_bits(L->UART, F->STOP_BITS);
    }
    if (r == ESP_OK) {
        r = uart_set_word_length(L->UART, F->DATA_BITS);
    }
    if (r == ESP_OK) { // about 10 ms of data at once, else a slow line looks silent while it receives
        int N = F->BAUD_RATE / 1000;
        r = uart_set_rx_full_threshold(L->UART, N < 1 ? 1 : N > 100 ? 100 : N);
    }
    L->FORMAT = *F;
    return r;
}

static void SEND_OFF(void) {
    gpio_set_level(RS485_DE_PIN, 0);
    gpio_set_level(RS485_RE_PIN, 0);
}

/* TODO: CONFIRM the multiplexer. Now: port 1 to 4 is A + 2 x B, and the enable pin is active at
 * RS485_SELECT_ON_LEVEL. */
static void MULTIPLEXER_SET(SERIAL_PORT_t PORT) {
    uint32_t N = PORT - SERIAL_RS485_1;
    gpio_set_level(RS485_SELECT_ENABLE_PIN, !RS485_SELECT_ON_LEVEL);
    gpio_set_level(RS485_SELECT_A_PIN, N & 1);
    gpio_set_level(RS485_SELECT_B_PIN, N >> 1 & 1);
    esp_rom_delay_us(5);
    gpio_set_level(RS485_SELECT_ENABLE_PIN, RS485_SELECT_ON_LEVEL);
}

/* The one function that selects a port. The lock is taken. UART_SEND_DATA has waited for the last byte already. */
static esp_err_t PORT_SELECT(LINE_t *L, SERIAL_PORT_t PORT, const SERIAL_FORMAT_t *F) {
    bool NEW_PORT = !L->SELECTED || L->PORT != PORT;
    bool NEW_FORMAT = !L->SELECTED || !SAME_FORMAT(&L->FORMAT, F);
    esp_err_t r = ESP_OK;
    if (!NEW_PORT && !NEW_FORMAT) {
        return ESP_OK;
    }
    L->SELECTED = false; // stays so after an error
    if (L == &RS485) {
        SEND_OFF();
        if (NEW_PORT && RS485_COUNT > 1) {
            MULTIPLEXER_SET(PORT);
        }
    }
    if (NEW_FORMAT) {
        r = FORMAT_APPLY(L, F);
    }
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "%s: %s", NAMES[PORT], esp_err_to_name(r));
        return r;
    }
    vTaskDelay(pdMS_TO_TICKS(20)); // the other devices see the end of the old frame
    uart_flush_input(L->UART);
    L->PORT = PORT;
    L->SELECTED = true;
    return ESP_OK;
}

/* ==================== take and give ==================== */
esp_err_t UART_BUS_TAKE(SERIAL_PORT_t PORT, const SERIAL_FORMAT_t *OTHER, uint32_t TIMEOUT_MS) {
    LINE_t *L = LINE_OF(PORT);
    esp_err_t r = ESP_OK;
    if (PORT >= SERIAL_PORT_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    if (L->LOCK == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (xSemaphoreTakeRecursive(L->LOCK, pdMS_TO_TICKS(TIMEOUT_MS)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    if (!IS_FITTED(PORT)) {
        r = ESP_ERR_NOT_SUPPORTED;
    } else if (!SET[PORT].ENABLED) {
        r = ESP_ERR_NOT_ALLOWED;
    } else if (!L->RUNNING || (L->DEPTH > 0 && (L->PORT != PORT || OTHER != NULL))) {
        r = ESP_ERR_INVALID_STATE; // not started, or the outer exchange with another port is not finished
    } else if (L->DEPTH == 0) {
        SERIAL_FORMAT_t F = OTHER != NULL ? *OTHER : FORMAT_OF(&SET[PORT]);
        r = PORT_SELECT(L, PORT, &F);
    }
    if (r != ESP_OK) {
        xSemaphoreGiveRecursive(L->LOCK);
        return r;
    }
    L->DEPTH++;
    return ESP_OK;
}

void UART_BUS_GIVE(SERIAL_PORT_t PORT) {
    if (!IS_MINE(PORT)) {
        return;
    }
    LINE_OF(PORT)->DEPTH--;
    xSemaphoreGiveRecursive(LINE_OF(PORT)->LOCK);
}

/* ==================== send and receive ==================== */
static void SHOW_BYTES(const char *WHAT, SERIAL_PORT_t PORT, const uint8_t *DATA, int LENGTH) {
    if (UART_DEBUG) {
        ESP_LOGI(TAG, "%s %s %d bytes", NAMES[PORT], WHAT, LENGTH);
        ESP_LOG_BUFFER_HEX_LEVEL(TAG, DATA, LENGTH, ESP_LOG_INFO);
    }
}

void UART_FLUSH(SERIAL_PORT_t PORT) {
    if (IS_MINE(PORT)) {
        uart_flush_input(LINE_OF(PORT)->UART);
    }
}

static void WAIT_QUIET(const LINE_t *L) {
    int64_t REST_US = L->LAST_BYTE_US + CHARS_MS(L, QUIET_CHARS) * 1000 - esp_timer_get_time();
    if (REST_US > 0) {
        vTaskDelay(pdMS_TO_TICKS(REST_US / 1000) + 1);
    }
}

int UART_SEND_DATA(SERIAL_PORT_t PORT, const uint8_t *DATA, uint16_t LENGTH) {
    LINE_t *L = LINE_OF(PORT);
    if (!IS_MINE(PORT) || DATA == NULL || LENGTH == 0) {
        return -1;
    }
    WAIT_QUIET(L);
    if (L == &RS485) {
        gpio_set_level(RS485_RE_PIN, 1);
        gpio_set_level(RS485_DE_PIN, 1);
    }
    int SENT = uart_write_bytes(L->UART, DATA, LENGTH);
    esp_err_t r = uart_wait_tx_done(L->UART, pdMS_TO_TICKS(CHARS_MS(L, LENGTH) * 2) + 3);
    if (L == &RS485) {
        SEND_OFF(); // also after an error, or the line stays blocked
    }
    L->LAST_BYTE_US = esp_timer_get_time();
    if (SENT != LENGTH || r != ESP_OK) {
        COUNTS[PORT].ERRORS++;
        ESP_LOGE(TAG, "%s: not sent: %s", NAMES[PORT], esp_err_to_name(r));
        return r == ESP_ERR_TIMEOUT ? 0 : -1;
    }
    COUNTS[PORT].TX += SENT;
    REMOTE_DEBUG_BUS(NAMES[PORT], true, DATA, SENT);
    SHOW_BYTES("sent", PORT, DATA, SENT);
    return SENT;
}

static void RECEIVED(SERIAL_PORT_t PORT, const uint8_t *DATA, int LENGTH) {
    COUNTS[PORT].RX += LENGTH;
    COUNTS[PORT].LAST_RX = time(NULL);
    REMOTE_DEBUG_BUS(NAMES[PORT], false, DATA, LENGTH);
    SHOW_BYTES("received", PORT, DATA, LENGTH);
}

int UART_RECIEVE_DATA(SERIAL_PORT_t PORT, uint8_t *OUT, uint16_t LENGTH, uint32_t WAIT_MS) {
    LINE_t *L = LINE_OF(PORT);
    if (!IS_MINE(PORT) || OUT == NULL || LENGTH == 0) {
        return -1;
    }
    int GOT = 0;
    TickType_t WAIT = pdMS_TO_TICKS(WAIT_MS) + 1;
    const TickType_t SILENCE = pdMS_TO_TICKS(SILENCE_MS + CHARS_MS(L, QUIET_CHARS)) + 1;
    while (GOT < LENGTH) {
        size_t READY = 0;
        uart_get_buffered_data_len(L->UART, &READY);
        size_t WANT = READY < 1 ? 1 : READY > (size_t)(LENGTH - GOT) ? (size_t)(LENGTH - GOT) : READY;
        int N = uart_read_bytes(L->UART, OUT + GOT, WANT, WAIT);
        if (N <= 0) {
            break;
        }
        GOT += N;
        WAIT = SILENCE;
    }
    if (GOT == 0) {
        COUNTS[PORT].ERRORS++;
        return 0;
    }
    L->LAST_BYTE_US = esp_timer_get_time();
    RECEIVED(PORT, OUT, GOT);
    return GOT;
}

/* ==================== RS485 ==================== */
static esp_err_t RS485_START(void) {
    const uart_config_t C = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    }; // PORT_SELECT sets the format of the port
    if (!PINS_OK(PINS_RS485)) {
        ESP_LOGE(TAG, "RS485 not started, see the pin check");
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t r = uart_param_config(RS485_UART_NUM, &C);
    if (r == ESP_OK) {
        r = uart_set_pin(RS485_UART_NUM, RS485_TXD_PIN, RS485_RXD_PIN, RS485_DE_PIN, UART_PIN_NO_CHANGE);
    }
    if (r == ESP_OK) {
        r = uart_driver_install(RS485_UART_NUM, BUF_SIZE * 2, 0, 0, NULL, 0);
    }
    if (r == ESP_OK) {
        r = uart_set_mode(RS485_UART_NUM, UART_MODE_RS485_HALF_DUPLEX);
    }
    /* The program switches DE and RE itself. */
    gpio_set_direction(RS485_RE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(RS485_DE_PIN, GPIO_MODE_OUTPUT);
    SEND_OFF();
    /* CHANGE 2026-12-28: UART0 leaves the pin of the start-up text.
     * REASON: without this it repeats all RS485 data on that pin. */
    gpio_reset_pin(RS485_BOOT_TXD_PIN);
    RS485.RUNNING = r == ESP_OK;
    return r;
}

/* One port or four. The lock is taken. */
static esp_err_t RS485_COUNT_USE(uint8_t COUNT) {
    static const int8_t PINS[] = {RS485_SELECT_A_PIN, RS485_SELECT_B_PIN, RS485_SELECT_ENABLE_PIN};
    if (COUNT == RS485_COUNT) {
        return ESP_OK;
    }
    RS485.SELECTED = false;
    if (COUNT == 1) {
        PINS_GIVE(PINS_RS485_SELECT);
        RS485_COUNT = 1;
        return ESP_OK;
    }
    esp_err_t r = RS485_SELECT_A_PIN < 0 ? ESP_ERR_NOT_SUPPORTED : PINS_TAKE(PINS_RS485_SELECT, PINS, sizeof(PINS));
    for (size_t i = 0; i < sizeof(PINS) && r == ESP_OK; i++) {
        gpio_reset_pin(PINS[i]);
        r = gpio_set_direction(PINS[i], GPIO_MODE_OUTPUT);
    }
    if (r == ESP_OK) {
        RS485_COUNT = COUNT;
    }
    return r;
}

/* ==================== RS232 ==================== */
void UART_RS232_LISTEN(void (*CB)(const uint8_t *DATA, size_t LENGTH)) {
    RS232_LISTENER = CB;
}

/* Data without a request. During an exchange the lock is taken, and the owner reads the data. */
static void RS232_READ(void) {
    uint8_t DATA[128];
    int N = 0;
    if (xSemaphoreTakeRecursive(RS232.LOCK, pdMS_TO_TICKS(100)) != pdTRUE) {
        return;
    }
    do {
        N = uart_read_bytes(RS232.UART, DATA, sizeof(DATA), 0);
        if (N > 0) {
            RS232.LAST_BYTE_US = esp_timer_get_time();
            RECEIVED(SERIAL_RS232, DATA, N);
            if (RS232_LISTENER != NULL) {
                RS232_LISTENER(DATA, N);
            }
        }
    } while (N == sizeof(DATA));
    xSemaphoreGiveRecursive(RS232.LOCK);
}

static void RS232_TASK(void *ARG) {
    uart_event_t E;
    (void)ARG;
    while (!RS232_STOP_FLAG) {
        if (xQueueReceive(RS232_EVENTS, &E, pdMS_TO_TICKS(1000)) != pdTRUE || RS232_STOP_FLAG) {
            continue;
        }
        switch (E.type) {
        case UART_DATA:
            RS232_READ();
            break;
        case UART_FIFO_OVF:
        case UART_BUFFER_FULL:
            COUNTS[SERIAL_RS232].ERRORS++;
            ESP_LOGE(TAG, "RS232: data lost");
            uart_flush_input(RS232.UART);
            break;
        case UART_PARITY_ERR:
        case UART_FRAME_ERR:
            COUNTS[SERIAL_RS232].ERRORS++; // often a wrong baud rate or parity
            break;
        default:
            break;
        }
    }
    xSemaphoreGive(RS232_TASK_ENDED);
    vTaskDelete(NULL);
}

static esp_err_t RS232_START(const PORT_SET_t *S) {
    SERIAL_FORMAT_t F = FORMAT_OF(S);
    const uart_config_t C = {
        .baud_rate = F.BAUD_RATE,
        .data_bits = F.DATA_BITS,
        .parity = F.PARITY,
        .stop_bits = F.STOP_BITS,
        .flow_ctrl = S->FLOW_CONTROL && RS232_CTS_PIN >= 0 ? UART_HW_FLOWCTRL_CTS_RTS : UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 100,
        .source_clk = UART_SCLK_DEFAULT,
    };
    if (!PINS_OK(PINS_RS232)) {
        ESP_LOGE(TAG, "RS232 not started, see the pin check");
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t r = uart_param_config(RS232_UART_NUM, &C);
    if (r == ESP_OK) {
        r = uart_set_pin(RS232_UART_NUM, RS232_TXD_PIN, RS232_RXD_PIN, RS232_RTS_PIN, RS232_CTS_PIN);
    }
    if (r == ESP_OK) {
        r = uart_driver_install(RS232_UART_NUM, BUF_SIZE * 2, 0, UART_QUEUE_SIZE, &RS232_EVENTS, 0);
    }
    if (r != ESP_OK) {
        return r;
    }
    RS232_STOP_FLAG = false;
    if (xTaskCreate(RS232_TASK, "RS232_UART_TASK", 4096, NULL, 10, NULL) != pdPASS) {
        uart_driver_delete(RS232_UART_NUM);
        RS232_EVENTS = NULL;
        return ESP_ERR_NO_MEM;
    }
    gpio_reset_pin(RS232_DTR_PIN);
    gpio_set_direction(RS232_DTR_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(RS232_DTR_PIN, 1); // ready
    RS232.SELECTED = false;
    RS232.RUNNING = true;
    return ESP_OK;
}

static esp_err_t RS232_STOP(void) {
    uart_event_t WAKE = {.type = UART_EVENT_MAX};
    if (!RS232.RUNNING) {
        return ESP_OK;
    }
    RS232_STOP_FLAG = true;
    xQueueSend(RS232_EVENTS, &WAKE, 0); // a full queue wakes the task too
    if (xSemaphoreTake(RS232_TASK_ENDED, pdMS_TO_TICKS(3000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    RS232.RUNNING = false;
    gpio_set_level(RS232_DTR_PIN, 0);
    esp_err_t r = uart_driver_delete(RS232_UART_NUM);
    RS232_EVENTS = NULL;
    return r;
}

static esp_err_t RS232_USE(void) {
    PORT_SET_t S;
    SETTINGS_GET(SET_RS232, &S);
    esp_err_t r = RS232_STOP();
    if (r != ESP_OK) {
        return r;
    }
    SET[SERIAL_RS232] = S;
    return S.ENABLED ? RS232_START(&S) : ESP_OK;
}

/* ==================== settings and start ==================== */
static esp_err_t RS485_USE(void) {
    _Static_assert(RS485_PORT_COUNT == 1 || (RS485_PORT_COUNT == RS485_PORTS_MAX && RS485_SELECT_A_PIN >= 0),
                   "RS485_PORT_COUNT must be 1, or 4 with the pins of the multiplexer");
    esp_err_t r = RS485_COUNT_USE(RS485_PORT_COUNT);
    for (int i = SERIAL_RS485_1; i <= SERIAL_RS485_4; i++) {
        SETTINGS_GET(UART_PORT_TOPIC(i), &SET[i]); // the next UART_BUS_TAKE uses the new format
    }
    return r;
}

/* CHANGE 2026-12-28: waits 5 s at most.
 * REASON: this runs in the event task, which must not wait long. SETTINGS_API.c tries again. */
esp_err_t UART_SETTINGS_USE(SETTINGS_ID_t ID) {
    LINE_t *L = ID == SET_RS232 ? &RS232 : &RS485;
    if (L->LOCK == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (xSemaphoreTakeRecursive(L->LOCK, pdMS_TO_TICKS(5000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    esp_err_t r = L == &RS232 ? RS232_USE() : RS485_USE();
    xSemaphoreGiveRecursive(L->LOCK);
    return r;
}

esp_err_t UART_START(void) {
    if (RS485.LOCK != NULL) {
        return ESP_OK; // already started
    }
    RS232.LOCK = xSemaphoreCreateRecursiveMutex();
    RS485.LOCK = xSemaphoreCreateRecursiveMutex();
    RS232_TASK_ENDED = xSemaphoreCreateBinary();
    if (RS232.LOCK == NULL || RS485.LOCK == NULL || RS232_TASK_ENDED == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t r = RS485_START();
    esp_err_t r2 = UART_SETTINGS_USE(SET_RS485_1);
    esp_err_t r3 = UART_SETTINGS_USE(SET_RS232);
    return r != ESP_OK ? r : r2 != ESP_OK ? r2 : r3;
}

/* ==================== test page: send a text or bytes ==================== */
static int HEX_READ(const char *T, uint8_t *OUT, int SIZE) {
    int N = 0;
    while (*T != '\0') {
        unsigned V;
        if (*T == ' ') {
            T++;
            continue;
        }
        if (N >= SIZE || strspn(T, "0123456789abcdefABCDEF") < 2 || sscanf(T, "%2x", &V) != 1) {
            return -1;
        }
        OUT[N++] = V;
        T += 2;
    }
    return N;
}

static cJSON *BYTES_JSON(const uint8_t *D, int N) {
    char HEX[SERIAL_ANSWER_MAX * 3 + 1] = "", TEXT[SERIAL_ANSWER_MAX + 1] = "";
    for (int i = 0; i < N; i++) {
        snprintf(HEX + i * 3, sizeof(HEX) - i * 3, "%02X ", D[i]);
        TEXT[i] = D[i] >= 32 && D[i] < 127 ? D[i] : '.';
    }
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "BYTES", N);
    cJSON_AddStringToObject(O, "HEX", HEX);
    cJSON_AddStringToObject(O, "TEXT", TEXT);
    return O;
}

/* {"PORT":"RS232","TEXT":"HELLO"} or {"PORT":"RS485_1","HEX":"01 03 00 00 00 01 84 0A"} */
static void SEND_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const char *NAME = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "PORT"));
    const char *TEXT = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "TEXT"));
    const char *HEX = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "HEX"));
    uint8_t DATA[SERIAL_ANSWER_MAX];
    SERIAL_PORT_t PORT;
    PORT_SET_t S;
    if (!UART_PORT_FIND(NAME, &PORT)) {
        DCN_REFUSE(A, 400, "PORT MUST BE RS232 OR RS485_1 OR RS485_2 OR RS485_3 OR RS485_4");
        return;
    }
    if ((TEXT == NULL) == (HEX == NULL) || cJSON_GetArraySize(C->BODY) != 2) {
        DCN_REFUSE(A, 400, "TEXT MUST BE THERE, OR HEX, BUT NOT BOTH");
        return;
    }
    int N = HEX != NULL ? HEX_READ(HEX, DATA, SEND_TEST_MAX) : (int)strlcpy((char *)DATA, TEXT, SEND_TEST_MAX + 1);
    if (N < 1 || N > SEND_TEST_MAX) {
        DCN_REFUSE(A, 400, "%s MUST BE 1 TO %d BYTES", HEX != NULL ? "HEX" : "TEXT", SEND_TEST_MAX);
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%s, %d bytes", NAME, N);
    SETTINGS_GET(UART_PORT_TOPIC(PORT), &S);
    esp_err_t r = UART_BUS_TAKE(PORT, NULL, SERIAL_WAIT_MS);
    if (r != ESP_OK) {
        DCN_REFUSE(A, r == ESP_ERR_TIMEOUT ? 503 : 409, "%s: %s", NAME, UART_BUS_TEXT(r));
        return;
    }
    UART_FLUSH(PORT);
    bool OK = UART_SEND_DATA(PORT, DATA, N) == N;
    int GOT = OK ? UART_RECIEVE_DATA(PORT, DATA, sizeof(DATA), S.RESPONSE_TIMEOUT_MS) : 0;
    UART_BUS_GIVE(PORT);
    if (!OK) {
        DCN_REFUSE(A, 503, "%s: NOT SENT", NAME);
        return;
    }
    A->DATA = BYTES_JSON(DATA, GOT > 0 ? GOT : 0);
    DCN_SAY(A, GOT > 0 ? "SENT, ANSWER RECEIVED" : "SENT, NO ANSWER");
}

void UART_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/serial/send",
         .PLACE = "SERIAL",
         .APPLY = SEND_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_PORT_TEST,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
    };
    DCN_API_REGISTER(R, 1);
}
