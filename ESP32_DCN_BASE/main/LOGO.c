/*
 * LOGO.c
 *
 * Three pictures: logo, logo for the dark pages, logo for the reports.
 * One place of 128 KB for each logo: the first sector holds the header, the picture starts in the second one.
 * The header is written last, so a power cut leaves no half picture.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "DCN_API.h"
#include "HEAP_DEBUG.h"
#include "LOGO.h"

#define TAG "LOGO"
#define SECTOR 4096
#define PLACE_SIZE (128 * 1024)
#define PICTURE_MAX (100 * 1024)
#define MAGIC 0x4F474F4C // "LOGO"
#define TIMEOUTS_MAX 4

typedef struct {
    uint32_t MAGIC_NUMBER;
    uint32_t SIZE;
    uint32_t CRC;
    char TYPE[16];
} HEADER_t;

typedef struct {
    const char *NAME;
    const char *PART; // name of the flash partition
    size_t OFFSET;
    const esp_partition_t *P; // NULL: this flash layout has no place for it
    HEADER_t H; // SIZE 0: no picture. Only the task of the web server changes it
} PLACE_t;

/* CHANGE 2026-12-29: a third picture for the reports, in a partition of its own.
 * REASON: Czarai wants a logo setting for the reports, and the first partition is full. */
static PLACE_t PLACES[] = {
    {.NAME = "LOGO", .PART = "logos", .OFFSET = 0},
    {.NAME = "LOGO_DARK", .PART = "logos", .OFFSET = PLACE_SIZE},
    {.NAME = "REPORT_LOGO", .PART = "report_logo", .OFFSET = 0},
};
#define PLACE_COUNT (sizeof(PLACES) / sizeof(PLACES[0]))

static const esp_partition_t *PARTITION(const PLACE_t *L) {
    const esp_partition_t *P = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, L->PART);
    return P != NULL && P->size >= L->OFFSET + PLACE_SIZE ? P : NULL;
}

/* The type from the first bytes of the picture. NULL: not allowed. SVG is refused, it can hold a script. */
static const char *PICTURE_TYPE(const uint8_t *B, size_t N) {
    static const uint8_t PNG[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (N >= sizeof(PNG) && memcmp(B, PNG, sizeof(PNG)) == 0) {
        return "image/png";
    }
    if (N >= 3 && B[0] == 0xFF && B[1] == 0xD8 && B[2] == 0xFF) {
        return "image/jpeg";
    }
    if (N >= 12 && memcmp(B, "RIFF", 4) == 0 && memcmp(B + 8, "WEBP", 4) == 0) {
        return "image/webp";
    }
    return NULL;
}

void LOGO_START(void) {
    for (size_t i = 0; i < PLACE_COUNT; i++) {
        PLACE_t *L = &PLACES[i];
        HEADER_t H;
        L->H.SIZE = 0;
        L->P = PARTITION(L);
        if (L->P == NULL) {
            ESP_LOGW(TAG, "%s: this flash layout has no place for it", L->NAME);
            continue;
        }
        if (esp_partition_read(L->P, L->OFFSET, &H, sizeof(H)) != ESP_OK) {
            ESP_LOGE(TAG, "%s not read", L->NAME);
        } else if (H.MAGIC_NUMBER == MAGIC && H.SIZE > 0 && H.SIZE <= PICTURE_MAX) {
            H.TYPE[sizeof(H.TYPE) - 1] = '\0';
            L->H = H;
        }
        ESP_LOGI(TAG, "%s: %u bytes", L->NAME, (unsigned)L->H.SIZE);
    }
}

esp_err_t LOGO_DELETE_ALL(void) {
    esp_err_t r = ESP_OK;
    for (size_t i = 0; r == ESP_OK && i < PLACE_COUNT; i++) {
        const esp_partition_t *Q = PARTITION(&PLACES[i]);
        r = Q != NULL ? esp_partition_erase_range(Q, PLACES[i].OFFSET, SECTOR) : ESP_OK;
        PLACES[i].H.SIZE = 0;
    }
    return r;
}

struct cJSON *LOGO_STATE(void) {
    cJSON *O = cJSON_CreateObject();
    for (size_t i = 0; O != NULL && i < PLACE_COUNT; i++) {
        char KEY[24];
        snprintf(KEY, sizeof(KEY), "%s_SET", PLACES[i].NAME);
        cJSON_AddBoolToObject(O, KEY, PLACES[i].H.SIZE > 0);
        snprintf(KEY, sizeof(KEY), "%s_NUMBER", PLACES[i].NAME);
        cJSON_AddNumberToObject(O, KEY, PLACES[i].H.SIZE > 0 ? PLACES[i].H.CRC : 0);
    }
    return O;
}

/* Reads one whole part of the body. */
static bool BODY_PART(httpd_req_t *req, uint8_t *B, size_t WANT) {
    int TRY = 0;
    for (size_t GOT = 0; GOT < WANT;) {
        int N = httpd_req_recv(req, (char *)B + GOT, WANT - GOT);
        if (N > 0) {
            GOT += N;
            TRY = 0;
        } else if (N != HTTPD_SOCK_ERR_TIMEOUT || ++TRY >= TIMEOUTS_MAX) {
            return false;
        }
    }
    return true;
}

static esp_err_t PICTURE_SAVE(httpd_req_t *req, PLACE_t *L, uint8_t *B) {
    size_t N = req->content_len;
    HEADER_t H = {.MAGIC_NUMBER = MAGIC, .SIZE = N};
    esp_err_t r = ESP_OK;
    for (size_t GOT = 0; GOT < N;) {
        size_t PART = N - GOT < SECTOR ? N - GOT : SECTOR;
        if (!BODY_PART(req, B, PART)) {
            return DCN_API_REPLY(req, 400, "UPLOAD INTERRUPTED");
        }
        if (GOT == 0) {
            const char *TYPE = PICTURE_TYPE(B, PART);
            if (TYPE == NULL) {
                return DCN_API_REFUSE_FILE(req, N - PART, B, SECTOR, 400, "ONLY PNG, JPEG OR WEBP");
            }
            strlcpy(H.TYPE, TYPE, sizeof(H.TYPE));
            L->H.SIZE = 0; // from here on the old picture is gone
            r = esp_partition_erase_range(L->P, L->OFFSET, SECTOR);
        }
        size_t AT = L->OFFSET + SECTOR + GOT;
        if (r == ESP_OK) {
            r = esp_partition_erase_range(L->P, AT, SECTOR);
        }
        if (r == ESP_OK) {
            r = esp_partition_write(L->P, AT, B, PART);
        }
        GOT += PART;
        if (r != ESP_OK) {
            ESP_LOGE(TAG, "%s not written: %s", L->NAME, esp_err_to_name(r));
            return DCN_API_REFUSE_FILE(req, N - GOT, B, SECTOR, 500, "THE PICTURE COULD NOT BE SAVED");
        }
        H.CRC = esp_rom_crc32_le(H.CRC, B, PART);
        vTaskDelay(1);
    }
    r = esp_partition_write(L->P, L->OFFSET, &H, sizeof(H));
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "%s header not written: %s", L->NAME, esp_err_to_name(r));
        return DCN_API_REPLY(req, 500, "THE PICTURE COULD NOT BE SAVED");
    }
    L->H = H;
    ESP_LOGI(TAG, "%s saved, %u bytes, %s", L->NAME, (unsigned)N, H.TYPE);
    return DCN_API_REPLY(req, 200, "SAVED");
}

/* POST with the picture as the body, or DELETE. */
static esp_err_t LOGO_CHANGE(httpd_req_t *req) {
    PLACE_t *L = &PLACES[(size_t)DCN_API_ROUTE(req)->MORE];
    size_t N = req->content_len;
    if (L->P == NULL) {
        return DCN_API_REFUSE_FILE(req, N, NULL, 0, 501, "THIS BOARD HAS NO PLACE FOR LOGOS");
    }
    if (req->method == HTTP_DELETE) {
        esp_err_t r = L->H.SIZE > 0 ? esp_partition_erase_range(L->P, L->OFFSET, SECTOR) : ESP_OK;
        if (r != ESP_OK) {
            ESP_LOGE(TAG, "%s not deleted: %s", L->NAME, esp_err_to_name(r));
            return DCN_API_REFUSE_FILE(req, N, NULL, 0, 500, "THE PICTURE COULD NOT BE DELETED");
        }
        L->H.SIZE = 0;
        return DCN_API_REFUSE_FILE(req, N, NULL, 0, 200, "DELETED");
    }
    if (N == 0 || N > PICTURE_MAX) {
        return DCN_API_REFUSE_FILE(req, N, NULL, 0, 413, "THE PICTURE MUST HAVE 1 BYTE TO 100 KB");
    }
    uint8_t *B = MEMORY_GET(SECTOR);
    if (B == NULL) {
        return DCN_API_REFUSE_FILE(req, N, NULL, 0, 503, "NOT ENOUGH MEMORY");
    }
    esp_err_t r = PICTURE_SAVE(req, L, B);
    free(B);
    B = NULL;
    return r;
}

/* The login page shows the logo, so everybody may read the first two. */
static esp_err_t LOGO_GET(httpd_req_t *req) {
    const PLACE_t *L = &PLACES[(size_t)DCN_API_ROUTE(req)->MORE];
    char ETAG[16];
    char HAS[16] = "";
    if (L->P == NULL || L->H.SIZE == 0) {
        return DCN_API_REPLY(req, 404, "NO LOGO SAVED");
    }
    snprintf(ETAG, sizeof(ETAG), "\"%08lx\"", (unsigned long)L->H.CRC);
    httpd_resp_set_hdr(req, "ETag", ETAG);
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    if (httpd_req_get_hdr_value_str(req, "If-None-Match", HAS, sizeof(HAS)) == ESP_OK && strcmp(HAS, ETAG) == 0) {
        httpd_resp_set_status(req, "304 Not Modified");
        return httpd_resp_send(req, NULL, 0);
    }
    uint8_t *B = MEMORY_GET(SECTOR);
    if (B == NULL) {
        return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    }
    httpd_resp_set_type(req, L->H.TYPE);
    esp_err_t r = ESP_OK;
    for (size_t AT = 0; r == ESP_OK && AT < L->H.SIZE; AT += SECTOR) {
        size_t PART = L->H.SIZE - AT < SECTOR ? L->H.SIZE - AT : SECTOR;
        r = esp_partition_read(L->P, L->OFFSET + SECTOR + AT, B, PART);
        if (r == ESP_OK) {
            r = httpd_resp_send_chunk(req, (char *)B, PART);
        }
    }
    free(B);
    B = NULL;
    return r == ESP_OK ? httpd_resp_send_chunk(req, NULL, 0) : r;
}

#define LOGO_ROUTE(ADDRESS, NUMBER, READ, RIGHTS)                                                                       \
    {                                                                                                                  \
        .URI = ADDRESS, .PLACE = "BRANDING", .GET = LOGO_GET, .RAW = LOGO_CHANGE, .METHODS = DCN_POST | DCN_DELETE,    \
        .ACCESS = READ, .MODULE = RIGHTS, .MORE = (const void *)(NUMBER),                                              \
    }

void LOGO_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        LOGO_ROUTE("/branding/logo", 0, ACCESS_PUBLIC_READ, MODULE_BRANDING),
        LOGO_ROUTE("/branding/logo-dark", 1, ACCESS_PUBLIC_READ, MODULE_BRANDING),
        LOGO_ROUTE("/report-settings/logo", 2, ACCESS_LOGIN_READ, MODULE_REPORT_HEADER),
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
