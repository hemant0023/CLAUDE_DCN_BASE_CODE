/*
 * LOGIC.c
 *
 * Runs the logic programs. LOGIC_TASK calculates them, each one in its own cycle: read the inputs, all rungs, set the
 * outputs. It never waits for a slave: values of other devices are those that DEVICE_SCAN.c has read last, and what a
 * program sends goes through a queue to LOGIC_LINK. That task also saves the tags with KEEP.
 *
 * Both tasks are only started when there is a program. LOCK protects the programs for the readers of their values.
 * Order of the locks: KEEP_LOCK, LOCK, then the one of APP_DEVICE.c.
 */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_rom_crc.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "ACTIVITY_LOG.h"
#include "APP_DEVICE.h"
#include "BOARD_CONFIG.h"
#include "HEAP_DEBUG.h"
#include "LOGIC.h"

#define TAG "LOGIC"
#define SPACE "LOGIC_KEEP"
#define LOAD_AGAIN_US (10 * 1000000LL)
#define KEEP_EVERY_US (60 * 1000000LL)  // the flash can be written 100000 times
#define SEND_AGAIN_US (5 * 1000000LL)   // after a slave has not taken a value
#define QUEUE_LENGTH 8

typedef struct {
    int DEVICE; // 0: free
    char TEMPLATE[TEMPLATE_ID_LEN + 1];
    char NAME[LABEL_LEN + 1]; // of the device
    uint32_t GENERATION;      // of the device
    uint32_t CRC;             // of the program text
    uint32_t LOAD;            // a new number for each load
    LOGIC_PROGRAM_t *P;       // NULL: not loaded, WHY has the reason
    bool RUN;                 // false: stopped, the outputs have their SAFE value
    char WHY[sizeof(JSON_WHY_t)];
    char TROUBLE[96]; // a value that a slave did not take. Empty: none
    int64_t NEXT_US, LAST_US, AGAIN_US;
    uint32_t CYCLES, LATE, LONGEST_US;
    int OUT_BAD; // outputs that were not set in the last cycle
    uint32_t KEEP_CRC;
    int64_t KEEP_AT_US;
    bool KEEP_SOON; // changed by a person
} SLOT_t;

typedef struct {
    uint8_t SLOT, TAG_PLACE;
    uint32_t LOAD;
    int DEVICE;
    char POINT[POINT_NAME_LEN + 1];
    double VALUE;
} SEND_t;

/* CHANGE 2026-12-31: memory only with the first logic program.
 * REASON: a device without one must not give memory to it. */
static SLOT_t *SLOTS; // LOGIC_PROGRAMS_MAX
static SemaphoreHandle_t LOCK, KEEP_LOCK;
static QueueHandle_t QUEUE;
static TaskHandle_t TASK_ID;
static volatile bool CHANGED;
static uint32_t LOADS;

static bool TAKE(void) {
    return LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(1000)) == pdTRUE;
}

/* ==================== tags that stay after a power cut ==================== */
static bool KEPT(const LOGIC_TAG_t *G) {
    return G->KEEP && (G->KIND == TAG_BIT || G->KIND == TAG_NUMBER || G->KIND == TAG_COUNTER);
}

static void KEY_OF(int DEVICE, char OUT[8]) {
    snprintf(OUT, 8, "D%02u", (unsigned)DEVICE % 1000);
}

static void KEEP_LOAD(SLOT_t *S) {
    char KEY[8];
    KEY_OF(S->DEVICE, KEY);
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    cJSON *O = T != NULL ? cJSON_Parse(T) : NULL;
    S->KEEP_CRC = T != NULL ? esp_rom_crc32_le(0, (const uint8_t *)T, strlen(T)) : 0;
    for (int i = 0; O != NULL && i < S->P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &S->P->TAGS[i];
        const cJSON *V = KEPT(G) ? cJSON_GetObjectItemCaseSensitive(O, G->NAME) : NULL;
        if (cJSON_IsNumber(V)) {
            S->P->STATES[i].VALUE = fmin(fmax(V->valuedouble, G->MIN), G->MAX);
        }
    }
    cJSON_Delete(O);
    free(T);
}

/* NOW: also if the last time is not long ago. Called by both tasks. */
static void KEEP_SAVE(SLOT_t *S, bool AT_ONCE) {
    char KEY[8] = "";
    char *T = NULL;
    cJSON *O = NULL;
    int64_t NOW = esp_timer_get_time();
    xSemaphoreTake(KEEP_LOCK, portMAX_DELAY);
    if (TAKE()) {
        if (S->P != NULL && (AT_ONCE || S->KEEP_SOON || NOW - S->KEEP_AT_US >= KEEP_EVERY_US)) {
            KEY_OF(S->DEVICE, KEY);
            for (int i = 0; i < S->P->TAG_COUNT; i++) {
                if (KEPT(&S->P->TAGS[i])) {
                    O = O == NULL ? cJSON_CreateObject() : O;
                    cJSON_AddNumberToObject(O, S->P->TAGS[i].NAME, S->P->STATES[i].VALUE);
                }
            }
            S->KEEP_SOON = false;
            S->KEEP_AT_US = NOW;
        }
        xSemaphoreGive(LOCK);
    }
    T = O != NULL ? cJSON_PrintUnformatted(O) : NULL;
    uint32_t CRC = T != NULL ? esp_rom_crc32_le(0, (const uint8_t *)T, strlen(T)) : 0;
    if (T != NULL && CRC != S->KEEP_CRC && DEVICE_TEXT_SAVE(SPACE, KEY, T) == ESP_OK) {
        S->KEEP_CRC = CRC;
    }
    xSemaphoreGive(KEEP_LOCK);
    cJSON_Delete(O);
    free(T);
}

/* ==================== values to the slaves ==================== */
static void SEND_ONE(const SEND_t *X) {
    JSON_WHY_t WHY;
    bool OK = DEVICE_VALUE_WRITE(X->DEVICE, X->POINT, X->VALUE, &WHY);
    SLOT_t *S = &SLOTS[X->SLOT];
    if (!TAKE()) {
        return;
    }
    if (S->P != NULL && S->LOAD == X->LOAD) {
        LOGIC_STATE_t *V = &S->P->STATES[X->TAG_PLACE];
        const LOGIC_TAG_t *G = &S->P->TAGS[X->TAG_PLACE];
        int64_t WAIT = G->EVERY_S * 1000000LL;
        V->ON_WAY = false;
        V->KNOWN = OK;
        V->LAST = X->VALUE;
        V->NEXT_US = esp_timer_get_time() + (!OK && WAIT < SEND_AGAIN_US ? SEND_AGAIN_US : WAIT);
        if (OK) {
            S->TROUBLE[0] = '\0';
        } else {
            snprintf(S->TROUBLE, sizeof(S->TROUBLE), "%s: %.70s", G->NAME, WHY.TEXT);
        }
    }
    xSemaphoreGive(LOCK);
}

static void LINK_TASK(void *ARG) {
    SEND_t X;
    (void)ARG;
    for (int64_t LAST = 0;;) {
        if (xQueueReceive(QUEUE, &X, pdMS_TO_TICKS(1000)) == pdTRUE) {
            SEND_ONE(&X);
        }
        if (esp_timer_get_time() - LAST >= 2000000) {
            LAST = esp_timer_get_time();
            for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
                KEEP_SAVE(&SLOTS[i], false);
            }
        }
    }
}

static bool LINK_NEEDED(const LOGIC_PROGRAM_t *P) {
    bool YES = false;
    for (int i = 0; i < P->TAG_COUNT; i++) {
        YES = YES || KEPT(&P->TAGS[i]) || (P->TAGS[i].KIND == TAG_SLAVE && P->TAGS[i].WRITE);
    }
    return YES;
}

static bool LINK_START(void) {
    if (QUEUE != NULL) {
        return true;
    }
    QUEUE = xQueueCreate(QUEUE_LENGTH, sizeof(SEND_t));
    if (QUEUE != NULL && xTaskCreate(LINK_TASK, "LOGIC_LINK", 5632, NULL, tskIDLE_PRIORITY + 2, NULL) != pdPASS) {
        vQueueDelete(QUEUE);
        QUEUE = NULL;
    }
    return QUEUE != NULL;
}

/* LOCK is taken. */
static void SLAVES_READ(LOGIC_PROGRAM_t *P) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        if (G->KIND == TAG_SLAVE) {
            P->STATES[i].GOOD = DEVICE_VALUE_GET(G->DEVICE, G->POINT, &P->STATES[i].VALUE);
        }
    }
}

/* LOCK is taken. A value is sent when the program wants another one than before, or when the slave was away. */
static void SLAVES_SEND(int SLOT) {
    LOGIC_PROGRAM_t *P = SLOTS[SLOT].P;
    int64_t NOW = esp_timer_get_time();
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        LOGIC_STATE_t *S = &P->STATES[i];
        if (G->KIND != TAG_SLAVE || !G->WRITE || !S->HAS_WANT || S->ON_WAY) {
            continue;
        }
        if (!S->GOOD) {
            S->KNOWN = false;
            continue;
        }
        if (!S->KNOWN && fabs(S->VALUE - S->WANT) <= 1e-6 * fmax(1, fabs(S->WANT))) {
            S->KNOWN = true; // it has this value already
            S->LAST = S->WANT;
        }
        if (NOW < S->NEXT_US || (S->KNOWN && S->WANT == S->LAST)) {
            continue;
        }
        SEND_t X = {.SLOT = SLOT, .TAG_PLACE = i, .LOAD = SLOTS[SLOT].LOAD, .DEVICE = G->DEVICE, .VALUE = S->WANT};
        strlcpy(X.POINT, G->POINT, sizeof(X.POINT));
        S->ON_WAY = xQueueSend(QUEUE, &X, 0) == pdTRUE; // a full queue: again in the next cycle
    }
}

/* ==================== load ==================== */
static void SAY(SLOT_t *S, const char *TEXT) {
    ACTIVITY_LOGF("LOGIC", "SYSTEM", "%.31s: %s", S->NAME, TEXT);
}

/* As after switching on, except the tags with KEEP. */
static void STATES_START(LOGIC_PROGRAM_t *P) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        LOGIC_STATE_t *S = &P->STATES[i];
        S->VALUE = KEPT(G) || !S->GOOD ? S->VALUE : G->START;
        S->DONE = S->POWER = S->BLOCKED = S->HAS_WANT = false;
        S->KNOWN = G->KIND == TAG_SLAVE ? false : S->KNOWN;
    }
    for (int i = 0; i < P->CONTACT_COUNT; i++) {
        P->CONTACTS[i].KNOWN = false;
    }
    for (int i = 0; i < P->OUT_COUNT; i++) {
        if (P->OUTS[i].BLOCK != NULL) {
            P->OUTS[i].BLOCK->RUN = false;
        }
    }
}

static void UNLOAD(int SLOT, bool KEEP) {
    SLOT_t *S = &SLOTS[SLOT];
    if (S->P != NULL) {
        if (KEEP) {
            KEEP_SAVE(S, true);
        }
        xSemaphoreTake(LOCK, portMAX_DELAY);
        LOGIC_PROGRAM_t *P = S->P;
        S->P = NULL;
        strlcpy(S->WHY, "THE PROGRAM IS CHANGED NOW", sizeof(S->WHY));
        xSemaphoreGive(LOCK);
        LOGIC_IO_GIVE(P, SLOT);
        LOGIC_PROGRAM_FREE(P);
    }
}

static uint32_t CRC_OF(const cJSON *LOGIC) {
    char *T = cJSON_PrintUnformatted(LOGIC);
    uint32_t CRC = T != NULL ? esp_rom_crc32_le(0, (const uint8_t *)T, strlen(T)) : 0;
    free(T);
    return CRC;
}

/* S has the device. Its pins are taken here, so all others have given theirs back before. */
static void LOAD(int SLOT, const cJSON *LOGIC) {
    SLOT_t *S = &SLOTS[SLOT];
    JSON_WHY_t WHY = {"THE TEMPLATE HAS NO LOGIC"};
    LOGIC_PROGRAM_t *P = LOGIC != NULL ? LOGIC_PROGRAM_MAKE(LOGIC, &WHY) : NULL;
    if (P != NULL && LINK_NEEDED(P) && !LINK_START()) {
        strlcpy(WHY.TEXT, "NOT ENOUGH MEMORY", sizeof(WHY.TEXT));
        LOGIC_PROGRAM_FREE(P);
        P = NULL;
    }
    if (P != NULL && !LOGIC_IO_TAKE(P, SLOT, &WHY)) {
        LOGIC_PROGRAM_FREE(P);
        P = NULL;
    }
    int64_t NOW = esp_timer_get_time();
    if (P == NULL) {
        S->AGAIN_US = NOW + LOAD_AGAIN_US;
        if (strcmp(S->WHY, WHY.TEXT) != 0) {
            ESP_LOGE(TAG, "%s: %s", S->NAME, WHY.TEXT);
            ACTIVITY_LOGF("ERROR", "SYSTEM", "%.31s: logic not started, %.120s", S->NAME, WHY.TEXT);
        }
        strlcpy(S->WHY, WHY.TEXT, sizeof(S->WHY));
        return;
    }
    xSemaphoreTake(LOCK, portMAX_DELAY);
    S->P = P;
    KEEP_LOAD(S);
    S->CRC = CRC_OF(LOGIC);
    S->LOAD = ++LOADS;
    S->WHY[0] = S->TROUBLE[0] = '\0';
    S->CYCLES = S->LATE = S->LONGEST_US = 0;
    S->KEEP_AT_US = S->LAST_US = S->NEXT_US = NOW;
    xSemaphoreGive(LOCK);
    DEVICE_READ_SOON(S->DEVICE);
    SAY(S, S->RUN ? "logic started" : "logic loaded, but it is switched off");
}

static void RUN_SET(SLOT_t *S, bool RUN) {
    if (S->P != NULL && RUN != S->RUN) {
        xSemaphoreTake(LOCK, portMAX_DELAY);
        STATES_START(S->P);
        S->LAST_US = esp_timer_get_time();
        xSemaphoreGive(LOCK);
        SAY(S, RUN ? "logic started" : "logic stopped");
    }
    S->RUN = RUN;
}

/* Compares the devices with the programs. A program goes on running if only its device was changed, for example an
 * alarm. */
static void RELOAD(void) {
    DEVICE_LOGIC_t WANT[LOGIC_PROGRAMS_MAX] = {0}, D;
    cJSON *TEXT[LOGIC_PROGRAMS_MAX] = {0};
    for (int N = 1; N <= DEVICES_MAX; N++) {
        if (DEVICE_LOGIC_GET(N, &D) && D.SLOT >= 1 && D.SLOT <= LOGIC_PROGRAMS_MAX) {
            WANT[D.SLOT - 1] = D;
        }
    }
    for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
        SLOT_t *S = &SLOTS[i];
        const DEVICE_LOGIC_t *W = &WANT[i];
        bool SAME = S->DEVICE == W->NUMBER && strcasecmp(S->TEMPLATE, W->TEMPLATE) == 0;
        if (W->NUMBER > 0 && !(SAME && S->P != NULL && S->GENERATION == W->GENERATION)) {
            TEXT[i] = TEMPLATE_LOGIC_GET(W->TEMPLATE);
            if (SAME && S->P != NULL && TEXT[i] != NULL && CRC_OF(TEXT[i]) == S->CRC) {
                cJSON_Delete(TEXT[i]);
                TEXT[i] = NULL;
                S->GENERATION = W->GENERATION;
            }
        }
        if (S->GENERATION != W->GENERATION || !SAME) {
            char KEY[8];
            KEY_OF(S->DEVICE, KEY);
            bool GONE = S->DEVICE > 0 && !DEVICE_LOGIC_THERE(S->DEVICE);
            UNLOAD(i, !GONE);
            if (GONE) {
                DEVICE_TEXT_DELETE(SPACE, KEY);
            }
        }
    }
    for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
        SLOT_t *S = &SLOTS[i];
        const DEVICE_LOGIC_t *W = &WANT[i];
        S->DEVICE = W->NUMBER;
        S->GENERATION = W->GENERATION;
        strlcpy(S->TEMPLATE, W->TEMPLATE, sizeof(S->TEMPLATE));
        strlcpy(S->NAME, W->NAME, sizeof(S->NAME));
        if (S->P != NULL || W->NUMBER == 0) {
            RUN_SET(S, W->RUNS);
        } else {
            S->RUN = W->RUNS;
            LOAD(i, TEXT[i]);
        }
        cJSON_Delete(TEXT[i]);
    }
}

/* ==================== cycle ==================== */
static void CYCLE(int SLOT) {
    SLOT_t *S = &SLOTS[SLOT];
    int64_t NOW = esp_timer_get_time();
    int64_t EVERY = S->P->CYCLE_MS * 1000LL;
    if (NOW < S->NEXT_US) {
        return;
    }
    S->LATE += NOW - S->NEXT_US > EVERY;
    S->NEXT_US = NOW - S->NEXT_US > EVERY ? NOW + EVERY : S->NEXT_US + EVERY;
    if (!TAKE()) {
        return;
    }
    uint32_t MS = (NOW - S->LAST_US) / 1000;
    S->LAST_US += MS * 1000LL; // the rest counts in the next cycle, so timers are exact
    SLAVES_READ(S->P);
    LOGIC_IO_READ(S->P);
    if (S->RUN) {
        LOGIC_SOLVE(S->P, MS);
        SLAVES_SEND(SLOT);
    }
    S->OUT_BAD = LOGIC_IO_WRITE(S->P, SLOT, !S->RUN);
    S->CYCLES++;
    uint32_t US = esp_timer_get_time() - NOW;
    S->LONGEST_US = US > S->LONGEST_US ? US : S->LONGEST_US;
    xSemaphoreGive(LOCK);
}

static void TASK(void *ARG) {
    (void)ARG;
    esp_task_wdt_add(NULL); // outputs must not stay on for ever if this task hangs
    for (;;) {
        int64_t NEXT = esp_timer_get_time() + 1000000;
        esp_task_wdt_reset();
        if (CHANGED) {
            CHANGED = false;
            RELOAD();
        }
        for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
            SLOT_t *S = &SLOTS[i];
            if (S->P != NULL) {
                CYCLE(i);
                NEXT = S->NEXT_US < NEXT ? S->NEXT_US : NEXT;
            } else if (S->DEVICE > 0 && esp_timer_get_time() >= S->AGAIN_US) {
                CHANGED = true;
            }
        }
        int64_t WAIT = (NEXT - esp_timer_get_time() + 999) / 1000;
        TickType_t TICKS = CHANGED ? 0 : pdMS_TO_TICKS(WAIT > 0 ? WAIT : 0);
        ulTaskNotifyTake(pdTRUE, TICKS > 0 ? TICKS : 1); // at least one tick for the tasks below
    }
}

void LOGIC_CHANGED(void) {
    bool ANY = TASK_ID != NULL;
    for (int N = 1; LOCK != NULL && !ANY && N <= DEVICES_MAX; N++) {
        ANY = DEVICE_LOGIC_THERE(N);
    }
    if (LOCK == NULL || !ANY) {
        return; // before the start, LOGIC_START looks at all devices
    }
    SLOTS = SLOTS != NULL ? SLOTS : MEMORY_GET(LOGIC_PROGRAMS_MAX * sizeof(*SLOTS));
    CHANGED = true;
    if (TASK_ID != NULL) {
        xTaskNotifyGive(TASK_ID);
    } else if (SLOTS == NULL || xTaskCreate(TASK, "LOGIC_TASK", 5632, NULL, tskIDLE_PRIORITY + 4, &TASK_ID) != pdPASS) {
        TASK_ID = NULL;
        ACTIVITY_LOG("ERROR", "SYSTEM", "Logic not started: not enough memory");
    }
}

esp_err_t LOGIC_START(void) {
    KEEP_LOCK = xSemaphoreCreateMutex();
    LOCK = KEEP_LOCK != NULL ? xSemaphoreCreateMutex() : NULL;
    if (LOCK == NULL) {
        return ESP_ERR_NO_MEM;
    }
    LOGIC_CHANGED();
    return ESP_OK;
}

/* ==================== for the devices and templates ==================== */
static bool FITS(const cJSON *LOGIC, int SLOT, JSON_WHY_t *WHY) {
    LOGIC_PROGRAM_t *P = LOGIC_PROGRAM_MAKE(LOGIC, WHY);
    bool OK = P != NULL && LOGIC_IO_FREE(P, SLOT - 1, WHY);
    LOGIC_PROGRAM_FREE(P);
    return OK;
}

bool LOGIC_FITS(const char *TEMPLATE_ID, int SLOT, JSON_WHY_t *WHY) {
    cJSON *O = TEMPLATE_LOGIC_GET(TEMPLATE_ID);
    bool OK = FITS(O, SLOT, WHY);
    cJSON_Delete(O);
    return OK;
}

bool LOGIC_TEMPLATE_FITS(const cJSON *LOGIC, const char *TEMPLATE_ID, JSON_WHY_t *WHY) {
    bool OK = true;
    for (int N = 1; OK && N <= DEVICES_MAX; N++) {
        DEVICE_LOGIC_t D;
        OK = !DEVICE_LOGIC_GET(N, &D) || strcasecmp(D.TEMPLATE, TEMPLATE_ID) != 0 || FITS(LOGIC, D.SLOT, WHY);
    }
    return OK;
}

/* Two registers for each tag: a number as F32, the high part first. On and off is in the first one, 2: no value. */
static uint16_t REGISTER_OF(const LOGIC_PROGRAM_t *P, uint16_t ADDRESS) {
    const LOGIC_STATE_t *S = &P->STATES[ADDRESS / 2];
    if (P->TAGS[ADDRESS / 2].ON_OFF) {
        return ADDRESS % 2 != 0 ? 0 : !S->GOOD ? 2 : S->VALUE != 0;
    }
    float F = S->GOOD ? (float)S->VALUE : NAN;
    uint32_t X;
    memcpy(&X, &F, sizeof(X));
    return ADDRESS % 2 == 0 ? X >> 16 : X & 0xFFFF;
}

const char *LOGIC_REGISTERS_READ(int SLOT, uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES) {
    if (SLOT < 1 || SLOT > LOGIC_PROGRAMS_MAX || SLOTS == NULL) {
        return "THERE IS NO SUCH LOGIC PROGRAM";
    }
    SLOT_t *S = &SLOTS[SLOT - 1];
    if (!TAKE()) {
        return "BUSY, TRY AGAIN";
    }
    const char *BAD = S->P == NULL ? (S->WHY[0] != '\0' ? S->WHY : "THE PROGRAM IS NOT LOADED YET")
                      : ADDRESS + COUNT > S->P->TAG_COUNT * 2 ? "ILLEGAL DATA ADDRESS"
                                                              : NULL;
    for (int i = 0; BAD == NULL && i < COUNT; i++) {
        VALUES[i] = REGISTER_OF(S->P, ADDRESS + i);
    }
    xSemaphoreGive(LOCK);
    return BAD;
}

const char *LOGIC_REGISTERS_WRITE(int SLOT, uint16_t ADDRESS, uint16_t COUNT, const uint16_t *VALUES) {
    if (SLOT < 1 || SLOT > LOGIC_PROGRAMS_MAX || SLOTS == NULL || !TAKE()) {
        return "THERE IS NO SUCH LOGIC PROGRAM";
    }
    SLOT_t *S = &SLOTS[SLOT - 1];
    const LOGIC_TAG_t *G = S->P != NULL && ADDRESS / 2 < S->P->TAG_COUNT ? &S->P->TAGS[ADDRESS / 2] : NULL;
    const char *BAD = NULL;
    double V = VALUES[0] != 0;
    if (G == NULL || ADDRESS % 2 != 0 || COUNT != (G->ON_OFF ? 1 : 2) || !G->WRITE || G->KIND == TAG_SLAVE) {
        BAD = "THIS VALUE CANNOT BE CHANGED";
    } else if (!G->ON_OFF) {
        uint32_t X = (uint32_t)VALUES[0] << 16 | VALUES[1];
        float F;
        memcpy(&F, &X, sizeof(F));
        V = F;
        BAD = isfinite(F) ? NULL : "VALUE MUST BE A NUMBER";
    }
    if (BAD == NULL) {
        S->P->STATES[ADDRESS / 2].VALUE = V;
        S->KEEP_SOON = S->KEEP_SOON || KEPT(G);
    }
    xSemaphoreGive(LOCK);
    return BAD;
}

/* ==================== web ==================== */
/* LOCK is taken. For the page: "1:01" is a rung that is on, its second contact is on. */
static void POWER_ADD(cJSON *O, const LOGIC_PROGRAM_t *P) {
    char TEXT[LOGIC_CONTACTS_MAX + 3];
    cJSON *R = cJSON_AddArrayToObject(O, "RUNGS");
    for (int i = 0; i < P->RUNG_COUNT; i++) {
        const LOGIC_RUNG_t *X = &P->RUNGS[i];
        int N = snprintf(TEXT, sizeof(TEXT), "%d:", X->ON && !X->OFF);
        for (int k = 0; k < X->CONTACTS; k++) {
            TEXT[N++] = P->CONTACTS[X->CONTACT + k].ON && !X->OFF ? '1' : '0';
        }
        TEXT[N] = '\0';
        cJSON_AddItemToArray(R, cJSON_CreateString(TEXT));
    }
    cJSON *T = cJSON_AddObjectToObject(O, "TAGS");
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_STATE_t *S = &P->STATES[i];
        cJSON *X = cJSON_AddObjectToObject(T, P->TAGS[i].NAME);
        cJSON_AddItemToObject(X, "VALUE", S->GOOD ? cJSON_CreateNumber(S->VALUE) : cJSON_CreateNull());
        cJSON_AddBoolToObject(X, "ON", S->GOOD && LOGIC_TAG_ON(P, i));
        if (P->TAGS[i].KIND == TAG_OUTPUT && S->BLOCKED) {
            cJSON_AddBoolToObject(X, "BLOCKED", true); // by an interlock
        }
    }
}

static cJSON *SLOT_JSON(int SLOT, bool POWER) {
    const SLOT_t *S = &SLOTS[SLOT];
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "DEVICE", S->DEVICE);
    cJSON_AddNumberToObject(O, "SLOT", SLOT + 1);
    cJSON_AddStringToObject(O, "NAME", S->NAME);
    cJSON_AddStringToObject(O, "TEMPLATE", S->TEMPLATE);
    cJSON_AddStringToObject(O, "STATE", S->P == NULL ? "ERROR" : S->RUN ? "RUN" : "STOP");
    cJSON_AddStringToObject(O, "ERROR", S->P == NULL ? S->WHY : S->OUT_BAD > 0 ? "OUTPUTS CANNOT BE SET, A CHIP DOES NOT ANSWER" : S->TROUBLE);
    cJSON_AddNumberToObject(O, "CYCLE_MS", S->P != NULL ? S->P->CYCLE_MS : 0);
    cJSON_AddNumberToObject(O, "LONGEST_US", S->LONGEST_US);
    cJSON_AddNumberToObject(O, "CYCLES", S->CYCLES);
    cJSON_AddNumberToObject(O, "LATE", S->LATE);
    if (POWER && S->P != NULL) {
        POWER_ADD(O, S->P);
    }
    return O;
}

static esp_err_t STATE_GET(httpd_req_t *req) {
    char QUERY[32] = "", ONE[8] = "";
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    int ONLY = DCN_API_QUERY(QUERY, "DEVICE", ONE, sizeof(ONE)) ? atoi(ONE) : 0;
    if (!TAKE()) {
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (int i = 0; SLOTS != NULL && i < LOGIC_PROGRAMS_MAX; i++) {
        if (SLOTS[i].DEVICE > 0 && (ONLY == 0 || SLOTS[i].DEVICE == ONLY)) {
            cJSON_AddItemToArray(A, SLOT_JSON(i, ONLY != 0));
        }
    }
    xSemaphoreGive(LOCK);
    return DCN_API_DATA(req, D);
}

static esp_err_t HARDWARE_GET(httpd_req_t *req) {
    return DCN_API_DATA(req, LOGIC_IO_JSON());
}

void LOGIC_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/logic", .PLACE = "LOGIC", .GET = STATE_GET, .MODULE = MODULE_TEMPLATES},
        {.URI = "/logic/hardware", .PLACE = "LOGIC", .GET = HARDWARE_GET, .MODULE = MODULE_TEMPLATES},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
