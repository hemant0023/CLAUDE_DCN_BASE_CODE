/*
 * FCC_API.h
 *
 * One guarded entrance for the dispenser, tank and settings web API.
 * Every route gets the login and permission check, the RS485 lock, the activity
 * log and the same error replies. The write functions take plain text, so the
 * update queue can run the same change later when the dispenser is idle.
 */
#ifndef MAIN_FCC_API_H_
#define MAIN_FCC_API_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>
#include "USERS_CONFIGURATION.h"
#include "USERS_AUTH_API.h"

#define FCC_POST    0x01
#define FCC_PUT     0x02
#define FCC_DELETE  0x04

enum { FCC_BUS_NONE, FCC_BUS_CHANGE, FCC_BUS_LOCK, FCC_BUS_DISPENSER };

typedef struct {
    const char *METHOD;      // "POST", "PUT" or "DELETE"
    const char *URI;         // without query
    const char *QUERY;       // never NULL
    const char *BODY;        // never NULL
    const char *USER_ID;     // never NULL
    const char *USER_NAME;
    const char *ROLE;
} FCC_CHANGE_t;

/* Writes the text for the user to MSG. JSON when it starts with '{'. */
typedef esp_err_t (*FCC_APPLY_FN)(const FCC_CHANGE_t *C, char *MSG, size_t SIZE);

typedef struct {
    const char  *URI;
    esp_err_t  (*GET)(httpd_req_t *req);     // NULL: no GET
    FCC_APPLY_FN APPLY;                      // NULL: no change through the queue
    esp_err_t  (*RAW)(httpd_req_t *req);     // handles its own (large) body instead of APPLY
    uint8_t      METHODS;                    // FCC_POST | FCC_PUT | FCC_DELETE
    USER_PERMISSION_t PERMISSION;            // for changes; GET needs PERM_VIEW_DEVICE
    uint8_t      BUS;                        // FCC_BUS_CHANGE: RS485 lock for changes only; FCC_BUS_LOCK: always; FCC_BUS_DISPENSER: needs a dispenser protocol too
    bool         WEBSOCKET;
    bool         ADMIN_GET;                  // GET needs PERMISSION too
    bool         MASTER_ONLY;                // changes only by the master admin
    USER_PERMISSION_t GET_PERMISSION;        // for GET, when it is not PERM_VIEW_DEVICE
} FCC_ROUTE_t;

void      FCC_API_REGISTER(httpd_handle_t server, const FCC_ROUTE_t *ROUTES, size_t COUNT);
const FCC_ROUTE_t *FCC_API_FIND(const char *URI);
esp_err_t FCC_API_RUN(const FCC_ROUTE_t *R, const FCC_CHANGE_t *C, char *MSG, size_t SIZE);

/* The logged in user of this request; "LOCAL" while user login is switched off. */
bool      FCC_API_USER(httpd_req_t *req, AUTH_CONTEXT_t *CTX);
/*
 * TEXT is the answer. From STATUS 400 on it is the reason and goes out as
 * {"ERROR":{"CODE":"INVALID_FIELD","PLACE":"DISPLAY_1","FIELD":"DISPLAY_POS_ID","REASON":"...","ALLOWED":"1 TO 254"}}
 */
esp_err_t FCC_API_REPLY(httpd_req_t *req, int STATUS, const char *TEXT);
int       FCC_API_STATUS(esp_err_t e);
bool      FCC_API_QUERY(const char *QUERY, const char *KEY, char *OUT, size_t SIZE);
/*
 * Settings pages: GET always answers 200 with the values in use. While nothing is saved these are the
 * standard values of the code. GET ?DEFAULTS=1 answers the standard values and changes nothing.
 * "SAVED" next to the settings tells the page which of the two it has. Passwords are never sent.
 */
bool      FCC_API_DEFAULTS(httpd_req_t *req);
struct cJSON;
esp_err_t FCC_API_SETTINGS(httpd_req_t *req, struct cJSON *ROOT, bool SAVED);
/* Whole request body, to be freed; NULL after an error reply was sent. */
char     *FCC_API_BODY(httpd_req_t *req, size_t MAX);
/* Sends the object as JSON and deletes it. */
esp_err_t FCC_API_JSON(httpd_req_t *req, struct cJSON *ROOT);

#endif /* MAIN_FCC_API_H_ */
