/*
 * COMM_MANAGER.c - see COMM_MANAGER.h
 */
#include "COMM_MANAGER.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ACTIVITY_LOG.h"
#include "COMM_GSM.h"
#include "ETHERNET_CONFIGURATION.h"
#include "WIFI_CONFIGURATION.h"

#define STABLE_S 15 // the better way must work this long before the other one is switched off
#define LOCK_MS 1000

static const char *TAG = "COMM";
static const COMM_DRIVER_t *const LINKS[COMM_TYPE_COUNT] = {
    [COMM_WIFI] = &COMM_DRIVER_WIFI,
    [COMM_GSM] = &COMM_DRIVER_GSM,
    [COMM_LORA] = &COMM_DRIVER_LORA,
    [COMM_ETHERNET] = &COMM_DRIVER_ETHERNET,
};
static const char *const NAMES[COMM_TYPE_COUNT] = {"NONE", "WIFI", "GSM", "LORA", "ETHERNET"};
static const uint8_t ORDER[] = {COMM_ETHERNET, COMM_WIFI, COMM_GSM, COMM_LORA}; // the best one first
#define WAYS (int)(sizeof(ORDER) / sizeof(ORDER[0]))

static SemaphoreHandle_t LOCK;
static COMM_STATUS_t ST = {
    .LINK = {[COMM_WIFI] = {.TEXT = "OFF"},
             [COMM_GSM] = {.TEXT = "OFF"},
             [COMM_LORA] = {.TEXT = "OFF"},
             [COMM_ETHERNET] = {.TEXT = "OFF"}},
};
/* Only the task uses these. */
static bool RUNNING[COMM_TYPE_COUNT];
static uint32_t UP_SINCE[COMM_TYPE_COUNT]; // 0: not connected
static uint32_t LOST_SINCE[WAYS];          // [i]: since when none of the ways before i is connected
static volatile bool RELOAD;

static uint32_t SECONDS(void) {
    return esp_timer_get_time() / 1000000 + 1; // never 0
}

void COMM_RELOAD(void) {
    RELOAD = true;
}

uint8_t COMM_ACTIVE(void) {
    return ST.ACTIVE;
}

const char *COMM_NAME(uint8_t LINK) {
    return LINK < COMM_TYPE_COUNT ? NAMES[LINK] : "";
}

size_t COMM_MAX_DATA(void) {
    uint8_t A = ST.ACTIVE;
    return A ? LINKS[A]->MAX_DATA : 0;
}

void COMM_STATUS(COMM_STATUS_t *O) {
    bool MINE = LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_MS)) == pdTRUE;
    *O = ST;
    if (MINE) {
        xSemaphoreGive(LOCK);
    }
}

void COMM_LINK_STATE(COMM_TYPE_t L, bool CONNECTED, bool IS_ERROR, const char *TEXT) {
    if (LOCK == NULL || L == COMM_AUTO || L >= COMM_TYPE_COUNT) {
        return;
    }
    if (xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_MS)) != pdTRUE) {
        ESP_LOGE(TAG, "%s: state not saved, the lock is busy", NAMES[L]);
        return;
    }
    bool CHANGED = ST.LINK[L].CONNECTED != CONNECTED;
    ST.LINK[L].CONNECTED = CONNECTED;
    strlcpy(ST.LINK[L].TEXT, TEXT, sizeof(ST.LINK[L].TEXT));
    if (CONNECTED) {
        ST.LAST_CONNECTED = time(NULL);
    }
    if (IS_ERROR) {
        snprintf(ST.LAST_ERROR, sizeof(ST.LAST_ERROR), "%s: %s", NAMES[L], TEXT);
    }
    uint8_t OLD = ST.ACTIVE, NOW = 0;
    for (int i = WAYS - 1; i >= 0; i--) {
        NOW = ST.LINK[ORDER[i]].CONNECTED ? ORDER[i] : NOW;
    }
    ST.ACTIVE = NOW;
    xSemaphoreGive(LOCK);
    if (CHANGED) {
        ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "MQTT over %s %s: %s", NAMES[L],
                      CONNECTED ? "connected" : "disconnected", TEXT);
    }
    if (NOW != OLD) {
        ACTIVITY_LOGF("NETWORK_CHANGE", "SYSTEM", "Messages now go over %s", NAMES[NOW]);
    }
}

bool COMM_PUBLISH(const char *TOPIC, const char *DATA, int QOS, bool RETAIN) {
    uint8_t A = ST.ACTIVE;
    if (A == 0 || TOPIC == NULL || DATA == NULL || strlen(DATA) > LINKS[A]->MAX_DATA) {
        return false;
    }
    return LINKS[A]->SEND(TOPIC, DATA, QOS, RETAIN);
}

bool COMM_PUBLISH_SURE(const char *TOPIC, const char *DATA, bool RETAIN) {
    uint8_t A = ST.ACTIVE;
    if (A == 0 || LINKS[A]->SEND_SURE == NULL || strlen(DATA) > LINKS[A]->MAX_DATA) {
        return false;
    }
    return LINKS[A]->SEND_SURE(TOPIC, DATA, RETAIN);
}

/* ==================== the choice ==================== */
static void RUN(COMM_TYPE_t L, bool ON) {
    if (RUNNING[L] == ON) {
        return;
    }
    if (ON) {
        if (LINKS[L]->START() != ESP_OK) {
            return; // the link has set its status; tried again in the next round
        }
    } else {
        LINKS[L]->STOP();
        COMM_LINK_STATE(L, false, false, "OFF");
    }
    RUNNING[L] = ON;
}

static bool HAS_NETWORK(COMM_TYPE_t L) {
    ETHERNET_STATE_t E;
    if (L == COMM_ETHERNET) {
        ETHERNET_STATE_GET(&E);
        return E.CONNECTED;
    }
    return L != COMM_WIFI || WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG; // GSM and LoRa bring their own
}

static bool ALLOWED(COMM_TYPE_t L, const COMM_SETTINGS_t *C, bool MQTT_ON) {
    bool CHOSEN = C->TYPE == COMM_AUTO || C->TYPE == L;
    switch (L) {
    case COMM_ETHERNET:
        return MQTT_ON && (C->TYPE == L || (C->TYPE == COMM_AUTO && C->ETHERNET_IN_AUTO));
    case COMM_WIFI:
        return MQTT_ON && CHOSEN;
    case COMM_GSM:
        return MQTT_ON && CHOSEN && C->GSM_ENABLED;
    case COMM_LORA:
        return CHOSEN && C->LORA_ENABLED;
    default:
        return false;
    }
}

/* Requests without a fixed interface (web service, time, names) go the same way as the messages. */
static void DEFAULT_ROUTE(const COMM_SETTINGS_t *C) {
    bool ETH = HAS_NETWORK(COMM_ETHERNET), WIFI = HAS_NETWORK(COMM_WIFI);
    bool USE_WIFI = WIFI && (!ETH || C->TYPE == COMM_WIFI || (C->TYPE == COMM_AUTO && !C->ETHERNET_IN_AUTO) ||
                             ST.ACTIVE == COMM_WIFI);
    esp_netif_t *N = USE_WIFI ? esp_netif_get_handle_from_ifkey("WIFI_STA_DEF")
                     : ETH    ? esp_netif_get_handle_from_ifkey("ETH_DEF")
                              : NULL;
    /* Never NULL: that stops the program in ESP-IDF 5.3.1. Without a network the old one stays. */
    if (N != NULL && N != esp_netif_get_default_netif()) {
        esp_err_t r = esp_netif_set_default_netif(N);
        ESP_LOGI(TAG, "default network %s: %s", USE_WIFI ? "WIFI" : "ETHERNET", esp_err_to_name(r));
    }
}

/* One round. true: everything runs as it should. */
static bool CHOOSE(void) {
    COMM_SETTINGS_t C;
    MQTT_SETTINGS_t M;
    bool WANT[WAYS], BETTER_STABLE = false, BETTER_THERE = false, GOOD = true;
    const uint32_t NOW = SECONDS();
    COMM_SETTINGS(&C);
    MQTT_SETTINGS(&M);
    for (int i = 0; i < WAYS; i++) {
        COMM_TYPE_t L = ORDER[i];
        bool OK = ALLOWED(L, &C, M.ENABLED), COSTS = L == COMM_GSM || L == COMM_LORA;
        UP_SINCE[L] = !ST.LINK[L].CONNECTED ? 0 : UP_SINCE[L] != 0 ? UP_SINCE[L] : NOW;
        WANT[i] = OK && HAS_NETWORK(L);
        /* A better way exists, or this one costs money or air time: wait. A single chosen way starts at once. */
        if (WANT[i] && C.TYPE == COMM_AUTO && (BETTER_THERE || COSTS)) {
            WANT[i] = !BETTER_STABLE && (RUNNING[L] || NOW - LOST_SINCE[i] >= C.FALLBACK_AFTER_S);
        }
        BETTER_THERE |= OK && HAS_NETWORK(L);
        BETTER_STABLE |= UP_SINCE[L] != 0 && NOW - UP_SINCE[L] >= STABLE_S;
        for (int k = i + 1; k < WAYS && UP_SINCE[L] != 0; k++) {
            LOST_SINCE[k] = NOW;
        }
    }
    memset(&C.GSM_SECRET, 0, sizeof(C.GSM_SECRET));
    memset(&M, 0, sizeof(M));
    for (int i = 0; i < WAYS; i++) {
        RUN(ORDER[i], WANT[i]);
        GOOD &= RUNNING[ORDER[i]] == WANT[i];
    }
    DEFAULT_ROUTE(&C);
    return GOOD;
}

static void TASK(void *arg) {
    (void)arg;
    for (int i = 0; i < WAYS; i++) {
        LOST_SINCE[i] = SECONDS();
    }
    for (;;) {
        if (RELOAD) {
            RELOAD = false;
            GSM_RELOAD();
            for (int i = 0; i < WAYS; i++) {
                RUN(ORDER[i], false);
                LOST_SINCE[i] = SECONDS();
            }
        }
        int WAIT = CHOOSE() ? 5 : 50;
        for (int i = 0; i < WAIT && !RELOAD; i++) {
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }
}

esp_err_t COMM_START(void) {
    if (LOCK != NULL) {
        return ESP_OK;
    }
    LOCK = xSemaphoreCreateMutex();
    if (LOCK == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t r = GSM_START(); // without it the other ways still work
    if (r != ESP_OK) {
        ESP_LOGE(TAG, "GSM not started: %s", esp_err_to_name(r));
    }
    return xTaskCreate(TASK, "COMM", 6144, NULL, tskIDLE_PRIORITY + 3, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
