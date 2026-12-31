/*
 * USERS_AUTH_API.h
 *
 * HTTP layer for JWT login / refresh / logout / identity, plus the
 * role- and permission-based request guards used by every protected API.
 *
 *   POST /LOGIN    body {"USER_ID":"..","USER_PASSWORD":".."}  -> access + refresh token
 *   POST /REFRESH  Authorization: Bearer <refresh_token>       -> new access + refresh token (rotation)
 *   POST /LOGOUT   Authorization: Bearer <access_token>        -> revokes access (+ optional refresh) token
 *   GET  /ME       Authorization: Bearer <access_token>        -> current identity
 */

#ifndef USERS_AUTH_API_H_
#define USERS_AUTH_API_H_

#include <stdbool.h>
#include "esp_err.h"
#include "esp_http_server.h"
#include "USERS_CONFIGURATION.h"
#include "JWT_AUTH.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- tunables ---- */
#define AUTH_REALM                  "emt"
#define AUTH_CORS_ALLOW_ORIGIN      "*"     /* production: your UI origin, e.g. "https://192.168.4.1" */
#define AUTH_CORS_ALLOW_METHODS     "GET, POST, PUT, PATCH, DELETE, OPTIONS"
#define AUTH_CORS_ALLOW_HEADERS     "Authorization, Content-Type"   /* "*" does NOT cover Authorization */

#define AUTH_MAX_FAILED_ATTEMPTS    5       /* per user, then lock                  */
#define AUTH_LOCKOUT_SEC            60
#define AUTH_FAIL_DELAY_MS          250     /* slows online guessing                */
#define AUTH_LOGIN_BODY_MAX         256

/* ---- implemented in USERS_CONFIGURATION.c (already exist, just not in the header) ---- */

// const char *USER_ROLE_TO_STRING(USER_ROLE_t role);
// bool        AUTH_ROLE_ALLOWED(USER_ROLE_t user_role, USER_ROLE_t required_role);
// bool        ROLE_HAS_PERMISSION(USER_ROLE_t role, USER_PERMISSION_t permission);


/* ---- request guards -------------------------------------------------------
 * Return ESP_OK when the caller is authorised and `ctx` is filled.
 * Otherwise a 401/403 response has ALREADY been sent: the handler must just
 * `return ESP_OK;`.  Call them BEFORE setting any response headers yourself.
 */
esp_err_t JWT_AUTHORIZE_REQUEST(httpd_req_t *req, USER_ROLE_t required_role, AUTH_CONTEXT_t *ctx);
esp_err_t JWT_AUTHORIZE_PERMISSION(httpd_req_t *req, USER_PERMISSION_t permission, AUTH_CONTEXT_t *ctx);

/* CORS + no-store + nosniff headers. Call once per response (guards call it
 * themselves only when they send an error). */
void AUTH_SET_RESPONSE_HEADERS(httpd_req_t *req);

/* ---- handlers ---- */
esp_err_t AUTH_CORS_PREFLIGHT_HANDLER(httpd_req_t *req);
esp_err_t JWT_USER_LOGIN_handler(httpd_req_t *req);
esp_err_t JWT_USER_REFRESH_handler(httpd_req_t *req);
esp_err_t JWT_USER_LOGOUT_handler(httpd_req_t *req);
esp_err_t JWT_USER_ME_handler(httpd_req_t *req);

void send_forbidden(httpd_req_t *req, bool set_common_headers);
void send_unauthorized(httpd_req_t *req, JWT_RESULT_t r, bool set_common_headers);

/* Registers the 8 URIs above on the global `server` (call after the server starts). */
void INIT_USER_AUTH_URI(void);

#ifdef __cplusplus
}
#endif

#endif /* USERS_AUTH_API_H_ */
