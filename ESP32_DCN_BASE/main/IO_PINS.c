/*
 * IO_PINS.c
 *
 * Free inputs and outputs on the TCA9555, see IO_PINS.h. Outputs are off after a restart. The inputs are read 20 times
 * in a second, and a new level counts after two equal readings: a pulse must be at least 0.1 s long.
 */
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ACTIVITY_LOG.h"
#include "ALARMS.h"
#include "APP_DEVICE.h"
#include "DCN_API.h"
#include "IO_PINS.h"
#include "PUMP_CONTROL.h"
#include "SETTINGS_TABLE.h"
#include "SETTINGS_TOPICS.h"
#include "TCA9555_GPIO_EXT.h"

#define TAG "IO_PINS"
#define COUNT_OF(A) (sizeof(A) / sizeof((A)[0]))
#define EVERY_MS 50
#define FIRST_LED C12 // to C14: lamps of the board while the settings do not use them
#define LAST_LED C14

static IO_SET_t SET; // from the start of the device
static bool STARTED;
static uint8_t BUTTON; // C15 or C16 is the feedback button of the hooter. 0: none
static uint16_t LOGIC_IN, LOGIC_OUT; // bit 0: C1, belongs to a logic program
static uint16_t ALARM_PINS; // bit 0: C1, was used by an alarm
static portMUX_TYPE LOCK = portMUX_INITIALIZER_UNLOCKED;
static struct {
    bool ONLINE;
    bool KNOWN[IO_PIN_COUNT];
    bool ON[IO_PIN_COUNT];
    uint16_t EDGES[IO_PIN_COUNT]; // starts again with 0 after 65535
    uint32_t EDGE_AT_S[IO_PIN_COUNT];
} NOW;

/* ==================== pins ==================== */
void IO_PINS_PREPARE(void) {
    if (PUMP_SELECTED()) {
        return;
    }
    SETTINGS_GET(SET_IO, &SET);
    BUTTON = ALARMS_BUTTON_PIN();
    if (BUTTON > 0) {
        SET.PIN_USE[BUTTON - 1] = IO_INPUT;
        SET.PIN_TRIGGER[BUTTON - 1] = IO_RISING_EDGE;
        SET.PIN_ACTIVE_LOW[BUTTON - 1] = true;
        strlcpy(SET.PIN_NAMES[BUTTON - 1], "Hooter feedback", sizeof(SET.PIN_NAMES[0]));
    }
    TCA.DEVICE_ADDRESS = SET.EXPANDER_ADDRESS;
    for (int i = 0; i < IO_PIN_COUNT; i++) {
        TCA9555_PIN_CONFIG *C = &TCA.PIN[i];
        bool OUT = SET.PIN_USE[i] == IO_OUTPUT;
        if (SET.PIN_USE[i] == IO_OFF && i + 1 >= FIRST_LED && i + 1 <= LAST_LED) {
            continue;
        }
        /* A pin that is not used is an input, so nothing outside is driven by mistake. */
        C->MODE = OUT ? PIN_OUTPUT : PIN_INPUT;
        C->FUNCTION = OUT ? OUTPUT : INPUT;
        C->INPUT_TYPE = OUT ? INPUT_TYPE_NONE : INPUT_TYPE_DIGITAL_SENSOR;
        C->TRIGGER_MODE = OUT ? TRIGGER_NONE : TRIGGER_ON_ANY_EDGE;
        C->INVERT_LOGIC = SET.PIN_ACTIVE_LOW[i];
        if (SET.PIN_NAMES[i][0] != '\0') {
            snprintf(C->CUSTOM_NAME, sizeof(C->CUSTOM_NAME), "%s", SET.PIN_NAMES[i]);
        } else {
            snprintf(C->CUSTOM_NAME, sizeof(C->CUSTOM_NAME), "C%d", i + 1);
        }
    }
}

static bool COUNTS(int i, bool ON) {
    uint8_t T = SET.PIN_TRIGGER[i];
    return T == IO_BOTH_EDGES || (T == IO_RISING_EDGE && ON) || (T == IO_FALLING_EDGE && !ON);
}

/* A new level that came twice. */
static void LEVEL_TAKE(int i, bool ON) {
    portENTER_CRITICAL(&LOCK);
    if (NOW.KNOWN[i] && NOW.ON[i] != ON && COUNTS(i, ON)) {
        NOW.EDGES[i]++;
        NOW.EDGE_AT_S[i] = esp_timer_get_time() / 1000000;
    }
    NOW.ON[i] = ON;
    NOW.KNOWN[i] = true;
    portEXIT_CRITICAL(&LOCK);
}

static void TASK(void *ARG) {
    bool LAST[IO_PIN_COUNT] = {0};
    (void)ARG;
    for (uint32_t ROUND = 0;; ROUND++) {
        bool OK = TCA9555_ReadInputs() == ESP_OK;
        if (OK != NOW.ONLINE) {
            NOW.ONLINE = OK;
            ACTIVITY_LOG("IO", "SYSTEM",
                         OK ? "The input and output chip answers" : "The input and output chip does not answer");
        }
        for (int i = 0; OK && i < IO_PIN_COUNT; i++) {
            if (SET.PIN_USE[i] != IO_INPUT && !(LOGIC_IN >> i & 1)) {
                continue;
            }
            bool ON = TCA9555_READ_INPUT_PIN(i + 1);
            if (ROUND > 0 && ON == LAST[i]) {
                LEVEL_TAKE(i, ON);
            }
            LAST[i] = ON;
        }
        vTaskDelay(pdMS_TO_TICKS(OK ? EVERY_MS : 1000));
    }
}

static bool TASK_START(void) {
    STARTED = STARTED || xTaskCreate(TASK, "IO_PINS", 3072, NULL, tskIDLE_PRIORITY + 2, NULL) == pdPASS;
    return STARTED;
}

esp_err_t IO_PINS_START(void) {
    int USED = 0;
    if (PUMP_SELECTED()) {
        return ESP_OK; // the water controller has the pins
    }
    for (int i = 0; i < IO_PIN_COUNT; i++) {
        USED += SET.PIN_USE[i] != IO_OFF;
    }
    if (USED == 0) {
        return ESP_OK;
    }
    if (!TCA.INITIALIZED) {
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(TAG, "%d pins are used", USED);
    NOW.ONLINE = true;
    return TASK_START() ? ESP_OK : ESP_ERR_NO_MEM;
}

/* ==================== for the alarms ==================== */
bool IO_PINS_BUTTON(void) {
    static uint16_t SEEN;
    if (BUTTON == 0) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    uint16_t N = NOW.EDGES[BUTTON - 1];
    portEXIT_CRITICAL(&LOCK);
    bool PRESSED = N != SEEN;
    SEEN = N;
    return PRESSED;
}

bool IO_PINS_CHIP(void) {
    return TCA.INITIALIZED;
}

const char *IO_PINS_ALARM_REFUSED(uint8_t PIN) {
    if (PUMP_SELECTED()) {
        return "NOT POSSIBLE, THE WATER CONTROLLER USES THE PINS";
    }
    if (PIN < 1 || PIN > IO_PIN_COUNT) {
        return "MUST BE FROM 1 TO 16";
    }
    if ((LOGIC_IN | LOGIC_OUT) >> (PIN - 1) & 1) {
        return "BELONGS TO A LOGIC PROGRAM";
    }
    return SET.PIN_USE[PIN - 1] == IO_INPUT ? "MUST NOT BE AN INPUT" : NULL;
}

/* After one failed write the driver uses the chip no more. For an alarm it is started again, and gets its levels back. */
static bool CHIP_READY(void) {
    static bool WAS_THERE;
    static int64_t NEXT_US;
    int64_t T = esp_timer_get_time();
    WAS_THERE = WAS_THERE || TCA.INITIALIZED;
    if (TCA.INITIALIZED || !WAS_THERE || T < NEXT_US) {
        return TCA.INITIALIZED;
    }
    NEXT_US = T + 10 * 1000000LL;
    if (TCA9555_Init() != ESP_OK) {
        return false;
    }
    for (int i = 0; i < IO_PIN_COUNT; i++) {
        if (TCA.PIN[i].FUNCTION == OUTPUT && NOW.ON[i] && TCA9555_WITE_OUTPUT(i + 1, true) != ESP_OK) {
            return false;
        }
    }
    return true;
}

bool IO_PINS_ALARM_SET(uint8_t PIN, bool ON) {
    if (!CHIP_READY() || IO_PINS_ALARM_REFUSED(PIN) != NULL) {
        return false;
    }
    if ((TCA.PIN[PIN - 1].MODE != PIN_OUTPUT || TCA.PIN[PIN - 1].FUNCTION != OUTPUT) && TCA9555_PIN_TO_OUTPUT(PIN) != ESP_OK) {
        return false;
    }
    if (TCA9555_WITE_OUTPUT(PIN, ON) != ESP_OK) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    NOW.ON[PIN - 1] = ON;
    portEXIT_CRITICAL(&LOCK);
    ALARM_PINS |= 1U << (PIN - 1);
    ESP_LOGI(TAG, "alarm output C%d %s", PIN, ON ? "on" : "off");
    return true;
}

/* ==================== for the logic programs ==================== */
const char *IO_PINS_LOGIC_REFUSED(uint8_t PIN) {
    if (PUMP_SELECTED()) {
        return "NOT POSSIBLE, THE WATER CONTROLLER USES THE PINS";
    }
    if (PIN == ALARMS_HOOTER_PIN()) {
        return "IS THE HOOTER";
    }
    return SET.PIN_USE[PIN - 1] != IO_OFF ? "IS USED ALREADY, SEE THE SETTINGS OF THE PINS" : NULL;
}

bool IO_PINS_LOGIC_TAKE(uint8_t PIN, bool OUT, bool ACTIVE_LOW) {
    if (!CHIP_READY() || IO_PINS_LOGIC_REFUSED(PIN) != NULL) {
        return false;
    }
    TCA.PIN[PIN - 1].INVERT_LOGIC = ACTIVE_LOW;
    if ((OUT ? TCA9555_PIN_TO_OUTPUT(PIN) : TCA9555_PIN_TO_INPUT(PIN)) != ESP_OK) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    NOW.ON[PIN - 1] = false;
    NOW.KNOWN[PIN - 1] = OUT;
    portEXIT_CRITICAL(&LOCK);
    *(OUT ? &LOGIC_OUT : &LOGIC_IN) |= 1U << (PIN - 1);
    return OUT || TASK_START();
}

void IO_PINS_LOGIC_GIVE(uint8_t PIN) {
    uint16_t BIT = 1U << (PIN - 1);
    if (LOGIC_OUT & BIT) {
        TCA9555_WITE_OUTPUT(PIN, false);
        TCA9555_PIN_TO_INPUT(PIN);
    }
    LOGIC_OUT &= ~BIT;
    LOGIC_IN &= ~BIT;
    portENTER_CRITICAL(&LOCK);
    NOW.ON[PIN - 1] = false;
    NOW.KNOWN[PIN - 1] = false;
    portEXIT_CRITICAL(&LOCK);
}

bool IO_PINS_LOGIC_GET(uint8_t PIN, bool *ON) {
    if (!NOW.ONLINE && !CHIP_READY()) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    bool OK = NOW.ONLINE && NOW.KNOWN[PIN - 1];
    *ON = NOW.ON[PIN - 1];
    portEXIT_CRITICAL(&LOCK);
    return OK;
}

bool IO_PINS_LOGIC_SET(uint8_t PIN, bool ON) {
    if (!(LOGIC_OUT >> (PIN - 1) & 1) || !CHIP_READY() || TCA9555_WITE_OUTPUT(PIN, ON) != ESP_OK) {
        return false;
    }
    portENTER_CRITICAL(&LOCK);
    NOW.ON[PIN - 1] = ON;
    portEXIT_CRITICAL(&LOCK);
    return true;
}

/* ==================== for the data log ==================== */
const char *IO_PINS_REGISTERS_READ(uint16_t ADDRESS, uint16_t COUNT, uint16_t *VALUES) {
    if (!STARTED || !NOW.ONLINE) {
        return STARTED ? "NO ANSWER" : "NO PIN IS IN USE, OR THE BOARD HAS NO TCA9555";
    }
    if (ADDRESS + COUNT > 2 * IO_PIN_COUNT) {
        return "ILLEGAL DATA ADDRESS";
    }
    portENTER_CRITICAL(&LOCK);
    for (int i = 0; i < COUNT; i++) {
        int R = ADDRESS + i;
        VALUES[i] = R < IO_PIN_COUNT ? NOW.ON[R] : NOW.EDGES[R - IO_PIN_COUNT];
    }
    portEXIT_CRITICAL(&LOCK);
    return NULL;
}

/* clang-format off */
const char *const IO_TEMPLATES[] = {
TEMPLATE_TEXT({"ID": "BOARD-IO", "NAME": "Onboard digital I/O (C1-C16)", "MAKER": "EMERTECH", "CATEGORY": "INPUT_OUTPUT",
  "MAX_REGISTERS": 32, "NOTE": "Port BOARD. The function of each terminal is a setting of this device.",
  "POINTS": [
    {"NAME": "C1", "ADDRESS": 0}, {"NAME": "C2", "ADDRESS": 1}, {"NAME": "C3", "ADDRESS": 2}, {"NAME": "C4", "ADDRESS": 3},
    {"NAME": "C5", "ADDRESS": 4}, {"NAME": "C6", "ADDRESS": 5}, {"NAME": "C7", "ADDRESS": 6}, {"NAME": "C8", "ADDRESS": 7},
    {"NAME": "C9", "ADDRESS": 8}, {"NAME": "C10", "ADDRESS": 9}, {"NAME": "C11", "ADDRESS": 10}, {"NAME": "C12", "ADDRESS": 11},
    {"NAME": "C13", "ADDRESS": 12}, {"NAME": "C14", "ADDRESS": 13}, {"NAME": "C15", "ADDRESS": 14}, {"NAME": "C16", "ADDRESS": 15},
    {"NAME": "N1", "LABEL": "Counter C1", "ADDRESS": 16}, {"NAME": "N2", "LABEL": "Counter C2", "ADDRESS": 17},
    {"NAME": "N3", "LABEL": "Counter C3", "ADDRESS": 18}, {"NAME": "N4", "LABEL": "Counter C4", "ADDRESS": 19},
    {"NAME": "N5", "LABEL": "Counter C5", "ADDRESS": 20}, {"NAME": "N6", "LABEL": "Counter C6", "ADDRESS": 21},
    {"NAME": "N7", "LABEL": "Counter C7", "ADDRESS": 22}, {"NAME": "N8", "LABEL": "Counter C8", "ADDRESS": 23},
    {"NAME": "N9", "LABEL": "Counter C9", "ADDRESS": 24}, {"NAME": "N10", "LABEL": "Counter C10", "ADDRESS": 25},
    {"NAME": "N11", "LABEL": "Counter C11", "ADDRESS": 26}, {"NAME": "N12", "LABEL": "Counter C12", "ADDRESS": 27},
    {"NAME": "N13", "LABEL": "Counter C13", "ADDRESS": 28}, {"NAME": "N14", "LABEL": "Counter C14", "ADDRESS": 29},
    {"NAME": "N15", "LABEL": "Counter C15", "ADDRESS": 30}, {"NAME": "N16", "LABEL": "Counter C16", "ADDRESS": 31}]}),
NULL};
/* clang-format on */

/* ==================== web ==================== */
cJSON *IO_PINS_STATE(void) {
    static const char *const TRIGGERS[] = {"LEVEL", "RISING_EDGE", "FALLING_EDGE", "BOTH_EDGES"};
    cJSON *O = cJSON_CreateObject();
    cJSON_AddBoolToObject(O, "RUNNING", STARTED && NOW.ONLINE);
    cJSON_AddBoolToObject(O, "WATER_USES_PINS", PUMP_SELECTED());
    cJSON *A = cJSON_AddArrayToObject(O, "PINS");
    uint32_t S = esp_timer_get_time() / 1000000;
    for (int i = 0; STARTED && i < IO_PIN_COUNT; i++) {
        bool OUT = SET.PIN_USE[i] == IO_OUTPUT;
        if (SET.PIN_USE[i] == IO_OFF) {
            continue;
        }
        portENTER_CRITICAL(&LOCK);
        bool ON = NOW.ON[i], KNOWN = NOW.KNOWN[i] || OUT;
        uint16_t N = NOW.EDGES[i];
        uint32_t AT = NOW.EDGE_AT_S[i];
        portEXIT_CRITICAL(&LOCK);
        cJSON *P = cJSON_CreateObject();
        cJSON_AddNumberToObject(P, "PIN", i + 1);
        cJSON_AddStringToObject(P, "NAME", SET.PIN_NAMES[i]);
        cJSON_AddBoolToObject(P, "OUTPUT", OUT);
        cJSON_AddItemToObject(P, "ON", KNOWN && NOW.ONLINE ? cJSON_CreateBool(ON) : cJSON_CreateNull());
        if (!OUT) {
            cJSON_AddStringToObject(P, "TRIGGER", TRIGGERS[SET.PIN_TRIGGER[i] % COUNT_OF(TRIGGERS)]);
        }
        if (!OUT && SET.PIN_TRIGGER[i] != IO_LEVEL) {
            cJSON_AddNumberToObject(P, "COUNT", N);
            cJSON_AddItemToObject(P, "LAST_EDGE_S", N > 0 ? cJSON_CreateNumber(S - AT) : cJSON_CreateNull());
        }
        cJSON_AddItemToArray(A, P);
    }
    return O;
}

static esp_err_t STATE_GET(httpd_req_t *req) {
    return DCN_API_DATA(req, IO_PINS_STATE());
}

static void OUTPUT_APPLY(const DCN_CHANGE_t *C, DCN_ANSWER_t *A) {
    static const char *const KNOWN[] = {"PIN", "ON"};
    JSON_WHY_t WHY;
    int PIN = 0;
    bool ON = false;
    if (!JSON_ONLY(C->BODY, KNOWN, COUNT_OF(KNOWN), &WHY) ||
        !JSON_FIELD_INT(C->BODY, "PIN", 1, IO_PIN_COUNT, true, &PIN, &WHY) ||
        !JSON_FIELD_BOOL(C->BODY, "ON", &ON, &WHY)) {
        DCN_REFUSE(A, 400, "%s", WHY.TEXT);
        return;
    }
    if (cJSON_GetObjectItemCaseSensitive(C->BODY, "ON") == NULL) {
        DCN_REFUSE(A, 400, "ON IS MISSING");
        return;
    }
    if (!STARTED || SET.PIN_USE[PIN - 1] != IO_OUTPUT) {
        DCN_REFUSE(A, 409, "PIN MUST BE AN OUTPUT, A CHANGE OF THE PINS NEEDS A RESTART");
        return;
    }
    if (ALARM_PINS & (1U << (PIN - 1))) {
        DCN_REFUSE(A, 409, "PIN IS AN ALARM OUTPUT, THE ALARM SWITCHES IT");
        return;
    }
    esp_err_t r = TCA9555_WITE_OUTPUT(PIN, ON);
    if (r != ESP_OK) {
        DCN_REFUSE(A, 503, "NOT SWITCHED: %s", esp_err_to_name(r));
        return;
    }
    portENTER_CRITICAL(&LOCK);
    NOW.ON[PIN - 1] = ON;
    portEXIT_CRITICAL(&LOCK);
    snprintf(A->FIELDS, sizeof(A->FIELDS), "PIN C%d %s", PIN, ON ? "ON" : "OFF");
    DCN_SAY(A, "SWITCHED");
}

void IO_PINS_HTTP_REGISTER(void) {
    static const DCN_ROUTE_t R[] = {
        {.URI = "/io-pins/state", .PLACE = "IO", .GET = STATE_GET, .MODULE = MODULE_DEVICES,
         .ALSO = {MODULE_DASHBOARD}},
        {.URI = "/io-pins/output",
         .PLACE = "IO",
         .APPLY = OUTPUT_APPLY,
         .METHODS = DCN_POST,
         .MODULE = MODULE_DEVICES,
         .RIGHT = RIGHT_CONTROL},
    };
    DCN_API_REGISTER(R, COUNT_OF(R));
}
