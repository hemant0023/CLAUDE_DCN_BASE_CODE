/*
 * ALARMS.c - see ALARMS.h
 *
 * One task looks at the conditions every few seconds and sends the messages. A message that could not be sent waits in
 * RAM and is tried again, because an alarm about a lost network can only be sent by email when the network is back.
 */
#include "ALARMS.h"
#include "APP_DEVICE.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "COMM_GSM.h"
#include "COMM_MANAGER.h"
#include "DCN_API.h"
#include "ETHERNET_CONFIGURATION.h"
#include "HEAP_DEBUG.h"
#include "IO_PINS.h"
#include "PUMP_CONTROL.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"
#include "SETTINGS_TABLE.h"
#include "SMTP_CLIENT.h"

#define LOOK_EVERY_MS 5000
#define HOLD_S 60              // so long a condition must last
#define TELL_EVERY_S 600       // at most one message for each alarm
#define MEMORY_LOW (20 * 1024) // free internal memory
#define MEMORY_GOOD (28 * 1024)
#define BLOCK_LOW (6 * 1024) // largest free block
#define BLOCK_GOOD (8 * 1024)
#define MEMORY_DIP (10 * 1024) // a short shortage, seen in the lowest value since the start
#define DIP_FOR_S 600          // so long it is shown
#define WAITING_MAX 8
#define SMS_TRIES 3
#define KEEP_S (24 * 3600) // an older message is not sent any more
#define TEXT_MAX_ 120

static const char *const NAMES[ALARM_COUNT] = {"NO_CONNECTION", "SD_CARD", "LOW_MEMORY", "DEVICE", "LIMIT", "WATER"};

typedef struct {
    bool WRONG;       // what the last look found
    bool ACTIVE;      // WRONG for HOLD_S
    bool TOLD;        // the state in the last message
    uint32_t SINCE_S; // WRONG has its value since then
    uint32_t TOLD_AT_S;
    char TEXT[TEXT_MAX_];
} CONDITION_t;

typedef struct {
    bool USED;
    bool EMAIL;       // still to be sent
    uint8_t SMS;      // one bit for each number that is left
    uint8_t TRIES[2]; // SMS, email
    uint32_t MADE_S, NEXT_S[2];
    char TEXT[TEXT_MAX_ + 40];
} WAITING_t;
enum { BY_SMS, BY_EMAIL };

/* Only the task writes these. The web server reads them, a text that changes at that moment does no harm. */
static CONDITION_t CONDITIONS[ALARM_COUNT];
static WAITING_t WAITING[WAITING_MAX];
static char LAST[2][TEXT_MAX_]; // result of the last SMS and email

static volatile uint8_t HOOTER_PIN;

uint8_t ALARMS_HOOTER_PIN(void) {
    return HOOTER_PIN;
}

uint8_t ALARMS_BUTTON_PIN(void) {
    static ALARMS_SET_t S;
    SETTINGS_GET(SET_ALARMS, &S);
    uint8_t PIN = S.HOOTER_BUTTON > 0 ? 14 + S.HOOTER_BUTTON : 0;
    memset(&S, 0, sizeof(S)); // holds the password
    return PIN;
}

static uint32_t NOW_S(void) {
    return esp_timer_get_time() / 1000000;
}

/* ==================== conditions ==================== */
/* true: something is wrong, TEXT says what. */
static bool CONNECTION_WRONG(char *TEXT, size_t SIZE) {
    MQTT_SET_t *M = MEMORY_GET(sizeof(*M));
    HTTP_SET_t *H = MEMORY_GET(sizeof(*H));
    bool WRONG = false;
    if (M != NULL && H != NULL) {
        SETTINGS_GET(SET_MQTT, M);
        SETTINGS_GET(SET_HTTP, H);
        WRONG = M->ENABLED ? COMM_ACTIVE() == COMM_AUTO : H->SERVER_URL[0] != '\0' && !NETWORK_UP();
        memset(M, 0, sizeof(*M)); // they hold passwords
        memset(H, 0, sizeof(*H));
    }
    free(M);
    free(H);
    strlcpy(TEXT, "No connection to the server", SIZE);
    return WRONG;
}

static bool CARD_WRONG(char *TEXT, size_t SIZE) {
    SD_CARD_STATE_t S;
    SD_CARD_STATE(&S);
    if (S.CONDITION == SD_CARD_FULL) {
        snprintf(TEXT, SIZE, "SD card full, %lu MB free", (unsigned long)(S.FREE_BYTES >> 20));
    } else {
        strlcpy(TEXT, S.CONDITION == SD_CARD_MISSING ? "No SD card" : "SD card cannot be read", SIZE);
    }
    return S.CONDITION != SD_CARD_READY;
}

/* CHANGE 2026-12-31: a short shortage counts too.
 * REASON: on the real board 3 KB were left for a moment, and between two looks nobody saw it. */
static bool MEMORY_DIPPED(size_t LEAST) {
    static size_t LEAST_BEFORE = SIZE_MAX;
    static uint32_t DIP_S;
    if (LEAST < MEMORY_DIP && LEAST < LEAST_BEFORE) {
        DIP_S = NOW_S();
        ESP_LOGW("ALARMS", "internal memory was low: %u bytes were free", (unsigned)LEAST);
    }
    LEAST_BEFORE = LEAST;
    return DIP_S != 0 && NOW_S() - DIP_S < DIP_FOR_S;
}

/* The limits are higher for the way back, so the alarm does not come and go. */
static bool MEMORY_WRONG(char *TEXT, size_t SIZE, bool BEFORE) {
    size_t LEAST = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    bool DIPPED = MEMORY_DIPPED(LEAST);
    size_t FREE = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    size_t BLOCK = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    snprintf(TEXT, SIZE, "Memory is low, %u KB free, largest block %u KB, least since the start %u KB",
             (unsigned)(FREE >> 10), (unsigned)(BLOCK >> 10), (unsigned)(LEAST >> 10));
    return DIPPED || FREE < (BEFORE ? MEMORY_GOOD : MEMORY_LOW) || BLOCK < (BEFORE ? BLOCK_GOOD : BLOCK_LOW);
}

static bool LOOK(ALARM_t A, const ALARMS_SET_t *S, char *TEXT, size_t SIZE) {
    switch (A) {
    case ALARM_NO_CONNECTION:
        return S->ALARM_CONNECTION && CONNECTION_WRONG(TEXT, SIZE);
    case ALARM_SD_CARD:
        return S->ALARM_STORAGE && CARD_WRONG(TEXT, SIZE);
    case ALARM_DEVICE:
        return S->ALARM_CONNECTION && DEVICES_LOST(TEXT, SIZE);
    case ALARM_LIMIT:
        return DEVICES_OUTSIDE(TEXT, SIZE);
    case ALARM_WATER:
        return S->ALARM_WATER && PUMP_WRONG(TEXT, SIZE);
    default:
        return S->ALARM_STORAGE && MEMORY_WRONG(TEXT, SIZE, CONDITIONS[A].WRONG);
    }
}

/* ==================== list of messages ==================== */
static const char *GSM_MISSING(void) {
    GSM_SET_t G;
    SETTINGS_GET(SET_GSM, &G);
    bool ON = G.GSM_ENABLED;
    memset(&G, 0, sizeof(G)); // holds the SIM PIN
    return ON ? NULL : "GSM IS OFF, NO SMS POSSIBLE";
}

static const char *SENDER(const ALARMS_SET_t *S) {
    return S->SMTP_FROM[0] != '\0' ? S->SMTP_FROM : S->SMTP_USER;
}

static const char *SMTP_MISSING(const ALARMS_SET_t *S) {
    if (S->SMTP_HOST[0] == '\0') {
        return "SMTP_HOST IS MISSING";
    }
    return strchr(SENDER(S), '@') == NULL ? "SMTP_FROM IS MISSING" : NULL;
}

static uint8_t NUMBERS(const ALARMS_SET_t *S) {
    uint8_t BITS = 0;
    for (int i = 0; i < ALARM_RECEIVERS; i++) {
        BITS |= S->SMS_NUMBERS[i][0] != '\0' ? 1 << i : 0;
    }
    return BITS;
}

static bool ADDRESSES(const ALARMS_SET_t *S) {
    for (int i = 0; i < ALARM_RECEIVERS; i++) {
        if (S->EMAIL_ADDRESSES[i][0] != '\0') {
            return true;
        }
    }
    return false;
}

static void MESSAGE_ADD(const ALARMS_SET_t *S, const char *TEXT) {
    WAITING_t *W = &WAITING[0];
    uint8_t SMS = GSM_MISSING() == NULL ? NUMBERS(S) : 0;
    bool EMAIL = SMTP_MISSING(S) == NULL && ADDRESSES(S);
    char WHEN[32] = "";
    time_t T = time(NULL);
    if (SMS == 0 && !EMAIL) {
        return;
    }
    for (int i = 0; i < WAITING_MAX && W->USED; i++) { // a free place, or the oldest message
        if (!WAITING[i].USED || WAITING[i].MADE_S < W->MADE_S) {
            W = &WAITING[i];
        }
    }
    if (W->USED) {
        ACTIVITY_LOGF("ERROR", "ALARMS", "Not sent, too many messages wait: %.60s", W->TEXT);
    }
    if (CLOCK_VALID(T)) {
        struct tm M;
        localtime_r(&T, &M);
        strftime(WHEN, sizeof(WHEN), " (%Y-%m-%d %H:%M)", &M);
    }
    memset(W, 0, sizeof(*W));
    W->USED = true;
    W->SMS = SMS;
    W->EMAIL = EMAIL;
    W->MADE_S = NOW_S();
    snprintf(W->TEXT, sizeof(W->TEXT), "%s%s", TEXT, WHEN);
}

/* ==================== sending ==================== */
/* "Device name: text". SMS takes only plain English characters. */
static void SMS_TEXT(char OUT[GSM_SMS_MAX + 1], const char *TEXT) {
    DEVICE_SET_t D;
    SETTINGS_GET(SET_DEVICE, &D);
    snprintf(OUT, GSM_SMS_MAX + 1, "%s: %s", D.DEVICE_NAME, TEXT);
    for (char *P = OUT; *P != '\0'; P++) {
        *P = *P >= 32 && *P < 127 ? *P : '?';
    }
}

static bool SMS_SEND(const char *NUMBER, const char *TEXT, char *WHY, size_t SIZE) {
    char T[GSM_SMS_MAX + 1];
    SMS_TEXT(T, TEXT);
    return GSM_SMS_SEND(NUMBER, T, WHY, SIZE);
}

static bool EMAIL_SEND(const ALARMS_SET_t *S, const char *TEXT, char *WHY, size_t SIZE) {
    DEVICE_SET_t D;
    char SUBJECT[DEVICE_NAME_LEN + TEXT_MAX_ + 8];
    char BODY[400];
    SETTINGS_GET(SET_DEVICE, &D);
    snprintf(SUBJECT, sizeof(SUBJECT), "%s: %.100s", D.DEVICE_NAME, TEXT);
    snprintf(BODY, sizeof(BODY), "%s\n\nDevice: %s\nZone: %s\nArea: %s\n", TEXT, D.DEVICE_NAME, D.ZONE_NAME,
             D.AREA_NAME);
    const SMTP_MAIL_t M = {.HOST = S->SMTP_HOST,
                           .PORT = S->SMTP_PORT,
                           .USER = S->SMTP_USER,
                           .SECRET = S->SMTP_SECRET,
                           .FROM = SENDER(S),
                           .TO = S->EMAIL_ADDRESSES,
                           .COUNT = ALARM_RECEIVERS,
                           .SUBJECT = SUBJECT,
                           .TEXT = BODY};
    return SMTP_SEND(&M, WHY, SIZE);
}

/* 1, 2, 4 ... 30 minutes. */
static uint32_t NEXT_TRY(uint8_t TRIES) {
    uint32_t MIN = TRIES < 6 ? 1u << (TRIES - 1) : 30;
    return NOW_S() + 60 * (MIN < 30 ? MIN : 30);
}

/* One number each time, so the conditions are looked at between two of them. */
static void SMS_WORK(WAITING_t *W, const ALARMS_SET_t *S) {
    int i = __builtin_ctz(W->SMS);
    char WHY[80] = "";
    const char *NUMBER = S->SMS_NUMBERS[i];
    if (NUMBER[0] == '\0' || GSM_MISSING() != NULL) {
        W->SMS &= ~(1 << i); // the settings have changed
        return;
    }
    bool OK = SMS_SEND(NUMBER, W->TEXT, WHY, sizeof(WHY));
    snprintf(LAST[BY_SMS], sizeof(LAST[0]), "%s", OK ? "SENT" : WHY);
    if (OK || ++W->TRIES[BY_SMS] >= SMS_TRIES) {
        W->SMS &= ~(1 << i);
        W->TRIES[BY_SMS] = 0;
        W->NEXT_S[BY_SMS] = 0;
        ACTIVITY_LOGF(OK ? "ALARM" : "ERROR", "ALARMS", "SMS %d: %.80s", i + 1, OK ? "sent" : WHY);
    } else {
        W->NEXT_S[BY_SMS] = NEXT_TRY(W->TRIES[BY_SMS]);
    }
}

static void EMAIL_WORK(WAITING_t *W, const ALARMS_SET_t *S) {
    char WHY[TEXT_MAX_] = "";
    if (SMTP_MISSING(S) != NULL || !ADDRESSES(S)) {
        W->EMAIL = false;
        return;
    }
    if (!NETWORK_UP()) {
        return; // waits for the network, this is not a try
    }
    bool OK = EMAIL_SEND(S, W->TEXT, WHY, sizeof(WHY));
    snprintf(LAST[BY_EMAIL], sizeof(LAST[0]), "%s", WHY);
    if (OK || W->TRIES[BY_EMAIL] == 0) {
        ACTIVITY_LOGF(OK ? "ALARM" : "ERROR", "ALARMS", "Email: %.90s", WHY);
    }
    W->EMAIL = !OK;
    W->TRIES[BY_EMAIL]++;
    W->NEXT_S[BY_EMAIL] = NEXT_TRY(W->TRIES[BY_EMAIL]);
}

/* At most one transfer in one call. */
static void MESSAGES_WORK(const ALARMS_SET_t *S) {
    for (int i = 0; i < WAITING_MAX; i++) {
        WAITING_t *W = &WAITING[i];
        if (!W->USED) {
            continue;
        }
        if (NOW_S() - W->MADE_S > KEEP_S || (W->SMS == 0 && !W->EMAIL)) {
            W->USED = false;
        } else if (W->SMS != 0 && NOW_S() >= W->NEXT_S[BY_SMS]) {
            SMS_WORK(W, S);
            return;
        } else if (W->EMAIL && NOW_S() >= W->NEXT_S[BY_EMAIL]) {
            EMAIL_WORK(W, S);
            return;
        }
    }
}

/* ==================== watching ==================== */
static void CONDITION_WORK(ALARM_t A, const ALARMS_SET_t *S) {
    CONDITION_t *C = &CONDITIONS[A];
    char TEXT[TEXT_MAX_] = "";
    char MESSAGE[TEXT_MAX_ + 16];
    uint32_t NOW = NOW_S();
    bool WRONG = LOOK(A, S, TEXT, sizeof(TEXT));
    if (WRONG != C->WRONG) {
        C->WRONG = WRONG;
        C->SINCE_S = NOW;
    }
    /* CHANGE 2026-12-31: the text follows what is wrong now.
     * REASON: a slave that was lost later was never named. */
    if (WRONG) {
        strlcpy(C->TEXT, TEXT, sizeof(C->TEXT));
    }
    if (WRONG != C->ACTIVE && NOW - C->SINCE_S >= HOLD_S) {
        C->ACTIVE = WRONG;
        ACTIVITY_LOGF("ALARM", "SYSTEM", "%s%s", WRONG ? "" : "Good again: ", C->TEXT);
    }
    if (C->ACTIVE != C->TOLD && (C->TOLD_AT_S == 0 || NOW - C->TOLD_AT_S >= TELL_EVERY_S)) {
        C->TOLD = C->ACTIVE;
        C->TOLD_AT_S = NOW;
        snprintf(MESSAGE, sizeof(MESSAGE), "%s%s", C->ACTIVE ? "ALARM: " : "Good again: ", C->TEXT);
        MESSAGE_ADD(S, MESSAGE);
    }
}

static void TASK(void *arg) {
    static ALARMS_SET_t S;
    (void)arg;
    for (;;) {
        SETTINGS_GET(SET_ALARMS, &S);
        uint8_t PIN = S.HOOTER > 0 ? 14 + S.HOOTER : 0; // C15 or C16
        HOOTER_PIN = PIN > 0 && IO_PINS_ALARM_REFUSED(PIN) == NULL ? PIN : 0;
        for (int i = 0; i < ALARM_COUNT; i++) {
            CONDITION_WORK(i, &S);
        }
        MESSAGES_WORK(&S);
        memset(&S, 0, sizeof(S)); // holds the password
        vTaskDelay(pdMS_TO_TICKS(LOOK_EVERY_MS));
    }
}

esp_err_t ALARMS_START(void) {
    BaseType_t OK = xTaskCreate(TASK, "ALARMS", 7168, NULL, tskIDLE_PRIORITY + 1, NULL);
    ESP_LOGI("ALARMS", "%s", OK == pdPASS ? "started" : "not started, no memory");
    return OK == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

/* ==================== web addresses ==================== */
int ALARMS_ACTIVE_COUNT(void) {
    int N = 0;
    for (int i = 0; i < ALARM_COUNT; i++) {
        N += CONDITIONS[i].ACTIVE;
    }
    return N;
}

cJSON *ALARMS_STATE(void) {
    ALARMS_SET_t S;
    int COUNT = 0;
    SETTINGS_GET(SET_ALARMS, &S);
    const char *SMS = GSM_MISSING();
    const char *EMAIL = SMTP_MISSING(&S);
    cJSON *O = cJSON_CreateObject();
    cJSON *L = cJSON_AddArrayToObject(O, "ALARMS");
    for (int i = 0; i < ALARM_COUNT; i++) {
        const CONDITION_t *C = &CONDITIONS[i];
        cJSON *A = cJSON_CreateObject();
        cJSON_AddStringToObject(A, "NAME", NAMES[i]);
        cJSON_AddBoolToObject(A, "ACTIVE", C->ACTIVE);
        cJSON_AddStringToObject(A, "TEXT", C->ACTIVE ? C->TEXT : "");
        cJSON_AddNumberToObject(A, "FOR_S", C->ACTIVE ? NOW_S() - C->SINCE_S : 0);
        cJSON_AddItemToArray(L, A);
    }
    for (int i = 0; i < WAITING_MAX; i++) {
        COUNT += WAITING[i].USED;
    }
    cJSON_AddNumberToObject(O, "WAITING", COUNT);
    cJSON_AddStringToObject(O, "SMS", SMS != NULL ? SMS : NUMBERS(&S) == 0 ? "NO NUMBERS" : "READY");
    cJSON_AddStringToObject(O, "EMAIL", !ADDRESSES(&S) ? "NO ADDRESSES" : EMAIL != NULL ? EMAIL : "READY");
    cJSON_AddStringToObject(O, "LAST_SMS", LAST[BY_SMS]);
    cJSON_AddStringToObject(O, "LAST_EMAIL", LAST[BY_EMAIL]);
    memset(&S, 0, sizeof(S)); // holds the password
    return O;
}

static const char TEST_TEXT[] = "Test message, all is good";

static void SMS_TEST(const ALARMS_SET_t *S, DCN_ANSWER_t *A) {
    const char *NO = NUMBERS(S) == 0 ? "NO NUMBERS IN SMS_NUMBERS" : GSM_MISSING();
    char WHY[80] = "";
    int GOOD = 0;
    int ALL = 0;
    if (NO != NULL) {
        DCN_REFUSE(A, 409, "%s", NO);
        return;
    }
    for (int i = 0; i < ALARM_RECEIVERS; i++) {
        if (S->SMS_NUMBERS[i][0] != '\0') {
            ALL++;
            GOOD += SMS_SEND(S->SMS_NUMBERS[i], TEST_TEXT, WHY, sizeof(WHY));
        }
    }
    if (GOOD < ALL) {
        DCN_REFUSE(A, 409, "SMS SENT TO %d OF %d NUMBERS. LAST ERROR: %s", GOOD, ALL, WHY);
    } else {
        DCN_SAY(A, "SMS SENT TO %d NUMBERS", GOOD);
    }
}

static void EMAIL_TEST(const ALARMS_SET_t *S, DCN_ANSWER_t *A) {
    const char *NO = !ADDRESSES(S) ? "NO ADDRESSES IN EMAIL_ADDRESSES" : SMTP_MISSING(S);
    char WHY[TEXT_MAX_] = "";
    if (NO == NULL && !NETWORK_UP()) {
        NO = "NO NETWORK";
    }
    if (NO != NULL) {
        DCN_REFUSE(A, 409, "%s", NO);
    } else if (EMAIL_SEND(S, TEST_TEXT, WHY, sizeof(WHY))) {
        DCN_SAY(A, "EMAIL %s", WHY);
    } else {
        DCN_REFUSE(A, 409, "EMAIL NOT SENT. %s", WHY);
    }
}

static void TEST_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    const char *WAY = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "WAY"));
    ALARMS_SET_t *S = MEMORY_GET(sizeof(*S));
    if (S == NULL) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
        return;
    }
    SETTINGS_GET(SET_ALARMS, S);
    if (WAY != NULL && strcmp(WAY, "SMS") == 0) {
        SMS_TEST(S, A);
    } else if (WAY != NULL && strcmp(WAY, "EMAIL") == 0) {
        EMAIL_TEST(S, A);
    } else {
        DCN_REFUSE(A, 400, "WAY MUST BE SMS OR EMAIL");
    }
    memset(S, 0, sizeof(*S)); // holds the password
    free(S);
}

void ALARMS_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/alarms/test",
         .PLACE = "ALARMS",
         .APPLY = TEST_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_ALARMS,
         .RIGHT = RIGHT_CONTROL,
         .JOB = true},
    };
    DCN_API_REGISTER(R, 1);
}
