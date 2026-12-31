/*
 * PUMP_BOARD.c
 *
 * Water controller: the pins. The safety chain on pins of the chip, sensors, switches and relays on the TCA9555.
 *
 * CHANGE 2026-12-29: from PUMP_BOARD.c and PUMP_CONTROL.c of the old project, pins from the settings. Its own CSV
 * files are left out.
 * REASON: the activity log and the data log write the same facts for all parts of the device.
 */
#include <string.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include "freertos/FreeRTOS.h"
#include "GPIO_CONFIGURATION.h"
#include "PUMP_PRIVATE.h"
#include "TCA9555_GPIO_EXT.h"

#define DEBOUNCE_SAMPLES 3
#define SELECTOR_MANUAL_SLOT 4
#define SWITCH_SLOT 5
#define SELECTOR_AUTO_SLOT 8
#define SLOTS 9

static const char *TAG = "PUMP_BOARD";
static bool GATE_READY, HEARTBEAT, INHIBITED;
static portMUX_TYPE GATE_LOCK = portMUX_INITIALIZER_UNLOCKED;

/* ==================== settings ==================== */
/* CHANGE 2026-12-29: the pins of the chip are checked here and taken with PINS_TAKE at the start.
 * REASON: the old project had a fixed list of free pins. */
bool PUMP_SETTINGS_CHECK(const WATER_SET_t *S, JSON_WHY_t *WHY) {
    static const char *const NAMES[] = {"TRIG_PIN", "ECHO_PIN", "GATE_PIN", "HEARTBEAT_PIN", "SAFETY_PIN"};
    const int8_t PINS[] = {S->TRIG_PIN, S->ECHO_PIN, S->GATE_PIN, S->HEARTBEAT_PIN, S->SAFETY_PIN};
    const bool OUTPUTS[] = {true, false, true, true, false};
    for (int i = 0; i < 5; i++) {
        if (PINS[i] >= 0 && !PIN_SELECTABLE(PINS[i], OUTPUTS[i])) {
            snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST NOT BE %d, THAT PIN IS USED OR DOES NOT EXIST", NAMES[i],
                     PINS[i]);
            return false;
        }
        for (int k = 0; k < i; k++) {
            if (PINS[i] >= 0 && PINS[i] == PINS[k]) {
                snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s MUST NOT BE THE SAME AS %s", NAMES[i], NAMES[k]);
                return false;
            }
        }
    }
    const char *MISSING = NULL;
    if (S->SOURCE != PUMP_FLOAT_ONLY && S->LEVEL_FROM == LEVEL_FROM_ULTRASONIC) {
        MISSING = S->TRIG_PIN < 0 ? "TRIG_PIN" : S->ECHO_PIN < 0 ? "ECHO_PIN" : NULL;
    } else if (S->LEVEL_FROM == LEVEL_FROM_DEVICE) {
        MISSING = S->LEVEL_DEVICE == 0 ? "LEVEL_DEVICE" : S->LEVEL_POINT[0] == '\0' ? "LEVEL_POINT" : NULL;
    }
    if (MISSING != NULL) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s IS MISSING, IT IS NEEDED FOR THE LEVEL", MISSING);
        return false;
    }
    return PUMP_LevelsCheck(S, WHY);
}

/* ==================== safety chain ==================== */
/* GATE_LOCK is taken. */
static bool GATE_OFF_LOCKED(void) {
    if (!GATE_READY) {
        return true;
    }
    esp_err_t GATE = gpio_set_level(PUMP_SET.GATE_PIN, 0);
    esp_err_t BEAT = gpio_set_level(PUMP_SET.HEARTBEAT_PIN, 0);
    HEARTBEAT = false;
    if (GATE != ESP_OK || BEAT != ESP_OK) {
        INHIBITED = true;
        return false;
    }
    return true;
}

static bool SAFE_LOCKED(void) {
    return GATE_READY && !INHIBITED && gpio_get_level(PUMP_SET.SAFETY_PIN) == 1;
}

void PUMP_BOARD_GateOff(void) {
    portENTER_CRITICAL(&GATE_LOCK);
    bool OK = GATE_OFF_LOCKED();
    portEXIT_CRITICAL(&GATE_LOCK);
    if (!OK) {
        ESP_LOGE(TAG, "gate not switched off, motors are locked until the restart");
    }
}

void PUMP_BOARD_Inhibit(void) {
    portENTER_CRITICAL(&GATE_LOCK);
    INHIBITED = true;
    GATE_OFF_LOCKED();
    portEXIT_CRITICAL(&GATE_LOCK);
}

bool PUMP_BOARD_Connected(void) {
    return GATE_READY;
}

bool PUMP_BOARD_SafetyOK(void) {
    portENTER_CRITICAL(&GATE_LOCK);
    bool SAFE = SAFE_LOCKED();
    portEXIT_CRITICAL(&GATE_LOCK);
    return SAFE;
}

bool PUMP_BOARD_GateKick(void) {
    portENTER_CRITICAL(&GATE_LOCK);
    bool OK = SAFE_LOCKED();
    if (OK) {
        HEARTBEAT = !HEARTBEAT;
        OK = gpio_set_level(PUMP_SET.HEARTBEAT_PIN, HEARTBEAT) == ESP_OK &&
             gpio_set_level(PUMP_SET.GATE_PIN, 1) == ESP_OK;
    }
    if (!OK) {
        GATE_OFF_LOCKED();
    }
    portEXIT_CRITICAL(&GATE_LOCK);
    return OK;
}

esp_err_t PUMP_BOARD_InitSafe(void) {
    const int G = PUMP_SET.GATE_PIN, H = PUMP_SET.HEARTBEAT_PIN, S = PUMP_SET.SAFETY_PIN;
    if (G < 0 || H < 0 || S < 0) {
        ESP_LOGW(TAG, "safety pins not connected, the motors stay off");
        return ESP_ERR_NOT_FOUND;
    }
    const gpio_config_t OUT = {
        .pin_bit_mask = 1ULL << G | 1ULL << H, .mode = GPIO_MODE_OUTPUT, .pull_down_en = GPIO_PULLDOWN_ENABLE};
    const gpio_config_t IN = {.pin_bit_mask = 1ULL << S, .mode = GPIO_MODE_INPUT};
    if (gpio_set_level(G, 0) != ESP_OK || gpio_set_level(H, 0) != ESP_OK || gpio_config(&OUT) != ESP_OK ||
        gpio_config(&IN) != ESP_OK) {
        ESP_LOGE(TAG, "safety pins not set, the motors stay off");
        return ESP_FAIL;
    }
    GATE_READY = true;
    PUMP_BOARD_GateOff();
    return INHIBITED ? ESP_FAIL : ESP_OK;
}

/* ==================== pins of the TCA9555 ==================== */
static void PIN_USE(uint8_t PIN, bool OUTPUT_PIN, bool ACTIVE_LOW, const char *NAME, int NUMBER) {
    if (PIN < 1 || PIN > TCA9555_MAX_PIN) {
        return;
    }
    TCA9555_PIN_CONFIG *C = &TCA.PIN[PIN - 1];
    C->MODE = OUTPUT_PIN ? PIN_OUTPUT : PIN_INPUT;
    C->FUNCTION = OUTPUT_PIN ? OUTPUT : FUNC_SENSOR;
    C->INPUT_TYPE = OUTPUT_PIN ? INPUT_TYPE_NONE : INPUT_TYPE_TOGGLE_SWITCH;
    C->TRIGGER_MODE = OUTPUT_PIN ? TRIGGER_NONE : TRIGGER_ON_ANY_EDGE;
    C->INVERT_LOGIC = ACTIVE_LOW;
    snprintf(C->CUSTOM_NAME, sizeof(C->CUSTOM_NAME), NUMBER > 0 ? "%s_%d" : "%s", NAME, NUMBER);
}

/* Pins that the settings do not use are inputs, so nothing outside is driven by mistake. */
void PUMP_PINS_PREPARE(void) {
    const WATER_SET_t *S = &PUMP_SET;
    if (!PUMP_SELECTED()) {
        return;
    }
    TCA.DEVICE_ADDRESS = S->EXPANDER_ADDRESS;
    for (int i = 1; i <= TCA9555_MAX_PIN; i++) {
        if (i < C12 || i > C14) {
            PIN_USE(i, false, S->INPUT_ACTIVE_LOW, "NOT_USED", 0);
        }
    }
    for (int i = 0; i < S->SENSOR_COUNT; i++) {
        PIN_USE(S->SENSOR_PINS[i], false, S->INPUT_ACTIVE_LOW, "SENSOR", i + 1);
    }
    for (int i = 0; i < S->MOTOR_COUNT; i++) {
        PIN_USE(S->SWITCH_PINS[i], false, S->INPUT_ACTIVE_LOW, "SWITCH", i + 1);
        PIN_USE(S->RELAY_PINS[i], true, S->RELAY_ACTIVE_LOW, "RELAY", i + 1);
    }
    PIN_USE(S->SELECTOR_MANUAL_PIN, false, S->INPUT_ACTIVE_LOW, "MANUAL", 0);
    PIN_USE(S->SELECTOR_AUTO_PIN, false, S->INPUT_ACTIVE_LOW, "AUTO", 0);
    PIN_USE(S->ALARM_PIN, true, S->ALARM_ACTIVE_LOW, "ALARM", 0);
}

/* A new state counts after 3 equal readings. The selector stops the motors at once while its contacts move. */
bool PUMP_BOARD_ReadInputs(PUMP_STATUS_t *P) {
    static bool CANDIDATE[SLOTS], STABLE[SLOTS], KNOWN[SLOTS];
    static uint8_t SAME[SLOTS];
    const WATER_SET_t *S = &PUMP_SET;
    uint8_t PINS[SLOTS] = {0};
    bool RAW[SLOTS] = {0};
    memcpy(PINS, S->SENSOR_PINS, S->SENSOR_COUNT);
    PINS[SELECTOR_MANUAL_SLOT] = S->SELECTOR_MANUAL_PIN;
    memcpy(PINS + SWITCH_SLOT, S->SWITCH_PINS, S->MOTOR_COUNT);
    PINS[SELECTOR_AUTO_SLOT] = S->SELECTOR_AUTO_PIN;
    if (TCA9555_ReadInputs() != ESP_OK) {
        ESP_LOGE(TAG, "inputs not read");
        return false;
    }
    P->INPUT_READY = P->FLOAT_READY = true;
    for (int i = 0; i < SLOTS; i++) {
        if (PINS[i] == 0) {
            continue;
        }
        RAW[i] = TCA9555_READ_INPUT_PIN(PINS[i]);
        if (RAW[i] != CANDIDATE[i]) {
            CANDIDATE[i] = RAW[i];
            SAME[i] = 1;
        } else if (SAME[i] < DEBOUNCE_SAMPLES) {
            SAME[i]++;
        }
        if (SAME[i] >= DEBOUNCE_SAMPLES) {
            STABLE[i] = CANDIDATE[i];
            KNOWN[i] = true;
        }
        if (!KNOWN[i] && i < SELECTOR_MANUAL_SLOT) {
            P->FLOAT_READY = false;
        } else if (!KNOWN[i]) {
            P->INPUT_READY = false;
        }
    }
    memcpy(P->SENSOR, STABLE, sizeof(P->SENSOR));
    memcpy(P->SWITCH, STABLE + SWITCH_SLOT, sizeof(P->SWITCH));
    bool SETTLED = P->INPUT_READY && SAME[SELECTOR_MANUAL_SLOT] >= DEBOUNCE_SAMPLES &&
                   SAME[SELECTOR_AUTO_SLOT] >= DEBOUNCE_SAMPLES;
    PUMP_SelectMode(P, RAW[SELECTOR_MANUAL_SLOT], RAW[SELECTOR_AUTO_SLOT], SETTLED);
    return true;
}

/* The level of the relay pin, not an answer of the motor. */
bool PUMP_BOARD_VerifyMotors(const bool MOTOR[PUMP_MAX_MOTORS]) {
    for (int i = 0; i < PUMP_SET.MOTOR_COUNT; i++) {
        if (TCA9555_READ_INPUT_PIN(PUMP_SET.RELAY_PINS[i]) != MOTOR[i]) {
            ESP_LOGE(TAG, "relay %d is not as it should be", i + 1);
            return false;
        }
    }
    return true;
}

/* Stops in the reverse order, then starts. */
bool PUMP_BOARD_WriteOutputs(PUMP_STATUS_t *P, const bool NEXT[PUMP_MAX_MOTORS], bool FIRST) {
    static bool OLD_ALARM;
    const WATER_SET_t *S = &PUMP_SET;
    bool OK = true, ALARM = PUMP_Alarm(S, P);
    for (int i = S->MOTOR_COUNT - 1; i >= 0; i--) {
        if (!NEXT[i] && (FIRST || P->MOTOR[i])) {
            OK = TCA9555_WITE_OUTPUT(S->RELAY_PINS[i], false) == ESP_OK && OK;
        }
    }
    for (int i = 0; OK && i < S->MOTOR_COUNT; i++) {
        if (NEXT[i] && !P->MOTOR[i]) {
            OK = TCA9555_WITE_OUTPUT(S->RELAY_PINS[i], true) == ESP_OK;
        }
    }
    if (OK && (FIRST || ALARM != OLD_ALARM)) {
        OK = TCA9555_WITE_OUTPUT(S->ALARM_PIN, ALARM) == ESP_OK;
        OLD_ALARM = ALARM;
    }
    if (!OK || TCA9555_ReadInputs() != ESP_OK) {
        ESP_LOGE(TAG, "relays not written");
        return false;
    }
    if (!PUMP_BOARD_VerifyMotors(NEXT)) {
        return false;
    }
    memcpy(P->MOTOR, NEXT, sizeof(P->MOTOR));
    P->OUTPUT_KNOWN = true;
    return true;
}

void PUMP_BOARD_AllOff(void) {
    for (int i = PUMP_SET.MOTOR_COUNT - 1; i >= 0; i--) {
        if (TCA9555_WITE_OUTPUT(PUMP_SET.RELAY_PINS[i], false) != ESP_OK) {
            ESP_LOGE(TAG, "relay %d not switched off", i + 1);
        }
    }
    if (TCA9555_WITE_OUTPUT(PUMP_SET.ALARM_PIN, true) != ESP_OK) {
        ESP_LOGE(TAG, "alarm not switched on");
    }
}
