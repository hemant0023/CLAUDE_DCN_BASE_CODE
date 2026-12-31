/*
 * FCC_API.c - see FCC_API.h
 */
#include "FCC_API.h"

#include <stdlib.h>
#include <string.h>
#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "ACTIVITY_LOG.h"
#include "DISPENSER_DRIVER.h"
#include "DISPENSER_FCC.h"
#include "FCC_SYSTEM.h"
#include "HTTP_SERVER.h"

#define MAX_ROUTES 96
#define BODY_MAX   (12 * 1024)

extern bool user_authentication_enabled_flag;
static const char *TAG = "FCC_API";
static const FCC_ROUTE_t *ROUTES[MAX_ROUTES];
static int ROUTE_COUNT;

static const char *STATUS_TEXT(int S){
    switch (S){
        case 200: return "200 OK";                  case 400: return "400 Bad Request";
        case 403: return "403 Forbidden";           case 404: return "404 Not Found";
        case 405: return "405 Method Not Allowed";  case 409: return "409 Conflict";
        case 413: return "413 Payload Too Large";   case 501: return "501 Not Implemented";
        case 502: return "502 Bad Gateway";         case 503: return "503 Service Unavailable";
        case 504: return "504 Gateway Timeout";     default:  return "500 Internal Server Error";
    }
}

int FCC_API_STATUS(esp_err_t e){
    switch (e){
        case ESP_OK:                return 200;
        case ESP_ERR_INVALID_ARG:
        case ESP_ERR_INVALID_SIZE:  return 400;
        case ESP_ERR_NOT_FOUND:     return 404;
        case ESP_ERR_INVALID_STATE: return 409;
        case ESP_ERR_NOT_SUPPORTED: return 501;
        case ESP_FAIL:              return 502;      // the dispenser or probe refused or gave no answer
        case ESP_ERR_TIMEOUT:       return 504;
        case ESP_ERR_NO_MEM:        return 503;
        default:                    return 500;
    }
}

/* ==================== refused requests ==================== */

static const char *ERROR_CODE(int S){
    switch (S){
        case 400: return "INVALID_FIELD";  
        case 403: return "NOT_ALLOWED";     
        case 404: return "NOT_FOUND";
        case 405:
        case 409: return "CONFLICT";     
        case 413: return "TOO_MUCH_DATA";  
        case 501: return "NOT_SUPPORTED";   
        case 502: return "DEVICE_REFUSED";  
        case 503: return "BUSY";
        case 504: return "TIMEOUT";         
        default:  return "ERROR";
    }
}

/*
 * Takes the field and what is allowed out of a reason such as
 *   DISPLAY_1 NOZZLE_2: NOZZLE_POS_ID MUST BE A WHOLE NUMBER FROM 1 TO 99
 * JSON_HELPER.h lists the forms of these sentences. Nothing is found in other texts.
 */
static void REASON_PARTS(const char *TEXT, char *PLACE, size_t PN, char *FIELD, size_t FN, char *ALLOWED, size_t AN){
    static const char *const WORDS[] = {" MUST BE A WHOLE NUMBER FROM ", " MUST BE FROM ", " MUST BE ", " MAY ONLY HAVE ", " IS TOO LONG, ", " MUST NOT BE ", " IS MISSING", " IS EMPTY"};
    PLACE[0] = FIELD[0] = ALLOWED[0] = '\0';
    const char *S = strstr(TEXT, ": "), *BEFORE = S;
    S = S ? S + 2 : TEXT;
    size_t N = strcspn(S, " ");
    for (size_t i = 0; i < sizeof(WORDS) / sizeof(WORDS[0]); i++){
        if (strncmp(S + N, WORDS[i], strlen(WORDS[i])) != 0) continue;
        if (N < FN){ memcpy(FIELD, S, N); FIELD[N] = '\0'; }
        if (BEFORE && (size_t)(BEFORE - TEXT) < PN){ memcpy(PLACE, TEXT, BEFORE - TEXT); PLACE[BEFORE - TEXT] = '\0'; }
        if (strcmp(WORDS[i], " MUST NOT BE ") != 0) strlcpy(ALLOWED, S + N + strlen(WORDS[i]), AN);        // this one says what is not allowed
        return;
    }
}

static esp_err_t REPLY_ERROR(httpd_req_t *req, int STATUS, const char *TEXT){
    
    char PLACE[48], FIELD[48], ALLOWED[120];
    REASON_PARTS(STATUS == 400 ? TEXT : "", PLACE, sizeof(PLACE), FIELD, sizeof(FIELD), ALLOWED, sizeof(ALLOWED));
    cJSON *R = cJSON_CreateObject(), *E = cJSON_AddObjectToObject(R, "ERROR");
    cJSON_AddStringToObject(E, "CODE", STATUS == 400 && !FIELD[0] ? "INVALID_REQUEST" : ERROR_CODE(STATUS));
    cJSON_AddStringToObject(E, "PLACE", PLACE);
    cJSON_AddStringToObject(E, "FIELD", FIELD);
    cJSON_AddStringToObject(E, "REASON", TEXT);
    cJSON_AddStringToObject(E, "ALLOWED", ALLOWED);
    char *T = cJSON_PrintUnformatted(R);
    cJSON_Delete(R);
    httpd_resp_set_type(req, T ? "application/json" : "text/plain");
    esp_err_t r = httpd_resp_sendstr(req, T ? T : TEXT);
    free(T);
    return r;
}

esp_err_t FCC_API_REPLY(httpd_req_t *req, int STATUS, const char *TEXT){
    httpd_resp_set_status(req, STATUS_TEXT(STATUS));
    if (STATUS >= 400 && TEXT[0] != '{') return REPLY_ERROR(req, STATUS, TEXT);
    httpd_resp_set_type(req, TEXT[0] == '{' ? "application/json" : "text/plain");
    return httpd_resp_sendstr(req, TEXT);
}

esp_err_t FCC_API_JSON(httpd_req_t *req, cJSON *ROOT){

    char *T = ROOT ? cJSON_PrintUnformatted(ROOT) : NULL;
    cJSON_Delete(ROOT);
    if (!T) return FCC_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    httpd_resp_set_type(req, "application/json");
    esp_err_t r = httpd_resp_sendstr(req, T);
    free(T);
    return r;
}

bool FCC_API_QUERY(const char *QUERY, const char *KEY, char *OUT, size_t SIZE){
    if (!QUERY || httpd_query_key_value(QUERY, KEY, OUT, SIZE) != ESP_OK) return false;
    char *W = OUT;                                                  // %20 and +
    for (const char *R = OUT; *R; W++){
        char H[3] = {0};
        if (*R == '%' && R[1] && R[2]){ H[0] = R[1]; H[1] = R[2]; *W = (char)strtol(H, NULL, 16); R += 3; }
        else { *W = *R == '+' ? ' ' : *R; R++; }
    }
    *W = '\0';
    return true;
}

bool FCC_API_DEFAULTS(httpd_req_t *req){
    char Q[96] = "", V[6];
    httpd_req_get_url_query_str(req, Q, sizeof(Q));
    return FCC_API_QUERY(Q, "DEFAULTS", V, sizeof(V)) && (strcmp(V, "1") == 0 || strcasecmp(V, "TRUE") == 0);
}

esp_err_t FCC_API_SETTINGS(httpd_req_t *req, cJSON *ROOT, bool SAVED){
    cJSON_AddBoolToObject(ROOT, "SAVED", SAVED);
    return FCC_API_JSON(req, ROOT);
}

char *FCC_API_BODY(httpd_req_t *req, size_t MAX_SIZE){
    size_t N = req->content_len, GOT = 0;
    if (N > MAX_SIZE){ FCC_API_REPLY(req, 413, "TOO MUCH DATA"); return NULL; }
    char *B = malloc(N + 1);
    if (!B){ FCC_API_REPLY(req, 503, "NOT ENOUGH MEMORY"); return NULL; }
    for (int TRY = 0; GOT < N;){
        int r = httpd_req_recv(req, B + GOT, N - GOT);
        if (r > 0){ GOT += r; continue; }
        if (r == HTTPD_SOCK_ERR_TIMEOUT && ++TRY < 2) continue;
        free(B);
        FCC_API_REPLY(req, 400, "BODY NOT COMPLETE");
        return NULL;
    }
    B[N] = '\0';
    return B;
}

bool FCC_API_USER(httpd_req_t *req, AUTH_CONTEXT_t *CTX){
    memset(CTX, 0, sizeof(*CTX));
    return user_authentication_enabled_flag ? JWT_AUTHORIZE_PERMISSION(req, PERM_VIEW_DEVICE, CTX) == ESP_OK : AUTH_USER_OF_REQUEST(req, CTX);
}

static bool ALLOWED(httpd_req_t *req, USER_PERMISSION_t P, AUTH_CONTEXT_t *CTX){
    if (!user_authentication_enabled_flag) return FCC_API_USER(req, CTX);
    memset(CTX, 0, sizeof(*CTX));
    return JWT_AUTHORIZE_PERMISSION(req, P, CTX) == ESP_OK;           // it has sent 401 or 403
}

const FCC_ROUTE_t *FCC_API_FIND(const char *URI){
    size_t N = strcspn(URI, "?");
    for (int i = 0; i < ROUTE_COUNT; i++) if (strlen(ROUTES[i]->URI) == N && strncmp(ROUTES[i]->URI, URI, N) == 0) return ROUTES[i];
    return NULL;
}

/* The page needs a dispenser, but this device has none or its protocol is only prepared. */
static const char *NOT_POSSIBLE(const FCC_ROUTE_t *R){
    if (R->BUS != FCC_BUS_DISPENSER) return NULL;
    if (!FCC_HAS_DISPENSER()) return "THIS DEVICE WORKS WITHOUT DISPENSER";
    return DISPENSER_DRIVER()->SUPPORTED ? NULL : "PROTOCOL OF THIS DISPENSER COMPANY IS NOT ADDED YET";
}

static uint8_t METHOD_BIT(const char *M){ return strcmp(M, "POST") == 0 ? FCC_POST : strcmp(M, "PUT") == 0 ? FCC_PUT : strcmp(M, "DELETE") == 0 ? FCC_DELETE : 0; }

esp_err_t FCC_API_RUN(const FCC_ROUTE_t *R, const FCC_CHANGE_t *C, char *MSG, size_t SIZE){
    MSG[0] = '\0';
    if (!R || !R->APPLY || !(R->METHODS & METHOD_BIT(C->METHOD))){ strlcpy(MSG, "NOT POSSIBLE", SIZE); return ESP_ERR_NOT_SUPPORTED; }
    const char *WHY = NOT_POSSIBLE(R);
    if (WHY){ strlcpy(MSG, WHY, SIZE); return ESP_ERR_NOT_SUPPORTED; }
    if (R->BUS && !DISPENSER_LOCK(15000)){ strlcpy(MSG, "DISPENSER BUSY", SIZE); return ESP_ERR_TIMEOUT; }
    esp_err_t r = R->APPLY(C, MSG, SIZE);
    if (R->BUS) DISPENSER_UNLOCK();
    if (!MSG[0]) strlcpy(MSG, r == ESP_OK ? "SAVED" : esp_err_to_name(r), SIZE);
    /* The body may hold a password or key, so only the address and the result are logged. */
    ACTIVITY_LOGF(r == ESP_OK ? "CONFIG_CHANGE" : "ERROR", C->USER_ID, "%s %s: %s", C->METHOD, C->URI, MSG[0] == '{' ? "OK" : MSG);
    return r;
}

static esp_err_t HANDLER(httpd_req_t *req){
    const FCC_ROUTE_t *R = req->user_ctx;
    AUTH_CONTEXT_t U;
    if (R->WEBSOCKET) return R->GET(req);                            // a browser cannot send the login header here
    if (req->method == HTTP_GET){
        if (!ALLOWED(req, R->ADMIN_GET ? R->PERMISSION : R->GET_PERMISSION ? R->GET_PERMISSION : PERM_VIEW_DEVICE, &U)) return ESP_OK;
        AUTH_SET_RESPONSE_HEADERS(req);
        const char *WHY = NOT_POSSIBLE(R);
        if (WHY) return FCC_API_REPLY(req, 501, WHY);
        if (R->BUS > FCC_BUS_CHANGE && !DISPENSER_LOCK(15000)) return FCC_API_REPLY(req, 503, "DISPENSER BUSY");
        esp_err_t r = R->GET(req);
        if (R->BUS > FCC_BUS_CHANGE) DISPENSER_UNLOCK();
        return r;
    }
    if (!ALLOWED(req, R->PERMISSION, &U)) return ESP_OK;
    AUTH_SET_RESPONSE_HEADERS(req);
    if (R->MASTER_ONLY && user_authentication_enabled_flag && U.role != USER_ROLE_MASTER_ADMIN) return FCC_API_REPLY(req, 403, "ONLY THE MASTER ADMIN MAY CHANGE THIS");
    const char *METHOD = req->method == HTTP_POST ? "POST" : req->method == HTTP_PUT ? "PUT" : "DELETE";
    if (R->RAW){
        if (R->BUS && !DISPENSER_LOCK(15000)) return FCC_API_REPLY(req, 503, "DISPENSER BUSY");
        esp_err_t r = R->RAW(req);
        if (R->BUS) DISPENSER_UNLOCK();
        ACTIVITY_LOGF("CONFIG_CHANGE", U.USER_ID, "%s %s %s", METHOD, R->URI, r == ESP_OK ? "handled" : "failed");
        return r;
    }
    char *BODY = FCC_API_BODY(req, BODY_MAX);
    if (!BODY) return ESP_OK;
    char QUERY[96] = "", MSG[224];
    httpd_req_get_url_query_str(req, QUERY, sizeof(QUERY));
    FCC_CHANGE_t C = {.METHOD = METHOD, .URI = R->URI, .QUERY = QUERY, .BODY = BODY, .USER_ID = U.USER_ID, .USER_NAME = U.USER_NAME, .ROLE = USER_ROLE_TO_STRING(U.role)};
    esp_err_t r = FCC_API_RUN(R, &C, MSG, sizeof(MSG));
    free(BODY);
    return FCC_API_REPLY(req, FCC_API_STATUS(r), MSG);
}

static void ADD(httpd_handle_t server, const FCC_ROUTE_t *R, httpd_method_t M, esp_err_t (*FN)(httpd_req_t *), bool WS){
    httpd_uri_t U = {.uri = R->URI, .method = M, .handler = FN, .user_ctx = (void *)R, .is_websocket = WS, .handle_ws_control_frames = WS};
    esp_err_t r = httpd_register_uri_handler(server, &U);
    if (r != ESP_OK) ESP_LOGE(TAG, "%s not registered: %s", R->URI, esp_err_to_name(r));
}

static bool KEEP(const FCC_ROUTE_t *R){
    if (FCC_API_FIND(R->URI)) return true;
    if (ROUTE_COUNT >= MAX_ROUTES){ ESP_LOGE(TAG, "too many routes: %s", R->URI); return false; }
    ROUTES[ROUTE_COUNT++] = R;
    return true;
}

/* ROUTES_ must stay valid. Called again after every restart of the web server. */
void FCC_API_REGISTER(httpd_handle_t server, const FCC_ROUTE_t *LIST, size_t COUNT){
    for (size_t i = 0; i < COUNT; i++){
        const FCC_ROUTE_t *R = &LIST[i];
        if (!KEEP(R)) continue;
        ADD(server, R, HTTP_OPTIONS, AUTH_CORS_PREFLIGHT_HANDLER, false);
        if (R->GET) ADD(server, R, HTTP_GET, HANDLER, R->WEBSOCKET);
        if (R->METHODS & FCC_POST) ADD(server, R, HTTP_POST, HANDLER, false);
        if (R->METHODS & FCC_PUT) ADD(server, R, HTTP_PUT, HANDLER, false);
        if (R->METHODS & FCC_DELETE) ADD(server, R, HTTP_DELETE, HANDLER, false);
    }
}
