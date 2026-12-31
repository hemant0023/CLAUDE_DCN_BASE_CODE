/*
 * DCN_API.h
 *
 * The one entrance of the web API, address /api/v1/<topic>. Every file gives a table of routes. For every request
 * this part checks the origin, the login, the right for the module, the method and the JSON text, writes the
 * activity log and sends all answers in the same format:
 *   {"STATUS":"OK","MESSAGE":"SAVED","SAVED":true,"RESTART":false,"DATA":{}}
 *   {"STATUS":"ERROR","ERROR":{"CODE":"INVALID_VALUE","PLACE":"MQTT","FIELD":"PORT","REASON":"...","ALLOWED":"..."}}
 *
 * All handlers run in the task of the web server, one after the other. An APPLY function of a route with JOB runs in
 * the task of UPDATE_QUEUE.c instead, and the browser gets 202 with the number of the job.
 *
 * CHANGE 2026-12-28: renamed from FCC_API, one address space /api/v1, rights for each module, one answer format.
 * REASON: PROMPT.md part 5 and 7.
 */
#ifndef MAIN_DCN_API_H_
#define MAIN_DCN_API_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <esp_err.h>
#include <esp_http_server.h>
#include "cJSON.h"
#include "JSON_HELPER.h"
#include "USERS_CONFIGURATION.h"

#define DCN_API_BASE "/api/v1"

#define DCN_POST 0x01
#define DCN_PUT 0x02
#define DCN_DELETE 0x04

typedef enum {
    ACCESS_RIGHT,       // login and the right for MODULE
    ACCESS_LOGIN,       // every user who is logged in
    ACCESS_PUBLIC,      // no login
    ACCESS_PUBLIC_READ, // GET without login, a change needs login and right
    ACCESS_LOGIN_READ,  // GET for every user who is logged in, a change needs the right
} DCN_ACCESS_t;

struct DCN_ROUTE;

typedef struct {
    const struct DCN_ROUTE *ROUTE;
    const char *METHOD;         // "POST", "PUT" or "DELETE"
    const char *PATH;           // behind /api/v1, without query, for example "/jobs/12"
    const char *QUERY;          // never NULL
    const cJSON *BODY;          // NULL: nothing was sent. Belongs to the caller
    const AUTH_CONTEXT_t *USER; // never NULL. USER_ID is empty on a public route
    httpd_req_t *REQ;           // NULL in a job
} DCN_CHANGE_t;

/* Filled by the APPLY function. It starts as 200 without text. */
typedef struct {
    int STATUS;             // 200, 201, or an error from 400 on
    bool RESTART;           // the change works after a restart of the device
    uint16_t RETRY_AFTER_S; // for 429
    cJSON *DATA;            // the API sends and deletes it
    const char *PLACE;      // NULL: the place of the route
    char FIELDS[160];       // names of the changed fields, for the activity log
    char TEXT[224];         // message, or the reason of an error
} DCN_ANSWER_t;

typedef void (*DCN_APPLY_FN)(const DCN_CHANGE_t *C, DCN_ANSWER_t *A);

typedef struct DCN_ROUTE {
    const char *URI;                    // behind /api/v1. "/jobs/..." at the end as "/jobs/*": every address below
    const char *PLACE;                  // name for errors and the log
    esp_err_t (*GET)(httpd_req_t *req); // sends its answer itself. NULL: no GET
    DCN_APPLY_FN APPLY;
    esp_err_t (*RAW)(httpd_req_t *req); // instead of APPLY: reads its own large body and sends its answer
    uint8_t METHODS;                    // DCN_POST | DCN_PUT | DCN_DELETE
    uint8_t ACCESS;                     // DCN_ACCESS_t
    uint8_t MODULE;                     // DCN_MODULE_t
    uint8_t RIGHT;                      // for a change. 0: RIGHT_CONFIGURE. GET needs RIGHT_VIEW
    uint8_t ALSO[3];                    // GET: the right VIEW of one of these modules is enough too. 0: none
    bool JOB;                           // APPLY waits for something, so it runs in a task
    bool OWN_LOG;                       // APPLY writes the activity log itself
    const void *MORE;                   // own data of the file that made the route
} DCN_ROUTE_t;

/* LIST must stay valid. The same list may come again after a restart of the web server. */
void DCN_API_REGISTER(const DCN_ROUTE_t *LIST, size_t COUNT);
/* After all routes are there. */
esp_err_t DCN_API_START(httpd_handle_t SERVER);
esp_err_t DCN_API_HANDLE(httpd_req_t *req);
/* A request of the cloud server, see CLOUD_REMOTE.h: USER in place of a login. Only in the task of the web server. */
esp_err_t DCN_API_REMOTE(httpd_req_t *req, const AUTH_CONTEXT_t *USER);
uint32_t DCN_API_CHANGES(void); // grows with each saved setting, also of a job
/* Requests to /api/v1 since the start. REFUSED: 400 to 499. FAILED: 500 and more. */
typedef struct {
    uint32_t ALL, REFUSED, FAILED, AVERAGE_MS, LONGEST_MS;
} DCN_API_COUNT_t;
void DCN_API_COUNT(DCN_API_COUNT_t *OUT);
const DCN_ROUTE_t *DCN_API_FIND(const char *PATH);

/* false: the request comes from a web page of another address. */
bool DCN_API_ORIGIN_OK(httpd_req_t *req);

/* For the functions of the routes */
const DCN_ROUTE_t *DCN_API_ROUTE(httpd_req_t *req);
const AUTH_CONTEXT_t *DCN_API_USER(httpd_req_t *req);
/* One value of the address line. false: not there or longer than OUT. */
bool DCN_API_QUERY(const char *QUERY, const char *KEY, char *OUT, size_t SIZE);
bool DCN_API_QUERY_IS(httpd_req_t *req, const char *KEY); // ?KEY=1
/* LIMIT and OFFSET of a list. false: the reason was sent. */
bool DCN_API_PAGE(httpd_req_t *req, uint32_t MAX_LIMIT, uint32_t *LIMIT, uint32_t *OFFSET);

/* Answers of a GET or RAW function. */
esp_err_t DCN_API_DATA(httpd_req_t *req, cJSON *DATA); // sends and deletes DATA. NULL: 503
esp_err_t DCN_API_SETTINGS(httpd_req_t *req, cJSON *DATA, cJSON *STATE, bool SAVED);
esp_err_t DCN_API_REPLY(httpd_req_t *req, int STATUS, const char *TEXT);
/* For a RAW function: reads the LEFT bytes of the body that were not read, then sends the answer. A browser that is
 * still sending does not see an earlier answer. B is a buffer of the caller, or NULL. */
esp_err_t DCN_API_REFUSE_FILE(httpd_req_t *req, size_t LEFT, void *B, size_t SIZE, int STATUS, const char *TEXT);
/* The answer as a new JSON object, without DATA. DATA moves into it. */
cJSON *DCN_API_ANSWER_JSON(DCN_ANSWER_t *A);

/* Answers of an APPLY function. */
void DCN_REFUSE(DCN_ANSWER_t *A, int STATUS, const char *FORMAT, ...) __attribute__((format(printf, 3, 4)));
void DCN_SAY(DCN_ANSWER_t *A, const char *FORMAT, ...) __attribute__((format(printf, 2, 3)));
int DCN_API_STATUS(esp_err_t e);

/* Runs the APPLY function with the locks of the route and writes the activity log. Used by the jobs too. */
void DCN_API_RUN(const DCN_CHANGE_t *C, DCN_ANSWER_t *A);
/* The JSON text of a request. false: the reason is in WHY. An empty body gives NULL and true. */
bool DCN_API_PARSE(const char *TEXT, cJSON **OUT, JSON_WHY_t *WHY);

#endif /* MAIN_DCN_API_H_ */
