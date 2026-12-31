# API of the ESP32 DCN base project

All addresses start with `/api/v1` and use HTTPS. Names and limits of the settings are in SETTINGS.md.

## Login

Send `Authorization: Bearer <ACCESS_TOKEN>`. A browser request is only accepted from the device's own address.
After too many wrong passwords (MAX_WRONG_LOGINS) the user must wait 60 seconds from that address, and longer each time, up to 15 minutes.

## Answers

Good: `{"STATUS":"OK","MESSAGE":"SAVED","SAVED":true,"RESTART":false,"DATA":{...}}`. Some pages add STATE with live values.

Error: `{"STATUS":"ERROR","ERROR":{"CODE":"INVALID_VALUE","PLACE":"MQTT","FIELD":"PORT","REASON":"...","ALLOWED":"..."}}`

| Status | CODE |
|---|---|
| 400 | INVALID_REQUEST or INVALID_VALUE |
| 401 | NO_LOGIN |
| 403 | NOT_ALLOWED |
| 404 | NOT_FOUND |
| 405 | METHOD_NOT_ALLOWED |
| 409 | CONFLICT |
| 413 | TOO_LARGE, the limit is 12 KB, files are not limited by this |
| 429 | TOO_MANY_TRIES |
| 500 | INTERNAL_ERROR |
| 501 | NOT_FITTED |
| 503 | NO_MEMORY, or the SD card cannot be read |

Long tasks answer 202 with `DATA: {"JOB": 1, "ADDRESS": "/api/v1/jobs/1"}`.

## Settings pages

GET shows the values. `?SCHEMA=1` shows name, type, limits, choices, unit and default of each field. DECIMALS is the number of decimals, and LIST the number of values of a list, so a page can build its form from it. `?DEFAULTS=1` shows the defaults. PUT changes only the sent fields. DELETE goes back to the defaults. A secret is only shown as `<NAME>_SET`.

## Rights

Each page has a module of its own, and each role has VIEW, CONTROL and CONFIGURE for it. `?SCHEMA=1` of `/roles` and `/users` has in MOST the rights that a page has at all. A right that a page does not have is refused (403). The master admin can give every page to every role. GET needs VIEW. A change needs CONFIGURE, if the table does not name another right. Factory reset and the roles in a backup stay with the master admin.

The order of the standard roles is master admin, operator, admin, user, viewer. The master admin makes and changes all users. Everybody else with USERS CONTROL makes and changes only users of a lower role: the operator admins, users and viewers, the admin users and viewers. An own role counts as low as its rights: nobody can give rights that they do not have. `/users?SCHEMA=1` has in ROLES the roles that the signed-in user may give, and each user in `/users` has MAY_CHANGE.

## Addresses

| Address | Methods | Module | What |
|---|---|---|---|
| `/setup` | GET, POST | no login | GET: NEEDED. POST once: SETUP_CODE, USER_ID, USER_NAME, USER_PASSWORD makes the first master admin |
| `/login` | POST | no login | USER_ID, USER_PASSWORD. Answer: ACCESS_TOKEN, REFRESH_TOKEN, EXPIRES_IN, USER with PERMISSIONS |
| `/refresh` | POST | refresh token | New tokens. The old refresh token stops working |
| `/logout` | POST | login | Both tokens stop working |
| `/me` | GET, PUT | login | Own user. PUT: OLD_PASSWORD, USER_PASSWORD |
| `/live-ticket` | POST | login | TICKET for one connection, valid for a short time |
| `/live` | WebSocket | DEVICES, VIEW | `?TICKET=`. Sends `{"EVENT":"DEVICES","ITEMS":[...],"BATCH_CHANGES":n}` as in `/devices/live`. Another number in BATCH_CHANGES means: read `/batches` again. The web pages open it only on Home. Without a valid ticket the connection is closed at once |
| `/users` | GET, POST, PUT, DELETE | USERS | PUT and DELETE with `?USER_ID=` |
| `/roles` | GET, POST, PUT, DELETE | ROLES | PUT and DELETE with `?ROLE=` (number). PUT without it changes the login settings, DELETE `?DEFAULTS=1` resets them |
| `/device` | GET, PUT, DELETE | DEVICE | Settings, see SETTINGS.md |
| `/water` | GET, PUT, DELETE | WATER | Settings, see SETTINGS.md and WATER.md |
| `/logging` | GET, PUT, DELETE | LOGGING | Settings, see SETTINGS.md |
| `/clock` | GET, PUT, DELETE | CLOCK | Settings, see SETTINGS.md |
| `/wifi` | GET, PUT, DELETE | WIFI | Settings, see SETTINGS.md |
| `/ethernet` | GET, PUT, DELETE | ETHERNET | Settings, see SETTINGS.md |
| `/communication` | GET, PUT, DELETE | COMMUNICATION | Settings, see SETTINGS.md |
| `/gsm` | GET, PUT, DELETE | GSM | Settings, see SETTINGS.md |
| `/gsm/state` | GET | GSM | Module, SIM card, operator, signal in dBm (null: not known), number of SMS |
| `/gsm/sms` | POST | GSM | Starts a job. `{"NUMBER":"+919812345678","TEXT":"..."}`, 1 to 160 English characters |
| `/lora` | GET, PUT, DELETE | LORA | Settings, see SETTINGS.md |
| `/rs232` | GET, PUT, DELETE | RS232 | Settings, see SETTINGS.md |
| `/rs485/1 to /rs485/4` | GET, PUT, DELETE | RS485 | Settings, see SETTINGS.md |
| `/mqtt` | GET, PUT, DELETE | MQTT | Settings, see SETTINGS.md |
| `/http` | GET, PUT, DELETE | HTTP | Local server of the DCN, see SETTINGS.md. It works when SERVER_URL is not empty |
| `/web-server` | GET, PUT, DELETE | HTTP | Ports, time limit and keep alive of the web server of this device, CLIENT_CHECK. STATE has the open connections. It starts again after a change |
| `/cloud-server` | GET, PUT, DELETE | CLOUD_SERVER | Cloud server, see SETTINGS.md. STATE has STATUS, LAST_SYNC, LAST_ERROR. The server can use the addresses of this list, see CLOUD_SERVER.md |
| `/debug` | GET, PUT, DELETE | DEBUG | Settings, see SETTINGS.md |
| `/alarms` | GET, PUT, DELETE | ALARMS | Settings, see SETTINGS.md. STATE has the alarms, SMS, EMAIL and WAITING |
| `/alarms/test` | POST | ALARMS | `{"WAY":"EMAIL"}` or `"SMS"`. Answer 202 with a job. Right CONTROL |
| `/device/backup` | GET, POST | BACKUP | The settings that the user may see as one file, and back again those that the user may change. Roles only for the master admin |
| `/device/factory-reset` | POST | Master admin | See Backup and factory reset |
| `/branding` | GET, PUT, DELETE | BRANDING | Settings. GET works without login, the login page needs it. STATE has LOGO_SET, LOGO_DARK_SET and a number that changes with the picture |
| `/branding/logo`, `/branding/logo-dark` | GET, POST, DELETE | BRANDING | The picture as the body: PNG, JPEG or WebP, up to 100 KB. GET works without login |
| `/report-settings` | GET, PUT, DELETE | login, change: REPORT_HEADER | Header, footer and look of the PDF reports, see SETTINGS.md. STATE as in `/branding`, with REPORT_LOGO_SET and REPORT_LOGO_NUMBER |
| `/report-settings/logo` | GET, POST, DELETE | login, change: REPORT_HEADER | The logo of the reports only, up to 100 KB |
| `/device/restart` | POST | DEVICE, CONTROL | Restarts the device |
| `/clock/set` | POST | CLOCK, CONTROL | `{"DATE_TIME":"2026-12-31T23:59:00"}` |
| `/wifi/scan` | GET, POST | NETWORK, CONTROL | POST starts a job, GET gives the last result. SECURITY is a choice of WIFI_SECURITY, or OTHER |
| `/certificates` | GET, POST, DELETE | CERTIFICATES | POST `{"DCN_CERT":"PEM text","DCN_KEY":"PEM text"}`, both together, or `{"CLIENT_CA":"PEM text"}`, `{"DCN_CA":...}`, `{"CLOUD_CA":...}`. A new DCN_CERT deletes the old DCN_CA. Without CLIENT_CA the CLIENT_CHECK goes off. DELETE `?NAME=DCN_CERT` goes back to the certificate that the device made, `?NAME=CLIENT_CA` to the public authorities. GET shows no text, only SET, SELF_MADE, SUBJECT and EXPIRES |
| `/certificates/new-dcn` | POST | CERTIFICATES | The device makes a new certificate for itself. An uploaded one is deleted |
| `/mqtt/test` | POST | MQTT | Starts a job. It connects once with the saved settings and gives the reason if it fails |
| `/http/test` | POST | HTTP | Starts a job. It sends one test message with the saved settings |
| `/cloud-server/test` | POST | CLOUD_SERVER | Starts a job. It sends the live data once with the saved settings, also while it is off |
| `/modbus/read` | POST | PORT_TEST, CONTROL | Starts a job. `{"PORT":"RS485_1","SLAVE":1,"FUNCTION":3,"ADDRESS":0,"COUNT":10}`, or `"REGISTER":40001` in place of FUNCTION and ADDRESS |
| `/modbus/write` | POST | PORT_TEST, CONTROL | Starts a job. `{"PORT":"RS485_1","SLAVE":1,"FUNCTION":16,"ADDRESS":0,"VALUES":[1,2]}`. Functions 5, 6, 15, 16. Slave 0 means all |
| `/serial/send` | POST | PORT_TEST, CONTROL | Starts a job. `{"PORT":"RS232","TEXT":"HELLO"}` or `"HEX":"01 03"`. The answer comes back as HEX and TEXT |
| `/about` | GET | login | Version, memory, MAC address, uptime, DEVICE_NAME, DATE_TIME, OPERATION and OPERATION_LABEL: the type of operation, TOGETHER: slaves of the other joint types work too, OPERATIONS: the kinds of devices that work now, and BAR for the top bar: NETWORK, SIGNAL_PERCENT, MQTT, ALARMS, BATCHES (how many run), UPDATE (a newer version, else empty) |
| `/system-status` | GET | DASHBOARD, VIEW | The device itself, for the Dashboard: CPU, CHIP_TEMPERATURE, TASKS, MEMORY, PARTS (`{ID, STATE, TEXT}` with STATE GOOD, WARN, BAD, OFF, MISSING), REQUESTS, errors and stored messages. Nothing of a slave |
| `/activity-log` | GET, PUT, DELETE | ACTIVITY_LOG | GET with LIMIT, OFFSET, TYPE, FROM, TO, SOURCE (CARD, FILE, OLD). PUT and DELETE change only LOG_SIZE_MB, they do not delete the log |
| `/debug/lines` | GET | DEBUG | `?AFTER=` number of the last line, PORT (LOG for the log only), LEVEL, TEXT |
| `/debug/file` | GET | DEBUG | The same lines as a text file, same filters |
| `/files` | GET, DELETE | FILES | DELETE of a file or a folder with all in it needs CONFIGURE and answers with a job. SD card. `?PATH=`, LIMIT (at most 50), OFFSET. Without PATH the whole card |
| `/files/page` | GET | FILES | Whole lines of a CSV file: `?PATH=`, SIZE (512 to 8192 bytes), and FROM or BEFORE as a place in the file in bytes. Without both: the end of the file. The headers X-Page-From, X-Page-To and X-File-Size give the places for the next request |
| `/files/download` | GET | FILES | `?PATH=`, `&VIEW=1` shows it in the browser |
| `/jobs, /jobs/<number>` | GET, DELETE | login | State and result of a long task. DELETE cancels it |
| `/update` | GET | UPDATE | Running version, CONFIRMED, PROJECT, WEB_SIZE and state |
| `/update/firmware, /update/web` | POST | UPDATE | The file as the body, header X-File-SHA256 |
| `/update/settings` | GET, PUT, DELETE | UPDATE | SERVER_URL, AUTO_SEARCH, SEARCH_HOURS, see SETTINGS.md |
| `/update/search` | POST | UPDATE, CONTROL | Starts a job. Asks the server for a newer version now. The result is in SEARCH of `/update` |
| `/update/install` | POST | UPDATE | Starts a job. Loads and installs the newer version, then the device restarts |
| `/update/certificate`, `/cloud-server/certificate` | GET, POST, DELETE | UPDATE, CLOUD_SERVER | `{"UPDATE_CA":"PEM text"}` or `{"CLOUD_CA":"PEM text"}`: checks that server. DELETE `?NAME=` |
| `/slave-communication` | GET, PUT, DELETE | CONFIGURATION | Communication error block, see SETTINGS.md |
| `/devices/comm-reset` | POST | DEVICES, CONTROL | `{"DEVICE":1}`. Sets the error count of a blocked slave to 0 and reads it at once. 409 when it is not blocked |

## State of clock and network

`GET /clock` has in STATE:

| Name | Meaning |
|---|---|
| `DATE_TIME` | Local time, or `TIME NOT SET` |
| `UNIX_TIME` | Seconds. Only right when TIME_VALID is true |
| `TIME_VALID` | false until the time came from the clock chip, the internet or by hand |
| `SOURCE` | `NONE`, `CLOCK CHIP`, `INTERNET` or `BY HAND` |
| `CLOCK_CHIP` | true when the clock chip answers |
| `LAST_INTERNET_TIME` | Seconds of the last internet time, or null |

`GET /ethernet` has in STATE: `FITTED`, `RUNNING`, `LINK_UP`, `CONNECTED`, `IP_ADDRESS`, `STATUS`.

`GET /rs232` and `GET /rs485/1` to `/rs485/4` have in STATE: `FITTED`, `STATUS` (`RUNNING`, `OFF`, `NOT FITTED`, `NOT STARTED`, `PIN USED BY ANOTHER PART`), `TX_COUNT`, `RX_COUNT`, `ERROR_COUNT`, `LAST_RX`.

## Automatic choice and stored data

`GET /communication` has in STATE: `ACTIVE` (NONE, ETHERNET, WIFI, GSM or LORA), `LINKS` with the state of each way (`TYPE`, `CONNECTED`: messages go this way,
`STATUS`, `NETWORK`: there is a network, and `SIGNAL_DBM` and `SIGNAL_PERCENT` when a WiFi or GSM signal is known), and
`STORED_MQTT` and `STORED_HTTP`: `STATUS` (EMPTY, WAITING TO BE SENT, NO SD CARD), `BYTES` that wait, and `KEPT`, `SENT`, `LOST` since the
start. `GET /mqtt` has `OVER`, the way MQTT uses now.

Messages from the SD card have `"stored":true`. `"time_valid":false` means that the clock was not set, then `time` counts from the
start of the device. After a power cut some messages may come twice.

## SD card and files

GET `/files` answers PATH, ITEMS (NAME, TYPE FOLDER or FILE, SIZE, MODIFIED), TOTAL and CARD (STATUS, TOTAL_MB, FREE_MB, DELETED_FILES). STATUS is MISSING, NOT_READABLE, READY or FULL.
GET `/files/page` answers plain CSV lines. One request is one short read, wherever it is in the file, so a long file costs no more than a short one.
The activity log and the stored messages cannot be deleted here (403). A path with `/.`, `//` or a backslash is refused.

## Backup and factory reset

- GET `/device/backup` has BACKUP, FORMAT, FIRMWARE_VERSION, DEVICE_NAME, DATE_TIME, SETTINGS and ROLES. Passwords, keys and users are not in it.
- POST `/device/backup` with the same text answers RESTORED (number of topics), NOT_RESTORED (TOPIC and REASON) and IGNORED. A topic with an error is left out, the others are saved. The serial number is never taken over.
- POST `/device/factory-reset` with `{}` gives a CONFIRM_CODE for 60 s. Then POST `{"CONFIRM_CODE":"...","USER_PASSWORD":"..."}`. The device restarts, and the setup code makes a new first admin.

## Templates, devices and measured values

A template says what a kind of device can do. A device is one real slave with its port, address and template.

| Address | Method | What | Right |
|---|---|---|---|
| `/templates` | GET, POST | Short list and CHOICES, new template | TEMPLATES |
| `/templates/<ID>` | GET, PUT, DELETE | One template. 409 while a device uses it, or for a ready one | TEMPLATES |
| `/devices` | GET, POST | All devices with their state, new device | DEVICES |
| `/devices/<number>` | GET, PUT, DELETE | One device. PUT replaces it. `TYPE` is the type of operation it belongs to, empty: every type. `IN_USE: false`: it is saved and waits, because another system works. Energy meter, PID, sensors and Modbus work together, also beside the water controller, see TOGETHER and WITH_OTHERS in `/setup-menu` | DEVICES |
| `/setup-menu` | GET | The types of operation: `{OPERATION, ITEMS:[{ID, LABEL, NOTE, GROUP, WORKS, TOGETHER, WITH_OTHERS, ERROR}]}`. GROUP: the type under which the page shows it. TOGETHER: slaves of all such types work at the same time. WITH_OTHERS: this type is a system of its own, and the slaves with TOGETHER work beside it (water controller). ERROR: the file of this type has a mistake | DEVICES, view |
| `/setup-menu/<ID>` | GET | The steps and options of one type, see SETUP_CHOICES.md | DEVICES, view |
| `/setup-menu`, `/setup-menu/<ID>` | POST; PUT, DELETE | Own slave types, in the same form as the files. `OWN: true` in the list. ID up to 15 characters, at most 32 types. 409 for a type of the web pages, or while a slave has it | TEMPLATES, change |
| `/logic?DEVICE=` | GET | The running logic programs: `{DEVICE, SLOT, NAME, TEMPLATE, STATE (RUN, STOP, ERROR), ERROR, CYCLE_MS, LONGEST_US, CYCLES, LATE}`. With DEVICE also `RUNGS` (such as `"1:011"`: the rung is on, then each contact) and `TAGS` with VALUE, ON, BLOCKED | TEMPLATES, view |
| `/logic/hardware` | GET | Pins and analog channels for programs with who uses them, the limits, and the room in the template storage | TEMPLATES, view |
| `/io-pins/state` | GET | `{RUNNING, WATER_USES_PINS, PINS:[{PIN, NAME, OUTPUT, ON, TRIGGER, COUNT, LAST_EDGE_S}]}` | DEVICES, view |
| `/io-pins/output` | POST | `{PIN, ON}` switches an output | DEVICES, control |
| `/devices/live?DEVICE=` | GET | Present values of one or all devices. CATEGORY is the kind of device. `BOOL: true` marks a value that is on or off | DEVICES, view |
| `/devices/command` | POST | Job: `{DEVICE, POINT, VALUE}` or `{DEVICE, COMMAND}` | DEVICES, control |
| `/pid/profiles` | GET, POST | Profiles with ramps and hold times, up to 8 (ESP32 4 MB: 2) | DEVICES |
| `/pid/profiles/<number>` | PUT, DELETE | One profile. Refused while it runs | DEVICES |
| `/water/state` | GET | Water controller: mode, STATUS, level, sensors, motors with run times and the number of their energy meter, see WATER.md | WATER, view |
| `/water/mode` | POST | `{MODE}`: AUTO, MANUAL, REMOTE, OFF, or SELECTOR for the selector at the panel. Needs REMOTE_ENABLED, see WATER.md | WATER, control |
| `/water/motor` | POST | `{MOTOR, ON}`, only in REMOTE or MANUAL with REMOTE_ENABLED, see WATER.md | WATER, control |
| `/pid/runs` | GET, POST | State of the running profiles. Job: `{DEVICE, ACTION, PROFILE}`, or SET_POINT with HOLD_MIN in place of PROFILE | DEVICES, control |
| `/batches` | GET, POST | List with STATE (READY, RUNNING, PAUSED, COMPLETED, CANCELLED), FILE, ENERGY, and SAVED_S, seconds since the last row. New: `{NAME, SLAVES: [1, 2], EVERY_S, START, USER_PASSWORD}` | DEVICES, control |
| `/batches/<number>` | PUT | `{SLAVES, EVERY_S, USER_PASSWORD}`, before the start and in a pause | DEVICES, control |
| `/batches/action` | POST | `{BATCH, ACTION, USER_PASSWORD}`: START, PAUSE, CONTINUE, COMPLETE, CANCEL, DELETE | DEVICES, control |
| `/energy?DEVICE=` | GET | Energy meters: TODAY, YESTERDAY, MONTH, LAST_MONTH in kWh, highest power with its time, and the last days and months. PRICE and CURRENCY | DEVICES, view |
| `/live-data` | GET | The present values in the form of the old project (SLAVE_COUNT, SLAVE_1, SLIDE_1, PARA_1) | DEVICES, view |
| `/devices/alarm` | GET, POST | Hooter: its state. POST is the feedback of a person, the hooter stops and the outputs stay | DEVICES |

Template: ID, NAME, MAKER, CATEGORY, WORD_ORDER (ABCD, CDAB, BADC, DCBA), MAX_REGISTERS (4 to 125, default 60), READ_GAPS (0 to 50,
unused registers that may be read to need fewer questions), WRITE_MULTIPLE, NOTE (up to 127 characters, shown to the person), POINTS (1 to 64), COMMANDS (0 to 8).

Point: NAME and ADDRESS (as on the line, from 0) must be there. FUNCTION 1 to 4 (default 3), TYPE (BOOL, U16, I16, U32, I32, F32, U64,
I64, F64), BIT, SCALE, OFFSET, WORD_ORDER, DECIMALS, LABEL, UNIT, WRITE, MIN, MAX. Value = register * SCALE + OFFSET.
RAW_MIN, RAW_MAX: a register outside these numbers is an error code or a broken wire, so there is no value.
DOT true: the decimal places come from the controller itself, from the value with the name DP. An own SCALE or DECIMALS of the device wins.

Calculated point: FORMULA in place of ADDRESS, up to 63 characters, such as `V1 * I1 / 1000`. It may use + - * / ( ), MIN, MAX, AVG, ABS, SQRT,
ROUND, TRUNC, EXP, LN, SIN, COS, TAN, MOD(x,y), POW(x,y), LIMIT(low,x,high), SEL(switch,x if 0,y if 1),
numbers and the names of points in the lines above it. It cannot be written. The values it uses must be switched on.

Command: NAME, LABEL, FUNCTION (5, 6 or 16), ADDRESS, VALUE.

Logic program: LOGIC with CYCLE_MS, TAGS and RUNGS in place of POINTS and COMMANDS. See PLC.md and the start of `main/LOGIC.h`. `LOGIC: true` in the short list.
Its device has PORT "LOGIC" and SLAVE 1 to 4, the place of the program. ENABLED false stops it. A tag with WRITE is changed with `/devices/command`.

Device: NAME, TEMPLATE, PORT (RS232, RS485_1 to RS485_4, TCP, or BOARD for the water controller of this device), SLAVE (1 to 247), SCAN_MS (0: POLLING_INTERVAL_MS of the port), ENABLED,
TIMEOUT_MS (0: the standard, up to 10000), WORD_ORDER (empty: from the template, else for all values of this device),
VIEW (how the web pages show it, such as ENERGY_METER, PH or VIBRATION, up to 23 characters. Empty: the pages choose by the values),
POINTS with changes for this device only: NAME, LABEL, UNIT, SCALE, OFFSET, DECIMALS, LOW, HIGH, USED.
With PORT "TCP": HOST (an IP address such as 192.168.1.50, no name), TCP_PORT (502), SLAVE 0 to 255 (1), and SCAN_MS 0 is DEVICE_DATA_SCAN_RATE.
At most 4 connections stay open at one time. `/modbus/read` and `/modbus/write` take PORT "TCP", HOST and TCP_PORT too.

States of a device: OFF, WAITING, GOOD, TROUBLE, LOST (MAX_ERROR_COUNT errors one after the other). States of a value: NONE, GOOD, OLD,
ERROR, LOW, HIGH. A lost device is asked every 30 s, so it does not slow down the others.
ERRORS_NOW is the number of errors one after the other, an answer sets it to 0. With COMM_ERROR_BLOCK in `/slave-communication` a slave with
MAX_ERROR_COUNT errors gets BLOCKED true: nothing is sent to it, commands are refused (409), and one test request goes out every TEST_AGAIN_S
(0: none). An answer to the test or `/devices/comm-reset` ends the block. Without the flag nothing is ever blocked.

Log group: NAME (also the folder on the card), ENABLED, EVERY_S (0: DEVICE_STORAGE_RATE), ON_CHANGE, SD_CARD, MQTT, HTTP, POINTS with lines
`{DEVICE, POINT}`. No POINT: all values of the device. No lines: all devices.
Log groups only send values, by MQTT, HTTP and to the cloud server. Files on the SD card come from batches.

### PID profiles

The controller does the control. This device changes its set value with the time, so a profile works with every controller that has a writable
set value.

Profile: NAME, POINT (the set value, "SV"), ACTUAL (the actual value, "PV"), TOLERANCE (0: the hold time starts at once, else when the actual
value is this near), END_DELAY_MIN (time at the last set value after the last step, default 0), RESUME_WITHIN_MIN (longest power cut, 0: any), WRITE_EVERY_S (5 to 3600, default 60, because some controllers save each new set value in a memory that wears out),
REPEAT, CONTINUE (after a power cut), END_VALUE, STEPS (1 to 20) with TARGET, RAMP_MIN and HOLD_MIN.

Actions: START, PAUSE, CONTINUE, SKIP (next step), STOP. START takes PROFILE, or SET_POINT with HOLD_MIN (0: no end) for one set value without a profile.
BATCH (optional) is the number of a batch that ends together with the run. STOP leaves the last set value in the controller.

A controller whose template has the value STOP (1: output off), such as AUTONICS-TK, runs like this:

1. START switches the output off, sends the ramp and the first set value, and waits (TEXT "START PROFILE").
2. The time begins when the output is started, with `/devices/command` POINT "STOP" VALUE 0, with CONTINUE, or at the controller itself.
3. Output off is a pause, output on goes on. At the end, after the end delay, at STOP and at TIME UP the output is switched off.
4. With RAMP_UP and RAMP_DOWN in the template the controller makes the ramp itself, else this device sends a new set value every WRITE_EVERY_S.
5. The time goes on without an answer, because the controller goes on. After a power cut the missing time counts too. A cut longer than
   RESUME_WITHIN_MIN ends the run (TEXT "PROFILE TIME UP").

While no run goes on, the output of every template of the category PID_CONTROLLER with such a value is kept off, also when somebody starts it at the
controller or with `/devices/command`. The activity log shows it.

AUTONICS-TK gets 18 settings at its first connection, listed in TK_SETTINGS of `main/PID_CONTROLLER.c`: automatic, user level high, digital input 1 off,
alarm 1 high deviation, alarms 2 and 3 off, heating, PID, set value 0 to 200 degrees and others. START is refused (409) until they are written, about 5 s.
They are written once. A slave that is deleted and added again, or gets another address, counts as new. A copy of the template does not get them.

A controller without such a value has no output button, and the time stands still while it does not answer.

A run has TEXT (state), STATUS (what it does or waits for), ERROR, OUTPUT (ON, OFF or NONE), STARTED, DELAY, BATCH, STEP, STEPS, STEP_S and STEP_ALL_S
(time and length of the step in seconds), RUN_S and RUN_ALL_S (of everything), PAUSED_S, TARGET, RAMP_UP, RAMP_DOWN (degrees in a minute).

## Update

SERVER_URL is the https address of a small file on any web server. WEB may be left out. A URL may be a full address or a name beside this file:

```json
{"PROJECT":"DCN_BASE","VERSION":"1.1.0","NOTES":"What is new",
 "FIRMWARE":{"URL":"DCN_BASE.bin","SHA256":"..."},"WEB":{"URL":"storage.bin","SHA256":"..."}}
```

With AUTO_SEARCH the device looks every SEARCH_HOURS. It never installs by itself. SEARCH in `/update` has STATE (NEVER, UP_TO_DATE, NEWER, FAILED), AT, VERSION, NOTES and WHY. A file with another SHA256 or of another project is refused. The version of a build is PROJECT_VER in CMakeLists.txt.

The new firmware is confirmed 60 s after its first start, when the web server runs. Without that the device goes back to the older one at the next start. Until then a new upload is refused (409).

## Batches

A batch saves some slaves together: one name and one logging time for all. **Only batches write values to the SD card.** Each slave has its own folder and each batch its own file in it:
`/sdcard/<serial number>/D01_<slave>/<batch>.CSV`. The columns are DATE_TIME, STATE, EVENT, ALARM and the values. After 5,000 rows, 2 MB or with other columns it goes on in `<batch>.2.CSV`.
START_AT and END_AT are seconds since 1970, 0: by hand. A batch with START_AT waits in READY and starts by itself, one with END_AT completes by itself, also a paused one. Both stay in the flash. A START_AT that passed while the device was off starts late, until END_AT. After END_AT the batch is CANCELLED without a row. Both need a clock that is set (409). END_AT can be changed while the batch runs. NOW in `/batches` is the time of the device.
EVENT has START, PAUSE, CONTINUE, COMPLETE, CANCEL, or RESTART with its reason.

The state is in the flash until COMPLETE or CANCEL. After a restart a running batch goes on, a paused one stays paused.
The name of a finished batch can be used again: the readings go on in the same file, and the energy counts only while the batch is open, not the time between the two runs.
USER_PASSWORD is the login password of the user who sends the change. It is only compared, never saved or logged. After 5 wrong ones nobody can change a batch for 60 s (429).
A slave that does not answer gives one row with the state LOST and empty values, then nothing until it answers again. DELETE takes only the entry from the list, the files stay.
ENERGY has one row for each energy meter: `[slave, counter at the start, counter now or at the end, kWh used, total at the start]`.

## Alarms of a slave

`ALARMS` of a device is a list of up to 8: `{NAME, ENABLED, POINT, HIGH, LOW, HYSTERESIS, REFERENCE, BAND, OUTPUT, COLOR_NORMAL, COLOR_LOW, COLOR_HIGH}`.
OUTPUT is 1 to 14 for C1 to C14, 0 for none. A pin belongs to one alarm in the whole device. The output is on while the state is HIGH or LOW. The alarm ends when the value is back inside the limit by HYSTERESIS.

## Energy

The device adds the steps of the kWh counter of each energy meter. A single odd reading does not count. A meter that starts again at 0 is counted on after 30 s. Days and months follow the clock of the device.
The counts are saved each hour, at a new day, at a new count of the meter and before a planned restart. After a power cut the next reading brings the missing step.
MAX_FROM says where the highest value comes from: METER (its own maximum demand) or POWER (the highest reading).

## Time of a value

Each device in the live message has READ_AT, the time of its last answer in ms since 1970 (0: the clock is not set), and READ_AGO_MS. Graphs use this time.
