/*
 * DATA_LOG.c
 *
 * One task looks at all groups every second. Times are full steps of the clock: every 60 s means at each full
 * minute.
 * CHANGE 2026-12-29: only a running batch (BATCH.c) writes on the SD card, each slave in a file of its own. The groups
 * only send. REASON: Czarai: "SAVE IN SD CARD BASED ON BATCH CONFIG NOT CONTINOUSLY".
 */
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>

#include <esp_log.h>
#include <esp_rom_crc.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "APP_DEVICE.h"
#include "BATCH.h"
#include "BOARD_CONFIG.h"
#include "CLOUD_HTTP.h"
#include "CLOUD_ROUTER.h"
#include "CLOUD_SERVER.h"
#include "DATA_LOG.h"
#include "DCN_CONFIGURATION.h"
#include "ENERGY_METER.h"
#include "HEAP_DEBUG.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"
#include "SETTINGS_TABLE.h"

#define TAG "DATA_LOG"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define GROUP_NAME_LEN 31
#define LINES_MAX 64
#define ROW_MAX 4096
#define PATH_SIZE 128
#define FILE_MAX (2 * 1024 * 1024) // then the next part begins, so FAT never looks through a long file
#define PARTS_MAX 99               // files of one device in one batch

typedef struct {
    uint8_t DEVICE;
    char POINT[POINT_NAME_LEN + 1]; // empty: all values of the device
} LINE_t;

typedef struct {
    char NAME[GROUP_NAME_LEN + 1];
    bool ON_CHANGE, MQTT, HTTP, CLOUD;
    uint32_t EVERY_S; // 0: DEVICE_STORAGE_RATE
    uint8_t COUNT;    // 0: all devices
    LINE_t LINES[LINES_MAX];
} GROUP_t;

/* CHANGE 2026-12-29: the groups are here, no longer settings of a web page.
 * REASON: Czarai: "REMOVE CONFIGUATION IN CODE". For another group add a line. Example, two values of device 1 each
 * minute, only over MQTT:
 * {.NAME = "POWER", .MQTT = true, .EVERY_S = 60, .COUNT = 2, .LINES = {{1, "TOTAL_KW"}, {1, "KWH"}}}, */
static const GROUP_t GROUPS[] = {
    {.NAME = "ALL", .MQTT = true, .HTTP = true, .CLOUD = true}, // all values of all devices
};
#define GROUP_COUNT COUNT_OF(GROUPS)

/* What was sent or written last for one device in one group or batch. */
typedef struct {
    uint32_t VALUES_CRC;
    uint32_t HEADER_CRC; // 0: the file is not known yet
    uint32_t ROWS;
    uint8_t PART;
    uint8_t STATE; // DEVICE_STATE_t of the last row
} LAST_t;

typedef struct {
    LAST_t LAST[GROUP_COUNT + BATCHES_MAX][DEVICES_MAX];
    uint32_t SLOT[GROUP_COUNT + BATCHES_MAX];
    uint32_t RUN[BATCHES_MAX]; // BATCH_COPY_t.RUN of the last row
    GROUP_t BATCH;             // the batch in work as a group
    const char *EVENT;         // of the batch in work, for the row. NULL: a group that only sends
    uint32_t UPTIME_S;         // at the same moment as NOW, for a row without a clock
    DEVICE_COPY_t D; // copy of the device in work
    char ROW[ROW_MAX];
    char HEADER[ROW_MAX];
    char PATH[PATH_SIZE];
} WORK_t;

static WORK_t *W;
static bool CARD_TROUBLE; // told once

/* ==================== text of one row ==================== */
typedef struct {
    char *TO;
    size_t N;
    bool FULL;
} TEXT_t;

static void PUT(TEXT_t *T, const char *S) {
    size_t L = strlen(S);
    if (T->N + L + 1 > ROW_MAX) {
        T->FULL = true;
        return;
    }
    memcpy(T->TO + T->N, S, L + 1);
    T->N += L;
}

/* A text column in quotes. A quote inside is written twice. */
static void PUT_QUOTED(TEXT_t *T, const char *S) {
    char ONE[3] = "";
    PUT(T, "\"");
    for (; *S != '\0'; S++) {
        ONE[0] = *S;
        ONE[1] = *S == '"' ? '"' : '\0';
        PUT(T, ONE);
    }
    PUT(T, "\"");
}

static bool CHOSEN(const GROUP_t *G, int DEVICE, const POINT_t *P) {
    bool YES = G->COUNT == 0;
    for (int i = 0; !YES && i < G->COUNT; i++) {
        const LINE_t *L = &G->LINES[i];
        YES = L->DEVICE == DEVICE && (P == NULL || L->POINT[0] == '\0' || strcasecmp(L->POINT, P->NAME) == 0);
    }
    return YES && (P == NULL || P->USED);
}

static void HEADER_MAKE(const GROUP_t *G, const DEVICE_COPY_t *D) {
    TEXT_t T = {.TO = W->HEADER};
    char ONE[LABEL_LEN + UNIT_LEN + 8];
    PUT(&T, "DATE_TIME,STATE,EVENT,ALARM");
    for (int i = 0; i < D->COUNT; i++) {
        const POINT_t *P = &D->POINTS[i];
        if (CHOSEN(G, D->NUMBER, P)) {
            const char *NAME = P->LABEL[0] != '\0' ? P->LABEL : P->NAME;
            snprintf(ONE, sizeof(ONE), P->UNIT[0] != '\0' ? "%s [%s]" : "%s", NAME, P->UNIT);
            PUT(&T, ",");
            PUT_QUOTED(&T, ONE);
        }
    }
    PUT(&T, "\n");
}

/* The columns after the time. A value that is not good is an empty column. */
static bool VALUES_MAKE(const GROUP_t *G, const DEVICE_COPY_t *D, TEXT_t *T) {
    char ONE[40];
    int N = 0;
    PUT(T, D->STATE_NAME);
    if (W->EVENT != NULL) {
        PUT(T, ",");
        PUT(T, W->EVENT);
        PUT(T, ",");
        PUT_QUOTED(T, D->ALARM_TEXT);
    }
    for (int i = 0; i < D->COUNT; i++) {
        const POINT_t *P = &D->POINTS[i];
        if (!CHOSEN(G, D->NUMBER, P)) {
            continue;
        }
        double V = D->VALUES[i].VALUE;
        bool OK = D->VALUES[i].STATE == VALUE_GOOD;
        snprintf(ONE, sizeof(ONE), V > -1e15 && V < 1e15 ? ",%.*f" : ",%.*e", P->DECIMALS, V);
        PUT(T, OK ? ONE : ",");
        N++;
    }
    PUT(T, "\n");
    return N > 0 && !T->FULL;
}

/* ==================== SD card ==================== */
/* The folder of a slave in PATH. MAKE: creates it and the one above it.
 * One folder for each slave has the fewest operations: a row is one open, one write, one close, and FAT looks through
 * the few batches of this slave only, not through the files of all slaves of its type. */
static bool FOLDER_SET(const DEVICE_COPY_t *D, bool MAKE) {
    char NAME[DEVICE_FOLDER_LEN + 1];
    DEVICE_FOLDER(D->NUMBER, D->NAME, NAME);
    int N = snprintf(W->PATH, PATH_SIZE, MOUNT_POINT "/%s", DEVICE_LOGGER.DCN_FOLDER_NAME);
    if (MAKE && mkdir(W->PATH, 0775) != 0 && errno != EEXIST) {
        return false;
    }
    snprintf(W->PATH + N, PATH_SIZE - N, "/%s", NAME);
    return !MAKE || mkdir(W->PATH, 0775) == 0 || errno == EEXIST;
}

/* 0: a new file. 1: the same columns and room for more. -1: other columns or full. */
static int FILE_FITS(uint32_t ROWS_MAX, size_t ROW, uint32_t *ROWS) {
    struct stat S;
    if (stat(W->PATH, &S) != 0) {
        return 0;
    }
    size_t H = strlen(W->HEADER);
    char *OLD = MEMORY_GET(H + 1);
    FILE *F = OLD != NULL ? fopen(W->PATH, "r") : NULL;
    bool SAME = F != NULL && fread(OLD, 1, H, F) == H && memcmp(OLD, W->HEADER, H) == 0;
    if (F != NULL) {
        fclose(F);
    }
    free(OLD);
    *ROWS = SAME ? (S.st_size - H) / ROW : 0; // near enough, the rows have about the same length
    return SAME && S.st_size + ROW <= FILE_MAX && *ROWS < ROWS_MAX ? 1 : -1;
}

/* <batch>.CSV. When it is full, or the slave has got other columns: <batch>.2.CSV and so on. */
static void FILE_SET(const char *FOLDER_END, const char *BATCH, int PART) {
    size_t N = FOLDER_END - W->PATH;
    if (PART > 1) {
        snprintf(W->PATH + N, PATH_SIZE - N, "/%s.%d.CSV", BATCH, PART);
    } else {
        snprintf(W->PATH + N, PATH_SIZE - N, "/%s.CSV", BATCH);
    }
}

/* Header and row in one write. An empty file gets the header, also when it was deleted meanwhile. */
static bool FILE_ADD(size_t ROW, bool *NEW, bool *FULL) {
    FILE *F = fopen(W->PATH, "a");
    if (F == NULL) {
        return false;
    }
    fseek(F, 0, SEEK_END);
    long SIZE = ftell(F);
    *NEW = SIZE == 0;
    *FULL = SIZE + (long)ROW > FILE_MAX;
    bool OK = *FULL || ((!*NEW || fputs(W->HEADER, F) >= 0) && fputs(W->ROW, F) >= 0);
    return fclose(F) == 0 && OK;
}

/* The caller holds the lock of the card. */
static bool ROW_WRITE(const GROUP_t *G, const DEVICE_COPY_t *D, LAST_t *L, uint32_t ROWS_MAX) {
    size_t ROW = strlen(W->ROW);
    uint32_t CRC = esp_rom_crc32_le(0, (const uint8_t *)W->HEADER, strlen(W->HEADER));
    bool KNOWN = L->HEADER_CRC == CRC && L->ROWS < ROWS_MAX;
    bool NEW = false, FULL = true;
    if (KNOWN) {
        FOLDER_SET(D, false);
        FILE_SET(W->PATH + strlen(W->PATH), G->NAME, L->PART);
        KNOWN = FILE_ADD(ROW, &NEW, &FULL) && !FULL; // false: another card, no folder or no room: looked for below
    }
    if (!KNOWN) {
        int PART = 1, FIT = -1;
        L->HEADER_CRC = 0;
        if (!FOLDER_SET(D, true)) {
            return false;
        }
        size_t N = strlen(W->PATH);
        for (; PART <= PARTS_MAX; PART++) {
            FILE_SET(W->PATH + N, G->NAME, PART);
            FIT = FILE_FITS(ROWS_MAX, ROW, &L->ROWS);
            if (FIT >= 0) {
                break;
            }
        }
        if (FIT < 0 || !FILE_ADD(ROW, &NEW, &FULL) || FULL) {
            return false;
        }
        L->HEADER_CRC = CRC;
        L->PART = PART;
    }
    L->ROWS = NEW ? 1 : L->ROWS + 1;
    return true;
}

static bool CARD_SAVE(const GROUP_t *G, const DEVICE_COPY_t *D, LAST_t *L, uint32_t ROWS_MAX) {
    bool OK = false;
    if (SD_CARD_Lock_Wait(2000)) {
        OK = SD_CARD_INITALIZE_SUCCESS_FLAG && SD_CARD_ROOM() && ROW_WRITE(G, D, L, ROWS_MAX);
        SD_CARD_Unlock();
    }
    if (OK == CARD_TROUBLE) {
        CARD_TROUBLE = !OK;
        ESP_LOGW(TAG, "%s", OK ? "rows are saved on the SD card again" : "rows are not saved, SD card missing or full");
    }
    return OK;
}

/* ==================== server ==================== */
static char *MESSAGE_MAKE(const GROUP_t *G, const DEVICE_COPY_t *D) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "group", G->NAME); // first, CLOUD_ROUTER.c knows a stored message by it
    CLOUD_HEADER_ADD(O);
    cJSON_AddNumberToObject(O, "device", D->NUMBER);
    cJSON_AddStringToObject(O, "name", D->NAME);
    cJSON_AddStringToObject(O, "state", D->STATE_NAME);
    cJSON *V = cJSON_AddObjectToObject(O, "values");
    for (int i = 0; i < D->COUNT; i++) {
        const POINT_t *P = &D->POINTS[i];
        if (!CHOSEN(G, D->NUMBER, P)) {
            continue;
        }
        if (D->VALUES[i].STATE == VALUE_GOOD) {
            cJSON_AddNumberToObject(V, P->NAME, POINT_ROUND(P, D->VALUES[i].VALUE));
        } else {
            cJSON_AddNullToObject(V, P->NAME);
        }
    }
    char *T = cJSON_PrintUnformatted(O);
    cJSON_Delete(O);
    return T;
}

static void SERVER_SEND(const GROUP_t *G, const DEVICE_COPY_t *D) {
    char *T = MESSAGE_MAKE(G, D);
    if (T == NULL) {
        ESP_LOGE(TAG, "no memory for a message");
        return;
    }
    if (G->MQTT) {
        CLOUD_DATA(T);
    }
    if (G->HTTP) {
        CLOUD_HTTP_DATA(T);
    }
    if (G->CLOUD) {
        CLOUD_SERVER_DATA(T);
    }
    free(T);
}

/* ==================== task ==================== */
/* DUE: the time of the group has come. Else only a change counts. NOW is the same for all devices of a group.
 * false: a row could not be written on the SD card. */
static bool DEVICE_WORK(const GROUP_t *G, int I, int NUMBER, bool DUE, time_t NOW, uint32_t ROWS_MAX) {
    const DEVICE_COPY_t *D = &W->D;
    LAST_t *L = &W->LAST[I][NUMBER - 1];
    TEXT_t T = {.TO = W->ROW};
    char WHEN[32];
    if (!CHOSEN(G, NUMBER, NULL) || !DEVICES_COPY(NUMBER, &W->D)) {
        return true;
    }
    bool EVENT = W->EVENT != NULL && W->EVENT[0] != '\0'; // start, pause and end of a batch always give a row
    if (D->STATE == DEVICE_OFF ||
        (!EVENT && (D->STATE == DEVICE_WAITING || (D->STATE == DEVICE_LOST && L->STATE == DEVICE_LOST)))) {
        return true; // a lost device gives one row, then nothing until it answers
    }
    if (CLOCK_VALID(NOW)) {
        struct tm M;
        localtime_r(&NOW, &M);
        strftime(WHEN, sizeof(WHEN), "%Y-%m-%d %H:%M:%S,", &M);
    } else {
        snprintf(WHEN, sizeof(WHEN), "+%" PRIu32 " s,", W->UPTIME_S);
    }
    PUT(&T, WHEN);
    size_t START = T.N;
    if (!VALUES_MAKE(G, D, &T)) {
        return true;
    }
    uint32_t CRC = esp_rom_crc32_le(0, (const uint8_t *)W->ROW + START, T.N - START);
    if (!DUE && CRC == L->VALUES_CRC) {
        return true;
    }
    L->VALUES_CRC = CRC;
    L->STATE = D->STATE;
    bool OK = true;
    if (W->EVENT != NULL) {
        HEADER_MAKE(G, D);
        OK = CARD_SAVE(G, D, L, ROWS_MAX);
    }
    if (G->MQTT || G->HTTP || G->CLOUD) {
        SERVER_SEND(G, D);
    }
    return OK;
}

static uint32_t SLOT_OF(time_t NOW, uint32_t EVERY) {
    return (CLOCK_VALID(NOW) ? (uint64_t)NOW : W->UPTIME_S) / EVERY + 1;
}

/* A running batch is one more group: its slaves, its time, its files, only on the SD card. */
static void BATCH_WORK(int NUMBER, uint32_t ROWS_MAX) {
    int I = GROUP_COUNT + NUMBER - 1;
    GROUP_t *G = &W->BATCH;
    BATCH_COPY_t B;
    if (!BATCH_RUNNING(NUMBER, &B)) {
        return;
    }
    time_t NOW = time(NULL);
    W->UPTIME_S = esp_timer_get_time() / 1000000;
    uint32_t SLOT = SLOT_OF(NOW, B.EVERY_S);
    if (W->RUN[NUMBER - 1] == B.RUN && W->SLOT[I] == SLOT) {
        return; // the row of a start, pause or end comes at once
    }
    if (W->RUN[NUMBER - 1] != B.RUN) {
        memset(W->LAST[I], 0, sizeof(W->LAST[I]));
        SLOT = B.ENDS ? 0 : SLOT;
        W->RUN[NUMBER - 1] = B.RUN;
    }
    W->SLOT[I] = SLOT;
    memset(G, 0, sizeof(*G));
    SD_CARD_SAFE_NAME(B.NAME, G->NAME, sizeof(G->NAME));
    W->EVENT = B.EVENT;
    for (int i = 0; i < DEVICES_MAX; i++) {
        if (B.SLAVES & (1UL << i)) {
            G->LINES[G->COUNT++].DEVICE = i + 1;
        }
    }
    bool OK = true;
    for (int i = 0; i < G->COUNT; i++) {
        OK = DEVICE_WORK(G, I, G->LINES[i].DEVICE, true, NOW, ROWS_MAX) && OK;
    }
    W->EVENT = NULL;
    BATCH_SAVED(NUMBER, B.RUN, OK);
}

static void TASK(void *ARG) {
    (void)ARG;
    for (;;) {
        LOGGING_SET_t S;
        SETTINGS_GET(SET_LOGGING, &S);
        for (size_t i = 0; i < GROUP_COUNT; i++) {
            uint32_t EVERY = GROUPS[i].EVERY_S > 0 ? GROUPS[i].EVERY_S : S.DEVICE_STORAGE_RATE;
            time_t NOW = time(NULL);
            W->UPTIME_S = esp_timer_get_time() / 1000000;
            uint32_t SLOT = SLOT_OF(NOW, EVERY);
            bool DUE = SLOT != W->SLOT[i];
            W->SLOT[i] = SLOT;
            for (int k = 1; (DUE || GROUPS[i].ON_CHANGE) && k <= DEVICES_MAX; k++) {
                DEVICE_WORK(&GROUPS[i], i, k, DUE, NOW, S.DEVICE_STORAGE_COUNT);
            }
        }
        BATCH_TIMES_WORK();
        for (int i = 1; i <= BATCHES_MAX; i++) {
            BATCH_WORK(i, S.DEVICE_STORAGE_COUNT);
        }
        ENERGY_SAVE_WORK();
        struct timeval V;
        gettimeofday(&V, NULL);
        vTaskDelay(pdMS_TO_TICKS(1010 - V.tv_usec / 1000)); // until just after the next full second
    }
}

esp_err_t DATA_LOG_START(void) {
    W = MEMORY_GET(sizeof(*W));
    if (W == NULL) {
        return ESP_ERR_NO_MEM;
    }
    bool OK = xTaskCreate(TASK, "DATA_LOG", 5120, NULL, tskIDLE_PRIORITY + 1, NULL) == pdPASS;
    return OK ? ESP_OK : ESP_ERR_NO_MEM;
}
