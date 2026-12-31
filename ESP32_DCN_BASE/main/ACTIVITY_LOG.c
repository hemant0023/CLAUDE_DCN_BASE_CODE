/*
 * ACTIVITY_LOG.c   (see ACTIVITY_LOG.h)
 */
#include "esp_attr.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "RTC_CONFIGURATION.h"
#include "HEAP_DEBUG.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "cJSON.h"

#include "ACTIVITY_LOG.h"
#include "DCN_API.h"
#include "SD_CARD.h"
#include "SETTINGS_API.h"
#include "SETTINGS_TABLE.h"

static const char *TAG = "ACTIVITY_LOG";

#define LOG_FILE      MOUNT_POINT "/ACTIVITY_LOG.csv"
#define LOG_FILE_OLD  MOUNT_POINT "/ACTIVITY_LOG_OLD.csv"
#define REPEAT_WINDOW_SEC 60

typedef struct {
    uint32_t seq;            /* 0 = unused */
    time_t   when;
    uint32_t uptime_s;
    uint32_t heap;
    char     type[24];
    char     user[17];
    char     message[112];
} ACTIVITY_ENTRY;

/* CHANGE 2026-12-31: in PSRAM, where the board has it.
 * REASON: on the real board only 3 to 36 KB of the internal memory were free. WiFi, TLS and the tasks need it. */
EXT_RAM_BSS_ATTR static ACTIVITY_ENTRY    ring[ACTIVITY_LOG_RING];
static uint32_t          last_seq;      /* newest entry            */
static uint32_t          saved_seq;     /* newest entry on SD card */
static uint32_t          lost_count;    /* overwritten before they were saved */
static uint32_t          repeat_count;  /* same entry again within REPEAT_WINDOW_SEC */
static uint32_t          error_count;   /* since the start */
static SemaphoreHandle_t ring_mutex;
static TaskHandle_t      writer_task;

static void clean_copy(char *out, size_t size, const char *in)
{
    size_t n = 0;
    for (; in && *in && n + 1 < size; in++)
        out[n++] = ((unsigned char)*in < 0x20) ? ' ' : *in;
    out[n] = '\0';
}

static ACTIVITY_ENTRY *add_locked(const char *type, const char *user, const char *message)
{
    ACTIVITY_ENTRY *e = &ring[last_seq % ACTIVITY_LOG_RING];
    if (e->seq != 0 && e->seq > saved_seq) {
        lost_count++;
        saved_seq = e->seq;
    }
    e->seq      = ++last_seq;
    e->when     = time(NULL);
    e->uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);
    /* CHANGE 2026-12-31: the internal memory. REASON: with PSRAM it showed 7.9 MB and hid a shortage. */
    e->heap     = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    clean_copy(e->type, sizeof(e->type), type ? type : "INFO");
    clean_copy(e->user, sizeof(e->user), (user && user[0]) ? user : "SYSTEM");
    clean_copy(e->message, sizeof(e->message), message);
    return e;
}

bool ACTIVITY_LOG(const char *type, const char *user, const char *message)
{
    if (!ring_mutex || xPortInIsrContext()) return false;
    if (!message) message = "";
    if (!type) type = "INFO";
    if (!user || !user[0]) user = "SYSTEM";

    if (xSemaphoreTake(ring_mutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;

    if (strcmp(type, "ERROR") == 0 || strcmp(type, "IO_ERROR") == 0) {
        error_count++;
    }
    /* A fault that repeats every poll must not push everything else out. */
    ACTIVITY_ENTRY *last = last_seq ? &ring[(last_seq - 1) % ACTIVITY_LOG_RING] : NULL;
    uint32_t now_s = (uint32_t)(esp_timer_get_time() / 1000000);
    if (last && now_s - last->uptime_s < REPEAT_WINDOW_SEC &&
        strncmp(last->type, type, sizeof(last->type) - 1) == 0 &&
        strncmp(last->user, user, sizeof(last->user) - 1) == 0 &&
        strncmp(last->message, message, sizeof(last->message) - 1) == 0) {
        repeat_count++;
        xSemaphoreGive(ring_mutex);
        return true;
    }
    if (repeat_count) {
        char text[56];
        snprintf(text, sizeof(text), "Previous entry repeated %lu more times",
                 (unsigned long)repeat_count);
        repeat_count = 0;
        add_locked("REPEATED", "SYSTEM", text);
    }
    add_locked(type, user, message);
    xSemaphoreGive(ring_mutex);

    ESP_LOGI(TAG, "[%s] %s: %s", type, user, message);
    if (writer_task) xTaskNotifyGive(writer_task);
    return true;
}

bool ACTIVITY_LOGF(const char *type, const char *user, const char *format, ...)
{
    char text[sizeof(((ACTIVITY_ENTRY *)0)->message)];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    return ACTIVITY_LOG(type, user, text);
}

static void time_text(time_t when, char *out, size_t size)
{
    struct tm t;
    if (!CLOCK_VALID(when)) {
        strlcpy(out, TIME_NOT_SET_TEXT, size);
        return;
    }
    localtime_r(&when, &t);
    strftime(out, size, "%Y-%m-%d %H:%M:%S", &t);
}

/* CSV cell in quotes; a leading = + - @ would run as a formula in Excel. */
static void csv_cell(FILE *f, const char *text)
{
    fputc('"', f);
    if (strchr("=+-@", text[0]) && text[0]) fputc('\'', f);
    for (; *text; text++) {
        if (*text == '"') fputc('"', f);
        fputc(*text, f);
    }
    fputc('"', f);
}

static void rotate_file(void)
{
    struct stat st;
    ACTIVITY_LOG_SET_t set;                /* two files of this size; a page reads through both */
    SETTINGS_GET(SET_ACTIVITY_LOG, &set);
    if (stat(LOG_FILE, &st) == 0 && st.st_size > (long)set.LOG_SIZE_MB * 1024 * 1024) {
        unlink(LOG_FILE_OLD);
        if (rename(LOG_FILE, LOG_FILE_OLD) != 0) ESP_LOGE(TAG, "Log rotation failed");
    }
}

/* Appends every unsaved entry. Returns false when the card is not usable. */
static bool save_pending(void)
{
    if (!SD_CARD_INITALIZE_SUCCESS_FLAG) return false;
    if (!SD_CARD_Lock()) return false;

    bool ok = false;
    rotate_file();
    FILE *f = fopen(LOG_FILE, "a");
    if (f) {
        fseek(f, 0, SEEK_END);
        if (ftell(f) == 0) fputs("SEQ,DATE_TIME,UPTIME_S,FREE_HEAP,TYPE,USER,MESSAGE\n", f);

        static ACTIVITY_ENTRY e;       /* only used under the SD card lock */
        uint32_t written = 0, lost = 0;
        for (;;) {
            bool found = false;
            if (xSemaphoreTake(ring_mutex, pdMS_TO_TICKS(100)) != pdTRUE) break;
            uint32_t next = (written > saved_seq ? written : saved_seq) + 1;
            if (next <= last_seq) {
                e = ring[(next - 1) % ACTIVITY_LOG_RING];
                found = e.seq == next;
            }
            if (lost_count) { lost = lost_count; lost_count = 0; }
            xSemaphoreGive(ring_mutex);
            if (!found) break;

            char when[24];
            time_text(e.when, when, sizeof(when));
            if (lost) {
                fprintf(f, "0,\"%s\",,,\"LOG_LOST\",\"SYSTEM\",\"%lu entries lost before they were saved\"\n",
                        when, (unsigned long)lost);
                lost = 0;
            }
            fprintf(f, "%lu,\"%s\",%lu,%lu,", (unsigned long)e.seq, when,
                    (unsigned long)e.uptime_s, (unsigned long)e.heap);
            csv_cell(f, e.type);    fputc(',', f);
            csv_cell(f, e.user);    fputc(',', f);
            csv_cell(f, e.message); fputc('\n', f);
            written = e.seq;
        }
        ok = !ferror(f);
        if (fclose(f) != 0) ok = false;
        if (ok && written && xSemaphoreTake(ring_mutex, pdMS_TO_TICKS(500)) == pdTRUE) {
            if (written > saved_seq) saved_seq = written;
            xSemaphoreGive(ring_mutex);
        }
    }
    SD_CARD_Unlock();
    return ok;
}

static void writer(void *arg)
{
    (void)arg;
    bool failed = false;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10000));
        vTaskDelay(pdMS_TO_TICKS(200));        /* collect a burst into one write */
        if (saved_seq == last_seq) continue;
        if (save_pending()) {
            failed = false;
        } else if (SD_CARD_INITALIZE_SUCCESS_FLAG && !failed) {
            failed = true;
            ESP_LOGE(TAG, "SD card write failed, entries stay in RAM");
        }
    }
}

uint32_t ACTIVITY_LOG_ERRORS(void)
{
    return error_count;
}

const char *ACTIVITY_LOG_RESET_REASON(void)
{
    static const char *const reasons[] = {
        "UNKNOWN", "POWER_ON", "EXTERNAL_PIN", "SOFTWARE", "PANIC", "INTERRUPT_WATCHDOG",
        "TASK_WATCHDOG", "OTHER_WATCHDOG", "DEEP_SLEEP", "BROWNOUT", "SDIO"};
    unsigned r = (unsigned)esp_reset_reason();
    return r < sizeof(reasons) / sizeof(reasons[0]) ? reasons[r] : "OTHER";
}

esp_err_t ACTIVITY_LOG_INIT(void)
{
    if (ring_mutex) return ESP_OK;
    ring_mutex = xSemaphoreCreateMutex();
    if (!ring_mutex) return ESP_ERR_NO_MEM;
    if (xTaskCreate(writer, "ACTIVITY_LOG", 4096, NULL, tskIDLE_PRIORITY + 1, &writer_task) != pdPASS) {
        writer_task = NULL;                    /* RAM log still works */
        ESP_LOGE(TAG, "Writer task creation failed");
        return ESP_ERR_NO_MEM;
    }
    ACTIVITY_LOGF("BOOT", "SYSTEM", "Started, last reset reason: %s", ACTIVITY_LOG_RESET_REASON());
    return ESP_OK;
}

bool ACTIVITY_LOG_FLUSH(uint32_t timeout_ms)
{
    if (!ring_mutex) return false;
    uint32_t target = last_seq;
    TickType_t start = xTaskGetTickCount();
    while (saved_seq < target) {
        if (!SD_CARD_INITALIZE_SUCCESS_FLAG) return false;
        if (xTaskGetTickCount() - start >= pdMS_TO_TICKS(timeout_ms)) return false;
        if (writer_task) xTaskNotifyGive(writer_task);
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return true;
}

void ACTIVITY_LOG_RESTART(const char *user, const char *reason)
{
    ACTIVITY_LOG("RESTART", user, reason);
    ACTIVITY_LOG_FLUSH(1500);
    esp_restart();
    for (;;) {}
}

static void restart_task(void *arg){ vTaskDelay(pdMS_TO_TICKS(1500)); ACTIVITY_LOG_RESTART("SYSTEM", (const char *)arg); }

void ACTIVITY_LOG_RESTART_SOON(const char *reason)
{
    if (xTaskCreate(restart_task, "restart", 4096, (void *)reason, 5, NULL) != pdPASS) ACTIVITY_LOG_RESTART("SYSTEM", reason);
}

/* ------------------------------------------------------- reading page by page */

typedef struct {
    ACTIVITY_ENTRY e;
    char           when[24];
} LINE_t;

/* One cell of a CSV line. Returns the start of the next cell. */
static const char *cell(const char *p, char *out, size_t size)
{
    size_t n = 0;
    bool quoted = *p == '"';
    if (quoted) p++;
    for (; *p && (quoted || *p != ','); p++) {
        if (quoted && *p == '"') {
            if (p[1] != '"') { p++; break; }
            p++;
        }
        if (n + 1 < size) out[n++] = *p;
    }
    out[n] = '\0';
    if (out[0] == '\'' && out[1] && strchr("=+-@", out[1])) memmove(out, out + 1, n);      /* added by csv_cell */
    return *p == ',' ? p + 1 : p;
}

static bool parse_line(const char *text, LINE_t *l)
{
    char number[12];
    if (text[0] < '0' || text[0] > '9') return false;                                       /* the heading */
    memset(l, 0, sizeof(*l));
    text = cell(text, number, sizeof(number));       l->e.seq = strtoul(number, NULL, 10);
    text = cell(text, l->when, sizeof(l->when));
    text = cell(text, number, sizeof(number));       l->e.uptime_s = strtoul(number, NULL, 10);
    text = cell(text, number, sizeof(number));       l->e.heap = strtoul(number, NULL, 10);
    text = cell(text, l->e.type, sizeof(l->e.type));
    text = cell(text, l->e.user, sizeof(l->e.user));
    cell(text, l->e.message, sizeof(l->e.message));
    return l->when[0] && l->e.type[0];
}

/* FROM and TO as text: dates of this form can be compared as they are. */
typedef struct { const ACTIVITY_PAGE_t *q; char from[24], to[24]; } FILTER_t;

static bool matches(const FILTER_t *f, const LINE_t *l)
{
    return (!f->q->TYPE[0] || strcmp(f->q->TYPE, l->e.type) == 0) &&
           (!f->q->PREFIX[0] || strncmp(f->q->PREFIX, l->e.message, strlen(f->q->PREFIX)) == 0) &&
           (!f->from[0] || strcmp(l->when, f->from) >= 0) && (!f->to[0] || strcmp(l->when, f->to) <= 0);
}

static cJSON *entry_json(const LINE_t *l)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddNumberToObject(o, "SEQ", l->e.seq);
    cJSON_AddStringToObject(o, "DATE_TIME", l->when);
    cJSON_AddNumberToObject(o, "UPTIME_S", l->e.uptime_s);
    cJSON_AddNumberToObject(o, "FREE_HEAP", l->e.heap);
    cJSON_AddStringToObject(o, "TYPE", l->e.type);
    cJSON_AddStringToObject(o, "USER", l->e.user);
    cJSON_AddStringToObject(o, "MESSAGE", l->e.message);
    return o;
}

static void page_from_ram(const FILTER_t *f, LINE_t *l, cJSON *list, uint32_t *total)
{
    uint32_t seq = last_seq;
    for (int i = 0; i < ACTIVITY_LOG_RING && seq; i++, seq--) {
        if (xSemaphoreTake(ring_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return;
        l->e = ring[(seq - 1) % ACTIVITY_LOG_RING];
        xSemaphoreGive(ring_mutex);
        if (l->e.seq != seq) continue;                            /* overwritten meanwhile */
        time_text(l->e.when, l->when, sizeof(l->when));
        if (!matches(f, l)) continue;
        if (*total >= f->q->OFFSET && *total < f->q->OFFSET + f->q->COUNT) cJSON_AddItemToArray(list, entry_json(l));
        (*total)++;
    }
}

enum { BLOCK = 8192, BLOCKS_PER_LOCK = 8, LINE_MAX_ = 400, SCAN_MAX = 2 * 1024 * 1024 };

/* CHANGE 2026-12-28: only the newest 2 MB are searched. The whole files can be downloaded.
 * REASON: with LOG_SIZE_MB = 50 one page read 100 MB, and the web pages stood still for minutes.
 * Gives the place in each file where the search starts. */
static void scan_from(long *old_from, long *new_from) {
    struct stat st;
    long size = 0, old_size = 0;
    if (SD_CARD_Lock()) {
        if (stat(LOG_FILE, &st) == 0) size = st.st_size;
        if (stat(LOG_FILE_OLD, &st) == 0) old_size = st.st_size;
        SD_CARD_Unlock();
    }
    long rest = size < SCAN_MAX ? SCAN_MAX - size : 0;
    *new_from = size > SCAN_MAX ? size - SCAN_MAX : 0;
    *old_from = old_size > rest ? old_size - rest : 0;
}

/* Reads one file from start to end. places[] keeps where the newest `keep` matching lines start; `old`
   marks those of the older file. The card is released every 64 KB, so logging goes on. */
static bool scan_file(const char *path, uint32_t old, long from, const FILTER_t *f, LINE_t *l, char *buf,
                      uint32_t *places, uint32_t keep, uint32_t *total) {
    long at = from;      /* place of buf[0] in the file */
    bool cut = from > 0; /* the first line may not be whole */
    size_t have = 0;
    for (bool more = true; more;) {
        if (!SD_CARD_INITALIZE_SUCCESS_FLAG || !SD_CARD_Lock()) return false;
        FILE *file = fopen(path, "r");
        if (!file || fseek(file, at + have, SEEK_SET) != 0) {
            if (file) fclose(file);
            SD_CARD_Unlock();
            return at > from;
        }
        for (int i = 0; i < BLOCKS_PER_LOCK && more; i++) {
            size_t n = fread(buf + have, 1, BLOCK - have, file);
            more = n > 0;
            have += n;
            char *start = buf, *end;
            while ((end = memchr(start, '\n', buf + have - start))) {
                *end = '\0';
                if (!cut && parse_line(start, l) && matches(f, l))
                    places[(*total)++ % keep] = (uint32_t)(at + (start - buf)) | old;
                cut = false;
                start = end + 1;
            }
            if (start == buf && have == BLOCK) start = buf + have;                          /* damaged: no line is that long */
            have -= start - buf;
            at += start - buf;
            memmove(buf, start, have);
        }
        fclose(file);
        SD_CARD_Unlock();
    }
    return true;
}

static bool page_from_card(const FILTER_t *f, LINE_t *l, cJSON *list, uint32_t *total)
{
    long old_from, new_from;
    const uint32_t OLD = 1u << 31, keep = f->q->OFFSET + f->q->COUNT;
    char *buf = heap_caps_malloc_prefer(BLOCK, 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_8BIT);
    uint32_t *places = heap_caps_malloc_prefer(keep * sizeof(*places), 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_8BIT);
    bool ok = buf && places;
    if (ok) {
        scan_from(&old_from, &new_from);
        scan_file(LOG_FILE_OLD, OLD, old_from, f, l, buf, places, keep,
                  total); /* not there before the first rotation */
        ok = scan_file(LOG_FILE, 0, new_from, f, l, buf, places, keep, total);
    }
    if (ok && *total > f->q->OFFSET && SD_CARD_Lock()) {
        FILE *file = NULL;
        uint32_t open = 2, last = *total - f->q->OFFSET, first = last > f->q->COUNT ? last - f->q->COUNT : 0;
        for (uint32_t i = last; i > first; i--) {
            uint32_t p = places[(i - 1) % keep], old = p >> 31;
            if (old != open) {
                if (file) fclose(file);
                file = fopen(old ? LOG_FILE_OLD : LOG_FILE, "r");
                open = old;
            }
            if (file && fseek(file, p & ~OLD, SEEK_SET) == 0 && fgets(buf, LINE_MAX_, file)) {
                buf[strcspn(buf, "\r\n")] = '\0';
                if (parse_line(buf, l)) cJSON_AddItemToArray(list, entry_json(l));
            }
        }
        if (file) fclose(file);
        SD_CARD_Unlock();
    }
    free(buf); free(places);
    return ok;
}

cJSON *ACTIVITY_LOG_PAGE(const ACTIVITY_PAGE_t *q, uint32_t *total, bool *from_card)
{
    LINE_t *l = MEMORY_GET(sizeof(*l));
    cJSON *list = cJSON_CreateArray();
    FILTER_t f = {.q = q};
    if (q->FROM) time_text(q->FROM, f.from, sizeof(f.from));
    if (q->TO) time_text(q->TO, f.to, sizeof(f.to));
    *total = 0;
    bool card = q->CARD && SD_CARD_INITALIZE_SUCCESS_FLAG;
    if (l && list) {
        if (card) {
            ACTIVITY_LOG_FLUSH(1000);                             /* the newest entries too */
            card = page_from_card(&f, l, list, total);
        }
        if (!card) {
            *total = 0;
            page_from_ram(&f, l, list, total);
        }
    }
    free(l);
    if (from_card) *from_card = card;
    return list;
}

bool ACTIVITY_LOG_PAGE_QUERY(httpd_req_t *req, ACTIVITY_PAGE_t *q, char *why, size_t size)
{
    static const struct { const char *key; uint32_t low, high; } numbers[] = {
        {"OFFSET", 0, 20000}, {"LIMIT", 1, 100}, {"FROM", 0, UINT32_MAX}, {"TO", 0, UINT32_MAX}};
    uint32_t *const out[] = {&q->OFFSET, &q->COUNT, &q->FROM, &q->TO};
    char query[160] = "", value[24];
    httpd_req_get_url_query_str(req, query, sizeof(query));
    for (size_t i = 0; i < 4; i++) {
        if (!DCN_API_QUERY(query, numbers[i].key, value, sizeof(value)) || !value[0]) continue;
        char *end;
        unsigned long long n = strtoull(value, &end, 10);
        if (value[0] < '0' || value[0] > '9' || *end || n < numbers[i].low || n > numbers[i].high) {
            snprintf(why, size, "%s MUST BE A WHOLE NUMBER FROM %lu TO %lu", numbers[i].key, (unsigned long)numbers[i].low, (unsigned long)numbers[i].high);
            return false;
        }
        *out[i] = n;
    }
    DCN_API_QUERY(query, "TYPE", q->TYPE, sizeof(q->TYPE));
    if (DCN_API_QUERY(query, "SOURCE", value, sizeof(value))) q->CARD = strcmp(value, "CARD") == 0;
    return true;
}

/* ------------------------------------------------------------------ HTTP */

static esp_err_t send_file(httpd_req_t *req, const char *path)
{
    char *buf = MEMORY_GET(1024);
    if (!buf) return DCN_API_REPLY(req, 503, "NOT ENOUGH MEMORY");
    esp_err_t r = ESP_OK;
    long offset = 0;
    bool started = false;
    /* The card is locked per block, so a slow client cannot stop other logging. */
    for (;;) {
        size_t n = 0;
        bool opened = false;
        if (SD_CARD_INITALIZE_SUCCESS_FLAG && SD_CARD_Lock()) {
            FILE *f = fopen(path, "r");
            if (f) {
                opened = true;
                if (fseek(f, offset, SEEK_SET) == 0) n = fread(buf, 1, 1024, f);
                fclose(f);
            }
            SD_CARD_Unlock();
        }
        if (!opened) {
            free(buf);
            if (!started) return DCN_API_REPLY(req, 404, "LOG FILE OR SD CARD NOT AVAILABLE");
            return ESP_FAIL;                   /* closes the socket: truncated on purpose */
        }
        if (!started) {
            started = true;
            httpd_resp_set_type(req, "text/csv");
            httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=ACTIVITY_LOG.csv");
        }
        if (n == 0) break;
        r = httpd_resp_send_chunk(req, buf, n);
        if (r != ESP_OK) break;
        offset += n;
    }
    free(buf);
    if (r == ESP_OK) r = httpd_resp_send_chunk(req, NULL, 0);
    return r;
}

static esp_err_t log_get(httpd_req_t *req)
{
    ACTIVITY_PAGE_t q = {.COUNT = ACTIVITY_LOG_RING};
    ACTIVITY_LOG_SET_t set;
    if (DCN_API_QUERY_IS(req, "SCHEMA") || DCN_API_QUERY_IS(req, "DEFAULTS")) return SETTINGS_PAGE_GET(req);
    char query[160] = "", source[8] = "", why[100];
    httpd_req_get_url_query_str(req, query, sizeof(query));
    DCN_API_QUERY(query, "SOURCE", source, sizeof(source));
    if (strcmp(source, "FILE") == 0) return send_file(req, LOG_FILE);
    if (strcmp(source, "OLD") == 0)  return send_file(req, LOG_FILE_OLD);
    if (!ACTIVITY_LOG_PAGE_QUERY(req, &q, why, sizeof(why))) return DCN_API_REPLY(req, 400, why);

    uint32_t total;
    bool card;
    cJSON *list = ACTIVITY_LOG_PAGE(&q, &total, &card), *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "SD_CARD", SD_CARD_INITALIZE_SUCCESS_FLAG);
    cJSON_AddNumberToObject(root, "NOT_SAVED", last_seq - saved_seq);
    cJSON_AddStringToObject(root, "SOURCE", card ? "CARD" : "RAM");
    cJSON_AddNumberToObject(root, "TOTAL", total);
    cJSON_AddNumberToObject(root, "LIMIT", q.COUNT);
    cJSON_AddNumberToObject(root, "OFFSET", q.OFFSET);
    cJSON_AddItemToObject(root, "ENTRIES", list);
    SETTINGS_GET(SET_ACTIVITY_LOG, &set);
    cJSON_AddItemToObject(root, "SETTINGS", SETTINGS_JSON(SET_ACTIVITY_LOG, &set));
    return DCN_API_DATA(req, root);
}

void ACTIVITY_LOG_HTTP_REGISTER(void)
{
    static const SETTINGS_PAGE_t page = {.ID = SET_ACTIVITY_LOG};
    static const DCN_ROUTE_t routes[] = {
        {.URI = "/activity-log", .PLACE = "ACTIVITY_LOG", .GET = log_get, .APPLY = SETTINGS_PAGE_APPLY,
         .METHODS = DCN_PUT | DCN_DELETE, .MODULE = MODULE_ACTIVITY_LOG, .MORE = &page},
    };
    DCN_API_REGISTER(routes, 1);
}
