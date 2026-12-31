/*
 * BATCH.c
 *
 * The list of batches, their states and their web addresses, see BATCH.h. The rows are written by DATA_LOG.c.
 */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "BATCH.h"
#include "BOARD_CONFIG.h"
#include "DCN_API.h"
#include "DCN_CONFIGURATION.h"
#include "ENERGY_METER.h"
#include "HEAP_DEBUG.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"

#define TAG "BATCH"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define SPACE "BATCH"
#define PATH_HEAD "/batches/"
#define EVERY_MIN 5
#define EVERY_MAX 65535
#define PATH_SIZE 128
#define WRONG_MOST 5
#define WRONG_WAIT_S 60

typedef enum { BATCH_NONE, BATCH_READY, BATCH_RUNS, BATCH_PAUSED, BATCH_COMPLETED, BATCH_CANCELLED } STATE_t;
static const char *const STATES[] = {"NONE", "READY", "RUNNING", "PAUSED", "COMPLETED", "CANCELLED"};
enum { DO_START, DO_PAUSE, DO_CONTINUE, DO_COMPLETE, DO_CANCEL, DO_DELETE };

typedef struct {
    BATCH_COPY_t C;
    uint8_t STATE; // STATE_t
    uint32_t PAUSES;
    int64_t STARTED, ENDED; // seconds since 1970, 0: not yet or the clock was not set
    uint32_t START_AT, END_AT; // seconds since 1970, 0: by hand
    char BY[USER_ID_MAX_LEN + 1];
    int64_t SAVED_US; // the last row, time since the start of the device. 0: none yet
    bool TROUBLE;  // the last row could not be written
    struct BATCH_ENERGY *ENERGY; // one for each slave, from the start on. NULL: not started
} BATCH_t;

/* The energy counter of a meter. TOTAL is the one of ENERGY_NOW, it goes on when the meter begins again at 0. */
typedef struct BATCH_ENERGY {
    uint8_t SLAVE;          // 0: the end of the list
    double FROM, TO, TOTAL; // FROM and TO: what the meter shows. TOTAL: at the start. NAN: not read yet
    double USED;            // NAN while the batch runs. After its end, and until the same name starts again: the result
} BATCH_ENERGY_t;

static BATCH_t *LIST;
static SemaphoreHandle_t LOCK;
static uint32_t RUNS;
static volatile uint32_t CHANGES;
static volatile uint32_t SLAVES_NOW; // of all running batches

static bool TAKE(void) {
    if (LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE) {
        return true;
    }
    ESP_LOGW(TAG, "busy");
    return false;
}

static int64_t NOW_S(void) {
    time_t T = time(NULL);
    return CLOCK_VALID(T) ? T : 0;
}

/* ==================== names ==================== */
/* The place of a finished batch with this name, its files and its energy go on. 0: a new name. LOCK is taken.
 * WHY: not NULL when the name cannot be used now. */
static int NAME_PLACE(const char *NAME, const char **WHY) {
    char A[BATCH_NAME_LEN + 1], B[BATCH_NAME_LEN + 1];
    SD_CARD_SAFE_NAME(NAME, A, sizeof(A));
    *WHY = A[0] == '\0' ? "NAME MUST HAVE LETTERS A TO Z OR DIGITS" : NULL;
    for (int i = 0; *WHY == NULL && i < BATCHES_MAX; i++) {
        SD_CARD_SAFE_NAME(LIST[i].C.NAME, B, sizeof(B));
        if (LIST[i].STATE == BATCH_NONE || strcasecmp(A, B) != 0) {
            continue;
        }
        if (LIST[i].STATE != BATCH_COMPLETED && LIST[i].STATE != BATCH_CANCELLED) {
            *WHY = "A BATCH WITH THIS NAME IS NOT FINISHED YET";
        } else if (LIST[i].C.EVENT[0] != '\0') {
            *WHY = "THE LAST ROW OF THIS BATCH IS BEING SAVED, TRY AGAIN";
        } else {
            return i + 1;
        }
    }
    return 0;
}

/* ==================== energy ==================== */
/* Fills in the start of meters that were not read before. true: something is new.
 * A batch with the same name as before goes on with its result: what was used between the two is not counted. */
static bool ENERGY_BEGIN(BATCH_t *B) {
    bool NEW = false;
    for (BATCH_ENERGY_t *E = B->ENERGY; E != NULL && E->SLAVE != 0; E++) {
        double TOTAL, COUNTER;
        if (isnan(E->TOTAL) && ENERGY_NOW(E->SLAVE, &TOTAL, &COUNTER)) {
            E->TOTAL = isnan(E->USED) ? TOTAL : TOTAL - E->USED;
            E->FROM = isnan(E->FROM) ? COUNTER : E->FROM;
            E->USED = NAN;
            NEW = true;
        }
    }
    return NEW;
}

/* Exactly the memory for the slaves of the batch. Slaves that were in it before keep their start.
 * false: no memory, the batch works without the energy. The old list stays with its owner. */
static bool ENERGY_LIST(BATCH_t *B) {
    const BATCH_ENERGY_t *OLD = B->ENERGY;
    int N = __builtin_popcount(B->C.SLAVES), K = 0;
    B->ENERGY = MEMORY_GET((N + 1) * sizeof(BATCH_ENERGY_t));
    if (B->ENERGY == NULL) {
        return false;
    }
    for (int i = 1; i <= DEVICES_MAX; i++) {
        if (!(B->C.SLAVES & (1UL << (i - 1)))) {
            continue;
        }
        BATCH_ENERGY_t *E = &B->ENERGY[K++];
        *E = (BATCH_ENERGY_t){.SLAVE = i, .FROM = NAN, .TO = NAN, .TOTAL = NAN, .USED = NAN};
        for (const BATCH_ENERGY_t *O = OLD; O != NULL && O->SLAVE != 0; O++) {
            if (O->SLAVE == i) {
                *E = *O;
                E->TOTAL = isnan(O->USED) ? O->TOTAL : NAN; // see ENERGY_BEGIN
            }
        }
    }
    ENERGY_BEGIN(B);
    return true;
}

/* TO and USED until now. A new meter with this number may have a smaller TOTAL, then there is no result. */
static BATCH_ENERGY_t ENERGY_SO_FAR(const BATCH_t *B, const BATCH_ENERGY_t *E) {
    BATCH_ENERGY_t X = *E;
    double TOTAL, COUNTER;
    bool OPEN = B->STATE == BATCH_RUNS || B->STATE == BATCH_PAUSED;
    if (OPEN && !isnan(E->TOTAL) && ENERGY_NOW(E->SLAVE, &TOTAL, &COUNTER) && TOTAL >= E->TOTAL) {
        X.TO = COUNTER;
        X.USED = TOTAL - E->TOTAL;
    }
    return X;
}

/* Meters only. SAVE: as it is in NVS. */
static cJSON *ENERGY_LIST_JSON(const BATCH_t *B, bool SAVED) {
    cJSON *A = cJSON_CreateArray();
    for (const BATCH_ENERGY_t *E = B->ENERGY; E != NULL && E->SLAVE != 0; E++) {
        BATCH_ENERGY_t X = SAVED ? *E : ENERGY_SO_FAR(B, E);
        const double ROW[] = {X.SLAVE, X.FROM, X.TO, X.USED, X.TOTAL};
        if (SAVED || !isnan(X.TOTAL)) {
            cJSON_AddItemToArray(A, cJSON_CreateDoubleArray(ROW, COUNT_OF(ROW))); // NAN is printed as null
        }
    }
    return A;
}

static double NUMBER_OR_NAN(const cJSON *ROW, int PLACE) {
    const cJSON *N = cJSON_GetArrayItem(ROW, PLACE);
    return cJSON_IsNumber(N) ? N->valuedouble : NAN;
}

static void ENERGY_LOAD(BATCH_t *B, const cJSON *A) {
    const cJSON *ROW;
    int N = cJSON_GetArraySize(A), K = 0;
    B->ENERGY = N > 0 && N <= DEVICES_MAX ? MEMORY_GET((N + 1) * sizeof(BATCH_ENERGY_t)) : NULL;
    if (B->ENERGY == NULL) {
        return;
    }
    cJSON_ArrayForEach(ROW, A) {
        const cJSON *S = cJSON_GetArrayItem(ROW, 0);
        if (cJSON_IsNumber(S) && S->valueint >= 1 && S->valueint <= DEVICES_MAX) {
            B->ENERGY[K++] = (BATCH_ENERGY_t){.SLAVE = S->valueint,
                                              .FROM = NUMBER_OR_NAN(ROW, 1),
                                              .TO = NUMBER_OR_NAN(ROW, 2),
                                              .USED = NUMBER_OR_NAN(ROW, 3),
                                              .TOTAL = NUMBER_OR_NAN(ROW, 4)};
        }
    }
}

/* ==================== saving ==================== */
static cJSON *SLAVES_JSON(uint32_t SLAVES) {
    cJSON *A = cJSON_CreateArray();
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (SLAVES & (1UL << i)) {
            cJSON_AddItemToArray(A, cJSON_CreateNumber(i + 1));
        }
    }
    return A;
}

static cJSON *BATCH_JSON(const BATCH_t *B, bool SAVED) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "NAME", B->C.NAME);
    cJSON_AddItemToObject(O, "SLAVES", SLAVES_JSON(B->C.SLAVES));
    cJSON_AddNumberToObject(O, "EVERY_S", B->C.EVERY_S);
    cJSON_AddStringToObject(O, "STATE", STATES[B->STATE]);
    cJSON_AddNumberToObject(O, "PAUSES", B->PAUSES);
    cJSON_AddNumberToObject(O, "STARTED", B->STARTED);
    cJSON_AddNumberToObject(O, "ENDED", B->ENDED);
    cJSON_AddNumberToObject(O, "START_AT", B->START_AT);
    cJSON_AddNumberToObject(O, "END_AT", B->END_AT);
    cJSON_AddStringToObject(O, "BY", B->BY);
    cJSON_AddItemToObject(O, "ENERGY", ENERGY_LIST_JSON(B, SAVED));
    return O;
}

static void KEY_OF(int NUMBER, char OUT[8]) {
    snprintf(OUT, 8, "B%02u", (unsigned)NUMBER % 100);
}

static esp_err_t SAVE(int NUMBER, const BATCH_t *B) {
    char KEY[8];
    KEY_OF(NUMBER, KEY);
    if (B->STATE == BATCH_NONE) {
        return DEVICE_TEXT_DELETE(SPACE, KEY);
    }
    cJSON *O = BATCH_JSON(B, true);
    char *T = cJSON_PrintUnformatted(O);
    cJSON_Delete(O);
    esp_err_t r = T != NULL ? DEVICE_TEXT_SAVE(SPACE, KEY, T) : ESP_ERR_NO_MEM;
    free(T);
    return r;
}

static bool SLAVES_READ(const cJSON *BODY, uint32_t *OUT, JSON_WHY_t *WHY) {
    const cJSON *A = cJSON_GetObjectItemCaseSensitive(BODY, "SLAVES");
    const cJSON *N;
    uint32_t BITS = 0;
    cJSON_ArrayForEach(N, A) {
        if (!cJSON_IsNumber(N) || N->valueint < 1 || N->valueint > DEVICES_MAX || N->valuedouble != N->valueint) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "SLAVES MUST BE NUMBERS FROM 1 TO %d", DEVICES_MAX);
            return false;
        }
        BITS |= 1UL << (N->valueint - 1);
    }
    if (!cJSON_IsArray(A) || BITS == 0) {
        strlcpy(WHY->TEXT, "SLAVES MUST HAVE AT LEAST ONE SLAVE", sizeof(WHY->TEXT));
        return false;
    }
    *OUT = BITS;
    return true;
}

static const char *RESTART_WHY(void) {
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return "POWER ON";
    case ESP_RST_BROWNOUT:
        return "LOW VOLTAGE";
    case ESP_RST_SW:
        return "BY A USER OR UPDATE";
    case ESP_RST_PANIC:
        return "PROGRAM ERROR";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "WATCHDOG";
    default:
        return "OTHER REASON";
    }
}

static void LOAD_KEY(const char *KEY, void *ARG) {
    (void)ARG;
    int N = KEY[0] == 'B' ? atoi(KEY + 1) : 0;
    if (N < 1 || N > BATCHES_MAX) {
        return;
    }
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
    BATCH_t B = {0};
    JSON_WHY_t WHY = {"NO JSON"};
    int STATE = 0;
    bool OK = O != NULL && JSON_FIELD_TEXT(O, "NAME", B.C.NAME, sizeof(B.C.NAME), true, &WHY) &&
              JSON_FIELD_TEXT(O, "BY", B.BY, sizeof(B.BY), false, &WHY) &&
              JSON_FIELD_U32(O, "EVERY_S", EVERY_MIN, EVERY_MAX, true, &B.C.EVERY_S, &WHY) &&
              JSON_FIELD_U32(O, "PAUSES", 0, UINT32_MAX, false, &B.PAUSES, &WHY) &&
              JSON_FIELD_U32(O, "START_AT", 0, UINT32_MAX, false, &B.START_AT, &WHY) &&
              JSON_FIELD_U32(O, "END_AT", 0, UINT32_MAX, false, &B.END_AT, &WHY) &&
              JSON_FIELD_CHOICE(O, "STATE", STATES, COUNT_OF(STATES), &STATE, &WHY) &&
              SLAVES_READ(O, &B.C.SLAVES, &WHY);
    if (OK) {
        B.STATE = STATE;
        B.STARTED = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(O, "STARTED"));
        B.ENDED = cJSON_GetNumberValue(cJSON_GetObjectItemCaseSensitive(O, "ENDED"));
        B.C.RUN = ++RUNS;
        ENERGY_LOAD(&B, cJSON_GetObjectItemCaseSensitive(O, "ENERGY"));
        LIST[N - 1] = B;
        if (STATE == BATCH_RUNS) {
            /* The file shows the gap and its reason. */
            snprintf(LIST[N - 1].C.EVENT, sizeof(B.C.EVENT), "RESTART %s", RESTART_WHY());
            ACTIVITY_LOGF("BATCH", "SYSTEM", "Batch %s goes on after the restart: %s", B.C.NAME, RESTART_WHY());
        }
    } else {
        ESP_LOGE(TAG, "batch %d is left out: %s", N, WHY.TEXT);
    }
    cJSON_Delete(O);
    free(T);
}

/* LOCK is taken, or nothing else runs yet. */
static void SLAVES_COUNT(void) {
    uint32_t BITS = 0;
    for (int i = 0; i < BATCHES_MAX; i++) {
        BITS |= LIST[i].STATE == BATCH_RUNS ? LIST[i].C.SLAVES : 0;
    }
    SLAVES_NOW = BITS;
}

uint32_t BATCH_SLAVES_NOW(void) {
    return SLAVES_NOW;
}

uint32_t BATCH_CHANGES(void) {
    return CHANGES;
}

int BATCHES_COUNT_NOW(void) {
    int N = 0;
    if (LIST != NULL && TAKE()) {
        for (int i = 0; i < BATCHES_MAX; i++) {
            N += LIST[i].STATE == BATCH_RUNS;
        }
        xSemaphoreGive(LOCK);
    }
    return N;
}

esp_err_t BATCH_START(void) {
    LOCK = xSemaphoreCreateMutex();
    LIST = MEMORY_GET(BATCHES_MAX * sizeof(*LIST)); // empty
    if (LOCK == NULL || LIST == NULL) {
        free(LIST);
        LIST = NULL;
        return ESP_ERR_NO_MEM;
    }
    DEVICE_TEXT_EACH(SPACE, LOAD_KEY, NULL);
    SLAVES_COUNT();
    ESP_LOGI(TAG, "start, %" PRIu32 " batches", RUNS);
    return ESP_OK;
}

/* ==================== for DATA_LOG.c ==================== */
bool BATCH_RUNNING(int NUMBER, BATCH_COPY_t *OUT) {
    if (LIST == NULL || !TAKE()) {
        return false;
    }
    const BATCH_t *B = &LIST[NUMBER - 1];
    bool YES = B->STATE == BATCH_RUNS || B->C.EVENT[0] != '\0';
    if (YES) {
        *OUT = B->C;
        OUT->ENDS = B->STATE != BATCH_RUNS;
    }
    xSemaphoreGive(LOCK);
    return YES;
}

void BATCH_SAVED(int NUMBER, uint32_t RUN, bool OK) {
    if (LIST == NULL || !TAKE()) {
        return;
    }
    if (LIST[NUMBER - 1].C.RUN != RUN) {
        xSemaphoreGive(LOCK); // changed meanwhile, its new event is still to be written
        return;
    }
    LIST[NUMBER - 1].C.EVENT[0] = '\0'; // one try only, also without a card
    LIST[NUMBER - 1].TROUBLE = !OK;
    if (OK) {
        LIST[NUMBER - 1].SAVED_US = esp_timer_get_time();
    }
    /* A meter that did not answer at the start. */
    if (LIST[NUMBER - 1].STATE == BATCH_RUNS && ENERGY_BEGIN(&LIST[NUMBER - 1])) {
        SAVE(NUMBER, &LIST[NUMBER - 1]);
    }
    xSemaphoreGive(LOCK);
}

void BATCH_OLD_FORM_ADD(cJSON *O, int NUMBER) {
    static const char *const OLD[] = {"AVAILABLE", "AVAILABLE", "RUNNING", "PAUSE", "COMPLETE", "END"};
    char NAME[BATCH_NAME_LEN + 1] = "";
    uint8_t STATE = BATCH_NONE;
    if (LIST != NULL && TAKE()) {
        for (int i = 0; i < BATCHES_MAX && STATE != BATCH_RUNS; i++) {
            bool OPEN = LIST[i].STATE == BATCH_RUNS || LIST[i].STATE == BATCH_PAUSED;
            if (OPEN && NUMBER >= 1 && (LIST[i].C.SLAVES & (1UL << (NUMBER - 1)))) {
                STATE = LIST[i].STATE; // a running one goes before a paused one
                strlcpy(NAME, LIST[i].C.NAME, sizeof(NAME));
            }
        }
        xSemaphoreGive(LOCK);
    }
    cJSON_AddStringToObject(O, "DEVICE_BATCH_STATE", OLD[STATE]);
    cJSON_AddStringToObject(O, "DEVICE_BATCH_ID", NAME);
    cJSON_AddStringToObject(O, "PRODUCT_NAME", ""); // batches have no product here
    cJSON_AddStringToObject(O, "PRODUCT_CODE", "");
    cJSON_AddNumberToObject(O, "RUN_STOP_STATE", 0); // of a PID controller
    cJSON_AddStringToObject(O, "RUN_STOP_STATE_CONDITION", "DISABLE");
}

/* ==================== web ==================== */
static esp_err_t LIST_GET(httpd_req_t *req) {
    if (LIST == NULL || !TAKE()) {
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (int i = 0; i < BATCHES_MAX; i++) {
        const BATCH_t *B = &LIST[i];
        if (B->STATE == BATCH_NONE) {
            continue;
        }
        char SAFE[BATCH_NAME_LEN + 1], FILE_NAME[BATCH_NAME_LEN + 8];
        SD_CARD_SAFE_NAME(B->C.NAME, SAFE, sizeof(SAFE));
        snprintf(FILE_NAME, sizeof(FILE_NAME), "%s.CSV", SAFE);
        cJSON *O = BATCH_JSON(B, false);
        cJSON_AddNumberToObject(O, "NUMBER", i + 1);
        cJSON_AddStringToObject(O, "FILE", FILE_NAME); // the same in the folder of each slave
        if (B->SAVED_US > 0) {
            cJSON_AddNumberToObject(O, "SAVED_S", (esp_timer_get_time() - B->SAVED_US) / 1000000); // seconds ago
        } else {
            cJSON_AddNullToObject(O, "SAVED_S");
        }
        cJSON_AddBoolToObject(O, "TROUBLE", B->STATE == BATCH_RUNS && B->TROUBLE);
        cJSON_AddItemToArray(A, O);
    }
    xSemaphoreGive(LOCK);
    cJSON_AddNumberToObject(D, "BATCHES_MAX", BATCHES_MAX);
    cJSON_AddNumberToObject(D, "NOW", (double)NOW_S()); // 0: the clock is not set, no batch starts or ends by itself
    cJSON_AddNumberToObject(D, "EVERY_MIN", EVERY_MIN);
    cJSON_AddNumberToObject(D, "EVERY_MAX", EVERY_MAX);
    return DCN_API_DATA(req, D);
}

/* The login password of the user who sends the change. After some wrong ones nobody can try for a while. */
static bool PASSWORD_OK(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static uint32_t WRONG;
    static int64_t UNTIL_US;
    const char *PASSWORD = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "USER_PASSWORD"));
    AUTH_CONTEXT_t U;
    int64_t LEFT = UNTIL_US - esp_timer_get_time();
    if (LEFT > 0) {
        A->RETRY_AFTER_S = LEFT / 1000000 + 1;
        DCN_REFUSE(A, 429, "TOO MANY WRONG PASSWORDS, WAIT %u SECONDS", A->RETRY_AFTER_S);
        return false;
    }
    if (PASSWORD == NULL || PASSWORD[0] == '\0') {
        DCN_REFUSE(A, 400, "USER_PASSWORD IS MISSING");
        return false;
    }
    if (!USERS_LOGIN(C->USER->USER_ID, PASSWORD, &U)) {
        if (++WRONG >= WRONG_MOST) {
            WRONG = 0;
            UNTIL_US = esp_timer_get_time() + WRONG_WAIT_S * 1000000LL;
        }
        DCN_REFUSE(A, 403, "USER_PASSWORD IS WRONG");
        return false;
    }
    WRONG = 0;
    return true;
}

/* NULL: every slave is set up.
 * CHANGE 2026-12-30: a slave that waits is refused too. REASON: its batch would never get a row. */
static const char *SLAVES_REFUSED(uint32_t SLAVES) {
    char NAME[LABEL_LEN + 1];
    bool OK = true;
    for (int i = 1; OK && i <= DEVICES_MAX; i++) {
        OK = !(SLAVES & (1UL << (i - 1))) || DEVICE_NAME_GET(i, NAME);
    }
    return OK ? NULL : "A SLAVE OF THE LIST DOES NOT EXIST OR BELONGS TO ANOTHER SYSTEM";
}

/* The energy of NEXT when its state or slaves have changed. LIST still has the batch before. */
static void ENERGY_FOLLOW(int NUMBER, BATCH_t *NEXT) {
    const BATCH_t *OLD = &LIST[NUMBER - 1];
    bool OPEN = NEXT->STATE == BATCH_RUNS || NEXT->STATE == BATCH_PAUSED;
    bool WAS_OPEN = OLD->STATE == BATCH_RUNS || OLD->STATE == BATCH_PAUSED;
    if (OPEN && (!WAS_OPEN || NEXT->ENERGY == NULL || NEXT->C.SLAVES != OLD->C.SLAVES)) {
        ENERGY_LIST(NEXT);
    } else if (NEXT->STATE == BATCH_COMPLETED || NEXT->STATE == BATCH_CANCELLED) {
        for (BATCH_ENERGY_t *E = NEXT->ENERGY; E != NULL && E->SLAVE != 0; E++) {
            *E = ENERGY_SO_FAR(OLD, E);
        }
    }
}

/* LOCK is taken. Saves NEXT as batch NUMBER and answers. */
static void USE(int NUMBER, BATCH_t *NEXT, const char *WHAT, DCN_ANSWER_t *A) {
    char NAME[BATCH_NAME_LEN + 1];
    const BATCH_t *OLD = &LIST[NUMBER - 1];
    strlcpy(NAME, NEXT->STATE != BATCH_NONE ? NEXT->C.NAME : OLD->C.NAME, sizeof(NAME));
    /* Another END_AT of a running batch gives no row of its own. */
    bool SAME = NEXT->STATE == BATCH_RUNS && OLD->STATE == BATCH_RUNS;
    NEXT->C.RUN = SAME ? OLD->C.RUN : ++RUNS;
    CHANGES++;
    ENERGY_FOLLOW(NUMBER, NEXT);
    esp_err_t r = SAVE(NUMBER, NEXT);
    if (r != ESP_OK) {
        if (NEXT->ENERGY != LIST[NUMBER - 1].ENERGY) {
            free(NEXT->ENERGY);
        }
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", DEVICE_TEXT_WHY(r));
        return;
    }
    if (NEXT->ENERGY != LIST[NUMBER - 1].ENERGY) {
        free(LIST[NUMBER - 1].ENERGY); // of the batch before, or the shorter list
    }
    LIST[NUMBER - 1] = *NEXT;
    SLAVES_COUNT();
    A->DATA = cJSON_CreateObject();
    cJSON_AddNumberToObject(A->DATA, "NUMBER", NUMBER);
    snprintf(A->FIELDS, sizeof(A->FIELDS), "%s %s", NAME, WHAT);
    DCN_SAY(A, "DONE");
}

/* 0: none. LOCK is taken. */
static int OLDEST_FINISHED(void) {
    int N = 0;
    for (int i = 0; i < BATCHES_MAX; i++) {
        bool DONE = LIST[i].STATE == BATCH_COMPLETED || LIST[i].STATE == BATCH_CANCELLED;
        if (DONE && LIST[i].C.EVENT[0] == '\0' && (N == 0 || LIST[i].ENDED < LIST[N - 1].ENDED)) {
            N = i + 1;
        }
    }
    return N;
}

/* Reads START_AT and END_AT into B, what is not sent stays. NULL: good, else the reason. */
static const char *TIMES_READ(const cJSON *BODY, BATCH_t *B, JSON_WHY_t *WHY) {
    int64_t NOW = NOW_S();
    uint32_t OLD_END = B->END_AT, OLD_START = B->START_AT;
    if (!JSON_FIELD_U32(BODY, "START_AT", 0, UINT32_MAX, false, &B->START_AT, WHY) ||
        !JSON_FIELD_U32(BODY, "END_AT", 0, UINT32_MAX, false, &B->END_AT, WHY)) {
        return WHY->TEXT;
    }
    bool NEW_START = B->START_AT != 0 && B->START_AT != OLD_START;
    bool NEW_END = B->END_AT != 0 && B->END_AT != OLD_END;
    if ((NEW_START || NEW_END) && NOW == 0) {
        return "THE CLOCK OF THE DEVICE IS NOT SET, SO IT CANNOT START OR END BY ITSELF";
    }
    if (NEW_START && B->START_AT <= NOW) {
        return "START_AT IS OVER ALREADY";
    }
    if (NEW_END && B->END_AT <= NOW) {
        return "END_AT IS OVER ALREADY";
    }
    if (B->STATE == BATCH_READY && B->START_AT != 0 && B->END_AT != 0 && B->END_AT <= B->START_AT) {
        return "END_AT MUST BE AFTER START_AT";
    }
    return NULL;
}

static void NEW_BATCH(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"NAME", "SLAVES", "EVERY_S", "START", "START_AT", "END_AT", "USER_PASSWORD"};
    JSON_WHY_t WHY;
    BATCH_t B = {.STATE = BATCH_READY};
    bool GO = false;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_RULE(C->BODY, "NAME", B.C.NAME, sizeof(B.C.NAME), true, RULE_ANY, &WHY) ||
        !JSON_FIELD_U32(C->BODY, "EVERY_S", EVERY_MIN, EVERY_MAX, true, &B.C.EVERY_S, &WHY) ||
        !JSON_FIELD_BOOL(C->BODY, "START", &GO, &WHY) || !SLAVES_READ(C->BODY, &B.C.SLAVES, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    const char *NO = TIMES_READ(C->BODY, &B, &WHY);
    NO = NO == NULL && GO && B.START_AT != 0 ? "START AND START_AT CANNOT BE TOGETHER" : NO;
    if (NO != NULL) {
        DCN_REFUSE(A, 400, "%s", NO);
        return;
    }
    NO = SLAVES_REFUSED(B.C.SLAVES);
    if (NO != NULL) {
        DCN_REFUSE(A, 409, "%s", NO);
        return;
    }
    strlcpy(B.BY, C->USER->USER_ID, sizeof(B.BY));
    if (GO) {
        B.STATE = BATCH_RUNS;
        B.STARTED = NOW_S();
        strlcpy(B.C.EVENT, "START", sizeof(B.C.EVENT));
    }
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    int N = NAME_PLACE(B.C.NAME, &NO);
    B.ENERGY = N > 0 ? LIST[N - 1].ENERGY : NULL;
    for (int i = 0; N == 0 && i < BATCHES_MAX; i++) {
        N = LIST[i].STATE == BATCH_NONE ? i + 1 : 0;
    }
    N = N == 0 ? OLDEST_FINISHED() : N; // a full list gives up its oldest finished batch, the files stay
    NO = NO == NULL && N == 0 ? "THE LIST IS FULL, COMPLETE OR CANCEL A BATCH FIRST" : NO;
    if (NO != NULL) {
        DCN_REFUSE(A, 409, "%s", NO);
    } else {
        A->STATUS = 201;
        USE(N, &B, GO ? "created and started" : B.START_AT != 0 ? "created, starts by itself" : "created", A);
    }
    xSemaphoreGive(LOCK);
}

static void CHANGE_BATCH(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"SLAVES", "EVERY_S", "START_AT", "END_AT", "USER_PASSWORD"};
    JSON_WHY_t WHY;
    uint32_t SLAVES = 0, EVERY = 0;
    int N = atoi(C->PATH + strlen(PATH_HEAD));
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_U32(C->BODY, "EVERY_S", EVERY_MIN, EVERY_MAX, true, &EVERY, &WHY) ||
        !SLAVES_READ(C->BODY, &SLAVES, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    const char *NO = SLAVES_REFUSED(SLAVES);
    if (NO != NULL) {
        DCN_REFUSE(A, 409, "%s", NO);
        return;
    }
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    if (N < 1 || N > BATCHES_MAX || LIST[N - 1].STATE == BATCH_NONE) {
        DCN_REFUSE(A, 404, "THIS BATCH DOES NOT EXIST");
    } else if (LIST[N - 1].STATE > BATCH_PAUSED) {
        DCN_REFUSE(A, 409, "THIS BATCH IS FINISHED");
    } else {
        BATCH_t B = LIST[N - 1];
        NO = TIMES_READ(C->BODY, &B, &WHY);
        if (B.STATE != BATCH_READY) {
            B.START_AT = LIST[N - 1].START_AT; // it was started
        }
        if (NO != NULL) {
            DCN_REFUSE(A, 400, "%s", NO);
        } else if (B.STATE == BATCH_RUNS && (B.C.SLAVES != SLAVES || B.C.EVERY_S != EVERY)) {
            DCN_REFUSE(A, 409, "PAUSE THE BATCH FIRST. WHILE IT RUNS ONLY END_AT CAN BE CHANGED");
        } else {
            B.C.SLAVES = SLAVES;
            B.C.EVERY_S = EVERY;
            USE(N, &B, "changed", A);
        }
    }
    xSemaphoreGive(LOCK);
}

/* NULL: the order fits the state, and B is the new state. */
static const char *ORDER(BATCH_t *B, int ACTION) {
    bool OPEN = B->STATE == BATCH_RUNS || B->STATE == BATCH_PAUSED;
    switch (ACTION) {
    case DO_START:
        if (B->STATE != BATCH_READY) {
            return !OPEN ? "THIS BATCH IS FINISHED, CREATE A NEW ONE" : "THIS BATCH WAS STARTED ALREADY";
        }
        B->STATE = BATCH_RUNS;
        B->STARTED = NOW_S();
        strlcpy(B->C.EVENT, "START", sizeof(B->C.EVENT));
        return NULL;
    case DO_PAUSE:
        if (B->STATE != BATCH_RUNS) {
            return "THIS BATCH DOES NOT RUN";
        }
        B->STATE = BATCH_PAUSED;
        B->PAUSES++;
        strlcpy(B->C.EVENT, "PAUSE", sizeof(B->C.EVENT));
        return NULL;
    case DO_CONTINUE:
        if (B->STATE != BATCH_PAUSED) {
            return "THIS BATCH IS NOT PAUSED";
        }
        B->STATE = BATCH_RUNS;
        strlcpy(B->C.EVENT, "CONTINUE", sizeof(B->C.EVENT));
        return NULL;
    case DO_COMPLETE:
    case DO_CANCEL:
        if (!OPEN) {
            return "THIS BATCH DOES NOT RUN";
        }
        B->STATE = ACTION == DO_COMPLETE ? BATCH_COMPLETED : BATCH_CANCELLED;
        strlcpy(B->C.EVENT, ACTION == DO_COMPLETE ? "COMPLETE" : "CANCEL", sizeof(B->C.EVENT));
        B->ENDED = NOW_S();
        return NULL;
    default:
        if (OPEN) {
            return "COMPLETE OR CANCEL THE BATCH FIRST";
        }
        memset(B, 0, sizeof(*B));
        return NULL;
    }
}

/* ==================== start and end by the clock ==================== */
/* What is due for B now: DO_START, DO_COMPLETE, DO_CANCEL, or -1. */
static int DUE(const BATCH_t *B, int64_t NOW) {
    bool OVER = B->END_AT != 0 && B->END_AT <= NOW;
    if (B->STATE == BATCH_READY && B->START_AT != 0) {
        return OVER ? DO_CANCEL : B->START_AT <= NOW ? DO_START : -1;
    }
    return OVER && (B->STATE == BATCH_RUNS || B->STATE == BATCH_PAUSED) ? DO_COMPLETE : -1;
}

/* LOCK is taken. false: not saved. */
static bool DUE_DO(int NUMBER, int ACTION) {
    static const char *const TEXTS[] = {
        [DO_START] = "started by its time", [DO_COMPLETE] = "completed by its time",
        [DO_CANCEL] = "cancelled, its time was over before it could start"};
    DCN_ANSWER_t A = {0};
    BATCH_t B = LIST[NUMBER - 1];
    bool NEVER_RAN = B.STATE == BATCH_READY && ACTION == DO_CANCEL;
    if (NEVER_RAN) { // no file and no row
        B.STATE = BATCH_CANCELLED;
        B.ENDED = NOW_S();
    } else {
        ORDER(&B, ACTION);
        snprintf(B.C.EVENT, sizeof(B.C.EVENT), "%s BY TIME", ACTION == DO_START ? "START" : "COMPLETE");
    }
    USE(NUMBER, &B, TEXTS[ACTION], &A);
    cJSON_Delete(A.DATA);
    bool OK = A.STATUS < 400;
    ACTIVITY_LOGF(OK ? "BATCH" : "ERROR", "SYSTEM", "Batch %s", OK ? A.FIELDS : B.C.NAME);
    ESP_LOGI(TAG, "%s: %s", B.C.NAME, OK ? TEXTS[ACTION] : "not saved, tried again after a minute");
    return OK;
}

void BATCH_TIMES_WORK(void) {
    static int64_t WAIT_UNTIL_US;
    int64_t NOW = NOW_S();
    if (LIST == NULL || NOW == 0 || esp_timer_get_time() < WAIT_UNTIL_US || !TAKE()) {
        return;
    }
    for (int i = 0; i < BATCHES_MAX; i++) {
        int ACTION = LIST[i].C.EVENT[0] == '\0' ? DUE(&LIST[i], NOW) : -1; // the row of the last event goes first
        if (ACTION >= 0 && !DUE_DO(i + 1, ACTION)) {
            WAIT_UNTIL_US = esp_timer_get_time() + 60 * 1000000LL; // a full NVS must not be tried every second
        }
    }
    xSemaphoreGive(LOCK);
}

/* CHANGE 2026-12-31: added. REASON: a PID profile ends its batch, like in the first program.
 * BATCH_TIMES_WORK does the rest. Without a clock the batch stays open, as with END_AT. */
bool BATCH_END(int NUMBER, int DEVICE) {
    if (LIST == NULL || NUMBER < 1 || NUMBER > BATCHES_MAX) {
        return true;
    }
    if (!TAKE()) {
        return false;
    }
    BATCH_t *B = &LIST[NUMBER - 1];
    if ((B->STATE == BATCH_RUNS || B->STATE == BATCH_PAUSED) && (B->C.SLAVES >> (DEVICE - 1) & 1)) {
        B->END_AT = NOW_S();
    }
    xSemaphoreGive(LOCK);
    return true;
}

static void ACTION_BATCH(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"BATCH", "ACTION", "USER_PASSWORD"};
    static const char *const ACTIONS[] = {"START", "PAUSE", "CONTINUE", "COMPLETE", "CANCEL", "DELETE"};
    JSON_WHY_t WHY;
    int N = 0, ACTION = -1;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_INT(C->BODY, "BATCH", 1, BATCHES_MAX, true, &N, &WHY) ||
        !JSON_FIELD_CHOICE(C->BODY, "ACTION", ACTIONS, COUNT_OF(ACTIONS), &ACTION, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (ACTION < 0) {
        DCN_REFUSE(A, 400, "ACTION IS MISSING");
        return;
    }
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    BATCH_t B = LIST[N - 1];
    const char *NO = B.STATE == BATCH_NONE ? "THIS BATCH DOES NOT EXIST" : ORDER(&B, ACTION);
    if (NO != NULL) {
        DCN_REFUSE(A, LIST[N - 1].STATE == BATCH_NONE ? 404 : 409, "%s", NO);
    } else {
        USE(N, &B, ACTIONS[ACTION], A);
    }
    xSemaphoreGive(LOCK);
}

static void BATCHES_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    if (LIST == NULL) {
        DCN_REFUSE(A, 503, "THE BATCHES DO NOT RUN");
    } else if (!PASSWORD_OK(C, A)) {
        return;
    } else if (strcmp(C->METHOD, "PUT") == 0) {
        CHANGE_BATCH(C, A);
    } else if (strcmp(C->PATH, PATH_HEAD "action") == 0) {
        ACTION_BATCH(C, A);
    } else {
        NEW_BATCH(C, A);
    }
}

void BATCH_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/batches",
         .PLACE = "BATCH",
         .GET = LIST_GET,
         .APPLY = BATCHES_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_BATCHES,
         .RIGHT = RIGHT_CONTROL,
         .ALSO = {MODULE_DEVICES}}, // Home shows the batch of each slave
        {.URI = "/batches/action",
         .PLACE = "BATCH",
         .APPLY = BATCHES_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_BATCHES,
         .RIGHT = RIGHT_CONTROL},
        {.URI = "/batches/*",
         .PLACE = "BATCH",
         .APPLY = BATCHES_APPLY,
         .METHODS = DCN_PUT,
         .MODULE = MODULE_BATCHES,
         .RIGHT = RIGHT_CONTROL},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
