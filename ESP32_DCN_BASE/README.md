# ESP32 DCN base project

One program for data loggers and controllers with the ESP32-S3 (16 MB flash, 8 MB PSRAM), ESP-IDF 5.3.1.
Ready: base firmware, energy meters, sensors, PID controllers with profiles, water controller, and the web pages. All of it ran in an emulator, not on a real board. See `docs/CHANGES.md`.

## Build

1. Delete an old `sdkconfig` and `build` folder.
2. `idf.py set-target esp32s3`
3. `idf.py build`

The web pages are in `SERVER`, ready to use, and `idf.py build` puts them into `build/storage.bin`. Only after a change in `FRONTEND_UI` (needs Node.js 20 or newer):

1. `cd FRONTEND_UI`, and `npm install` the first time.
2. `npm run pack` builds the pages and writes them into `SERVER`.
3. `idf.py build` again.

To try pages without a new build of the device: set the variable `DEVICE` to the address of a device, such as `https://192.168.4.1`, and start `npm run dev`.

## Flash

Flash a board only when its old data may be lost. A board that had another program needs `idf.py -p COMx erase-flash` first.
Then: `idf.py -p COMx flash monitor`, with the USB port of the ESP32-S3.

Later updates go over the web page: `build/DCN_BASE.bin` for the program and `build/storage.bin` for the web pages.

## First start

1. The USB log shows the password of the hotspot and the setup code. Each device has its own. They are shown until the first admin is saved.
2. Connect to the hotspot and open https://192.168.4.1. The browser warns, because the device made its certificate itself.
3. Enter the setup code and choose the name and password of the first master admin.
4. Set the network.

If the web pages are missing, open https://192.168.4.1/rescue and choose `storage.bin`.

## Add a setting

1. Add the value to the struct of the topic in `main/SETTINGS_TOPICS.h`.
2. Add one line to the table of the topic in `main/SETTINGS_TOPICS.c`, with its limits and default. The device then checks, saves, resets and describes it (`?SCHEMA=1`), and it is in the backup.
3. Read it with `SETTINGS_GET(SET_..., &S)`. If a part must notice a change at once, add it to `SETTINGS_USE` in `main/SETTINGS_API.c`.
4. Add the line to `docs/SETTINGS.md`.

A value that must not be on a page gets `.FIXED = true` in its line: its default is used, and no page, file or address shows or changes it.

## Add a page

1. New topic: a name in `SETTINGS_ID_t`, a struct, a table and a `TOPIC` line, as above.
2. One `PAGE` line in `main/SETTINGS_API.c` with the address and the module for the rights.
3. One new file in `FRONTEND_UI/src/pages`. Each page is one file and no other file has to be changed: the menu, the addresses and the overview pages find it by themselves. `right: "CONFIGURE"` shows it only to those who may change it, `master: true` only to the master admin, and `tab: 70` makes it a tab of the DCN configuration. It exports `page` and the page itself:
   `export const page = { to: "/pump", label: "Pump", note: "What it does", Icon: FiTool, need: "WATER", group: "MAIN", order: 65 };`
   `section` is the heading in the group SETTINGS. `group` is MAIN, CONFIGURATION, SETTINGS or HELP, `need` the module whose right shows it, or `master: true` for the master admin only.
4. A page for the settings of a topic uses `TopicPage`, see `src/pages/Clock.jsx`. The form, limits, choices and defaults come from the device, so a new setting shows up without a change of the page. Its name is the text in `docs/SETTINGS.md`, or in `src/lib/labels.js`.
5. Then `npm run pack`.
6. Other addresses: a table of `DCN_ROUTE_t` in the file that does the work, see `main/DCN_API.h`. Work that waits for a slave, a modem or a server needs `.JOB = true`.

## Add a look for a kind of device

Home shows each slave in the look of its kind, with slides. One look is one file in `FRONTEND_UI/src/deviceViews/kinds`, for example `Ph.jsx`. A new file is found by itself.
It exports `view = { id, label, Icon, match }` and `slides(tools)`, the list of its slides: `{ title, points, show, graph }`. `match` says how well the look fits the values, the highest number wins.
Values that are on no slide come by themselves on slides "More values". The parts to draw with, such as a dial, a ring, level bars, a pie and a tank, are in `src/deviceViews/graphics.jsx`. The full contract is at the top of `src/deviceViews/index.js`.
The person can choose another look at the slave (Change), it is saved as `VIEW` in the device.

Graphs are `src/components/DynamicGraph.jsx`, drawn by `src/charts/Graph.jsx`. Each graph has its own X axis, Y axis, colours, time and kind of drawing. `src/lib/graphs.js` makes the ones that come by themselves, one for each unit, and keeps the ones that the person set up in the browser.
Batches are `src/pages/Batches.jsx` on the page and `main/BATCH.c` in the device. `main/DATA_LOG.c` writes their rows. Alarms with outputs are `main/SLAVE_ALARM.c`, the energy count is `main/ENERGY_METER.c`.
The Dashboard shows only this device itself, from `/system-status`. A new part there is one `PART` line in `main/SYSTEM_STATUS.c`.

## Reports and PDF

`src/report` has one file for each task: `card.js` finds and reads the files on the SD card, `table.js` reads, filters, averages and compares, `FileBrowser.jsx` is the list of files and folders, `OpenedFile.jsx` one table, `CompareFiles.jsx` the comparison, `SelectionPdf.jsx` the PDF of several files, `fileParts.js` what a file shows on the screen and on paper, `pdf.js` writes the PDF without a library, and `reportPdf.js` is the layout on paper.
The most columns of a PDF table are `PDF_COLUMNS_MAX = 25` in `reportPdf.js`. The widths, the size of the letters and the paper (A4 upright, A4 across, A3 across) adjust themselves.
`pages.js` reads a file piece by piece from `/files/page`, `PeriodCard.jsx` asks for the time. All of this runs in the browser, the device only sends one page of up to 8 KB for each request.

## Add a device

No new firmware is needed for a Modbus device. On the web pages: DCN configuration, ADD SLAVE, choose the slave type. Energy meters, PID controllers, sensors and Modbus slaves work together. They also work beside the water controller. Every other custom controller works alone. For a device without a type of its own take Modbus RTU / ASCII and enter its registers, to read or to read and write. The port is switched on by itself. The values are on Home.
The same with the API:

1. Switch on the serial port: PUT `/api/v1/rs485/1` with `{"ENABLED":true,"PROTOCOL":"MODBUS_RTU"}`, and the speed of the device.
2. Save a template with its registers from the manual: POST `/api/v1/templates`, see docs/API.md.
3. Save the device: POST `/api/v1/devices` with `{"NAME":"Pump house","TEMPLATE":"METER-1","PORT":"RS485_1","SLAVE":1}`.
4. Look at the values: GET `/api/v1/devices/live`. What is sent to the servers is in GROUPS of `main/DATA_LOG.c`. The SD card gets only the values of batches.

Ready templates for energy meters, sensors and PID controllers are listed in docs/TEMPLATES.md. Each category has its own file:
`main/ENERGY_METER.c`, `main/SENSOR.c`, `main/PID_CONTROLLER.c`. A new model there is one more text in the list of the file.

## Make logic like in a PLC

Page Logic builder: tags for inputs, outputs, PWM, ADC, DAC, slave values, timers and counters, then rungs. No new firmware. See docs/PLC.md.

## Add a choice to the setup

The types, companies, makes and other options are the JSON files in `SERVER/SETUP`. How to add one: docs/SETUP_CHOICES.md.

## Documents

`docs/API.md` addresses, `docs/SETTINGS.md` settings, `docs/MQTT_TOPICS.md`, `docs/CLOUD_SERVER.md` messages for the cloud server, `docs/BOARD.md` pins, `docs/TEMPLATES.md` ready templates and their sources, `docs/WATER.md` water controller, `docs/SETUP_CHOICES.md` choices of the setup, `docs/PLC.md` logic programs with wiring, `docs/SYSTEM_GUIDE.md` the whole system for other projects and AI tools, `docs/CHANGES.md` changes and open points.
