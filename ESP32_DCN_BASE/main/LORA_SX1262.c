/*
 * LORA_SX1262.c
 *
 * LoRa radio Semtech SX1262 on the SPI bus of the SD card, for COMM_LORA.c. Pins in BOARD_CONFIG.h.
 * TODO: CONFIRM the module. Modules with a crystal and with a TCXO on DIO3 (1.8 V) both work: the start finds out.
 * DIO2 switches the antenna, as on most modules. The command numbers are from the SX1262 data sheet.
 * Not tested with a module. Only the LoRa task calls these functions, so they need no lock.
 */
#include "COMM_LORA.h"

#include <string.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "BOARD_CONFIG.h"
#include "GPIO_CONFIGURATION.h"
#include "LORA_PAYLOAD.h"

#define LORA_SPI_HOST SPI2_HOST // the same bus as in SD_CARD.c
#define LORA_SPI_HZ (4 * 1000 * 1000)
#define BUSY_WAIT_MS 200

#define CMD_SET_SLEEP 0x84
#define CMD_SET_STANDBY 0x80 // 0: RC clock, 1: crystal
#define CMD_SET_TX 0x83
#define CMD_SET_RX 0x82
#define CMD_REGULATOR 0x96
#define CMD_CALIBRATE 0x89
#define CMD_CALIBRATE_IMAGE 0x98
#define CMD_PA_CONFIG 0x95
#define CMD_TX_POWER 0x8E
#define CMD_WRITE_REGISTER 0x0D
#define CMD_READ_REGISTER 0x1D
#define CMD_WRITE_BUFFER 0x0E
#define CMD_READ_BUFFER 0x1E
#define CMD_IRQ_MASK 0x08
#define CMD_IRQ_GET 0x12
#define CMD_IRQ_CLEAR 0x02
#define CMD_DIO2_SWITCH 0x9D
#define CMD_DIO3_TCXO 0x97
#define CMD_FREQUENCY 0x86
#define CMD_PACKET_TYPE 0x8A
#define CMD_MODULATION 0x8B
#define CMD_PACKET 0x8C
#define CMD_BUFFER_BASE 0x8F
#define CMD_RX_BUFFER 0x13
#define CMD_PACKET_STATUS 0x14
#define CMD_ERRORS_GET 0x17
#define CMD_ERRORS_CLEAR 0x07

#define REG_SYNC_WORD 0x0740
#define REG_IQ 0x0736
#define REG_TX_CLAMP 0x08D8
#define REG_TX_MODULATION 0x0889
#define SYNC_PRIVATE_1 0x14 // LoRa sync word of a private network, also the value after a reset
#define SYNC_PRIVATE_2 0x24

#define IRQ_TX_DONE 0x0001
#define IRQ_RX_DONE 0x0002
#define IRQ_HEADER_ERROR 0x0020
#define IRQ_CRC_ERROR 0x0040
#define IRQ_TIMEOUT 0x0200
#define ERROR_CRYSTAL 0x0020

static const char *TAG = "SX1262";
static spi_device_handle_t DEVICE;
static uint16_t BANDWIDTH;
static uint32_t LONGEST_MS; // time on the air of the longest frame

/* false: the radio is busy too long, or it is missing and the pin is not driven. */
static bool READY(void) {
    const int64_t T0 = esp_timer_get_time();
    while (gpio_get_level(LORA_BUSY_PIN) != 0) {
        if (esp_timer_get_time() - T0 > BUSY_WAIT_MS * 1000) {
            return false;
        }
        if (esp_timer_get_time() - T0 > 1000) {
            vTaskDelay(1);
        }
    }
    return true;
}

/* Sends HEAD and OUT, or reads IN after HEAD. */
static esp_err_t EXCHANGE(const uint8_t *HEAD, size_t H, const uint8_t *OUT, uint8_t *IN, size_t N) {
    static WORD_ALIGNED_ATTR uint8_t TX[LORA_FRAME_MAX + 9], RX[LORA_FRAME_MAX + 9];
    if (DEVICE == NULL || H + N > LORA_FRAME_MAX + 5) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!READY()) {
        return ESP_ERR_TIMEOUT;
    }
    memset(TX, 0, H + N);
    memcpy(TX, HEAD, H);
    if (OUT != NULL && N > 0) {
        memcpy(TX + H, OUT, N);
    }
    spi_transaction_t T = {.length = 8 * (H + N), .tx_buffer = TX, .rx_buffer = RX};
    esp_err_t r = spi_device_transmit(DEVICE, &T);
    if (r == ESP_OK && IN != NULL) {
        memcpy(IN, RX + H, N);
    }
    return r;
}

/* SEND_COMMAND(&r, command, bytes...) keeps the first error in r. */
static void COMMAND(esp_err_t *r, uint8_t C, const uint8_t *D, size_t N) {
    if (*r == ESP_OK) {
        *r = EXCHANGE(&C, 1, D, NULL, N);
        if (*r != ESP_OK) {
            ESP_LOGE(TAG, "command 0x%02X: %s", C, esp_err_to_name(*r));
        }
    }
}
#define SEND_COMMAND(R, C, ...) COMMAND(R, C, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

/* A status byte comes before the answer. */
static esp_err_t ASK(uint8_t C, uint8_t *IN, size_t N) {
    const uint8_t HEAD[] = {C, 0};
    return EXCHANGE(HEAD, sizeof(HEAD), NULL, IN, N);
}

static esp_err_t REGISTER_READ(uint16_t A, uint8_t *IN, size_t N) {
    const uint8_t HEAD[] = {CMD_READ_REGISTER, A >> 8, A & 0xFF, 0};
    return EXCHANGE(HEAD, sizeof(HEAD), NULL, IN, N);
}

/* Changes only the bits of MASK. */
static void REGISTER_BITS(esp_err_t *r, uint16_t A, uint8_t MASK, uint8_t BITS) {
    uint8_t V = 0;
    if (*r == ESP_OK) {
        *r = REGISTER_READ(A, &V, 1);
    }
    SEND_COMMAND(r, CMD_WRITE_REGISTER, A >> 8, A & 0xFF, (V & ~MASK) | BITS);
}

/* Starts the 32 MHz clock. A module with TCXO needs its supply from DIO3 first. */
static esp_err_t CLOCK_START(void) {
    uint8_t E[2] = {0};
    esp_err_t r = ESP_OK;
    for (int TCXO = 0; TCXO <= 1; TCXO++) {
        if (TCXO) {
            SEND_COMMAND(&r, CMD_SET_STANDBY, 0);
            SEND_COMMAND(&r, CMD_DIO3_TCXO, 0x02, 0x00, 0x02, 0x80); // 1.8 V, 10 ms to start
        }
        SEND_COMMAND(&r, CMD_ERRORS_CLEAR, 0, 0);
        SEND_COMMAND(&r, CMD_CALIBRATE, 0x7F);
        vTaskDelay(pdMS_TO_TICKS(20));
        SEND_COMMAND(&r, CMD_SET_STANDBY, 1);
        vTaskDelay(pdMS_TO_TICKS(20));
        if (r == ESP_OK) {
            r = ASK(CMD_ERRORS_GET, E, sizeof(E));
        }
        if (r != ESP_OK || ((E[0] << 8 | E[1]) & ERROR_CRYSTAL) == 0) {
            ESP_LOGI(TAG, "clock: %s", TCXO ? "TCXO on DIO3" : "crystal");
            return r;
        }
    }
    ESP_LOGE(TAG, "the 32 MHz clock does not start, errors 0x%02X%02X", E[0], E[1]);
    return ESP_ERR_NOT_FINISHED;
}

static void POWER_SET(esp_err_t *r, int DBM) {
    /* Best amplifier setting for the highest power of each step, from the data sheet. */
    static const struct {
        int8_t UP_TO, ADD;
        uint8_t DUTY, HP_MAX;
    } STEPS[] = {{14, 8, 2, 2}, {17, 5, 2, 3}, {20, 2, 3, 5}, {22, 0, 4, 7}};
    int i = 0;
    DBM = DBM > 22 ? 22 : DBM;
    while (DBM > STEPS[i].UP_TO) {
        i++;
    }
    SEND_COMMAND(r, CMD_PA_CONFIG, STEPS[i].DUTY, STEPS[i].HP_MAX, 0, 1);
    REGISTER_BITS(r, REG_TX_CLAMP, 0x1E, 0x1E); // a badly fitting antenna must not harm the radio
    SEND_COMMAND(r, CMD_TX_POWER, (uint8_t)(DBM + STEPS[i].ADD), 0x04);
}

static void PACKET_SET(esp_err_t *r, size_t N) {
    SEND_COMMAND(r, CMD_PACKET, 0, 8, 0, (uint8_t)N, 1, 0); // preamble 8, header, length, CRC on, IQ standard
}

static void LISTEN(esp_err_t *r) {
    PACKET_SET(r, LORA_FRAME_MAX);
    SEND_COMMAND(r, CMD_IRQ_CLEAR, 0xFF, 0xFF);
    SEND_COMMAND(r, CMD_SET_RX, 0xFF, 0xFF, 0xFF); // until something else is asked for
}

static esp_err_t RADIO_SET(const LORA_SETTINGS_t *S) {
    const uint32_t KHZ = S->FREQUENCY_KHZ, F = (uint32_t)(((uint64_t)KHZ * 1000 << 25) / 32000000);
    const uint8_t BW = S->BANDWIDTH_KHZ == 500 ? 6 : S->BANDWIDTH_KHZ == 250 ? 5 : 4;
    const uint16_t IRQ = IRQ_TX_DONE | IRQ_RX_DONE | IRQ_HEADER_ERROR | IRQ_CRC_ERROR | IRQ_TIMEOUT;
    /* The slow settings need the low data rate mode: a symbol longer than 16 ms. */
    const bool SLOW = (1u << S->SPREADING_FACTOR) / S->BANDWIDTH_KHZ >= 16;
    static const struct {
        uint32_t ABOVE;
        uint8_t FROM, TO;
    } BANDS[] = {
        {900000, 0xE1, 0xE9}, {850000, 0xD7, 0xDB}, {770000, 0xC1, 0xC5}, {460000, 0x75, 0x81}, {0, 0x6B, 0x6F}};
    int B = 0;
    while (KHZ <= BANDS[B].ABOVE) {
        B++;
    }
    esp_err_t r = ESP_OK;
    SEND_COMMAND(&r, CMD_REGULATOR, 1);
    SEND_COMMAND(&r, CMD_DIO2_SWITCH, 1);
    SEND_COMMAND(&r, CMD_CALIBRATE_IMAGE, BANDS[B].FROM, BANDS[B].TO);
    SEND_COMMAND(&r, CMD_PACKET_TYPE, 1);
    SEND_COMMAND(&r, CMD_FREQUENCY, F >> 24, F >> 16 & 0xFF, F >> 8 & 0xFF, F & 0xFF);
    POWER_SET(&r, S->POWER_DBM);
    SEND_COMMAND(&r, CMD_MODULATION, S->SPREADING_FACTOR, BW, S->CODING_RATE - 4, SLOW);
    SEND_COMMAND(&r, CMD_BUFFER_BASE, 0, 0);
    SEND_COMMAND(&r, CMD_WRITE_REGISTER, REG_SYNC_WORD >> 8, REG_SYNC_WORD & 0xFF, SYNC_PRIVATE_1, SYNC_PRIVATE_2);
    REGISTER_BITS(&r, REG_IQ, 0x04, 0x04);
    SEND_COMMAND(&r, CMD_IRQ_MASK, IRQ >> 8, IRQ & 0xFF, IRQ >> 8, IRQ & 0xFF, 0, 0, 0, 0);
    LISTEN(&r);
    return r;
}

static void STOP(void) {
    if (DEVICE != NULL) {
        esp_err_t r = ESP_OK;
        SEND_COMMAND(&r, CMD_SET_STANDBY, 0);
        SEND_COMMAND(&r, CMD_SET_SLEEP, 0);
        spi_bus_remove_device(DEVICE); // the bus stays for the SD card
        DEVICE = NULL;
    }
    if (PINS_OK(PINS_LORA)) {
        gpio_reset_pin(LORA_BUSY_PIN);
        gpio_reset_pin(LORA_DIO1_PIN);
        gpio_reset_pin(LORA_CS_PIN);
        gpio_reset_pin(LORA_RESET_PIN);
        PINS_GIVE(PINS_LORA);
    }
}

static esp_err_t PORT_OPEN(void) {
    static const int8_t PINS[] = {LORA_CS_PIN, LORA_BUSY_PIN, LORA_DIO1_PIN, LORA_RESET_PIN};
    const spi_bus_config_t BUS = {.mosi_io_num = PIN_NUM_MOSI,
                                  .miso_io_num = PIN_NUM_MISO,
                                  .sclk_io_num = PIN_NUM_CLK,
                                  .quadwp_io_num = -1,
                                  .quadhd_io_num = -1,
                                  .max_transfer_sz = 2000};
    const spi_device_interface_config_t D = {
        .mode = 0, .clock_speed_hz = LORA_SPI_HZ, .spics_io_num = LORA_CS_PIN, .queue_size = 1};
    const gpio_config_t IN = {.pin_bit_mask = 1ULL << (LORA_BUSY_PIN & 63) | 1ULL << (LORA_DIO1_PIN & 63),
                              .mode = GPIO_MODE_INPUT};
    esp_err_t r = PINS_TAKE(PINS_LORA, PINS, sizeof(PINS));
    if (r != ESP_OK) {
        return r;
    }
    r = spi_bus_initialize(LORA_SPI_HOST, &BUS, SPI_DMA_CH_AUTO);
    if (r == ESP_OK || r == ESP_ERR_INVALID_STATE) { // the SD card or Ethernet has started it already
        r = gpio_config(&IN);
    }
    if (r == ESP_OK) {
        gpio_reset_pin(LORA_RESET_PIN);
        gpio_set_level(LORA_RESET_PIN, 1);
        r = gpio_set_direction(LORA_RESET_PIN, GPIO_MODE_OUTPUT);
    }
    return r == ESP_OK ? spi_bus_add_device(LORA_SPI_HOST, &D, &DEVICE) : r;
}

static esp_err_t START(const LORA_SETTINGS_t *S) {
    uint8_t SYNC[2] = {0};
    if (LORA_CS_PIN < 0 || LORA_BUSY_PIN < 0 || LORA_DIO1_PIN < 0 || LORA_RESET_PIN < 0) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    BANDWIDTH = S->BANDWIDTH_KHZ;
    LONGEST_MS = LORA_FRAME_MS(S);
    esp_err_t r = PORT_OPEN();
    if (r == ESP_OK) {
        gpio_set_level(LORA_RESET_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(20));
        gpio_set_level(LORA_RESET_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(20));
        SEND_COMMAND(&r, CMD_SET_STANDBY, 0);
    }
    if (r == ESP_OK) {
        r = REGISTER_READ(REG_SYNC_WORD, SYNC, sizeof(SYNC));
    }
    if (r == ESP_OK && (SYNC[0] != SYNC_PRIVATE_1 || SYNC[1] != SYNC_PRIVATE_2)) {
        ESP_LOGE(TAG, "wrong answer 0x%02X%02X, no SX1262 found", SYNC[0], SYNC[1]);
        r = ESP_ERR_NOT_FOUND;
    }
    if (r == ESP_OK) {
        r = CLOCK_START();
    }
    if (r == ESP_OK) {
        r = RADIO_SET(S);
    }
    ESP_LOGI(TAG, "start: %s", esp_err_to_name(r));
    if (r != ESP_OK) {
        STOP();
    }
    return r;
}

/* Waits for DIO1 and returns what happened, 0: nothing. */
static uint16_t EVENT(uint32_t WAIT_MS) {
    const int64_t T0 = esp_timer_get_time();
    uint8_t I[2] = {0};
    while (gpio_get_level(LORA_DIO1_PIN) == 0) {
        if (esp_timer_get_time() - T0 >= WAIT_MS * 1000LL) {
            return 0;
        }
        vTaskDelay(1);
    }
    esp_err_t r = ASK(CMD_IRQ_GET, I, sizeof(I));
    SEND_COMMAND(&r, CMD_IRQ_CLEAR, I[0], I[1]);
    return r == ESP_OK ? I[0] << 8 | I[1] : 0;
}

static bool SEND(const uint8_t *FRAME, size_t N) {
    esp_err_t r = ESP_OK;
    if (N == 0 || N > LORA_FRAME_MAX) {
        return false;
    }
    SEND_COMMAND(&r, CMD_SET_STANDBY, 0);
    REGISTER_BITS(&r, REG_TX_MODULATION, 0x04, BANDWIDTH == 500 ? 0 : 0x04);
    PACKET_SET(&r, N);
    if (r == ESP_OK) {
        const uint8_t HEAD[] = {CMD_WRITE_BUFFER, 0};
        r = EXCHANGE(HEAD, sizeof(HEAD), FRAME, NULL, N);
    }
    SEND_COMMAND(&r, CMD_IRQ_CLEAR, 0xFF, 0xFF);
    SEND_COMMAND(&r, CMD_SET_TX, 0, 0, 0);
    bool OK = r == ESP_OK && (EVENT(LONGEST_MS + 1000) & IRQ_TX_DONE) != 0;
    r = ESP_OK;
    SEND_COMMAND(&r, CMD_SET_STANDBY, 0);
    LISTEN(&r);
    return OK;
}

static int RECEIVE(uint8_t *FRAME, size_t MAX_N, uint32_t WAIT_MS, int *RSSI) {
    uint8_t B[2] = {0}, P[3] = {0};
    uint16_t E = EVENT(WAIT_MS);
    if ((E & IRQ_RX_DONE) == 0 || (E & (IRQ_CRC_ERROR | IRQ_HEADER_ERROR)) != 0) {
        return 0;
    }
    if (ASK(CMD_RX_BUFFER, B, sizeof(B)) != ESP_OK || ASK(CMD_PACKET_STATUS, P, sizeof(P)) != ESP_OK || B[0] == 0 ||
        B[0] > MAX_N) {
        return 0;
    }
    const uint8_t HEAD[] = {CMD_READ_BUFFER, B[1], 0};
    if (EXCHANGE(HEAD, sizeof(HEAD), NULL, FRAME, B[0]) != ESP_OK) {
        return 0;
    }
    *RSSI = -P[0] / 2;
    return B[0];
}

const LORA_RADIO_t LORA_RADIO_SX1262 = {"SX1262", START, STOP, SEND, RECEIVE};
