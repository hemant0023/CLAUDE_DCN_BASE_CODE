/*
 * SMTP_CLIENT.h
 *
 * Sends one email through an SMTP server. Port 465 is encrypted from the start, every other port with STARTTLS. The
 * certificate of the server is always checked. A server without encryption is only used when no user name is set, so
 * the password never goes over the network in plain text.
 */
#ifndef MAIN_SMTP_CLIENT_H_
#define MAIN_SMTP_CLIENT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "SETTINGS_TOPICS.h"

typedef struct {
    const char *HOST;
    uint16_t PORT;
    const char *USER;   // empty: no login
    const char *SECRET; // never logged
    const char *FROM;
    const char (*TO)[EMAIL_LEN + 1]; // COUNT places, empty ones are left out
    int COUNT;
    const char *SUBJECT;
    const char *TEXT; // lines end with \n
} SMTP_MAIL_t;

/* Waits up to about a minute, only for a job or a task of its own. WHY is the result as a text. */
bool SMTP_SEND(const SMTP_MAIL_t *MAIL, char *WHY, size_t SIZE);

#endif /* MAIN_SMTP_CLIENT_H_ */
