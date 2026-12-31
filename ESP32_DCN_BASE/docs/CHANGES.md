# Changes

The files were copied from ESP32_WATER_SENSOR_2 (old project) and ESP32_CZAR_AUTOMATION_V16. Both are unchanged.
In the code each change has a comment `CHANGE 2026-12-28 ... REASON ...`.

## Step 1, 2026-12-28

| File | What | Why |
|---|---|---|
| CMakeLists.txt, main/CMakeLists.txt | Project name DCN_BASE. Fuel files and linked certificates removed from the list. MODBUS_CONFIGURATION.c, CUSTUM_EVENT.c and DEVICE_IDENTITY.c added | The update page only accepts a program with the same project name. No fuel parts, no keys in the program |
| DEVICE_IDENTITY.c, .h | New. Makes the setup code, hotspot password, login key and web certificate at the first start and keeps them in NVS | They must be different for each device. No file had this job |
| JWT_AUTH.c | Login key from NVS instead of a fixed text. JWT_ROTATE_SECRET makes a new key | The same key was in every device |
| HTTP_SERVER.c, .h, MQTT.c | Own certificate from NVS. The local MQTT server is checked with the stored MQTT_CA | One private key was linked into every program |
| GLOBAL_VARIABLE.h, USERS_CONFIGURATION.c | No default password. Without a saved admin, ADMIN logs in with the setup code of the device | No password in the code. Step 4 makes the first setup page |
| WIFI_CONFIGURATION.c | No network name, no passwords | The hotspot password is different for each device |
| MODBUS_CONFIGURATION.c, .h | One lock for the RS485 port, counters per slave address, limits of 125 and 123 registers. Four errors fixed, see below | It used the slave table of the water sensor project and its own lock |
| UART_CONFIGURATION.c, .h | Second copy of the Modbus code and the second RS485 lock removed. The port starts with 9600 8N1. Receive buffer 256 instead of 250 bytes | Each Modbus part existed twice. An answer with 125 registers has 255 bytes |
| CUSTUM_EVENT.c, .h, main.c, GPIO_CONFIGURATION.h | The event loop and its handler moved from main.c into CUSTUM_EVENT.c | CUSTUM_EVENT.c was a fragment and was not built |
| CLOUD_ROUTER.c, .h, CLOUD_HTTP.c, .h | Only live data, get-info, command and ack | Prices, probes and dispensers are gone. The commands come with the devices in step 10 |
| COMM_LORA.c, LORA_PAYLOAD.h | Records DEVICE, COMMAND and ANSWER | Pump, nozzle, tank and price records are gone |
| UPDATE_QUEUE.c, .h | Each change runs once and is tried again for 10 minutes when the device is busy | It waited for pumps |
| FCC_SYSTEM.c, .h, FCC_API.c, .h, FCC_DISPLAY.c, FCC_NETWORK.c, FCC_OTA.c, SD_CARD.c, .h, SD_CARD_HTTP.c, REMOTE_DEBUG.c, .h, JSON_HELPER.h | Dispenser, tank and payment parts removed. RS485 starts in FCC_SYSTEM_START | No fuel parts |
| FCC_NETWORK.c | End date of certificates counted in UTC. Client name DCN_. Standard topic dcn/ and the MAC address | 19800 seconds for India were added in the code |
| CUSTUM_NVS_CONFIGURATION.c | READ_BLOB_TO_NVS refuses a stored block that is larger than the buffer | The length was ignored, an older block was written past its buffer |
| Changed files | strcpy, strcat and sprintf replaced by strlcpy and snprintf with the size | Rule of the project |

### Errors fixed in MODBUS_CONFIGURATION.c

1. The buffer was cleared before the error code of the slave was read, so the text was always "UNKNOWN COMMUNICATION ERROR".
2. The write of several registers compared the answer with a value that nobody set, so it always failed.
3. After such a write, the next read sent bytes behind its own request.
4. The number of registers was not checked, so a large number was written past the frame or the buffer.

### Known, not changed in step 1

- /LIVE_DATA answers without a login. The check was commented out in the old code. Step 4.
- The lock after wrong passwords is in USERS_AUTH_API.c, but nothing calls it. Step 4.
- The standard serial number is the same in every device. Step 3.
- The clock is fixed to India. Step 5.
- A board that ran an older program needs its NVS erased once before this program.

### Commented-out code that was removed

Checked by script: without comments, each file was the same before and after the removal.

| File | Places |
|---|---|
| CUSTUM_EVENT.c | 20 |
| CUSTUM_NVS_CONFIGURATION.c | 18 |
| GLOBAL_VARIABLE.h | 1 |
| GPIO_CONFIGURATION.h | 57 |
| HTTP_SERVER.c | 122 |
| HTTP_SERVER.h | 7 |
| JWT_AUTH.c | 6 |
| MODBUS_CONFIGURATION.c | 4 |
| SD_CARD.c | 309 |
| SD_CARD.h | 10 |
| UART_CONFIGURATION.c | 102 |
| USERS_CONFIGURATION.c | 37 |
| WIFI_CONFIGURATION.c | 37 |
| main.c | 46 |

## Step 2, 2026-12-28

| File | What | Why |
|---|---|---|
| BOARD_CONFIG.h | New. All pins, port numbers and limits of both boards, chosen by the build target | One file has all pins. No file had this job |
| UART_CONFIGURATION.c, .h | RS485 on UART0, same pins as before. The chip's start-up pin is released when RS485 starts | UART2 is for GSM or LoRa. RS485 data must not repeat on that pin |
| sdkconfig.defaults, .esp32s3, .esp32 | Split in common values and values of one board. Log on USB (ESP32-S3), no serial log (ESP32) | Log text must not go to the slaves |
| COMM_GSM.c, COMM_MANAGER.h | GSM on UART2 | RS232 works at the same time as GSM |
| FCC_NETWORK.c, .h | New settings UART2_USE and LORA_CONNECTION. GSM and LoRa together are refused with a reason. RS232 is no longer blocked by GSM or LoRa | Only one module can use UART2 |
| GPIO_CONFIGURATION.c, .h | Pin check. RS485 sending is switched off in the first line of the program. Pin list of an older board removed | Two parts on one pin must not both start. Nothing may reach the slaves at the start |
| main.c, SD_CARD.c, TCA9555_GPIO_EXT.c | A part that failed the pin check does not start | Same |
| I2C_CONFIGURATION.h, SD_CARD.h, TCA9555_GPIO_EXT.h, HTTP_SERVER.h, LCD_DISPLAY.h, GLOBAL_VARIABLE.h | Pins and limits moved to BOARD_CONFIG.h. ESP32_S3_PINOUT_ENABLE is gone | Same |

An older sdkconfig file must be deleted before the build, or the log stays on UART0.

### Known, not changed in step 2

- ESP32 board: GPIO 26 is the CS pin of the SD card and the DTR pin of RS232. RS232 does not start there. TODO: CONFIRM.
- ESP32 board: there is no serial log, so the setup code of the first start cannot be seen yet. TODO: CONFIRM.
- ESP32 board: no partition table yet. The program has 1.46 MB.
- The setting LORA_CONNECTION is stored, but there is no LoRa driver before step 7.
- The four RS485 ports come in step 6.

### Commented-out code that was removed

GPIO_CONFIGURATION.c: 9 places. I2C_CONFIGURATION.h: 3 places.

## Step 3, 2026-12-28

| File | What | Why |
|---|---|---|
| SETTINGS_TABLE.c, .h | New. The engine for all settings: load, save, check, defaults, JSON, schema, event after a change | One line describes one setting. No file had this job |
| SETTINGS_TOPICS.c, .h | New. The struct and the table of 22 topics, made from docs/SETTINGS.md | Same |
| HEAP_DEBUG.c, .h, BOARD_CONFIG.h | MEMORY_GET and MEMORY_OK. A block above 1 KB comes from PSRAM, or only when 32 KB (ESP32: 24 KB) stay free. Second copy of the memory report removed | Large blocks must not take the memory that WiFi and TLS need |
| 20 files with malloc or calloc | They use MEMORY_GET | Same |
| CUSTUM_NVS_CONFIGURATION.c, .h | NVS_BLOB_SIZE. The result of the commit is checked when a key is deleted | A stored block of an older version has another size. "Deleted" was logged before it was true |
| CUSTUM_EVENT.h | Event SETTINGS_CHANGED | Only the changed module restarts |
| JSON_HELPER.c, .h | Rules RULE_HEX and RULE_COLOUR, names of the rules for the schema | New settings need them |
| DCN_CONFIGURATION.c | Without a serial number the MAC address is used | Every device had the number 261224-21000000 |

### How settings are saved

Each value is saved with its name, and the whole block has a checksum and a version.
- A new version adds a setting: saved values stay, the new one gets its default.
- A setting has a larger number type now: the saved value is taken over.
- The block is damaged: all settings of this topic get their defaults, with a warning in the log.
- Saving fails: the old values stay in use.

### Known, not changed in step 3

- The old settings pages still read and save their own blocks. Step 4 replaces them with /api/v1 and these tables. Until then a value saved on an old page is not in the new tables.
- TODO: CONFIRM the units of DEVICE_DATA_SCAN_RATE and SERVER_SYNC_TIME, and the smallest DEVICE_STORAGE_COUNT (now 1).
- TODO: CONFIRM the default device name. The list says "DCN- and the serial number". The serial number is empty at first, so it is DCN- and the MAC address.

Commented-out code was removed from HEAP_DEBUG.c, DCN_CONFIGURATION.c, I2C_CONFIGURATION.c, TCA9555_GPIO_EXT.c, .h and USERS_AUTH_API.c. Checked by script: the code itself is the same.

## Step 4, 2026-12-28

| File | What | Why |
|---|---|---|
| DCN_API.c, .h (was FCC_API) | One handler for /api/v1/*. A table line gives address, methods, right and functions | Same checks and same answers everywhere |
| SETTINGS_API.c, .h | New. The settings pages, and what restarts after a change | No file had this job |
| USERS_CONFIGURATION, USERS_AUTH_API, JWT_AUTH | Passwords as PBKDF2 hash, roles as data, setup code, lock after wrong logins, logout and refresh | Passwords were plain text. The refresh token worked as access token. Logout had no effect |
| HTTP_SERVER.c, .h | Live data needs a one-time ticket | The WebSocket was open |
| FCC_NETWORK, FCC_SYSTEM, DCN_CONFIGURATION, WIFI_CONFIGURATION | Values come from the settings table. Old pages and own NVS blocks removed | One place for settings |
| FCC_OTA, REMOTE_DEBUG, RTC_CONFIGURATION, SD_CARD_HTTP, ACTIVITY_LOG | New addresses, rights and answers | Same |
| UPDATE_QUEUE.c, .h | Now 8 jobs in memory with result, state and cancel | A web request must not wait |
| SETTINGS_TABLE.c, UART_CONFIGURATION.c | Shorter waits for locks | A change could block the web server for 30 s |
| .clang-format | 120 characters a line | Rule of the prompt |

### Removed code

- Old web pages in C and their JSON (FCC_* addresses, support contact, system configuration page, debug page, basic login, old live handler).
- Old NVS blocks for WiFi, UART, network, system, and FCC_NETWORK_LOAD, FCC_SYSTEM_LOAD.
- Bluetooth fields and unused fields of the device structure, hotspot and WiFi names in the code.
- time_update_task (commented), get_time_via_http, TIME_INFO_json_response, REPORT_FOLDER_DATA_CONTENT.
- The change list on the SD card (UPDATE_QUEUE).
- Unused variables: TEMP_RESULT_FLAG, TEMP_FLOAT, TEMP_CHAR_STR, TEMP_CHAR_50_STR, TEMP_UINT8, TEMP_UINT16, TEMP_UINT32, display_time, duration_time_hms, RESPOND_STATUS_STATUS_CONTENT, LORA_STANDARD.

### Known, not changed in step 4

- The old web pages in the image use the old addresses, so they do not work until step 9.
- WIFI_MODE, subnet mask, DNS and open networks are saved but not used until step 5.
- After a restart a logged-out token is valid again until it ends.
- An open live connection stays open after a logout in another window, until the user is disabled or the password is changed.
- JWT_VERIFY has 102 lines, the rule says about 80.
- TODO: CONFIRM the standard rights of the roles, and if normal users may change the network. Now they can only view it.
- TODO: CONFIRM "sensewell.local", the server name in MQTT.c.

### Checks

Emulator (ESP32-S3): 912 checks, 0 bad. Script t4.py. Not tested: real board, WiFi, SD card, clock chip, display, MQTT server.

## Step 5, 2026-12-28

| File | What | Why |
|---|---|---|
| ETHERNET_CONFIGURATION.c, .h | New. W5500 on the SPI bus of the SD card, automatic or fixed address | No file had this job |
| WIFI_CONFIGURATION.c, .h | WiFi mode, subnet mask, DNS, open networks, growing wait between tries (5 to 60 s), change to a stronger network | These settings were saved but not used |
| WIFI_CONFIGURATION.c | A condition that was always true, tries that stopped in dual mode, a wrong "connected" flag, web server stopped at each loss of the station | Errors |
| RTC_CONFIGURATION.c, .h | Internet time, time zone, source of the time, "TIME NOT SET" | A device without time wrote a false date |
| RTC_CONFIGURATION.c | Summer time is found from the date. A refused time is reported | One hour wrong in summer. The answer was "set" although it was not |
| JWT_AUTH.c | The length of a login counts from the start of the device | A login ended when the clock was corrected |
| DEVICE_IDENTITY, FCC_NETWORK | Own web certificate: upload or make a new one. Certificate and key must fit | A wrong pair would lock out the web page |
| MQTT.c, .h | Test job, growing wait (5 to 300 s), clear reasons | Many devices would load a broker that starts again |
| CLOUD_HTTP.c, .h | Test job, growing wait (2 to 60 s), certificate errors are named | Same |
| CUSTUM_EVENT.c, .h | Events for WiFi, Ethernet, clock and web certificate | The modules start again only when needed |
| COMM_MANAGER, DCN_CONFIGURATION, FCC_DISPLAY | They ask NETWORK_UP and NETWORK_IP | They knew only WiFi |
| SD_CARD.c | Accepts an SPI bus that already runs | Ethernet uses the same bus |
| main.c | The signal is read about every 8 seconds | It was read too often |
| JSON_HELPER.c | strlcpy in place of strcpy | Rule of the prompt |
| sdkconfig.defaults.esp32s3 | W5500 driver on | Needed for Ethernet |

### Removed code

STA_SSID_SCAN_TASK, INIT_WIFI_MODE_STR and JWT_CLOCK_KEEP. Their work is done by other functions now.

### Known, not changed in step 5

- After a fallback to the hotspot, the hotspot stays on until a restart or a change of the WiFi settings.
- Ethernet is a network like WiFi here. It becomes its own way in the automatic choice in step 7.
- TODO: CONFIRM Ethernet chip W5500 and its pins, NTP server pool.ntp.org, topic dcn/<MAC>.

### Checks

Emulator (ESP32-S3) with real test servers for MQTT, HTTP and NTP: t5.py, and t4.py again. 0 bad.
Not tested: real board, WiFi, hotspot, change of network, W5500 chip, clock chip. The emulator has another network card.

## Step 6, 2026-12-28

| File | What | Why |
|---|---|---|
| UART_CONFIGURATION.c, .h | Ports have numbers: RS232, RS485_1 to RS485_4. One lock for each line. One function selects the port, its baud rate, parity and stop bits | Only one RS485 port was there, and RS232 always had 9600 8N1 |
| UART_CONFIGURATION.c | An answer is complete after 60 ms of silence | The program waited the whole time after a short answer |
| UART_CONFIGURATION.c | Data that comes on RS232 without a request goes to the function set by UART_RS232_LISTEN | Before, it went to a fixed 16-byte frame of one other device |
| MODBUS_CONFIGURATION.c, .h | One function does the exchange for reading and writing. The values go to the caller | The same exchange was there several times, with shared buffers |
| MODBUS_CONFIGURATION.c | Functions 1, 2, 5 and 15 (coils and inputs) work | 8 coils come in one byte, but 2 bytes for each were expected |
| MODBUS_CONFIGURATION.c | The line is free between two tries. An error answer is tried again only when the slave is busy | One dead slave must not stop the others |
| MODBUS_CONFIGURATION.c | The fixed wait of 0.4 to 0.8 s before each request is now 4 characters of silence | Many slaves on one line were very slow |
| SETTINGS_API.c, FCC_SYSTEM.c, FCC_NETWORK, main.c | The five ports use the settings pages | Same |
| BOARD_CONFIG.h | RS485_SELECT_ON_LEVEL, RS232_RTS_PIN, RS232_CTS_PIN | Pins only in this file |
| DCN_CONFIGURATION | AUTOMATION_BAUD_RATE, PARITY, STOP_BITS, DATA_BITS, PROTOCOL and SCAN_RATE removed | Nobody reads them now |

### Removed code

BAUD_RATE_CONFIG, PARITY_BIT_CONFIG, STOP_BIT_CONFIG, DATA_BIT_CONFIG, DATA_FORMAT_CONFIG, UART_CONFIGURATION, UART_PROCESS_BYTE, UART_RECIEVE_RS232_DATA, UART_DTR_ENABLE, RS232_DATA_VALIDATE, RS232_PIN_TEST, RS485_PIN_TEST (now /serial/send), MODBUS_FUNCTION_CODE, MODBUS_ERROR_CHECK with the PID texts, modbus_init, FUNCT_CALL_DELAY and the shared Modbus variables, MODBUS_TASK_HANDLE.

### Known, not changed in step 6

- All ports are off at first, as the settings list says.
- DEVICE_DATA_SCAN_RATE and POLLING_INTERVAL_MS are saved. The devices of step 10 use them.
- Flow control is refused, no RTS and CTS pins are on the board. RS232 is refused on the ESP32 board, GPIO 26 is also the SD card.
- TODO: CONFIRM the RS485 multiplexer: pins A 4, B 5, enable 6, enable active at 0, port 1 is A=0 B=0.

### Checks

Emulator (ESP32-S3): t6.py with the test devices of slave.py, and t4.py again. 0 bad.
Not tested: real board, real RS485 and RS232 chips, the multiplexer, baud rates on a real line.

## Step 7, 2026-12-28

| File | What | Why |
|---|---|---|
| COMM_MANAGER.c, .h | One rule for Ethernet, WiFi, GSM and LoRa, in this order. The next way starts after FALLBACK_AFTER_S. 15 s after a better way works again, the other one stops | Ethernet was not a way of its own, and only WiFi had a way back |
| MQTT.c, .h | One connection for Ethernet and one for WiFi, each bound to its network. A message can be sent with a confirmation of the broker | The better way is tried while the other one works |
| COMM_GSM.c, .h | The module works all the time, not only for MQTT: SIM card, network, operator, signal, SMS. New addresses /gsm/state and /gsm/sms | Signal and SMS are needed also when the messages go over Ethernet |
| COMM_GSM.c | An SMS error ends the wait at once. The input is emptied before the module is searched | The start text of the module was read as an answer |
| LORA_SX1262.c | New driver for an SX1262 on SPI | Part 4 of the prompt |
| LORA_UART.c | New driver for a RAK3172 on UART2 | Part 4 of the prompt |
| COMM_LORA.c, .h | LORA_CONNECTION chooses the driver. The reason of a failed start is shown | Same |
| STORE_DATA.c, .h | New: messages wait on the SD card, a list for MQTT and one for HTTP, 50 MB each | Setting STORE_AND_SEND |
| CLOUD_ROUTER.c, .h | Live data have a task of their own and use QOS. With STORE_AND_SEND a message counts as sent when the broker has confirmed it | Nothing may get lost before a broken network is noticed |
| CLOUD_HTTP.c | Data that the server did not take are stored and sent later | Same |
| SETTINGS_TOPICS.c | TYPE has ETHERNET. LORA_POWER_DBM ends at 22 | Both LoRa modules can do 22 dBm at most |
| COMM_MANAGER, MQTT, CLOUD_HTTP | Every lock has a time limit | Rule of the prompt |

### Removed code

The empty LORA_RADIO and the old choice of COMM_MANAGER (only WiFi against GSM and LoRa).

### Known, not changed in step 7

- With STORE_AND_SEND and a short power cut, up to 20 messages may be sent twice. None is missing.
- A message larger than 1500 bytes waits for Ethernet or WiFi, the GSM module cannot send it. HTTP goes over Ethernet and WiFi only.
- The next try of MQTT comes after 5, 10, 20 up to 300 s, so the way back to Ethernet or WiFi can take that long.
- The LoRa radio on SPI and the GSM module have the same standard pins. Choose other GSM pins to use both.
- HTTP_SERVER.c formats the web pages partition when it cannot be read and HTTP_SERVER_DEBUG is on. To be changed in step 9.
- TODO: CONFIRM the LoRa modules SX1262 and RAK3172, the limit of 50 MB for each list.
- TODO: CONFIRM the command AT+SYNCWORD of the RAK3172. When the module refuses it, it keeps its own sync word and does not hear an SX1262.

### Checks

Emulator (ESP32-S3) with a simulated EC200U and a simulated RAK3172: t7.py. t4.py and t5.py again. 0 bad.
Test program on a computer: STORE_DATA.c (power cut, damaged files, full list) and LORA_SX1262.c with a simulated chip. 0 bad.
Not tested: real board, real GSM module, SIM card, SMS, LoRa radio, SD card, change to and from WiFi (the emulator has no WiFi).

## Step 8, 2026-12-28

| File | What | Why |
|---|---|---|
| SD_CARD.c, .h | Written new: a task looks at the card every 5 s, takes a new card into use and tells when it is missing, not readable or full. OVERWRITE_OLDEST deletes the oldest log file, STOP_AND_WARN stops | A card put in later was not found, and a read error stopped the card for good |
| SD_CARD_HTTP.c | The whole card with long names, pages of 50. Rows of any CSV file. Log and stored messages are protected | Names were cut at 24 characters |
| ACTIVITY_LOG.c | A page looks only at the newest 2 MB of the files. The whole files by download | A large file held the web server |
| REMOTE_DEBUG.c, .h | Filters for port, level and text, download as a text file | Part 5 of the prompt |
| FCC_DISPLAY.c, OLED_DISPLAY_SD1306.c, .h | Pages, time of a page and brightness from the settings. The OLED starts again after it was unplugged | Same |
| ALARMS.c, .h | New: no connection, SD card, low memory. An alarm must last 60 s, one message for each alarm in 10 min | Same |
| SMTP_CLIENT.c, .h | New: sends email, always encrypted, the certificate of the server is always checked | Same |
| SETTINGS_BACKUP.c, .h | New: backup, restore, factory reset | Same |
| SETTINGS_TABLE.c, .h, USERS_CONFIGURATION.c, .h | Functions for the backup. A reset of the page Device keeps the serial number | The reset deleted the serial number |
| DEVICE_IDENTITY.c, .h, main.c | The factory reset is done at the next start. It makes a new login key and web certificate. Setup code, hotspot password, serial number and SD card files stay | A power cut during the reset does no harm |
| FCC_OTA.c | A new firmware is confirmed only when the web server runs. Way back only to a complete firmware. A refused file is read to its end | The browser lost the connection and did not show the reason |
| FCC_SYSTEM.c, .h, SETTINGS_API.c | State of card, display and alarms | Same |

### Removed code

SD_CARD_INTERNAL.h. From SD_CARD.c: HANDLE_SD_CARD_ERROR, LOG__FILE_FOLDER_SDCARD, WRITE_DATA_IN_FILE, OPEN_FILE_WRITE_DATA, WRITE_DATA_TO_SBC_MQTT, REPORT_DATA_SYNC_TASK, MQTT_REPORT_SYNC_REQUEST_HANDLER, READ_META_DATA, READ_DATA_FROM_FILE, READ_DATA_convert_to_json, SD_CARD_FOLDER_FILE_READ, SD_CARD_FOLDER_FILE_READ_GENERATE_JSON, SD_FILE_DATA_SIZE, SD_CARD_GET_MEMORY_INFO, delete_directory, file_exists, get_file_extension, trim_spaces, sanitize_filename, SANITIZE_COMMA, hex_to_dec, url_decode and their shared buffers. They were only for the files of three laboratory instruments, and nobody called them.

### Known, not changed in step 8

- The alarm for a lost device comes with the devices in step 10.
- Users are not in the backup.
- A waiting alarm message is in RAM and is lost at a restart.
- TODO: CONFIRM the alarm limits (60 s, 10 min, 20 KB free memory), the free space kept on the card (16 MB or 5 %, the smaller one), what a factory reset keeps.

### Checks

Emulator (ESP32-S3) with a part of the flash as SD card, a simulated EC200U and a test mail server: t8.py. t4.py, t5.py (MQTT) and t7.py (GSM, stored data) again. 0 bad.
The emulator program itself crashes sometimes while a firmware file is checked. These checks were run with one thread (ST=single for emu.sh), then without a crash.
Not tested: real board, real SD card, screen, SMS, a real mail server, update of a real board.

## Step 9, first part: the device side, 2026-12-28

| File | What | Why |
|---|---|---|
| LOGO.c, .h, partitions_16MB.csv | New: two logos in their own part of the flash | An update of the web pages would delete them |
| HTTP_SERVER.c | A web partition with an error is checked, never formatted | One read error deleted all web pages |
| HTTP_SERVER.c, RESCUE.html | /rescue installs missing web pages. It also comes at / when index.html is missing | After an interrupted update there was no page to repair it |
| HTTP_SERVER.c | The fixed logo files LOGO.jpg, LOGO.svg and LOGO.png of other companies are gone | Branding settings |
| DCN_API.c, .h, FCC_OTA.c | DCN_API_REFUSE_FILE for all files | Used by update and logos |
| docs/BOARD.md, docs/MQTT_TOPICS.md, README.md | New | Part 10 of the prompt |

The logos are not in the backup. A factory reset deletes them.
The flash layout has a new part, so a board with an older version of this project must be flashed completely once.

Checks: emulator, t9.py: logos, restart, and a browser that installed erased web pages again over /rescue. 0 bad. Not tested: real board.

## Step 10, device side: templates, devices, measured values, 2026-12-28

| File | What | Why |
|---|---|---|
| DEVICE_TEMPLATE.c, .h | New: templates with registers, number types, scale, unit and commands | A new Modbus device needs no new firmware |
| APP_DEVICE.c, .h | New: devices, present values, limits | Many slaves on one line, up to 32 |
| DEVICE_SCAN.c | New: one task reads all devices, neighbouring registers together | |
| DEVICE_STORE.c, partitions_16MB.csv | New: templates, devices and log groups in their own part of the flash | |
| DATA_LOG.c, .h | New: log groups for SD card, MQTT and HTTP | |
| CLOUD_ROUTER.c, CLOUD_HTTP.c | Send the measured values, or keep them on the SD card | |
| ALARMS.c, .h | Alarms DEVICE and LIMIT | |
| USERS_CONFIGURATION.c, .h | Rights for devices and templates | Only the master admin configures, admins and operators may write values |
| DEVICE_IDENTITY.c | The factory reset deletes the devices part | |
| MODBUS_CONFIGURATION.c, .h | MODBUS_REFUSED: the slave answered with an error | It is not lost |
| main.c, BOARD_CONFIG.h, FCC_SYSTEM.c | Start, limits, JSON texts in PSRAM | |

### Known, not changed in step 10

- Inputs and outputs of the board are not measured values: not in this version (PROMPT.md).
- Templates, devices and log groups are not in the backup.
- An active alarm DEVICE or LIMIT gives no new message when another device joins.
- One MQTT message has the values of one device. Over GSM more than 1500 bytes wait for Ethernet or WiFi.
- The flash layout has a new part, so a board with an older version must be flashed completely once.
- TODO: CONFIRM the limits: 32 devices, 512 values, 32 templates, 8 log groups.

### Checks

Emulator (ESP32-S3) with simulated Modbus slaves: t10.py parts t, d, R, m, r, X, and L, K with a part of the flash as SD card. t4.py and t6.py again.
0 bad at the end. The built ESP32 version was not run. Not tested: real board, real devices, real SD card.

## Step 10, second part: Modbus TCP and calculated values, 2026-12-28

| File | What | Why |
|---|---|---|
| MODBUS_TCP.c, .h | New: 4 connections that stay open, only IP addresses | Meters and modules with Ethernet or WiFi |
| MODBUS_CONFIGURATION.c, .h | PORT "TCP", HOST, TCP_PORT | One read and one write function for all ports |
| CALCULATION.c, .h | New: point field FORMULA | Values that the slave does not have |
| APP_DEVICE.c, DEVICE_TEMPLATE.c, DEVICE_SCAN.c | HOST, TCP_PORT, TIMEOUT_MS, FORMULA | |

## Steps 12 and 13: energy meters, sensors, PID controllers and profiles, 2026-12-28

| File | What | Why |
|---|---|---|
| ENERGY_METER.c, SENSOR.c, PID_CONTROLLER.c | New: 12 ready templates, one file for each category. Sources in docs/TEMPLATES.md | |
| PID_CONTROLLER.c, .h | New: profiles with ramps and hold times | Works with every controller that has a writable set value |
| DEVICE_TEMPLATE.c, .h | NOTE, RAW_MIN, RAW_MAX | A hint for the person; error codes and broken wires are not a value |
| APP_DEVICE.c, .h | WORD_ORDER for a device, DEVICE_VALUE_WRITE | |
| DEVICE_SCAN.c | Stack 5120 | Only 820 bytes were free |
| DCN_API.c, BOARD_CONFIG.h, FCC_SYSTEM.c, main.c, CMakeLists.txt | More addresses, limits, start | |

### Known, not changed

- No template was tested with a real device. TODO: CONFIRM which models are used.
- TODO: CONFIRM WRITE_EVERY_S 60 s, and 8 profiles.
- Profiles are not in the backup.

### Checks

Emulator (ESP32-S3) with simulated slaves: t10.py parts C, P, Q, and t, d, R, m, r, L, K again: 0 bad at the end.
Error found and corrected: the task PID ran out of stack (4096) at times and the device restarted. It has 8192 now, 4040 were still free. The spare
stack of all tasks was measured (STACKS=1 for prepare.py). The built ESP32 version was not run. Not tested: real board, real devices.

## Step 11: water controller, and templates from the old project, 2026-12-29

| File | What | Why |
|---|---|---|
| PUMP_LOGIC.c, .h | New: the rules of the old PUMP_CONTROL.c without pins and tasks, levels as whole numbers of 0.01 ft | They can be compared with the old ones on a computer |
| PUMP_BOARD.c, PUMP_ULTRASONIC.c, PUMP_PRIVATE.h | Pins, safety chain, inputs, relays, ultrasonic sensor of the old project, pins from the settings | |
| PUMP_CONTROL.c, .h | Two tasks, `/water/state`, `/water/motor`, run times, values for port BOARD | |
| SETTINGS_TOPICS.c, .h, SETTINGS_TABLE.c, .h, SETTINGS_API.c | Topic WATER, DEVICE_MODE, ALARM_WATER, numbers with DECIMALS, no equal address of LCD and expander | |
| TCA9555_GPIO_EXT.c, .h | Pins and address from the water settings. Removed: the unused macros HIGH_LEVEL and LOW_LEVEL | The board has its own chip at 0x20. HIGH_LEVEL is the name of a setting |
| GPIO_CONFIGURATION.c, .h | PINS_WATER in the check for pins used twice | |
| MODBUS_CONFIGURATION.c, .h, APP_DEVICE.c, .h | Port BOARD, read only | Data log, MQTT and HTTP get the water values with no code of their own |
| ALARMS.c, .h, FCC_DISPLAY.c | Alarm WATER, 4 lines for the display | |
| USERS_CONFIGURATION.c, .h | Module WATER: configure only the master admin, control admins and operators, viewers only look | |
| ENERGY_METER.c, SENSOR.c, DEVICE_TEMPLATE.c | Templates EM368, EM2M, TRINITY, UT-1403 from the old ENERGY_METER.c, and WATER. MFM383A and MFM384 have word order CDAB | |

### Left out of the old project

- The CSV files of the pump part: the activity log and the data log write the same facts.
- Its own web pages and web addresses.

### Known, not changed

- The motors stay off until the three pins of the safety chain are set. TODO: CONFIRM the pins and that the chain exists.
- MANUAL does not look at the water level, as in the old project. TODO: CONFIRM.
- Roles that a device saved before have no right WATER until they are changed. The master admin always has it.

### Checks

Computer: 12,000,000 random steps and 200,000 filter rounds with the old and the new rules, 0 different (emulator/host/pump).
Emulator (ESP32-S3) with a TCA9555 in memory and simulated slaves: t11.py parts w, W, V, and t10.py parts t, d, C, P again, 0 bad at the end.
The built ESP32 version was not run. Not tested: real board, relays, pumps, float and ultrasonic sensors, safety chain, real meters.

## Step 9, second part: the web pages, 2026-12-29

| File | What | Why |
|---|---|---|
| FRONTEND_UI | The web project, from FRONTEND_UI of V16: same design, top bar, side bar, login, forms, tables, About. New: bottom bar | Part 8 of the prompt |
| SERVER/index.html, scripts.gz, styles.gz | The built pages, 182 KB. No address on the internet, no outside font, picture or script | |
| HTTP_SERVER.c | The check for index.html uses stat() | SPIFFS has no access(), so the rescue page was always shown |
| HTTP_SERVER.c | LIVE_HANDLER answers a plain GET only for a request with a method | A browser that closed a live connection got a web page inside it |
| FCC_OTA.c | New web pages are open at once, no restart needed | Until the restart a browser got the rescue page |
| APP_DEVICE.c | `BOOL` in `/devices/live` | The page shows On and Off |

33 pages: home, live values, water controller, PID profiles, alarms, devices, templates, data log, WiFi, Ethernet, connection choice, GSM,
LoRa, RS232, RS485, MQTT, HTTP server, certificates, and the system pages.
The settings forms are built from `?SCHEMA=1`. Menu, pages and buttons follow the rights of the user.

### Left out of V16

- All pages for fuel, dispensers, tanks, payment and reports of sales.
- A page for the board inputs and outputs: not in this version, see PROMPT.md.

### Known, not changed

- While new web pages are saved, the web server answers nobody else. It took more than 2 minutes in the emulator. Not measured on a board.
- A live connection of a user who signs out in another window stays open until it closes by itself.
- Users, logos, templates, devices, log groups and profiles are not in the backup of the settings.

### Checks

Emulator (ESP32-S3) with a real browser (Chromium), test programs w1.py to w6.py: first setup, login, all 33 pages at 1280 and 390 pixels in light
and dark, settings with wrong values, leaving without saving, defaults, devices, templates, data log, PID profiles, users, a viewer's rights,
port test, writing a value, backup, logo, password, water settings, restart, new web pages from a file, factory reset.
Not tested: real board, WiFi and hotspot, SD card pages with a card, other browsers, a real phone.

## Web pages, third part: dashboard, report, compare, 2026-12-29

| File | What | Why |
|---|---|---|
| FRONTEND_UI/src/pages | Every page is one file with its own place in the menu | A change of one page touches no other file |
| FRONTEND_UI/src/deviceViews | Dashboard with one file for each kind of device: energy meter, PID, water, temperature and humidity, pH, TDS, vibration, gyroscope, air quality, pressure and flow, other | Asked for |
| FRONTEND_UI/src/report, pages/Report.jsx | Saved values as table, graph, pie chart and results. The filters come from the columns of the open file. CSV and PDF | Asked for |
| pages/Compare.jsx | 2 to 8 devices, days or files, or the values now, with a result for each row and column | Asked for |
| FRONTEND_UI/src/charts | Charts from V16, plain SVG. Not taken: Heat, Dots, Stat | No library |
| components/TopBar | Signal and system status beside time, uptime and login. On a phone they are in one panel | Asked for |
| APP_DEVICE.c | `VIEW` in a device: the look that the person chose | |
| SETTINGS_API.c | `NETWORK`, `SIGNAL_DBM` and `SIGNAL_PERCENT` in `/communication` | The top bar needs one short answer |
| SENSOR.c | Ready templates S-PH-01, S-EC-01, WTVB01, WT-GYRO | Sources in TEMPLATES.md |
| Removed | src/lib/menu.js, src/components/Settings (moved to src/pages) | |

- A PDF table has up to 25 columns and 10,000 rows, the PDF says so when rows are left out. Letters that the standard PDF font does not have are drawn as small pictures.
- A file is read as a whole by the browser. Up to 62 files can be opened together.
- Values without a clock (NO_CLOCK files) can be opened as a report, but not be compared over time.
- The small charts of the dashboard live only in the browser and start new when the page is loaded again.

Checked in the emulator with Chromium at 390, 820, 1280, 1366 and 1920 pixels, and with an SD card of made-up files. Not tested: real board, real sensors, real SD card, a real phone or tablet, other browsers.

## Web pages, fourth part: DCN configuration, live Home page, report header, 2026-12-29

| File | What | Why |
|---|---|---|
| pages/Configuration.jsx, components/TopicCard.jsx | DCN configuration with tabs: data collector, recording, serial port and WiFi on one page with one SAVE | Asked for, as in DCN_FRONTEND |
| pages/Devices.jsx, components/DeviceAdd.jsx, DeviceEditor.jsx, RegisterTable.jsx | Operations and slaves: kinds with their number of devices, a form to add a slave, a table to change ID, name and port. "Others" makes a device from its own register list | Asked for. Everything comes from the templates |
| pages/Home.jsx, lib/live.js | Live values of all devices. Only this page has a web socket, it is closed when the page is left | Asked for |
| pages/Dashboard.jsx, lib/operations.js | Follows the operations that are configured. Pages of a kind that is not used are not in the menu | Asked for |
| pages/ReportSettings.jsx, report/look.js | Header, footer, logo, colour and signatures of the PDF, with a preview | Asked for |
| pages/Users.jsx | User configuration, a tab of the DCN configuration | Asked for |
| USERS_CONFIGURATION.c | DEBUG only for the master admin. New default rights of the other roles | Asked for |
| SETTINGS_TOPICS.c, SETTINGS_API.c, LOGO.c, partitions_16MB.csv | Topic REPORT, address `/report-settings`, third picture in the new partition `report_logo` | For the reports |
| HTTP_SERVER.c, APP_DEVICE.c | The web socket sends the device values too | For Home |
| FCC_SYSTEM.c | OPERATIONS, DEVICE_NAME and DATE_TIME in `/about` | The pages no longer have the web socket for these |
| Removed | pages/LiveValues.jsx | Its content is on Home |

- **A board with an older version must be flashed completely once**, because the partition table has a new entry.
- Roles that were saved before keep their old rights, only DEBUG is taken away.
- Not taken from DCN_FRONTEND: the controller pin of a slave (the templates have no such pin).

Checked in the emulator with Chromium at 390, 820 and 1366 pixels with made-up slaves, and with all four roles. Not tested: real board, real devices.

## Step 16: full check, 2026-12-29

| File | What | Why |
|---|---|---|
| SETTINGS_TABLE.c | A text setting takes only a text, no number. An empty value in a list is refused | The number 0123 lost its zero, and an empty list value was saved |
| HTTP_SERVER.c | Waits 10 s for the rest of a request, in place of 30 s | A client that stopped halfway blocked the web server for all others for 30 s |
| main.c | Damaged settings memory is written to the log | It was emptied without a word |

## One type of operation, simple setup, 2026-12-29

| File | What | Why |
|---|---|---|
| SERVER/SETUP/*.json, SETUP_MENU.c, .h | The choices of the setup are JSON files in the flash of the web pages, one for each type. Read only | Asked for: choices from the backend, options can be added in the file |
| SETTINGS_TOPICS.c, .h, PUMP_CONTROL.c | OPERATION in place of DEVICE_MODE | Only one type works at a time |
| APP_DEVICE.c, .h | TYPE in a device. Only devices of the present type are read, shown and give alarms | Asked for |
| MODBUS_CONFIGURATION.c | Modbus ASCII as PROTOCOL of a port. The port BOARD gives the water controller or the pins | Asked for |
| IO_PINS.c, .h, main.c, TCA9555_GPIO_EXT.c, DEVICE_TEMPLATE.c | The pins C1 to C16 as inputs and outputs, level or edge. Template BOARD-IO | Asked for |
| SETTINGS_API.c | The address of the LCD may be neither that of the water controller nor that of the pins | The type can change later |
| sdkconfig.defaults, HTTP_SERVER.c | The web server no longer waits for itself: HTTPD_QUEUE_WORK_BLOCKING off, 32 waiting orders. **Delete an old sdkconfig** | The web pages stopped for ever when 6 connections and the live values ended at the same moment. Found in the emulator |
| DCN_API.c | 112 addresses in place of 80, JSON up to 24 levels deep | With the new addresses the list was full, `/modbus/write` and `/live` were missing |
| pages/Configuration.jsx, components/SlaveAdd.jsx, lib/setup.js | Setup: type of operation, then slaves step by step | The pages were too complicated |
| pages/Pins.jsx, components/PinValues.jsx | Settings and state of the pins | Asked for |
| pages/Collector.jsx | Was Configuration.jsx: name, recording, port, WiFi | |
| pages/Home.jsx, Dashboard.jsx | Only the present type, fewer parts | Asked for |
| pages/Report.jsx, report/CompareBox.jsx | Filter and compare on one page, only files from the SD card of the device | Asked for |
| lib/api.js | Only `/login`, `/refresh` and `/setup` go without a login token | `/setup-menu` went without it |
| Removed | pages/Devices.jsx, pages/Compare.jsx, components/DeviceAdd.jsx, OperationPick.jsx, files of this computer in Report, live values in Compare | Not wanted any more |

- A device that had DEVICE_MODE WATER_CONTROLLER starts as MODBUS and must be set once.
- One port works with one protocol, so RTU and ASCII slaves need two ports.
- Outputs are off after a restart. Pulses must be at least 0.1 s long.
- An update of the web pages also replaces the files in SETUP.

## Settings pages, 2026-12-29

| File | What | Why |
|---|---|---|
| CERT_FILES.c, .h, partitions_16MB.csv, main.c, CMakeLists.txt | New. Certificates as files in a SPIFFS part of their own, `certs` | Asked for: saved in SPIFFS, can be replaced. The part of the web pages is replaced by an update and is sent to everybody |
| DEVICE_IDENTITY.c, .h, FCC_NETWORK.c, .h, MQTT.c, CLOUD_HTTP.c, COMM_GSM.c | One DCN certificate for the web server, MQTT and HTTP, and one for client verification, in place of eight | Asked for |
| USERS_CONFIGURATION.c | RIGHTS_MOST: the most rights of the other roles. New standard roles | Asked for: only WiFi, Ethernet, Device and Update are open to other logins |
| DCN_API.c, .h, SETTINGS_API.c, COMM_GSM.c | MASTER in a route: a change is only for the master admin. OPERATION too | Connection choice, GSM and LoRa are in the same module as WiFi |
| BOARD_CONFIG.h, SETTINGS_TOPICS.c, .h, SETTINGS_API.c, UART_CONFIGURATION.c, .h, FCC_SYSTEM.c | USED_FOR and the address `/rs485` are gone, RS485_PORT_COUNT is in the code. `/about` has RS485_PORTS | Asked for |
| pages/*.jsx, Sidebar.jsx, Overview.jsx | Only DCN configuration and Templates are in Configuration, the rest and Debug in Settings, with headings | Asked for |
| pages/Recording.jsx | All settings of `/logging` | They were only partly on the page before |
| pages/Certificates.jsx, Rs485.jsx, ui/rights.jsx | New form of the certificates. Only ports that exist. Only rights that can be given | |
| FCC_OTA.c | GET `/update` keeps what it read from the flash until something changes | The page asks every 5 s and each reading stops both processors for a moment. The emulator ended there after some hundred requests |
| Removed | pages/Collector.jsx, components/TopicCard.jsx, components/PageTabs.jsx | Their settings are on Device, WiFi, RS232, RS485 and Recording |

- **A board with an older version must be flashed completely once**, because the partition table has a new entry. Uploaded certificates must be uploaded again.
- Roles that were saved before lose the rights that only the master admin may have.

## Settings pages from the marked sheet, 2026-12-29

| File | What | Why |
|---|---|---|
| SETTINGS_TABLE.c, .h, SETTINGS_TOPICS.c, .h | FIXED: values that are only in the code. Pins, display, module speeds and pins, LoRa key, parts of the recording, water alarm | Asked for: configuration in the code |
| DATA_LOG.c, .h | GROUPS in the code, address `/log-groups` gone. HTTP and cloud get the values too | Asked for |
| CLOUD_SERVER.c, .h, CLOUD_HTTP.c, .h, STORE_DATA.c, .h, FCC_NETWORK.c, .h | New: cloud server over HTTPS or MQTTS, with its own certificate and list on the SD card | Asked for |
| HTTP_SERVER.c, .h, CUSTUM_EVENT.c, .h, MDNS_CONFIGURATION.c | `/web-server`: ports, time limit, CLIENT_CHECK. The check goes off by itself when no fitting client comes within 5 minutes | Asked for. Nobody may be locked out |
| FCC_NETWORK.c, DEVICE_IDENTITY.c, .h, CERT_FILES.h | DCN_CA and CLOUD_CA | Asked for |
| WIFI_CONFIGURATION.c, .h, ETHERNET_CONFIGURATION.c | WIFI_SECURITY, security in the scan, the reason when a network is not joined. DNS settings only with a fixed address | Asked for. The new standard DNS servers would replace those of the router |
| FCC_OTA.c | The way back to the older firmware is gone from page and API. A firmware that does not start still goes back by itself | Asked for |
| USERS_CONFIGURATION.c, .h, SETTINGS_BACKUP.c, SETTINGS_API.c, .h | Rights from the sheet, module BACKUP. Others back up only what they may see | Asked for |
| MODBUS_CONFIGURATION.c, TCA9555_GPIO_EXT.c, main.c, GLOBAL_VARIABLE.h | MODBUS_DEBUG, TCA_DEBUG | Asked for |
| sdkconfig.defaults | 24 sockets in place of 16. **Delete an old sdkconfig** | The second server and the cloud need some |
| pages/CloudServer.jsx, components/CertBlock.jsx, Http, Certificates, Update, Wifi, Recording and others | The pages for it | Asked for |
| Removed | pages/Pins.jsx, Display.jsx, LogGroups.jsx, FCC_DISPLAY_STATE, `/display`, `/io-pins`, `/log-groups`, `/update/rollback` | Asked for |

- **WIFI_SECURITY is WPA3 at first.** Most routers have WPA2: use SCAN and USE, or choose WPA2, else the network is not joined. A device that was joined already must be set too.
- Own log groups that were saved before are not used any more.
- With CLIENT_CHECK on, a lost client certificate locks the web page. Then only flashing helps.

## Slave setup, home templates, graphs and dashboard, 2026-12-29

| File | What | Why |
|---|---|---|
| SERVER/SETUP/*.json, SETUP_MENU.c, .h | Types energy meter, PID controller, sensors, Modbus, custom controller. Water controller and siren system are under custom controller (GROUP) | Asked for |
| ENERGY_METER.c, SENSOR.c, PID_CONTROLLER.c | 52 ready templates with IO_PINS.c and PUMP_CONTROL.c. Sources in TEMPLATES.md | Asked for: makes and models, all industrial sensors |
| SYSTEM_STATUS.c, .h, DCN_API.c, .h, ACTIVITY_LOG.c, .h, sdkconfig.defaults | New address `/system-status`. Time statistics of the tasks are on, for the load of the processor. **Delete an old sdkconfig**, else the build stops | Asked for: Dashboard of the DCN only |
| pages/Dashboard.jsx | Only the DCN itself | Asked for |
| pages/Home.jsx, components/SlaveCard.jsx, Slides.jsx, SlaveActions.jsx, deviceViews | One graphical template with slides for each kind of slave. `/home?slave=N` shows one slave. Fields as in SLAVE_SYSTEM_MAIN.c and ENERGY_METER.c of the old project, extra values on slides of their own | Asked for |
| charts/Graph.jsx, components/DynamicGraph.jsx, lib/history.js, pages/Report.jsx | X axis, values, colours, time, kind of drawing, one graph or one for each | Asked for |
| pages/Configuration.jsx, components/SlaveAdd.jsx | New types. A note when new line settings also count for slaves of another type | Asked for |
| Removed | SERVER/SETUP/OTHERS.json, deviceViews/parts.jsx, components/DeviceValues.jsx, lib/operations.js | Replaced |

- A device whose OPERATION is OTHERS has no such file any more: choose a type again.
- Values with different units in one graph are drawn from 0 to 100 % of their own range, never with two axes.
- The live graphs keep their values only while the pages are open.

## Batches, report and own axes, 2026-12-29

| File | What | Why |
|---|---|---|
| BATCH.c, .h, DATA_LOG.c, FCC_SYSTEM.c, main.c, CMakeLists.txt, BOARD_CONFIG.h, DCN_API.c | Batches with name, slaves, one logging time, start, pause, continue, stop. Each change needs the login password. BATCHES_MAX 16, or 4 on the ESP32 board | Asked for |
| DATA_LOG.c | Rows without a clock have the same uptime for all devices of a group | They could differ by some seconds |
| pages/Batches.jsx | The page for it, with a link to the report of the batch | Asked for |
| pages/Report.jsx, report/FileBrowser.jsx, OpenedFile.jsx, CompareFiles.jsx, SelectionPdf.jsx, selection.js, fileParts.js, card.js | Files and folders of the SD card, newest first, with filter, pages and a choice of several files: open, compare, PDF | Asked for |
| report/CompareResult.jsx, table.js | Compare slaves, batches, days or files. Laid over each other by date, by the time of day or from the first row | Asked for |
| report/reportPdf.js, PdfDialog.jsx | The PDF has the graphs as the person set them up. One PDF for all or one for each file | Asked for |
| lib/graphs.js, components/DynamicGraph.jsx, SlaveCard.jsx, AllSlaves.jsx | Several graphs, each with its own axes, colours and time. The first ones come from the live values and the type of the slave. A graph of all slaves together on Home | Asked for |
| Removed | report/CompareBox.jsx, report/FileChooser.jsx | Replaced |

- A joined table of a file from before the clock was set and one with dates shows no date in the rows of the first one.
- No page loads anything from the internet: scripts, fonts, icons, pictures and styles are in the device.

## Energy meter, batches on the card, alarms, 2026-12-29

| File | What | Why |
|---|---|---|
| BATCH.c, .h, DATA_LOG.c, .h, SD_CARD.c | Only batches write values to the card, one folder for each slave, one file for each batch. State kept in the flash until COMPLETE or CANCEL. A finished name can go on in its file | Asked for |
| SLAVE_ALARM.c, .h (new), APP_DEVICE.c, ALARMS.c, IO_PINS.c, TCA9555_GPIO_EXT.c | Up to 8 alarms for each slave with high, low, hysteresis, colours and an own output C1 to C14. Hooter with feedback | Asked for. No file had this job |
| ENERGY_METER.c, .h | Energy per batch, day and month, highest power, restart of the counter. `/energy`, `/live-data`. EM368-C, EM2M and Trinity with the names and slides of the old file | Asked for |
| SD_CARD_HTTP.c | `/files/page` in place of `/files/rows` | Read page by page |
| DEVICE_TEMPLATE.c, .h | SLIDES of a template and SLIDE of a value | The slides of the old file |
| pages/Energy.jsx, Home.jsx, Batches.jsx, Report.jsx, components, deviceViews, report | The pages for it. Slaves in the side bar only while Home is open. Compare: each file with its own time | Asked for |
| Removed | Log groups on the card, report/look by day files, `/files/rows` | Replaced |

- EM368-C: the unit of REACTIVE_ENG is kVARh, the old file had kVAh. VOLT_P1-P2, P2-P3 and P3-P1 have no blanks in the name.
- The CT and PT ratio and the resets of the meters are not in the setup.
- The clock must be set for days, months and the time of a maximum.

## Only numbers in graphs, 2026-12-30

| File | What | Why |
|---|---|---|
| lib/history.js, pages/Home.jsx, SlaveCard.jsx, AllSlaves.jsx, deviceViews | A value that is a word (`"VALUE": "ON"`) is shown, and cannot be chosen for a graph. A number that comes as text (`"230.5"`) is used as a number | Asked for |
| report/table.js, fileParts.js, CompareResult.jsx | The same for the graphs of files, Compare and the PDF, also for columns that are only 1 and 0 (on and off). They stay in the tables | Asked for |

## Slaves of several types at the same time, 2026-12-30

| File | What | Why |
|---|---|---|
| APP_DEVICE.c, SETUP_MENU.c, .h, FCC_SYSTEM.c | Energy meters, PID controllers, sensors and Modbus slaves work at the same time. A custom controller, the water controller and the siren system work alone. `TOGETHER` in `/setup-menu` and `/about` | Asked for. Replaces one type at a time |
| APP_DEVICE.c | Two slaves that work at the same time cannot have the same address on one port, also with different types | They would answer together |
| BATCH.c | A slave that waits is refused in a batch | Its file would never get a row |
| pages/Configuration.jsx, SlaveAdd.jsx, lib/setup.js, Home, Dashboard, Batches | System type, and a list with the type of each slave | Asked for |
| components/RegisterTable.jsx | Use: read, or read and write, for each register | The universal Modbus type also writes |

- A new file in SERVER/SETUP works together with the others. With a GROUP it is a system of its own.

## Batches by time, a right for each page, update server, fewer requests, 2026-12-30

| File | What | Why |
|---|---|---|
| BATCH.c, .h, pages/Batches.jsx | START_AT and END_AT, kept in NVS. A batch starts and ends by itself, a normal one may have an end or none | Asked for |
| USERS_CONFIGURATION.c, .h, DCN_API.c, .h | One module for each page. Order master admin, operator, admin, user, viewer: users are made and changed only below the own role. New role User. Lists of the older program are taken over | Asked for. Replaces the fixed split of 2026-12-29 |
| FCC_OTA.c, .h, SETTINGS_TOPICS.c, .h, CERT_FILES.h, FCC_NETWORK.c, pages/Update.jsx, components/CertBlock.jsx | Search on a server by itself and with a button, install as a step of its own, address and CA certificate of the server | Asked for |
| SD_CARD_HTTP.c, pages/Files.jsx | A folder can be deleted, as a job. The button is shown only with the right for it | Deleting a folder always failed with 404: only files were accepted |
| APP_DEVICE.c, .h, SETTINGS_TOPICS.c, .h, components/SlaveCard.jsx, SlaveActions.jsx, pages/Configuration.jsx | Communication error block for each slave, test again after 60 s, COMM RESET | Asked for |
| FCC_SYSTEM.c, HTTP_SERVER.c, TopBar, lib | The top bar is read after login and not every 10 s. BAR in `/about`. No page asks anything while it is idle, except DCN dashboard and Debug | Asked for |
| Layout, pages | Home is called Slave dashboard, Dashboard is called DCN dashboard. Alarms and Activity log are in Settings | Asked for |
| UPDATE_QUEUE.c | The query of a job may be longer than 128 characters | A long path of a file was refused |

- DEVICE_COMM_ERR_COUNT is now MAX_ERROR_COUNT of `/slave-communication`.
- Restoring a backup of the older program was not tried after this change.

## Logic builder, own slave types, template storage, 2026-12-30

| File | What | Why |
|---|---|---|
| LOGIC.h, LOGIC_PROGRAM.c, LOGIC_ENGINE.c, LOGIC_IO.c, LOGIC.c | New. Programs with tags and ladder rungs. A program is a template with LOGIC, a device with the port LOGIC runs it | Asked for: a system like a PLC, templates also for inputs, outputs, interlocks, PWM, ADC, DAC, TCP/IP |
| ANALOG_CHIPS.c | New. Drivers of ADS1115 (0x48) and MCP4728 (0x60) | Asked for: external ADC and DAC with I2C, fixed in the code, the best choice |
| DEVICE_STORE.c, partitions_16MB.csv | Partition `templates`, 1 MB, for templates, own types and KEEP values. Old templates are moved at the first start | Asked for: a separate storage |
| DEVICE_TEMPLATE.c, .h, APP_DEVICE.c, .h, MODBUS_CONFIGURATION.c, .h | Field LOGIC, port LOGIC, value of another device for a program | A program is used like every slave: Home, graphs, alarms, batches, cloud |
| IO_PINS.c, .h, GPIO_CONFIGURATION.c, .h, TCA9555_GPIO_EXT.c, .h, BOARD_CONFIG.h | Each pin has one owner, a program can take and give it back. Limits, notes for the pins | Two parts must never drive the same pin |
| I2C_CONFIGURATION.c, .h | I2C_write_bytes and I2C_THERE | For the new chips |
| SETUP_MENU.c, .h | POST, PUT, DELETE for own types, saved in the partition | Asked for: the master admin adds slave types |
| DCN_API.c | A request may have 32 KB on boards with PSRAM | A large program is longer than before |
| FCC_SYSTEM.c, main.c, CMakeLists.txt | Start and addresses of the new files | |
| pages/LogicBuilder.jsx, SlaveTypes.jsx, components/logic, lib/logic.js, logicExamples.js | New pages | Asked for |
| SlaveAdd, SlaveInfo, SlaveCard, SlaveAlarms, DeviceEditor, Configuration, Templates, BusTest, lib/lists.js | Know the port LOGIC and templates without registers | |

- **The new partition table must be flashed over USB once.** The other parts keep their place.
- LOGIC_TASK has 5632 bytes of stack, 2300 were never used. LOGIC_LINK is made only for programs that send to slaves or keep values: 5632, 1870 never used. Measured in the emulator.
- Checked in the emulator: t31.py (parts a, b, old), w31.py in Chromium at 1280 and 390 wide, host/logic on a PC, and t20.py again. t11.py p and P test the address `/io-pins`, which was removed on 2026-12-29. Not on a real board.
- TODO: CONFIRM: chips ADS1115 and MCP4728 at 3.3 V, 4 programs and 64 templates, "RLC" read as relay logic and "interlink" as interlocks and links between signals, input circuit of the board.

## Cloud server with client and node, more settings for MQTT and HTTP, 2026-12-30

| File | What | Why |
|---|---|---|
| SETTINGS_TOPICS.c, .h, FCC_NETWORK.c, .h, pages Mqtt, Http, CloudServer, lib/labels.js | New settings: see SETTINGS.md, `/mqtt`, `/http`, `/web-server`, `/cloud-server` | Asked for: TLS, header length, keep alive, session time of the DCN's own connections |
| MQTT.c, CLOUD_ROUTER.c, .h | Time limit, message buffer and WebSocket path are settings. Topic status with last will | They were fixed in the code |
| CLOUD_HTTP.c, .h | HTTP_SEND in two parts: a connection can stay open, and the answer of the server is kept when it is wanted | Keep alive, and requests over HTTPS |
| CLOUD_SERVER.c, .h | Client and node in every message and topic, state of the node, configuration of the node and its slaves, requests | Asked for: many nodes on one server, access by client ID, everything handled from there |
| CLOUD_REMOTE.c, .h | New. A request of the server runs in the task of the web server with the functions of the web API | The same checks, rights and answers, nothing twice |
| DCN_API.c, .h, USERS_CONFIGURATION.c, .h | User of a cloud request, counter of saved settings | Needed for it |
| HTTP_SERVER.c, SETTINGS_API.c | Keep alive of the web server is a setting, open connections in STATE | Asked for |

- **The topics of the cloud server changed.** BASE_TOPIC is `dcn` now, the topics are `BASE_TOPIC/CLIENT_ID/CLOUD_DEVICE_ID/type`. No server used the old ones.
- CLOUD_REMOTE.c needs the private header `esp_httpd_priv.h` of ESP-IDF 5.3.1. Check it when ESP-IDF is changed.
- Checked in the emulator: t32.py parts h, m, d, k. Least free stack: mqtt_task 2940, JOBS 1536, httpd 10584 bytes.
- TODO: CONFIRM: one REMOTE_USER for each DCN, default empty. ONLINE_STATE on by default.

### Corrected after the joining

| File | What | Why |
|---|---|---|
| SETUP_MENU.c | A change of an own slave type needs only CONFIGURE for templates. APPLY_CHECK removed | A role without the right for the DCN configuration got 403, although the page showed the buttons |
| components/logic/TagDialog.jsx | "Sent at most once in" is 1 to 3600 s, default 1 | The page allowed 0 to 65535, the device takes 1 to 3600 |

## Step 30, 2026-12-31: ladder components and professional templates

| Files | What | Why |
|---|---|---|
| LOGIC.h, LOGIC_PROGRAM.c, LOGIC_ENGINE.c, LOGIC.c | New function blocks and coils: PID, HYSTERESIS, SCALE, RAMP, LAG1, INTEGRAL, BLINK, TONR, SR, RS, negated, edge and toggle coils | Standard control functions of a PLC |
| CALCULATION.c, .h | ROUND TRUNC EXP LN SIN COS TAN MOD POW LIMIT SEL, also for FORMULA in templates | Math components |
| ENERGY_METER.c, SENSOR.c, PID_CONTROLLER.c, PUMP_CONTROL.c, IO_PINS.c | Only NAME, LABEL and NOTE texts of the ready templates. IDs, value names, addresses, types and scales are the same | Industrial words |
| components/logic, LogicBuilder.jsx, logic.js, logicExamples.js | Toolbar with symbols, gates, function block boxes, Structured Text view, 14 program templates | Look and work like ladder software |

The first row of a CSV log has the LABEL texts. After the update the logger starts a new file, older files stay as they are.
Programs stored with step 29 run without a change.
Checked: engine on a PC with memory checks, all 14 programs loaded and run in the emulator, web pages in Chromium. **Not tested on a real board.**

### PID profile as in the first program, 2026-12-31

| Files | What | Why |
|---|---|---|
| PID_CONTROLLER.c | States, times, ramp, pause with the output, end delay, resume time and "only a set point" work like PID_PROCESS and AUTONICS_PID. More values in AUTONICS-TK, output and alarm lamps in NIPPON-NC | Asked for: profile as before, with all states |
| BATCH.c, .h | BATCH_END: a batch ends together with the run | The first program saved a run in its own file |
| DEVICE_TEMPLATE.c, .h, APP_DEVICE.c | DOT: decimal places from the controller | The same controller type is used with and without a decimal place |
| sdkconfig.defaults | LWIP_MAX_SOCKETS 16 in place of 24 | ESP-IDF allows at most 16, so 10 was used |
| PidController.jsx, PidRun.jsx (new), pidRuns.js (new), PidProfiles.jsx, SlaveCard.jsx, Home.jsx, ui/index.jsx, lists.js | Home without title and icon. PID card with lamps, PV, SV, state, START and STOP, steps and time. SET PROFILE dialog. Steps in hours, minutes and seconds | Asked for |

Different from the first program: the pause time is shown separately.
Checked in the emulator with a simulated Autonics TK: t34.py parts a, s, b, c, k and t10.py P. Pages in Chromium with sample data: demo13.py. **Not tested on a real board.**
Least free stack of the PID task: 3688 of 8192 bytes.

Corrected afterwards: the window of a value on the page Templates has the field DOT. Before, it was lost when such a value was changed there.

## Step 31, 2026-12-31: output and first settings of a PID controller

| Files | What | Why |
|---|---|---|
| PID_CONTROLLER.c | WATCH_OUTPUT: the output is switched off while no profile or set point runs | Czarai chose it: exactly as before |
| PID_CONTROLLER.c | TK_SETTINGS: a new Autonics TK gets the 18 settings of the first program, same registers, values and order | Czarai chose it: exactly as before |
| APP_DEVICE.c, .h | DEVICE_PID_GET: template, address and state of a device without its values | Needed for both, less copying |
| DEVICE_STORE.c | KEYS_MAX 80 in place of 64 | The space of the profiles can have 72 texts now |

Different from the first program: the upper limit of the set value (200 degrees) is written once with the others. The first program wrote it again after
every restart, so a limit that a person changed at the controller was lost. A setting that is not accepted is tried 3 times.
Checked in the emulator with a simulated Autonics TK: t34.py parts a, f, g, s, b, c. **Not tested on a real board.**

## Step 32, 2026-12-31: version 1.0.2, faults from the first run on the real board

The board had only 26 to 36 KB of the internal memory free, for a moment 3 KB. Below 10 KB for 5 rounds the watchdog restarts the device.

| Files | What | Why |
|---|---|---|
| sdkconfig.defaults.esp32s3 | CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL 512 in place of 4096. **Delete the old sdkconfig once** | Blocks up to 4 KB filled the internal memory |
| APP_DEVICE.c, DEVICE_TEMPLATE.c, PID_CONTROLLER.c, ACTIVITY_LOG.c | Large lists in PSRAM (EXT_RAM_BSS_ATTR), 33 KB | WiFi, TLS and the tasks need the internal memory |
| ALARMS.c | Low memory looks at the least value since the start too, below 10 KB it is shown for 10 minutes. The text of an alarm follows what is wrong now | Short shortages were not seen, later lost slaves were not named |
| APP_DEVICE.c | The alarm names every lost slave that has room | Only the first one was named |
| ACTIVITY_LOG.c | FREE_HEAP is the internal memory | It counted PSRAM |
| WIFI_CONFIGURATION.c | The log has the reason in words | WIFI_SECURITY WPA3 with a WPA2 router could not be seen |
| SETUP_MENU.c, .h, DEVICE_TEMPLATE.c | An empty TEMPLATE is refused. A template that an own slave type uses is not deleted | It was saved without a message |
| USERS_CONFIGURATION.c | Roles in the order Master admin, Operator, Admin, User, Viewer | Czarai's order |
| Home.jsx, Energy.jsx, KindDashboard.jsx, KindValues.jsx, PidDashboard.jsx, SensorDashboard.jsx, ModbusDashboard.jsx, IoDashboard.jsx | Home has its name again. A dashboard for each kind of slave, in the menu only while such a slave is set up. Meters without a reading are listed | Asked for |
| Configuration.jsx, SlaveAdd.jsx, SlaveTypes.jsx, OpenedFile.jsx, schema.js, labels.js | The own list of values goes with its slave, the menu follows at once, IP address 0 to 255, clearer texts | Faults |

Removed: the reason only as a number in the log of WiFi.

## Step 33, 2026-12-31: version 1.0.3, memory only for the slave types in use

| Files | What | Why |
|---|---|---|
| PID_CONTROLLER.c, .h | The task (8 KB of internal memory) and the lists of profiles and runs start with the first PID controller, or when a saved run has to be finished. The task ends by itself after the last one is removed, the lists stay until the next restart. New: PID_DEVICES_CHANGED | They were always there |
| APP_DEVICE.c, .h | Calls PID_DEVICES_CHANGED after a device or template is saved. New: DEVICE_PID_THERE | A controller that is added later must work without a restart |
| LOGIC.c | The list of programs (1.6 KB) comes with the first logic program | It was always there |
| ENERGY_METER.c | The copy for saving comes with the first meter | It was always there |

Removed: the answer "THE PROFILES DO NOT RUN". Without a PID controller `/pid/profiles` and `/pid/runs` answer as before.

## Step 34, 2026-12-31: version 1.0.4, template and dashboard of the water controller

The rules of the motors (PUMP_LOGIC.c, PUMP_BOARD.c) are not changed.

| Files | What | Why |
|---|---|---|
| kinds/WaterController.jsx, components/water/Plant.jsx, parts.jsx, lib/water.js | Template on Home: tank with float sensors and level sensor, pumps and pipes that move, motors, selector, switches, safety chain, run times, and slides of the energy template for the meters of the motors | Asked for |
| pages/Water.jsx | Dashboard of the water controller with the same parts, a graph of the level, cost and all of the energy template. The settings stay on its second tab | Asked for |
| Home.jsx, SlaveCard.jsx, deviceViews/index.js | The state of the water controller is asked for once for all slides. A template can show other slaves too | It was asked for twice |
| SETUP_MENU.c, .h, APP_DEVICE.c, FCC_SYSTEM.c, setup.js, SlaveAdd.jsx, Configuration.jsx | Energy meters, PID controllers, sensors and Modbus slaves work beside the water controller. `WITH_OTHERS` in `/setup-menu`. The siren system still works alone | The energy meter of the pumps belongs to it |
| SETTINGS_TOPICS.c, .h | MOTOR_METERS: the energy meter of each motor, TODO: CONFIRM | The pages show power and energy at the motor |
| PUMP_CONTROL.c | `/water/state` has LEVEL_FROM and for each motor RUN_S, ON_SENSOR, REMOTE_LEFT_S, METER. Sensors, motors and alarm of the template WATER have TYPE BOOL | For the pages. Values that are on or off are not drawn in graphs |

Removed: components/Tank.jsx, its picture is part of Plant.jsx.
Checked in the emulator with a simulated TCA9555 and energy meter (t11.py w W V, t39.py g G), on a computer (host/pump), and with sample data (demo16.py). **Not tested on a real board, pump or sensor.**

## Step 35, 2026-12-31: version 1.0.5, selector and motors from the web page

| Files | What | Why |
|---|---|---|
| PUMP_LOGIC.c, .h | `PUMP_Choose`: AUTO, MANUAL, REMOTE, OFF or SELECTOR from the web page. New mode REMOTE: only orders of the page, and not below sensor 1. With SELECTOR the rules are the same as before | Asked for |
| PUMP_CONTROL.c, .h | POST `/water/mode`. The choice is saved, With OFF at the panel there is no AUTO and no MANUAL, but the page can switch the motors (Czarai). Moving the selector at the panel ends the choice. `/water/state` has CHOICE, PANEL, HARDWIRED_MANUAL. Register 1 (MODE): 4 is REMOTE | Asked for |
| lib/water.js, components/water/parts.jsx, Water.jsx, WaterController.jsx | Buttons for the selector on the dashboard and on Home, START and STOP in REMOTE too, also on Home. The drawing shows the selector at the panel | Asked for |
| lib/water.js, components/water/parts.jsx | One energy meter for all motors: its power is shown once for them together, not at each motor | Czarai: one meter for each motor, or one for all |
| SETTINGS_TOPICS.c | REMOTE_TIME_S works without a restart | The board is far from the user |

TODO: CONFIRM: low water stops a motor in REMOTE; REMOTE_TIME_S counts in REMOTE; the choice is kept over a restart.
Checked on a computer (host/pump, all old rules the same) and with a simulated TCA9555 in the emulator (t11.py W, t40.py r R) and sample data (demo17.py). **Not tested on a real board, pump or sensor.**

## Step 36, 2026-12-31: version 1.0.6, one slave alone opens minimized

| Files | What | Why |
|---|---|---|
| Home.jsx, SlaveCard.jsx | One slave alone on Home is the same small card as in the grid. DETAILS opens its whole template with graphs and commands (`/home?slave=2&details=1`), MINIMIZE closes it. The next slave opens minimized. For every kind of slave | Too much data at once |
