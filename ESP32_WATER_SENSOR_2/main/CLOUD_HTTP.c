/*
 * CLOUD_HTTP.c - see CLOUD_HTTP.h
 */
#include "CLOUD_HTTP.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "CLOUD_ROUTER.h"
#include "FCC_NETWORK.h"
#include "FCC_SYSTEM.h"
#include "FCC_TANK_MANAGER.h"
#include "WIFI_CONFIGURATION.h"

static SemaphoreHandle_t LOCK;
static CLOUD_HTTP_STATUS_t ST = {.TEXT = "OFF"};

void CLOUD_HTTP_STATUS(CLOUD_HTTP_STATUS_t *O){ if (LOCK) xSemaphoreTake(LOCK, portMAX_DELAY); *O = ST; if (LOCK) xSemaphoreGive(LOCK); }

static void SET(const char *TEXT, const char *ERROR_TEXT){
    xSemaphoreTake(LOCK, portMAX_DELAY);
    bool NEW = strcmp(ST.TEXT, TEXT) != 0;
    strlcpy(ST.TEXT, TEXT, sizeof(ST.TEXT));
    if (ERROR_TEXT) strlcpy(ST.LAST_ERROR, ERROR_TEXT, sizeof(ST.LAST_ERROR)); else if (strcmp(TEXT, "OK") == 0) ST.LAST_SYNC = time(NULL);
    xSemaphoreGive(LOCK);
    if (NEW) ACTIVITY_LOGF(ERROR_TEXT ? "ERROR" : "NETWORK_CHANGE", "SYSTEM", "Web service: %s %s", TEXT, ERROR_TEXT ? ERROR_TEXT : "");
}

static char *BODY(void){
    cJSON *O = CLOUD_HEADER(), *D = CLOUD_DISPENSER_LIVE(), *A;
    if (D) cJSON_AddItemToObject(O, "DISPENSER", D);
    A = cJSON_AddArrayToObject(O, "TANKS");
    FCC_TANK_VIEW_t *V = malloc(sizeof(*V));
    for (int i = 0; V && FCC_HAS_ATG() && FCC_TANK_VIEW(i, V); i++) cJSON_AddItemToArray(A, FCC_TANK_LIVE_ITEM(V));
    free(V);
    char *T = cJSON_PrintUnformatted(O);
    cJSON_Delete(O);
    return T;
}

/* NULL when the server took it. */
static const char *SEND(const HTTP_SETTINGS_t *S, const char *DATA, char *WHY, size_t N){
    
    bool TLS = strncmp(S->SERVER_URL, "https://", 8) == 0;
    char *CA = TLS ? FCC_CERT_LOAD(CERT_HTTP_CA) : NULL, *CERT = TLS ? FCC_CERT_LOAD(CERT_HTTP_CLIENT) : NULL, *KEY = TLS ? FCC_CERT_LOAD(CERT_HTTP_KEY) : NULL;
    char *TOKEN = NULL;
    esp_http_client_config_t C = {.url = S->SERVER_URL, .method = strcmp(S->METHOD, "PUT") == 0 ? HTTP_METHOD_PUT : HTTP_METHOD_POST, .timeout_ms = S->TIMEOUT_MS, .buffer_size_tx = 1024,
        .disable_auto_redirect = true, .cert_pem = CA, .crt_bundle_attach = TLS && !CA ? esp_crt_bundle_attach : NULL,
        .skip_cert_common_name_check = !S->VERIFY_SERVER};                       // only the name; the certificate must still fit
    if (CERT && KEY){ C.client_cert_pem = CERT; C.client_key_pem = KEY; }
    if (S->AUTH_TYPE == 1){ C.auth_type = HTTP_AUTH_TYPE_BASIC; C.username = S->USER_NAME; C.password = S->SECRET; }
    const char *BAD = WHY;
    esp_http_client_handle_t H = esp_http_client_init(&C);
    if (!H) strlcpy(WHY, "ADDRESS NOT VALID OR NO MEMORY", N);
    else {
        esp_http_client_set_header(H, "Content-Type", "application/json");
        if (S->AUTH_TYPE == 2 && asprintf(&TOKEN, "Bearer %s", S->SECRET) > 0) esp_http_client_set_header(H, "Authorization", TOKEN);
        esp_http_client_set_post_field(H, DATA, strlen(DATA));
        esp_err_t r = esp_http_client_perform(H);
        int CODE = esp_http_client_get_status_code(H);
        if (r != ESP_OK) snprintf(WHY, N, "%s", esp_err_to_name(r));
        else if (CODE < 200 || CODE > 299) snprintf(WHY, N, "SERVER ANSWERED %d", CODE);
        else BAD = NULL;
        esp_http_client_cleanup(H);
    }
    free(TOKEN); free(CA); free(CERT); free(KEY);
    return BAD;
}

static void TASK(void *arg){
    (void)arg;
    uint32_t LAST = 0;
    bool FIRST = true;
    HTTP_SETTINGS_t *S = malloc(sizeof(*S));
    for (;;){
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (!S){ S = malloc(sizeof(*S)); continue; }
        HTTP_SETTINGS(S);
        uint32_t NOW = esp_timer_get_time() / 1000000;
        if (!S->ENABLED){ SET("OFF", NULL); FIRST = true; continue; }
        if (!FIRST && NOW - LAST < S->SYNC_INTERVAL_S) continue;
        if (!WIFI_CREDENTIAL.WIFI_CONNECTED_FLAG){ SET("NO WIFI", NULL); continue; }
        FIRST = false; LAST = NOW;
        char WHY[80] = "NOT ENOUGH MEMORY", *D = BODY();
        const char *BAD = WHY;
        for (int i = 0; D && BAD && i <= S->MAX_RETRY; i++){ if (i) vTaskDelay(pdMS_TO_TICKS(2000)); BAD = SEND(S, D, WHY, sizeof(WHY)); }
        free(D);
        if (BAD) SET("ERROR", BAD); else SET("OK", NULL);
    }
}

esp_err_t CLOUD_HTTP_START(void){
    if (LOCK) return ESP_OK;
    LOCK = xSemaphoreCreateMutex();
    if (!LOCK) return ESP_ERR_NO_MEM;
    return xTaskCreate(TASK, "CLOUD_HTTP", 8192, NULL, tskIDLE_PRIORITY + 2, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
