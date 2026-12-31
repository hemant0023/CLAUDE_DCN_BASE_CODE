/*
 * SD_CARD_HTTP.c
 *
 * Web addresses of the files on the SD card. The card itself (mounting, watching, free space) is in SD_CARD.c.
 *   GET    /api/v1/files?PATH=&LIMIT=&OFFSET=        one folder and the state of the card. Without PATH: the whole card
 *   DELETE /api/v1/files?PATH=                       one file, or a folder with all that is in it, as a job. Never the
 *          activity log or messages that wait
 *   GET    /api/v1/files/page?PATH=[&BEFORE= or &FROM=][&SIZE=]   whole lines of a file as text, at most 8 KB: the last
 *          ones before the byte BEFORE, or the first ones from the byte FROM on. Without both the end of the file. The
 *          headers X-Page-From, X-Page-To and X-File-Size say where they are
 *   GET    /api/v1/files/download?PATH=[&VIEW=1]     the whole file
 *
 * CHANGE 2026-12-28: a file can be deleted with the right CONFIGURE for FILES.
 * REASON: SETTINGS.md. The old rule was made for records of sales.
 *
 * CHANGE 2026-12-28: folders and rows are read here, for every kind of file.
 * REASON: names were cut to 24 characters, the list ended at the first folder without a META file, a read error
 * unmounted the card, and rows were only read from files of three laboratory instruments.
 */
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "DCN_API.h"
#include "HEAP_DEBUG.h"
#include "SD_CARD.h"

#define FILES_PER_PAGE 50
#define PAGE_MIN 512
#define PAGE_MAX 8192
#define ACTIVITY_FILES MOUNT_POINT "/ACTIVITY_LOG"
#define WAITING_FILES MOUNT_POINT "/STORE"
#define DOWNLOAD_PART 8192
#define PATH_SIZE 260
#define FILES_AT_ONCE 20 // deleted while the card is locked once
#define LOCK_TRIES 5     // of 2 s each

/* ==================== shared ==================== */

/* Takes the card for one page. false: the reason was sent. Ends with SD_CARD_Unlock(). */
static bool CARD_TAKE(httpd_req_t *req){
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG){ DCN_API_REPLY(req, 503, "NO SD CARD, OR THE CARD CANNOT BE READ"); return false; }
    if (!SD_CARD_Lock()){ DCN_API_REPLY(req, 503, "SD CARD IS BUSY, TRY AGAIN"); return false; }
    return true;
}

typedef struct { char TEXT[420]; } QUERY_t;
static void QUERY_READ(httpd_req_t *req, QUERY_t *Q){ if (httpd_req_get_url_query_str(req, Q->TEXT, sizeof(Q->TEXT)) != ESP_OK) Q->TEXT[0] = '\0'; }

/* Only the SD card may be read, never other files of the device. NULL: fine. */
static const char *PATH_WRONG(const char *PATH) {
    if (PATH[0] == '\0') {
        return "PATH IS MISSING";
    }
    if (strcmp(PATH, MOUNT_POINT) != 0 && strncmp(PATH, MOUNT_POINT "/", strlen(MOUNT_POINT) + 1) != 0) {
        return "PATH MUST BE ON THE SD CARD";
    }
    /* One spelling for each file, so that a protected file cannot be reached with another one. */
    if (strstr(PATH, "/.") != NULL || strstr(PATH, "//") != NULL || strchr(PATH, '\\') != NULL) {
        return "PATH MUST NOT HAVE .. OR // OR A BACKSLASH";
    }
    return NULL;
}

/* Reads PATH from the address. false: the reason was sent. */
static bool QUERY_PATH(httpd_req_t *req, const QUERY_t *Q, char *OUT, size_t SIZE) {
    DCN_API_QUERY(Q->TEXT, "PATH", OUT, SIZE);
    const char *WHY = PATH_WRONG(OUT);
    if (WHY != NULL) {
        DCN_API_REPLY(req, 400, WHY);
    }
    return WHY == NULL;
}

static bool FILE_THERE(httpd_req_t *req, const char *PATH){
    struct stat ST;
    if (stat(PATH, &ST) == 0 && S_ISREG(ST.st_mode)) return true;
    DCN_API_REPLY(req, 404, "THE FILE IS NOT ON THE SD CARD");
    return false;
}

/* ==================== /files : content of a folder ==================== */
static const char *PROTECTED(const char *PATH);

static cJSON *CARD_JSON(void) {
    SD_CARD_STATE_t S;
    SD_CARD_STATE(&S);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "STATUS", SD_CARD_CONDITION_NAME(S.CONDITION));
    cJSON_AddNumberToObject(O, "TOTAL_MB", (double)(S.TOTAL_BYTES >> 20));
    cJSON_AddNumberToObject(O, "FREE_MB", (double)(S.FREE_BYTES >> 20));
    cJSON_AddNumberToObject(O, "DELETED_FILES", S.DELETED);
    return O;
}

static cJSON *FILE_JSON(const char *NAME, const struct stat *ST) {
    char WHEN[24] = "";
    struct tm T;
    bool FOLDER = S_ISDIR(ST->st_mode);
    localtime_r(&ST->st_mtime, &T);
    strftime(WHEN, sizeof(WHEN), "%Y-%m-%d %H:%M:%S", &T);
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "NAME", NAME);
    cJSON_AddStringToObject(O, "TYPE", FOLDER ? "FOLDER" : "FILE");
    cJSON_AddNumberToObject(O, "SIZE", FOLDER ? 0 : ST->st_size);
    cJSON_AddStringToObject(O, "MODIFIED", WHEN);
    return O;
}

/* The card is locked. false: no such folder. PATH is a buffer of PATH_SIZE and stays the same. */
static bool FOLDER_READ(char *PATH, cJSON *ITEMS, uint32_t LIMIT, uint32_t FIRST, uint32_t *TOTAL) {
    DIR *D = opendir(PATH);
    size_t N = strlen(PATH);
    if (D == NULL) {
        return false;
    }
    for (struct dirent *E = readdir(D); E != NULL; E = readdir(D)) {
        struct stat ST;
        if (E->d_name[0] == '.') {
            continue;
        }
        if (*TOTAL >= FIRST && *TOTAL < FIRST + LIMIT) {
            snprintf(PATH + N, PATH_SIZE - N, "/%s", E->d_name);
            if (stat(PATH, &ST) != 0) {
                memset(&ST, 0, sizeof(ST)); // shown with size 0
            }
            cJSON *ONE = FILE_JSON(E->d_name, &ST);
            cJSON_AddBoolToObject(ONE, "PROTECTED", PROTECTED(PATH) != NULL); // no button to delete it
            cJSON_AddItemToArray(ITEMS, ONE);
        }
        (*TOTAL)++;
    }
    PATH[N] = '\0';
    closedir(D);
    return true;
}

static esp_err_t FOLDER_GET(httpd_req_t *req) {
    QUERY_t Q;
    char PATH[PATH_SIZE] = MOUNT_POINT;
    uint32_t LIMIT = FILES_PER_PAGE;
    uint32_t FIRST = 0;
    uint32_t TOTAL = 0;
    QUERY_READ(req, &Q);
    if (strstr(Q.TEXT, "PATH=") != NULL && !QUERY_PATH(req, &Q, PATH, sizeof(PATH))) {
        return ESP_OK;
    }
    if (!DCN_API_PAGE(req, FILES_PER_PAGE, &LIMIT, &FIRST) || !CARD_TAKE(req)) {
        return ESP_OK;
    }
    cJSON *D = cJSON_CreateObject();
    cJSON *ITEMS = cJSON_AddArrayToObject(D, "ITEMS");
    bool OK = FOLDER_READ(PATH, ITEMS, LIMIT, FIRST, &TOTAL);
    SD_CARD_Unlock();
    if (!OK) {
        cJSON_Delete(D);
        return DCN_API_REPLY(req, 404, "THE FOLDER IS NOT ON THE SD CARD");
    }
    cJSON_AddStringToObject(D, "PATH", PATH);
    cJSON_AddNumberToObject(D, "LIMIT", LIMIT);
    cJSON_AddNumberToObject(D, "OFFSET", FIRST);
    cJSON_AddNumberToObject(D, "TOTAL", TOTAL);
    cJSON_AddItemToObject(D, "CARD", CARD_JSON());
    return DCN_API_DATA(req, D);
}

/* ==================== deleting ==================== */
/* Files that only the device itself may delete. A short name like ACTIVI~1 could mean one of them.
 * CHANGE 2026-12-30: ~ is only refused where it can hide the activity log. REASON: other files with ~ could not be
 * deleted. */
static const char *PROTECTED(const char *PATH) {
    const char *TOP = PATH + strlen(MOUNT_POINT "/");
    const char *SHORT = strchr(TOP, '~');
    const char *END = strchr(TOP, '/');
    if (strncasecmp(PATH, ACTIVITY_FILES, strlen(ACTIVITY_FILES)) == 0 ||
        (strncasecmp(TOP, "AC", 2) == 0 && SHORT != NULL && (END == NULL || SHORT < END))) {
        return "THE ACTIVITY LOG CANNOT BE DELETED";
    }
    if (strncasecmp(PATH, WAITING_FILES, strlen(WAITING_FILES)) == 0) {
        return "THESE MESSAGES WAIT FOR THE SERVER AND CANNOT BE DELETED";
    }
    return NULL;
}

static const char *DELETE_WHY(void) {
    return errno == EACCES ? "WRITE PROTECTED OR IN USE" : errno == ENOENT ? "NOT THERE ANY MORE" : "CARD ERROR";
}

/* One step in the folder PATH, the card is locked: deletes up to FILES_AT_ONCE files. When a folder is found, PATH goes
 * into it. When nothing is left, the folder itself is deleted and PATH goes back up. NULL: good. */
static const char *FOLDER_STEP(char *PATH, uint32_t *FILES) {
    size_t N = strlen(PATH);
    int COUNT = 0;
    DIR *D = opendir(PATH);
    if (D == NULL) {
        return DELETE_WHY();
    }
    for (struct dirent *E = readdir(D); E != NULL; E = readdir(D)) {
        if (strcmp(E->d_name, ".") == 0 || strcmp(E->d_name, "..") == 0) {
            continue;
        }
        if (snprintf(PATH + N, PATH_SIZE - N, "/%s", E->d_name) >= (int)(PATH_SIZE - N)) {
            closedir(D);
            return "THE NAME IS TOO LONG";
        }
        if (E->d_type == DT_DIR) {
            closedir(D);
            return NULL; // the next step works in this folder
        }
        if (unlink(PATH) != 0) {
            const char *WHY = DELETE_WHY();
            closedir(D);
            return WHY;
        }
        (*FILES)++;
        if (++COUNT == FILES_AT_ONCE) {
            break;
        }
    }
    closedir(D);
    PATH[N] = '\0';
    if (COUNT == FILES_AT_ONCE) {
        return NULL; // perhaps there are more
    }
    if (rmdir(PATH) != 0) {
        return DELETE_WHY();
    }
    *strrchr(PATH, '/') = '\0';
    return NULL;
}

/* PATH is a buffer of PATH_SIZE with the folder. The lock is given back after each step, so batches can save their rows
 * meanwhile. After an error PATH is the file or folder that could not be deleted. NULL: good. */
static const char *FOLDER_DELETE(char *PATH, uint32_t *FILES) {
    size_t TOP = strlen(PATH);
    const char *WHY = NULL;
    for (int BUSY = 0; WHY == NULL && strlen(PATH) >= TOP;) {
        if (!SD_CARD_Lock()) {
            WHY = ++BUSY < LOCK_TRIES ? NULL : "SD CARD IS BUSY, TRY AGAIN";
            continue;
        }
        BUSY = 0;
        WHY = SD_CARD_INITALIZE_SUCCESS_FLAG ? FOLDER_STEP(PATH, FILES) : "THE CARD WAS TAKEN OUT";
        SD_CARD_Unlock();
        vTaskDelay(1);
    }
    return WHY;
}

/* CHANGE 2026-12-30: a folder is deleted with all that is in it, in the task of the jobs.
 * REASON: Czarai: "CHECK FOR FOLDER AND FILE DELETE ERROR". The page offered it, but only files were accepted. */
static void FILE_DELETE(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    char PATH[PATH_SIZE] = "";
    struct stat ST;
    uint32_t FILES = 0;
    DCN_API_QUERY(C->QUERY, "PATH", PATH, sizeof(PATH));
    const char *WHY = PATH_WRONG(PATH);
    size_t N = strlen(PATH);
    if (WHY == NULL && PATH[N - 1] == '/') {
        PATH[N - 1] = '\0';
    }
    if (WHY == NULL && strcmp(PATH, MOUNT_POINT) == 0) {
        WHY = "CHOOSE A FILE OR FOLDER ON THE CARD, NOT THE WHOLE CARD";
    }
    if (WHY != NULL) {
        DCN_REFUSE(A, 400, "%s", WHY);
        return;
    }
    WHY = PROTECTED(PATH);
    if (WHY != NULL) {
        DCN_REFUSE(A, 403, "%s", WHY);
        return;
    }
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG) {
        DCN_REFUSE(A, 503, "NO SD CARD, OR THE CARD CANNOT BE READ");
        return;
    }
    if (!SD_CARD_Lock()) {
        DCN_REFUSE(A, 409, "SD CARD IS BUSY, TRY AGAIN");
        return;
    }
    strlcpy(A->FIELDS, strrchr(PATH, '/') + 1, sizeof(A->FIELDS));
    bool THERE = stat(PATH, &ST) == 0;
    bool FOLDER = THERE && S_ISDIR(ST.st_mode);
    if (THERE && !FOLDER && unlink(PATH) != 0) {
        WHY = DELETE_WHY();
    }
    SD_CARD_Unlock();
    if (!THERE) {
        DCN_REFUSE(A, 404, "THIS FILE OR FOLDER IS NOT ON THE SD CARD");
        return;
    }
    if (FOLDER) {
        WHY = FOLDER_DELETE(PATH, &FILES);
    }
    if (WHY != NULL) {
        ESP_LOGE("FILES", "%s not deleted: %s, errno %d", PATH, WHY, errno);
        DCN_REFUSE(A, 409, "%.100s NOT DELETED: %s", PATH + strlen(MOUNT_POINT), WHY);
    } else if (FOLDER) {
        DCN_SAY(A, "FOLDER AND %" PRIu32 " FILES DELETED", FILES);
    } else {
        DCN_SAY(A, "DELETED");
    }
}

/* ==================== /files/download : the whole file ==================== */

static const char *CONTENT_TYPE(const char *PATH){
    static const struct { const char *END, *TYPE; } T[] = {
        {".csv", "text/csv"}, {".txt", "text/plain"}, {".pdf", "application/pdf"}, {".xls", "application/vnd.ms-excel"}, {".wav", "audio/wav"}, {".mp3", "audio/mpeg"} };
    const char *E = strrchr(PATH, '.');
    for (size_t i = 0; E && i < sizeof(T) / sizeof(T[0]); i++) if (strcasecmp(E, T[i].END) == 0) return T[i].TYPE;
    return "application/octet-stream";
}

/* Reads one part. The file is closed again each time, so new records can be stored during a long download. -1: error */
static int PART_READ(const char *PATH, long AT, char *B, size_t SIZE){
    for (int TRY = 0; !SD_CARD_Lock(); TRY++) if (TRY == 10) return -1;
    int N = -1;
    FILE *F = fopen(PATH, "rb");
    if (F){
        if (fseek(F, AT, SEEK_SET) == 0){ N = fread(B, 1, SIZE, F); if (ferror(F)) N = -1; }
        fclose(F);
    }
    SD_CARD_Unlock();
    return N;
}

static esp_err_t DOWNLOAD_GET(httpd_req_t *req){
    QUERY_t Q;
    char PATH[PATH_SIZE] = "", HEAD[130], VIEW[4];
    QUERY_READ(req, &Q);
    if (!QUERY_PATH(req, &Q, PATH, sizeof(PATH)) || !CARD_TAKE(req)) return ESP_OK;
    bool THERE = FILE_THERE(req, PATH);
    SD_CARD_Unlock();
    if (!THERE) return ESP_OK;
    char *B = MEMORY_GET(DOWNLOAD_PART);
    if (!B) return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    long AT = 0;
    int N = PART_READ(PATH, AT, B, DOWNLOAD_PART);
    esp_err_t r = ESP_OK;
    if (N < 0) DCN_API_REPLY(req, 503, "THE FILE COULD NOT BE READ");
    else {
        snprintf(HEAD, sizeof(HEAD), "%s; filename=\"%.80s\"",
                 DCN_API_QUERY(Q.TEXT, "VIEW", VIEW, sizeof(VIEW)) ? "inline" : "attachment", strrchr(PATH, '/') + 1);
        httpd_resp_set_type(req, CONTENT_TYPE(PATH));
        httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
        httpd_resp_set_hdr(req, "Content-Disposition", HEAD);
        for (; r == ESP_OK && N > 0; N = PART_READ(PATH, AT, B, DOWNLOAD_PART)){ r = httpd_resp_send_chunk(req, B, N); AT += N; }
        if (N < 0) r = ESP_FAIL;                                    // closes the connection: the browser sees a broken download, not a short file
        if (r == ESP_OK) r = httpd_resp_send_chunk(req, NULL, 0);
    }
    free(B);
    return r;
}

/* ==================== /files/page : some rows of a CSV file ==================== */

/* The whole lines in B, which has N bytes from the byte before START on. FROM and TO become their places in B. */
static void LINES_CUT(const char *B, size_t N, bool AT_START, bool AT_END, size_t *FROM, size_t *TO) {
    const char *FIRST = AT_START ? NULL : memchr(B, '\n', N);
    *FROM = AT_START ? 0 : FIRST != NULL ? FIRST - B + 1 : N;
    *TO = N;
    while (!AT_END && *TO > *FROM && B[*TO - 1] != '\n') {
        (*TO)--;
    }
}

/* CHANGE 2026-12-29: in place of /files/rows, which read the file from its start for each page.
 * REASON: Czarai: "READ FROM SD CARD PAGINATION WAY NOT AT ONE TIME ALL". One request is one seek and one read of at
 * most PAGE_MAX bytes, wherever the page is and however long the file is. The browser makes a table of it. */
static esp_err_t PAGE_GET(httpd_req_t *req) {
    QUERY_t Q;
    char PATH[PATH_SIZE] = "", TEXT[3][16] = {"", "", ""};
    struct stat ST = {0};
    QUERY_READ(req, &Q);
    bool BACK = DCN_API_QUERY(Q.TEXT, "BEFORE", TEXT[0], sizeof(TEXT[0]));
    bool NEXT = DCN_API_QUERY(Q.TEXT, "FROM", TEXT[1], sizeof(TEXT[1]));
    long SIZE = DCN_API_QUERY(Q.TEXT, "SIZE", TEXT[2], sizeof(TEXT[2])) ? atol(TEXT[2]) : PAGE_MAX;
    long AT = atol(TEXT[NEXT ? 1 : 0]);
    if (!QUERY_PATH(req, &Q, PATH, sizeof(PATH))) {
        return ESP_OK;
    }
    if ((BACK && NEXT) || AT < 0 || SIZE < PAGE_MIN || SIZE > PAGE_MAX) {
        return DCN_API_REPLY(req, 400, "SEND FROM OR BEFORE AS A PLACE IN THE FILE, AND SIZE FROM 512 TO 8192");
    }
    if (!CARD_TAKE(req)) {
        return ESP_OK;
    }
    bool THERE = FILE_THERE(req, PATH) && stat(PATH, &ST) == 0;
    SD_CARD_Unlock();
    if (!THERE) {
        return ESP_OK;
    }
    long END = NEXT ? AT + SIZE : BACK && AT < ST.st_size ? AT : ST.st_size; // without FROM and BEFORE: the last page
    END = END > ST.st_size ? ST.st_size : END;
    long START = NEXT ? (AT < END ? AT : END) : END > SIZE ? END - SIZE : 0;
    long HEAD = START > 0 ? 1 : 0; // the byte before shows if START is the start of a line
    char *B = MEMORY_GET(END - START + HEAD + 1);
    int N = B != NULL ? PART_READ(PATH, START - HEAD, B, END - START + HEAD) : -1;
    if (N < 0) {
        bool MEMORY = B == NULL;
        free(B);
        return DCN_API_REPLY(req, 503, MEMORY ? "NOT ENOUGH MEMORY" : "THE FILE COULD NOT BE READ");
    }
    size_t FROM = 0, TO = 0;
    LINES_CUT(B, N, HEAD == 0, END == ST.st_size, &FROM, &TO);
    snprintf(TEXT[0], sizeof(TEXT[0]), "%ld", START - HEAD + (long)FROM);
    snprintf(TEXT[1], sizeof(TEXT[1]), "%ld", START - HEAD + (long)TO);
    snprintf(TEXT[2], sizeof(TEXT[2]), "%ld", (long)ST.st_size);
    httpd_resp_set_type(req, "text/csv");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "X-Page-From", TEXT[0]);
    httpd_resp_set_hdr(req, "X-Page-To", TEXT[1]);
    httpd_resp_set_hdr(req, "X-File-Size", TEXT[2]);
    esp_err_t r = httpd_resp_send(req, B + FROM, TO - FROM);
    free(B);
    return r;
}

/* ==================== web addresses ==================== */
void SD_CARD_HTTPD_REGISTER_URI(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/files",
         .PLACE = "FILES",
         .GET = FOLDER_GET,
         .APPLY = FILE_DELETE,
         .METHODS = DCN_DELETE,
         .MODULE = MODULE_FILES,
         .ALSO = {MODULE_REPORT},
         .JOB = true},
        {.URI = "/files/page", .PLACE = "FILES", .GET = PAGE_GET, .MODULE = MODULE_FILES, .ALSO = {MODULE_REPORT}},
        {.URI = "/files/download", .PLACE = "FILES", .GET = DOWNLOAD_GET, .MODULE = MODULE_FILES,
         .ALSO = {MODULE_REPORT}},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}
