/*
 * BOARD_CONFIG.h
 *
 * All pins, ports and limits of the board. The build target chooses the board: esp32s3 or esp32.
 * No other file has a pin number. -1: not connected, or not decided yet.
 *
 * ESP32-S3 N16R8: do not use GPIO 26 to 37 (flash and PSRAM) or 19 and 20 (USB). 22 to 25 do not exist.
 * The RS485 send pin (DE) needs a resistor to ground on the board: the program can hold it only after the start.
 */
#ifndef MAIN_BOARD_CONFIG_H_
#define MAIN_BOARD_CONFIG_H_

#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/uart.h"

/* ==================== serial ports, the same on both boards ==================== */
#define RS485_UART_NUM UART_NUM_0       // the log is on USB (ESP32-S3) or only on the web debug page (ESP32)
#define RS232_UART_NUM UART_NUM_1
#define RS485_SELECT_ON_LEVEL 0         // TODO: CONFIRM. Level that switches the 1-to-4 multiplexer on
#define MODULE_UART_NUM UART_NUM_2      // GSM or LoRa, setting UART2_USE

#if CONFIG_IDF_TARGET_ESP32S3
/* ==================== ESP32-S3, 16 MB flash, 8 MB PSRAM ==================== */
#define BOARD_NAME "ESP32-S3 N16R8"

#define RS485_TXD_PIN GPIO_NUM_17
#define RS485_RXD_PIN GPIO_NUM_18
#define RS485_DE_PIN GPIO_NUM_9
#define RS485_RE_PIN GPIO_NUM_8
#define RS485_BOOT_TXD_PIN GPIO_NUM_43  // UART0 sends the start-up text of the chip here

/* TODO: CONFIRM. Choose one of 4 RS485 ports. */
#define RS485_SELECT_A_PIN GPIO_NUM_4
#define RS485_SELECT_B_PIN GPIO_NUM_5
#define RS485_SELECT_ENABLE_PIN GPIO_NUM_6
/* CHANGE 2026-12-29: the number of RS485 ports is set here, no longer on a web page.
 * REASON: Czarai: it is defined in the code. 1: one port. 4: four ports with the 1-to-4 multiplexer and the pins above. */
#define RS485_PORT_COUNT 1

#define RS232_TXD_PIN GPIO_NUM_1
#define RS232_RXD_PIN GPIO_NUM_2
#define RS232_DTR_PIN GPIO_NUM_16
#define RS232_RTS_PIN GPIO_NUM_NC       // not connected, so no flow control
#define RS232_CTS_PIN GPIO_NUM_NC

/* TODO: CONFIRM. Standard values, the pins are settings. Proposed when they are connected: power key 7, reset 15. */
#define GSM_TXD_PIN GPIO_NUM_47
#define GSM_RXD_PIN GPIO_NUM_48
#define GSM_POWER_KEY_PIN GPIO_NUM_NC
#define GSM_RESET_N_PIN GPIO_NUM_NC

/* TODO: CONFIRM. LoRa module on the SPI bus of the SD card. Same pins as GSM, so only one of the two can be fitted. */
#define LORA_CS_PIN GPIO_NUM_47
#define LORA_BUSY_PIN GPIO_NUM_48
#define LORA_DIO1_PIN GPIO_NUM_7
#define LORA_RESET_PIN GPIO_NUM_15

/* TODO: CONFIRM. Ethernet W5500 on the SPI bus of the SD card. */
#define ETH_CS_PIN GPIO_NUM_14
#define ETH_INT_PIN GPIO_NUM_21
#define ETH_RESET_PIN GPIO_NUM_41

#define I2C_PORT I2C_NUM_1
#define I2C_MASTER_SDA GPIO_NUM_38
#define I2C_MASTER_SCL GPIO_NUM_39

#define PIN_NUM_MISO GPIO_NUM_13
#define PIN_NUM_MOSI GPIO_NUM_11
#define PIN_NUM_CLK GPIO_NUM_12
#define PIN_NUM_CS GPIO_NUM_10

#define IN_PIN_1 GPIO_NUM_0             // BOOT button
#define TCA9555_FEEDBACK_GPIO GPIO_NUM_42
#define LED_OUTPUT_BOOT GPIO_NUM_40

/* Pins that a setting must not choose: 0, 3, 45, 46 decide how the chip starts, 19, 20 USB, 22 to 25 do not exist,
 * 26 to 37 flash and PSRAM, 43, 44 start-up text and flashing. */
#define BOARD_PIN_COUNT 49
#define BOARD_PINS_RESERVED \
    (1ULL << 0 | 1ULL << 3 | 0x3ULL << 19 | 0xFULL << 22 | 0xFFFULL << 26 | 0xFULL << 43)
#define BOARD_PINS_INPUT_ONLY 0ULL
/* What is on these free pins on the drawing of DCN_ESP32 V1.0. The logic builder shows it, see docs/BOARD.md. */
#define BOARD_PIN_NOTES {4, "RTS of RS232"}, {5, "CTS of RS232"}, {6, "Write protection of the clock"}, \
    {7, "Joined with GPIO 15 by jumper W4"}, {15, "Joined with GPIO 7 by jumper W4"}, {21, "SD card detect"}, \
    {41, "Interrupt of the outside IO module"}

#define BOARD_HAS_PSRAM 1
#define BOARD_MEMORY_RESERVE (32 * 1024)     // internal memory that a large block must leave free
#define FILE_BUFFER_SIZE (8 * 1024)
#define DEVICES_MAX 32        // connected devices, TODO: CONFIRM these limits
#define DEVICE_POINTS_MAX 512 // values of all devices together
#define TEMPLATES_MAX 64      // own templates, in the partition "templates"
#define LOGIC_PROGRAMS_MAX 4  // logic programs that run at the same time
#define PID_PROFILES_MAX 8    // ramps and holds for PID controllers
#define BATCHES_MAX 16        // batches in the list, also the finished ones. TODO: CONFIRM
#define MAX_WSS_CLIENTS 4
#define MAX_HTTPS_OPEN_SOCKETS 6
#define MAX_HTTP_OPEN_SOCKETS 10
#define HTTP_STACK_SIZE 15
#define HTTPS_STACK_SIZE 15

#elif CONFIG_IDF_TARGET_ESP32
/* ==================== ESP32, 4 MB flash, no PSRAM ==================== */
#define BOARD_NAME "ESP32 4 MB"

#define RS485_TXD_PIN GPIO_NUM_17
#define RS485_RXD_PIN GPIO_NUM_16
#define RS485_DE_PIN GPIO_NUM_4
#define RS485_RE_PIN GPIO_NUM_5
#define RS485_BOOT_TXD_PIN GPIO_NUM_1

/* TODO: CONFIRM. Not decided for this board. */
#define RS485_SELECT_A_PIN GPIO_NUM_NC
#define RS485_SELECT_B_PIN GPIO_NUM_NC
#define RS485_SELECT_ENABLE_PIN GPIO_NUM_NC
#define RS485_PORT_COUNT 1 // 4 only with the three pins above

#define RS232_TXD_PIN GPIO_NUM_32
#define RS232_RXD_PIN GPIO_NUM_33
#define RS232_DTR_PIN GPIO_NUM_26       // TODO: CONFIRM. Also the CS pin of the SD card, so RS232 does not start
#define RS232_RTS_PIN GPIO_NUM_NC
#define RS232_CTS_PIN GPIO_NUM_NC

/* TODO: CONFIRM. Not decided for this board. */
#define GSM_TXD_PIN GPIO_NUM_NC
#define GSM_RXD_PIN GPIO_NUM_NC
#define GSM_POWER_KEY_PIN GPIO_NUM_NC
#define GSM_RESET_N_PIN GPIO_NUM_NC
#define LORA_CS_PIN GPIO_NUM_NC
#define LORA_BUSY_PIN GPIO_NUM_NC
#define LORA_DIO1_PIN GPIO_NUM_NC
#define LORA_RESET_PIN GPIO_NUM_NC
#define ETH_CS_PIN GPIO_NUM_NC
#define ETH_INT_PIN GPIO_NUM_NC
#define ETH_RESET_PIN GPIO_NUM_NC

#define I2C_PORT I2C_NUM_0
#define I2C_MASTER_SDA GPIO_NUM_21
#define I2C_MASTER_SCL GPIO_NUM_22

#define PIN_NUM_MISO GPIO_NUM_27
#define PIN_NUM_MOSI GPIO_NUM_13
#define PIN_NUM_CLK GPIO_NUM_14
#define PIN_NUM_CS GPIO_NUM_26

#define IN_PIN_1 GPIO_NUM_34            // input only, needs a resistor to 3.3 V
#define TCA9555_FEEDBACK_GPIO GPIO_NUM_23
#define LED_OUTPUT_BOOT GPIO_NUM_25

/* 0, 2, 5, 12, 15 decide how the chip starts, 1, 3 start-up text and flashing, 6 to 11 flash, 20, 24, 28 to 31 and
 * 37, 38 do not exist on the module. */
#define BOARD_PIN_COUNT 40
#define BOARD_PINS_RESERVED \
    (0xFULL << 0 | 1ULL << 5 | 0x3FULL << 6 | 1ULL << 12 | 1ULL << 15 | \
     1ULL << 20 | 1ULL << 24 | 0xFULL << 28 | 0x3ULL << 37)
#define BOARD_PINS_INPUT_ONLY (0x3FULL << 34)
#define BOARD_PIN_NOTES {-1, ""}

/* TODO: CONFIRM after the first build for this board. No PSRAM, so fewer connections and smaller buffers. */
#define BOARD_HAS_PSRAM 0
#define BOARD_MEMORY_RESERVE (24 * 1024)
#define FILE_BUFFER_SIZE (4 * 1024)
#define DEVICES_MAX 8
#define DEVICE_POINTS_MAX 64
#define TEMPLATES_MAX 8
#define LOGIC_PROGRAMS_MAX 1
#define PID_PROFILES_MAX 2
#define BATCHES_MAX 4
#define MAX_WSS_CLIENTS 2
#define MAX_HTTPS_OPEN_SOCKETS 3
#define MAX_HTTP_OPEN_SOCKETS 4
#define HTTP_STACK_SIZE 12
#define HTTPS_STACK_SIZE 12

#else
#error "BOARD_CONFIG.h has only esp32s3 and esp32"
#endif

#define READY_TEMPLATES_MAX 64 // templates inside the program

#endif /* MAIN_BOARD_CONFIG_H_ */
