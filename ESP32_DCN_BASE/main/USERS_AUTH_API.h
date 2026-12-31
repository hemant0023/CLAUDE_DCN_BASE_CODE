/*
 * USERS_AUTH_API.h
 *
 * Login, first setup and the one-time tickets for live data.
 *
 *   GET  /api/v1/setup        {"NEEDED":true} as long as there is no master admin
 *   POST /api/v1/setup        {"SETUP_CODE","USER_ID","USER_NAME","USER_PASSWORD"} makes the first master admin
 *   POST /api/v1/login        {"USER_ID","USER_PASSWORD"} gives an access token and a refresh token
 *   POST /api/v1/refresh      header "Authorization: Bearer <refresh token>" gives two new tokens, the old ones end
 *   POST /api/v1/logout       ends this login, both tokens
 *   GET  /api/v1/me           own name, role and rights
 *   PUT  /api/v1/me           {"OLD_PASSWORD","USER_PASSWORD"} own new password, ends all other logins of this user
 *   POST /api/v1/live-ticket  ticket for wss://<device>/api/v1/live?TICKET=, for one use within 30 s
 *
 * All functions run in the task of the web server, so the lists here need no lock.
 *
 * CHANGE 2026-12-28: written new on the present JWT part. Lock after wrong logins, setup, own password, tickets.
 * REASON: PROMPT.md part 7. The lock functions existed but nothing used them.
 */
#ifndef USERS_AUTH_API_H_
#define USERS_AUTH_API_H_

#include <stdbool.h>
#include <esp_http_server.h>
#include "USERS_CONFIGURATION.h"

/* The user of the access token in the request. EXPIRED: the token was good, but its time is over. */
bool AUTH_CHECK(httpd_req_t *req, AUTH_CONTEXT_t *OUT, bool *EXPIRED);
/* Uses up the ticket. false: unknown, used or too old. */
bool LIVE_TICKET_USE(const char *TICKET, AUTH_CONTEXT_t *OUT);
void INIT_USER_AUTH_URI(void);

#endif /* USERS_AUTH_API_H_ */
