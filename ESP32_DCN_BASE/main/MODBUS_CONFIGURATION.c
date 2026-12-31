/*
 * MODBUS_CONFIGURATION.c
 *
 *  Created on: 10-Aug-2026
 *      Author: Acer
 *
 * See MODBUS_CONFIGURATION.h.
 */

#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "GLOBAL_VARIABLE.h"
#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "DCN_API.h"
#include "HEAP_DEBUG.h"
#include "LOGIC.h"
#include "MODBUS_CONFIGURATION.h"
#include "MODBUS_TCP.h"
#include "IO_PINS.h"
#include "PUMP_CONTROL.h"
#include "SETTINGS_TABLE.h"

#define RETRY_PAUSE_MS 100 // the line is free in this time, so other devices are not stopped by a dead one
#define EXCEPTION_SIZE 5   // address, function + 0x80, code, 2 bytes CRC
#define EXCEPTION_ACKNOWLEDGE 5
#define EXCEPTION_SLAVE_BUSY 6

static const char *TAG = "MODBUS";
/* One table for each port, made at the first request. */
static MODBUS_COUNT_t *COUNTS[SERIAL_PORT_COUNT];

uint16_t crc16_modbus(const uint8_t *data, uint16_t length) {

#define CRC_POLY 0xA001    // Polynomial used for CRC-16 (Modbus)
#define CRC_INITIAL 0xFFFF // Initial value
    uint16_t crc = CRC_INITIAL;

    for (uint16_t i = 0; i < length; i++) {
        crc ^= data[i]; // XOR byte into least significant byte of crc

        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ CRC_POLY;
            } else {
                crc >>= 1; // If LSB is not set, just shift right
            }
        }
    }

    return crc;
}

modbus_address_result_t modbus_address_handler(uint32_t address) {

    modbus_address_result_t result = {0, 0, false};

    if (address >= 1 && address <= 9999) {
        // Coils (0xxxx)
        result.FUNCTION_CODE = READ_COILS;
        result.offset = (uint16_t)(address - 1);
        result.valid = true;

    } else if (address >= 10001 && address <= 19999) {
        // Discrete Inputs (1xxxx)
        result.FUNCTION_CODE = READ_DISCRETE_INPUTS;
        result.offset = (uint16_t)(address - 10001);
        result.valid = true;

    } else if ((address >= 30001 && address <= 39999) || (address >= 300001 && address <= 309999)) {
        // Input Registers
        result.FUNCTION_CODE = READ_INPUT_REGISTERS;

        if (address < 100000) { // normal
            result.offset = (uint16_t)(address - 30001);
        } else { // extended
            result.offset = (uint16_t)(address - 300001);
        }

        result.valid = true;

    } else if ((address >= 40001 && address <= 49999) || (address >= 400001 && address <= 409999)) {
        // Holding Registers
        result.FUNCTION_CODE = READ_HOLDING_REGISTERS;

        if (address < 100000) {
            result.offset = (uint16_t)(address - 40001);
        } else {
            result.offset = (uint16_t)(address - 400001);
        }

        result.valid = true;

    } else {
        result.valid = false;
    }

    return result;
}

/* ==================== Modbus TCP ==================== */
bool MODBUS_PORT_FIND(const char *NAME, SERIAL_PORT_t *OUT) {
    if (NAME != NULL && strcmp(NAME, "TCP") == 0) {
        *OUT = PORT_TCP;
        return true;
    }
    if (NAME != NULL && strcmp(NAME, "BOARD") == 0) {
        *OUT = PORT_BOARD;
        return true;
    }
    if (NAME != NULL && strcmp(NAME, "LOGIC") == 0) {
        *OUT = PORT_LOGIC;
        return true;
    }
    return UART_PORT_FIND(NAME, OUT);
}

const char *MODBUS_PORT_NAME(SERIAL_PORT_t PORT) {
    return PORT == PORT_LOGIC ? "LOGIC" : PORT == PORT_BOARD ? "BOARD" : PORT == PORT_TCP ? "TCP" : UART_PORT_NAME(PORT);
}

bool MODBUS_HOST_READ(const cJSON *O, MODBUS_SLAVE_t *S, JSON_WHY_t *WHY) {
    int PORT = MODBUS_TCP_PORT;
    if (!JSON_FIELD_INT(O, "TCP_PORT", 1, 65535, false, &PORT, WHY)) {
        return false;
    }
    S->TCP_PORT = PORT;
    if (!MODBUS_TCP_IP(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "HOST")), &S->IP)) {
        strlcpy(WHY->TEXT, "HOST MUST BE AN IP ADDRESS LIKE 192.168.1.20", sizeof(WHY->TEXT));
        return false;
    }
    return true;
}

/* ==================== counters ==================== */
/* The owner of the line calls it. NULL: no memory, then nothing is counted. */
static MODBUS_COUNT_t *COUNT_OF(const MODBUS_SLAVE_t *S) {
    if (COUNTS[S->PORT] == NULL) {
        MODBUS_COUNT_t *T = MEMORY_GET((MODBUS_SLAVE_MAX + 1) * sizeof(MODBUS_COUNT_t));
        if (T == NULL) {
            return NULL;
        }
        memset(T, 0, (MODBUS_SLAVE_MAX + 1) * sizeof(MODBUS_COUNT_t));
        COUNTS[S->PORT] = T;
    }
    return &COUNTS[S->PORT][S->DEVICE_ID];
}

static void COUNT_ONE(const MODBUS_SLAVE_t *S, bool OK) {
    MODBUS_COUNT_t *C = COUNT_OF(S);
    if (C != NULL) {
        C->TOTAL_COMMUNICATION++;
        C->COMMUNICATION_ERROR = OK ? 0 : C->COMMUNICATION_ERROR + 1;
    }
}

void MODBUS_COUNT_GET(SERIAL_PORT_t PORT, uint8_t DEVICE_ID, MODBUS_COUNT_t *OUT) {
    bool THERE = PORT < SERIAL_PORT_COUNT && DEVICE_ID <= MODBUS_SLAVE_MAX && COUNTS[PORT] != NULL;
    *OUT = THERE ? COUNTS[PORT][DEVICE_ID] : (MODBUS_COUNT_t){0};
}

/* ==================== one exchange ==================== */
typedef struct {
    uint8_t DATA[SERIAL_ANSWER_MAX]; // request, later the answer
    uint16_t LENGTH;                 // request with CRC
    uint16_t EXPECTED;               // answer with CRC
    uint8_t REQUEST[6];              // to compare it with the answer
} FRAME_t;

static const char *EXCEPTION_TEXT(uint8_t CODE) {
    switch (CODE) {
    case 1:
        return "ILLEGAL FUNCTION";
    case 2:
        return "ILLEGAL DATA ADDRESS";
    case 3:
        return "ILLEGAL DATA VALUE";
    case 4:
        return "SLAVE DEVICE FAILURE";
    case EXCEPTION_ACKNOWLEDGE:
        return "ACKNOWLEDGE, THE SLAVE NEEDS MORE TIME";
    case EXCEPTION_SLAVE_BUSY:
        return "SLAVE DEVICE BUSY";
    case 8:
        return "MEMORY PARITY ERROR";
    case 10:
    case 11:
        return "GATEWAY GETS NO ANSWER FROM THE SLAVE";
    default:
        return "UNKNOWN EXCEPTION CODE";
    }
}

bool MODBUS_REFUSED(const char *WHY) {
    for (uint8_t i = 1; WHY != NULL && i <= 12; i++) {
        if (WHY == EXCEPTION_TEXT(i)) {
            return true;
        }
    }
    return false;
}

/* NULL: good answer. AGAIN: another try makes sense. */
static const char *ANSWER_CHECK(const FRAME_t *F, int GOT, bool *AGAIN) {
    const uint8_t *D = F->DATA;
    *AGAIN = true;
    if (GOT <= 0) {
        return "NO ANSWER";
    }
    if (GOT < EXCEPTION_SIZE) {
        return "ANSWER TOO SHORT";
    }
    uint16_t CRC = crc16_modbus(D, GOT - 2);
    if (D[GOT - 2] != (CRC & 0xFF) || D[GOT - 1] != CRC >> 8) {
        return "CRC ERROR";
    }
    if (D[0] != F->REQUEST[0]) {
        return "ANSWER OF ANOTHER SLAVE";
    }
    if (D[1] == (F->REQUEST[1] | 0x80) && GOT == EXCEPTION_SIZE) {
        *AGAIN = D[2] == EXCEPTION_ACKNOWLEDGE || D[2] == EXCEPTION_SLAVE_BUSY;
        return EXCEPTION_TEXT(D[2]);
    }
    if (D[1] != F->REQUEST[1] || GOT != F->EXPECTED) {
        return "ANSWER DOES NOT FIT THE REQUEST";
    }
    /* A read answers with the number of bytes. A write repeats address and value, or address and quantity. */
    bool OK = D[1] <= READ_INPUT_REGISTERS ? D[2] == F->EXPECTED - 5 : memcmp(D, F->REQUEST, sizeof(F->REQUEST)) == 0;
    return OK ? NULL : "ANSWER DOES NOT FIT THE REQUEST";
}

/* ==================== Modbus ASCII ==================== */
/* CHANGE 2026-12-29: Modbus ASCII. REASON: asked for. The frame inside is the same as with RTU: it starts with ":",
 * every byte is sent as two letters, and LRC is there in place of the CRC. */
#define ASCII_MAX (2 * SERIAL_ANSWER_MAX + 8)

static uint8_t LRC(const uint8_t *D, int N) {
    uint8_t X = 0;
    for (int i = 0; i < N; i++) {
        X += D[i];
    }
    return -X;
}

/* DATA has the frame with its CRC, LENGTH bytes. The result is the number of letters. */
static int ASCII_BUILD(const FRAME_t *F, char *OUT) {
    const int N = F->LENGTH - 2;
    int L = snprintf(OUT, ASCII_MAX, ":");
    for (int i = 0; i <= N; i++) {
        L += snprintf(OUT + L, ASCII_MAX - L, "%02X", i < N ? F->DATA[i] : LRC(F->DATA, N));
    }
    return L + snprintf(OUT + L, ASCII_MAX - L, "\r\n");
}

static int HEX_OF(char C) {
    return C >= '0' && C <= '9' ? C - '0' : C >= 'A' && C <= 'F' ? C - 'A' + 10 : C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1;
}

/* The answer comes into DATA with a CRC, so ANSWER_CHECK works as with RTU. */
static const char *ASCII_READ(FRAME_t *F, const char *IN, int GOT, bool *AGAIN) {
    int i = 0, N = 0;
    *AGAIN = true;
    if (GOT <= 0) {
        return "NO ANSWER";
    }
    while (i < GOT && IN[i] != ':') {
        i++;
    }
    for (i++; i + 1 < GOT && HEX_OF(IN[i]) >= 0 && HEX_OF(IN[i + 1]) >= 0 && N < (int)sizeof(F->DATA) - 2; i += 2) {
        F->DATA[N++] = HEX_OF(IN[i]) << 4 | HEX_OF(IN[i + 1]);
    }
    if (N < 4) {
        return "ANSWER TOO SHORT";
    }
    if (LRC(F->DATA, N) != 0) { // with the LRC itself the sum is 0
        return "LRC ERROR";
    }
    uint16_t CRC = crc16_modbus(F->DATA, --N);
    F->DATA[N] = CRC & 0xFF;
    F->DATA[N + 1] = CRC >> 8;
    return ANSWER_CHECK(F, N + 2, AGAIN);
}

/* The line is taken. */
static const char *ASCII_ONCE(const MODBUS_SLAVE_t *S, FRAME_t *F, uint16_t WAIT_MS, bool *AGAIN) {
    char *T = MEMORY_GET(ASCII_MAX);
    if (T == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    const char *WHY = NULL;
    int N = ASCII_BUILD(F, T);
    if (UART_SEND_DATA(S->PORT, (const uint8_t *)T, N) != N) {
        WHY = "REQUEST NOT SENT";
        *AGAIN = true;
    } else if (S->DEVICE_ID != 0) {
        int EXPECTED = 2 * (F->EXPECTED - 1) + 3;
        WHY = ASCII_READ(F, T, UART_RECIEVE_DATA(S->PORT, (uint8_t *)T, EXPECTED, WAIT_MS), AGAIN);
    }
    free(T);
    return WHY;
}

/* One request and its answer. The port is taken only for this time. */
static const char *EXCHANGE_ONCE(const MODBUS_SLAVE_t *S, FRAME_t *F, uint16_t WAIT_MS, bool ASCII, bool *AGAIN) {
    const char *WHY = NULL;
    *AGAIN = false;
    esp_err_t r = UART_BUS_TAKE(S->PORT, NULL, SERIAL_WAIT_MS);
    if (r != ESP_OK) {
        return UART_BUS_TEXT(r);
    }
    UART_FLUSH(S->PORT);
    if (ASCII) {
        WHY = ASCII_ONCE(S, F, WAIT_MS, AGAIN);
    } else if (UART_SEND_DATA(S->PORT, F->DATA, F->LENGTH) != F->LENGTH) {
        WHY = "REQUEST NOT SENT";
        *AGAIN = true;
    } else if (S->DEVICE_ID != 0) {
        WHY = ANSWER_CHECK(F, UART_RECIEVE_DATA(S->PORT, F->DATA, F->EXPECTED, WAIT_MS), AGAIN);
    }
    COUNT_ONE(S, WHY == NULL);
    UART_BUS_GIVE(S->PORT);
    return WHY;
}

/* The answer gets a CRC, so it is checked in the same way as one from a serial line. */
static const char *TCP_ONCE(const MODBUS_SLAVE_t *S, FRAME_t *F) {
    int GOT = 0;
    bool AGAIN;
    memcpy(F->REQUEST, F->DATA, sizeof(F->REQUEST));
    const char *WHY = MODBUS_TCP_EXCHANGE(S, F->DATA, F->LENGTH, sizeof(F->DATA) - 2, &GOT);
    if (WHY != NULL) {
        return WHY;
    }
    uint16_t CRC = crc16_modbus(F->DATA, GOT);
    F->DATA[GOT] = CRC & 0xFF;
    F->DATA[GOT + 1] = CRC >> 8;
    return ANSWER_CHECK(F, GOT + 2, &AGAIN);
}

/* CHANGE 2026-12-29: with the debug setting MODBUS_DEBUG each request and answer is shown.
 * REASON: Czarai wants MODBUS as a line of the debug settings. UART_DEBUG shows the bytes of every protocol. */
static void SHOW(const MODBUS_SLAVE_t *S, const char *WHAT, const FRAME_t *F) {
    if (MODBUS_DEBUG) {
        ESP_LOGI(TAG, "%s slave %d function %02X, %s %d bytes", MODBUS_PORT_NAME(S->PORT), S->DEVICE_ID, F->DATA[1], WHAT,
                 F->LENGTH);
        ESP_LOG_BUFFER_HEX_LEVEL(TAG, F->DATA, F->LENGTH, ESP_LOG_INFO);
    }
}

/* Adds the CRC and tries until there is an answer. NULL: good, the answer is in F->DATA. */
static const char *EXCHANGE(const MODBUS_SLAVE_t *S, FRAME_t *F) {
    PORT_SET_t P;
    const char *WHY = NULL;
    bool AGAIN = false;
    if (S->PORT == PORT_TCP) {
        return TCP_ONCE(S, F);
    }
    if (S->PORT > PORT_TCP) {
        return "THE PORT BOARD CAN ONLY BE READ";
    }
    SETTINGS_GET(UART_PORT_TOPIC(S->PORT), &P);
    bool ASCII = P.PROTOCOL == PROTOCOL_MODBUS_ASCII;
    if (P.ENABLED && P.PROTOCOL != PROTOCOL_MODBUS_RTU && !ASCII) {
        return "PROTOCOL OF THIS PORT IS NOT MODBUS";
    }
    uint8_t *REQUEST = MEMORY_GET(F->LENGTH + 2); // the answer comes into the same buffer
    if (REQUEST == NULL) {
        return "NOT ENOUGH MEMORY";
    }
    uint16_t CRC = crc16_modbus(F->DATA, F->LENGTH);
    F->DATA[F->LENGTH++] = CRC & 0xFF;
    F->DATA[F->LENGTH++] = CRC >> 8;
    memcpy(REQUEST, F->DATA, F->LENGTH);
    memcpy(F->REQUEST, F->DATA, sizeof(F->REQUEST));
    SHOW(S, "request", F);
    int TRIES = S->RETRIES > 0 ? S->RETRIES : P.MAX_RETRY + 1;
    for (int i = 1; i <= TRIES; i++) {
        memcpy(F->DATA, REQUEST, F->LENGTH);
        WHY = EXCHANGE_ONCE(S, F, S->RX_WAIT_TIME > 0 ? S->RX_WAIT_TIME : P.RESPONSE_TIMEOUT_MS, ASCII, &AGAIN);
        if (WHY == NULL || !AGAIN) {
            break;
        }
        ESP_LOGW(TAG, "%s slave %d: %s (%d/%d)", UART_PORT_NAME(S->PORT), S->DEVICE_ID, WHY, i, TRIES);
        if (i < TRIES) {
            vTaskDelay(pdMS_TO_TICKS(RETRY_PAUSE_MS));
        }
    }
    free(REQUEST);
    if (WHY == NULL) {
        F->LENGTH = F->EXPECTED;
        SHOW(S, "answer", F);
    }
    return WHY;
}

/* ==================== read and write ==================== */
static void FRAME_START(FRAME_t *F, const MODBUS_SLAVE_t *S, uint8_t FUNCTION, uint16_t ADDRESS, uint16_t VALUE) {
    F->DATA[0] = S->DEVICE_ID;
    F->DATA[1] = FUNCTION;
    F->DATA[2] = ADDRESS >> 8;
    F->DATA[3] = ADDRESS & 0xFF;
    F->DATA[4] = VALUE >> 8;
    F->DATA[5] = VALUE & 0xFF;
    F->LENGTH = 6;
    F->EXPECTED = 8; // the answer to every write
}

static bool RESULT(const char *REASON, const char **WHY) {
    if (WHY != NULL) {
        *WHY = REASON;
    }
    return REASON == NULL;
}

/* The port BOARD: the water controller, or else the pins of the board. */
static const char *BOARD_READ(uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES) {
    return PUMP_SELECTED() ? PUMP_REGISTERS_READ(ADDRESS, COUNT, VALUES)
                           : IO_PINS_REGISTERS_READ(ADDRESS, COUNT, VALUES);
}

/* CHANGE 2026-12-28: functions 1 and 2 work too, an error answer of the slave ends the wait at once, and it is tried
 * again only if that can help.
 * REASON: 8 coils come in one byte, but two bytes for each were expected. After "ILLEGAL DATA ADDRESS" the program
 * waited the whole time and asked again. */
bool REGISTER_READ_MODBUS_RTU(const MODBUS_SLAVE_t *S, uint8_t REGISTER_FUNCTION, uint16_t STARTING_ADDRESS,
                              uint16_t REGISTER_QUANTITY, uint16_t *VALUES, const char **WHY) {
    FRAME_t F;
    bool BITS = REGISTER_FUNCTION == READ_COILS || REGISTER_FUNCTION == READ_DISCRETE_INPUTS;
    if (!BITS && REGISTER_FUNCTION != READ_HOLDING_REGISTERS && REGISTER_FUNCTION != READ_INPUT_REGISTERS) {
        return RESULT("FUNCTION MUST BE 1 TO 4", WHY);
    }
    if (S->PORT != PORT_TCP && (S->DEVICE_ID < 1 || S->DEVICE_ID > MODBUS_SLAVE_MAX)) {
        return RESULT("SLAVE MUST BE 1 TO 247", WHY);
    }
    if (REGISTER_QUANTITY == 0 || REGISTER_QUANTITY > (BITS ? MODBUS_READ_BITS_MAX : MODBUS_READ_MAX) ||
        STARTING_ADDRESS + REGISTER_QUANTITY > 0x10000) {
        return RESULT("NUMBER OF REGISTERS NOT POSSIBLE", WHY);
    }
    if (S->PORT == PORT_BOARD) {
        return RESULT(BITS ? "ILLEGAL FUNCTION" : BOARD_READ(STARTING_ADDRESS, REGISTER_QUANTITY, VALUES), WHY);
    }
    if (S->PORT == PORT_LOGIC) {
        return RESULT(BITS ? "ILLEGAL FUNCTION"
                           : LOGIC_REGISTERS_READ(S->DEVICE_ID, STARTING_ADDRESS, REGISTER_QUANTITY, VALUES), WHY);
    }
    FRAME_START(&F, S, REGISTER_FUNCTION, STARTING_ADDRESS, REGISTER_QUANTITY);
    F.EXPECTED = 5 + (BITS ? (REGISTER_QUANTITY + 7) / 8 : REGISTER_QUANTITY * 2);
    const char *REASON = EXCHANGE(S, &F);
    for (int i = 0; REASON == NULL && i < REGISTER_QUANTITY; i++) {
        const uint8_t *D = F.DATA + 3;
        VALUES[i] = BITS ? D[i / 8] >> (i % 8) & 1 : D[i * 2] << 8 | D[i * 2 + 1];
    }
    return RESULT(REASON, WHY);
}

bool REGISTER_WRITE_MODBUS_RTU(const MODBUS_SLAVE_t *S, uint8_t WRITE_REGISTER_FUNCTION, uint16_t STARTING_ADDRESS,
                               uint16_t REGISTER_DATA, const char **WHY) {
    FRAME_t F;
    if (WRITE_REGISTER_FUNCTION != WRITE_SINGLE_COIL && WRITE_REGISTER_FUNCTION != WRITE_SINGLE_REGISTER) {
        return RESULT("FUNCTION MUST BE 5 OR 6", WHY);
    }
    if (S->PORT != PORT_TCP && S->DEVICE_ID > MODBUS_SLAVE_MAX) {
        return RESULT("SLAVE MUST BE 0 TO 247", WHY);
    }
    if (S->PORT == PORT_LOGIC) {
        return RESULT(LOGIC_REGISTERS_WRITE(S->DEVICE_ID, STARTING_ADDRESS, 1, &REGISTER_DATA), WHY);
    }
    if (WRITE_REGISTER_FUNCTION == WRITE_SINGLE_COIL) {
        REGISTER_DATA = REGISTER_DATA != 0 ? 0xFF00 : 0; // the only two values that Modbus allows
    }
    FRAME_START(&F, S, WRITE_REGISTER_FUNCTION, STARTING_ADDRESS, REGISTER_DATA);
    return RESULT(EXCHANGE(S, &F), WHY);
}

bool REGISTER_WRITE_MODBUS_RTU_MULTIPLE(const MODBUS_SLAVE_t *S, uint8_t WRITE_REGISTER_FUNCTION,
                                        uint16_t STARTING_ADDRESS, const uint16_t *REGISTER_DATA_ARRAY,
                                        uint16_t TOTAL_REGISTERS_TO_WRITE, const char **WHY) {
    FRAME_t F;
    const uint16_t N = TOTAL_REGISTERS_TO_WRITE;
    bool BITS = WRITE_REGISTER_FUNCTION == WRITE_MULTIPLE_COILS;
    if (!BITS && WRITE_REGISTER_FUNCTION != WRITE_MULTIPLE_REGISTERS) {
        return RESULT("FUNCTION MUST BE 15 OR 16", WHY);
    }
    if (S->PORT != PORT_TCP && S->DEVICE_ID > MODBUS_SLAVE_MAX) {
        return RESULT("SLAVE MUST BE 0 TO 247", WHY);
    }
    if (REGISTER_DATA_ARRAY == NULL || N == 0 || N > (BITS ? MODBUS_WRITE_BITS_MAX : MODBUS_WRITE_MAX) ||
        STARTING_ADDRESS + N > 0x10000) {
        return RESULT("NUMBER OF REGISTERS NOT POSSIBLE", WHY);
    }
    if (S->PORT == PORT_LOGIC) {
        return RESULT(LOGIC_REGISTERS_WRITE(S->DEVICE_ID, STARTING_ADDRESS, N, REGISTER_DATA_ARRAY), WHY);
    }
    FRAME_START(&F, S, WRITE_REGISTER_FUNCTION, STARTING_ADDRESS, N);
    uint8_t BYTES = BITS ? (N + 7) / 8 : N * 2;
    uint8_t *D = F.DATA + 7;
    F.DATA[6] = BYTES;
    memset(D, 0, BYTES);
    for (int i = 0; i < N; i++) {
        if (BITS) {
            D[i / 8] |= (REGISTER_DATA_ARRAY[i] != 0) << (i % 8);
        } else {
            D[i * 2] = REGISTER_DATA_ARRAY[i] >> 8;
            D[i * 2 + 1] = REGISTER_DATA_ARRAY[i] & 0xFF;
        }
    }
    F.LENGTH = 7 + BYTES;
    return RESULT(EXCHANGE(S, &F), WHY);
}

/* ==================== test page ==================== */
typedef struct {
    MODBUS_SLAVE_t SLAVE;
    int FUNCTION, ADDRESS;
} REQUEST_t;

/* PORT, SLAVE, and FUNCTION with ADDRESS, or REGISTER as in the manual of the device (40001). */
static bool REQUEST_READ(const DCN_CHANGE_t *C, REQUEST_t *R, JSON_WHY_t *WHY) {
    int SLAVE = 0;
    uint32_t REGISTER = 0;
    memset(R, 0, sizeof(*R));
    if (!MODBUS_PORT_FIND(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "PORT")), &R->SLAVE.PORT)) {
        strlcpy(WHY->TEXT, "PORT MUST BE TCP OR RS232 OR RS485_1 OR RS485_2 OR RS485_3 OR RS485_4", sizeof(WHY->TEXT));
        return false;
    }
    bool TCP = R->SLAVE.PORT == PORT_TCP;
    if ((TCP && !MODBUS_HOST_READ(C->BODY, &R->SLAVE, WHY)) ||
        !JSON_FIELD_INT(C->BODY, "SLAVE", 0, TCP ? MODBUS_UNIT_MAX : MODBUS_SLAVE_MAX, true, &SLAVE, WHY)) {
        return false;
    }
    R->SLAVE.DEVICE_ID = SLAVE;
    if (cJSON_HasObjectItem(C->BODY, "REGISTER")) {
        if (!JSON_FIELD_U32(C->BODY, "REGISTER", 1, 409999, true, &REGISTER, WHY)) {
            return false;
        }
        modbus_address_result_t M = modbus_address_handler(REGISTER);
        if (!M.valid) {
            strlcpy(WHY->TEXT, "REGISTER MUST BE LIKE 1, 10001, 30001 OR 40001", sizeof(WHY->TEXT));
            return false;
        }
        R->ADDRESS = M.offset;
        R->FUNCTION = M.FUNCTION_CODE;
        return true;
    }
    return JSON_FIELD_INT(C->BODY, "FUNCTION", 1, 16, true, &R->FUNCTION, WHY) &&
           JSON_FIELD_INT(C->BODY, "ADDRESS", 0, 65535, true, &R->ADDRESS, WHY);
}

static void ANSWER_WRITE(DCN_ANSWER_t *A, const REQUEST_t *R, bool OK, const char *WHY, int64_t START_US) {
    MODBUS_COUNT_t N;
    if (!OK) {
        DCN_REFUSE(A, 409, "%s SLAVE %d: %s", MODBUS_PORT_NAME(R->SLAVE.PORT), R->SLAVE.DEVICE_ID, WHY);
        return;
    }
    if (A->DATA == NULL) {
        A->DATA = cJSON_CreateObject();
    }
    MODBUS_COUNT_GET(R->SLAVE.PORT, R->SLAVE.DEVICE_ID, &N);
    cJSON_AddNumberToObject(A->DATA, "TIME_MS", (double)((esp_timer_get_time() - START_US) / 1000));
    cJSON_AddNumberToObject(A->DATA, "TOTAL_COMMUNICATION", N.TOTAL_COMMUNICATION);
    DCN_SAY(A, "GOOD ANSWER FROM THE SLAVE");
}

/* {"PORT":"RS485_1","SLAVE":1,"FUNCTION":3,"ADDRESS":0,"COUNT":10} */
static void READ_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    REQUEST_t R;
    JSON_WHY_t E;
    int COUNT = 1;
    const char *WHY = NULL;
    uint16_t VALUES[MODBUS_READ_MAX];
    int64_t START = esp_timer_get_time();
    if (!REQUEST_READ(C, &R, &E) || !JSON_FIELD_INT(C->BODY, "COUNT", 1, MODBUS_READ_MAX, false, &COUNT, &E)) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
        return;
    }
    bool OK = REGISTER_READ_MODBUS_RTU(&R.SLAVE, R.FUNCTION, R.ADDRESS, COUNT, VALUES, &WHY);
    if (OK) {
        A->DATA = cJSON_CreateObject();
        cJSON *L = cJSON_AddArrayToObject(A->DATA, "VALUES");
        for (int i = 0; i < COUNT; i++) {
            cJSON_AddItemToArray(L, cJSON_CreateNumber(VALUES[i]));
        }
    }
    ANSWER_WRITE(A, &R, OK, WHY, START);
}

/* {"PORT":"RS485_1","SLAVE":1,"FUNCTION":16,"ADDRESS":0,"VALUES":[1,2,3]} */
static void WRITE_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    REQUEST_t R;
    JSON_WHY_t E;
    const char *WHY = NULL;
    uint16_t VALUES[MODBUS_WRITE_MAX];
    const cJSON *L = cJSON_GetObjectItemCaseSensitive(C->BODY, "VALUES");
    int64_t START = esp_timer_get_time();
    int COUNT = cJSON_GetArraySize(L);
    if (!REQUEST_READ(C, &R, &E)) {
        DCN_REFUSE(A, 400, "%s", E.TEXT);
        return;
    }
    bool GOOD = cJSON_IsArray(L) && COUNT >= 1 && COUNT <= MODBUS_WRITE_MAX;
    for (int i = 0; GOOD && i < COUNT; i++) {
        double V = cJSON_GetNumberValue(cJSON_GetArrayItem(L, i));
        GOOD = V >= 0 && V <= 65535 && V == (double)(uint16_t)V; // false for a text too
        VALUES[i] = GOOD ? (uint16_t)V : 0;
    }
    if (!GOOD) {
        DCN_REFUSE(A, 400, "VALUES MUST BE 1 TO %d NUMBERS FROM 0 TO 65535", MODBUS_WRITE_MAX);
        return;
    }
    if (cJSON_HasObjectItem(C->BODY, "REGISTER")) { // 40001: function 6 or 16, coil 1: function 5 or 15
        R.FUNCTION = R.FUNCTION == READ_HOLDING_REGISTERS ? (COUNT == 1 ? 6 : 16)
                     : R.FUNCTION == READ_COILS           ? (COUNT == 1 ? 5 : 15)
                                                          : 0;
    }
    bool ONE = R.FUNCTION == WRITE_SINGLE_COIL || R.FUNCTION == WRITE_SINGLE_REGISTER;
    if ((!ONE && R.FUNCTION != WRITE_MULTIPLE_COILS && R.FUNCTION != WRITE_MULTIPLE_REGISTERS) || (ONE && COUNT > 1)) {
        DCN_REFUSE(A, 400, "FUNCTION MUST BE 5 OR 6 FOR ONE VALUE, 15 OR 16 FOR SEVERAL");
        return;
    }
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%s SLAVE %d ADDRESS %d", MODBUS_PORT_NAME(R.SLAVE.PORT), R.SLAVE.DEVICE_ID,
             R.ADDRESS);
    bool OK = ONE ? REGISTER_WRITE_MODBUS_RTU(&R.SLAVE, R.FUNCTION, R.ADDRESS, VALUES[0], &WHY)
                  : REGISTER_WRITE_MODBUS_RTU_MULTIPLE(&R.SLAVE, R.FUNCTION, R.ADDRESS, VALUES, COUNT, &WHY);
    ANSWER_WRITE(A, &R, OK, WHY, START);
}

void MODBUS_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/modbus/read",
         .PLACE = "MODBUS",
         .APPLY = READ_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_PORT_TEST,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
        {.URI = "/modbus/write",
         .PLACE = "MODBUS",
         .APPLY = WRITE_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_PORT_TEST,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
