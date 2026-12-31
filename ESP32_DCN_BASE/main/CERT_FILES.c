/*
 * CERT_FILES.c - see CERT_FILES.h
 */
#include "CERT_FILES.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <esp_log.h>
#include <esp_spiffs.h>
#include "mbedtls/platform_util.h"
#include "HEAP_DEBUG.h"

#define TAG "CERT_FILES"
#define PART "certs"
#define PLACE "/certs"
#define PATH_SIZE 32
#define TEXT_MAX 13000 // two texts of 6000 characters and the line between them

static bool READY;

esp_err_t CERT_FILES_INIT(void) {
    const esp_vfs_spiffs_conf_t C = {
        .base_path = PLACE, .partition_label = PART, .max_files = 2, .format_if_mount_failed = true};
    esp_err_t r = esp_vfs_spiffs_register(&C);
    READY = r == ESP_OK;
    if (!READY) {
        ESP_LOGE(TAG, "no place for certificates: %s. Flash the board completely once", esp_err_to_name(r));
        return r;
    }
    ESP_LOGI(TAG, "ready");
    return ESP_OK;
}

static void PATHS(const char *NAME, char OLD[PATH_SIZE], char NEW[PATH_SIZE]) {
    snprintf(OLD, PATH_SIZE, PLACE "/%s.PEM", NAME);
    snprintf(NEW, PATH_SIZE, PLACE "/%s.NEW", NAME);
}

static char *READ(const char *PATH) {
    struct stat S;
    if (stat(PATH, &S) != 0 || S.st_size <= 0 || S.st_size > TEXT_MAX) {
        return NULL;
    }
    size_t N = S.st_size;
    char *T = MEMORY_GET(N + 1);
    FILE *F = T != NULL ? fopen(PATH, "rb") : NULL;
    bool OK = F != NULL && fread(T, 1, N, F) == N;
    if (F != NULL) {
        fclose(F);
    }
    if (!OK) {
        free(T);
        return NULL;
    }
    T[N] = '\0';
    return T;
}

char *CERT_FILE_READ(const char *NAME) {
    char OLD[PATH_SIZE];
    char NEW[PATH_SIZE];
    if (!READY) {
        return NULL;
    }
    PATHS(NAME, OLD, NEW);
    char *T = READ(OLD);
    return T != NULL ? T : READ(NEW); // the power went off between the two last steps of CERT_FILE_WRITE
}

esp_err_t CERT_FILE_WRITE(const char *NAME, const char *TEXT) {
    char OLD[PATH_SIZE];
    char NEW[PATH_SIZE];
    size_t N = strlen(TEXT);
    if (!READY) {
        return ESP_ERR_INVALID_STATE;
    }
    if (N == 0 || N > TEXT_MAX) {
        return ESP_ERR_INVALID_SIZE;
    }
    PATHS(NAME, OLD, NEW);
    unlink(NEW);
    FILE *F = fopen(NEW, "wb");
    bool OK = F != NULL && fwrite(TEXT, 1, N, F) == N;
    if (F != NULL && fclose(F) != 0) {
        OK = false;
    }
    char *BACK = OK ? READ(NEW) : NULL;
    OK = BACK != NULL && strcmp(BACK, TEXT) == 0;
    if (BACK != NULL) {
        mbedtls_platform_zeroize(BACK, strlen(BACK));
    }
    free(BACK);
    if (!OK) {
        unlink(NEW);
        ESP_LOGE(TAG, "%s not saved", NAME);
        return ESP_FAIL;
    }
    unlink(OLD); // SPIFFS cannot rename over a file that is there
    if (rename(NEW, OLD) != 0) {
        ESP_LOGW(TAG, "%s keeps its temporary name", NAME); // CERT_FILE_READ finds it
    }
    ESP_LOGI(TAG, "%s saved, %u bytes", NAME, (unsigned)N);
    return ESP_OK;
}

esp_err_t CERT_FILE_DELETE(const char *NAME) {
    char OLD[PATH_SIZE];
    char NEW[PATH_SIZE];
    if (!READY) {
        return ESP_ERR_NOT_FOUND;
    }
    PATHS(NAME, OLD, NEW);
    bool A = unlink(NEW) == 0; // first, or it would take the place of the other one
    bool B = unlink(OLD) == 0;
    if (A || B) {
        ESP_LOGI(TAG, "%s deleted", NAME);
        return ESP_OK;
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t CERT_FILES_ERASE(void) {
    return READY ? esp_spiffs_format(PART) : ESP_OK;
}
