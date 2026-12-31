/*
 * MODBUS_TCP.c
 *
 * The connections stay open, because some devices need long for a new one. There are at most CONNECTIONS, the one
 * that waited longest is closed for a new device. One exchange at a time, LOCK protects the list.
 */
#include <errno.h>
#include <fcntl.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "lwip/sockets.h"

#include "ETHERNET_CONFIGURATION.h"
#include "MODBUS_TCP.h"

#define TAG "MODBUS_TCP"
#define CONNECTIONS 4
#define HEAD 6 // number of the request, protocol 0, length

typedef struct {
    bool OPEN;
    int SOCKET;
    uint32_t IP;
    uint16_t PORT;
    int64_t USED_US;
} LINK_t;

static LINK_t LINKS[CONNECTIONS];
static StaticSemaphore_t LOCK_MEMORY;
static SemaphoreHandle_t LOCK;
static uint16_t NUMBER;

bool MODBUS_TCP_IP(const char *TEXT, uint32_t *IP) {
    struct in_addr A;
    char AGAIN[16];
    /* "1.2.3" is an address for lwIP too, but it is more likely a typing error. */
    if (TEXT == NULL || inet_pton(AF_INET, TEXT, &A) != 1 || inet_ntop(AF_INET, &A, AGAIN, sizeof(AGAIN)) == NULL ||
        strcmp(TEXT, AGAIN) != 0) {
        return false;
    }
    uint8_t FIRST = ntohl(A.s_addr) >> 24;
    *IP = A.s_addr;
    return FIRST != 0 && FIRST != 127 && FIRST < 224;
}

static void CLOSE(LINK_t *L) {
    if (L->OPEN) {
        close(L->SOCKET);
    }
    L->OPEN = false;
}

static bool READY(int SOCKET, bool WRITE, int64_t UNTIL) {
    int64_t LEFT = UNTIL - esp_timer_get_time();
    fd_set F;
    FD_ZERO(&F);
    FD_SET(SOCKET, &F);
    struct timeval T = {.tv_sec = LEFT / 1000000, .tv_usec = LEFT % 1000000};
    return LEFT > 0 && select(SOCKET + 1, WRITE ? NULL : &F, WRITE ? &F : NULL, NULL, &T) == 1;
}

static const char *CONNECT(LINK_t *L, const MODBUS_SLAVE_t *S, int64_t UNTIL) {
    struct sockaddr_in A = {.sin_family = AF_INET, .sin_port = htons(S->TCP_PORT), .sin_addr.s_addr = S->IP};
    int ERROR = 0, ON = 1;
    socklen_t N = sizeof(ERROR);
    L->SOCKET = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (L->SOCKET < 0) {
        return "NO FREE CONNECTION";
    }
    L->OPEN = true;
    L->IP = S->IP;
    L->PORT = S->TCP_PORT;
    fcntl(L->SOCKET, F_SETFL, fcntl(L->SOCKET, F_GETFL, 0) | O_NONBLOCK);
    setsockopt(L->SOCKET, IPPROTO_TCP, TCP_NODELAY, &ON, sizeof(ON));
    if (connect(L->SOCKET, (struct sockaddr *)&A, sizeof(A)) == 0) {
        return NULL;
    }
    if (errno != EINPROGRESS || !READY(L->SOCKET, true, UNTIL)) {
        return "NO CONNECTION TO THE DEVICE";
    }
    getsockopt(L->SOCKET, SOL_SOCKET, SO_ERROR, &ERROR, &N);
    return ERROR == 0 ? NULL : "NO CONNECTION TO THE DEVICE";
}

/* false: closed, or not enough bytes until the time is over. */
static bool RECEIVE(int SOCKET, uint8_t *D, int COUNT, int64_t UNTIL) {
    while (COUNT > 0) {
        int N = READY(SOCKET, false, UNTIL) ? recv(SOCKET, D, COUNT, 0) : -1;
        if (N <= 0) {
            return false;
        }
        D += N;
        COUNT -= N;
    }
    return true;
}

/* One request on an open connection. */
static const char *ASK(LINK_t *L, uint8_t *DATA, uint16_t LENGTH, size_t SIZE, int *GOT, int64_t UNTIL) {
    uint8_t F[HEAD + 260];
    uint16_t ID = ++NUMBER;
    if (LENGTH > sizeof(F) - HEAD) {
        return "REQUEST TOO LONG";
    }
    const uint8_t H[HEAD] = {ID >> 8, ID & 0xFF, 0, 0, LENGTH >> 8, LENGTH & 0xFF};
    memcpy(F, H, HEAD);
    memcpy(F + HEAD, DATA, LENGTH);
    if (send(L->SOCKET, F, HEAD + LENGTH, 0) != HEAD + LENGTH) {
        return "REQUEST NOT SENT";
    }
    for (;;) { // until the time is over: a late answer to an older request is left out
        if (!RECEIVE(L->SOCKET, F, HEAD, UNTIL)) {
            return "NO ANSWER";
        }
        size_t N = F[4] << 8 | F[5];
        if (F[2] != 0 || F[3] != 0 || N < 3 || N > sizeof(F) - HEAD || N > SIZE) {
            return "ANSWER IS NOT MODBUS TCP";
        }
        bool MINE = F[0] == ID >> 8 && F[1] == (ID & 0xFF);
        if (!RECEIVE(L->SOCKET, F + HEAD, N, UNTIL)) {
            return "ANSWER TOO SHORT";
        }
        if (MINE) {
            memcpy(DATA, F + HEAD, N);
            *GOT = N;
            return NULL;
        }
    }
}

/* The open connection to this device, or the best place for a new one. */
static LINK_t *PLACE(const MODBUS_SLAVE_t *S) {
    LINK_t *BEST = &LINKS[0];
    for (int i = 0; i < CONNECTIONS; i++) {
        LINK_t *L = &LINKS[i];
        if (L->OPEN && L->IP == S->IP && L->PORT == S->TCP_PORT) {
            return L;
        }
        if (BEST->OPEN && (!L->OPEN || L->USED_US < BEST->USED_US)) {
            BEST = L;
        }
    }
    CLOSE(BEST);
    return BEST;
}

const char *MODBUS_TCP_EXCHANGE(const MODBUS_SLAVE_t *S, uint8_t *DATA, uint16_t LENGTH, size_t SIZE, int *GOT) {
    int64_t WAIT_US = (S->RX_WAIT_TIME > 0 ? S->RX_WAIT_TIME : MODBUS_TCP_WAIT_MS) * 1000LL;
    static portMUX_TYPE ONCE = portMUX_INITIALIZER_UNLOCKED;
    const char *WHY = NULL;
    taskENTER_CRITICAL(&ONCE);
    if (LOCK == NULL) {
        LOCK = xSemaphoreCreateMutexStatic(&LOCK_MEMORY);
    }
    taskEXIT_CRITICAL(&ONCE);
    if (!NETWORK_UP()) {
        return "NO NETWORK";
    }
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(5000)) != pdTRUE) {
        return "BUSY, TRY AGAIN";
    }
    LINK_t *L = PLACE(S);
    /* The device may have closed an old connection. Then it is tried once with a new one. */
    for (int i = L->OPEN ? 0 : 1; i < 2; i++) {
        int64_t UNTIL = esp_timer_get_time() + WAIT_US;
        WHY = L->OPEN ? NULL : CONNECT(L, S, UNTIL);
        if (WHY == NULL) {
            WHY = ASK(L, DATA, LENGTH, SIZE, GOT, UNTIL);
        }
        L->USED_US = esp_timer_get_time();
        if (WHY == NULL) {
            break;
        }
        CLOSE(L);
        if (L->USED_US >= UNTIL) {
            break; // it is there but silent, or not there: another try is for the caller
        }
    }
    xSemaphoreGive(LOCK);
    return WHY;
}
