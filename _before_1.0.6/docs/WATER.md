# Water controller

Up to 4 float sensors and 3 pump motors. The rules are those of the old project ESP32_WATER_SENSOR_2, now with settings.
**Checked in an emulator and on a computer, never with a real board, pump or sensor.** First tests: motors disconnected, only the relay lamps.

## Switch it on

1. Set OPERATION to WATER_CONTROLLER (page DCN configuration, or `/api/v1/device`) and restart.
2. Set the pins and levels (`/api/v1/water`) and restart. Only the master admin may do this.
3. Look at `/api/v1/water/state`: inputs, mode and STATUS must be right.
4. Set MOTORS_ENABLED. It is off at first, and all relays stay off without it.

MOTORS_ENABLED and REMOTE_ENABLED work at once. All other water settings work after a restart, so a running controller keeps its rules.

## Safety chain

The motors run only if GATE_PIN, HEARTBEAT_PIN and SAFETY_PIN are all set (-1 is "not set") and the safety input is on.

| Pin | Direction | What it does |
|---|---|---|
| GATE_PIN | output | 1: the relays may get their power. 0 at the start and after each error |
| HEARTBEAT_PIN | output | Changes with each round of the control, about every 100 ms. An outside watchdog must cut the relay power when it stops |
| SAFETY_PIN | input | 1: the chain is closed. 0: all motors off, STATUS SAFETY INTERLOCK |

Without these three pins no motor starts. TODO: CONFIRM the pins, and that this chain exists on the relay board.
The program alone does not make a pump safe. Overload protection, emergency stop and dry-run protection must work without it.

## Pins of the TCA9555

C1 to C8 are P00 to P07 of the chip, C9 to C16 are P10 to P17. 0 is "not used".

| Setting | Standard | |
|---|---|---|
| SENSOR_PINS | C1 to C4 | Float sensors, the lowest first |
| SELECTOR_MANUAL_PIN, SELECTOR_AUTO_PIN | C5, C16 | Selector. No contact is OFF, both is a fault |
| SWITCH_PINS | C6 to C8 | One switch for each motor, in MANUAL |
| RELAY_PINS | C9 to C11 | Motor relays |
| (fixed) | C12 to C14 | Lamps of the device |
| ALARM_PIN | C15 | Alarm |
| INPUT_ACTIVE_LOW, RELAY_ACTIVE_LOW, ALARM_ACTIVE_LOW | on | On is level 0 |
| EXPANDER_ADDRESS | 32 (0x20) | I2C address of the chip, 32 to 39 |

**The board DCN_ESP32 V1.0 already has a TCA9555 at 0x20** with its keys and lamps. A second module needs another address: connect its A0, A1
or A2 to 3.3 V and set EXPANDER_ADDRESS to the same number (A0 is +1, A1 is +2, A2 is +4). The LCD must have another address.

## Rules

- AUTO with FLOAT_ONLY: a motor runs while its sensor (ON_SENSORS) and all sensors below it are wet. OFF_LEVELS is not used.
- AUTO with a measured level: a motor starts at the level of its sensor and stops at its OFF_LEVELS. With COMBINED the float must be wet too for the start.
- A motor runs in AUTO only if the motor before it is wanted too. After a stop it waits MIN_OFF_S. Two starts are at least START_GAP_S apart.
- MANUAL: the switch of the motor. A switch that is on already does nothing, it must go off and on. **MANUAL does not look at the water level.**
- A web order (POST `/api/v1/water/motor`) works only in MANUAL with REMOTE_ENABLED, and ends after REMOTE_TIME_S.
- An error of the TCA9555, or a relay that is not as it should be, switches all motors off until the restart.
- Before each restart of the device the relays go off.

## Level

SOURCE is FLOAT_ONLY, ULTRASONIC_ONLY or COMBINED (both, they must agree within MISMATCH_LEVEL). LEVEL_FROM says where the measured level comes from:

- ULTRASONIC: a JSN-SR04T on TRIG_PIN and ECHO_PIN. Its echo has 5 V, so the board needs a voltage divider. SENSOR_HEIGHT is its height above the ground of the tank.
- DEVICE: a value of a connected device, LEVEL_DEVICE and LEVEL_POINT. The value must be in ft: set SCALE of the point (m: 3.2808). Older than LEVEL_TIMEOUT_S counts as not valid.

All levels are in ft with 2 decimals.

## Error numbers

| ERROR | STATUS |
|---|---|
| 0 | NORMAL |
| 1 | TCA I2C ERROR |
| 2 | SELECTOR FAULT |
| 3 | SAFETY INTERLOCK |
| 4 | WAITING FOR INPUT |
| 5 | FLOAT SEQUENCE: a higher sensor is wet and a lower one is dry |
| 6 | LEVEL MISMATCH |
| 7 | CRITICAL LEVEL |
| 8 | HIGH LEVEL |
| 9 | LEVEL NOT VALID |
| 10 | LOW LEVEL |

In MANUAL the STATUS can also be a warning, such as MANUAL LOW WARNING.

## Save and send the values

Make a device with template WATER and PORT "BOARD". Then the data log, MQTT and HTTP treat the controller like any other device. The registers can only be read.

| Register | Value |
|---|---|
| 0 | Level, 0.01 ft |
| 1 | 0 OFF, 1 MANUAL, 2 AUTO, 3 fault |
| 2 to 5 | Sensors 1 to 4 |
| 6 to 8 | Motors 1 to 3 |
| 9, 10 | Alarm, error number |
| 11 to 13 | Minutes today, motors 1 to 3 |
| 14, 16, 18 | Minutes in total, U32 |
| 20 | Distance to the water, 0.1 cm |
| 21 to 23 | Number of starts, begins with 0 again after 65535 |

The run times and starts are saved at each stop and every 10 minutes.
