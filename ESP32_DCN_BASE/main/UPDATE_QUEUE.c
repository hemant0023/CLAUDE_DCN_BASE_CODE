/*
 * UPDATE_QUEUE.c - see UPDATE_QUEUE.h
 */
#include "UPDATE_QUEUE.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ACTIVITY_LOG.h"
#include "FCC_OTA.h"

#define JOBS 8
#define LOCK_WAIT_MS 1000
#define TASK_STACK 6144

typedef enum { JOB_FREE, JOB_QUEUED, JOB_RUNNING, JOB_DONE, JOB_FAILED } JOB_STATE_t;
static const char *const STATES[] = {"", "QUEUED", "RUNNING", "DONE", "FAILED"};

typedef struct {
    uint32_t NUMBER;
    JOB_STATE_t STATE;
    const DCN_ROUTE_t *ROUTE;
    char METHOD[8];
    char PATH[64];
    char *QUERY; // exactly as long as the address
    char USER_ID[USER_ID_MAX_LEN + 1];
    uint32_t LOGIN_NUMBER;
    time_t CREATED;
    time_t FINISHED;
    cJSON *BODY;   // may hold a password, so it is cleared after the run
    cJSON *ANSWER; // in the format of the API
} JOB_t;

static const char *TAG = "JOBS";
static JOB_t JOB[JOBS];
static uint32_t LAST_NUMBER;
static SemaphoreHandle_t LOCK;
static TaskHandle_t TASK;

static bool TAKE(void) {
    return LOCK != NULL && xSemaphoreTake(LOCK, pdMS_TO_TICKS(LOCK_WAIT_MS)) == pdTRUE;
}
static void GIVE(void) {
    xSemaphoreGive(LOCK);
}

static void BODY_CLEAR(cJSON *B) {
    for (cJSON *V = B != NULL ? B->child : NULL; V != NULL; V = V->next) {
        if (cJSON_IsString(V)) {
            memset(V->valuestring, 0, strlen(V->valuestring));
        }
    }
    cJSON_Delete(B);
}

/* The lock is taken. */
static void JOB_CLEAR(JOB_t *J) {
    BODY_CLEAR(J->BODY);
    cJSON_Delete(J->ANSWER);
    free(J->QUERY);
    memset(J, 0, sizeof(*J));
}

/* A free place, else the oldest finished job. The lock is taken. NULL: all are waiting or running. */
static JOB_t *PLACE_FIND(void) {
    JOB_t *OLD = NULL;
    for (int i = 0; i < JOBS; i++) {
        if (JOB[i].STATE == JOB_FREE) {
            return &JOB[i];
        }
        if (JOB[i].STATE >= JOB_DONE && (OLD == NULL || JOB[i].NUMBER < OLD->NUMBER)) {
            OLD = &JOB[i];
        }
    }
    return OLD;
}

void UPDATE_QUEUE_ADD(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    cJSON *BODY = C->BODY != NULL ? cJSON_Duplicate(C->BODY, true) : NULL;
    cJSON *D = cJSON_CreateObject();
    char *QUERY = strdup(C->QUERY);
    if (D == NULL || QUERY == NULL || (C->BODY != NULL && BODY == NULL)) {
        DCN_REFUSE(A, 503, "NOT ENOUGH MEMORY");
    } else if (TASK == NULL || !TAKE()) {
        DCN_REFUSE(A, 503, "JOBS CANNOT RUN NOW, TRY AGAIN");
    } else {
        JOB_t *J = PLACE_FIND();
        if (J == NULL) {
            DCN_REFUSE(A, 429, "TOO MANY JOBS ARE WAITING");
            A->RETRY_AFTER_S = 5;
        } else {
            char ADDRESS[40];
            JOB_CLEAR(J);
            J->NUMBER = ++LAST_NUMBER;
            J->ROUTE = C->ROUTE;
            strlcpy(J->METHOD, C->METHOD, sizeof(J->METHOD));
            strlcpy(J->PATH, C->PATH, sizeof(J->PATH));
            J->QUERY = QUERY;
            QUERY = NULL;
            strlcpy(J->USER_ID, C->USER->USER_ID, sizeof(J->USER_ID));
            J->LOGIN_NUMBER = C->USER->LOGIN_NUMBER;
            J->CREATED = time(NULL);
            J->BODY = BODY;
            BODY = NULL;
            J->STATE = JOB_QUEUED;
            snprintf(ADDRESS, sizeof(ADDRESS), DCN_API_BASE "/jobs/%lu", (unsigned long)J->NUMBER);
            cJSON_AddNumberToObject(D, "JOB", J->NUMBER);
            cJSON_AddStringToObject(D, "ADDRESS", ADDRESS);
            A->STATUS = 202;
            A->DATA = D;
            D = NULL;
            DCN_SAY(A, "STARTED");
        }
        GIVE();
        xTaskNotifyGive(TASK);
    }
    BODY_CLEAR(BODY);
    free(QUERY);
    cJSON_Delete(D);
}

/* ==================== the task ==================== */
/* The number of the oldest waiting job, which is running then. OUT is a copy, its BODY belongs to the caller. */
static bool NEXT_TAKE(JOB_t *OUT) {
    JOB_t *J = NULL;
    if (!TAKE()) {
        return false;
    }
    for (int i = 0; i < JOBS; i++) {
        if (JOB[i].STATE == JOB_QUEUED && (J == NULL || JOB[i].NUMBER < J->NUMBER)) {
            J = &JOB[i];
        }
    }
    if (J != NULL) {
        J->STATE = JOB_RUNNING;
        *OUT = *J;
        J->BODY = NULL;
    }
    GIVE();
    return J != NULL;
}

static void JOB_END(uint32_t NUMBER, bool GOOD, cJSON *ANSWER) {
    while (!TAKE()) { // the answer must not get lost
        ESP_LOGW(TAG, "waiting for the list");
    }
    for (int i = 0; i < JOBS; i++) {
        if (JOB[i].NUMBER == NUMBER && JOB[i].STATE == JOB_RUNNING) {
            JOB[i].ANSWER = ANSWER;
            JOB[i].STATE = GOOD ? JOB_DONE : JOB_FAILED;
            JOB[i].FINISHED = time(NULL);
            ANSWER = NULL;
        }
    }
    GIVE();
    cJSON_Delete(ANSWER);
}

static void JOB_RUN(JOB_t *J) {
    AUTH_CONTEXT_t U = {0};
    DCN_ANSWER_t A = {0};
    const DCN_ROUTE_t *R = J->ROUTE;
    DCN_CHANGE_t C = {.ROUTE = R, .METHOD = J->METHOD, .PATH = J->PATH, .QUERY = J->QUERY, .BODY = J->BODY, .USER = &U};
    /* The user may be gone or have fewer rights now. */
    bool MAY = USERS_CONTEXT(J->USER_ID, J->LOGIN_NUMBER, &U) &&
               (R->ACCESS == ACCESS_LOGIN || USER_MAY(&U, R->MODULE, R->RIGHT != 0 ? R->RIGHT : RIGHT_CONFIGURE));
    if (MAY) {
        DCN_API_RUN(&C, &A);
    } else {
        A.PLACE = R->PLACE;
        DCN_REFUSE(&A, 403, "THE USER DOES NOT HAVE THE RIGHT ANY MORE");
        ACTIVITY_LOGF("REFUSED", J->USER_ID, "%s %s: job without right", J->METHOD, R->PLACE);
    }
    bool GOOD = A.STATUS < 400;
    BODY_CLEAR(J->BODY);
    J->BODY = NULL;
    JOB_END(J->NUMBER, GOOD, DCN_API_ANSWER_JSON(&A));
}

static void JOBS_TASK(void *ARG) {
    (void)ARG;
    static JOB_t NOW; // only for this task
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000));
        while (NEXT_TAKE(&NOW)) {
            JOB_RUN(&NOW);
        }
        FCC_OTA_SEARCH_WORK(); // looks at the time, and searches when it is due
    }
}

/* ==================== web addresses ==================== */
static bool MAY_SEE(const JOB_t *J, const AUTH_CONTEXT_t *U) {
    return J->STATE != JOB_FREE && (U->ROLE == ROLE_MASTER_ADMIN || strcmp(J->USER_ID, U->USER_ID) == 0);
}

static cJSON *JOB_JSON(const JOB_t *J, bool WITH_ANSWER) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddNumberToObject(O, "JOB", J->NUMBER);
    cJSON_AddStringToObject(O, "STATE", STATES[J->STATE]);
    cJSON_AddStringToObject(O, "PLACE", J->ROUTE->PLACE);
    cJSON_AddStringToObject(O, "USER_ID", J->USER_ID);
    cJSON_AddNumberToObject(O, "CREATED", (double)J->CREATED);
    if (J->STATE >= JOB_DONE) {
        cJSON_AddNumberToObject(O, "FINISHED", (double)J->FINISHED);
    }
    if (WITH_ANSWER && J->ANSWER != NULL) {
        cJSON_AddItemToObject(O, "ANSWER", cJSON_Duplicate(J->ANSWER, true));
    }
    return O;
}

static uint32_t NUMBER_OF(const char *PATH) {
    const char *T = PATH + strlen("/jobs/");
    char *END;
    unsigned long N = strtoul(T, &END, 10);
    return T[0] >= '0' && T[0] <= '9' && (*END == '\0' || *END == '?') ? N : 0;
}

/* The lock is taken. */
static JOB_t *JOB_FIND(uint32_t NUMBER, const AUTH_CONTEXT_t *U) {
    for (int i = 0; i < JOBS; i++) {
        if (NUMBER != 0 && JOB[i].NUMBER == NUMBER && MAY_SEE(&JOB[i], U)) {
            return &JOB[i];
        }
    }
    return NULL;
}

static esp_err_t ONE_GET(httpd_req_t *req) {
    cJSON *D = NULL;
    if (!TAKE()) {
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    JOB_t *J = JOB_FIND(NUMBER_OF(req->uri + strlen(DCN_API_BASE)), DCN_API_USER(req));
    if (J != NULL) {
        D = JOB_JSON(J, true);
    }
    GIVE();
    return J != NULL ? DCN_API_DATA(req, D) : DCN_API_REPLY(req, 404, "THIS JOB DOES NOT EXIST");
}

static esp_err_t LIST_GET(httpd_req_t *req) {
    cJSON *D = cJSON_CreateObject();
    cJSON *L = cJSON_AddArrayToObject(D, "JOBS");
    if (!TAKE()) {
        cJSON_Delete(D);
        return DCN_API_REPLY(req, 503, "BUSY, TRY AGAIN");
    }
    for (int i = 0; i < JOBS; i++) {
        if (MAY_SEE(&JOB[i], DCN_API_USER(req))) {
            cJSON_AddItemToArray(L, JOB_JSON(&JOB[i], false));
        }
    }
    GIVE();
    cJSON_AddNumberToObject(D, "TOTAL", cJSON_GetArraySize(L));
    return DCN_API_DATA(req, D);
}

static void JOB_CANCEL(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    if (!TAKE()) {
        DCN_REFUSE(A, 503, "BUSY, TRY AGAIN");
        return;
    }
    JOB_t *J = JOB_FIND(NUMBER_OF(C->PATH), C->USER);
    if (J == NULL) {
        DCN_REFUSE(A, 404, "THIS JOB DOES NOT EXIST");
    } else if (J->STATE != JOB_QUEUED) {
        DCN_REFUSE(A, 409, J->STATE == JOB_RUNNING ? "THE JOB IS RUNNING" : "THE JOB HAS ENDED");
    } else {
        JOB_CLEAR(J);
        DCN_SAY(A, "STOPPED");
    }
    GIVE();
}

void UPDATE_QUEUE_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/jobs", .PLACE = "JOBS", .GET = LIST_GET, .ACCESS = ACCESS_LOGIN},
        {.URI = "/jobs/*",
         .PLACE = "JOBS",
         .GET = ONE_GET,
         .APPLY = JOB_CANCEL,
         .METHODS = DCN_DELETE,
         .ACCESS = ACCESS_LOGIN},
    };
    DCN_API_REGISTER(R, sizeof(R) / sizeof(R[0]));
}

esp_err_t UPDATE_QUEUE_START(void) {
    if (TASK != NULL) {
        return ESP_OK;
    }
    if (LOCK == NULL) {
        LOCK = xSemaphoreCreateMutex();
    }
    if (LOCK == NULL || xTaskCreate(JOBS_TASK, "JOBS", TASK_STACK, NULL, tskIDLE_PRIORITY + 2, &TASK) != pdPASS) {
        TASK = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
