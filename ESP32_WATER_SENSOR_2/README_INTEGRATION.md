# Smart Tea Garden Drainage — ESP32-S3 DCN integrated firmware

This is a **replacement main component** built from the supplied `main(1).zip`. The upload contains a main directory, not the project-root CMakeLists.txt, sdkconfig, partition table, SERVER web assets, or an installed ESP-IDF toolchain. Preserve those files from your existing ESP-IDF 5.3.1 project. Do not use this code to energize motors until commissioning steps below pass.

## Installation
1. Back up the complete original ESP-IDF project, NVS, SD reports and credentials.
2. Replace the project's `main/` directory with the included `main/`. Keep the original project root, target ESP32-S3, partition table, `SERVER/` directory and managed components; the existing SPIFFS image rule is preserved.
3. Check the selected target (`idf.py set-target esp32s3` only if your real target must be changed; this can reset configuration). With ESP-IDF 5.3.1 active, run `idf.py reconfigure`, `idf.py build` and inspect warnings/errors. Do not flash live connected 10 HP contactors.
4. Set verified hardware pin numbers and polarities in `main/PUMP_BOARD.h`. Motor and remote enable flags are both 0 by default. Inputs are assumed active-low (dry/open = logic 0, contact to ground = logic 1); relays and alarm assumed active-low, LEDs active-high. Change these to match your board. GPIOs for the independent safety chain, heartbeat and JSN are deliberately unassigned, not guessed.
5. Replace the original project's hardcoded administrator credentials in GLOBAL_VARIABLE.h, default AP/router credentials, and TLS key/certificate with unique deployment credentials. Do not expose factory credentials or use publicly reachable port forwarding until security review. The original private key in the uploaded project is preserved solely so the existing build embedding remains intact; rotate it before deployment. Existing users are no longer overwritten by the factory slot on every reboot.
6. Wire the independent contactor chain and an external edge-watchdog. Bench test with dummy lamps first. Only after the manufacturer and qualified panel engineer approve safety chain, relay polarity and stop behavior, enable the flags and test using the commissioning matrix below.

## Architecture and changed files

| File | Function |
|---|---|
| main.c | Existing DCN startup, RTC/SD/user setup, safe pump board start, meter task, HTTPS registration, AP/STA and boot LEDs, watchdog and reset log hooks |
| PUMP_BOARD.h/.c | Board-only GPIO mapping, independent gate/heartbeat/safety feedback, LCD callback, JSN startup |
| PUMP_CONTROL.h/.c | Central pump control, float and ultrasonic logic, manual/remote arbitration, protective state, event queue, motor duration, daily report, REST APIs and LCD task |
| TCA9555_GPIO_EXT.h/.c | Revised 9 inputs and 7 outputs, safe OFF preload, recursive shared mutex, coherent 2-byte inputs, checked writes, shadow failure latch. Legacy interrupt path retained but not started in the pump build. |
| I2C_CONFIGURATION.h/.c | Shared serialized I2C legacy bus used by RTC, TCA and PCF8574 LCD. LCD uses existing driver; bus is not reinstalled. |
| LCD_DISPLAY.h/.c | Original uploaded improved 20x4 driver is now in component build. Separate display task refreshes every 500 ms. |
| UART_CONFIGURATION.h/.c | Existing RS232/legacy UART retained. New synchronous RTU slave read API: one request at a time, proper CRC/address/function/length checks, bounded timeout, no competing RX event task. |
| PUMP_METER.h/.c | Optional feeder energy meter, ESP32 NVS configuration, Selec EM368 and EM2M adapters from legacy register mapping, fresh snapshot to pump event logs. |
| HTTP_SERVER.c | Existing HTTPS server uses enough handler slots; no pump routes registered in plaintext redirect server. Sensitive Authorization debug output removed. |
| USERS_AUTH_API.c | JWT login/denial/logout/refresh/authorized access audit. Fixed negative index log and plaintext password debug, use existing constant-time comparison. |
| USERS_CONFIGURATION.c | Permission checks and successful user create/update/delete events; retain stored administrator. |
| DCN_CONFIGURATION.c | Device config and serial change audit, protected config requests, reset hooks. |
| WIFI_CONFIGURATION.c | Existing Wi-Fi/network system retained, protected Wi-Fi config and audit, credential-bearing debug logs removed. Wi-Fi password is not returned by GET. |
| RTC_CONFIGURATION.c | Protected date/time request, clock/config event, reset hooks. India timezone initialized before RTC. |
| GPIO_CONFIGURATION.c | Physical reset button invokes safe inhibit and bounded report flush. |
| SD_CARD.h/.c | Shared recursive mutex for mounting, report I/O and legacy report handlers; pump report writes async. Legacy rename/delete via HTTP disabled to preserve audit files. |
| GLOBAL_VARIABLE.h | Added safe copy API for legacy live JSON; snapshot used before sending data in main and HTTP. |
| CMakeLists.txt | Explicit four added modules: LCD_DISPLAY, PUMP_BOARD, PUMP_CONTROL, PUMP_METER. |
| tests/ | Reproducible host syntax checks, selector, sensor/logic, TCA, RTU and CSV tests. |

### Slave-system compatibility
The ZIP includes `SLAVE_SYSTEM_MAIN.c`, `SLAVE_SYSTEM_GLOBAL_VARIABLE.h`, `ENERGY_METER.c`, obsolete `PUMP.c` and `PUMP_2`, but the supplied CMakeLists did not build them. The old slave main includes missing GYROSCOPE, SIREN_SYSTEM, OTHERS_CHANNEL_MODBUS, AUTONICS_PID, SYSTEM_ALARM_CONFIGURATION and other files. They are retained as reference, NOT compiled. Do not add both old and new controller entry points. The new DCN synchronous RS485 read API is reusable for additional slave devices; extend the single polling task/registry, not a second reader of the same UART. MQTT and Wi-Fi existing modules remain. No actual cellular modem/GSM AT/PPP driver or board specification was included; C13 reflects the existing Wi-Fi STA/IP uplink (including an external cellular router connected through Wi-Fi). A direct modem integration needs its model/interface and connection event hooks.

## TCA9555 pins (logical state after inversion)
| Pin | Direction | Role |
|---|---|---|
| C1 | IN | S1 2 ft |
| C2 | IN | S2 3 ft |
| C3 | IN | S3 4 ft |
| C4 | IN | S4 5 ft |
| C5 | IN | MANUAL contact |
| C6-C8 | IN | M1/M2/M3 maintained switches |
| C9-C11 | OUT | M1/M2/M3 contactor relay |
| C12 | OUT | Wi-Fi AP |
| C13 | OUT | Wi-Fi STA/IP uplink |
| C14 | OUT | System boot |
| C15 | OUT | Alarm |
| C16 | IN | AUTO contact |

C5/C16: 00 OFF, 01 AUTO, 10 MANUAL, 11 fault (logical not electrical voltage). Break-before-make selector. Selectors are checked against raw contact levels each task cycle; debounce for settled mode. No legacy LED code can address C9-C11. Pins of the motor relay should not be used by general command APIs.

## Pump mode
* FLOAT_ONLY default (no ultrasonic control): valid S2/S3/S4 at 3/4/5 ft with all lower floats wet. Stop below same float heights. Four positions cannot measure 3.5/4.5 ft.
* ULTRASONIC_ONLY: 3/4/5 ft ON, below 3 and at/below 3.5/4.5 ft OFF. Continuous data must be valid.
* COMBINED: valid float starts plus ultrasonic hysteresis, mismatch and stale checks. AUTO requires valid inputs and safety.
* MANUAL: independent M1/2/3 local or remote commands; S1 and other software water-level checks are warnings only. Hardwired independent dry-run and electrical protection still required.
* Physical OFF, invalid selector, safety fault, bad I2C, and unknown relay output override all commands. Min off 60 s and staggered start 10 s. Local maintained switch must be rearmed OFF->ON after boot/mode/fault. Remote ON five-minute lease; local switch movement cancels its override. Lease expiration holds OFF rather than falling back to a left-ON toggle.
* The independent gate must be driven by a verified normally deenergized circuit; gate-enable and heartbeat GPIOs are not an actual safety relay. The external safety chain must interrupt coil power itself (E-stop, properly rated circuit/overload/phase-loss/dry-run protection, physical OFF, external watchdog). Safety feedback cannot substitute for the independent hardware. A protective trip should latch in the hardwired chain until appropriately reset.

## HTTPS APIs
Use Authorization: Bearer <access_token> with appropriate existing JWT role. HTTPS certificate must be trusted by client. No plaintext motor commands.

| Method | Path | Request |
|---|---|---|
| POST | /LOGIN | Existing USER_ID/USER_PASSWORD (or supported Basic login) |
| GET | /PUMP_STATUS | Complete pump status, sensor and relay commands, meter, LED commands, log errors |
| POST | /PUMP_MOTOR | {"MOTOR":2,"ON":true}; only physical MANUAL, remote enable and safety conditions |
| GET | /PUMP_CONFIG | Active source, next-boot source and fixed thresholds |
| POST | /PUMP_CONFIG | {"SOURCE":"FLOAT_ONLY"} or ULTRASONIC_ONLY / COMBINED; physical OFF, saved to NVS, applies next boot |
| GET | /PUMP_METER_CONFIG | Meter settings |
| POST | /PUMP_METER_CONFIG | Model, device address, baud, parity, stop bits, poll interval (see below) |
| GET | /PUMP_LOG | Recent complete activity rows; optional OLD=1 or OFFSET=0 |
| GET | /PUMP_RUN_LOG | Recent complete motor run rows; optional OLD=1 or OFFSET=0 |
| GET | /PUMP_DAILY?DATE=20261221 | Specific day; DATE=UNDATED supported; without date current day |
| GET | /PUMP_DAILY?DATE=20261221&OFFSET=0 | Read from start, use returned X-Next-Offset for next page |
| POST | /LOGOUT | Existing token revocation |

Response pages are at most 8192 bytes. OFFSET=0 includes header. Follow X-Next-Offset until it reaches X-File-Size; the active file can grow and rotate between calls. Default recent tail excludes a partial first and last row. Pump data is served through the protected PUMP_STATUS API; the existing WebSocket/DCN live stream is unchanged in content, with a mutex-protected snapshot fix. No supplied frontend files were available to edit.

### Meter example (disabled by default)
```json
{"MODEL":"EM2M","ADDRESS":1,"BAUD":9600,"PARITY":0,"STOP_BITS":1,"POLL_MS":2000}
```
MODEL: DISABLED / EM368 / EM2M; PARITY 0 none, 1 even, 2 odd. Profiles derived from original user firmware, not verified against exact physical meter/CT configuration. EM368 legacy 18-register block only provides kWh, kW and PF, not V/I; omitted values are null/blank. EM2M uses 34-register block. No guessed Trinity register scales or profiles. Use the meter's manual, verify unit/word order and CT scaling against meter display and reference load. PUMP_METER settings independently saved to NVS, settings changes invalidate previous meter cache. A sample >10 seconds old is stale even if a longer polling interval was configured. The existing S3 RS485 pins are TX17 RX18 DE9 RE8, receiver enable assumed active-low (0) and UART RTS controls DE; verify PCB circuitry. One feeder meter is not individual-pump energy measurement.

## Reporting
- /sdcard/PUMP_ACTIVITY_V3.csv and _OLD: reset reason, login, user/config change, remote request and mode, sensor, switch, alarm, relay, energy freshness and errors.
- /sdcard/PUMP_RUN_V3.csv and _OLD: per-motor start and end time, monotonic interval in ms, meter snapshot and output uncertainty.
- /sdcard/PUMP_DAY_YYYYMMDD.csv and PUMP_DAY_UNDATED.csv: cumulative command milliseconds for each motor; checkpoint on transitions and every 60 seconds; last row is the daily total, previous rows are checkpoints, do NOT sum rows.
- Activity/run rotate at approximately 2 MiB with one retained predecessor; archive periodically for full history.
- Each event captures last valid meter snapshot if fresh, not a synchronous new Modbus read triggered by every event. This prevents event traffic from disrupting control.
- Runtime is a **confirmed expander relay-command interval, not measured actual motor run**. Add auxiliary contact/current feedback to report true run time or detect welded contactor. A common energy meter cannot distinguish individual motor runtime.
- An abrupt reset, SD failure or queue saturation can lose unflushed records; LOG_ERRORS indicates drops. Controlled restart inhibits gate first, attempts stop processing, then a bounded queue flush; a physical power loss is not durable. RTC not set: UNDATED. Clock adjustments use monotonic duration, ambiguous interval assigned to UNDATED.
- Network/status API polls are themselves logged. Use sensible polling (e.g. 2–5 s) and archive report retention.

## Mutex ownership
1. TCA recursive mutex covers complete read/control/write sequences and shadow writes; no bus/SD/HTTP work from ISR.
2. I2C normal mutex for each legacy I2C transaction shared by RTC/TCA/LCD; LCD own driver mutex protects LCD framebuffer. No task holds bus and then takes TCA.
3. Pump normal mutex protects status, ultrasonic/energy snapshots, remote demand, LED flags; SD writes and HTTP sends occur outside it. Motor task never waits on SD or network I/O.
4. SD recursive mutex serializes pump logger, legacy report read/mount/remount and file APIs. Legacy network report reads may hold SD lock, so pump logging can report missed records if SD is unavailable/busy. Pump reports copy bounded data then release before send.
5. RS485 mutex protects full RTU transaction; meter config mutex protects NVS configuration/generation snapshot; no pump task acquires RS485.
6. Legacy live data mutex creates copied JSON before HTTP/websocket output.

## Commissioning matrix (dummy loads, independent electrical safety mandatory)
| Test | Expected |
|---|---|
| Boot with all toggles ON | relays OFF at boot; manual rearm required |
| OFF selector / both contacts active | all relays OFF; invalid contact alarm |
| Manual M3 ON S1 dry | M3 command permitted only with healthy independent hardware dry-run/safety and enable flags |
| AUTO S4 without lower wet floats | block, float fault |
| AUTO rises 3/4/5 ft | staged starts with minimum off and stagger times |
| Drop to below thresholds | staged reverse stops |
| Disconnect TCA, force bad output | independent gate OFF, I/O latched, no stale-shadow LED write |
| Rotate OFF while remote ON | physical OFF wins |
| Disconnect remote client | remote lease expires; motor held OFF |
| Trip hardware overload/E-stop/dry run | real coil chain opens independently; controller detects unhealthy input |
| Remove SD | controller remains safe, LOG_ERRORS and message; records may be missing |
| Break meter comms / wrong CRC | meter invalid and blank fields, pump unaffected |
| RTC change during run | monotonic duration; undated interval if clock jumps |
| Stop/reboot during running interval | checkpoint preserved, no fictitious post-reset runtime |
| Compare actual contactor and meter display | verify independent feedback, relay polarity, CT and real units before commissioning |

## Verification performed
Run `bash tests/run_host_tests.sh` on a Linux host with GCC and Python. See tests/TEST_RESULTS.txt. Six driver/module syntax checks use minimal ESP-IDF API stubs and actual project headers. Test harness exercises pure controller logic, filtered samples, CSV and cumulative runtime, TCA safe init and fault latch, and the new RTU function with fragmented/failing frames. It is not an ESP-IDF link/build or real hardware test. No IDF toolchain or root project build configuration was supplied in this workspace. Some legacy code is unchanged and may require SDK/build fixes. Further field safety, TLS credential and security review, and power-loss/SD stress tests are mandatory.
