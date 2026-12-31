/*
 * JWT_AUTH.c
 *
 * HS256 JSON Web Token engine. See JWT_AUTH.h for the design summary.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <inttypes.h>

#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
#include "cJSON.h"

#include "JWT_AUTH.h"
#include "DEVICE_IDENTITY.h"

static const char *TAG = "JWT_AUTH";

/* base64url of {"alg":"HS256","typ":"JWT"} - the only header we accept or emit */
#define JWT_HEADER_B64 "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9"
#define JWT_SIG_B64_LEN 43U /* 32-byte HMAC, unpadded base64url */
#define JWT_PAYLOAD_MAX 192U

typedef struct {
    char jti[JWT_JTI_LEN + 1];
    uint32_t exp;
} revoked_entry_t;

static uint8_t s_secret[JWT_SECRET_LEN];
static bool s_ready = false;
static SemaphoreHandle_t s_lock = NULL;
static revoked_entry_t s_revoked[JWT_REVOKE_TABLE_SIZE];
static uint8_t s_revoked_next = 0;

/* ================================================================== */
/* base64url (RFC 4648 section 5, no padding)                          */
/* ================================================================== */

static const char B64URL[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

/* Returns number of characters written (NUL added), 0 on error. */
static size_t b64url_encode(const uint8_t *in, size_t in_len, char *out, size_t out_size) {
    if (!in || !out || in_len == 0) return 0;

    size_t need = (in_len * 4 + 2) / 3;
    if (out_size < need + 1) return 0;

    size_t i = 0, o = 0;
    while (i + 3 <= in_len) {
        uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8) | in[i + 2];
        out[o++] = B64URL[(v >> 18) & 63];
        out[o++] = B64URL[(v >> 12) & 63];
        out[o++] = B64URL[(v >> 6) & 63];
        out[o++] = B64URL[v & 63];
        i += 3;
    }
    size_t rem = in_len - i;
    if (rem == 1) {
        uint32_t v = (uint32_t)in[i] << 16;
        out[o++] = B64URL[(v >> 18) & 63];
        out[o++] = B64URL[(v >> 12) & 63];
    } else if (rem == 2) {
        uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8);
        out[o++] = B64URL[(v >> 18) & 63];
        out[o++] = B64URL[(v >> 12) & 63];
        out[o++] = B64URL[(v >> 6) & 63];
    }
    out[o] = '\0';
    return o;
}

static int b64url_val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

static bool b64url_decode(const char *in, size_t in_len, uint8_t *out, size_t out_size, size_t *out_len) {
    if (!in || !out || !out_len || in_len == 0 || (in_len % 4) == 1) return false;

    uint32_t acc = 0;
    int bits = 0;
    size_t o = 0;

    for (size_t i = 0; i < in_len; i++) {
        int v = b64url_val(in[i]);
        if (v < 0) return false; /* rejects '=', '+', '/', spaces */
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (o >= out_size) return false;
            out[o++] = (uint8_t)((acc >> bits) & 0xFF);
            acc &= (1U << bits) - 1U;
        }
    }

    *out_len = o;
    return true;
}

/* ================================================================== */
/* Helpers                                                             */
/* ================================================================== */

bool JWT_CONSTANT_TIME_EQUAL(const void *a, const void *b, size_t len) {
    const volatile uint8_t *pa = (const volatile uint8_t *)a;
    const volatile uint8_t *pb = (const volatile uint8_t *)b;
    uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= (uint8_t)(pa[i] ^ pb[i]);
    }
    return diff == 0;
}

/* CHANGE 2026-12-28: the time of the logins starts with the clock at the start and then counts by itself.
 * REASON: setting the clock signed everybody out. Now the internet sets it too, from another task. */
static int64_t s_time_base;

uint32_t JWT_TIME_NOW(void) {
    return (uint32_t)(s_time_base + esp_timer_get_time() / 1000000LL);
}

static void time_start(void) {
    time_t t = time(NULL);
    s_time_base = t >= (time_t)JWT_MIN_VALID_EPOCH ? (int64_t)t - esp_timer_get_time() / 1000000LL : 0;
}

static bool hmac_sha256(const uint8_t *data, size_t len, uint8_t out[32]) {
    const mbedtls_md_info_t *info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!info || !s_lock) return false;

    bool ok = false;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) == pdTRUE) {
        ok = (mbedtls_md_hmac(info, s_secret, JWT_SECRET_LEN, data, len, out) == 0);
        xSemaphoreGive(s_lock);
    }
    return ok;
}

static void make_jti(char out[JWT_JTI_LEN + 1]) {
    uint8_t r[JWT_JTI_LEN / 2];
    esp_fill_random(r, sizeof(r));
    for (size_t i = 0; i < sizeof(r); i++) {
        snprintf(&out[i * 2], 3, "%02x", r[i]);
    }
    out[JWT_JTI_LEN] = '\0';
}

static bool chars_ok(const char *s, size_t max_len) {

    if (!s) return false;
    size_t n = strnlen(s, max_len + 1);
    if (n == 0 || n > max_len) return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= 'A' && c <= 'Z') || c == '_' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) return false;
    }
    return true;
}

static const char *type_to_claim(JWT_TOKEN_TYPE_t t) {
    return (t == JWT_TYPE_REFRESH) ? "ref" : "acc";
}

/* ================================================================== */
/* Init / secret                                                       */
/* ================================================================== */
/* CHANGE 2026-12-28: the key comes from NVS and is different for each device.
 * REASON: it was the same fixed text in every device, so a login of one device was good for all. */
static esp_err_t secret_set(bool MAKE_NEW) {
    uint8_t KEY[JWT_SECRET_LEN];
    _Static_assert(JWT_SECRET_LEN == DEVICE_LOGIN_KEY_LEN, "key length");
    esp_err_t r = DEVICE_LOGIN_KEY(KEY, MAKE_NEW); /* before the lock: this writes to flash */
    if (r != ESP_OK) ESP_LOGE(TAG, "login key not saved: %s", esp_err_to_name(r));
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) return ESP_ERR_TIMEOUT;
    memcpy(s_secret, KEY, sizeof(s_secret));
    memset(s_revoked, 0, sizeof(s_revoked));
    s_revoked_next = 0;
    s_ready = true;
    xSemaphoreGive(s_lock);
    memset(KEY, 0, sizeof(KEY));
    return r;
}

esp_err_t JWT_INIT(void) {
    if (s_ready) return ESP_OK;

    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) {
        ESP_LOGE(TAG, "mutex create failed");
        return ESP_ERR_NO_MEM;
    }

    time_start();
    esp_err_t r = secret_set(false);
    if (!s_ready) return r;

    ESP_LOGI(TAG, "JWT ready (HS256, access=%us refresh=%us)", (unsigned)JWT_ACCESS_TTL_SEC,
             (unsigned)JWT_REFRESH_TTL_SEC);
    return ESP_OK;
}

esp_err_t JWT_ROTATE_SECRET(void) {

    if (!s_ready) return ESP_ERR_INVALID_STATE;

    esp_err_t r = secret_set(true);
    if (r != ESP_OK) return r;

    ESP_LOGW(TAG, "signing secret rotated - all sessions invalidated");
    return ESP_OK;
}

/* ================================================================== */
/* Revocation list                                                     */
/* ================================================================== */

esp_err_t JWT_REVOKE(const char *jti, uint32_t exp) {
    if (!s_ready || !jti || strlen(jti) != JWT_JTI_LEN) return ESP_ERR_INVALID_ARG;

    uint32_t now = JWT_TIME_NOW();
    esp_err_t ret = ESP_OK;

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) return ESP_ERR_TIMEOUT;

    int slot = -1;
    for (uint8_t i = 0; i < JWT_REVOKE_TABLE_SIZE; i++) {
        if (s_revoked[i].jti[0] != '\0' && strcmp(s_revoked[i].jti, jti) == 0) {
            slot = i; /* already listed */
            break;
        }
        if (slot < 0 && (s_revoked[i].jti[0] == '\0' || s_revoked[i].exp <= now)) {
            slot = i; /* free or expired entry */
        }
    }

    if (slot < 0) {
        /* Table full of still-valid entries: overwrite the oldest (ring). */
        slot = s_revoked_next;
        s_revoked_next = (uint8_t)((s_revoked_next + 1) % JWT_REVOKE_TABLE_SIZE);
        ESP_LOGW(TAG, "revocation table full, overwriting slot %d", slot);
        ret = ESP_ERR_NO_MEM; /* still stored, caller may log */
    }

    memcpy(s_revoked[slot].jti, jti, JWT_JTI_LEN);
    s_revoked[slot].jti[JWT_JTI_LEN] = '\0';
    s_revoked[slot].exp = exp;

    xSemaphoreGive(s_lock);
    return ret;
}

bool JWT_IS_REVOKED(const char *jti) {
    if (!s_ready || !jti) return true; /* fail closed */

    uint32_t now = JWT_TIME_NOW();
    bool found = false;

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) return true; /* fail closed */
    for (uint8_t i = 0; i < JWT_REVOKE_TABLE_SIZE; i++) {
        if (s_revoked[i].jti[0] != '\0' && s_revoked[i].exp > now && strcmp(s_revoked[i].jti, jti) == 0) {
            found = true;
            break;
        }
    }
    xSemaphoreGive(s_lock);
    return found;
}

/* ================================================================== */
/* Create                                                              */
/* ================================================================== */

JWT_RESULT_t JWT_CREATE(const char *sub, uint32_t login, const char *jti, JWT_TOKEN_TYPE_t type, uint32_t ttl_sec,
                        char *out, size_t out_size, JWT_CLAIMS_t *claims_out) {
    if (!s_ready) return JWT_ERR_INTERNAL;
    if (!out || out_size == 0) return JWT_ERR_ARG;
    if (!chars_ok(sub, JWT_SUB_MAX_LEN) || (jti != NULL && strlen(jti) != JWT_JTI_LEN)) {
        return JWT_ERR_ARG; /* also guarantees JSON-safe payload */
    }
    if (type != JWT_TYPE_ACCESS && type != JWT_TYPE_REFRESH) return JWT_ERR_ARG;

    if (ttl_sec == 0) {
        ttl_sec = (type == JWT_TYPE_REFRESH) ? JWT_REFRESH_TTL_SEC : JWT_ACCESS_TTL_SEC;
    }
    if (ttl_sec > JWT_REFRESH_TTL_SEC) ttl_sec = JWT_REFRESH_TTL_SEC;

    JWT_CLAIMS_t c;
    memset(&c, 0, sizeof(c));
    snprintf(c.sub, sizeof(c.sub), "%s", sub);
    c.login = login;
    c.type = type;
    c.iat = JWT_TIME_NOW();
    c.exp = c.iat + ttl_sec;
    if (jti != NULL) {
        strlcpy(c.jti, jti, sizeof(c.jti));
    } else {
        make_jti(c.jti);
    }

    char payload[JWT_PAYLOAD_MAX];
    int n = snprintf(payload, sizeof(payload),
                     "{\"iss\":\"%s\",\"sub\":\"%s\",\"lgn\":%" PRIu32 ",\"typ\":\"%s\","
                     "\"iat\":%" PRIu32 ",\"exp\":%" PRIu32 ",\"jti\":\"%s\"}",
                     JWT_ISSUER, c.sub, c.login, type_to_claim(type), c.iat, c.exp, c.jti);
    if (n <= 0 || (size_t)n >= sizeof(payload)) {
        ESP_LOGE(TAG, "JWT_CREATE: payload too long: %d", n);
        return JWT_ERR_TOO_LONG;
    }
    /* header "." payload */
    size_t hdr_len = strlen(JWT_HEADER_B64);
    if (out_size < hdr_len + 2) return JWT_ERR_TOO_LONG;
    memcpy(out, JWT_HEADER_B64, hdr_len);
    size_t pos = hdr_len;
    out[pos++] = '.';

    size_t plen = b64url_encode((const uint8_t *)payload, (size_t)n, out + pos, out_size - pos);
    if (plen == 0) return JWT_ERR_TOO_LONG;
    pos += plen;

    /* signature */
    uint8_t mac[32];
    if (!hmac_sha256((const uint8_t *)out, pos, mac)) return JWT_ERR_INTERNAL;

    if (out_size < pos + 1 + JWT_SIG_B64_LEN + 1) return JWT_ERR_TOO_LONG;
    out[pos++] = '.';
    if (b64url_encode(mac, sizeof(mac), out + pos, out_size - pos) != JWT_SIG_B64_LEN) {
        return JWT_ERR_INTERNAL;
    }

    mbedtls_platform_zeroize(mac, sizeof(mac));
    if (claims_out) *claims_out = c;
    return JWT_OK;
}

/* ================================================================== */
/* Verify                                                              */
/* ================================================================== */

static bool json_get_string(const cJSON *obj, const char *key, char *dst, size_t dst_size) {
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsString(it) || it->valuestring == NULL) return false;
    size_t n = strlen(it->valuestring);
    if (n == 0 || n >= dst_size) return false;
    memcpy(dst, it->valuestring, n + 1);
    return true;
}

static bool json_get_u32(const cJSON *obj, const char *key, uint32_t *dst) {
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (!cJSON_IsNumber(it)) return false;
    if (it->valuedouble < 0.0 || it->valuedouble > 4294967295.0) return false;
    *dst = (uint32_t)it->valuedouble;
    return true;
}

JWT_RESULT_t JWT_VERIFY(const char *token, JWT_TOKEN_TYPE_t expected_type, JWT_CLAIMS_t *claims) {

    if (!s_ready) return JWT_ERR_INTERNAL;
    if (!token || !claims) return JWT_ERR_ARG;

    memset(claims, 0, sizeof(*claims));

    /* ---- 1. structure: exactly header.payload.signature, bounded size ---- */
    size_t len = strnlen(token, JWT_MAX_TOKEN_LEN + 1);
    if (len == 0 || len > JWT_MAX_TOKEN_LEN) {
        ESP_LOGE(TAG, "JWT_VERIFY: token length invalid: %zu", len);
        return JWT_ERR_FORMAT;
    }

    const char *dot1 = memchr(token, '.', len);
    if (!dot1) return JWT_ERR_FORMAT;
    const char *dot2 = memchr(dot1 + 1, '.', len - (size_t)(dot1 + 1 - token));
    if (!dot2) return JWT_ERR_FORMAT;
    if (memchr(dot2 + 1, '.', len - (size_t)(dot2 + 1 - token))) return JWT_ERR_FORMAT;

    size_t hdr_len = (size_t)(dot1 - token);
    const char *pl_b64 = dot1 + 1;
    size_t pl_len = (size_t)(dot2 - pl_b64);
    const char *sig_b64 = dot2 + 1;
    size_t sig_len = len - (size_t)(sig_b64 - token);

    if (pl_len == 0 || sig_len != JWT_SIG_B64_LEN) return JWT_ERR_FORMAT;

    /* ---- 2. header must be byte-for-byte our fixed HS256 header ---------- */
    if (hdr_len != strlen(JWT_HEADER_B64) || memcmp(token, JWT_HEADER_B64, hdr_len) != 0) {
        return JWT_ERR_ALG; /* blocks alg=none / alg confusion */
    }

    /* ---- 3. signature (constant time) BEFORE touching the payload -------- */
    uint8_t mac[32];
    if (!hmac_sha256((const uint8_t *)token, (size_t)(dot2 - token), mac)) {
        return JWT_ERR_INTERNAL;
    }
    char expect[JWT_SIG_B64_LEN + 1];
    if (b64url_encode(mac, sizeof(mac), expect, sizeof(expect)) != JWT_SIG_B64_LEN) {
        mbedtls_platform_zeroize(mac, sizeof(mac));
        return JWT_ERR_INTERNAL;
    }

    mbedtls_platform_zeroize(mac, sizeof(mac));

    if (!JWT_CONSTANT_TIME_EQUAL(expect, sig_b64, JWT_SIG_B64_LEN)) {
        return JWT_ERR_SIGNATURE;
    }

    /* ---- 4. payload ------------------------------------------------------ */
    uint8_t raw[JWT_PAYLOAD_MAX];
    size_t raw_len = 0;
    if (!b64url_decode(pl_b64, pl_len, raw, sizeof(raw) - 1, &raw_len)) {
        return JWT_ERR_FORMAT;
    }
    raw[raw_len] = '\0';

    cJSON *root = cJSON_ParseWithLength((const char *)raw, raw_len);
    if (!root || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return JWT_ERR_CLAIMS;
    }

    JWT_RESULT_t res = JWT_OK;
    char iss[8] = {0};
    char typ[8] = {0};

    if (!json_get_string(root, "iss", iss, sizeof(iss)) ||
        !json_get_string(root, "sub", claims->sub, sizeof(claims->sub)) || !json_get_u32(root, "lgn", &claims->login) ||
        !json_get_string(root, "typ", typ, sizeof(typ)) ||
        !json_get_string(root, "jti", claims->jti, sizeof(claims->jti)) || !json_get_u32(root, "iat", &claims->iat) ||
        !json_get_u32(root, "exp", &claims->exp)) {
        res = JWT_ERR_CLAIMS;
    }
    cJSON_Delete(root);
    if (res != JWT_OK) {
        ESP_LOGE(TAG, "JWT_VERIFY: malformed claims");
        return res;
    }

    if (strcmp(iss, JWT_ISSUER) != 0) return JWT_ERR_ISSUER;
    if (strlen(claims->jti) != JWT_JTI_LEN) return JWT_ERR_CLAIMS;
    /* CHANGE 2026-12-28: the type and the deny-list are checked.
     * REASON: a refresh token worked as access token, and tokens worked after logout. */
    if (strcmp(typ, type_to_claim(expected_type)) != 0) return JWT_ERR_TYPE;
    claims->type = expected_type;

    /* ---- 5. time claims -------------------------------------------------- */
    uint32_t now = JWT_TIME_NOW();

    if (claims->exp <= claims->iat || (claims->exp - claims->iat) > JWT_REFRESH_TTL_SEC) {
        return JWT_ERR_CLAIMS; /* nonsensical / over-long lifetime */
    }

    if (claims->iat > now + JWT_LEEWAY_SEC) return JWT_ERR_NOT_YET_VALID;
    if (now >= claims->exp) return JWT_ERR_EXPIRED;

    /* ---- 6. revocation --------------------------------------------------- */
    if (JWT_IS_REVOKED(claims->jti)) return JWT_ERR_REVOKED;

    return JWT_OK;
}

/* ================================================================== */
/* Misc                                                                */
/* ================================================================== */
// Authorization: Bearer HEADER.PAYLOAD.SIGNATURE
// Bearer is an HTTP authentication scheme used to send an access token from a client (browser, mobile application, or
// another device) to a server (your ESP32).
bool JWT_EXTRACT_BEARER(const char *hdr, const char **token_out) {

    if (!hdr || !token_out) return false;
    if (strncasecmp(hdr, "Bearer ", 7) != 0) return false;

    const char *p = hdr + 7;
    while (*p == ' ')
        p++;
    if (*p == '\0') return false;

    *token_out = p;
    return true;
}

const char *JWT_RESULT_TO_STRING(JWT_RESULT_t r) {
    switch (r) {
    case JWT_OK:
        return "ok";
    case JWT_ERR_ARG:
        return "bad_argument";
    case JWT_ERR_FORMAT:
        return "malformed_token";
    case JWT_ERR_ALG:
        return "unsupported_algorithm";
    case JWT_ERR_SIGNATURE:
        return "bad_signature";
    case JWT_ERR_EXPIRED:
        return "token_expired";
    case JWT_ERR_NOT_YET_VALID:
        return "token_not_yet_valid";
    case JWT_ERR_ISSUER:
        return "bad_issuer";
    case JWT_ERR_TYPE:
        return "wrong_token_type";
    case JWT_ERR_CLAIMS:
        return "bad_claims";
    case JWT_ERR_REVOKED:
        return "token_revoked";
    case JWT_ERR_NO_MEM:
        return "no_memory";
    case JWT_ERR_TOO_LONG:
        return "buffer_too_small";
    default:
        return "internal_error";
    }
}
