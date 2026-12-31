/*
 * SETUP_MENU.c
 *
 * Reads and checks the JSON files of the step by step setup, see SETUP_MENU.h. A file with a mistake is shown with
 * the reason, so the mistake can be found.
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>

#include "APP_DEVICE.h"
#include "DCN_API.h"
#include "DEVICE_TEMPLATE.h"
#include "HEAP_DEBUG.h"
#include "SETTINGS_TABLE.h"
#include "SETTINGS_TOPICS.h"
#include "SETUP_MENU.h"

#define TAG "SETUP_MENU"
#define PATH_HEAD "/setup-menu/"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define DEPTH_MAX 5 // steps inside of options inside of steps. JSON_DEPTH_MAX in DCN_API.c must fit
#define OPTIONS_MAX 400
#define FILE_MAX (32 * 1024)
#define FOLDER "/storage/SETUP"
#define SPACE "SLAVE_TYPES" // own types, see DEVICE_STORE.c
#define OWN_ID_LEN 15       // limit of the storage
#define OWN_MAX 32

/* The types that this program knows, in the order of the page. Other files come after them. */
static const char *const KNOWN_TYPES[] = {"ENERGY_METER",      "PID_CONTROLLER", "SENSORS",     "MODBUS",
                                          "CUSTOM_CONTROLLER", OPERATION_WATER,  "SIREN_SYSTEM"};
#define TOGETHER_COUNT 4 // the first ones of them work at the same time
#define NOT_READY "SIREN_SYSTEM" // the program for it comes later

/* ==================== check ==================== */
static bool HEAD_OK(const cJSON *O, JSON_WHY_t *WHY) {
    char ID[OPERATION_LEN + 1] = "", LABEL[LABEL_LEN + 1] = "", NOTE[96] = "";
    if (!JSON_FIELD_RULE(O, "ID", ID, sizeof(ID), true, RULE_CODE, WHY) ||
        !JSON_FIELD_RULE(O, "LABEL", LABEL, sizeof(LABEL), true, RULE_ANY, WHY) ||
        !JSON_FIELD_RULE(O, "NOTE", NOTE, sizeof(NOTE), false, RULE_ANY, WHY)) {
        return false;
    }
    if (ID[0] == '\0' || LABEL[0] == '\0') {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS EMPTY", ID[0] == '\0' ? "ID" : "LABEL");
        return false;
    }
    return true;
}

static bool TWICE(const cJSON *LIST, const cJSON *ONE, JSON_WHY_t *WHY) {
    const char *ID = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(ONE, "ID"));
    for (const cJSON *O = LIST->child; O != NULL && O != ONE; O = O->next) {
        const char *B = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "ID"));
        if (ID != NULL && B != NULL && strcmp(ID, B) == 0) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "ID MUST BE DIFFERENT FROM THE OTHERS, %.23s IS THERE TWICE", ID);
            return true;
        }
    }
    return false;
}

static bool STEPS_OK(const cJSON *LIST, int DEPTH, int *OPTIONS, JSON_WHY_t *WHY);

static bool OPTION_OK(const cJSON *O, int DEPTH, int *OPTIONS, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"ID", "LABEL", "NOTE", "TEMPLATE", "SET", "DEFAULT", "STEPS"};
    static const char *const VALUES[] = {"PORT",      "PROTOCOL", "BAUD_RATE",  "PARITY",    "DATA_BITS",
                                         "STOP_BITS", "SCAN_MS",  "TIMEOUT_MS", "WORD_ORDER"};
    char TEMPLATE[TEMPLATE_ID_LEN + 1] = "";
    const cJSON *SET = cJSON_GetObjectItemCaseSensitive(O, "SET");
    const cJSON *DEFAULT = cJSON_GetObjectItemCaseSensitive(O, "DEFAULT");
    if (++*OPTIONS > OPTIONS_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "OPTIONS MUST BE AT MOST %d IN ONE FILE", OPTIONS_MAX);
        return false;
    }
    if (!HEAD_OK(O, WHY) || !JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) ||
        !JSON_FIELD_RULE(O, "TEMPLATE", TEMPLATE, sizeof(TEMPLATE), false, RULE_CODE, WHY)) {
        return false;
    }
    if (cJSON_GetObjectItemCaseSensitive(O, "TEMPLATE") != NULL && TEMPLATE[0] == '\0') {
        strlcpy(WHY->TEXT, "TEMPLATE MUST BE THE ID OF A TEMPLATE", sizeof(WHY->TEXT));
        return false;
    }
    if ((SET != NULL && !cJSON_IsObject(SET)) || (DEFAULT != NULL && !cJSON_IsObject(DEFAULT))) {
        strlcpy(WHY->TEXT, "SET AND DEFAULT MUST BE OBJECTS", sizeof(WHY->TEXT));
        return false;
    }
    return (SET == NULL || JSON_ONLY(SET, VALUES, COUNT_OF(VALUES), WHY)) &&
           STEPS_OK(cJSON_GetObjectItemCaseSensitive(O, "STEPS"), DEPTH, OPTIONS, WHY);
}

/* LIST may be NULL: no more steps. */
static bool STEPS_OK(const cJSON *LIST, int DEPTH, int *OPTIONS, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"ID", "LABEL", "NOTE", "OPTIONS"};
    const cJSON *S, *O;
    if (LIST == NULL) {
        return true;
    }
    if (!cJSON_IsArray(LIST) || DEPTH >= DEPTH_MAX) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "STEPS MUST BE A LIST, AT MOST %d LEVELS DEEP", DEPTH_MAX);
        return false;
    }
    cJSON_ArrayForEach(S, LIST) {
        const cJSON *L = cJSON_GetObjectItemCaseSensitive(S, "OPTIONS");
        if (!HEAD_OK(S, WHY) || !JSON_ONLY(S, KNOWN, COUNT_OF(KNOWN), WHY) || TWICE(LIST, S, WHY)) {
            return false;
        }
        if (!cJSON_IsArray(L)) {
            strlcpy(WHY->TEXT, "OPTIONS MUST BE A LIST", sizeof(WHY->TEXT));
            return false;
        }
        cJSON_ArrayForEach(O, L) {
            if (!OPTION_OK(O, DEPTH + 1, OPTIONS, WHY) || TWICE(L, O, WHY)) {
                return false;
            }
        }
    }
    return true;
}

static bool FILE_OK(const cJSON *O, JSON_WHY_t *WHY) {
    static const char *const KNOWN[] = {"ID", "LABEL", "NOTE", "GROUP", "STEPS"};
    char GROUP[OPERATION_LEN + 1] = ""; // the type under which the page shows this one
    int OPTIONS = 0;
    if (!cJSON_IsObject(O)) {
        strlcpy(WHY->TEXT, "THE FILE MUST BE AN OBJECT", sizeof(WHY->TEXT));
        return false;
    }
    return HEAD_OK(O, WHY) && JSON_ONLY(O, KNOWN, COUNT_OF(KNOWN), WHY) &&
           JSON_FIELD_RULE(O, "GROUP", GROUP, sizeof(GROUP), false, RULE_CODE, WHY) &&
           STEPS_OK(cJSON_GetObjectItemCaseSensitive(O, "STEPS"), 0, &OPTIONS, WHY);
}

/* ==================== files ==================== */
static char *FILE_TEXT(const char *ID) {
    char PATH[64];
    long N = 0;
    snprintf(PATH, sizeof(PATH), FOLDER "/%.23s.json", ID);
    FILE *F = ID[0] != '\0' && strpbrk(ID, "/\\.%") == NULL ? fopen(PATH, "r") : NULL;
    if (F == NULL) {
        return NULL;
    }
    fseek(F, 0, SEEK_END);
    N = ftell(F);
    rewind(F);
    char *T = N > 0 && N <= FILE_MAX ? MEMORY_GET(N + 1) : NULL; // filled with 0, so the text has its end
    if (T != NULL && fread(T, 1, N, F) != (size_t)N) {
        free(T);
        T = NULL;
    }
    fclose(F);
    return T;
}

/* CHANGE 2026-12-30: own types of the master admin, made on the web page, are in the flash with the templates.
 * REASON: asked for. The files come with the web pages, and a new image of these would remove them. */
static char *TEXT_OF(const char *ID) {
    char *T = FILE_TEXT(ID);
    return T == NULL && ID[0] != '\0' && strlen(ID) <= OWN_ID_LEN ? DEVICE_TEXT_LOAD(SPACE, ID) : T;
}

/* NULL: no such file, or it has a mistake. Then WHY has the reason, which is empty without a file. */
static cJSON *FILE_GET(const char *ID, JSON_WHY_t *WHY) {
    cJSON *O = NULL;
    WHY->TEXT[0] = '\0';
    char *T = TEXT_OF(ID);
    if (T == NULL) {
        return NULL;
    }
    if (!DCN_API_PARSE(T, &O, WHY) || !FILE_OK(O, WHY)) {
        cJSON_Delete(O);
        O = NULL;
    } else if (strcmp(cJSON_GetObjectItemCaseSensitive(O, "ID")->valuestring, ID) != 0) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "ID MUST BE %s, LIKE THE NAME OF THE FILE", ID);
        cJSON_Delete(O);
        O = NULL;
    }
    if (O == NULL) {
        ESP_LOGE(TAG, "%s.json: %s", ID, WHY->TEXT);
    }
    free(T);
    return O;
}

static bool KNOWN_TYPE(const char *ID) {
    for (size_t i = 0; i < COUNT_OF(KNOWN_TYPES); i++) {
        if (strcmp(KNOWN_TYPES[i], ID) == 0) {
            return true;
        }
    }
    return false;
}

bool SETUP_MENU_TOGETHER(const char *ID) {
    for (size_t i = 0; i < COUNT_OF(KNOWN_TYPES); i++) {
        if (strcmp(KNOWN_TYPES[i], ID) == 0) {
            return i < TOGETHER_COUNT;
        }
    }
    JSON_WHY_t WHY;
    cJSON *O = FILE_GET(ID, &WHY);
    bool TOGETHER = O != NULL && !cJSON_HasObjectItem(O, "GROUP");
    cJSON_Delete(O);
    return TOGETHER;
}

bool SETUP_MENU_HOST(const char *ID) {
    return strcmp(ID, OPERATION_WATER) == 0;
}

static void LIST_ADD(cJSON *A, const char *ID, bool OWN) {
    JSON_WHY_t WHY;
    cJSON *O = FILE_GET(ID, &WHY);
    if (O == NULL && WHY.TEXT[0] == '\0') {
        return;
    }
    bool OK = O != NULL;
    if (!OK) {
        O = cJSON_CreateObject();
        cJSON_AddStringToObject(O, "ID", ID);
        cJSON_AddStringToObject(O, "LABEL", ID);
        cJSON_AddStringToObject(O, "ERROR", WHY.TEXT);
    }
    cJSON_DeleteItemFromObjectCaseSensitive(O, "STEPS");
    cJSON_AddBoolToObject(O, "WORKS", OK && strcmp(ID, NOT_READY) != 0);
    cJSON_AddBoolToObject(O, "TOGETHER", OK && SETUP_MENU_TOGETHER(ID));
    cJSON_AddBoolToObject(O, "WITH_OTHERS", OK && SETUP_MENU_HOST(ID));
    cJSON_AddBoolToObject(O, "OWN", OWN); // made on the web page, can be changed there
    cJSON_AddItemToArray(A, O);
}

static void OWN_ADD(const char *ID, void *ARG) {
    char *T = FILE_TEXT(ID);
    if (T == NULL) { // a file with the same name is stronger
        LIST_ADD(ARG, ID, true);
    }
    free(T);
}

/* Files in subfolders have a / in their name: SPIFFS has no real folders. */
static void OTHERS_ADD(cJSON *A) {
    DIR *D = opendir(FOLDER);
    for (struct dirent *E = D != NULL ? readdir(D) : NULL; E != NULL; E = readdir(D)) {
        char ID[OPERATION_LEN + 1];
        const char *END = strstr(E->d_name, ".json");
        if (END == NULL || END[5] != '\0' || END - E->d_name > OPERATION_LEN) {
            continue;
        }
        snprintf(ID, sizeof(ID), "%.*s", (int)(END - E->d_name), E->d_name);
        if (!KNOWN_TYPE(ID)) {
            LIST_ADD(A, ID, false);
        }
    }
    if (D != NULL) {
        closedir(D);
    }
}

typedef struct {
    char WORD[TEMPLATE_ID_LEN + 16]; // "TEMPLATE":"<ID>"
    char *TYPE;
    size_t SIZE;
} SEARCH_t;

static void USES_ONE(const char *ID, void *ARG) {
    SEARCH_t *S = ARG;
    char *T = S->TYPE[0] == '\0' ? DEVICE_TEXT_LOAD(SPACE, ID) : NULL;
    if (T != NULL && strstr(T, S->WORD) != NULL) { // the text is saved without spaces
        strlcpy(S->TYPE, ID, S->SIZE);
    }
    free(T);
}

bool SETUP_MENU_USES(const char *TEMPLATE, char *TYPE, size_t SIZE) {
    SEARCH_t S = {.TYPE = TYPE, .SIZE = SIZE};
    snprintf(S.WORD, sizeof(S.WORD), "\"TEMPLATE\":\"%s\"", TEMPLATE);
    TYPE[0] = '\0';
    DEVICE_TEXT_EACH(SPACE, USES_ONE, &S);
    return TYPE[0] != '\0';
}

/* ==================== for the setting OPERATION ==================== */
const char *SETUP_MENU_REFUSE(const cJSON *BODY) {
    const char *ID = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(BODY, "OPERATION"));
    if (ID == NULL) {
        return NULL;
    }
    if (strcmp(ID, NOT_READY) == 0) {
        return "THE SIREN SYSTEM IS NOT IN THIS FIRMWARE YET";
    }
    JSON_WHY_t WHY;
    cJSON *O = FILE_GET(ID, &WHY);
    bool THERE = O != NULL;
    cJSON_Delete(O);
    return THERE || KNOWN_TYPE(ID) ? NULL : "THIS TYPE OF OPERATION DOES NOT EXIST";
}

void SETUP_MENU_LABEL(const char *ID, char *OUT, size_t SIZE) {
    JSON_WHY_t WHY;
    cJSON *O = FILE_GET(ID, &WHY);
    const char *LABEL = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(O, "LABEL"));
    strlcpy(OUT, LABEL != NULL ? LABEL : ID, SIZE);
    cJSON_Delete(O);
}

/* ==================== web ==================== */
static esp_err_t LIST_GET(httpd_req_t *req) {
    DEVICE_SET_t S;
    SETTINGS_GET(SET_DEVICE, &S);
    cJSON *D = cJSON_CreateObject();
    cJSON_AddStringToObject(D, "OPERATION", S.OPERATION);
    cJSON *A = cJSON_AddArrayToObject(D, "ITEMS");
    for (size_t i = 0; i < COUNT_OF(KNOWN_TYPES); i++) {
        LIST_ADD(A, KNOWN_TYPES[i], false);
    }
    OTHERS_ADD(A);
    DEVICE_TEXT_EACH(SPACE, OWN_ADD, A);
    return DCN_API_DATA(req, D);
}

static esp_err_t ONE_GET(httpd_req_t *req) {
    char ID[OPERATION_LEN + 2]; // one more, so a longer name does not fit by chance
    JSON_WHY_t WHY;
    const char *FROM = req->uri + strlen(DCN_API_BASE PATH_HEAD);
    snprintf(ID, sizeof(ID), "%.*s", (int)strcspn(FROM, "?"), FROM);
    cJSON *O = FILE_GET(ID, &WHY);
    if (O != NULL) {
        return DCN_API_DATA(req, O);
    }
    bool WRONG = WHY.TEXT[0] != '\0';
    return DCN_API_REPLY(req, WRONG ? 500 : 404, WRONG ? WHY.TEXT : "THIS TYPE DOES NOT EXIST");
}

static void COUNT_ONE(const char *ID, void *ARG) {
    (void)ID;
    ++*(int *)ARG;
}

static void DELETE_ONE(const char *ID, DCN_ANSWER_t *A) {
    DEVICE_SET_t S;
    SETTINGS_GET(SET_DEVICE, &S);
    int N = DEVICES_OF_TYPE(ID);
    if (N > 0 || strcmp(S.OPERATION, ID) == 0) {
        DCN_REFUSE(A, 409, N > 0 ? "%d DEVICES HAVE THIS TYPE" : "THIS IS THE PRESENT TYPE OF OPERATION", N);
        return;
    }
    esp_err_t r = DEVICE_TEXT_DELETE(SPACE, ID);
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT DELETED: %s", DEVICE_TEXT_WHY(r));
        return;
    }
    strlcpy(A->FIELDS, ID, sizeof(A->FIELDS));
    DCN_SAY(A, "DELETED");
}

/* POST /setup-menu, PUT and DELETE /setup-menu/<ID>: only own types. The body has the form of a file. */
static void APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    bool NEW = strcmp(C->METHOD, "POST") == 0;
    JSON_WHY_t WHY;
    const char *ID = NEW ? cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "ID"))
                         : C->PATH + strlen(PATH_HEAD);
    if (ID == NULL || ID[0] == '\0' || strlen(ID) > OWN_ID_LEN) {
        DCN_REFUSE(A, NEW ? 400 : 404, NEW ? "ID MUST HAVE 1 TO %d CHARACTERS" : "THIS TYPE DOES NOT EXIST", OWN_ID_LEN);
        return;
    }
    char *FILE_THERE = FILE_TEXT(ID);
    char *THERE = DEVICE_TEXT_LOAD(SPACE, ID);
    bool FIXED = FILE_THERE != NULL || KNOWN_TYPE(ID), OWN = THERE != NULL;
    int COUNT = 0;
    free(FILE_THERE);
    free(THERE);
    DEVICE_TEXT_EACH(SPACE, COUNT_ONE, &COUNT);
    if (FIXED && !(OWN && strcmp(C->METHOD, "DELETE") == 0)) {
        DCN_REFUSE(A, 409, "THIS TYPE COMES WITH THE WEB PAGES, CHANGE ITS FILE IN SERVER/SETUP OR TAKE ANOTHER ID");
        return;
    }
    if (NEW ? OWN || COUNT >= OWN_MAX : !OWN) {
        DCN_REFUSE(A, NEW ? 409 : 404, !NEW ? "THIS TYPE DOES NOT EXIST" : OWN ? "A TYPE WITH THIS ID EXISTS" : "AT MOST %d OWN TYPES",
                   OWN_MAX);
        return;
    }
    if (strcmp(C->METHOD, "DELETE") == 0) {
        DELETE_ONE(ID, A);
        return;
    }
    const char *IN = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(C->BODY, "ID"));
    if (!FILE_OK(C->BODY, &WHY) || strcmp(IN, ID) != 0) {
        DCN_REFUSE(A, 400, "%s", IN != NULL && strcmp(IN, ID) != 0 ? "ID CANNOT BE CHANGED" : WHY.TEXT);
        return;
    }
    char *TEXT = cJSON_PrintUnformatted(C->BODY);
    esp_err_t r = TEXT == NULL ? ESP_ERR_NO_MEM : strlen(TEXT) > FILE_MAX ? ESP_ERR_INVALID_SIZE : DEVICE_TEXT_SAVE(SPACE, ID, TEXT);
    free(TEXT);
    if (r != ESP_OK) {
        DCN_REFUSE(A, DCN_API_STATUS(r), "NOT SAVED: %s", DEVICE_TEXT_WHY(r));
        return;
    }
    DEVICES_TYPE_CHANGED(ID);
    DEVICES_OPERATION_USE();
    strlcpy(A->FIELDS, ID, sizeof(A->FIELDS));
    A->STATUS = NEW ? 201 : 200;
    DCN_SAY(A, "SAVED");
}

/* CHANGE 2026-12-30: the pages ask for the right of templates only, as the page Slave types does.
 * REASON: a role with CONFIGURE for templates but not for the DCN configuration got 403 */
void SETUP_MENU_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/setup-menu", .PLACE = "SETUP_MENU", .GET = LIST_GET, .APPLY = APPLY, .METHODS = DCN_POST,
         .MODULE = MODULE_TEMPLATES, .ALSO = {MODULE_DEVICES, MODULE_CONFIGURATION}},
        {.URI = "/setup-menu/*", .PLACE = "SETUP_MENU", .GET = ONE_GET, .APPLY = APPLY,
         .METHODS = DCN_PUT | DCN_DELETE, .MODULE = MODULE_TEMPLATES, .ALSO = {MODULE_DEVICES, MODULE_CONFIGURATION}},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
