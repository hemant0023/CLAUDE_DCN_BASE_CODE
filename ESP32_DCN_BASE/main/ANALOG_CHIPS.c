/*
 * ANALOG_CHIPS.c
 *
 * ADC and DAC chips on the I2C bus, for the logic programs. The ESP32-S3 has an ADC on GPIO 1 to 10, but no DAC.
 *
 *   ADS1115  4 inputs, 16 bits, 0 to 3300 mV     address 0x48 (pin ADDR to GND)
 *   MCP4728  4 outputs, 12 bits, 0 to 2048 mV    address 0x60 (as delivered, pin LDAC to GND)
 *
 * CHOSEN 2026-12-30: Czarai asked for the best ones. TODO: CONFIRM when the board is drawn. Both must have 3.3 V: with
 * 5 V they need 3.5 V as high level on SDA and SCL, which the ESP32-S3 does not give. An input must never have more
 * than 3.6 V, so 0 to 10 V needs a divider, and 4 to 20 mA a resistor of 150 ohms (600 to 3000 mV). An output needs an
 * amplifier for 0 to 10 V or 4 to 20 mA. See docs/PLC.md.
 *
 * Another chip needs its three functions and a line in CHIPS, nothing else. Its channels are counted after those of the
 * lines above. The functions run in the task of the logic, so none of them may wait: ADS1115_READ gives the last
 * result and starts the next conversion. An SPI chip needs its own pins in BOARD_CONFIG.h and GPIO_CONFIGURATION.c.
 */
#include <math.h>

#include <esp_timer.h>

#include "I2C_CONFIGURATION.h"
#include "LOGIC.h"

#define AGAIN_US (10 * 1000000LL) // a chip that does not answer is started again after this time

/* ==================== ADS1115 ==================== */
#define ADS_INPUTS 4
#define ADS_WAIT_US 5000   // one conversion with 250 per second, and some reserve
#define ADS_OLD_US 1000000 // older results do not count

typedef struct {
    bool BUSY;
    uint8_t NOW; // the channel that is measured now
    int64_t STARTED_US;
    int64_t WANTED_US[ADS_INPUTS], READ_US[ADS_INPUTS]; // 0: never
    float MV[ADS_INPUTS];
} ADS_t;
static ADS_t ADS;

static bool ADS1115_START(uint8_t ADDRESS) {
    ADS = (ADS_t){0};
    return I2C_THERE(ADDRESS);
}

/* One conversion of this input against GND, +-4096 mV, 250 per second, comparator off. */
static bool ADS_CONVERT(uint8_t ADDRESS, int CHANNEL) {
    uint16_t C = 1 << 15 | (4 + CHANNEL) << 12 | 1 << 9 | 1 << 8 | 5 << 5 | 3;
    ADS.NOW = CHANNEL;
    ADS.STARTED_US = esp_timer_get_time();
    ADS.BUSY = I2C_write_bytes(ADDRESS, 1, (uint8_t[]){C >> 8, C & 0xFF}, 2) == ESP_OK;
    return ADS.BUSY;
}

static bool ADS_RESULT(uint8_t ADDRESS) {
    uint8_t D[2];
    if (I2C__read(ADDRESS, 0, D, 2) != ESP_OK) {
        return false;
    }
    ADS.MV[ADS.NOW] = (int16_t)(D[0] << 8 | D[1]) * 0.125f;
    ADS.READ_US[ADS.NOW] = esp_timer_get_time();
    ADS.BUSY = false;
    return true;
}

/* false: the chip does not answer. MV is NAN until there is a result. */
static bool ADS1115_READ(uint8_t ADDRESS, int CHANNEL, float *MV) {
    int64_t T = esp_timer_get_time();
    ADS.WANTED_US[CHANNEL] = T;
    if (ADS.BUSY && T - ADS.STARTED_US >= ADS_WAIT_US && !ADS_RESULT(ADDRESS)) {
        return false;
    }
    for (int i = 1; !ADS.BUSY && i <= ADS_INPUTS; i++) { // the next one that a program uses
        int NEXT = (ADS.NOW + i) % ADS_INPUTS;
        if (ADS.WANTED_US[NEXT] > 0 && T - ADS.WANTED_US[NEXT] < ADS_OLD_US * 10 && !ADS_CONVERT(ADDRESS, NEXT)) {
            return false;
        }
    }
    /* A program with a slow cycle comes rarely, so its result may be as old as a few of its cycles. */
    *MV = ADS.READ_US[CHANNEL] > 0 && T - ADS.READ_US[CHANNEL] < ADS_OLD_US * 10 ? ADS.MV[CHANNEL] : NAN;
    return true;
}

/* ==================== MCP4728 ==================== */
#define MCP_MV 2048.0f // its own reference. More would depend on the supply voltage

/* "Multi-write": the output changes at once, the EEPROM of the chip is not used, so nothing wears out. */
static bool MCP4728_WRITE(uint8_t ADDRESS, int CHANNEL, float MV) {
    int X = lroundf(MV / MCP_MV * 4096);
    X = X < 0 ? 0 : X > 4095 ? 4095 : X;
    return I2C_write_bytes(ADDRESS, 0x40 | CHANNEL << 1, (uint8_t[]){0x80 | X >> 8, X & 0xFF}, 2) == ESP_OK;
}

/* ==================== list ==================== */
typedef struct {
    const char *NAME;
    uint8_t ADDRESS;
    uint8_t INPUTS, OUTPUTS;
    float MV; // the largest output
    bool (*START)(uint8_t ADDRESS);                     // false: no answer
    bool (*READ)(uint8_t ADDRESS, int CHANNEL, float *MV); // CHANNEL from 0
    bool (*WRITE)(uint8_t ADDRESS, int CHANNEL, float MV);
} CHIP_t;

static const CHIP_t CHIPS[] = {
    {.NAME = "ADS1115", .ADDRESS = 0x48, .INPUTS = ADS_INPUTS, .START = ADS1115_START, .READ = ADS1115_READ},
    {.NAME = "MCP4728", .ADDRESS = 0x60, .OUTPUTS = 4, .MV = MCP_MV, .START = I2C_THERE, .WRITE = MCP4728_WRITE},
};

#define CHIP_COUNT (sizeof(CHIPS) / sizeof(CHIPS[0]))
static bool READY[CHIP_COUNT];
static int64_t NEXT_US[CHIP_COUNT];

static int CHANNELS(bool OUT) {
    int N = 0;
    for (size_t i = 0; i < CHIP_COUNT; i++) {
        N += OUT ? CHIPS[i].OUTPUTS : CHIPS[i].INPUTS;
    }
    return N;
}

/* CHANNEL becomes the one of this chip, from 0. NULL: not there. */
static const CHIP_t *FIND(int *CHANNEL, bool OUT) {
    int N = *CHANNEL - 1;
    for (size_t i = 0; N >= 0 && i < CHIP_COUNT; i++) {
        int HAS = OUT ? CHIPS[i].OUTPUTS : CHIPS[i].INPUTS;
        if (N < HAS) {
            *CHANNEL = N;
            return &CHIPS[i];
        }
        N -= HAS;
    }
    return NULL;
}

static bool WORKS(const CHIP_t *C) {
    int i = C - CHIPS;
    int64_t NOW = esp_timer_get_time();
    if (!READY[i] && NOW >= NEXT_US[i]) {
        READY[i] = C->START(C->ADDRESS);
        NEXT_US[i] = NOW + AGAIN_US;
    }
    return READY[i];
}

int ANALOG_INPUTS(void) {
    return CHANNELS(false);
}

int ANALOG_OUTPUTS(void) {
    return CHANNELS(true);
}

const char *ANALOG_INPUT_NAME(int CHANNEL) {
    const CHIP_t *C = FIND(&CHANNEL, false);
    return C != NULL ? C->NAME : "";
}

const char *ANALOG_OUTPUT_NAME(int CHANNEL) {
    const CHIP_t *C = FIND(&CHANNEL, true);
    return C != NULL ? C->NAME : "";
}

float ANALOG_OUTPUT_MV(int CHANNEL) {
    const CHIP_t *C = FIND(&CHANNEL, true);
    return C != NULL ? C->MV : 0;
}

bool ANALOG_THERE(int CHANNEL, bool OUT) {
    const CHIP_t *C = FIND(&CHANNEL, OUT);
    return C != NULL && (READY[C - CHIPS] || I2C_THERE(C->ADDRESS));
}

bool ANALOG_READ(int CHANNEL, float *MV) {
    const CHIP_t *C = FIND(&CHANNEL, false);
    if (C == NULL || !WORKS(C)) {
        return false;
    }
    READY[C - CHIPS] = C->READ(C->ADDRESS, CHANNEL, MV);
    return READY[C - CHIPS] && isfinite(*MV);
}

bool ANALOG_WRITE(int CHANNEL, float MV) {
    const CHIP_t *C = FIND(&CHANNEL, true);
    if (C == NULL || !WORKS(C)) {
        return false;
    }
    READY[C - CHIPS] = C->WRITE(C->ADDRESS, CHANNEL, MV);
    return READY[C - CHIPS];
}
