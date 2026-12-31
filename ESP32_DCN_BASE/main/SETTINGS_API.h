/*
 * SETTINGS_API.h
 *
 * The web pages of the settings topics, one address for each topic, for example /api/v1/mqtt:
 *   GET                  the values in use, and STATE with what the part does now
 *   GET ?DEFAULTS=1      the values of a new device
 *   GET ?SCHEMA=1        names, limits, choices, units and allowed characters
 *   PUT                  only the sent fields change
 *   DELETE               back to the defaults
 * The tables are in SETTINGS_TOPICS.c. SETTINGS_USE() gives new values to the modules.
 *
 * CHANGE 2026-12-28: new file.
 * REASON: every settings page had its own code for reading, checking and saving.
 */
#ifndef MAIN_SETTINGS_API_H_
#define MAIN_SETTINGS_API_H_

#include <esp_err.h>
#include <esp_http_server.h>
#include "cJSON.h"
#include "DCN_API.h"
#include "SETTINGS_TOPICS.h"

/* The own data (.MORE) of a route with SETTINGS_PAGE_GET and SETTINGS_PAGE_APPLY. */
typedef struct {
    SETTINGS_ID_t ID;
    cJSON *(*STATE)(void);                    // what the part does now. May be NULL
    const char *(*REFUSE)(const cJSON *BODY); // the reason why the hardware cannot do this, or NULL
} SETTINGS_PAGE_t;

void SETTINGS_API_REGISTER(void);
esp_err_t SETTINGS_PAGE_GET(httpd_req_t *req);
void SETTINGS_PAGE_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A);

/* For the backup: may this user see (RIGHT_VIEW) or change the topic? The same rights as on its page. A topic without a
 * page is only for the master admin. */
bool SETTINGS_API_MAY(const AUTH_CONTEXT_t *USER, SETTINGS_ID_t ID, uint8_t RIGHT);

/* Gives the saved values of a topic to the modules. Runs in the event task after a change, and at the start. */
void SETTINGS_USE(SETTINGS_ID_t ID);

#endif /* MAIN_SETTINGS_API_H_ */
