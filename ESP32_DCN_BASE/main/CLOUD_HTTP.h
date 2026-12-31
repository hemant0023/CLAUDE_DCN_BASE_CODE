/*
 * CLOUD_HTTP.h
 *
 * Sends the live data of the device to a web service, settings in /api/v1/http. It works when SERVER_URL is not empty.
 * The part SENDER is also used by CLOUD_SERVER.c.
 * Over WiFi or Ethernet.
 */
#ifndef MAIN_CLOUD_HTTP_H_
#define MAIN_CLOUD_HTTP_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "FCC_NETWORK.h"
#include "STORE_DATA.h"

typedef struct {
    char TEXT[40], LAST_ERROR[80];
    uint32_t LAST_SYNC;
} SENDER_STATUS_t;

/* NULL when the server took it, else the reason, mostly in WHY. */
typedef const char *(*SENDER_SEND_t)(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N);

/* A connection to a server. It belongs to one task. */
#define HTTP_ANSWER_MAX (40 * 1024)
typedef struct {
    struct esp_http_client *CLIENT; // NULL: not open
    uint32_t CRC;                   // of the settings it was opened with
    char *CA, *CERT, *KEY;          // the client keeps only pointers to them
    int FLAGS;                      // what was wrong with the certificate of the server
    bool WANTED;                    // set it to get ANSWER
    bool TOO_LONG;
    char *ANSWER;                   // text of the last answer, valid until the next message. NULL: none
    size_t GOT;
} HTTP_LINK_t;

/* One server that gets the live data and the measured values. Each has its own task, queue and list on the SD card. */
typedef struct {
    const char *NAME;                // for the activity log
    const char *TASK_NAME;
    STORE_LIST_t LIST;
    void (*LOAD)(HTTP_SETTINGS_t *); // the saved settings
    SENDER_SEND_t SEND;
    SENDER_SEND_t TRY;               // for the test button. NULL: SEND
    const char *(*IDLE)(const HTTP_SETTINGS_t *S, char *WHY, size_t N); // called each second while it is on and there is a network. May be NULL
    void (*OFF)(void);               // called while it is switched off. May be NULL
    SemaphoreHandle_t LOCK;          // protects ST
    QueueHandle_t QUEUE;             // char *, measured values
    SENDER_STATUS_t ST;
} SENDER_t;

esp_err_t SENDER_START(SENDER_t *X);
void SENDER_DATA(SENDER_t *X, const char *JSON);
bool SENDER_TEST(SENDER_t *X, char *TEXT, size_t N);
void SENDER_STATUS(SENDER_t *X, SENDER_STATUS_t *OUT);
/* Leaves the connection open for the next message. After an error it is closed. */
const char *HTTP_SEND_ON(HTTP_LINK_t *L, const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N);
void HTTP_CLOSE(HTTP_LINK_t *L);
const char *HTTP_SEND(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N); // one request

esp_err_t CLOUD_HTTP_START(void);
/* Sends measured values, or keeps them on the SD card. Copies and returns at once. */
void CLOUD_HTTP_DATA(const char *JSON);
bool CLOUD_HTTP_TEST(char *TEXT, size_t N); // sends once with the saved settings, TEXT is the result
void      CLOUD_HTTP_STATUS(SENDER_STATUS_t *OUT);

#endif /* MAIN_CLOUD_HTTP_H_ */
