/*
 * SMTP_CLIENT.c - see SMTP_CLIENT.h
 */
#include "SMTP_CLIENT.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <esp_crt_bundle.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_tls.h>
#include <mbedtls/base64.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/ssl.h>
#include "HEAP_DEBUG.h"
#include "RTC_CONFIGURATION.h"

#define PORT_TLS 465
#define CONNECT_MS 15000
#define ANSWER_S 20
#define TLS_MEMORY (24 * 1024) // for the handshake
#define ANSWER_LINES_MAX 40

static const char *TAG = "SMTP";

typedef struct {
    mbedtls_net_context NET;
    bool ENCRYPTED;
    bool TLS_READY; // SSL and CONF must be freed
    mbedtls_ssl_context SSL;
    mbedtls_ssl_config CONF;
    char IN[512];
    int HAVE, AT;
    char LINE[256];
    char OUT[512];
    bool CAN_TLS, CAN_PLAIN, CAN_LOGIN; // what the server offers
    int GOOD, REFUSED;                  // receivers
    char *WHY;
    size_t WHY_SIZE;
} SMTP_t;

static bool REASON(SMTP_t *S, const char *FORMAT, ...) {
    va_list A;
    va_start(A, FORMAT);
    vsnprintf(S->WHY, S->WHY_SIZE, FORMAT, A);
    va_end(A);
    return false;
}

/* ==================== bytes ==================== */
static int RANDOM(void *C, unsigned char *O, size_t N) {
    (void)C;
    esp_fill_random(O, N);
    return 0;
}

static bool WRITE(SMTP_t *S, const char *T, size_t N) {
    while (N > 0) {
        const unsigned char *B = (const unsigned char *)T;
        int r = S->ENCRYPTED ? mbedtls_ssl_write(&S->SSL, B, N) : mbedtls_net_send(&S->NET, B, N);
        if (r <= 0) {
            return REASON(S, "CONNECTION TO THE MAIL SERVER LOST");
        }
        T += r;
        N -= r;
    }
    return true;
}

static int BYTE(SMTP_t *S) {
    if (S->AT >= S->HAVE) {
        unsigned char *B = (unsigned char *)S->IN;
        S->HAVE =
            S->ENCRYPTED ? mbedtls_ssl_read(&S->SSL, B, sizeof(S->IN)) : mbedtls_net_recv(&S->NET, B, sizeof(S->IN));
        S->AT = 0;
        if (S->HAVE <= 0) {
            S->HAVE = 0;
            return -1;
        }
    }
    return (uint8_t)S->IN[S->AT++];
}

/* A longer line is cut. */
static bool LINE_GET(SMTP_t *S) {
    size_t N = 0;
    int C = BYTE(S);
    for (int i = 0; C >= 0 && C != '\n' && i < 2000; i++) {
        if (C >= 32 && C < 127 && N < sizeof(S->LINE) - 1) {
            S->LINE[N++] = C;
        }
        C = BYTE(S);
    }
    S->LINE[N] = '\0';
    return C == '\n';
}

/* All lines of an answer: "250-..." goes on, "250 ..." is the last one. 0: no answer. */
static int ANSWER(SMTP_t *S) {
    for (int i = 0; i < ANSWER_LINES_MAX && LINE_GET(S); i++) {
        const char *L = S->LINE;
        if (strlen(L) < 3) {
            continue;
        }
        if (strncasecmp(L + 3, "-STARTTLS", 9) == 0 || strncasecmp(L + 3, " STARTTLS", 9) == 0) {
            S->CAN_TLS = true;
        }
        if (strncasecmp(L + 4, "AUTH", 4) == 0) {
            S->CAN_PLAIN = strcasestr(L, "PLAIN") != NULL;
            S->CAN_LOGIN = strcasestr(L, "LOGIN") != NULL;
        }
        if (L[3] != '-') {
            return atoi(L);
        }
    }
    return 0;
}

/* Sends T and waits for the answer WANT. WHAT is the name of the step, T itself is never logged. */
static bool SAY(SMTP_t *S, const char *T, int WANT, const char *WHAT) {
    if (T != NULL && (!WRITE(S, T, strlen(T)) || !WRITE(S, "\r\n", 2))) {
        return false;
    }
    int GOT = ANSWER(S);
    if (GOT == WANT) {
        return true;
    }
    return GOT == 0 ? REASON(S, "%s: NO ANSWER FROM THE MAIL SERVER", WHAT) : REASON(S, "%s: %.90s", WHAT, S->LINE);
}

/* ==================== steps ==================== */
static bool CONNECT(SMTP_t *S, const SMTP_MAIL_t *M) {
    const esp_tls_cfg_t C = {.timeout_ms = CONNECT_MS};
    const struct timeval WAIT = {.tv_sec = ANSWER_S};
    struct esp_tls_last_error E = {0};
    if (esp_tls_plain_tcp_connect(M->HOST, strlen(M->HOST), M->PORT, &C, &E, &S->NET.fd) != ESP_OK) {
        S->NET.fd = -1;
        return REASON(S, "MAIL SERVER %s PORT %u NOT REACHED", M->HOST, M->PORT);
    }
    setsockopt(S->NET.fd, SOL_SOCKET, SO_RCVTIMEO, &WAIT, sizeof(WAIT));
    setsockopt(S->NET.fd, SOL_SOCKET, SO_SNDTIMEO, &WAIT, sizeof(WAIT));
    return true;
}

static bool ENCRYPT(SMTP_t *S, const char *HOST) {
    if (!MEMORY_OK(TLS_MEMORY, TAG)) {
        return REASON(S, "NOT ENOUGH MEMORY FOR A SECURE CONNECTION");
    }
    mbedtls_ssl_init(&S->SSL);
    mbedtls_ssl_config_init(&S->CONF);
    S->TLS_READY = true;
    int r = mbedtls_ssl_config_defaults(&S->CONF, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                        MBEDTLS_SSL_PRESET_DEFAULT);
    mbedtls_ssl_conf_authmode(&S->CONF, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_rng(&S->CONF, RANDOM, NULL);
    if (r != 0 || esp_crt_bundle_attach(&S->CONF) != ESP_OK || mbedtls_ssl_setup(&S->SSL, &S->CONF) != 0 ||
        mbedtls_ssl_set_hostname(&S->SSL, HOST) != 0) {
        return REASON(S, "SECURE CONNECTION NOT STARTED, MEMORY IS SHORT");
    }
    mbedtls_ssl_set_bio(&S->SSL, &S->NET, mbedtls_net_send, mbedtls_net_recv, NULL);
    r = mbedtls_ssl_handshake(&S->SSL);
    if (r != 0) {
        bool BAD = r == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED || mbedtls_ssl_get_verify_result(&S->SSL) != 0;
        return BAD ? REASON(S, "THE CERTIFICATE OF THE MAIL SERVER IS NOT TRUSTED")
                   : REASON(S, "SECURE CONNECTION REFUSED (-0x%04X)", -r);
    }
    S->ENCRYPTED = true;
    S->HAVE = 0; // nothing that came before the encryption is used
    S->AT = 0;
    return true;
}

/* OUT = BEFORE and N bytes of DATA as base64. */
static bool BASE64(SMTP_t *S, const char *BEFORE, const void *DATA, size_t N) {
    size_t K = strlen(BEFORE);
    size_t LENGTH = 0;
    memcpy(S->OUT, BEFORE, K);
    if (mbedtls_base64_encode((unsigned char *)S->OUT + K, sizeof(S->OUT) - K, &LENGTH, DATA, N) != 0) {
        return REASON(S, "TEXT TOO LONG");
    }
    S->OUT[K + LENGTH] = '\0';
    return true;
}

static bool LOGIN(SMTP_t *S, const char *USER, const char *SECRET) {
    size_t U = strlen(USER);
    size_t P = strlen(SECRET);
    bool OK;
    if (S->CAN_PLAIN) {
        char T[160];
        if (U + P + 2 > sizeof(T)) {
            return REASON(S, "USER NAME AND PASSWORD ARE TOO LONG");
        }
        T[0] = '\0';
        memcpy(T + 1, USER, U + 1);
        memcpy(T + U + 2, SECRET, P);
        OK = BASE64(S, "AUTH PLAIN ", T, U + P + 2) && SAY(S, S->OUT, 235, "LOGIN");
        mbedtls_platform_zeroize(T, sizeof(T));
    } else if (S->CAN_LOGIN) {
        OK = SAY(S, "AUTH LOGIN", 334, "LOGIN") && BASE64(S, "", USER, U) && SAY(S, S->OUT, 334, "LOGIN") &&
             BASE64(S, "", SECRET, P) && SAY(S, S->OUT, 235, "LOGIN");
    } else {
        OK = REASON(S, "THE MAIL SERVER HAS NO LOGIN WITH USER NAME AND PASSWORD");
    }
    mbedtls_platform_zeroize(S->OUT, sizeof(S->OUT));
    return OK;
}

static bool HELLO(SMTP_t *S) {
    S->CAN_TLS = false;
    S->CAN_PLAIN = false;
    S->CAN_LOGIN = false;
    return SAY(S, "EHLO esp32-dcn", 250, "EHLO");
}

static bool OPEN(SMTP_t *S, const SMTP_MAIL_t *M) {
    if (!CONNECT(S, M) || (M->PORT == PORT_TLS && !ENCRYPT(S, M->HOST)) || !SAY(S, NULL, 220, "START") || !HELLO(S)) {
        return false;
    }
    if (!S->ENCRYPTED && S->CAN_TLS && (!SAY(S, "STARTTLS", 220, "STARTTLS") || !ENCRYPT(S, M->HOST) || !HELLO(S))) {
        return false;
    }
    if (M->USER[0] == '\0') {
        return true;
    }
    return S->ENCRYPTED ? LOGIN(S, M->USER, M->SECRET)
                        : REASON(S, "THE MAIL SERVER OFFERS NO ENCRYPTION, THE PASSWORD WAS NOT SENT");
}

/* ==================== the message ==================== */
static bool HEAD_WRITE(SMTP_t *S, const SMTP_MAIL_t *M) {
    char WHEN[48] = "";
    time_t NOW = time(NULL);
    struct tm T;
    if (CLOCK_VALID(NOW)) {
        gmtime_r(&NOW, &T);
        strftime(WHEN, sizeof(WHEN), "Date: %a, %d %b %Y %H:%M:%S +0000\r\n", &T);
    }
    int N = snprintf(S->OUT, sizeof(S->OUT), "%sMessage-ID: <%08lx%08lx@esp32-dcn>\r\nFrom: <%s>\r\n", WHEN,
                     (unsigned long)esp_random(), (unsigned long)esp_random(), M->FROM);
    if (!WRITE(S, S->OUT, N)) {
        return false;
    }
    for (int i = 0; i < M->COUNT; i++) {
        N = snprintf(S->OUT, sizeof(S->OUT), "To: <%s>\r\n", M->TO[i]);
        if (M->TO[i][0] != '\0' && !WRITE(S, S->OUT, N)) {
            return false;
        }
    }
    /* As base64, so no sign of the text can start a new line of the head. */
    return BASE64(S, "Subject: =?UTF-8?B?", M->SUBJECT, strlen(M->SUBJECT)) && WRITE(S, S->OUT, strlen(S->OUT)) &&
           WRITE(S, "?=\r\n", 4);
}

static bool TEXT_WRITE(SMTP_t *S, const char *T) {
    while (*T != '\0') {
        size_t N = strcspn(T, "\r\n");
        if ((T[0] == '.' && !WRITE(S, ".", 1)) || !WRITE(S, T, N) || !WRITE(S, "\r\n", 2)) {
            return false;
        }
        T += N;
        T += *T == '\r';
        T += *T == '\n';
    }
    return true;
}

static bool MAIL_WRITE(SMTP_t *S, const SMTP_MAIL_t *M) {
    static const char KIND[] = "MIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\n"
                               "Content-Transfer-Encoding: 8bit\r\n\r\n";
    snprintf(S->OUT, sizeof(S->OUT), "MAIL FROM:<%s>", M->FROM);
    if (!SAY(S, S->OUT, 250, "SENDER")) {
        return false;
    }
    for (int i = 0; i < M->COUNT; i++) {
        if (M->TO[i][0] == '\0') {
            continue;
        }
        snprintf(S->OUT, sizeof(S->OUT), "RCPT TO:<%s>", M->TO[i]);
        if (SAY(S, S->OUT, 250, "RECEIVER")) { // one wrong address does not stop the others
            S->GOOD++;
        } else {
            S->REFUSED++;
        }
    }
    return S->GOOD > 0 && SAY(S, "DATA", 354, "DATA") && HEAD_WRITE(S, M) && WRITE(S, KIND, sizeof(KIND) - 1) &&
           TEXT_WRITE(S, M->TEXT) && SAY(S, ".", 250, "MESSAGE");
}

bool SMTP_SEND(const SMTP_MAIL_t *M, char *WHY, size_t SIZE) {
    SMTP_t *S = MEMORY_GET(sizeof(*S));
    if (S == NULL) {
        snprintf(WHY, SIZE, "NOT ENOUGH MEMORY");
        return false;
    }
    S->NET.fd = -1;
    S->WHY = WHY;
    S->WHY_SIZE = SIZE;
    WHY[0] = '\0';
    bool OK = OPEN(S, M) && MAIL_WRITE(S, M);
    if (OK) {
        WRITE(S, "QUIT\r\n", 6);
        if (S->REFUSED > 0) {
            snprintf(WHY, SIZE, "SENT TO %d OF %d ADDRESSES", S->GOOD, S->GOOD + S->REFUSED);
        } else {
            snprintf(WHY, SIZE, "SENT");
        }
    }
    if (S->TLS_READY) {
        mbedtls_ssl_free(&S->SSL);
        mbedtls_ssl_config_free(&S->CONF);
    }
    if (S->NET.fd >= 0) {
        close(S->NET.fd);
    }
    mbedtls_platform_zeroize(S, sizeof(*S));
    free(S);
    ESP_LOGI(TAG, "email to %s:%u: %s", M->HOST, M->PORT, WHY);
    return OK;
}
