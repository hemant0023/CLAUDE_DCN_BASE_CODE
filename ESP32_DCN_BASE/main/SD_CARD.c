/*
 * SD_CARD.c - see SD_CARD.h
 */
#include "SD_CARD.h"

#include <dirent.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <driver/sdspi_host.h>
#include <esp_log.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ACTIVITY_LOG.h"
#include "BOARD_CONFIG.h"
#include "DCN_CONFIGURATION.h"
#include "GPIO_CONFIGURATION.h"
#include "HEAP_DEBUG.h"
#include "SETTINGS_TABLE.h"

#define SPI_FREQUENCY_KHZ 5000
#define LOOK_EVERY_MS 5000 // is the card still there
#define FREE_EVERY 6       // looks between two measurements of the free space
#define SLOW_AFTER 3       // failed tries, then only one try in
#define SLOW_EVERY 6       // this many looks
#define RESERVE_MAX (16ULL * 1024 * 1024)
#define DELETE_AT_ONCE 20 // files in one look
#define FOLDER_DEPTH 4    // device folder / device / kind / file
#define FILE_PATH_MAX 200

static const char *TAG = "SD_CARD";

static SemaphoreHandle_t LOCK;
static sdmmc_card_t *CARD;
static SD_CARD_STATE_t STATE;
static portMUX_TYPE STATE_MUX = portMUX_INITIALIZER_UNLOCKED;
bool SD_CARD_INITALIZE_SUCCESS_FLAG = false;

/* ==================== lock and state ==================== */
bool SD_CARD_Lock_Wait(uint32_t MS) {
    return LOCK != NULL && xSemaphoreTakeRecursive(LOCK, pdMS_TO_TICKS(MS)) == pdTRUE;
}

bool SD_CARD_Lock(void) {
    return SD_CARD_Lock_Wait(2000);
}

void SD_CARD_Unlock(void) {
    xSemaphoreGiveRecursive(LOCK);
}

void SD_CARD_STATE(SD_CARD_STATE_t *OUT) {
    portENTER_CRITICAL(&STATE_MUX);
    *OUT = STATE;
    portEXIT_CRITICAL(&STATE_MUX);
}

static void STATE_SET(const SD_CARD_STATE_t *NEW) {
    portENTER_CRITICAL(&STATE_MUX);
    STATE = *NEW;
    portEXIT_CRITICAL(&STATE_MUX);
}

const char *SD_CARD_CONDITION_NAME(SD_CARD_CONDITION_t CONDITION) {
    static const char *const NAMES[] = {"NO CARD", "CARD CANNOT BE READ", "READY", "FULL"};
    return CONDITION <= SD_CARD_FULL ? NAMES[CONDITION] : "";
}

bool SD_CARD_ROOM(void) {
    SD_CARD_STATE_t S;
    SD_CARD_STATE(&S);
    return S.CONDITION == SD_CARD_READY;
}

/* ==================== the card ==================== */
/* CHANGE 2026-12-28: a bus that runs already is good, and it is never stopped.
 * REASON: Ethernet and LoRa use the same SPI bus. The old code stopped it after each failed try. */
static esp_err_t CARD_MOUNT(void) {
    const spi_bus_config_t BUS = {.mosi_io_num = PIN_NUM_MOSI,
                                  .miso_io_num = PIN_NUM_MISO,
                                  .sclk_io_num = PIN_NUM_CLK,
                                  .quadwp_io_num = -1,
                                  .quadhd_io_num = -1,
                                  .max_transfer_sz = 2000};
    const esp_vfs_fat_sdmmc_mount_config_t MOUNT = {
        .format_if_mount_failed = false, .max_files = 5, .allocation_unit_size = 16 * 1024};
    sdmmc_host_t HOST = SDSPI_HOST_DEFAULT();
    sdspi_device_config_t SLOT = SDSPI_DEVICE_CONFIG_DEFAULT();
    HOST.max_freq_khz = SPI_FREQUENCY_KHZ;
    SLOT.gpio_cs = PIN_NUM_CS;
    SLOT.host_id = HOST.slot;
    esp_err_t r = spi_bus_initialize(HOST.slot, &BUS, SDSPI_DEFAULT_DMA);
    if (r != ESP_OK && r != ESP_ERR_INVALID_STATE) {
        return r;
    }
    return esp_vfs_fat_sdspi_mount(MOUNT_POINT, &HOST, &SLOT, &MOUNT, &CARD);
}

static bool CARD_ANSWERS(void) {
    return sdmmc_get_status(CARD) == ESP_OK;
}

static void CARD_UNMOUNT(void) {
    esp_err_t r = esp_vfs_fat_sdcard_unmount(MOUNT_POINT, CARD);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "not unmounted cleanly: %s", esp_err_to_name(r));
    }
    CARD = NULL;
}

static esp_err_t CARD_SPACE(uint64_t *TOTAL, uint64_t *FREE) {
    return esp_vfs_fat_info(MOUNT_POINT, TOTAL, FREE);
}

/* ==================== oldest log file ==================== */
typedef struct {
    char PATH[FILE_PATH_MAX];
    time_t WHEN;
    int FILES;
} OLDEST_t;

/* PATH is a buffer of FILE_PATH_MAX, the folder is in it. It is the same again at the end. */
static void OLDEST_FIND(char *PATH, int DEPTH, OLDEST_t *O) {
    DIR *D = opendir(PATH);
    size_t N = strlen(PATH);
    if (D == NULL) {
        return;
    }
    for (struct dirent *E = readdir(D); E != NULL; E = readdir(D)) {
        struct stat ST;
        if (E->d_name[0] == '.' || snprintf(PATH + N, FILE_PATH_MAX - N, "/%s", E->d_name) >= FILE_PATH_MAX - (int)N ||
            stat(PATH, &ST) != 0) {
            continue;
        }
        if (S_ISDIR(ST.st_mode)) {
            if (DEPTH > 1) {
                OLDEST_FIND(PATH, DEPTH - 1, O);
            }
        } else if (++O->FILES == 1 || ST.st_mtime < O->WHEN) {
            O->WHEN = ST.st_mtime;
            strlcpy(O->PATH, PATH, sizeof(O->PATH));
        }
    }
    PATH[N] = '\0';
    closedir(D);
}

void SD_CARD_SAFE_NAME(const char *IN, char *OUT, size_t SIZE) {
    size_t N = 0;
    for (; *IN != '\0' && N < SIZE - 1; IN++) {
        bool OK = (*IN >= '0' && *IN <= '9') || (*IN >= 'A' && *IN <= 'Z') || (*IN >= 'a' && *IN <= 'z') || *IN == '-';
        if (OK || (N > 0 && OUT[N - 1] != '_')) {
            OUT[N++] = OK ? *IN : '_';
        }
    }
    OUT[N] = '\0';
}

/* Only files in the folder of the data logger. The newest file stays, it may be in use. */
static bool OLDEST_DELETE(void) {
    char *PATH = MEMORY_GET(FILE_PATH_MAX);
    OLDEST_t *O = MEMORY_GET(sizeof(*O));
    bool OK = false;
    if (PATH != NULL && O != NULL) {
        snprintf(PATH, FILE_PATH_MAX, MOUNT_POINT "/%s", DEVICE_LOGGER.DCN_FOLDER_NAME);
        OLDEST_FIND(PATH, FOLDER_DEPTH, O);
        OK = O->FILES > 1 && unlink(O->PATH) == 0;
        if (OK) {
            ACTIVITY_LOGF("SD_CARD", "SYSTEM", "Card full, oldest log file deleted: %s", strrchr(O->PATH, '/') + 1);
        }
    }
    free(PATH);
    free(O);
    return OK;
}

/* ==================== watching ==================== */
/* The card is locked. */
static void SPACE_LOOK(SD_CARD_STATE_t *S) {
    LOGGING_SET_t L;
    uint64_t TOTAL = 0;
    uint64_t FREE = 0;
    esp_err_t r = CARD_SPACE(&TOTAL, &FREE);
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "free space not known: %s", esp_err_to_name(r));
        return;
    }
    uint64_t RESERVE = TOTAL / 20 < RESERVE_MAX ? TOTAL / 20 : RESERVE_MAX;
    SETTINGS_GET(SET_LOGGING, &L);
    for (int i = 0; i < DELETE_AT_ONCE && FREE < RESERVE && L.SD_FULL_ACTION == SD_FULL_OVERWRITE_OLDEST; i++) {
        if (!OLDEST_DELETE() || CARD_SPACE(&TOTAL, &FREE) != ESP_OK) {
            break;
        }
        S->DELETED++;
    }
    SD_CARD_CONDITION_t NOW = FREE < RESERVE ? SD_CARD_FULL : SD_CARD_READY;
    if (NOW == SD_CARD_FULL && S->CONDITION != SD_CARD_FULL) {
        ACTIVITY_LOGF("ERROR", "SD_CARD", "Card full, %" PRIu64 " KB free. No new log data", FREE / 1024);
    }
    S->CONDITION = NOW;
    S->TOTAL_BYTES = TOTAL;
    S->FREE_BYTES = FREE;
}

/* The card is locked. */
static void CARD_TRY(SD_CARD_STATE_t *S, bool FIRST) {
    esp_err_t r = CARD_MOUNT();
    SD_CARD_CONDITION_t BEFORE = S->CONDITION;
    if (r == ESP_OK) {
        SD_CARD_INITALIZE_SUCCESS_FLAG = true;
        S->CONDITION = SD_CARD_READY;
        SPACE_LOOK(S);
        ACTIVITY_LOGF("SD_CARD", "SYSTEM", "Card found, %" PRIu64 " MB, %" PRIu64 " MB free", S->TOTAL_BYTES >> 20,
                      S->FREE_BYTES >> 20);
        return;
    }
    S->CONDITION = r == ESP_FAIL ? SD_CARD_NOT_READABLE : SD_CARD_MISSING; // ESP_FAIL: the card answers
    if (FIRST || BEFORE != S->CONDITION) {
        ACTIVITY_LOGF("ERROR", "SD_CARD", "%s (%s)", SD_CARD_CONDITION_NAME(S->CONDITION), esp_err_to_name(r));
    }
}

/* The card is locked. */
static void CARD_GONE(SD_CARD_STATE_t *S) {
    SD_CARD_INITALIZE_SUCCESS_FLAG = false;
    CARD_UNMOUNT();
    S->CONDITION = SD_CARD_MISSING;
    S->TOTAL_BYTES = 0;
    S->FREE_BYTES = 0;
    ACTIVITY_LOG("ERROR", "SD_CARD", "The card was taken out or does not answer");
}

static void TASK(void *arg) {
    int FAILED = 0;
    (void)arg;
    for (uint32_t ROUND = 1;; ROUND++) {
        SD_CARD_STATE_t S;
        vTaskDelay(pdMS_TO_TICKS(LOOK_EVERY_MS));
        bool SKIP = !SD_CARD_INITALIZE_SUCCESS_FLAG && FAILED >= SLOW_AFTER && ROUND % SLOW_EVERY != 0;
        if (SKIP || !SD_CARD_Lock()) {
            continue;
        }
        SD_CARD_STATE(&S);
        if (!SD_CARD_INITALIZE_SUCCESS_FLAG) {
            CARD_TRY(&S, false);
            FAILED = SD_CARD_INITALIZE_SUCCESS_FLAG ? 0 : FAILED + 1;
        } else if (!CARD_ANSWERS() && !CARD_ANSWERS()) {
            CARD_GONE(&S);
        } else if (ROUND % FREE_EVERY == 0) {
            SPACE_LOOK(&S);
        }
        STATE_SET(&S);
        SD_CARD_Unlock();
    }
}

void INIT_SD_CARD(void) {
    static const char *const NOISY[] = {"vfs_fat_sdmmc", "sdmmc_common", "sdmmc_sd", "sdspi_transaction"};
    SD_CARD_STATE_t S = {.CONDITION = SD_CARD_MISSING};
    if (LOCK != NULL) {
        return;
    }
    LOCK = xSemaphoreCreateRecursiveMutex();
    if (LOCK == NULL || !PINS_OK(PINS_SD_CARD)) {
        ESP_LOGE(TAG, "not started, %s", LOCK == NULL ? "no memory" : "another part uses its pins");
        return;
    }
    if (SD_CARD_Lock()) {
        CARD_TRY(&S, true);
        STATE_SET(&S);
        SD_CARD_Unlock();
    }
    /* The reason is in the activity log. Without a card the driver would write its errors again and again. */
    for (size_t i = 0; i < sizeof(NOISY) / sizeof(NOISY[0]); i++) {
        esp_log_level_set(NOISY[i], ESP_LOG_NONE);
    }
    if (xTaskCreate(TASK, "SD_CARD", 5120, NULL, tskIDLE_PRIORITY + 1, NULL) != pdPASS) {
        ESP_LOGE(TAG, "the card is not watched, no memory");
    }
}
