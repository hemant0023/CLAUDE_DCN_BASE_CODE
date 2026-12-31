# Settings and API list for the ESP32 DCN base project

Made from the ticked rows of the settings checklist on 28 December 2026. JSON names that exist in the V16 code are kept. Names, lengths and defaults for new settings are proposals.

Rules for all topics: `?DEFAULTS=1` gives defaults, `?SCHEMA=1` gives limits. PUT changes only the sent fields. DELETE on a settings topic goes back to the defaults. Text lengths include one extra byte for the end of the text. Secrets come back only as `<NAME>_SET`.


## /api/v1/device

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `DEVICE_NAME` | Device name | Text, 2 to 31 characters | char[32] | DCN- and the serial number |
| `SERIAL_NUMBER` | Serial number | 12 to 15 characters, set once at first start | char[16] | Empty |
| `ZONE_NAME` | Zone | Text, up to 31 | char[32] | Empty |
| `AREA_NAME` | Area | Text, up to 31 | char[32] | Empty |
| `GROUP_NAME` | Group | Text, up to 31 | char[32] | Empty |
| `OPERATION` | Type of operation | The ID of a file in SERVER/SETUP: ENERGY_METER, PID_CONTROLLER, SENSORS, MODBUS, CUSTOM_CONTROLLER, WATER_CONTROLLER, SIREN_SYSTEM (not ready yet). ENERGY_METER, PID_CONTROLLER, SENSORS and MODBUS work together, the others alone. The first four also work beside WATER_CONTROLLER. The slaves follow at once, the water controller and the pins after a restart | char[24] | MODBUS |
| `RESTART` | Restart device | Button | POST /api/v1/device/restart | None |
| `FACTORY_RESET` | Factory reset | Button, master admin only | POST /api/v1/device/factory-reset | None |
| `BACKUP` | Backup and restore all settings | File download and upload, without passwords | GET, POST /api/v1/device/backup | None |

## /api/v1/logging

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `DEVICE_STORAGE_RATE` | Send values to the cloud server every, also by MQTT and to the local HTTP server. It saves nothing on the SD card | 15 to 65535 s | uint16_t | 30 s |
| `SERVER_SYNC_TIME` | Server sync time | 0 to 65535, unit to confirm | uint16_t | 0 |
| `SD_FULL_ACTION` | What to do when the SD card is full | Overwrite oldest, or stop and warn | list value, uint8_t | Overwrite oldest |

## /api/v1/slave-communication

Methods: GET, PUT, DELETE. On the page DCN configuration, button COMMUNICATION ERRORS.

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `COMM_ERROR_BLOCK` | Communication error block: stop sending to a slave with too many errors | On, off | bool | Off, TODO: CONFIRM |
| `MAX_ERROR_COUNT` | Max error count, one after the other. An answer sets the count to 0 | 1 to 65535 | uint16_t | 15 |
| `TEST_AGAIN_S` | Test a blocked slave again every | 0 to 65535 s, 0: only with COMM RESET | uint16_t | 60 s |

## /api/v1/clock

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `DATE_TIME` | Set date and time | From the computer | POST /api/v1/clock/set | Real-time clock on the board |
| `TIME_ZONE` | Time zone | List of time zones | char[48] | India (IST, UTC+5:30) |
| `NTP_ENABLED` | Get time from the internet (NTP) | On, off | bool | On |
| `NTP_SERVER` | NTP server | Name or address | char[64] | pool.ntp.org, to confirm |

## /api/v1/wifi

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `WIFI_MODE` | WiFi mode | STATION, HOTSPOT, BOTH. The page says STATION MODE, ACCESS MODE, HYBRID MODE | list value, uint8_t | BOTH |
| `SSID` | Network name (SSID) | Up to 32 characters, or pick from a scan | char[33] | Empty |
| `PASSWORD` | WiFi password | 8 to 63 characters, never shown again | char[64] | Empty |
| `WIFI_SECURITY` | Security of the network | OPEN, WPA, WPA2, WPA_WPA2, WPA3, WPA2_WPA3. The weakest one that is accepted | list value, uint8_t | WPA3 |
| `STATIC_DYNAMIC_IP` | Address type | Automatic (DHCP), fixed | list value, uint8_t | Automatic |
| `STATIC_IP` | Fixed IP address | IP address | char[16] | 192.168.0.50 |
| `GATEWAY_IP` | Gateway | IP address | char[16] | 192.168.0.1 |
| `SUBNET_MASK` | Subnet mask | Mask | char[16] | 255.255.255.0 |
| `DNS_1` | First DNS server | IP address, only with a fixed address. 0.0.0.0: the gateway | char[16] | 0.0.0.0 |
| `DNS_2` | Second DNS server | IP address, only with a fixed address | char[16] | 8.8.8.8 |
| `MAX_CONN_RETRY` | Connection tries | 0 to 255 | uint8_t | 5 |
| `STA_AUTO_SWITCHING` | Change to the stronger network by itself | On, off | bool | Off |
| `STA_AUTO_SWITCHING_SCAN_RATE` | Look for networks every | 800 to 32767 ms | uint16_t | 8000 ms |
| `AP_SSID` | Hotspot name | Up to 32 characters | char[33] | Different for each device |
| `AP_PASSWORD` | Hotspot password | 8 to 63 characters | char[64] | Different for each device |
| `CHANNEL_AP` | Hotspot channel | 1 to 13 | uint8_t | 1 |
| `MAX_STA_CONN_AP` | Hotspot devices at one time | 1 to 10 | uint8_t | 10 |

## /api/v1/ethernet

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Use Ethernet | On, off | bool | Off |
| `IP_MODE` | Address type | Automatic (DHCP), fixed | list value, uint8_t | Automatic |
| `STATIC_IP` | Fixed IP address | IP address | char[16] | Empty |
| `SUBNET_MASK` | Subnet mask | Mask | char[16] | 255.255.255.0 |
| `GATEWAY_IP` | Gateway | IP address | char[16] | Empty |
| `DNS_1` | First DNS server | IP address, only with a fixed address | char[16] | 8.8.8.8 |
| `DNS_2` | Second DNS server | IP address, only with a fixed address | char[16] | 1.1.1.1 |
| `HOST_NAME` | Host name | Up to 31 characters | char[32] | Empty |

## /api/v1/communication

Methods: GET, PUT, DELETE

- `UART2_USE`: NONE, GSM or LORA, uint8_t, default NONE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `TYPE` | Send messages over | Automatic, WiFi only, GSM only, LoRa only, Ethernet only | list value, uint8_t | Automatic |
| `ETHERNET_IN_AUTO` | Add Ethernet to the automatic choice | On, off. Order: Ethernet, WiFi, GSM, LoRa | bool | On |
| `FALLBACK_AFTER_S` | Change to the next way after | 10 to 3600 s without a better way | uint16_t | 60 s |
| `STORE_AND_SEND` | Keep data while offline and send it later | On, off | bool | Off |

## /api/v1/gsm

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `GSM_ENABLED` | GSM module connected | On, off | bool | Off |
| `GSM_APN` | Access point name (APN) | Up to 39 characters | char[40] | Empty |
| `GSM_USER` | APN user name | Up to 31 characters | char[32] | Empty |
| `GSM_SECRET` | APN password | Up to 31 characters, never shown again | char[32] | Empty |
| `GSM_PIN` | SIM PIN | 4 to 8 digits, never shown again | char[9] | Empty |
| `GSM_STATE` | Show signal, operator and SIM state | Read only | GET /api/v1/gsm/state | None |

## /api/v1/lora

Methods: GET, PUT, DELETE

LoRa can be switched on only when the program was built with a key, see "Fixed in the code".

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `LORA_ENABLED` | Use LoRa | On, off | bool | Off |
| `LORA_RANGE` | Range | Near, medium, far, set by hand | list value, uint8_t | Medium |
| `LORA_FREQUENCY_KHZ` | Frequency | 410000 to 928000 kHz, only what your country allows | uint32_t | 865403 kHz |
| `LORA_SPREADING_FACTOR` | Spreading factor | 7 to 12 | uint8_t | 9 |
| `LORA_BANDWIDTH_KHZ` | Bandwidth | 125, 250, 500 kHz | uint16_t | 125 kHz |
| `LORA_CODING_RATE` | Coding rate | 4/5 to 4/8 | uint8_t, 5 to 8 | 4/5 |
| `LORA_POWER_DBM` | Transmit power | 2 to 22 dBm | uint8_t | 14 dBm |
| `LORA_NETWORK_ID` | Network ID | 1 to 65534 | uint16_t | 1 |
| `LORA_DEVICE_ID` | Device ID | 1 to 65534 | uint16_t | 1 |
| `LORA_GATEWAY_ID` | Gateway ID | 1 to 65534 | uint16_t | 1000 |
| `LORA_SEND_INTERVAL_S` | Send every | 30 to 43200 s | uint16_t | 300 s |

## /api/v1/rs232

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Use this port | On, off | bool | Off |
| `PROTOCOL` | Protocol | None, Modbus RTU, Modbus ASCII, ESC/POS, plain text, custom | list value, uint8_t | None |
| `BAUD_RATE` | Baud rate | 1200 to 921600 | uint32_t | 9600 |
| `DATA_BITS` | Data bits | 7, 8 | uint8_t | 8 |
| `PARITY` | Parity | None, even, odd | list value, uint8_t | None |
| `STOP_BITS` | Stop bits | 1, 2 | uint8_t | 1 |
| `RESPONSE_TIMEOUT_MS` | Wait for a reply | 50 to 60000 ms | uint16_t | 1000 ms |
| `POLLING_INTERVAL_MS` | Ask every | 50 to 3600000 ms | uint32_t | 1000 ms |
| `MAX_RETRY` | Tries | 0 to 10 | uint8_t | 3 |
| `FLOW_CONTROL` | Flow control (RTS/CTS) | On, off | bool | Off |

## /api/v1/rs485

Methods: GET, PUT, DELETE

The address `/api/v1/rs485/1` to `/api/v1/rs485/4` is one port, each with its own settings. How many ports the board has is fixed in the code: `RS485_PORT_COUNT` in `main/BOARD_CONFIG.h`, 1 or 4. GET `/api/v1/about` gives it as `RS485_PORTS`.

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Use this port | On, off | bool | Off |
| `PROTOCOL` | Protocol | None, Modbus RTU, Modbus ASCII, ESC/POS, plain text, custom | list value, uint8_t | None |
| `BAUD_RATE` | Baud rate | 1200 to 921600 | uint32_t | 9600 |
| `DATA_BITS` | Data bits | 7, 8 | uint8_t | 8 |
| `PARITY` | Parity | None, even, odd | list value, uint8_t | None |
| `STOP_BITS` | Stop bits | 1, 2 | uint8_t | 1 |
| `RESPONSE_TIMEOUT_MS` | Wait for a reply | 50 to 60000 ms | uint16_t | 1000 ms |
| `POLLING_INTERVAL_MS` | Ask every | 50 to 3600000 ms | uint32_t | 1000 ms |
| `MAX_RETRY` | Tries | 0 to 10 | uint8_t | 3 |

## /api/v1/mqtt

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Connect to this broker | On, off | bool | Off |
| `HOST` | Broker address | Up to 79 characters | char[80] | Empty |
| `TRANSPORT` | Connection | MQTT, MQTTS (TLS), WebSocket, secure WebSocket | list value, uint8_t | MQTTS (TLS) |
| `PORT` | Port | 1 to 65535 | uint16_t | 8883 |
| `CLIENT_ID` | Client ID | Up to 39 characters | char[40] | From the MAC address |
| `USER_NAME` | User name | Up to 39 characters | char[40] | Empty |
| `SECRET` | Password | Up to 63 characters, never shown again | char[64] | Empty |
| `BASE_TOPIC` | Base topic | Up to 39 characters | char[40] | dcn/ and the serial number, to confirm |
| `QOS` | Delivery (QoS) | 0, 1 | list value, uint8_t | 1 |
| `KEEP_ALIVE_S` | Keep alive | 10 to 3600 s | uint16_t | 60 s |
| `PUBLISH_INTERVAL_S` | Publish every | 1 to 3600 s | uint16_t | 5 s |
| `CLEAN_SESSION` | Clean session | On, off | bool | On |
| `RETAIN` | Broker keeps the last message (retain) | On, off | bool | Off |
| `VERIFY_SERVER` | Check the broker's certificate | On, off | bool | Off |
| `ONLINE_STATE` | Tell the broker ONLINE and OFFLINE | On, off. Topic status, retained, OFFLINE as last will | bool | On |
| `TIMEOUT_MS` | Time limit | 1000 to 60000 ms | uint16_t | 10000 ms |
| `BUFFER_BYTES` | Message buffer | 1024 to 16384 bytes, for sending and for receiving. A longer message goes in parts | uint16_t | 2048 bytes |
| `WS_PATH` | WebSocket path | Begins with /, up to 39 characters. Only WebSocket | char[40] | /mqtt |
| `TEST` | Test connection | Button | POST /api/v1/mqtt/test | None |

## /api/v1/http

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `SERVER_URL` | Server address | Up to 159 characters. Empty: nothing is sent | char[160] | Empty |
| `METHOD` | Method | POST, PUT | list value, uint8_t | POST |
| `AUTH_TYPE` | Sign in with | Nothing, user name and password, token | list value, uint8_t | Nothing |
| `USER_NAME` | User name | Up to 39 characters | char[40] | Empty |
| `SECRET` | Password or token | Up to 255 characters, never shown again | char[256] | Empty |
| `TIMEOUT_MS` | Time limit | 1000 to 60000 ms | uint16_t | 10000 ms |
| `SYNC_INTERVAL_S` | Send every | 5 to 86400 s | uint32_t | 60 s |
| `MAX_RETRY` | Tries | 0 to 10 | uint8_t | 3 |
| `VERIFY_SERVER` | Check the server's certificate | On, off | bool | On |
| `KEEP_ALIVE` | Keep the connection open between two messages | On, off | bool | Off |
| `HEADER_BYTES` | Longest header | 512 to 4096 bytes, address and login are in it | uint16_t | 1024 bytes |
| `TEST` | Test connection | Button | POST /api/v1/http/test | None |

## /api/v1/web-server

Methods: GET, PUT, DELETE. The web server starts again after each change.

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `HTTPS_PORT` | HTTPS port | 1 to 65535 | uint16_t | 443 |
| `HTTP_REDIRECT` | Send browsers from http to https | On, off | bool | Off |
| `HTTP_PORT` | HTTP port | 1 to 65535, not the same as HTTPS_PORT | uint16_t | 80 |
| `WAIT_S` | Time limit of a request | 5 to 60 s | uint8_t | 10 s |
| `CLIENT_CHECK` | Only clients with a certificate | On, off. Needs CLIENT_CA. Goes off by itself when no such client connects within 5 minutes after the change | bool | Off |
| `KEEP_ALIVE` | Keep alive: ask silent clients whether they are still there | On, off | bool | On |
| `KEEP_ALIVE_S` | Ask after | 5 to 600 s | uint16_t | 30 s |

STATE has CONNECTIONS, CONNECTIONS_MAX and HEADER_MAX_BYTES. The longest header is fixed in sdkconfig.defaults. How long a login lasts is IDLE_LOGOUT_MIN in `/roles`.

## /api/v1/cloud-server

Methods: GET, PUT, DELETE. Only for the master admin. Messages: CLOUD_SERVER.md.

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Cloud server | On, off | bool | Off |
| `PROTOCOL` | Protocol | HTTPS, MQTTS | list value, uint8_t | HTTPS |
| `SERVER_URL` | Server address | Up to 159 characters. HTTPS: name and path, MQTTS: only the name | char[160] | Empty |
| `PORT` | Port | 1 to 65535 | uint16_t | 443 |
| `CLIENT_ID` | Client ID | The customer, up to 39 characters. Needed when it is on | char[40] | Empty |
| `CLOUD_DEVICE_ID` | Node ID | Up to 39 characters, different for each DCN | char[40] | DCN_ and the MAC address |
| `USER_NAME` | User name | Up to 39 characters. Empty: SECRET is sent as a token (Bearer) | char[40] | Empty |
| `SECRET` | Password or token | Up to 255 characters, never shown again | char[256] | Empty |
| `BASE_TOPIC` | Base topic | Up to 39 characters, only MQTTS | char[40] | dcn |
| `SYNC_INTERVAL_S` | Send the state of the DCN every | 5 to 86400 s | uint32_t | 60 s |
| `TIMEOUT_MS` | Time limit | 1000 to 60000 ms | uint16_t | 10000 ms |
| `MAX_RETRY` | Tries | 0 to 10 | uint8_t | 3 |
| `VERIFY_SERVER` | Check the server's certificate | On, off. Off: only the name is not checked | bool | On |
| `KEEP_ALIVE_S` | Keep alive | 10 to 3600 s. HTTPS: the connection stays open this long after a message | uint16_t | 60 s |
| `REMOTE_USER` | User for remote access | User ID of an active user of this DCN. Requests of the server get the rights of this user. Empty: none | char[16] | Empty |
| `TEST` | Test connection | Button | POST /api/v1/cloud-server/test | None |

## /api/v1/certificates

Methods: GET, POST, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `DCN_CERT`, `DCN_KEY` | Certificate of this DCN and its private key, for its web pages, MQTT and HTTP | PEM text, both together. The key is never shown again | File in SPIFFS, part `certs` | Made by the device, different for each one |
| `DCN_CA` | Certificate of the authority above DCN_CERT, sent together with it. Optional | PEM text. It must have signed DCN_CERT | File in SPIFFS, part `certs` | Empty |
| `CLIENT_CA` | Certificate for client verification: checks the MQTT broker, the HTTP server, and with CLIENT_CHECK the browsers | PEM text | File in SPIFFS, part `certs` | Empty: the well-known public authorities |
| `CLOUD_CA` | Certificate that checks the cloud server | PEM text | File in SPIFFS, part `certs` | Empty: the well-known public authorities |

## /api/v1/branding

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `COMPANY_NAME` | Company name | Text, up to 39 | char[40] | Empty |
| `PRODUCT_NAME` | Product name | Text, up to 39 | char[40] | ESP32 DCN |
| `LOGO` | Logo | PNG, JPEG or WebP, up to 100 KB | GET, POST, DELETE /api/v1/branding/logo | Neutral logo |
| `LOGO_DARK` | Second logo for dark mode | PNG, JPEG or WebP, up to 100 KB | GET, POST, DELETE /api/v1/branding/logo-dark | Same logo |
| `HEADER_TEXT` | Header text | Text, up to 59 | char[60] | Product name |
| `FOOTER_TEXT` | Footer text (bottom bar) | Text, up to 79 | char[80] | Company name |
| `HEADER_COLOUR` | Header colour | Colour as #RRGGBB | char[8] | Neutral |
| `ACCENT_COLOUR` | Accent colour | Colour as #RRGGBB | char[8] | Blue |
| `DEFAULT_THEME` | Default theme | Light, dark, same as the computer | list value, uint8_t | Same as the computer |
| `SUPPORT_PHONE`, `SUPPORT_EMAIL` | Support phone and email | Phone 15, email 39 characters | char[16], char[40] | Empty |

## /api/v1/report-settings

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `LOGO` | Logo | None, same as on the pages, own | list value, uint8_t | Same as on the pages |
| `LOGO_PLACE` | Place of the logo | Left, right | list value, uint8_t | Left |
| `HEADER_NAME` | Company or site name | Text, up to 59 | char[60] | Empty: company name of the branding |
| `HEADER_LINE_1` | First line below it | Text, up to 79 | char[80] | Empty: header text of the branding |
| `HEADER_LINE_2` | Second line below it | Text, up to 79 | char[80] | Empty |
| `COLOUR` | Colour of headings and tables | Colour as #RRGGBB | char[8] | #1F4E9E |
| `SHOW_DEVICE` | Show the name of this device | On, off | bool | On |
| `FOOTER_TEXT` | Footer text | Text, up to 99 | char[100] | Empty: footer text of the branding |
| `SHOW_USER` | Show who made the report | On, off | bool | On |
| `SHOW_PAGE_NUMBERS` | Show page numbers | On, off | bool | On |
| `SIGNATURES` | Places to sign, such as Prepared by | 3 texts, up to 31 | char[3][32] | Empty |

`ENERGY_PRICE` 0 to 10000 with 2 decimals, price of one kWh, default 0 (no cost is shown). `CURRENCY` up to 7 characters, default INR.

The picture of `OWN`: PNG, JPEG or WebP, up to 100 KB, GET, POST, DELETE /api/v1/report-settings/logo.

## /api/v1/users

Methods: GET, POST, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `USER_ID` | User ID | Up to 15 characters, fixed after it is made | char[16] | Empty |
| `USER_NAME` | Name | Up to 25 characters | char[26] | Empty |
| `USER_DESIGNATION` | Designation | Up to 25 characters | char[26] | Empty |
| `USER_ROLE` | Role | From the role list | uint8_t, number of the role | Lowest role |
| `USER_PASSWORD` | Password | 8 to 32 characters, kept only as a hash | uint8_t salt[16], hash[32] | Empty |
| `USER_ACTIVE` | User active or disabled | On, off | bool | Active |
| `EXTRA_PERMISSIONS` | Extra permissions for one user | View, control, configure for each module | bit table | None |

## /api/v1/roles

Methods: GET, POST, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ROLE_NAME` | Role name | Text, up to 23 | char[24] | Master admin, Admin, Operator, Viewer, User |
| `PERMISSIONS` | Permissions of each role | View, control, configure for each module | bit table | By role |
| `IDLE_LOGOUT_MIN` | Log out when not used for | 1 to 1440 min | uint16_t | 30 min |
| `MAX_WRONG_LOGINS` | Lock after wrong logins | 3 to 10 tries | uint8_t | 5 |
| `MIN_PASSWORD_LEN` | Shortest password | 8 to 32 characters | uint8_t | 8 |

## /api/v1/activity-log

Methods: GET, PUT

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `FROM`, `TO`, `TYPE` | Show by date and type | From, to, type | GET, filter in the address | All |
| `DOWNLOAD` | Download as PDF and Excel | Button | Made on the web page | None |
| `LOG_SIZE_MB` | Space for the log | 1 to 50 MB for each of the two files, kept on the SD card | uint8_t | 1 MB |

## /api/v1/debug

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ENABLED` | Debug on or off | On, off | bool | Off |
| `LEVEL` | Message level | Error, warning, info, debug, verbose | list value, uint8_t | Info |
| `TCA_DEBUG` | TCA | On, off. Inputs and interrupts of the TCA9555 | bool | Off |
| `UART_DEBUG` | UART | On, off. Bytes of the serial ports | bool | On |
| `MODBUS_DEBUG` | MODBUS | On, off. Each request and answer | bool | Off |
| `HTTP_SERVER_DEBUG` | Web server messages | On, off | bool | On |
| `MQTT_DEBUG` | MQTT messages | On, off | bool | Off |
| `REPORT_DEBUG` | Report messages | On, off | bool | On |
| `HEAP_DEBUG` | Memory messages | On, off | bool | On |
| `SYSTEM_DEBUG` | System messages | On, off | bool | Off |
| `WDT_DEBUG`, `MDNS_DEBUG`, `PROFILE_DEBUG`, `SOFT_ALARM_DEBUG`, `DATE_TIME_DEBUG` | Watchdog, mDNS, profile, alarm and clock messages | On, off for each | bool | Off |
| `FILTER` | Filter by port, level or text, and save to file | Filter | GET /api/v1/debug/lines | All |

## /api/v1/update

Methods: GET, POST

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `FIRMWARE` | Update firmware from a file | File | POST /api/v1/update/firmware | None |
| `WEB_UI` | Update web pages from a file | storage.bin | POST /api/v1/update/web | None |
| `SERVER_URL` | Address of the update file | Up to 159 characters, https only | char[160] | Empty |
| `AUTO_SEARCH` | Search by itself | On, off. It never installs by itself | bool | On, TODO: CONFIRM |
| `SEARCH_HOURS` | Search every | 1 to 168 h | uint8_t | 24 h |
| `UPDATE_CA` | Certificate that checks the server | PEM text, POST /api/v1/update/certificate | File in SPIFFS, part `certs` | Empty: the well-known public authorities |

## /api/v1/alarms

Methods: GET, PUT, DELETE

| JSON name | Setting | Limits or choices | Type in C | Default |
|---|---|---|---|---|
| `ALARM_CONNECTION` | Alarm on lost connection or device | On, off | bool | On |
| `ALARM_STORAGE` | Alarm on SD card or low memory | On, off | bool | On |
| `SMS_NUMBERS` | Send alarms by SMS (GSM) | Up to 5 phone numbers of 15 characters | char[5][16] | Off |
| `EMAIL_ADDRESSES` | Send alarms by email | Up to 5 addresses of 63 characters | char[5][64] | Off |

`HOOTER`: NONE, C15 or C16, the output for the hooter. `HOOTER_BUTTON`: the same choice for a real feedback button to ground. Both NONE at first.

Needed for email, not in the checklist: `SMTP_HOST` char[80], `SMTP_PORT` 1 to 65535 (587), `SMTP_USER` char[64], `SMTP_SECRET` char[64], `SMTP_FROM` char[64]. All empty by default.

## /api/v1/water

Methods: GET, PUT, DELETE. Only the master admin at first. What each setting does: WATER.md. All except the first two, REMOTE_TIME_S and MOTOR_METERS work after a restart.

| JSON name | Setting | Limits or choices | Default |
|---|---|---|---|
| `MOTORS_ENABLED` | Motors may run | On, off | Off |
| `REMOTE_ENABLED` | The web page may set the selector and switch the motors, also with the panel at OFF | On, off | Off |
| `SOURCE` | What decides | FLOAT_ONLY, ULTRASONIC_ONLY, COMBINED | FLOAT_ONLY |
| `SENSOR_COUNT`, `MOTOR_COUNT` | Fitted sensors, motors | 2 to 4, 1 to 3 | 4, 3 |
| `EXPANDER_ADDRESS` | I2C address of the TCA9555 | 32 to 39 | 32 |
| `SENSOR_PINS`, `RELAY_PINS`, `SWITCH_PINS` | Pins C1 to C16 | 0 to 16, 0: not used | 1-4, 9-11, 6-8 |
| `SELECTOR_MANUAL_PIN`, `SELECTOR_AUTO_PIN`, `ALARM_PIN` | Pins C1 to C16 | 1 to 16 | 5, 16, 15 |
| `SENSOR_LEVELS` | Height of each sensor | 0.01 to 30 ft, rising | 2, 3, 4, 5 |
| `ON_SENSORS` | Sensor that starts the motor | 2 to 4 | 2, 3, 4 |
| `OFF_LEVELS` | Level that stops the motor | 0.01 to 30 ft | 3, 3.5, 4.5 |
| `INPUT_ACTIVE_LOW`, `RELAY_ACTIVE_LOW`, `ALARM_ACTIVE_LOW` | On is level 0 | On, off | On |
| `HARDWIRED_MANUAL` | The switches work without this device | On, off | Off |
| `HIGH_LEVEL`, `CRITICAL_LEVEL`, `MAX_LEVEL` | Limits | 0.01 to 30 ft | 6, 7, 8 |
| `MISMATCH_LEVEL` | Allowed difference of both levels | 0 to 30 ft | 0.35 |
| `MIN_OFF_S`, `START_GAP_S` | Pause after a stop, time between two starts | 1 to 3600 s, 1 to 600 s | 60, 10 |
| `REMOTE_TIME_S` | A web order ends after | 10 to 3600 s | 300 |
| `LEVEL_FROM` | Where the level comes from | ULTRASONIC, DEVICE | ULTRASONIC |
| `LEVEL_DEVICE`, `LEVEL_POINT`, `LEVEL_TIMEOUT_S` | Device, its value, oldest age | 0 to 32, name, 2 to 600 s | 0, empty, 3 |
| `TRIG_PIN`, `ECHO_PIN` | Pins of the ultrasonic sensor | GPIO, -1: not set | -1 |
| `SENSOR_HEIGHT` | Height of the ultrasonic sensor | 0.01 to 30 ft | 9 |
| `SAMPLE_COUNT`, `MIN_VALID_SAMPLES`, `OUTLIER_CM`, `SOUND_SPEED` | Filter | 3 to 15, 2 to 15, 1 to 50 cm, 300 to 380 m/s | 5, 3, 5, 343 |
| `MOTOR_METERS` | Energy meter of each motor, for the pages | 3 numbers of devices, 0: none | 0, 0, 0 |
| `GATE_PIN`, `HEARTBEAT_PIN`, `SAFETY_PIN` | Safety chain | GPIO, -1: not set, then no motor runs | -1 |

## Fixed in the code

These values have no page and no address. Change the value in the line of the table and build again. Without `.FIXED = true` a line is a normal setting again.

| Values | Place | Now |
|---|---|---|
| `DEVICE_DATA_SCAN_RATE`, `DEVICE_STORAGE_COUNT`, `SAMPLE_LIFE_TIME` | LOGGING_FIELDS in SETTINGS_TOPICS.c | 800 ms, 5000, empty |
| `GSM_BAUD_RATE` and the four pins of the GSM module | GSM_FIELDS in SETTINGS_TOPICS.c, pins in BOARD_CONFIG.h | 115200 |
| `LORA_CONNECTION`, `LORA_BAUD_RATE` | LORA_FIELDS in SETTINGS_TOPICS.c | SPI, 9600 |
| `LORA_KEY` | Own file main/LORA_KEY.h with `#define LORA_KEY_TEXT "32 characters, 0 to 9 and A to F"`. It is not part of the project, never share it | No file: LoRa cannot be switched on |
| Pins C1 to C16 of the TCA9555 | IO_DEFAULTS in SETTINGS_TOPICS.c, one line for each pin | All off, TODO: CONFIRM |
| Display | DISPLAY_FIELDS and DISPLAY_DEFAULTS in SETTINGS_TOPICS.c | None, TODO: CONFIRM |
| What is saved and sent (log groups) | GROUPS in DATA_LOG.c | One group ALL: all values, SD card, MQTT, HTTP and cloud |
| `ALARM_WATER` | ALARMS_FIELDS in SETTINGS_TOPICS.c | On |
| `RS485_PORT_COUNT` | BOARD_CONFIG.h | 1 |

## Modules for permissions

DEVICE, LOGGING, CLOCK, WIFI, RS232, DASHBOARD, MQTT, BRANDING, USERS, ROLES, ACTIVITY_LOG, DEBUG, UPDATE, ALARMS, FILES, DEVICES (Home), TEMPLATES, WATER, BACKUP, BATCHES, ENERGY, PID, REPORT, CONFIGURATION (DCN configuration), ETHERNET, GSM, LORA, COMMUNICATION (Connection choice), RS485, HTTP, CERTIFICATES, CLOUD_SERVER, REPORT_HEADER, PORT_TEST. Each page has its own. Each has VIEW, CONTROL and CONFIGURE, as far as the page needs them, see RIGHTS_MOST in USERS_CONFIGURATION.c.

| Page | Master admin | Operator | Admin | User | Viewer |
|---|---|---|---|---|---|
| Home (slaves) | commands | commands | commands | commands | look |
| Energy, Report | look | look | look | look | look |
| Batches | change | change | change | look | look |
| DCN dashboard | look | look | look | - | look |
| WiFi, Ethernet, Device, Clock, Update | change | change | change | - | look |
| RS232, RS485, Backup | change | change | change | - | - |
| Users | all | admin, user, viewer | user, viewer | - | look |
| Activity log | change | look | look | - | look |
| Alarms | change | test | test | look | look |
| Debug, Port test | change | change | - | - | - |
| All others | change | - | - | - | - |

These are the standard roles. The master admin can give every page to every role at Roles and login. TODO: CONFIRM the pages of the role User.

## Addresses with no settings page

| Address | Methods | Use |
|---|---|---|
| `/api/v1/login`, `/refresh`, `/logout`, `/me` | POST, GET for me | Login and own permissions |
| `/api/v1/setup` | GET, POST | First start only, until an admin exists |
| `/api/v1/about` | GET | Version, serial number, memory, uptime |
| `/api/v1/wifi/scan` | POST, GET | Look for networks |
| `/api/v1/files` | GET, DELETE | Files on the SD card |
| `/api/v1/jobs/<number>` | GET | Result of a started job |
| `/api/v1/live-ticket` | POST | One-time ticket for live data |
