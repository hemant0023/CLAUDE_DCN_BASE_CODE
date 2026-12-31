/*
 * COMM_MANAGER.c - see COMM_MANAGER.h
 */
#include "COMM_MANAGER.h"

#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ACTIVITY_LOG.h"
#include "WIFI_CONFIGURATION.h"

static const COMM_DRIVER_t *const LINKS[COMM_TYPE_COUNT] = {[COMM_WIFI] = &COMM_DRIVER_WIFI, [COMM_GSM] = &COMM_DRIVER_GSM, [COMM_LORA] = &COMM_DRIVER_LORA};
static const char *const NAMES[COMM_TYPE_COUNT] = {"NONE", "WIFI", "GSM", "LORA"};
static SemaphoreHandle_t LOCK;
static COMM_STATUS_t ST = {.LINK = {[COMM_WIFI] = {.TEXT = "OFF"}, [COMM_GSM] = {.TEXT = "OFF"}, [COMM_LORA] = {.TEXT = "OFF"}}};
static bool RUNNING[COMM_TYPE_COUNT];              // only the task changes it
static volatile bool RELOAD;

static uint32_t SECONDS(void){ return esp_timer_get_time() / 1000000; }

void COMM_RELOAD(void){ RELOAD = true; }
uint8_t COMM_ACTIVE(void){ return ST.ACTIVE; }
size_t COMM_MAX_DATA(void){ uint8_t A = ST.ACTIVE; return A ? LINKS[A]->MAX_DATA : 0; }

void COMM_STATUS(COMM_STATUS_t *O){
    if (LOCK) xSemaphoreTake(LOCK, portMAX_DELAY);
    *O = ST;
    if (LOCK) xSemaphoreGive(LOCK);
}

void COMM_LINK_STATE(COMM_TYPE_t L, bool CONNECTED, bool IS_ERROR, const char *TEXT){
    if (!LOCK || L == COMM_AUTO || L >= COMM_TYPE_COUNT) return;
    xSemaphoreTake(LOCK, portMAX_DELAY);
    bool CHANGED = ST.LINK[L].CONNECTED != CONNECTED;
    ST.LINK[L].CONNECTED = CONNECTED;
    strlcpy(ST.LINK[L].TEXT, TEXT, sizeof(ST.LINK[L].TEXT));
    if (CONNECTED) ST.LAST_CONNECTED = time(NULL);
    if (IS_ERROR) snprintf(ST.LAST_ERROR, sizeof(ST.LAST_ERROR), "%s: %s", NAMES[L], TEXT);
    uint8_t OLD = ST.ACTIVE;
    ST.ACTIVE = ST.LINK[COMM_WIFI].CONNECTED ? COMM_WIFI : ST.LINK[COMM_GSM].CONNECTED ? COMM_GSM : ST.LINK[COMM_LORA].CONNECTED ? COMM_LORA : 0;
    uint8_t NOW = ST.ACTIVE;
    xSemaphoreGive(LOCK);
    if (CHANGED) ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "MQTT over %s %s: %s", NAMES[L], CONNECTED ? "connected" : "disconnected", TEXT);
    if (NOW != OLD) ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "Messages now go over %s", NAMES[NOW]);
}

bool COMM_PUBLISH(const char *TOPIC, const char *DATA, int QOS, bool RETAIN){
    uint8_t A = ST.ACTIVE;
    if (!A || !TOPIC || !DATA || strlen(DATA) > LINKS[A]->MAX_DATA) return false;
    return LINKS[A]->SEND(TOPIC, DATA, QOS, RETAIN);
}

static void RUN(COMM_TYPE_t L, bool ON){
    if (RUNNING[L] == ON) return;
    if (ON){
        esp_err_t r = LINKS[L]->START();
        if (r != ESP_OK) return;                   // the link has set its status; tried again in the next round
    } else {
        LINKS[L]->STOP();
        COMM_LINK_STATE(L, false, false, "OFF");
    }
    RUNNING[L] = ON;
}

static void TASK(void *arg){
    (void)arg;
    uint32_t WIFI_LOST = SECONDS(), WIFI_BACK = 0;
    for (;;){
        if (RELOAD){ RELOAD = false; RUN(COMM_WIFI, false); RUN(COMM_GSM, false); RUN(COMM_LORA, false); WIFI_LOST = SECONDS(); }
        COMM_SETTINGS_t C; COMM_SETTINGS(&C);
        MQTT_SETTINGS_t M; MQTT_SETTINGS(&M);
        bool UP = ST.LINK[COMM_WIFI].CONNECTED;
        if (UP){ if (!WIFI_BACK) WIFI_BACK = SECONDS(); WIFI_LOST = SECONDS(); } else WIFI_BACK = 0;
        bool WIFI = M.ENABLED && (C.TYPE == COMM_AUTO || C.TYPE == COMM_WIFI) && (RUNNING[COMM_WIFI] || WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG);     // not before the network part runs
        bool GSM = M.ENABLED && C.GSM_ENABLED && (C.TYPE == COMM_GSM || (C.TYPE == COMM_AUTO && (RUNNING[COMM_GSM] ? !UP || SECONDS() - WIFI_BACK < 15 : SECONDS() - WIFI_LOST >= C.FALLBACK_AFTER_S)));
        RUN(COMM_WIFI, WIFI);
        RUN(COMM_GSM, GSM);
        bool LORA = C.LORA_ENABLED && (C.TYPE == COMM_LORA || (C.TYPE == COMM_AUTO && !UP && !ST.LINK[COMM_GSM].CONNECTED && SECONDS() - WIFI_LOST >= C.FALLBACK_AFTER_S));
        RUN(COMM_LORA, LORA);
        for (int i = 0; i < (RUNNING[COMM_WIFI] == WIFI && RUNNING[COMM_GSM] == GSM && RUNNING[COMM_LORA] == LORA ? 5 : 50) && !RELOAD; i++) vTaskDelay(pdMS_TO_TICKS(200));
    }
}

esp_err_t COMM_START(void){
    if (LOCK) return ESP_OK;
    LOCK = xSemaphoreCreateMutex();
    if (!LOCK) return ESP_ERR_NO_MEM;
    return xTaskCreate(TASK, "COMM", 6144, NULL, tskIDLE_PRIORITY + 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
