# Boards and wiring

All pins are in `main/BOARD_CONFIG.h`. The build target chooses the board. "-" means not connected or not decided.
Nothing here was measured on a real board. **TODO: CONFIRM** marks values that are only proposed.

| Part | Signal | ESP32-S3 N16R8 | ESP32 4 MB |
|---|---|---|---|
| RS485 (UART0) | TXD, RXD | 17, 18 | 17, 16 |
| | DE, RE | 9, 8 | 4, 5 |
| RS485 port select, TODO: CONFIRM | A, B, enable (on at level 0) | 4, 5, 6 | - |
| RS232 (UART1) | TXD, RXD | 1, 2 | 32, 33 |
| | DTR | 16 | 26, TODO: CONFIRM, also SD card CS |
| | RTS, CTS | - | - |
| GSM (UART2), TODO: CONFIRM | TXD, RXD | 47, 48 | - |
| | Power key, reset | - (proposed 7, 15) | - |
| LoRa on SPI, TODO: CONFIRM | CS, BUSY, DIO1, RESET | 47, 48, 7, 15 | - |
| Ethernet W5500 on SPI, TODO: CONFIRM | CS, INT, RESET | 14, 21, 41 | - |
| SPI bus, SD card | MISO, MOSI, CLK, CS | 13, 11, 12, 10 | 27, 13, 14, 26 |
| I2C | SDA, SCL | 38, 39 | 21, 22 |
| Button | input | 0 (BOOT button) | 34, needs a resistor to 3.3 V |
| TCA9555 interrupt | input | 42 | 23 |
| Status LED | output | 40 | 25 |

- The pins of GSM and LoRa are in the code. At the start the device checks that no pin is used twice, and a part with a conflict does not start.
- RS485 DE needs a resistor to ground on the board. The program can hold it only after the start.
- UART0 sends the start-up text of the chip on GPIO 43 (ESP32-S3) or GPIO 1 (ESP32).
- ESP32-S3: the log is on USB. ESP32: the log is only on the web debug page, so the setup code cannot be read there. TODO: CONFIRM another way.
- Partition `report_logo` (128 KB at 0xcf0000) holds the logo of the reports. After this change a board must be flashed completely once.
- Partition `certs` (128 KB at 0xd10000) holds the uploaded certificates. An update of the web pages does not touch it. After this change a board must be flashed completely once.
- Partition `templates` (1 MB at 0xd30000) holds templates, own slave types and the kept values of logic programs. All other parts keep their place, and old templates are moved at the first start. The new partition table must be flashed over USB once.
- The ESP32 has no partition table for 4 MB yet. The program is built for it, but was never started. TODO: CONFIRM.

## Compared with the drawing of DCN_ESP32 V1.0

The drawing "DataBridge IoT_CD100_V1.0" (2026-12-14) and BOARD_CONFIG.h agree for RS485, RS232, I2C, SD card, the TCA9555 interrupt, USB, the log and GPIO 0.
GPIO 40 is named ESP32_BOOT there and is the status LED here. The board has one RS485 and one RS232 port, no Ethernet chip and no pins for GSM or LoRa.
Pins of the drawing that the proposals above would use too:

| GPIO | On the drawing | Proposal here |
|---|---|---|
| 4, 5 | RTS and CTS of RS232 | RS485 port select A, B |
| 6 | Write protection of the clock and EEPROM | RS485 port select, enable |
| 7, 15 | Joined with jumper W4 | GSM power key and reset, LoRa DIO1 and RESET |
| 21 | SD card detect | Ethernet INT |
| 41 | Interrupt of the outside IO module | Ethernet RESET |

So 4 RS485 ports, GSM, LoRa or Ethernet need another board or other pins. They are all off at first, so nothing drives these pins on this board.
Without a connection on the drawing: 3, 14, 47, 48 (and 45, 46, which the chip reads at the start). GPIO 35 to 37 are used by the PSRAM.
The TCA9555 on the board has 4 keys (P00 to P03) and lamps (P10 to P14) at address 0x20. The water controller needs a second module at another address, see WATER.md.
The program does not use RTS, CTS, card detect and write protection of this board yet. TODO: CONFIRM if they are needed.

## RS485 port multiplexer

Only with `RS485_PORT_COUNT` 4 in `main/BOARD_CONFIG.h`. One port works at a time.

| Port | A | B |
|---|---|---|
| 1 | 0 | 0 |
| 2 | 1 | 0 |
| 3 | 0 | 1 |
| 4 | 1 | 1 |

Before a change the sender is switched off and the last byte is out. Then the port is selected, and the device waits 20 ms.

## I2C addresses

| Chip | Address |
|---|---|
| TCA9555, 16 inputs and outputs | 0x20, water controller 0x20 to 0x27 |
| LCD 20x4 | 0x21 to 0x27 or 0x38 to 0x3F |
| OLED | 0x3C or 0x3D |
| ADS1115, 4 analog inputs (chosen 2026-12-30, not on the drawing) | 0x48 |
| MCP4728, 4 analog outputs (chosen 2026-12-30, not on the drawing) | 0x60 |
| MCP79410 clock | 0x6F, its EEPROM 0x57 |

## Flash, ESP32-S3 16 MB

| Part | Size | Use |
|---|---|---|
| nvs | 64 KB | Settings, users, keys |
| ota_0, ota_1 | 4 MB each | Two program versions |
| storage | 4 MB | Web pages |
| coredump | 64 KB | Data after a crash |
| logos | 256 KB | Two logos of 100 KB, an update of the pages does not delete them |
| devices | 512 KB | Devices and log groups |
| templates | 1 MB at 0xd30000 | Own templates, logic programs, own slave types, values with KEEP |
