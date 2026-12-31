/*
 * DEVICE_STORE.c
 *
 * Templates and devices as JSON texts in own NVS partitions. The normal NVS is too small for them, and it keeps
 * its room for the settings.
 *
 * CHANGE 2026-12-30: own templates, own slave types and the kept values of the logic programs have the partition
 * "templates".
 * REASON: asked for. A logic program is much larger than a device, and must not take the room of the devices. A board
 * without this partition keeps all in "devices", and gets the old templates moved when it has it.
 * NVS writes the new text before it deletes the old one, so a power cut loses nothing.
 */
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_partition.h>
#include <nvs.h>
#include <nvs_flash.h>

#include "APP_DEVICE.h"
#include "HEAP_DEBUG.h"

#define TAG "DEVICE_STORE"
#define PARTITION "devices"
#define TEMPLATE_PARTITION "templates"
#define KEYS_MAX 80 // in one space: PID_CONTROLLER.c has up to 8 profiles, 32 runs and 32 marks

static bool READY, TEMPLATES_READY;

static bool THERE(const char *NAME) {
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, NAME) != NULL;
}

static bool TEMPLATE_SPACE(const char *SPACE) {
    static const char *const SPACES[] = {"TEMPLATES", "SLAVE_TYPES", "LOGIC_KEEP"};
    for (size_t i = 0; i < sizeof(SPACES) / sizeof(SPACES[0]); i++) {
        if (strcmp(SPACE, SPACES[i]) == 0) {
            return true;
        }
    }
    return false;
}

static const char *PARTITION_OF(const char *SPACE) {
    return TEMPLATES_READY && TEMPLATE_SPACE(SPACE) ? TEMPLATE_PARTITION : PARTITION;
}

static esp_err_t PARTITION_START(const char *NAME) {
    esp_err_t r = nvs_flash_init_partition(NAME);
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGE(TAG, "the partition %s is damaged, it starts empty: %s", NAME, esp_err_to_name(r));
        r = nvs_flash_erase_partition(NAME);
        r = r == ESP_OK ? nvs_flash_init_partition(NAME) : r;
    }
    return r;
}

/* A template of an older version. A power cut in between loses nothing, then it is moved at the next start. */
static void MOVE_ONE(const char *KEY, void *ARG) {
    const char *SPACE = ARG;
    TEMPLATES_READY = false; // read from the old place
    char *T = DEVICE_TEXT_LOAD(SPACE, KEY);
    TEMPLATES_READY = true;
    char *NEW = DEVICE_TEXT_LOAD(SPACE, KEY);
    if (T != NULL && (NEW != NULL || DEVICE_TEXT_SAVE(SPACE, KEY, T) == ESP_OK)) {
        TEMPLATES_READY = false;
        DEVICE_TEXT_DELETE(SPACE, KEY);
        TEMPLATES_READY = true;
        ESP_LOGI(TAG, "%s moved to the partition %s", KEY, TEMPLATE_PARTITION);
    }
    free(NEW);
    free(T);
}

esp_err_t DEVICE_STORE_START(void) {
    esp_err_t r = PARTITION_START(PARTITION);
    READY = r == ESP_OK;
    if (!READY) {
        ESP_LOGE(TAG, "devices cannot be saved: %s", esp_err_to_name(r));
    }
    if (THERE(TEMPLATE_PARTITION) && PARTITION_START(TEMPLATE_PARTITION) == ESP_OK) {
        if (READY) {
            DEVICE_TEXT_EACH("TEMPLATES", MOVE_ONE, "TEMPLATES");
        }
        TEMPLATES_READY = true;
    } else {
        ESP_LOGW(TAG, "no partition %s, the templates are saved with the devices", TEMPLATE_PARTITION);
    }
    return r;
}

esp_err_t DEVICE_STORE_ERASE(void) {
    esp_err_t r = THERE(PARTITION) ? nvs_flash_erase_partition(PARTITION) : ESP_OK;
    esp_err_t t = THERE(TEMPLATE_PARTITION) ? nvs_flash_erase_partition(TEMPLATE_PARTITION) : ESP_OK;
    return r != ESP_OK ? r : t;
}

/* For the logic builder: how full the storage of the templates is. false: not known. */
bool DEVICE_STORE_ROOM(size_t *USED, size_t *ALL) {
    nvs_stats_t S;
    if (nvs_get_stats(PARTITION_OF("TEMPLATES"), &S) != ESP_OK) {
        return false;
    }
    *USED = S.used_entries * 32;
    *ALL = S.total_entries * 32;
    return true;
}

const char *DEVICE_TEXT_WHY(esp_err_t e) {
    switch (e) {
    case ESP_ERR_NVS_NOT_ENOUGH_SPACE:
        return "THE STORAGE FOR DEVICES OR TEMPLATES IS FULL";
    case ESP_ERR_NOT_SUPPORTED:
        return "THIS BOARD HAS NO STORAGE FOR DEVICES";
    case ESP_ERR_NO_MEM:
        return "NOT ENOUGH MEMORY";
    default:
        return esp_err_to_name(e);
    }
}

static esp_err_t OPEN(const char *SPACE, nvs_open_mode_t MODE, nvs_handle_t *H) {
    bool OK = READY || (TEMPLATES_READY && TEMPLATE_SPACE(SPACE));
    return OK ? nvs_open_from_partition(PARTITION_OF(SPACE), SPACE, MODE, H) : ESP_ERR_NOT_SUPPORTED;
}

char *DEVICE_TEXT_LOAD(const char *SPACE, const char *KEY) {
    nvs_handle_t H;
    size_t N = 0;
    char *T = NULL;
    if (OPEN(SPACE, NVS_READONLY, &H) != ESP_OK) {
        return NULL;
    }
    esp_err_t r = nvs_get_blob(H, KEY, NULL, &N);
    if (r == ESP_OK && N > 0) {
        T = MEMORY_GET(N + 1); // filled with 0, so the text has its end
        r = T != NULL ? nvs_get_blob(H, KEY, T, &N) : ESP_ERR_NO_MEM;
    }
    nvs_close(H);
    if (r != ESP_OK && r != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGE(TAG, "%s %s not read: %s", SPACE, KEY, esp_err_to_name(r));
        free(T);
        T = NULL;
    }
    return T;
}

/* For a struct. false: not there, or of another size. */
bool DEVICE_DATA_LOAD(const char *SPACE, const char *KEY, void *DATA, size_t SIZE) {
    nvs_handle_t H;
    size_t N = 0;
    if (OPEN(SPACE, NVS_READONLY, &H) != ESP_OK) {
        return false;
    }
    bool OK = nvs_get_blob(H, KEY, NULL, &N) == ESP_OK && N == SIZE && nvs_get_blob(H, KEY, DATA, &N) == ESP_OK;
    nvs_close(H);
    return OK;
}

esp_err_t DEVICE_TEXT_SAVE(const char *SPACE, const char *KEY, const char *TEXT) {
    return DEVICE_DATA_SAVE(SPACE, KEY, TEXT, strlen(TEXT));
}

esp_err_t DEVICE_DATA_SAVE(const char *SPACE, const char *KEY, const void *DATA, size_t SIZE) {
    nvs_handle_t H;
    esp_err_t r = OPEN(SPACE, NVS_READWRITE, &H);
    if (r == ESP_OK) {
        r = nvs_set_blob(H, KEY, DATA, SIZE);
        r = r == ESP_OK ? nvs_commit(H) : r;
        nvs_close(H);
    }
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "%s %s not saved: %s", SPACE, KEY, esp_err_to_name(r));
    }
    return r;
}

esp_err_t DEVICE_TEXT_DELETE(const char *SPACE, const char *KEY) {
    nvs_handle_t H;
    esp_err_t r = OPEN(SPACE, NVS_READWRITE, &H);
    if (r == ESP_OK) {
        r = nvs_erase_key(H, KEY);
        r = r == ESP_OK ? nvs_commit(H) : r == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : r;
        nvs_close(H);
    }
    return r;
}

/* The names are copied first, because FN reads the same partition. */
void DEVICE_TEXT_EACH(const char *SPACE, void (*FN)(const char *KEY, void *ARG), void *ARG) {
    nvs_iterator_t I = NULL;
    char(*KEYS)[NVS_KEY_NAME_MAX_SIZE] = READY || TEMPLATES_READY ? MEMORY_GET(KEYS_MAX * NVS_KEY_NAME_MAX_SIZE) : NULL;
    int N = 0;
    if (KEYS == NULL) {
        return;
    }
    for (esp_err_t r = nvs_entry_find(PARTITION_OF(SPACE), SPACE, NVS_TYPE_BLOB, &I); r == ESP_OK && N < KEYS_MAX;
         r = nvs_entry_next(&I)) {
        nvs_entry_info_t E;
        if (nvs_entry_info(I, &E) == ESP_OK) {
            strlcpy(KEYS[N++], E.key, NVS_KEY_NAME_MAX_SIZE);
        }
    }
    nvs_release_iterator(I);
    for (int i = 0; i < N; i++) {
        FN(KEYS[i], ARG);
    }
    free(KEYS);
}
