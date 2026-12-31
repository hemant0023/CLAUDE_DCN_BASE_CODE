/*
 * FCC_SYSTEM.c - see FCC_SYSTEM.h
 */
#include "FCC_PAYMENT.h"
#include "FCC_PAYMENT_LINK.h"
#include "FCC_SYSTEM.h"

#include <string.h>
#include <strings.h>
#include <esp_app_desc.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_psram.h>
#include <esp_rom_sys.h>
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "CLOUD_ROUTER.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DISPENSER_FCC.h"
#include "FCC_API.h"
#include "JSON_HELPER.h"
#include "FCC_NETWORK.h"
#include "FCC_OTA.h"
#include "FCC_TANK_MANAGER.h"
#include "REMOTE_DEBUG.h"
#include "DCN_CONFIGURATION.h"
#include "SD_CARD.h"
#include "UPDATE_QUEUE.h"

static const char *const MODES[] = {"ONLY_DISPENSER", "ONLY_ATG", "DISPENSER_ATG"};
static const char *const DISPLAYS[] = {"NONE", "LCD_20X4", "OLED"};

typedef struct { uint8_t VERSION, MODE, DISPLAY, ADDRESS; } SAVED_t;
static const SAVED_t STANDARD = {1, FCC_MODE_DISPENSER_ATG, FCC_DISPLAY_NONE, 0x27};      // until something is saved
static SAVED_t SET = STANDARD;

bool FCC_HAS_DISPENSER(void){ return SET.MODE != FCC_MODE_ONLY_ATG; }
bool FCC_HAS_ATG(void){ return SET.MODE != FCC_MODE_ONLY_DISPENSER; }
const char *FCC_MODE_NAME(void){ return MODES[SET.MODE]; }
FCC_DISPLAY_TYPE_t FCC_DISPLAY_TYPE(uint8_t *A){ if (A) *A = SET.ADDRESS; return SET.DISPLAY; }

static bool ADDRESS_OK(uint8_t DISPLAY, int A){
    if (DISPLAY == FCC_DISPLAY_OLED) return A == 0x3C || A == 0x3D;
    if (DISPLAY == FCC_DISPLAY_LCD_20X4) return (A >= 0x21 && A <= 0x27) || (A >= 0x38 && A <= 0x3F);    // 0x20 is the TCA9555
    return A >= 0 && A < 0x78;
}

void FCC_SYSTEM_LOAD(void){
    SAVED_t S;
    if (READ_BLOB_TO_NVS("SYS_NVS", "FCC_SYSTEM", &S, sizeof(S)) == ESP_OK && S.VERSION == 1 && S.MODE < FCC_MODE_COUNT && S.DISPLAY < FCC_DISPLAY_COUNT && ADDRESS_OK(S.DISPLAY, S.ADDRESS)) SET = S;
    ESP_LOGI("FCC_SYSTEM", "mode %s, screen %s", MODES[SET.MODE], DISPLAYS[SET.DISPLAY]);
}

void FCC_SYSTEM_START(void){
    esp_err_t r;
    /* The settings of both parts are loaded in every mode, so the mode can change without restart. */
   // if ((r = DISPENSER_FCC_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Dispenser part not started: %s", esp_err_to_name(r));
  //  if ((r = FCC_TANK_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Tank part not started: %s", esp_err_to_name(r));
   // if ((r = FCC_PAYMENT_LINK_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Payments not started: %s", esp_err_to_name(r));
   // if ((r = UPDATE_QUEUE_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Update list not started: %s", esp_err_to_name(r));
   // if ((r = CLOUD_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "MQTT not started: %s", esp_err_to_name(r));
   // if ((r = FCC_DISPLAY_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Screen not started: %s", esp_err_to_name(r));
   // FCC_OTA_CONFIRM_LATER();
    ACTIVITY_LOGF("SYSTEM", "SYSTEM", "FCC started, mode %s", FCC_MODE_NAME());
}

static esp_err_t GET(httpd_req_t *req){

    cJSON *R = cJSON_CreateObject(), 
    *O = cJSON_AddObjectToObject(R, "SYSTEM_CONFIGURATION");
    const bool DEFAULTS = FCC_API_DEFAULTS(req);
    const SAVED_t S = DEFAULTS ? STANDARD : SET;
    cJSON_AddStringToObject(O, "FCC_MODE", MODES[S.MODE]);
    cJSON_AddStringToObject(O, "DISPLAY_TYPE", DISPLAYS[S.DISPLAY]);
    cJSON_AddNumberToObject(O, "DISPLAY_I2C_ADDRESS", S.ADDRESS);
    return FCC_API_SETTINGS(req, R, !DEFAULTS && NVS_SAVED("SYS_NVS", "FCC_SYSTEM"));
}

static esp_err_t APPLY(const FCC_CHANGE_t *C, char *MSG, size_t N){

    cJSON *R = cJSON_Parse(C->BODY), *O = cJSON_GetObjectItem(R, "SYSTEM_CONFIGURATION");
    SAVED_t S = SET;
    esp_err_t r = ESP_ERR_INVALID_ARG;
    JSON_WHY_t WHY;
    int MODE = S.MODE, DISPLAY = S.DISPLAY, ADDRESS = 0;
    bool OK = JSON_FIELD_CHOICE(O, "FCC_MODE", MODES, FCC_MODE_COUNT, &MODE, &WHY) && JSON_FIELD_CHOICE(O, "DISPLAY_TYPE", DISPLAYS, FCC_DISPLAY_COUNT, &DISPLAY, &WHY);
    ADDRESS = DISPLAY == S.DISPLAY ? S.ADDRESS : DISPLAY == FCC_DISPLAY_OLED ? 0x3C : 0x27;           // the usual address of this screen
    OK = OK && JSON_FIELD_INT(O, "DISPLAY_I2C_ADDRESS", 0, 119, false, &ADDRESS, &WHY);
    if (!cJSON_IsObject(O)) strlcpy(MSG, R ? "SYSTEM_CONFIGURATION IS MISSING" : "THE REQUEST IS NOT VALID JSON", N);
    else if (!OK) strlcpy(MSG, WHY.TEXT, N);
    else if (!ADDRESS_OK(DISPLAY, ADDRESS)) strlcpy(MSG, DISPLAY == FCC_DISPLAY_OLED ? "DISPLAY_I2C_ADDRESS MUST BE 60 OR 61 FOR THE OLED" : "DISPLAY_I2C_ADDRESS MUST BE 33 TO 39 OR 56 TO 63 FOR THE LCD", N);
    else {
        S.MODE = MODE; S.DISPLAY = DISPLAY; S.ADDRESS = ADDRESS;
        bool SCREEN = S.DISPLAY != SET.DISPLAY || S.ADDRESS != SET.ADDRESS;
        if (S.MODE == FCC_MODE_ONLY_ATG && SET.MODE != FCC_MODE_ONLY_ATG && DISPENSER_ANY_SALE_RUNNING()){ strlcpy(MSG, "A SALE IS RUNNING", N); r = ESP_ERR_INVALID_STATE; }
        else if ((r = STORE_BLOB_TO_NVS("SYS_NVS", "FCC_SYSTEM", &S, sizeof(S))) == ESP_OK){
            SET = S;
            strlcpy(MSG, SCREEN ? "SAVED. THE SCREEN CHANGES AFTER A RESTART" : "SAVED", N);
        }
    }
    cJSON_Delete(R);
    return r;
}

/* ==================== about this device ==================== */
static esp_err_t ABOUT_GET(httpd_req_t *req){
   
    const esp_app_desc_t *A = esp_app_get_description();
    esp_chip_info_t C;
    uint32_t FLASH = 0;
    SD_CARD_MEMORY_INFO_T SD = {0};
    char T[40];
    esp_chip_info(&C);
    esp_flash_get_size(NULL, &FLASH);
    if (SD_CARD_INITALIZE_SUCCESS_FLAG && SD_CARD_Lock()){ SD_CARD_GET_MEMORY_INFO(&SD); SD_CARD_Unlock(); }
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "ABOUT");
    cJSON_AddStringToObject(O, "FIRMWARE_VERSION", A->version);
    snprintf(T, sizeof(T), "%s %s", A->date, A->time);
    cJSON_AddStringToObject(O, "BUILD_DATE", T);
    cJSON_AddStringToObject(O, "IDF_VERSION", A->idf_ver);
    cJSON_AddStringToObject(O, "CHIP", CONFIG_IDF_TARGET);
    snprintf(T, sizeof(T), "%d.%d", C.revision / 100, C.revision % 100);
    cJSON_AddStringToObject(O, "CHIP_REVISION", T);
    cJSON_AddNumberToObject(O, "CPU_MHZ", esp_rom_get_cpu_ticks_per_us());
    cJSON_AddNumberToObject(O, "FLASH_BYTES", FLASH);
#if CONFIG_SPIRAM
    cJSON_AddNumberToObject(O, "PSRAM_BYTES", esp_psram_is_initialized() ? esp_psram_get_size() : 0);
#else
    cJSON_AddNumberToObject(O, "PSRAM_BYTES", 0);
#endif
    cJSON_AddNumberToObject(O, "HEAP_FREE", heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));      // without PSRAM, this is what runs short
    cJSON_AddNumberToObject(O, "HEAP_MIN_FREE", heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    cJSON_AddNumberToObject(O, "PSRAM_FREE", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    cJSON_AddNumberToObject(O, "SD_TOTAL_MB", (double)(SD.TOTAL_BYTES >> 20));
    cJSON_AddNumberToObject(O, "SD_FREE_MB", (double)(SD.AVAILABLE_BYTES >> 20));
    cJSON_AddStringToObject(O, "MAC_ADDRESS", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(O, "SERIAL_NUMBER", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(O, "RESET_REASON", ACTIVITY_LOG_RESET_REASON());
    return FCC_API_JSON(req, R);
}

/* ==================== whom to call for help ==================== */
typedef struct { char COMPANY[41], PHONE[21], EMAIL[65], WEBSITE[65], HOURS[41]; } CONTACT_t;
static bool CONTACT_LOAD(CONTACT_t *C){ memset(C, 0, sizeof(*C)); return READ_BLOB_TO_NVS("SYS_NVS", "SUPPORT", C, sizeof(*C)) == ESP_OK; }

static esp_err_t CONTACT_GET(httpd_req_t *req){
    CONTACT_t C;
    bool SAVED = CONTACT_LOAD(&C);
    if (!SAVED || FCC_API_DEFAULTS(req)){ memset(&C, 0, sizeof(C)); SAVED = false; }        // the standard values are empty
    cJSON *R = cJSON_CreateObject(), *O = cJSON_AddObjectToObject(R, "SUPPORT_CONTACT");
    cJSON_AddStringToObject(O, "COMPANY", C.COMPANY);
    cJSON_AddStringToObject(O, "PHONE", C.PHONE);
    cJSON_AddStringToObject(O, "EMAIL", C.EMAIL);
    cJSON_AddStringToObject(O, "WEBSITE", C.WEBSITE);
    cJSON_AddStringToObject(O, "HOURS", C.HOURS);
    return FCC_API_SETTINGS(req, R, SAVED);
}

/* A field that is not sent keeps its value, "" clears it. */
static esp_err_t CONTACT_APPLY(const FCC_CHANGE_t *X, char *MSG, size_t N){

    cJSON *R = cJSON_Parse(X->BODY), *O = cJSON_GetObjectItem(R, "SUPPORT_CONTACT");
    CONTACT_t C;
    JSON_WHY_t WHY;
    esp_err_t r = ESP_ERR_INVALID_ARG;
    if (!CONTACT_LOAD(&C)) memset(&C, 0, sizeof(C));
    #define FIELD(K, RULE) JSON_FIELD_RULE(O, #K, C.K, sizeof(C.K), false, RULE, &WHY)
    bool OK = FIELD(COMPANY, RULE_NO_QUOTES) && FIELD(PHONE, RULE_PHONE) && FIELD(EMAIL, RULE_EMAIL) && FIELD(WEBSITE, RULE_NO_QUOTES) && FIELD(HOURS, RULE_NO_QUOTES);
    #undef FIELD
    if (!cJSON_IsObject(O)) strlcpy(MSG, R ? "SUPPORT_CONTACT IS MISSING" : "THE REQUEST IS NOT VALID JSON", N);
    else if (!OK) strlcpy(MSG, WHY.TEXT, N);
    else if (C.WEBSITE[0] && ((strncmp(C.WEBSITE, "https://", 8) != 0 && strncmp(C.WEBSITE, "http://", 7) != 0) || strpbrk(C.WEBSITE, " <>'"))) strlcpy(MSG, "WEBSITE MUST BE AN ADDRESS LIKE https://company.com", N);    // it becomes a link
    else {
        r = STORE_BLOB_TO_NVS("SYS_NVS", "SUPPORT", &C, sizeof(C));
        strlcpy(MSG, r == ESP_OK ? "SUPPORT CONTACT SAVED" : "NOT SAVED IN THE DEVICE MEMORY", N);
    }
    cJSON_Delete(R);
    return r;
}

void FCC_SYSTEM_HTTP_REGISTER(httpd_handle_t server){
    static const FCC_ROUTE_t R[] = {
        {.URI = "/FCC_SYSTEM_CONFIGURATION", .GET = GET, .APPLY = APPLY, .METHODS = FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
        {.URI = "/FCC_ABOUT", .GET = ABOUT_GET},
        {.URI = "/FCC_SUPPORT_CONTACT", .GET = CONTACT_GET, .APPLY = CONTACT_APPLY, .METHODS = FCC_POST | FCC_PUT, .PERMISSION = PERM_SYSTEM_CONFIGURATION},
    };
    FCC_API_REGISTER(server, R, sizeof(R) / sizeof(R[0]));
    // DISPENSER_HTTP_REGISTER(server);
    // DISPENSER_REPORT_HTTP_REGISTER(server);
    // FCC_TANK_HTTP_REGISTER(server);
    // FCC_PAYMENT_HTTP_REGISTER(server);

   // UPDATE_QUEUE_HTTP_REGISTER(server);
    FCC_NETWORK_HTTP_REGISTER(server);
    FCC_OTA_HTTP_REGISTER(server);
    REMOTE_DEBUG_HTTP_REGISTER(server);
}
