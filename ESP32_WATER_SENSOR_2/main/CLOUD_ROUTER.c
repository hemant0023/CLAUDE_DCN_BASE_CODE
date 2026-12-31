/*
 * CLOUD_ROUTER.c - see CLOUD_ROUTER.h
 */
#include "CLOUD_ROUTER.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <esp_event.h>
#include <esp_log.h>
#include <esp_mac.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "CLOUD_HTTP.h"
#include "COMM_MANAGER.h"
#include "CUSTUM_EVENT.h"
#include "CUSTUM_NVS_CONFIGURATION.h"
#include "DISPENSER_DRIVER.h"
#include "DISPENSER_FCC.h"
#include "FCC_SYSTEM.h"
#include "FCC_TANK_MANAGER.h"

#define JOBS        6
#define IDS         16
#define JOB_TIMEOUT_S 300                 // waiting for the end of a sale
static const char *TAG = "CLOUD";

typedef struct { char *TOPIC, *DATA; bool RETAINED; } MSG_t;
typedef enum { S_NONE, S_PROCESSING, S_SUCCESS, S_FAILED, S_TIMEOUT } STATE_t;
static const char *const STATE_NAMES[] = {"", "PROCESSING", "SUCCESS", "FAILED", "TIMEOUT"};
typedef struct { char ID[41]; uint8_t STATE; } SEEN_t;
typedef struct {
    bool     USED;
    char     ID[41], PRODUCT[25], NAME[25];
    uint32_t RATE;                        // hundredths
    uint16_t MASK, DONE, BAD;             // bit display*4+nozzle: asked for, confirmed, refused
    uint32_t START, NEXT;
} JOB_t;

static QueueHandle_t QUEUE;
static SEEN_t SEEN[IDS];                  // kept in flash, so a repeated command is not run again after a restart
static int SEEN_NEXT;
static JOB_t JOB[JOBS];
static uint32_t NOW(void){ return esp_timer_get_time() / 1000000; }

static const char *MAC(void){
    static char T[18];
    uint8_t M[6];
    if (!T[0] && esp_read_mac(M, ESP_MAC_WIFI_STA) == ESP_OK) snprintf(T, sizeof(T), "%02x:%02x:%02x:%02x:%02x:%02x", M[0], M[1], M[2], M[3], M[4], M[5]);
    return T;
}
static void BASE(char B[40]){ MQTT_SETTINGS_t S; MQTT_SETTINGS(&S); strlcpy(B, S.BASE_TOPIC, 40); }

bool CLOUD_TOPIC(int I, char *OUT, size_t N){
    char B[40];
    BASE(B);
    switch (I){
        case 0: snprintf(OUT, N, "%s/dcn_all/+/set-price", B); return true;
        case 1: snprintf(OUT, N, "%s/%s/dcn_all/+/set-price", B, MAC()); return true;
        case 2: snprintf(OUT, N, "%s/%s/+/+/+/+/set-price", B, MAC()); return true;
        case 3: snprintf(OUT, N, "%s/%s/+/+/+/+/get-price", B, MAC()); return true;
        case 4: snprintf(OUT, N, "%s/%s/atg/+/set-config", B, MAC()); return true;
        case 5: snprintf(OUT, N, "%s/%s/atg/+/get-config", B, MAC()); return true;
        case 6: snprintf(OUT, N, "%s/pts_ack/%s", B, MAC()); return true;             // existing topic; which side sends is not defined, so it is only logged
        case 7: snprintf(OUT, N, "topic/sbc-alive"); return true;                     // local server asks for the device information
        default: return false;
    }
}

void CLOUD_MESSAGE(const char *TOPIC, const char *DATA, bool RETAINED){
    MSG_t M = {.TOPIC = strdup(TOPIC), .DATA = strdup(DATA), .RETAINED = RETAINED};
    if (QUEUE && M.TOPIC && M.DATA && xQueueSend(QUEUE, &M, 0) == pdTRUE) return;
    free(M.TOPIC); free(M.DATA);
    ACTIVITY_LOG("ERROR", "MQTT", "Command lost: too many at once");
}

/* ==================== answers ==================== */
cJSON *CLOUD_HEADER(void){
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "dcn_mac", MAC());
    cJSON_AddNumberToObject(O, "time", (double)time(NULL));
    return O;
}

static bool SEND(const char *TOPIC, const cJSON *O, int QOS, bool RETAIN){
    char *T = cJSON_PrintUnformatted(O);
    bool OK = T && COMM_PUBLISH(TOPIC, T, QOS, RETAIN);
    free(T);
    return OK;
}

/* EXTRA is deleted. */
static void ACK(const char *ID, const char *STATUS, const char *TEXT, cJSON *EXTRA){
    char B[40], T[100];
    BASE(B);
    int n = snprintf(T, sizeof(T), "%s/pts_ack/", B);
    for (const char *P = ID; *P && n < (int)sizeof(T) - 1; P++) T[n++] = tolower((uint8_t)*P);
    T[n] = '\0';
    cJSON *O = CLOUD_HEADER();
    cJSON_AddStringToObject(O, "message_id", ID);
    cJSON_AddStringToObject(O, "status", STATUS);
    if (TEXT && TEXT[0]) cJSON_AddStringToObject(O, "message", TEXT);
    for (cJSON *C = EXTRA ? EXTRA->child : NULL, *NEXT; C; C = NEXT){ NEXT = C->next; cJSON_DetachItemViaPointer(EXTRA, C); cJSON_AddItemToObject(O, C->string, C); }
    cJSON_Delete(EXTRA);
    bool OK = SEND(T, O, 1, false);
    if (!OK && cJSON_GetObjectItem(O, "nozzles")){ cJSON_DeleteItemFromObject(O, "nozzles"); OK = SEND(T, O, 1, false); }      // GSM: 1500 bytes at most
    if (!OK) ESP_LOGW(TAG, "answer %s %s not sent", ID, STATUS);
    cJSON_Delete(O);
}

static SEEN_t *SEEN_FIND(const char *ID){ for (int i = 0; i < IDS; i++) if (SEEN[i].ID[0] && strcmp(SEEN[i].ID, ID) == 0) return &SEEN[i]; return NULL; }
static void SEEN_SET(const char *ID, STATE_t STATE){
    SEEN_t *X = SEEN_FIND(ID);
    if (!X){ X = &SEEN[SEEN_NEXT]; SEEN_NEXT = (SEEN_NEXT + 1) % IDS; }
    strlcpy(X->ID, ID, sizeof(X->ID)); X->STATE = STATE;
    if (STATE != S_PROCESSING) STORE_BLOB_TO_NVS("FCC_NET", "MQTT_IDS", SEEN, sizeof(SEEN));
}

static void FINISH(const char *ID, STATE_t STATE, const char *WHAT, const char *TEXT, cJSON *EXTRA){
    SEEN_SET(ID, STATE);
    ACTIVITY_LOGF(STATE == S_SUCCESS ? "CONFIG_CHANGE" : "ERROR", "MQTT", "%s %s: %s %s", ID, WHAT, STATE_NAMES[STATE], TEXT);
    ACK(ID, STATE_NAMES[STATE], TEXT, EXTRA);
}

/* ==================== prices ==================== */
/* Real price of every nozzle in the job, read back from the dispenser. */
static cJSON *PRICE_RESULT(const JOB_t *J, uint16_t DONE, uint16_t BAD){
    cJSON *X = cJSON_CreateObject(), *A;
    int GOOD = 0, REFUSED = 0, OPEN = 0;
    cJSON_AddStringToObject(X, "product_code", J->PRODUCT);
    cJSON_AddNumberToObject(X, "price", J->RATE / 100.0);
    A = cJSON_AddArrayToObject(X, "nozzles");
    for (int i = 0; i < 16; i++) if (J->MASK & (1 << i)){
        const DISPLAY_INFO *D = &DISPENSER_1.DISPLAY_NO[i / 4];
        const NOZZLE *N = &D->NOZZLE_N[i % 4];
        bool G = DONE & (1 << i), F = BAD & (1 << i);
        GOOD += G; REFUSED += F; OPEN += !G && !F;
        cJSON *O = cJSON_CreateObject();
        cJSON_AddNumberToObject(O, "dispenser", DISPENSER_1.DISPENSER_SERIAL_NUMBER);
        cJSON_AddNumberToObject(O, "pump", D->DISPLAY_POS_ID);
        cJSON_AddStringToObject(O, "side", D->SIDE);
        cJSON_AddNumberToObject(O, "nozzle", N->NOZZLE_POS_ID);
        cJSON_AddStringToObject(O, "status", G ? "SUCCESS" : F ? "FAILED" : "PROCESSING");
        cJSON_AddNumberToObject(O, "price", N->NOZZLE_OLD_PRODUCT_RATE / 100.0);
        cJSON_AddItemToArray(A, O);
    }
    cJSON_AddNumberToObject(X, "nozzles_ok", GOOD);
    cJSON_AddNumberToObject(X, "nozzles_failed", REFUSED);
    cJSON_AddNumberToObject(X, "nozzles_open", OPEN);
    return X;
}

static void JOB_END(JOB_t *J, STATE_t STATE, const char *TEXT, uint16_t DONE, uint16_t BAD){
    char W[60];
    snprintf(W, sizeof(W), "price %s %lu.%02lu", J->NAME, (unsigned long)(J->RATE / 100), (unsigned long)(J->RATE % 100));
    FINISH(J->ID, STATE, W, TEXT, PRICE_RESULT(J, DONE, BAD));
    J->USED = false;
}

static void JOBS_RUN(void){
    for (int i = 0; i < JOBS; i++){
        JOB_t *J = &JOB[i];
        if (!J->USED || NOW() < J->NEXT) continue;
        J->NEXT = NOW() + 3;
        uint16_t DONE = 0, BAD = 0;
        DISPENSER_PRICE_SYNC(J->MASK & ~(J->DONE | J->BAD), &DONE, &BAD);          // a pump that is ready is not asked again while others wait
        DONE = J->DONE |= DONE; BAD = J->BAD |= BAD;
        bool ALL = (DONE | BAD) == J->MASK;
        if (ALL && !BAD) JOB_END(J, S_SUCCESS, "", DONE, BAD);
        else if (ALL) JOB_END(J, S_FAILED, "A NOZZLE REFUSED THE PRICE. THE DEVICE TRIES AGAIN EVERY MINUTE", DONE, BAD);
        else if (NOW() - J->START >= JOB_TIMEOUT_S) JOB_END(J, S_TIMEOUT, "SAVED, BUT A DISPENSER IS STILL BUSY OR OFFLINE. IT CHANGES WHEN IT IS IDLE", DONE, BAD);
    }
}

/*
 * {dispenser}/{pump}/{nozzle} of the topic: serial number, DISPLAY_POS_ID, NOZZLE_POS_ID, or "all".
 * A CZAR pump board has its own POS ID. The one board of other makes is one pump, its nozzle ID tells the side.
 * NULL when fine.
 */
#define EVERY_NOZZLE 0xFFFF
static const char *TARGET(const char *DISP, const char *PUMP, const char *NOZ, uint16_t *NOZZLES){
    *NOZZLES = EVERY_NOZZLE;
    char *E;
    if (!DISP) return NULL;
    if (DISPENSER_1.DISPLAY_COUNT == 0) return "DISPENSER NOT CONNECTED YET";
    if (strtoul(DISP, &E, 10) != DISPENSER_1.DISPENSER_SERIAL_NUMBER || *E) return "DISPENSER NOT FOUND HERE";
    if (strcasecmp(PUMP, "all") == 0) return strcasecmp(NOZ, "all") == 0 ? NULL : "NOZZLE WITHOUT PUMP";
    int POS = strtol(PUMP, &E, 10);
    if (*E || !(*NOZZLES = DISPENSER_POSITION_MASK(POS, -1))) return "PUMP NOT FOUND OR NOT CONNECTED YET";
    if (strcasecmp(NOZ, "all") == 0) return NULL;
    int ID = strtol(NOZ, &E, 10);
    return *E || ID < 0 || !(*NOZZLES = DISPENSER_POSITION_MASK(POS, ID)) ? "NOZZLE NOT FOUND" : NULL;
}

static void SET_PRICE(const char *ID, const cJSON *IN, const char *PRODUCT, const char *DISP, const char *PUMP, const char *NOZ){
    const cJSON *C = cJSON_GetObjectItem(IN, "product_code"), *V = cJSON_GetObjectItem(IN, "price");
    int P = PRODUCT_INDEX_FROM_TEXT(PRODUCT);
    uint16_t NOZZLES = 0;
    double PRICE = cJSON_IsNumber(V) ? V->valuedouble : NAN;
    uint32_t RATE = 0;
    if (cJSON_IsString(V) && !PRICE_TEXT_TO_HUNDREDTHS(V->valuestring, &RATE)) RATE = 0;
    if (cJSON_IsNumber(V) && PRICE > 0 && PRICE < 1000000 && fabs(PRICE * 100 - round(PRICE * 100)) < 1e-4) RATE = (uint32_t)lround(PRICE * 100);
    const char *BAD = NULL;
    if (!FCC_HAS_DISPENSER()) BAD = "THIS DEVICE WORKS WITHOUT DISPENSER";
    else if (!DISPENSER_DRIVER()->SUPPORTED) BAD = "PROTOCOL OF THIS DISPENSER COMPANY IS NOT ADDED YET";
    else if (P < 0) BAD = "PRODUCT NOT FOUND";
    else if (C && (!cJSON_IsString(C) || PRODUCT_INDEX_FROM_TEXT(C->valuestring) != P)) BAD = "PRODUCT IN TOPIC AND MESSAGE DIFFER";
    else if (!RATE) BAD = "PRICE NOT VALID";
    else BAD = TARGET(DISP, PUMP, NOZ, &NOZZLES);
    if (BAD){ FINISH(ID, S_FAILED, "price", BAD, NULL); return; }
    JOB_t J = {.USED = true, .RATE = RATE, .MASK = DISPENSER_PRODUCT_MASK(P, -1, -1) & NOZZLES, .START = NOW()};
    strlcpy(J.ID, ID, sizeof(J.ID)); strlcpy(J.PRODUCT, PRODUCT, sizeof(J.PRODUCT)); strlcpy(J.NAME, DISPENSER_PRODUCT.PRODUCT_INFO[P].PRODUCT_NAME, sizeof(J.NAME));
    /* A newer price for one of these nozzles ends the older command. */
    JOB_t *FREE = NULL;
    for (int i = 0; i < JOBS; i++){
        if (JOB[i].USED && (JOB[i].MASK & J.MASK)) JOB_END(&JOB[i], S_FAILED, "REPLACED BY A NEWER PRICE", 0, 0);
        if (!JOB[i].USED) FREE = &JOB[i];
    }
    if (!FREE){ FINISH(ID, S_FAILED, "price", "TOO MANY PRICE CHANGES WAITING", NULL); return; }
    if (!DISPENSER_LOCK(15000)){ FINISH(ID, S_FAILED, "price", "DISPENSER BUSY", NULL); return; }       // so the reason below is ours
    char WHY[50] = "";
    esp_err_t r = DISPENSER_PRICE_STORE(P, J.MASK, RATE, NOZZLES == EVERY_NOZZLE);
    if (r != ESP_OK) strlcpy(WHY, MODBUS_DU_ERROR_CHECK_STR, sizeof(WHY));
    DISPENSER_UNLOCK();
    if (r != ESP_OK){ FINISH(ID, S_FAILED, "price", WHY, NULL); return; }
    *FREE = J;
    SEEN_SET(ID, S_PROCESSING);
    ACK(ID, "PROCESSING", "", NULL);
}

static void GET_PRICE(const char *ID, const char *PRODUCT, const char *DISP, const char *PUMP, const char *NOZ){
    int P = PRODUCT_INDEX_FROM_TEXT(PRODUCT);
    uint16_t NOZZLES = 0;
    const char *BAD = !FCC_HAS_DISPENSER() ? "THIS DEVICE WORKS WITHOUT DISPENSER" : P < 0 ? "PRODUCT NOT FOUND" : TARGET(DISP, PUMP, NOZ, &NOZZLES);
    JOB_t J = {.MASK = BAD ? 0 : DISPENSER_PRODUCT_MASK(P, -1, -1) & NOZZLES};
    if (!BAD && !J.MASK) BAD = "THIS NOZZLE DOES NOT SELL THIS PRODUCT";
    if (BAD){ ACK(ID, "FAILED", BAD, NULL); return; }
    strlcpy(J.PRODUCT, PRODUCT, sizeof(J.PRODUCT));
    for (int i = 15; i >= 0; i--) if (J.MASK & (1 << i)) J.RATE = DISPENSER_1.DISPLAY_NO[i / 4].NOZZLE_N[i % 4].NOZZLE_OLD_PRODUCT_RATE;
    if (!J.RATE){ ACK(ID, "FAILED", "PRICE NOT READ YET", NULL); return; }
    ACK(ID, "SUCCESS", "", PRICE_RESULT(&J, J.MASK, 0));
}

/* ==================== incoming ==================== */
static void HANDLE(const MSG_t *M){
    char B[40], T[128], *PART[8] = {0}, *SAVE;
    int N = 0;
    if (strcmp(M->TOPIC, "topic/sbc-alive") == 0){ if (main_event_handle) esp_event_post_to(main_event_handle, MAIN_EVENT_BASE, SEND_ESP_DATA, NULL, 0, 0); return; }
    BASE(B);
    size_t L = strlen(B);
    if (strncmp(M->TOPIC, B, L) != 0 || M->TOPIC[L] != '/') return;
    strlcpy(T, M->TOPIC + L + 1, sizeof(T));
    for (char *P = strtok_r(T, "/", &SAVE); P && N < 8; P = strtok_r(NULL, "/", &SAVE)) PART[N++] = P;
    if (N == 2 && strcmp(PART[0], "pts_ack") == 0){ ESP_LOGI(TAG, "pts_ack: %.100s", M->DATA); return; }
    if (M->RETAINED){ ACTIVITY_LOGF("ERROR", "MQTT", "Stored (retained) command ignored: %s", M->TOPIC); return; }
    cJSON *IN = cJSON_Parse(M->DATA);
    const cJSON *I = cJSON_GetObjectItem(IN, "message_id");
    const char *ID = cJSON_IsString(I) ? I->valuestring : "";
    bool OK = ID[0] && strlen(ID) <= 40;
    for (const char *P = ID; *P; P++) if (!isalnum((uint8_t)*P) && !strchr("_-.:", *P)) OK = false;
    if (!OK){ ACTIVITY_LOGF("ERROR", "MQTT", "Command without valid message_id: %s", M->TOPIC); cJSON_Delete(IN); return; }
    const char *CMD = N ? PART[N - 1] : "";
    bool ALL = N == 3 && strcmp(PART[0], "dcn_all") == 0, MINE = N > 1 && strcasecmp(PART[0], MAC()) == 0;
    if (strcmp(CMD, "get-price") == 0 && MINE && N == 6) GET_PRICE(ID, PART[4], PART[1], PART[2], PART[3]);
    else if (strcmp(CMD, "get-config") == 0 && MINE && N == 4){
        cJSON *C = FCC_ATG_CONFIG_JSON(PART[2]), *X = NULL;
        if (C){ X = cJSON_CreateObject(); cJSON_AddItemToObject(X, "config", C); }
        ACK(ID, C ? "SUCCESS" : "FAILED", C ? "" : "PROBE NOT FOUND", X);
    } else if (strncmp(CMD, "set-", 4) == 0 && (ALL || MINE)){
        SEEN_t *OLD = SEEN_FIND(ID);
        if (OLD && OLD->STATE != S_NONE && OLD->STATE != S_TIMEOUT) ACK(ID, STATE_NAMES[OLD->STATE], "ALREADY RECEIVED", NULL);        // delivered twice: not run again
        else {
            ACK(ID, "RECEIVED", "", NULL);
            if (strcmp(CMD, "set-price") == 0 && ALL) SET_PRICE(ID, IN, PART[1], NULL, NULL, NULL);
            else if (strcmp(CMD, "set-price") == 0 && N == 4 && strcmp(PART[1], "dcn_all") == 0) SET_PRICE(ID, IN, PART[2], NULL, NULL, NULL);
            else if (strcmp(CMD, "set-price") == 0 && N == 6) SET_PRICE(ID, IN, PART[4], PART[1], PART[2], PART[3]);
            else if (strcmp(CMD, "set-config") == 0 && N == 4 && strcmp(PART[1], "atg") == 0){
                char MSG[120] = "";
                const cJSON *C = cJSON_GetObjectItem(IN, "config");
                esp_err_t r = FCC_ATG_CONFIG_SET(PART[2], C ? C : IN, MSG, sizeof(MSG));
                FINISH(ID, r == ESP_OK ? S_SUCCESS : S_FAILED, "probe configuration", MSG[0] ? MSG : esp_err_to_name(r), NULL);
            } else FINISH(ID, S_FAILED, "command", "TOPIC NOT KNOWN", NULL);
        }
    }
    cJSON_Delete(IN);
}

/* ==================== live data ==================== */
cJSON *CLOUD_DISPENSER_LIVE(void){
    if (!FCC_HAS_DISPENSER() || !DISPENSER_1.DISPLAY_COUNT) return NULL;
    char *T = DISPENSER_LIVE_JSON();
    cJSON *O = T ? cJSON_Parse(T) : NULL;
    free(T);
    return O;
}

/* Sends one part of the live data: the general values and one display, or one nozzle of it. */
static void LIVE_PART(const char *TOPIC, const cJSON *ALL, const cJSON *D, const cJSON *NOZ, bool NO_NOZZLES, bool RETAIN){
    cJSON *O = CLOUD_HEADER(), *S;
    cJSON_AddItemToObject(O, "DISPENSER_SERIAL_NUMBER", cJSON_Duplicate(cJSON_GetObjectItem(ALL, "DISPENSER_SERIAL_NUMBER"), true));
    S = cJSON_AddObjectToObject(O, "DU_STATUS");
    if (NOZ){
        S = cJSON_AddObjectToObject(S, D->string);
        cJSON_AddItemToObject(S, "DISPLAY_POS_ID", cJSON_Duplicate(cJSON_GetObjectItem(D, "DISPLAY_POS_ID"), true));
        cJSON_AddItemToObject(S, NOZ->string, cJSON_Duplicate(NOZ, true));
    } else {
        cJSON *C = cJSON_Duplicate(D, true);
        for (int n = 1; NO_NOZZLES && n <= 4; n++){ char K[12]; snprintf(K, sizeof(K), "NOZZLE_%d", n); cJSON_DeleteItemFromObject(C, K); }
        cJSON_AddItemToObject(S, D->string, C);
    }
    SEND(TOPIC, O, 0, RETAIN);
    cJSON_Delete(O);
}

static void TELEMETRY(bool RETAIN){
    char B[40], T[128];
    BASE(B);
    cJSON *L = CLOUD_DISPENSER_LIVE();
    if (L){
        size_t MAX_N = COMM_MAX_DATA();
        snprintf(T, sizeof(T), "%s/%s/%lu/live_info", B, MAC(), (unsigned long)DISPENSER_1.DISPENSER_SERIAL_NUMBER);
        char *X = cJSON_PrintUnformatted(L);
        if (X && strlen(X) + 80 < MAX_N){
            cJSON *O = CLOUD_HEADER();
            for (cJSON *C = L->child, *NEXT; C; C = NEXT){ NEXT = C->next; cJSON_DetachItemViaPointer(L, C); cJSON_AddItemToObject(O, C->string, C); }
            SEND(T, O, 0, RETAIN);
            cJSON_Delete(O);
        } else if (X){                                                     // GSM: in parts, never retained because each part would replace the one before
            const cJSON *D, *N;
            cJSON_ArrayForEach(D, cJSON_GetObjectItem(L, "DU_STATUS")){
                char *Y = cJSON_PrintUnformatted(D);
                bool FITS = Y && strlen(Y) + 160 < MAX_N;
                free(Y);
                LIVE_PART(T, L, D, NULL, !FITS, false);
                if (!FITS) cJSON_ArrayForEach(N, D) if (cJSON_IsObject(N)) LIVE_PART(T, L, D, N, false, false);
            }
        }
        free(X);
        cJSON_Delete(L);
    }
    FCC_TANK_VIEW_t *V = malloc(sizeof(*V));
    for (int i = 0; V && FCC_HAS_ATG() && FCC_TANK_VIEW(i, V); i++){
        if (!V->ATG_SERIAL[0] || strpbrk(V->ATG_SERIAL, "/+#")) continue;
        snprintf(T, sizeof(T), "%s/%s/atg/%s/live_info", B, MAC(), V->ATG_SERIAL);
        cJSON *O = CLOUD_HEADER();
        cJSON_AddStringToObject(O, "ATG_SERIAL", V->ATG_SERIAL);
        cJSON_AddStringToObject(O, "TANK_NAME", V->NAME);
        cJSON_AddItemToObject(O, "TANK", FCC_TANK_LIVE_ITEM(V));
        SEND(T, O, 0, RETAIN);
        cJSON_Delete(O);
    }
    free(V);
}

static void TASK(void *arg){
    (void)arg;
    uint32_t LAST = 0;
    for (;;){
        MSG_t M;
        if (xQueueReceive(QUEUE, &M, pdMS_TO_TICKS(500)) == pdTRUE){ HANDLE(&M); free(M.TOPIC); free(M.DATA); }
        JOBS_RUN();
        uint8_t LINK = COMM_ACTIVE();
        if (!LINK) continue;
        MQTT_SETTINGS_t S; MQTT_SETTINGS(&S);
        uint32_t EVERY = LINK == COMM_GSM && S.PUBLISH_INTERVAL_S < 60 ? 60 : S.PUBLISH_INTERVAL_S;       // mobile data costs money
        if (LINK == COMM_LORA) continue;                                    // COMM_LORA.c sends the live values itself, as short records
        if (NOW() - LAST >= EVERY){ LAST = NOW(); TELEMETRY(S.RETAIN); }
    }
}

esp_err_t CLOUD_START(void){
    if (QUEUE) return ESP_OK;
    if (READ_BLOB_TO_NVS("FCC_NET", "MQTT_IDS", SEEN, sizeof(SEEN)) != ESP_OK) memset(SEEN, 0, sizeof(SEEN));
    for (int i = 0; i < IDS; i++){ SEEN[i].ID[40] = '\0'; if (SEEN[i].STATE > S_TIMEOUT || SEEN[i].STATE == S_PROCESSING) SEEN[i].STATE = S_TIMEOUT; }
    QUEUE = xQueueCreate(10, sizeof(MSG_t));
    if (!QUEUE || xTaskCreatePinnedToCore(TASK, "CLOUD", 8192, NULL, tskIDLE_PRIORITY + 3, NULL, 0) != pdPASS) return ESP_ERR_NO_MEM;
    esp_err_t r = COMM_START();
    esp_err_t h = CLOUD_HTTP_START();
    return r == ESP_OK ? h : r;
}
