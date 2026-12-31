/*
 * SD_CARD.h
 *
 * The SD card: mounting, watching and the free space. A task looks at the card every few seconds. A card that was
 * taken out is unmounted, and a new one is used without a restart. Its web addresses are in SD_CARD_HTTP.c.
 *
 * Every task that uses files takes the lock first, checks SD_CARD_INITALIZE_SUCCESS_FLAG and closes its files before
 * it gives the lock back. Then the card can be unmounted safely.
 *
 * CHANGE 2026-12-28: the functions for the files of three laboratory instruments are removed, see docs/CHANGES.md.
 * REASON: nothing called them, and their file format fits only these instruments.
 */
#ifndef MAIN_SD_CARD_H_
#define MAIN_SD_CARD_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MOUNT_POINT "/sdcard"

typedef enum {
    SD_CARD_MISSING,
    SD_CARD_NOT_READABLE, // there is a card, but no FAT file system
    SD_CARD_READY,
    SD_CARD_FULL, // no new log data, see SD_CARD_ROOM
} SD_CARD_CONDITION_t;

typedef struct {
    SD_CARD_CONDITION_t CONDITION;
    uint64_t TOTAL_BYTES;
    uint64_t FREE_BYTES;
    uint32_t DELETED; // old log files deleted since the start to get room
} SD_CARD_STATE_t;

/* true: files can be used. Only right while the lock is held. */
extern bool SD_CARD_INITALIZE_SUCCESS_FLAG;

/* Tries to mount the card once and starts the task that watches it. A missing card does not stop the device. */
void INIT_SD_CARD(void);

/* One user of the card at a time. The lock is recursive. false: no lock after 2 s, or after MS. */
bool SD_CARD_Lock(void);
bool SD_CARD_Lock_Wait(uint32_t MS);
void SD_CARD_Unlock(void);

/* A text as the name of a file or folder: letters, digits and -, all else becomes one _. */
void SD_CARD_SAFE_NAME(const char *IN, char *OUT, size_t SIZE);

/* The values of the last look at the card. Does not use the card. */
void SD_CARD_STATE(SD_CARD_STATE_t *OUT);
const char *SD_CARD_CONDITION_NAME(SD_CARD_CONDITION_t CONDITION);

/* true: new log data may be written. A part of the card stays free for the activity log and for messages that wait
 * for a network. When it is used up, the setting SD_FULL_ACTION decides: the oldest log file is deleted, or no more
 * log data are written and an alarm comes. */
bool SD_CARD_ROOM(void);

void SD_CARD_HTTPD_REGISTER_URI(void); // SD_CARD_HTTP.c

#endif /* MAIN_SD_CARD_H_ */
