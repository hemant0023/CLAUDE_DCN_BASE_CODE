# DCN base system guide

Dec 29, 2026

The DCN base is one firmware with its own web pages that turns an ESP32-S3 into a configurable data logger and controller. It reads slaves over Modbus, shows them live, records them on an SD card and sends them to servers. A new meter, sensor or controller is a setting or a line in a list, not a new program.

This guide is for people and AI tools who build another project on it. The folder `docs` of the project has the full lists: `API.md`, `SETTINGS.md`, `MQTT_TOPICS.md`, `CLOUD_SERVER.md`, `BOARD.md`, `TEMPLATES.md`, `SETUP_CHOICES.md`, `WATER.md` and `CHANGES.md`.

## What works and how it was checked

**Nothing here was tested on a real board.** “Emulator” means the real program in an ESP32-S3 emulator with simulated slaves and servers, and the web pages in Chromium.

| Part | State | Checked |
| --- | --- | --- |
| Login, roles, settings, backup, factory reset | Ready | Emulator |
| Modbus RTU, ASCII and TCP, many slaves on one line | Ready | Emulator, simulated slaves |
| Energy meters, sensors, PID controllers: 52 ready register lists | Ready | Lists taken from manuals, never compared with a real device |
| PID profiles with ramps, hold times, end delay, output START and STOP on Home, or only a set point | Ready | Emulator, simulated Autonics TK |
| Water controller: 4 float sensors, 3 pumps | Ready | Emulator and on a computer |
| Inputs and outputs C1 to C16 (TCA9555) | Ready | Emulator, simulated chip |
| Home, Dashboard, Batches, Report, Settings and other pages | Ready | Emulator, phone and laptop size |
| Recording on SD card, MQTT, HTTP, cloud server, email | Ready | Emulator, with a simulated card and test servers. No real cloud or mail server |
| WiFi, hotspot, GSM, LoRa, W5500 Ethernet, display, clock chip | Written | Radio and these chips not tested |
| Logic programs like in a PLC: tags, ladder rungs, timers, counters, PID and other function blocks, PWM, ADC, DAC, slave values, 14 program templates | Ready | Emulator, simulated chips |
| Own slave types made on a web page | Ready | Emulator |
| Siren and fire system | Not built |  |

## How it is built

The device reads the slaves in one place and everything else takes the values from there.

```text
Slaves (RS485, RS232, TCP)   Setup files, templates        Settings (NVS)
        |                              |                        |
UART_CONFIGURATION.c         DEVICE_SCAN.c, APP_DEVICE.c   SETTINGS_TABLE.c
MODBUS_CONFIGURATION.c  -->  present values of all slaves  <--  checks and saves
                                       |
          +----------------------------+----------------------------+
          |                            |                            |
     DATA_LOG.c                DCN_API.c, web pages       MQTT, HTTP, cloud, alarms
     CSV on the SD card        /api/v1 with login         wait on the card if offline
```

### Hardware

The main board is an ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM). The program also builds for an ESP32 with 4 MB, but that board has no partition table yet and was never started. All pins, ports and limits are in `main/BOARD_CONFIG.h`, nowhere else.

### Folders

| Folder | Content |
| --- | --- |
| `main` | The firmware in C, one file for each job |
| `SERVER` | The finished web pages, ready for the flash |
| `SERVER/SETUP` | The choices of the slave setup, one JSON file for each type |
| `FRONTEND_UI` | The source of the web pages (React, Vite, Tailwind) |
| `docs` | The full lists |

### Files of the firmware by category

| Category | Files in `main` |
| --- | --- |
| Energy meters | `ENERGY_METER.c` |
| Sensors | `SENSOR.c` |
| PID controllers and profiles | `PID_CONTROLLER.c` |
| Water controller | `PUMP_*.c` |
| Inputs and outputs | `IO_PINS.c`, `TCA9555_GPIO_EXT.c` |
| Logic programs, see PLC.md | `LOGIC_PROGRAM.c`, `LOGIC_ENGINE.c`, `LOGIC_IO.c`, `LOGIC.c`, `ANALOG_CHIPS.c` |
| Slaves, templates, reading | `APP_DEVICE.c`, `DEVICE_TEMPLATE.c`, `DEVICE_SCAN.c`, `DEVICE_STORE.c`, `CALCULATION.c` |
| Ports and Modbus | `UART_CONFIGURATION.c`, `MODBUS_CONFIGURATION.c`, `MODBUS_TCP.c` |
| Settings | `SETTINGS_TABLE.c` (engine), `SETTINGS_TOPICS.c` (the lists), `SETTINGS_API.c` (addresses) |
| Web API, users, jobs | `DCN_API.c`, `USERS_CONFIGURATION.c`, `USERS_AUTH_API.c`, `JWT_AUTH.c`, `UPDATE_QUEUE.c` |
| Recording and sending | `DATA_LOG.c`, `BATCH.c`, `STORE_DATA.c`, `MQTT.c`, `CLOUD_HTTP.c`, `CLOUD_SERVER.c`, `CLOUD_REMOTE.c`, `ALARMS.c` |
| Network | `COMM_MANAGER.c`, `WIFI_CONFIGURATION.c`, `ETHERNET_CONFIGURATION.c`, `COMM_GSM.c`, `COMM_LORA.c` |
| The device itself | `SYSTEM_STATUS.c`, `ACTIVITY_LOG.c`, `REMOTE_DEBUG.c`, `FCC_OTA.c`, `SD_CARD.c` |
| Alarms of slaves, hooter | SLAVE\_ALARM.c |

### Limits

32 slaves, 512 values in all, 64 own templates with up to 64 values each, 4 logic programs at one time with 64 tags and 64 rungs each, 8 PID profiles, 16 batches in the list, 4 Modbus TCP connections at one time. One serial port works with one protocol and one speed.

## Settings, web API and login

### Settings

Each topic (clock, WiFi, MQTT and so on) is one struct and one table. One line in the table gives a value its type, limits, choices and default. The device then checks, saves, resets, backs up and describes it, and the web page builds its form from that description.

### Web API

All addresses start with `https://<device>/api/v1`. For a settings topic such as `/clock`:

| Request | Result |
| --- | --- |
| GET `/clock` | The values. A secret comes only as `<NAME>_SET`: true or false |
| GET `/clock?SCHEMA=1` | Type, limits, choices, unit and default of each field |
| GET `/clock?DEFAULTS=1` | The defaults |
| PUT `/clock` | Changes only the fields that were sent |
| DELETE `/clock` | Back to the defaults |

Good answer: `{"STATUS":"OK","MESSAGE":"SAVED","SAVED":true,"RESTART":false,"DATA":{}}`

Error: `{"STATUS":"ERROR","ERROR":{"CODE":"INVALID_VALUE","PLACE":"MQTT","FIELD":"PORT","REASON":"...","ALLOWED":"..."}}`

Work that waits for a slave, a modem or a server answers 202 with a job number. GET `/jobs/<number>` gives its state and result.

### Read the values from another program

1. POST `/login` with `{"USER_ID":"...","USER_PASSWORD":"..."}`. The answer has ACCESS\_TOKEN and REFRESH\_TOKEN.
2. Send `Authorization: Bearer <ACCESS_TOKEN>` with every request.
3. GET `/devices/live` for the present values, `/system-status` for the device itself.
4. POST `/devices/command` with `{"DEVICE":1,"POINT":"SV","VALUE":25}` to write a value. It is a job.

For many DCN devices on one server, use the cloud server part: each message has the client and the node, the node describes itself, and the server can use every address of this API without a login of its own. All messages: `CLOUD_SERVER.md`.

Without polling, the same values come over MQTT to `BASE/MAC/data`, or as a POST to an HTTP server:

```json
{"group":"ALL","dcn_mac":"...","time":1798485029,"device":1,"name":"Pump house","state":"GOOD","values":{"A":4,"SV":66.5}}
```

### Login and roles

The order is master admin, operator, admin, user, viewer. Everybody makes and changes only users of a lower role.

| Role | May do at first |
| --- | --- |
| Master admin | Everything. Makes all users |
| Operator | All of an admin, and debug and port test. Makes admins, users and viewers |
| Admin | Change device, serial ports, clock, network, update, backup and batches. Send commands to slaves. Makes users and viewers |
| User | Home with commands to slaves. See energy, batches, reports and alarms |
| Viewer | Only see |

Every page has a right of its own. The master admin can give every page to every role. Nobody can give a right that they do not have.

There is no default password. The first start asks for a setup code that is different for each device. Each device also makes its own hotspot password, login key and HTTPS certificate.

## Slaves: setup, makes and register lists

A slave is added on the page DCN configuration: type, make, model, name, port and address. The choices on that page come from the JSON files in `SERVER/SETUP`, the registers come from a template.

**Energy meters, PID controllers, sensors and Modbus slaves work together** on one device, also on the same RS485 line when speed and protocol are the same. Each needs its own slave address there. **A custom controller is a system of its own** with a fixed type, such as the siren system. It works alone, and the slaves of the other system stay saved and wait. The water controller is a system of its own too, but energy meters, PID controllers, sensors and Modbus slaves work beside it.

**Modbus RTU / ASCII is the universal type** for every device that has no type of its own. Enter its registers: function, address, data type, factor, unit, and read or read and write.

| Type | File | Choices |
| --- | --- | --- |
| Energy meter | `ENERGY_METER.json` | Selec, Trinity, Multispan, Autonics, Schneider, Rishabh, Eastron, Peacefair, other |
| PID controller | `PID_CONTROLLER.json` | Selec, Autonics, Nippon, Omron, Delta, TAIE, other |
| Sensors | `SENSORS.json` | 30 kinds, from temperature and pressure to gas, flow and weather |
| Modbus RTU / ASCII | `MODBUS.json` | Own registers over RTU, ASCII or TCP, to read and to write |
| Custom controller | `CUSTOM_CONTROLLER.json` | Pins of this device, or a module with Modbus |
| Water controller, siren system | `WATER_CONTROLLER.json`, `SIREN_SYSTEM.json` | Shown under Custom controller. The siren system is not built yet |

### Slaves that do not answer

A slave with 15 errors one after the other is lost and is asked only every 30 s. With the setting Communication error block (DCN configuration, COMMUNICATION ERRORS) nothing more is sent to it. One test goes out every 60 s, and the button COMM RESET on Home starts it again at once. Any answer sets the count to 0.

### Add your own slave

The energy meters are the finished example: Selec EM368-C, Selec EM2M and Trinity Power Pro. A new slave follows the same three parts, and the first one alone is enough to see and record its values.

1. **Setup file.** Add the make and model to `SERVER/SETUP/<TYPE>.json`. For a new type, make a new file there with `ID`, `LABEL`, `NOTE` and `STEPS`. The page DCN configuration shows it by itself. Values in `DEFAULT` need no C code.
2. **C file.** Only for a register list that must be in the firmware. Copy one `TEMPLATE_TEXT({...})` block in the file of the category, such as `EM2M` in `main/ENERGY_METER.c`, and change `ID`, `NAME`, `MAKER`, `SLIDES` and `POINTS`. For a new category, make one new C file with such a list, declare it in `main/APP_DEVICE.h`, add it to `READY` in `main/DEVICE_TEMPLATE.c`, and add the file to `main/CMakeLists.txt`.
3. **Template file.** Only for an own look on Home: one file in `FRONTEND_UI/src/deviceViews/kinds`, see “Add a template for a kind of slave”. Without it the values still get slides, gauges and graphs.
4. Run `npm run pack` after a change of the pages, then `idf.py build`. Add the slave on the page DCN configuration and compare each value with its display.

`SLIDES` names the slides of the template, and `SLIDE` of a value says on which one it is, counted from 1:

```json
{"ID": "MY-METER", "NAME": "My meter", "MAKER": "My company", "CATEGORY": "ENERGY_METER",
 "WORD_ORDER": "CDAB", "SLIDES": ["DEFAULT", "POWER"],
 "POINTS": [
  {"NAME": "ACTIVE_ENERGY", "LABEL": "Active energy", "UNIT": "kWh", "SLIDE": 1, "FUNCTION": 4, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 2},
  {"NAME": "ACTIVE_POWER", "LABEL": "Active power", "UNIT": "kW", "SLIDE": 2, "FUNCTION": 4, "ADDRESS": 24, "TYPE": "F32", "DECIMALS": 2}
 ]}
```

Batches, alarms, graphs, reports and the live message work with the new slave without more code. A value with the unit kWh in an energy meter also gets energy per batch, day and month.

### Alarms of a slave

Each slave has up to 8 alarms. Each alarm watches one value with a high and a low limit and a hysteresis, and can switch its own output C1 to C14. An output belongs to one alarm in the whole device. The colour of the state surrounds the slave on Home: red for high, yellow for low, green for normal, all changeable. One hooter on C15 or C16 serves all slaves, and its feedback button on Home silences it while the outputs stay on.

### Add a make or model

If the registers are the same as in a ready template, one line in the JSON file is enough:

```json
{"ID": "MFM374", "LABEL": "MFM374", "TEMPLATE": "MFM384", "NOTE": "3 phases"}
```

For new registers, save a template on the page Templates and use its ID, or give the values directly in the option:

```json
{
  "ID": "OWN",
  "LABEL": "Own values",
  "SET": {"PROTOCOL": "MODBUS_RTU", "BAUD_RATE": 9600, "PARITY": "NONE"},
  "DEFAULT": {
    "POINTS": [
      {"NAME": "V", "LABEL": "Voltage", "UNIT": "V", "FUNCTION": 3, "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 1}
    ]
  }
}
```

An option can have `STEPS` of its own, up to 5 inside each other. A new file is a new type, `GROUP` puts it under another one. Longest texts: ID 23, LABEL 31, NOTE 95 characters. A file has up to 32 KB. A mistake in one file stops only that type, and the page shows the reason.

### What a value (point) can have

| Name | Meaning |
| --- | --- |
| `ADDRESS`, `FUNCTION` | As on the line, counted from 0. Function 1 to 4 |
| `TYPE` | BOOL, U16, I16, U32, I32, F32, U64, I64, F64 |
| `SCALE`, `OFFSET`, `DECIMALS`, `UNIT` | Value = register × SCALE + OFFSET |
| `WRITE`, `MIN`, `MAX` | The value may be changed, within these limits |
| `DOT` | true: the decimal places come from the controller itself, from the value DP |
| `RAW_MIN`, `RAW_MAX` | Outside them the register is an error code or a broken wire |
| `FORMULA` | A calculated value in place of ADDRESS, such as `V1 * I1 / 1000` |

If the values are implausible, change WORD\_ORDER of the slave between ABCD and CDAB.

### Makes without a register list

No list was found for Multispan, Selec EM306, Selec PID330 and the TC series, the Autonics energy meter, Autonics THD and Winsen ZCE04B. Their entry is “own registers”, to be filled from the manual. `docs/TEMPLATES.md` has the source of each ready list and what is doubtful in it.

## Web pages

Every page and every slave template is one file that the program finds by itself. No library, font or picture comes from the internet.

| Page | Shows |
| --- | --- |
| Home | The slaves of the present type: graphical cards with slides, batch, alarms and graphs in a grid, or one slave large. The side bar lists the slaves while Home is open |
| DCN dashboard | Only the DCN itself: processor, memory, connected parts, network, errors, recent activity, reports |
| Energy | All energy meters compared: kWh of today, yesterday, month, share, cost, highest power, bars of days and months |
| Water dashboard | The water controller: tank, float sensors, level sensor, motors, selector, switches, safety chain, run times, and the energy meters of the motors |
| Report | Files and folders of the SD card, newest first, with filter and pages. One or several files: table, graphs, pie chart, results, comparison of slaves, batches or files with an own time for each file, CSV, PDF with up to 25 columns in a table |
| Batches | Chosen slaves saved together under a name: create, start, pause, continue, complete, cancel. Energy and cost of each batch |
| DCN configuration, Templates | Type of operation, slaves, register lists |
| Settings | All other topics, alarms, activity log, debug, users, roles, backup, update |
| About, Support |  |

### Add a page

1. Make one file in `FRONTEND_UI/src/pages`.
2. Export `page` and the page itself.
3. Run `npm run pack`. The menu and the address are there.

```jsx
import { FiTool } from "react-icons/fi";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/pump", label: "Pump", note: "What it does", Icon: FiTool,
  need: "WATER", group: "MAIN", order: 65,
};
```

`group` is MAIN, CONFIGURATION, SETTINGS or HELP. `need` is the module whose right shows the page, `master: true` shows it only to the master admin. For a settings topic use `TopicPage`, see `src/pages/Clock.jsx`: the form, limits and defaults come from the device. Settings of a new topic also need a struct, a table and a `PAGE` line in the firmware, see `README.md`.

### Add a template for a kind of slave

One file in `FRONTEND_UI/src/deviceViews/kinds`, for example `Ph.jsx`:

```jsx
import { FiDroplet } from "react-icons/fi";
import { Big, Dial } from "../graphics";

export const view = {
  id: "PH", label: "pH", Icon: FiDroplet,
  match: ({ has }) => (has(/^pH$/i) ? 15 : 0),
};

export const slides = ({ one }) => {
  const ph = one(/^pH$/i);
  return [{ title: "pH value", points: [ph], show: <><Big p={ph} /><Dial p={ph} max={14} /></> }];
};
```

- `match` says how well the template fits the values of the slave. The highest number wins. A person can also choose the template at the slave.
- `one(unit, name)` finds a value by its unit or name, so one template fits every make.
- Values that are on no slide come by themselves on slides “More values”, so custom data is never lost.
- `src/deviceViews/graphics.jsx` has the parts to draw with: dial, ring, level bars, pie, tank, thermometer, lamps, wheel, compass and more. They move only if the person’s system allows motion.

### Graphs

Home and Report show several graphs. Each one has its own settings, and a change of one never changes another: name, X axis (time or another value), values on the Y axis, colours, time span and kind of drawing. The first graphs come by themselves from the live values, one for each unit, in the order of the slave’s template. The person can change, add and remove graphs, up to 12, and go back to the default ones. The browser keeps the choice.

Home also has graphs of all slaves together. Values with different units share a graph from 0 to 100 % of their own range. Live graphs keep their values only while the pages are open. Older values are on the page Report.

### Batches

Only batches write values to the SD card. A batch has a name, its slaves, one logging time for all of them, and a state. Each slave has one folder and each batch one file in it: `D01_<slave>/<batch>.CSV`. A new row therefore opens one known file and searches nothing.

| Request | Result |
| --- | --- |
| GET `/batches` | The list with STATE: READY, RUNNING, PAUSED, COMPLETED or CANCELLED, and the energy of each meter |
| POST `/batches` | New: `{"NAME":"Lot 12","SLAVES":[1,2],"EVERY_S":60,"START":true,"USER_PASSWORD":"..."}` |
| PUT `/batches/<number>` | Other slaves, logging time or times, before the start and in a pause. END_AT also while it runs |
| POST `/batches/action` | `{"BATCH":1,"ACTION":"PAUSE","USER_PASSWORD":"..."}`: START, PAUSE, CONTINUE, COMPLETE, CANCEL, DELETE |
| GET `/files/page` | Up to 8 KB of whole lines of a file, from any place in it |
| GET `/energy` | Energy of days and months, and the highest power of each meter |

- START_AT and END_AT (seconds since 1970, 0: by hand) let a batch start and end by itself. They stay in the flash and need a clock that is set.
- The state stays in the flash until COMPLETE or CANCEL. After a restart a running batch goes on and a paused one stays paused.
- The name of a finished batch can be used again. The readings go on in the same file, and energy used between the two runs is not counted.
- Each change needs the login password of the user who sends it. It is compared, never saved or logged. After 5 wrong ones nobody can change a batch for 60 s.
- The logging time is 5 s to 65535 s. After 5,000 rows or 2 MB a batch goes on in `<batch>.2.CSV`.
- A slave that does not answer gives one row with the state LOST and empty values, then nothing until it answers again.
- The pages read files page by page. A comparison, a graph of a long time or a PDF asks for one page after another, with progress and cancel. Two files with different times are laid over each other from their first row.

The web socket with the live values is open only on Home. A page that is open and idle asks nothing, except DCN dashboard and Debug, which show new values. The time and uptime of the top bar come once from `/about` after login, then the browser counts on. They are read again every 5 minutes and when the status is opened.

## Build, flash and first start

1. Install ESP-IDF 5.3.1. Delete an old `sdkconfig` file and `build` folder, or the build stops or uses old values.
2. Run `idf.py set-target esp32s3`, then `idf.py build`. The web pages in `SERVER` go into the image by themselves.
3. Only after a change in `FRONTEND_UI` (Node.js 20 or newer): `npm install` once, `npm run pack`, then `idf.py build` again.
4. Flash only a board whose old data may be lost. A board that had another program or an older version needs `idf.py -p COMx erase-flash` first.
5. Run `idf.py -p COMx flash monitor`. The USB log shows the hotspot password and the setup code until the first admin is saved.
6. Connect to the hotspot and open `https://192.168.4.1`. The browser warns, because the device made its certificate itself.
7. Enter the setup code, choose the first master admin, set the network.
8. Add the slaves under DCN configuration.

Later updates go over the page Update, from a file or from a server of your own (file format in `API.md`, Update). Raise PROJECT_VER in CMakeLists.txt for each new version. From a file: `build/DCN_BASE.bin` for the program, `build/storage.bin` for the web pages. Load both of the same build. A web page update also replaces the files in `SETUP`.

WiFi accepts only WPA3 at first. For a router with WPA2 use Scan and Use on the WiFi page, or choose WPA2.

To try pages without flashing, set the variable `DEVICE` to the address of a running device and run `npm run dev` in `FRONTEND_UI`.

## Rules for a new project on this base

Start from a copy of the whole project folder and change only what the new project needs.

| You want | Change |
| --- | --- |
| Another make or model | One line in `SERVER/SETUP/<TYPE>.json`, and a template if the registers are new |
| A new type of slave | One new file in `SERVER/SETUP` and, for its look, one in `deviceViews/kinds` |
| A controller with its own logic | One new C file in `main`, its settings topic, its routes, one web page. Pattern: `PUMP_CONTROL.c` |
| A new address in the API | One line in a table of `DCN_ROUTE_t`, see `main/DCN_API.h`. `.JOB = true` if it waits for something |
| Other pins or another board | Only `main/BOARD_CONFIG.h` |
| Values recorded or sent at another rhythm | `GROUPS` in `main/DATA_LOG.c` |
| A part on the Dashboard | One `PART` line in `main/SYSTEM_STATUS.c` |

### Code rules

- ESP-IDF in C, one file for each category, names in capital letters as in the present files.
- Do not rewrite working code. Mark a change to old code with a comment that has the date and the reason.
- Use only `strlcpy` and `snprintf` with the size, check every `esp_err_t`, and give every lock a time limit.
- A web request never waits for a slave, a modem or a server. Use a job.
- A missing part (card, clock, display, modem) must not stop the device.
- Never write a password, token or key to the log or send it back. Write “set” or “empty”.
- No default password, and no key or certificate in the code.
- New web code uses no library from the internet and works on a phone and a computer.
- Say “tested” only for a real board. Else say “emulator” or “not tested”.

### Text to give an AI tool

Give the tool the project folder, this guide and these lines, with the last one filled in:

```text
This is a finished base project for ESP32-S3 with ESP-IDF 5.3.1 and a React web UI.
Read docs/SYSTEM_GUIDE.md first, then README.md and only the files in docs that you need.
Keep the structure: settings tables, DCN_ROUTE_t routes, one file for each page and each slave template.
Follow the code rules of the guide. Do not rewrite working parts.
Do not flash a board and do not add passwords, keys or certificates.
Build after each step. Report the program size, the changed files and what was not tested.
Mark every value you had to assume with TODO: CONFIRM and list them at the end.
My project: <what it controls, which slaves with make and model, which pages, which server>
```

## Not tested and still to confirm

Before a plant uses it, the program needs a first run on a real board with motors and outputs disconnected.

### Not tested

- A real board, and the build on Windows.
- WiFi and hotspot radio, GSM and SMS, LoRa, W5500 Ethernet.
- A real SD card in the slot, clock chip, display, a real TCA9555, chip temperature.
- RS232 and RS485 hardware, and every meter, sensor and PID controller. Compare each value with the display of the slave before you write to it or use it for a bill.
- PWM, the analog inputs of the ESP32, the chips ADS1115 and MCP4728, and logic programs with a real machine.
- The water controller with a real pump. It does not replace overload protection, dry-run protection or an emergency stop.
- A real cloud server and mail server, other browsers, a real phone.

### To confirm for each board

- [ ] Pins for the four RS485 ports, GSM, LoRa and Ethernet. The proposed ones clash with the present board drawing, so these parts are off
- [ ] Pins of the safety chain of the water controller. Without them no motor starts
- [ ] Which LoRa module, display and slave models are fitted
- [ ] How to read the setup code on an ESP32 board with 4 MB, because it has no USB log

### Known limits

- All serial ports are off at first. Adding a slave switches its port on.
- Outputs are off after a restart. Pulses must be at least 0.1 s long.
- HTTP does not go over GSM. Messages over 1500 bytes wait for Ethernet or WiFi.
- After a power cut up to 20 messages may be sent twice.
- The backup has no users, logos, templates, slaves, PID profiles or certificates.
- The private key of the device is not encrypted in the flash.

`docs/CHANGES.md` has the complete list.
