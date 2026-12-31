/*
 * STORE_DATA.h
 *
 * Keeps messages on the SD card while they cannot be sent, setting STORE_AND_SEND. The oldest one goes first.
 * MQTT, HTTP and the cloud server have a list each: /sdcard/STORE/MQTT/00000001.TXT and so on, one JSON message a line, at most
 * 256 KB a file. The file POSITION holds how far the list is sent, so a restart loses nothing.
 * After a power cut the last messages may be sent twice. When the limit is reached, the oldest file is deleted.
 * All functions may be called from every task, but only one task for each list takes messages out.
 */
#ifndef MAIN_STORE_DATA_H_
#define MAIN_STORE_DATA_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum { STORE_MQTT, STORE_HTTP, STORE_CLOUD, STORE_COUNT } STORE_LIST_t;

typedef struct {
    bool CARD;           // false: no SD card, nothing can be kept
    uint32_t BYTES;      // waiting to be sent
    uint32_t KEPT, SENT; // messages since the start of the device
    uint32_t LOST;       // could not be written, or deleted because of the limit (counted in files of 256 KB)
} STORE_STATE_t;

bool STORE_PUT(STORE_LIST_t LIST, const char *MESSAGE); // one line, without line breaks
char *STORE_FIRST(STORE_LIST_t LIST);                   // the oldest message, free() it. NULL: none
void STORE_NEXT(STORE_LIST_t LIST);                     // the message of STORE_FIRST is sent
void STORE_STATE(STORE_LIST_t LIST, STORE_STATE_t *OUT);

#endif /* MAIN_STORE_DATA_H_ */
