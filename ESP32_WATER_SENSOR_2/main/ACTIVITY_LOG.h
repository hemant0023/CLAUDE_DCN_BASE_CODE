/*
 * ACTIVITY_LOG.h
 *
 * One place that records who did what and what went wrong: logins, configuration
 * changes, commands, network changes, errors and restarts.
 *
 * Entries go to a RAM ring at once, so the caller never waits for the SD card. A
 * low priority task then appends them to /sdcard/ACTIVITY_LOG.csv. Without an SD
 * card the newest ACTIVITY_LOG_RING entries stay readable over HTTP until reboot.
 *
 *   GET    /ACTIVITY_LOG?COUNT=40&TYPE=LOGIN   newest entries as JSON (RAM)
 *   GET    /ACTIVITY_LOG?SOURCE=CARD&OFFSET=0&COUNT=50&TYPE=&FROM=&TO=   one page of both files, newest first
 *   GET    /ACTIVITY_LOG?SOURCE=FILE           whole CSV file from the SD card
 *   GET    /ACTIVITY_LOG?SOURCE=OLD            previous CSV file (after rotation)
 */
#ifndef MAIN_ACTIVITY_LOG_H_
#define MAIN_ACTIVITY_LOG_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>

#define ACTIVITY_LOG_RING          40
#define ACTIVITY_LOG_FILE_MAX      (1024 * 1024)       /* two files of this size; a page reads through both */

esp_err_t ACTIVITY_LOG_INIT(void);

/* Safe from any task, not from an interrupt. `user` may be NULL (= SYSTEM). */
bool ACTIVITY_LOG(const char *type, const char *user, const char *message);
bool ACTIVITY_LOGF(const char *type, const char *user, const char *format, ...)
     __attribute__((format(printf, 3, 4)));

/* Waits until everything logged so far is on the SD card, or the time is over. */
bool ACTIVITY_LOG_FLUSH(uint32_t timeout_ms);

/* Logs the reason, flushes the log and restarts. Does not return. */
void ACTIVITY_LOG_RESTART(const char *user, const char *reason) __attribute__((noreturn));
/* Restarts after 1.5 s, so the browser gets its answer first. reason must stay valid (fixed text). */
void ACTIVITY_LOG_RESTART_SOON(const char *reason);

const char *ACTIVITY_LOG_RESET_REASON(void);

/* One page of the log, newest first. */
typedef struct {
    bool     CARD;                 /* the files on the SD card; without card the RAM entries */
    uint32_t OFFSET, COUNT;        /* COUNT 1 or more */
    uint32_t FROM, TO;             /* unix time, 0 = no limit */
    char     TYPE[24];             /* "" = all */
    char     PREFIX[32];           /* start of the message, "" = all */
} ACTIVITY_PAGE_t;
struct cJSON;
/* The array of entries. total: how many match in all pages. from_card may be NULL. */
struct cJSON *ACTIVITY_LOG_PAGE(const ACTIVITY_PAGE_t *q, uint32_t *total, bool *from_card);
/* Takes SOURCE, OFFSET, COUNT, FROM, TO and TYPE of the address line. false: why has the reason. */
bool ACTIVITY_LOG_PAGE_QUERY(httpd_req_t *req, ACTIVITY_PAGE_t *q, char *why, size_t size);

esp_err_t ACTIVITY_LOG_HTTP_REGISTER(httpd_handle_t server);

#endif /* MAIN_ACTIVITY_LOG_H_ */
