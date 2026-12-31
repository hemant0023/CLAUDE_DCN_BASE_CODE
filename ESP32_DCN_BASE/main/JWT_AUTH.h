/*
 * JWT_AUTH.h
 *
 * Minimal, dependency-light JWT (RFC 7519) engine for ESP-IDF.
 *   - Algorithm : HS256 only (HMAC-SHA256, mbedTLS). "none" / RS* are rejected.
 *   - Tokens    : short-lived ACCESS token + longer-lived REFRESH token.
 *   - Revocation: in-RAM jti deny-list (logout, refresh rotation).
 *   - Secret    : 256-bit, different for each device, from DEVICE_IDENTITY.c.
 *                 The deny-list is in RAM: after a restart a token that was logged
 *                 out works again until it expires.
 *
 * Token layout (compact serialization):
 *   BASE64URL(header) . BASE64URL(payload) . BASE64URL(HMAC_SHA256(secret, header.payload))
 *
 *   header  = {"alg":"HS256","typ":"JWT"}
 *   payload = {"iss":"emt","sub":"<USER_ID>","lgn":<number>,"typ":"acc|ref",
 *              "iat":<epoch>,"exp":<epoch>,"jti":"<8 hex>"}
 *
 * CHANGE 2026-12-28: the claim "rol" is gone, "lgn" is the login number of the user.
 * REASON: the rights are read from the user list for each request, so a change works at once. A new login
 *         number (new password, user disabled) ends all logins of this user.
 * The access and the refresh token of one login have the same jti, so logout ends both.
 *
 * Claims are kept short on purpose: the ESP-IDF HTTP server rejects requests
 * whose header block exceeds CONFIG_HTTPD_MAX_REQ_HDR_LEN (default 512).
 * Set it to 1024 in menuconfig.
 */

#ifndef JWT_AUTH_H_
#define JWT_AUTH_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Configuration                                                       */
/* ------------------------------------------------------------------ */
#define JWT_ISSUER "emt"
#define JWT_ACCESS_TTL_SEC (15U * 60U)        /* 15 minutes            */
#define JWT_REFRESH_TTL_SEC (24U * 60U * 60U) /* the longest IDLE_LOGOUT_MIN */
#define JWT_LEEWAY_SEC 30U                    /* tolerated "iat" skew  */
#define JWT_SECRET_LEN 32U                    /* 256-bit HMAC key      */
#define JWT_MAX_TOKEN_LEN 320U                /* hard input cap        */
#define JWT_JTI_LEN 8U                        /* hex chars             */
#define JWT_SUB_MAX_LEN 15U                   /* == USER_ID_MAX_LEN    */
#define JWT_REVOKE_TABLE_SIZE 128U
#define JWT_MIN_VALID_EPOCH 1767225600U /* 2026-01-01: below this the RTC is "not set" */

/* ------------------------------------------------------------------ */
/* Types                                                               */
/* ------------------------------------------------------------------ */
typedef enum { JWT_TYPE_ACCESS = 0, JWT_TYPE_REFRESH } JWT_TOKEN_TYPE_t;

typedef enum {
    JWT_OK = 0,
    JWT_ERR_ARG,
    JWT_ERR_FORMAT,    /* not three base64url segments / too long        */
    JWT_ERR_ALG,       /* header is not exactly HS256/JWT                */
    JWT_ERR_SIGNATURE, /* HMAC mismatch                                  */
    JWT_ERR_EXPIRED,
    JWT_ERR_NOT_YET_VALID, /* iat is in the future                           */
    JWT_ERR_ISSUER,
    JWT_ERR_TYPE,   /* access token used as refresh token or vice versa */
    JWT_ERR_CLAIMS, /* missing / malformed / out-of-range claim       */
    JWT_ERR_REVOKED,
    JWT_ERR_NO_MEM,
    JWT_ERR_TOO_LONG, /* output buffer too small                        */
    JWT_ERR_INTERNAL
} JWT_RESULT_t;

typedef struct {
    char sub[JWT_SUB_MAX_LEN + 1]; /* USER_ID                  */
    uint32_t login;                /* LOGIN_NUMBER of the user */
    JWT_TOKEN_TYPE_t type;
    uint32_t iat;
    uint32_t exp;
    char jti[JWT_JTI_LEN + 1];
} JWT_CLAIMS_t;

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

/** Create mutex, generate the signing secret, clear the deny-list.
 *  Call once, before the HTTP server starts. */
esp_err_t JWT_INIT(void);

/** Generate a new secret and clear the deny-list. Every issued token becomes
 *  invalid. Use on factory reset or when the MASTER_ADMIN password changes. */
esp_err_t JWT_ROTATE_SECRET(void);

/** Seconds used for iat/exp. Wall-clock epoch when the RTC/SNTP is valid,
 *  otherwise seconds since boot (tokens then simply fail closed on a clock jump). */
uint32_t JWT_TIME_NOW(void);

/** Build and sign a token.
 *  @param sub        USER_ID, characters [A-Za-z0-9_-] only
 *  @param login      login number of the user
 *  @param jti        id of the login, NULL makes a new one
 *  @param ttl_sec    lifetime in seconds (0 = default for the token type)
 *  @param out        receives the NUL-terminated token
 *  @param claims_out optional, receives the claims that were signed */
JWT_RESULT_t JWT_CREATE(const char *sub, uint32_t login, const char *jti, JWT_TOKEN_TYPE_t type, uint32_t ttl_sec,
                        char *out, size_t out_size, JWT_CLAIMS_t *claims_out);

/** Verify signature + all claims. On JWT_OK the claims struct is filled. */
JWT_RESULT_t JWT_VERIFY(const char *token, JWT_TOKEN_TYPE_t expected_type, JWT_CLAIMS_t *claims);

/** Deny-list a token id until its own expiry. */
esp_err_t JWT_REVOKE(const char *jti, uint32_t exp);
bool JWT_IS_REVOKED(const char *jti);

/** "Bearer <token>"  ->  pointer to <token> inside the header string. */
bool JWT_EXTRACT_BEARER(const char *authorization_header, const char **token_out);
/** Timing-safe memory compare (also used for password checks). */
bool JWT_CONSTANT_TIME_EQUAL(const void *a, const void *b, size_t len);
const char *JWT_RESULT_TO_STRING(JWT_RESULT_t r);

#ifdef __cplusplus
}
#endif

#endif /* JWT_AUTH_H_ */
