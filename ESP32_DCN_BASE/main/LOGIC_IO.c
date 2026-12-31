/*
 * LOGIC_IO.c
 *
 * The inputs and outputs of the logic programs: C1 to C16 of the TCA9555 through IO_PINS.c, free pins of the chip as
 * input, output, PWM and ADC, and the channels of ANALOG_CHIPS.c. Every pin belongs to one program only, and never to a
 * program and another part of the device. Taking, giving, reading and writing is only done by the task of LOGIC.c.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_timer.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"

#include "APP_DEVICE.h"
#include "BOARD_CONFIG.h"
#include "GPIO_CONFIGURATION.h"
#include "IO_PINS.h"
#include "LOGIC.h"

#define TAG "LOGIC_IO"
#define TCA_PINS 16
#define ADC_SAMPLES 8
#define AGAIN_US 2000000LL    // outputs are written again after this time, also without a change
#define TROUBLE_US 1000000LL  // after an output that was not set
#define PWM_COUNT LEDC_CHANNEL_MAX
#define PWM_MODE LEDC_LOW_SPEED_MODE

/* What a program has. */
typedef struct {
    uint16_t TCA;
    uint64_t GPIO, IN, OUT; // IN, OUT: channels of the analog chips, bit 0: channel 1
} HAS_t;

static HAS_t HAS[LOGIC_PROGRAMS_MAX];
static int64_t AGAIN_AT[LOGIC_PROGRAMS_MAX], TROUBLE_UNTIL[LOGIC_PROGRAMS_MAX];
static uint32_t PWM_FREQUENCY[LEDC_TIMER_MAX]; // 0: free
static uint8_t PWM_USERS[LEDC_TIMER_MAX];
static int8_t PWM_TIMER[PWM_COUNT]; // from 1. 0: this channel is free
static adc_oneshot_unit_handle_t ADC;
static adc_cali_handle_t ADC_TABLE;

/* ==================== what is possible ==================== */
static int GPIO_OF(const LOGIC_TAG_t *G) {
    return G->PIN >= LOGIC_PIN_GPIO ? G->PIN - LOGIC_PIN_GPIO : -1;
}

/* Only ADC1: the second one does not work together with WiFi. */
static bool ADC_CHANNEL(int PIN, adc_channel_t *CHANNEL) {
    adc_unit_t UNIT;
    return PIN >= 0 && adc_oneshot_io_to_channel(PIN, &UNIT, CHANNEL) == ESP_OK && UNIT == ADC_UNIT_1;
}

const char *LOGIC_IO_IMPOSSIBLE(const LOGIC_TAG_t *G) {
    adc_channel_t X;
    int PIN = GPIO_OF(G);
    if (G->KIND == TAG_DAC) {
        return G->CHANNEL > ANALOG_OUTPUTS() ? "CHANNEL MUST BE AN OUTPUT OF AN ANALOG CHIP, THIS DEVICE HAS TOO FEW"
               : G->MV_TO > ANALOG_OUTPUT_MV(G->CHANNEL) ? "MV_TO MUST NOT BE MORE THAN THE CHIP CAN GIVE"
                                                         : NULL;
    }
    if (G->KIND == TAG_ADC && G->CHANNEL > 0) {
        return G->CHANNEL <= ANALOG_INPUTS() ? NULL : "CHANNEL MUST BE AN INPUT OF AN ANALOG CHIP, THIS DEVICE HAS TOO FEW";
    }
    if (PIN < 0) {
        return G->KIND == TAG_INPUT || G->KIND == TAG_OUTPUT ? NULL : "PIN MUST BE A PIN OF THE CHIP, C1 TO C16 ONLY SWITCH";
    }
    if (!PIN_SELECTABLE(PIN, G->KIND == TAG_OUTPUT || G->KIND == TAG_PWM)) {
        return "PIN MUST BE A FREE PIN OF THIS BOARD";
    }
    if (G->KIND == TAG_ADC && !ADC_CHANNEL(PIN, &X)) {
        return "PIN MUST BE ONE OF THE FIRST ANALOG INPUT, THE SECOND ONE DOES NOT WORK WITH WIFI";
    }
    return NULL;
}

static HAS_t NEEDS(const LOGIC_PROGRAM_t *P) {
    HAS_t N = {0};
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        int PIN = GPIO_OF(G);
        if (G->KIND > TAG_DAC) {
            continue;
        }
        if (G->CHANNEL > 0) {
            *(G->KIND == TAG_DAC ? &N.OUT : &N.IN) |= 1ULL << (G->CHANNEL - 1);
        } else if (PIN >= 0) {
            N.GPIO |= 1ULL << PIN;
        } else {
            N.TCA |= 1U << (G->PIN - 1);
        }
    }
    return N;
}

static bool SAY(JSON_WHY_t *WHY, const char *TAG_NAME, const char *PIN, const char *TEXT) {
    snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s: %s %s", TAG_NAME, PIN, TEXT);
    return false;
}

/* NULL: nobody but the program SLOT has this pin. SLOT -1: no program. */
static const char *TCA_USER(int PIN, int SLOT) {
    const char *NO = IO_PINS_LOGIC_REFUSED(PIN);
    if (NO != NULL) {
        return NO;
    }
    if (DEVICES_ALARM_PINS() >> (PIN - 1) & 1) {
        return "IS THE OUTPUT OF AN ALARM";
    }
    for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
        if (i != SLOT && HAS[i].TCA >> (PIN - 1) & 1) {
            return "BELONGS TO ANOTHER LOGIC PROGRAM";
        }
    }
    return NULL;
}

static const char *GPIO_USER(int PIN, int SLOT) {
    for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
        if (HAS[i].GPIO >> PIN & 1) {
            return i == SLOT ? NULL : "BELONGS TO ANOTHER LOGIC PROGRAM";
        }
    }
    return PIN_OWNER_NAME(PIN);
}

static bool CHANNEL_USED(int CHANNEL, bool OUT, int SLOT) {
    bool USED = false;
    for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
        USED = USED || (i != SLOT && (OUT ? HAS[i].OUT : HAS[i].IN) >> (CHANNEL - 1) & 1);
    }
    return USED;
}

bool LOGIC_IO_FREE(const LOGIC_PROGRAM_t *P, int SLOT, JSON_WHY_t *WHY) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        int PIN = GPIO_OF(G);
        char NAME[12];
        if (G->KIND > TAG_DAC) {
            continue;
        }
        if (G->CHANNEL > 0) {
            snprintf(NAME, sizeof(NAME), "CHANNEL %d", G->CHANNEL);
            if (CHANNEL_USED(G->CHANNEL, G->KIND == TAG_DAC, SLOT)) {
                return SAY(WHY, G->NAME, NAME, "BELONGS TO ANOTHER LOGIC PROGRAM");
            }
            continue;
        }
        const char *USER = PIN >= 0 ? GPIO_USER(PIN, SLOT) : TCA_USER(G->PIN, SLOT);
        snprintf(NAME, sizeof(NAME), PIN >= 0 ? "GPIO%d" : "C%d", PIN >= 0 ? PIN : G->PIN);
        if (USER != NULL) {
            char TEXT[80];
            snprintf(TEXT, sizeof(TEXT), PIN >= 0 && strstr(USER, "PROGRAM") == NULL ? "IS USED BY %s" : "%s", USER);
            return SAY(WHY, G->NAME, NAME, TEXT);
        }
    }
    return true;
}

/* ==================== PWM ==================== */
static uint8_t PWM_BITS(uint32_t FREQUENCY) {
    return FREQUENCY >= 100 ? 10 : 14; // the slow ones need the longer counter
}

static const char *PWM_TAKE(const LOGIC_TAG_t *G, LOGIC_STATE_t *S) {
    int TIMER = -1, CHANNEL = -1;
    for (int i = LEDC_TIMER_MAX - 1; i >= 0; i--) {
        TIMER = PWM_FREQUENCY[i] == 0 && (TIMER < 0 || PWM_FREQUENCY[TIMER] == 0) ? i : TIMER;
        TIMER = PWM_FREQUENCY[i] == G->FREQUENCY ? i : TIMER;
    }
    for (int i = PWM_COUNT - 1; i >= 0; i--) {
        CHANNEL = PWM_TIMER[i] == 0 ? i : CHANNEL;
    }
    if (TIMER < 0 || CHANNEL < 0) {
        return TIMER < 0 ? "HAS ONE FREQUENCY TOO MANY FOR THE PWM OF THE CHIP" : "HAS ONE PWM TOO MANY FOR THE CHIP";
    }
    if (PWM_FREQUENCY[TIMER] == 0) {
        ledc_timer_config_t T = {.speed_mode = PWM_MODE,
                                 .timer_num = TIMER,
                                 .duty_resolution = PWM_BITS(G->FREQUENCY),
                                 .freq_hz = G->FREQUENCY,
                                 .clk_cfg = LEDC_USE_APB_CLK}; // all timers must have the same clock
        if (ledc_timer_config(&T) != ESP_OK) {
            return "HAS A FREQUENCY THAT THE CHIP CANNOT MAKE";
        }
    }
    ledc_channel_config_t C = {.speed_mode = PWM_MODE,
                               .channel = CHANNEL,
                               .timer_sel = TIMER,
                               .gpio_num = GPIO_OF(G),
                               .duty = 0,
                               .flags.output_invert = G->INVERT};
    if (ledc_channel_config(&C) != ESP_OK) {
        return "HAS A PIN THAT CANNOT MAKE PWM";
    }
    PWM_FREQUENCY[TIMER] = G->FREQUENCY;
    PWM_USERS[TIMER]++;
    PWM_TIMER[CHANNEL] = TIMER + 1;
    S->PWM = CHANNEL + 1;
    return NULL;
}

static void PWM_GIVE(const LOGIC_TAG_t *G, LOGIC_STATE_t *S) {
    if (S->PWM == 0) {
        return;
    }
    int CHANNEL = S->PWM - 1, TIMER = PWM_TIMER[CHANNEL] - 1;
    ledc_stop(PWM_MODE, CHANNEL, G->INVERT);
    PWM_TIMER[CHANNEL] = 0;
    S->PWM = 0;
    if (--PWM_USERS[TIMER] == 0) {
        ledc_timer_config_t T = {.speed_mode = PWM_MODE, .timer_num = TIMER, .deconfigure = true};
        ledc_timer_pause(PWM_MODE, TIMER);
        ledc_timer_config(&T);
        PWM_FREQUENCY[TIMER] = 0;
    }
}

static bool PWM_WRITE(const LOGIC_TAG_t *G, const LOGIC_STATE_t *S, double PERCENT) {
    uint32_t FULL = 1U << PWM_BITS(G->FREQUENCY);
    return S->PWM > 0 && ledc_set_duty(PWM_MODE, S->PWM - 1, lround(PERCENT / 100 * FULL)) == ESP_OK &&
           ledc_update_duty(PWM_MODE, S->PWM - 1) == ESP_OK;
}

/* ==================== ADC of the chip ==================== */
static const char *ADC_TAKE(int PIN) {
    adc_channel_t CHANNEL;
    adc_oneshot_chan_cfg_t C = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT}; // up to about 3100 mV
    if (ADC == NULL) { // stays until a restart, it is small
        adc_oneshot_unit_init_cfg_t U = {.unit_id = ADC_UNIT_1};
        if (adc_oneshot_new_unit(&U, &ADC) != ESP_OK) {
            ADC = NULL;
            return "HAS NO ANALOG INPUT NOW";
        }
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        adc_cali_curve_fitting_config_t T = {
            .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
        if (adc_cali_create_scheme_curve_fitting(&T, &ADC_TABLE) != ESP_OK) {
            ADC_TABLE = NULL;
        }
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
        adc_cali_line_fitting_config_t T = {
            .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
        if (adc_cali_create_scheme_line_fitting(&T, &ADC_TABLE) != ESP_OK) {
            ADC_TABLE = NULL;
        }
#endif
    }
    if (!ADC_CHANNEL(PIN, &CHANNEL) || adc_oneshot_config_channel(ADC, CHANNEL, &C) != ESP_OK) {
        return "HAS A PIN WITHOUT AN ANALOG INPUT";
    }
    return NULL;
}

static bool ADC_READ(int PIN, float *MV) {
    adc_channel_t CHANNEL;
    int SUM = 0, X = 0;
    if (ADC == NULL || !ADC_CHANNEL(PIN, &CHANNEL)) {
        return false;
    }
    for (int i = 0; i < ADC_SAMPLES; i++) {
        if (adc_oneshot_read(ADC, CHANNEL, &X) != ESP_OK) {
            return false;
        }
        SUM += X;
    }
    X = SUM / ADC_SAMPLES;
    if (ADC_TABLE != NULL && adc_cali_raw_to_voltage(ADC_TABLE, X, &X) == ESP_OK) {
        *MV = X;
    } else {
        *MV = X * 3100.0f / 4095; // a chip without its table is less exact
    }
    return true;
}

/* ==================== take and give ==================== */
static const char *GPIO_TAKE(const LOGIC_TAG_t *G, int PIN) {
    bool OUT = G->KIND == TAG_OUTPUT;
    gpio_config_t C = {.pin_bit_mask = 1ULL << PIN,
                       .mode = OUT ? GPIO_MODE_INPUT_OUTPUT : GPIO_MODE_INPUT,
                       .pull_up_en = !OUT && G->PULL == PULL_UP,
                       .pull_down_en = !OUT && G->PULL == PULL_DOWN};
    if (OUT) {
        gpio_set_level(PIN, G->INVERT); // off, before it drives
    }
    return gpio_config(&C) == ESP_OK ? NULL : "HAS A PIN THAT CANNOT BE USED";
}

static const char *ONE_TAKE(const LOGIC_TAG_t *G, LOGIC_STATE_t *S) {
    int PIN = GPIO_OF(G);
    if (G->KIND > TAG_DAC || G->CHANNEL > 0) {
        return NULL;
    }
    if (PIN < 0) {
        return IO_PINS_LOGIC_TAKE(G->PIN, G->KIND == TAG_OUTPUT, G->INVERT) ? NULL
                                                                            : "HAS NO PIN, THE CHIP TCA9555 DOES NOT ANSWER";
    }
    return G->KIND == TAG_PWM ? PWM_TAKE(G, S) : G->KIND == TAG_ADC ? ADC_TAKE(PIN) : GPIO_TAKE(G, PIN);
}

/* The pins of the chip that all programs have now. */
static bool GPIO_CLAIM(void) {
    int8_t PINS[BOARD_PIN_COUNT];
    int N = 0;
    for (int PIN = 0; PIN < BOARD_PIN_COUNT; PIN++) {
        bool MINE = false;
        for (int i = 0; i < LOGIC_PROGRAMS_MAX; i++) {
            MINE = MINE || HAS[i].GPIO >> PIN & 1;
        }
        if (MINE) {
            PINS[N++] = PIN;
        }
    }
    PINS_GIVE(PINS_LOGIC);
    return PINS_TAKE(PINS_LOGIC, PINS, N) == ESP_OK;
}

static int PLACE(const LOGIC_PROGRAM_t *P, const LOGIC_TAG_t *G) {
    return G - P->TAGS;
}

bool LOGIC_IO_TAKE(LOGIC_PROGRAM_t *P, int SLOT, JSON_WHY_t *WHY) {
    if (!LOGIC_IO_FREE(P, SLOT, WHY)) {
        return false;
    }
    HAS[SLOT] = NEEDS(P);
    const char *BAD = GPIO_CLAIM() ? NULL : "HAS A PIN THAT IS USED ALREADY";
    const LOGIC_TAG_t *G = P->TAGS;
    for (; BAD == NULL && PLACE(P, G) < P->TAG_COUNT; G++) {
        BAD = ONE_TAKE(G, &P->STATES[PLACE(P, G)]);
        if (BAD != NULL) {
            break;
        }
    }
    AGAIN_AT[SLOT] = TROUBLE_UNTIL[SLOT] = 0;
    if (BAD != NULL) {
        snprintf(WHY->TEXT, sizeof(WHY->TEXT), "%s %s", G->NAME, BAD);
        LOGIC_IO_GIVE(P, SLOT);
        return false;
    }
    return true;
}

void LOGIC_IO_GIVE(LOGIC_PROGRAM_t *P, int SLOT) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        int PIN = GPIO_OF(G);
        if (G->KIND > TAG_DAC) {
            continue;
        }
        if (G->KIND == TAG_DAC) {
            ANALOG_WRITE(G->CHANNEL, 0);
        } else if (PIN < 0 && G->PIN > 0) {
            if (HAS[SLOT].TCA >> (G->PIN - 1) & 1) {
                IO_PINS_LOGIC_GIVE(G->PIN);
            }
        } else if (PIN >= 0 && HAS[SLOT].GPIO >> PIN & 1) {
            if (G->KIND == TAG_OUTPUT) {
                gpio_set_level(PIN, G->INVERT);
            }
            PWM_GIVE(G, &P->STATES[i]);
            gpio_config_t C = {.pin_bit_mask = 1ULL << PIN, .mode = GPIO_MODE_INPUT};
            gpio_config(&C);
        }
        P->STATES[i].KNOWN = false;
    }
    HAS[SLOT] = (HAS_t){0};
    GPIO_CLAIM();
}

/* ==================== read and write ==================== */
void LOGIC_IO_READ(LOGIC_PROGRAM_t *P) {
    for (int i = 0; i < P->TAG_COUNT; i++) {
        const LOGIC_TAG_t *G = &P->TAGS[i];
        LOGIC_STATE_t *S = &P->STATES[i];
        int PIN = GPIO_OF(G);
        if (G->KIND == TAG_INPUT && PIN < 0) {
            bool ON = false;
            S->GOOD = IO_PINS_LOGIC_GET(G->PIN, &ON);
            S->VALUE = S->GOOD ? ON : S->VALUE;
        } else if (G->KIND == TAG_INPUT) {
            bool ON = (gpio_get_level(PIN) != 0) != G->INVERT;
            if (S->KNOWN && ON == (S->LAST != 0)) { // a level counts when it came twice
                S->VALUE = ON;
                S->GOOD = true;
            }
            S->LAST = ON;
            S->KNOWN = true;
        } else if (G->KIND == TAG_ADC) {
            float MV = 0;
            S->GOOD = (G->CHANNEL > 0 ? ANALOG_READ(G->CHANNEL, &MV) : ADC_READ(PIN, &MV)) &&
                      !(G->MV_FROM > 0 && MV < G->MV_FROM / 2);
            S->VALUE = S->GOOD ? G->FROM + (MV - G->MV_FROM) / (G->MV_TO - G->MV_FROM) * (G->TO - G->FROM) : S->VALUE;
        }
    }
}

static bool ONE_WRITE(const LOGIC_TAG_t *G, const LOGIC_STATE_t *S, double V) {
    int PIN = GPIO_OF(G);
    switch (G->KIND) {
    case TAG_OUTPUT:
        return PIN < 0 ? IO_PINS_LOGIC_SET(G->PIN, V != 0) : gpio_set_level(PIN, (V != 0) != G->INVERT) == ESP_OK;
    case TAG_PWM:
        return PWM_WRITE(G, S, V);
    default:
        V = G->MV_FROM + (V - G->FROM) / (G->TO - G->FROM) * (G->MV_TO - G->MV_FROM);
        return ANALOG_WRITE(G->CHANNEL, fmin(fmax(V, G->MV_FROM), G->MV_TO));
    }
}

int LOGIC_IO_WRITE(LOGIC_PROGRAM_t *P, int SLOT, bool SAFE) {
    int64_t NOW = esp_timer_get_time();
    bool ALL = NOW >= AGAIN_AT[SLOT]; // an output chip may have lost its levels
    int BAD = 0;
    AGAIN_AT[SLOT] = ALL ? NOW + AGAIN_US : AGAIN_AT[SLOT];
    for (int ROUND = 0; ROUND < 2; ROUND++) { // first what goes off, so two contactors are never on together
        for (int i = 0; i < P->TAG_COUNT; i++) {
            const LOGIC_TAG_t *G = &P->TAGS[i];
            LOGIC_STATE_t *S = &P->STATES[i];
            double V = SAFE ? G->SAFE : S->VALUE;
            bool ON = G->KIND == TAG_OUTPUT && V != 0;
            if ((G->KIND != TAG_OUTPUT && G->KIND != TAG_PWM && G->KIND != TAG_DAC) || ON != (ROUND == 1)) {
                continue;
            }
            if (G->KIND == TAG_PWM) {
                V = fmin(fmax(V, 0), 100);
            }
            if (S->KNOWN && S->LAST == V && !ALL) {
                continue;
            }
            /* Without an answer nothing more is switched on there, and each try costs time on the bus. */
            bool TCA = G->PIN > 0 && G->PIN < LOGIC_PIN_GPIO;
            S->KNOWN = !(TCA && NOW < TROUBLE_UNTIL[SLOT]) && ONE_WRITE(G, S, V);
            S->LAST = V;
            BAD += !S->KNOWN;
            if (!S->KNOWN && TCA && NOW >= TROUBLE_UNTIL[SLOT]) {
                TROUBLE_UNTIL[SLOT] = NOW + TROUBLE_US;
            }
        }
    }
    return BAD;
}

/* ==================== for the page ==================== */
static void PIN_ADD(cJSON *A, const char *NAME, const char *USER, const char *NOTE, bool OUT, bool ANALOG) {
    cJSON *O = cJSON_CreateObject();
    cJSON_AddStringToObject(O, "PIN", NAME);
    cJSON_AddBoolToObject(O, "OUTPUT", OUT);
    cJSON_AddBoolToObject(O, "ADC", ANALOG);
    cJSON_AddStringToObject(O, "NOTE", NOTE);
    cJSON_AddStringToObject(O, "USED", USER != NULL ? USER : "");
    cJSON_AddItemToArray(A, O);
}

static void CHANNELS_ADD(cJSON *D, const char *KEY, int COUNT, bool OUT) {
    cJSON *A = cJSON_AddArrayToObject(D, KEY);
    for (int i = 1; i <= COUNT; i++) {
        cJSON *O = cJSON_CreateObject();
        cJSON_AddNumberToObject(O, "CHANNEL", i);
        cJSON_AddStringToObject(O, "CHIP", OUT ? ANALOG_OUTPUT_NAME(i) : ANALOG_INPUT_NAME(i));
        cJSON_AddStringToObject(O, "USED", CHANNEL_USED(i, OUT, -1) ? "BELONGS TO A LOGIC PROGRAM" : "");
        cJSON_AddBoolToObject(O, "THERE", ANALOG_THERE(i, OUT));
        cJSON_AddItemToArray(A, O);
    }
}

cJSON *LOGIC_IO_JSON(void) {
    static const struct {
        int8_t PIN;
        const char *NOTE;
    } NOTES[] = {BOARD_PIN_NOTES};
    cJSON *D = cJSON_CreateObject();
    cJSON *A = cJSON_AddArrayToObject(D, "PINS");
    char NAME[12];
    for (int PIN = 1; PIN <= TCA_PINS; PIN++) {
        snprintf(NAME, sizeof(NAME), "C%d", PIN);
        PIN_ADD(A, NAME, TCA_USER(PIN, -1), PIN >= 12 && PIN <= 14 ? "Lamp of the board while no program uses it" : "", true,
                false);
    }
    for (int PIN = 0; PIN < BOARD_PIN_COUNT; PIN++) {
        adc_channel_t X;
        const char *NOTE = "";
        if (!PIN_SELECTABLE(PIN, false)) {
            continue;
        }
        for (size_t i = 0; i < sizeof(NOTES) / sizeof(NOTES[0]); i++) {
            NOTE = NOTES[i].PIN == PIN ? NOTES[i].NOTE : NOTE;
        }
        snprintf(NAME, sizeof(NAME), "GPIO%d", PIN);
        PIN_ADD(A, NAME, GPIO_USER(PIN, -1), NOTE, PIN_SELECTABLE(PIN, true), ADC_CHANNEL(PIN, &X));
    }
    CHANNELS_ADD(D, "ANALOG_INPUTS", ANALOG_INPUTS(), false);
    CHANNELS_ADD(D, "ANALOG_OUTPUTS", ANALOG_OUTPUTS(), true);
    cJSON_AddBoolToObject(D, "CHIP", IO_PINS_CHIP()); // the TCA9555 is there
    cJSON_AddNumberToObject(D, "PROGRAMS_MAX", LOGIC_PROGRAMS_MAX);
    cJSON_AddNumberToObject(D, "TAGS_MAX", LOGIC_TAGS_MAX);
    cJSON_AddNumberToObject(D, "RUNGS_MAX", LOGIC_RUNGS_MAX);
    cJSON_AddNumberToObject(D, "CONTACTS_MAX", LOGIC_CONTACTS_MAX);
    cJSON_AddNumberToObject(D, "OUTPUTS_MAX", LOGIC_OUTPUTS_MAX);
    size_t USED, ALL;
    if (DEVICE_STORE_ROOM(&USED, &ALL)) { // the flash for templates
        cJSON_AddNumberToObject(D, "STORAGE_USED", USED);
        cJSON_AddNumberToObject(D, "STORAGE_SIZE", ALL);
    }
    return D;
}
