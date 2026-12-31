/*
 * DEVICE_SCAN.c
 *
 * One task reads all devices, one after the other: always the one that waits longest. Values with addresses next to
 * each other are read with one request. A device that does not answer is asked less often, so it does not slow down
 * the others on the same line.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "APP_DEVICE.h"
#include "CALCULATION.h"
#include "HEAP_DEBUG.h"
#include "MODBUS_CONFIGURATION.h"

#define TAG "SCAN"
#define BITS_MAX 256 // coils or inputs in one read

/* Points FROM to the result are read together. */
static int BLOCK_END(const SCAN_JOB_t *J, int FROM, uint32_t *REGISTERS) {
    const POINT_t *A = &J->POINTS[J->ORDER[FROM]];
    bool BITS = A->FUNCTION <= READ_DISCRETE_INPUTS;
    uint32_t MAX = BITS ? BITS_MAX : J->MAX_REGISTERS;
    uint32_t END = A->ADDRESS + POINT_REGISTERS(A->TYPE);
    int i = FROM + 1;
    for (; i < J->COUNT; i++) {
        const POINT_t *P = &J->POINTS[J->ORDER[i]];
        uint32_t NEW = P->ADDRESS + POINT_REGISTERS(P->TYPE);
        if (P->FUNCTION != A->FUNCTION || P->ADDRESS > END + J->READ_GAPS || NEW - A->ADDRESS > MAX) {
            break;
        }
        END = NEW > END ? NEW : END;
    }
    *REGISTERS = END - A->ADDRESS;
    return i;
}

static void BLOCK_VALUES(SCAN_JOB_t *J, int FROM, int TO, const uint16_t *R, bool OK) {
    uint16_t FIRST = J->POINTS[J->ORDER[FROM]].ADDRESS;
    for (int i = FROM; i < TO; i++) {
        const POINT_t *P = &J->POINTS[J->ORDER[i]];
        VALUE_t *V = &J->VALUES[J->ORDER[i]];
        double NEW = OK ? POINT_DECODE(P, R + (P->ADDRESS - FIRST)) : 0;
        if (!OK) {
            V->STATE = V->STATE == VALUE_NONE ? VALUE_ERROR : V->STATE == VALUE_GOOD ? VALUE_OLD : V->STATE;
        } else if (!isfinite(NEW)) {
            V->STATE = VALUE_ERROR; // the device sends "no number", for example without a sensor
        } else {
            V->VALUE = NEW;
            V->AT_S = esp_timer_get_time() / 1000000;
            V->STATE = VALUE_GOOD;
        }
    }
}

static void DEVICE_READ(SCAN_JOB_t *J, uint16_t *R) {
    MODBUS_SLAVE_t S = J->SLAVE;
    S.RETRIES = J->LOST ? 1 : 0;
    bool SILENT = false;
    for (int i = 0; i < J->COUNT;) {
        uint32_t N;
        const char *WHY = NULL;
        int TO = BLOCK_END(J, i, &N);
        const POINT_t *A = &J->POINTS[J->ORDER[i]];
        bool OK = !SILENT && REGISTER_READ_MODBUS_RTU(&S, A->FUNCTION, A->ADDRESS, N, R, &WHY);
        if (OK) {
            J->ANSWERED = true;
        } else if (!SILENT) {
            J->WHY = WHY != NULL ? WHY : "NOT READ";
            /* A slave that refuses one address is there. After silence the rest is not tried. */
            SILENT = !MODBUS_REFUSED(J->WHY);
            J->ANSWERED = J->ANSWERED || !SILENT;
        }
        BLOCK_VALUES(J, i, TO, R, OK);
        i = TO;
    }
}

static bool VALUE_OF(const char *NAME, double *OUT, void *ARG) {
    const SCAN_JOB_t *J = ARG;
    for (int i = 0; i < J->POINT_COUNT; i++) {
        if (strcasecmp(J->POINTS[i].NAME, NAME) == 0) {
            *OUT = J->VALUES[i].VALUE;
            return J->VALUES[i].STATE == VALUE_GOOD;
        }
    }
    return false;
}

/* The calculated values, in the order of the template. Without all its values one is OLD or ERROR. */
static void CALCULATE_ALL(SCAN_JOB_t *J) {
    for (int i = 0; i < J->POINT_COUNT; i++) {
        const POINT_t *P = &J->POINTS[i];
        VALUE_t *V = &J->VALUES[i];
        double NEW;
        if (P->FUNCTION != 0 || !P->USED) {
            continue;
        }
        if (CALCULATE(P->FORMULA, VALUE_OF, J, &NEW) == NULL) {
            V->VALUE = NEW * P->SCALE + P->OFFSET;
            V->AT_S = esp_timer_get_time() / 1000000;
            V->STATE = VALUE_GOOD;
        } else {
            V->STATE = V->STATE == VALUE_GOOD ? VALUE_OLD : V->STATE == VALUE_NONE ? VALUE_ERROR : V->STATE;
        }
    }
}

static void TASK(void *ARG) {
    SCAN_JOB_t *J = MEMORY_GET(sizeof(*J));
    uint16_t *R = MEMORY_GET(BITS_MAX * sizeof(uint16_t));
    (void)ARG;
    while (J != NULL && R != NULL) {
        uint32_t WAIT_MS = 1000;
        if (DEVICES_NEXT(J, &WAIT_MS)) {
            DEVICE_READ(J, R);
            CALCULATE_ALL(J);
            DEVICES_RESULT(J);
            WAIT_MS = 10;
        }
        DEVICES_ALARMS_WORK();
        vTaskDelay(pdMS_TO_TICKS(WAIT_MS < 10 ? 10 : WAIT_MS));
    }
    ESP_LOGE(TAG, "not started, no memory");
    free(J);
    free(R);
    vTaskDelete(NULL);
}

esp_err_t DEVICE_SCAN_START(void) {
    bool OK = xTaskCreate(TASK, "DEVICE_SCAN", 5120, NULL, tskIDLE_PRIORITY + 2, NULL) == pdPASS;
    return OK ? ESP_OK : ESP_ERR_NO_MEM;
}

/* ==================== writing ==================== */
static bool SEND(const MODBUS_SLAVE_t *S, uint8_t FUNCTION, uint16_t ADDRESS, const uint16_t *R, uint8_t N,
                 JSON_WHY_t *WHY) {
    const char *TEXT = NULL;
    bool OK = FUNCTION == WRITE_MULTIPLE_REGISTERS
                  ? REGISTER_WRITE_MODBUS_RTU_MULTIPLE(S, FUNCTION, ADDRESS, R, N, &TEXT)
                  : REGISTER_WRITE_MODBUS_RTU(S, FUNCTION, ADDRESS, R[0], &TEXT);
    if (!OK) {
        strlcpy(WHY->TEXT, TEXT != NULL ? TEXT : "NOT WRITTEN", sizeof(WHY->TEXT));
    }
    return OK;
}

bool POINT_WRITE(const MODBUS_SLAVE_t *S, const POINT_t *P, bool MULTIPLE, double VALUE, JSON_WHY_t *WHY) {
    uint16_t R[4];
    uint8_t N = POINT_REGISTERS(P->TYPE);
    if (!POINT_ENCODE(P, VALUE, R, WHY)) {
        return false;
    }
    uint8_t FUNCTION = P->FUNCTION == READ_COILS ? WRITE_SINGLE_COIL
                       : N > 1 || MULTIPLE       ? WRITE_MULTIPLE_REGISTERS
                                                 : WRITE_SINGLE_REGISTER;
    return SEND(S, FUNCTION, P->ADDRESS, R, N, WHY);
}

bool COMMAND_SEND(const MODBUS_SLAVE_t *S, const COMMAND_t *C, JSON_WHY_t *WHY) {
    return SEND(S, C->FUNCTION, C->ADDRESS, &C->VALUE, 1, WHY);
}
