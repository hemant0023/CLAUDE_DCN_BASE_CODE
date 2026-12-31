/*
 * FCC_SYSTEM.c - see FCC_SYSTEM.h
 */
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
#include <esp_timer.h>
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "ALARMS.h"
#include "BATCH.h"
#include "CLOUD_ROUTER.h"
#include "COMM_GSM.h"
#include "COMM_MANAGER.h"
#include "DCN_API.h"
#include "ETHERNET_CONFIGURATION.h"
#include "FCC_NETWORK.h"
#include "FCC_OTA.h"
#include "MODBUS_CONFIGURATION.h"
#include "REMOTE_DEBUG.h"
#include "DCN_CONFIGURATION.h"
#include "RTC_CONFIGURATION.h"
#include "SD_CARD.h"
#include "SETTINGS_BACKUP.h"
#include "SETTINGS_TABLE.h"
#include "UART_CONFIGURATION.h"
#include "WIFI_CONFIGURATION.h"
#include "UPDATE_QUEUE.h"
#include "APP_DEVICE.h"
#include "BATCH.h"
#include "DATA_LOG.h"
#include "PID_CONTROLLER.h"
#include "IO_PINS.h"
#include "LOGIC.h"
#include "PUMP_CONTROL.h"
#include "SETUP_MENU.h"
#include "SYSTEM_STATUS.h"

FCC_DISPLAY_TYPE_t FCC_DISPLAY_TYPE(uint8_t *I2C_ADDRESS) {
    DISPLAY_SET_t S;
    SETTINGS_GET(SET_DISPLAY, &S);
    if (I2C_ADDRESS != NULL) {
        *I2C_ADDRESS = S.DISPLAY_I2C_ADDRESS;
    }
    return S.DISPLAY_TYPE;
}

void FCC_SYSTEM_START(void){
    esp_err_t r;
    /* CHANGE 2026-12-28: dispenser, tank and payment parts removed, RS485 and Modbus start here.
     * REASON: DISPENSER_FCC_START started the port before. */
    if ((r = UART_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Serial ports not started: %s", esp_err_to_name(r));
    }
    if ((r = UPDATE_QUEUE_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Update list not started: %s", esp_err_to_name(r));
    if ((r = DEVICES_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Devices not started: %s", esp_err_to_name(r));
    }
    if ((r = CLOUD_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "MQTT not started: %s", esp_err_to_name(r));
    if ((r = FCC_DISPLAY_START()) != ESP_OK) ACTIVITY_LOGF("ERROR", "SYSTEM", "Screen not started: %s", esp_err_to_name(r));
    if ((r = ALARMS_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Alarms not started: %s", esp_err_to_name(r));
    }
    if ((r = PUMP_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Water controller not started: %s", esp_err_to_name(r));
    }
    if ((r = IO_PINS_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Input and output pins not started: %s", esp_err_to_name(r));
    }
    if ((r = LOGIC_START()) != ESP_OK) { // after the devices and the pins
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Logic programs not started: %s", esp_err_to_name(r));
    }
    if ((r = PID_PROFILES_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "PID profiles not started: %s", esp_err_to_name(r));
    }
    if ((r = BATCH_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Batches not started: %s", esp_err_to_name(r));
    }
    if ((r = DATA_LOG_START()) != ESP_OK) { // after the server part, it sends there
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Data log not started: %s", esp_err_to_name(r));
    }
    if ((r = SYSTEM_STATUS_START()) != ESP_OK) {
        ACTIVITY_LOGF("ERROR", "SYSTEM", "Load of the processor is not measured: %s", esp_err_to_name(r));
    }
    FCC_OTA_CONFIRM_LATER();
    ACTIVITY_LOG("SYSTEM", "SYSTEM", "All parts started");
}

/* ==================== about this device ==================== */
/* CHANGE 2026-12-30: all that the top bar shows is in this one answer.
 * REASON: Czarai: the pages asked /about and /communication every 10 s. Now this is read after the login and rarely. */
static cJSON *BAR_JSON(void) {
    cJSON *O = cJSON_CreateObject();
    COMM_STATUS_t C;
    GSM_STATE_t G;
    ETHERNET_STATE_t E;
    COMM_STATUS(&C);
    GSM_STATE_GET(&G);
    ETHERNET_STATE_GET(&E);
    const char *NET = E.CONNECTED ? "ETHERNET" : WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG ? "WIFI" : G.REGISTERED ? "GSM" : "";
    int PERCENT = NET[0] == 'W' ? WIFI_CREDENTIAL.RSSI_PER : NET[0] == 'G' ? (G.SIGNAL_DBM + 113) * 100 / 62 : -1;
    cJSON_AddStringToObject(O, "NETWORK", NET);
    cJSON_AddItemToObject(O, "SIGNAL_PERCENT", PERCENT < 0 ? cJSON_CreateNull() : cJSON_CreateNumber(PERCENT));
    cJSON_AddBoolToObject(O, "MQTT", C.ACTIVE != COMM_AUTO);
    cJSON_AddNumberToObject(O, "ALARMS", ALARMS_ACTIVE_COUNT());
    cJSON_AddNumberToObject(O, "BATCHES", BATCHES_COUNT_NOW());
    cJSON_AddStringToObject(O, "UPDATE", FCC_OTA_NEWER());
    return O;
}

static esp_err_t ABOUT_GET(httpd_req_t *req){
    const esp_app_desc_t *A = esp_app_get_description();
    esp_chip_info_t C;
    uint32_t FLASH = 0;
    SD_CARD_STATE_t SD;
    char T[40];
    esp_chip_info(&C);
    esp_flash_get_size(NULL, &FLASH);
    SD_CARD_STATE(&SD);
    cJSON *O = cJSON_CreateObject();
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
    cJSON_AddStringToObject(O, "SD_STATUS", SD_CARD_CONDITION_NAME(SD.CONDITION));
    cJSON_AddNumberToObject(O, "SD_TOTAL_MB", (double)(SD.TOTAL_BYTES >> 20));
    cJSON_AddNumberToObject(O, "SD_FREE_MB", (double)(SD.FREE_BYTES >> 20));
    cJSON_AddStringToObject(O, "MAC_ADDRESS", NVS_STORAGE.ESP32_MAC_ADDRESS_STR);
    cJSON_AddStringToObject(O, "SERIAL_NUMBER", NVS_STORAGE.SERIAL_NUMBER_STRING);
    cJSON_AddStringToObject(O, "RESET_REASON", ACTIVITY_LOG_RESET_REASON());
    cJSON_AddNumberToObject(O, "UPTIME_S", (double)(esp_timer_get_time() / 1000000));
    /* CHANGE 2026-12-29: name and time of the device.
     * REASON: only the home page has the live connection, the other pages count the clock on from here. */
    cJSON_AddStringToObject(O, "DEVICE_NAME", DEVICE_LOGGER.AUTOMATION_DEVICE_NAME);
    cJSON_AddStringToObject(O, "DATE_TIME", DATE_TIME_STR);
    cJSON_AddItemToObject(O, "OPERATIONS", DEVICES_OPERATIONS_JSON());
    cJSON_AddItemToObject(O, "BAR", BAR_JSON());
    DEVICE_SET_t S;
    char LABEL[LABEL_LEN + 1];
    SETTINGS_GET(SET_DEVICE, &S);
    SETUP_MENU_LABEL(S.OPERATION, LABEL, sizeof(LABEL));
    cJSON_AddStringToObject(O, "OPERATION", S.OPERATION);
    cJSON_AddBoolToObject(O, "TOGETHER", SETUP_MENU_TOGETHER(S.OPERATION) || SETUP_MENU_HOST(S.OPERATION)); // it works with others, see SETUP_MENU.h
    cJSON_AddStringToObject(O, "OPERATION_LABEL", LABEL);
    cJSON_AddNumberToObject(O, "RS485_PORTS", RS485_PORT_COUNT); // set in BOARD_CONFIG.h
    return DCN_API_DATA(req, O);
}

void FCC_SYSTEM_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/about", .PLACE = "ABOUT", .GET = ABOUT_GET, .ACCESS = ACCESS_LOGIN},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
    UPDATE_QUEUE_HTTP_REGISTER();
    FCC_NETWORK_HTTP_REGISTER();
    FCC_OTA_HTTP_REGISTER();
    SETTINGS_BACKUP_HTTP_REGISTER();
    ALARMS_HTTP_REGISTER();
    REMOTE_DEBUG_HTTP_REGISTER();
    UART_HTTP_REGISTER();
    MODBUS_HTTP_REGISTER();
    SYSTEM_STATUS_HTTP_REGISTER();
}
