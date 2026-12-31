#include "PUMP_CONTROL.h"
/*
 * USERS_AUTH_API.c
 *
 * JWT session handling for the ESP32 web API.
 * Replaces the Basic-auth AUTHENTICATE_REQUEST / AUTHORIZE_REQUEST /
 * USER_LOGIN_handler that used to live in USERS_CONFIGURATION.c.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "cJSON.h"
#include "mbedtls/platform_util.h"

#include "HTTP_SERVER.h"          /* extern httpd_handle_t server */
#include "USERS_AUTH_API.h"
#include "JWT_AUTH.h"

static const char *TAG_AUTH = "USER_AUTH";

/* internal pseudo result: no Authorization header at all */
#define AUTH_MISSING_TOKEN   ((JWT_RESULT_t)100)

/* ================================================================== */
/* Small response helpers                                              */
/* ================================================================== */

void AUTH_SET_RESPONSE_HEADERS(httpd_req_t *req){

    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin",   AUTH_CORS_ALLOW_ORIGIN);
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods",  AUTH_CORS_ALLOW_METHODS);
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers",  AUTH_CORS_ALLOW_HEADERS);
    httpd_resp_set_hdr(req, "Access-Control-Expose-Headers", "Retry-After, WWW-Authenticate");
    httpd_resp_set_hdr(req, "Cache-Control",                 "no-store");
    httpd_resp_set_hdr(req, "Pragma",                        "no-cache");
    httpd_resp_set_hdr(req, "X-Content-Type-Options",        "nosniff");
    httpd_resp_set_hdr(req, "X-Frame-Options",               "DENY");
}

static esp_err_t send_json(httpd_req_t *req, const char *status, const char *json){

    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

/* 401 with RFC 6750 WWW-Authenticate. Only coarse reasons reach the client. */

void send_unauthorized(httpd_req_t *req, JWT_RESULT_t r, bool set_common_headers){
   
    if (set_common_headers) AUTH_SET_RESPONSE_HEADERS(req);

    const char *code;
    const char *www;

    if (r == AUTH_MISSING_TOKEN) {
        code = "missing_token";
        www  = "Bearer realm=\"" AUTH_REALM "\"";
    } else if (r == JWT_ERR_EXPIRED) {
        code = "token_expired";
        www  = "Bearer realm=\"" AUTH_REALM "\", error=\"invalid_token\", error_description=\"expired\"";
    } else {
        code = "invalid_token";
        www  = "Bearer realm=\"" AUTH_REALM "\", error=\"invalid_token\"";
    }

    char body[80];
    snprintf(body, sizeof(body), "{\"authenticated\":false,\"error\":\"%s\"}", code);

    httpd_resp_set_hdr(req, "WWW-Authenticate", www);
    send_json(req, "401 Unauthorized", body);
}

void send_forbidden(httpd_req_t *req, bool set_common_headers){
    
    if (set_common_headers) AUTH_SET_RESPONSE_HEADERS(req);
    send_json(req, "403 Forbidden", "{\"authenticated\":true,\"error\":\"access_denied\"}");
}

/* Bounded body read into a caller buffer (always NUL terminated). */
static esp_err_t read_body(httpd_req_t *req, char *buf, size_t buf_size, size_t *out_len){

    size_t total = req->content_len;
    if (total == 0 || total >= buf_size){
     ESP_LOGE(TAG_AUTH, "read_body: content_len=%zu exceeds buffer size %zu", total, buf_size);
     return ESP_ERR_INVALID_SIZE;
    }

    size_t got = 0;
    int timeouts = 0;
    while (got < total) {
        int r = httpd_req_recv(req, buf + got, total - got);
        if (r == HTTPD_SOCK_ERR_TIMEOUT) {
            if (++timeouts > 3) return ESP_ERR_TIMEOUT;
            continue;
        }
        if (r <= 0) return ESP_FAIL;
        got += (size_t)r;
    }
    buf[got] = '\0';
    if (out_len) *out_len = got;
    return ESP_OK;
}

/* ================================================================== */
/* User lookup + credential check                                      */
/* ================================================================== */

/* Exact match, includes index 0 (MASTER_ADMIN). */
static int find_user_index(const char *user_id){

    if (!user_id || user_id[0] == '\0') return -1;
    for (int i = 0; i < MAX_USERS; i++) {
        if (USER_CONFIG_DATA.USERS[i].USER_ID[0] != '\0' && strncmp(USER_CONFIG_DATA.USERS[i].USER_ID, user_id, USER_ID_MAX_LEN + 1) == 0) {
           ESP_LOGI("find_user_index", "Duplicate USER_ID found : %s ",user_id);
            return i;
        }
         ESP_LOGI("find_user_index", "SEARCHING USER_ID... : %s/%s ",user_id,USER_CONFIG_DATA.USERS[i].USER_ID);
    }

    ESP_LOGW("find_user_index", "FAILED TO fINF Duplicate USER_ID  : %s ",user_id);
    return -1;
}

/* Constant-time on both "wrong password" and "unknown user". */
static bool verify_password(int idx, const char *password)
{
    uint8_t a[USER_PASSWORD_MAX_LEN + 1] = {0};
    uint8_t b[USER_PASSWORD_MAX_LEN + 1] = {0};

    if (idx >= 0) {
        memcpy(a, USER_CONFIG_DATA.USERS[idx].USER_PASSWORD, USER_PASSWORD_MAX_LEN);
    }
        memcpy(b, password, strnlen(password, USER_PASSWORD_MAX_LEN));

    bool equal = JWT_CONSTANT_TIME_EQUAL(a, b, sizeof(a));
    bool has_pw = (a[0] != '\0');

    mbedtls_platform_zeroize(a, sizeof(a));
    mbedtls_platform_zeroize(b, sizeof(b));
    return equal && has_pw && idx >= 0;
}

/* ================================================================== */
/* Brute-force lockout (per user slot, + one bucket for unknown IDs)   */
/* Single HTTP server task => no extra locking needed.                 */
/* ================================================================== */

typedef struct {
    uint8_t  fails;
    uint32_t locked_until;      /* uptime seconds, 0 = not locked */
} lockout_t;
// here are two important design decisions in your implementation:
// 1. Each known user has an independent failure counter.
// 2. All unknown user IDs share one additional failure counter, called the unknown-user bucket.
//If you only count failures for registered users, these attempts will not be associated with any registered user.
//Therefore, your code uses one extra bucket to count failed attempts for all unknown IDs.
static lockout_t s_lockout[MAX_USERS + 1];

static uint32_t uptime_sec(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000000LL);
}
// USER_ID = ADMIN123
// USER_ID = TEST456
// USER_ID = UNKNOWN1
// USER_ID = UNKNOWN2
//This function decides which lockout entry should be used.
static unsigned lockout_bucket(int idx)
{    
    //0 - MAX_USERS KNOWN USERS ELSE MAX_USERS UNKNOWN USER BUCKET Notice that every unknown user goes to bucket 10.

    return (idx >= 0) ? (unsigned)idx : (unsigned)MAX_USERS;
}

static bool lockout_is_locked(unsigned b, uint32_t *retry_after)
{
    lockout_t *e = &s_lockout[b];
    if (e->locked_until == 0) return false;

    uint32_t now = uptime_sec();
    if (now >= e->locked_until) {
        memset(e, 0, sizeof(*e));
        return false;
    }
    *retry_after = e->locked_until - now;
    return true;
}

static void lockout_record_failure(unsigned b)
{
    lockout_t *e = &s_lockout[b];
    if (e->fails < 255) e->fails++;
    if (e->fails >= AUTH_MAX_FAILED_ATTEMPTS) {
        e->locked_until = uptime_sec() + AUTH_LOCKOUT_SEC;
        if (e->locked_until == 0) e->locked_until = 1;
        ESP_LOGW(TAG_AUTH, "login locked for %d s (bucket %u)", AUTH_LOCKOUT_SEC, b);
    }
}

static void lockout_reset(unsigned b)
{
    memset(&s_lockout[b], 0, sizeof(s_lockout[b]));
}

/* ================================================================== */
/* Request authentication                                              */
/* ================================================================== */

/* Verifies "Authorization: Bearer <jwt>", then re-checks the user against the
 * live user table, so deleting a user or changing his role takes effect on
 * the very next request instead of when the token expires. */
static JWT_RESULT_t JWT_authenticate(httpd_req_t *req, JWT_TOKEN_TYPE_t type,AUTH_CONTEXT_t *ctx, JWT_CLAIMS_t *claims){
    
    memset(ctx, 0, sizeof(*ctx));
    memset(claims, 0, sizeof(*claims));

    size_t hl = httpd_req_get_hdr_value_len(req, "Authorization");
    if (hl == 0) return AUTH_MISSING_TOKEN;
    if (hl > JWT_MAX_TOKEN_LEN + 8) return JWT_ERR_FORMAT;

    char hdr[JWT_MAX_TOKEN_LEN + 16];
    if (httpd_req_get_hdr_value_str(req, "Authorization", hdr, sizeof(hdr)) != ESP_OK) {
        return JWT_ERR_FORMAT;
    }

    const char *token = NULL;
    if (!JWT_EXTRACT_BEARER(hdr, &token)){
        mbedtls_platform_zeroize(hdr, sizeof(hdr));return JWT_ERR_FORMAT;
    }

    JWT_RESULT_t r = JWT_VERIFY(token, type, claims);
    mbedtls_platform_zeroize(hdr, sizeof(hdr));
    if (r != JWT_OK) return r;

    int idx = find_user_index(claims->sub);
    if (idx < 0) return JWT_ERR_REVOKED;                       /* user was deleted */

    const user_record_t *u = &USER_CONFIG_DATA.USERS[idx];
    if(strcmp(claims->role, USER_ROLE_TO_STRING(u->USER_ROLE)) != 0){
        return JWT_ERR_CLAIMS;                                 /* role changed -> re-login */
    }

    ctx->authenticated = true;
    ctx->user_index    = (uint8_t)idx;
    ctx->role          = u->USER_ROLE;
    snprintf(ctx->USER_ID,   sizeof(ctx->USER_ID),   "%s", u->USER_ID);
    snprintf(ctx->USER_NAME, sizeof(ctx->USER_NAME), "%s", u->USER_NAME);
    return JWT_OK;
}

// SINGLE ROLE 
//#include "USERS_AUTH_API.h"
//#include "JWT_AUTH.h"
//  USER_ROLE_USER = 0,
//     USER_ROLE_GUEST,
//     USER_ROLE_ADMIN,
//     USER_ROLE_OPERATOR_ADMIN,
//     USER_ROLE_MASTER_ADMIN

//   AUTH_CONTEXT_t ctx;
// esp_err_t ert = JWT_AUTHORIZE_REQUEST(req,USER_ROLE_MASTER_ADMIN,&ctx);
// if(ert != ESP_OK){
//       ESP_LOGW("JWT_AUTHORIZE_REQUEST", "Authorization failed for user=%s role=%d required=%d uri=%s",ctx->USER_ID, ctx->role, required_role, req->uri);
//     return ESP_ERR_INVALID_STATE;
// }

//JWT_AUTHORIZE_PERMISSION(req, USER_PERMISSION_t permission,&ctx)

static void audit_access(httpd_req_t *req,const char *user,bool allowed) {
    char message[96];
    size_t n=strcspn(req->uri,"?");
    if(n>70)n=70;
    snprintf(message,sizeof(message),"HTTP method=%d %.*s",(int)req->method,(int)n,req->uri);
    PUMP_ACTIVITY_LOG(allowed?"REMOTE_ACCESS":"REMOTE_DENIED",user,message);
}
esp_err_t JWT_AUTHORIZE_REQUEST(httpd_req_t *req, USER_ROLE_t required_role, AUTH_CONTEXT_t *ctx){

    if (!req || !ctx) return ESP_ERR_INVALID_ARG;

    JWT_CLAIMS_t claims;
    JWT_RESULT_t r = JWT_authenticate(req, JWT_TYPE_ACCESS,ctx, &claims);
    if (r != JWT_OK) {
        ESP_LOGW(TAG_AUTH, "401 %s", JWT_RESULT_TO_STRING(r));
        audit_access(req,"UNKNOWN",false);
        send_unauthorized(req, r, true);
        return ESP_ERR_INVALID_STATE;
    }

    if (required_role == USER_ROLE_NONE) {
        audit_access(req,ctx->USER_ID,true); return ESP_OK;  // no role check needed
    }

    if (!AUTH_ROLE_ALLOWED(ctx->role, required_role)) {
        ESP_LOGW(TAG_AUTH, "403 user=%s role=%d required=%d",ctx->USER_ID, ctx->role, required_role);
        audit_access(req,ctx->USER_ID,false);
        send_forbidden(req, true);
        return ESP_ERR_INVALID_STATE;
    }
    audit_access(req,ctx->USER_ID,true); return ESP_OK;
}

esp_err_t JWT_AUTHORIZE_PERMISSION(httpd_req_t *req, USER_PERMISSION_t permission, AUTH_CONTEXT_t *ctx){
    
    if (!req || !ctx) return ESP_ERR_INVALID_ARG;
    
    JWT_CLAIMS_t claims;
    JWT_RESULT_t r = JWT_authenticate(req, JWT_TYPE_ACCESS, ctx, &claims);
    if (r != JWT_OK) {
        ESP_LOGW(TAG_AUTH, "401 %s", JWT_RESULT_TO_STRING(r));
        audit_access(req,"UNKNOWN",false);
        send_unauthorized(req, r, true);
        return ESP_ERR_INVALID_STATE;
    }

    if (!ROLE_HAS_PERMISSION(ctx->role, permission)) {
        ESP_LOGW(TAG_AUTH, "403 user=%s role=%d permission=%d",ctx->USER_ID, ctx->role, permission);
        audit_access(req,ctx->USER_ID,false);
        send_forbidden(req, true);
        return ESP_ERR_INVALID_STATE;
    }
    audit_access(req,ctx->USER_ID,true); return ESP_OK;
}

/* ================================================================== */
/* Token pair response                                                 */
/* ================================================================== */

static esp_err_t issue_session(httpd_req_t *req, const user_record_t *u){   

    /* tokens live on the heap to keep the (small) HTTPS task stack free */
    char *buf = calloc(2, JWT_MAX_TOKEN_LEN + 1);
    if (!buf) {
        return send_json(req, "500 Internal Server Error", "{\"error\":\"no_memory\"}");
    }
    char *access  = buf;
    char *refresh = buf + JWT_MAX_TOKEN_LEN + 1;

    const char *role = USER_ROLE_TO_STRING(u->USER_ROLE);
    JWT_RESULT_t ra = JWT_CREATE(u->USER_ID, role, JWT_TYPE_ACCESS,  0, access,  JWT_MAX_TOKEN_LEN + 1, NULL);
    JWT_RESULT_t rr = JWT_CREATE(u->USER_ID, role, JWT_TYPE_REFRESH, 0, refresh, JWT_MAX_TOKEN_LEN + 1, NULL);
 
    if (ra != JWT_OK || rr != JWT_OK) {
        ESP_LOGE(TAG_AUTH, "token create failed: %s / %s",JWT_RESULT_TO_STRING(ra), JWT_RESULT_TO_STRING(rr));
        mbedtls_platform_zeroize(buf, 2 * (JWT_MAX_TOKEN_LEN + 1));
         if (buf) { free(buf); buf = NULL; }
        return send_json(req, "500 Internal Server Error", "{\"error\":\"token_error\"}");
    }

    cJSON *j = cJSON_CreateObject();
    char *out = NULL;
    if (j) {
        cJSON_AddBoolToObject (j,  "authenticated",       true);
        cJSON_AddStringToObject(j, "token_type",          "Bearer");
        cJSON_AddStringToObject(j, "access_token",        access);
        cJSON_AddNumberToObject(j, "expires_in",          JWT_ACCESS_TTL_SEC);
        cJSON_AddStringToObject(j, "refresh_token",       refresh);
        cJSON_AddNumberToObject(j, "refresh_expires_in",  JWT_REFRESH_TTL_SEC);
        cJSON_AddStringToObject(j, "USER_ID",             u->USER_ID);
        cJSON_AddStringToObject(j, "USER_NAME",           u->USER_NAME);
        cJSON_AddStringToObject(j, "ROLE",                role);
        out = cJSON_PrintUnformatted(j);
        cJSON_Delete(j);
    }

    mbedtls_platform_zeroize(buf, 2 * (JWT_MAX_TOKEN_LEN + 1));


    if (!out) {
           if (buf) { free(buf); buf = NULL; }
        return send_json(req, "500 Internal Server Error", "{\"error\":\"no_memory\"}");
    }
   

   

    esp_err_t e = send_json(req, "200 OK", out);
    mbedtls_platform_zeroize(out, strlen(out));
       if (buf) { free(buf); buf = NULL; }
    if (out) { free(out); out = NULL; }
    return e;
}

/* ================================================================== */
/* POST /LOGIN                                                         */
/* ================================================================== */

esp_err_t JWT_USER_LOGIN_handler(httpd_req_t *req){

    AUTH_SET_RESPONSE_HEADERS(req);
     bool too_long = false;
    char user_id[USER_ID_MAX_LEN + 1]       = {0};
    char password[USER_PASSWORD_MAX_LEN + 1] = {0};
    size_t header_len = httpd_req_get_hdr_value_len(req, "Authorization");
	if (header_len > 0) {
		//return ESP_ERR_NOT_FOUND;
	char *header = calloc(1, header_len + 1);
	if (!header) {
		return ESP_ERR_NO_MEM;
	}

	esp_err_t err = httpd_req_get_hdr_value_str(req, "Authorization", header,header_len + 1);
	if (err != ESP_OK) {
			if(header){free(header); header = NULL;}
		return err;
	}

	
	

	err = PARSE_BASIC_AUTH(header, user_id, sizeof(user_id), password,sizeof(password)); // HTTP SERVER FILE
	if(header){free(header); header = NULL;}
	if (err != ESP_OK){
		return ESP_ERR_INVALID_ARG;
	}
   
     }else{
   

    char body[AUTH_LOGIN_BODY_MAX + 1];
    size_t blen = 0;
    esp_err_t e = read_body(req, body, sizeof(body), &blen);
    if (e == ESP_ERR_INVALID_SIZE) {
        return send_json(req, "413 Payload Too Large", "{\"error\":\"invalid_body_size\"}");
    }
    if (e != ESP_OK) {
        return send_json(req, "400 Bad Request", "{\"error\":\"invalid_body\"}");
    }

    cJSON *root = cJSON_ParseWithLength(body, blen);
    mbedtls_platform_zeroize(body, sizeof(body));            /* password was in there */
    if (!root) {
        return send_json(req, "400 Bad Request", "{\"error\":\"invalid_json\"}");
    }

    const cJSON *jid = cJSON_GetObjectItemCaseSensitive(root, "USER_ID");
    const cJSON *jpw = cJSON_GetObjectItemCaseSensitive(root, "USER_PASSWORD");
    if (!cJSON_IsString(jid) || !cJSON_IsString(jpw) || !jid->valuestring || !jpw->valuestring) {
        cJSON_Delete(root);
        return send_json(req, "400 Bad Request", "{\"error\":\"missing_credentials\"}");
    }

     /* Never truncate: a truncated password could accidentally match. */
     too_long = strlen(jid->valuestring) > USER_ID_MAX_LEN || strlen(jpw->valuestring) > USER_PASSWORD_MAX_LEN;
    if (!too_long) {

        snprintf(user_id,  sizeof(user_id),  "%s", jid->valuestring);
        snprintf(password, sizeof(password), "%s", jpw->valuestring);
    }
    cJSON_Delete(root);    

}

                                   /* may still hold the password string */

    int      idx    = too_long ? -1 : find_user_index(user_id);
    ESP_LOGI(TAG_AUTH, "checking login (user index =%d) user=%s role=%s",idx, user_id,idx>=0?USER_ROLE_TO_STRING(USER_CONFIG_DATA.USERS[idx].USER_ROLE):"UNKNOWN");

    //unsigned bucket = lockout_bucket(idx);

   // uint32_t retry_after = 0;

    // if (lockout_is_locked(bucket, &retry_after)){  // IF TOO MANY REQUEST THEN BLOCK   RETURN 429 TOO MANY REQUESTS WITH RETRY-AFTER HEADER
    //     char ra[12];
    //     snprintf(ra, sizeof(ra), "%" PRIu32, retry_after);
    //     httpd_resp_set_hdr(req, "Retry-After", ra);
    //     ESP_LOGW(TAG_AUTH, "ERROR: login locked too_many_attempts for %lu s (user known=%d)", retry_after, idx >= 0);
    //     mbedtls_platform_zeroize(password, sizeof(password));
    //     return send_json(req, "429 Too Many Requests", "{\"authenticated\":false,\"error\":\"too_many_attempts\"}");
    // }

   // bool ok = !too_long && idx >= 0 && verify_password(idx, password);
    
    bool ok = !too_long && idx >= 0 && verify_password(idx, password);
    mbedtls_platform_zeroize(password, sizeof(password));
    if (!ok) {
       // lockout_record_failure(bucket);
        ESP_LOGW(TAG_AUTH, "login failed (user known=%d)", idx );
        PUMP_ACTIVITY_LOG("LOGIN_FAILED",user_id[0]?user_id:"UNKNOWN","Credentials rejected");
        vTaskDelay(pdMS_TO_TICKS(AUTH_FAIL_DELAY_MS));
        return send_json(req, "401 Unauthorized", "{\"authenticated\":false,\"error\":\"invalid_credentials\"}");
    }

    // lockout_reset(bucket);
    ESP_LOGI(TAG_AUTH, "login ok user=%s role=%s", user_id,USER_ROLE_TO_STRING(USER_CONFIG_DATA.USERS[idx].USER_ROLE));
    PUMP_ACTIVITY_LOG("LOGIN",user_id,"Credentials accepted; issuing tokens");
    return issue_session(req, &USER_CONFIG_DATA.USERS[idx]);
}

/* ================================================================== */
/* POST /REFRESH   (refresh token rotation)                            */
/* ================================================================== */

esp_err_t JWT_USER_REFRESH_handler(httpd_req_t *req)
{
    AUTH_SET_RESPONSE_HEADERS(req);

    AUTH_CONTEXT_t ctx;
    JWT_CLAIMS_t   cl;
    JWT_RESULT_t r = JWT_authenticate(req, JWT_TYPE_REFRESH, &ctx, &cl);
    if (r != JWT_OK) {
        ESP_LOGW(TAG_AUTH, "refresh rejected: %s", JWT_RESULT_TO_STRING(r));
        send_unauthorized(req, r, false);
        return ESP_OK;
    }

    /* one-time use: a replayed (stolen) refresh token now hits JWT_ERR_REVOKED */
    JWT_REVOKE(cl.jti, cl.exp);

    ESP_LOGI(TAG_AUTH, "refresh ok user=%s", ctx.USER_ID);
    PUMP_ACTIVITY_LOG("TOKEN_REFRESH",ctx.USER_ID,"Refresh token accepted");
    return issue_session(req, &USER_CONFIG_DATA.USERS[ctx.user_index]);
}

/* ================================================================== */
/* POST /LOGOUT                                                        */
/* ================================================================== */

esp_err_t JWT_USER_LOGOUT_handler(httpd_req_t *req)
{
    AUTH_SET_RESPONSE_HEADERS(req);

    AUTH_CONTEXT_t ctx;
    JWT_CLAIMS_t   cl;
    JWT_RESULT_t r = JWT_authenticate(req, JWT_TYPE_ACCESS, &ctx, &cl);
    if (r != JWT_OK) {
        send_unauthorized(req, r, false);
        return ESP_OK;
    }

    JWT_REVOKE(cl.jti, cl.exp);
    PUMP_ACTIVITY_LOG("LOGOUT",ctx.USER_ID,"Access token revoked");

    /* optional body {"refresh_token":"..."} so the refresh token dies too */
    if (req->content_len > 0) {
        size_t cap = JWT_MAX_TOKEN_LEN + 64;
        if (req->content_len < cap) {
            char *body = calloc(1, cap);
            size_t blen = 0;
            if (body && read_body(req, body, cap, &blen) == ESP_OK) {
                cJSON *root = cJSON_ParseWithLength(body, blen);
                const cJSON *jr = root ? cJSON_GetObjectItemCaseSensitive(root, "refresh_token") : NULL;
                if (cJSON_IsString(jr) && jr->valuestring) {
                    JWT_CLAIMS_t rc;
                    if (JWT_VERIFY(jr->valuestring, JWT_TYPE_REFRESH, &rc) == JWT_OK &&
                        strcmp(rc.sub, cl.sub) == 0) {
                        JWT_REVOKE(rc.jti, rc.exp);
                    }
                }
                cJSON_Delete(root);
            }
            if (body) {
                mbedtls_platform_zeroize(body, cap);
                free(body);
            }
        }
    }

    ESP_LOGI(TAG_AUTH, "logout user=%s", ctx.USER_ID);
    return send_json(req, "200 OK", "{\"authenticated\":false,\"message\":\"logged_out\"}");
}

/* ================================================================== */
/* GET /ME                                                             */
/* ================================================================== */

esp_err_t JWT_USER_ME_handler(httpd_req_t *req){

    AUTH_SET_RESPONSE_HEADERS(req);

    AUTH_CONTEXT_t ctx;
    JWT_CLAIMS_t   cl;
    JWT_RESULT_t r = JWT_authenticate(req, JWT_TYPE_ACCESS, &ctx, &cl);
    if (r != JWT_OK){send_unauthorized(req, r, false); return ESP_OK; }

    uint32_t now = JWT_TIME_NOW();
    cJSON *root = cJSON_CreateObject();
    if (!root) return send_json(req, "500 Internal Server Error", "{\"error\":\"no_memory\"}");

    cJSON_AddBoolToObject(root,   "authenticated", true);
    cJSON_AddStringToObject(root, "USER_ID",       ctx.USER_ID);
    cJSON_AddStringToObject(root, "USER_NAME",     ctx.USER_NAME);
    cJSON_AddStringToObject(root, "ROLE",          USER_ROLE_TO_STRING(ctx.role));
    cJSON_AddNumberToObject(root, "expires_in",    (cl.exp > now) ? (cl.exp - now) : 0);

    char *out = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!out) return send_json(req, "500 Internal Server Error", "{\"error\":\"no_memory\"}");

    esp_err_t e = send_json(req, "200 OK", out);
    if (out) {free(out); out = NULL;}
    return e;
}

/* ================================================================== */
/* CORS preflight + routes                                             */
/* ================================================================== */

esp_err_t AUTH_CORS_PREFLIGHT_HANDLER(httpd_req_t *req)
{
    AUTH_SET_RESPONSE_HEADERS(req);
    httpd_resp_set_hdr(req, "Access-Control-Max-Age", "600");
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

void INIT_USER_AUTH_URI(void){

    static const httpd_uri_t routes[] = {
        { .uri = "/LOGIN",   .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER, .user_ctx = NULL },
        { .uri = "/LOGIN",   .method = HTTP_POST,    .handler = JWT_USER_LOGIN_handler,          .user_ctx = NULL },
        { .uri = "/LOGIN",   .method = HTTP_GET,    .handler = JWT_USER_LOGIN_handler,          .user_ctx = NULL },
        { .uri = "/REFRESH", .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER, .user_ctx = NULL },
        { .uri = "/REFRESH", .method = HTTP_POST,    .handler = JWT_USER_REFRESH_handler,        .user_ctx = NULL },
        { .uri = "/LOGOUT",  .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER, .user_ctx = NULL },
        { .uri = "/LOGOUT",  .method = HTTP_POST,    .handler = JWT_USER_LOGOUT_handler,         .user_ctx = NULL },
        { .uri = "/ME",      .method = HTTP_OPTIONS, .handler = AUTH_CORS_PREFLIGHT_HANDLER, .user_ctx = NULL },
        { .uri = "/ME",      .method = HTTP_GET,     .handler = JWT_USER_ME_handler,             .user_ctx = NULL },
    };

    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++) {
        esp_err_t e = httpd_register_uri_handler(server, &routes[i]);
        if (e != ESP_OK) {
            ESP_LOGE(TAG_AUTH, "register %s failed: %s", routes[i].uri, esp_err_to_name(e));
        }
    }
}
