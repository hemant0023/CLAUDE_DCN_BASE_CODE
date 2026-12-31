# Water controller

Up to 4 float sensors and 3 pump motors. The rules are those of the old project ESP32_WATER_SENSOR_2, now with settings.
**Checked in an emulator and on a computer, never with a real board, pump or sensor.** First tests: motors disconnected, only the relay lamps.

## Switch it on

1. Set OPERATION to WATER_CONTROLLER (page DCN configuration, or `/api/v1/device`) and restart.
2. Set the pins and levels (`/api/v1/water`) and restart. Only the master admin may do this.
3. Look at `/api/v1/water/state`: inputs, mode and STATUS must be right.
4. Set MOTORS_ENABLED. It is off at first, and all relays stay off without it.

## Pages

- **Home**: the template of the water controller. Slides: tank and motors, motors, level and float sensors, selector and switches, motor run time, then the energy meters.
- **Water controller dashboard** (menu: Water dashboard, only while the water controller is the system type): level, state, selector, plant, switches, one card for each motor, level sensors with a graph, run time, energy, settings.

The device shows what it orders: a motor is "Running" when its relay is on. It has no feedback from the contactor.

## Energy meters and other slaves

Energy meters, PID controllers, sensors and Modbus slaves work beside the water controller. The siren system does not. Add the meter as a slave
(type Energy meter), then choose it for its motor: Water dashboard, Settings, MOTOR_METERS. Two ways: one meter for each motor, or one meter for all motors: then choose the same meter for each motor. A meter of several motors shows their power and energy together, not at each motor. Its values come from
ENERGY_METER.c and look like the energy template. Without a chosen meter all energy meters are shown. The rules of the motors never use a meter.

## Which settings work at once

MOTORS_ENABLED, REMOTE_ENABLED, REMOTE_TIME_S and MOTOR_METERS work at once. All other water settings work after a restart, so a running controller keeps its rules.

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
| SELECTOR_MANUAL_PIN, SELECTOR_AUTO_PIN | C5, C16 | Selector. No contact is OFF (REMOTE), both is a fault |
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
- A web order (POST `/api/v1/water/motor`) works only in REMOTE or MANUAL with REMOTE_ENABLED, and ends after REMOTE_TIME_S. Moving the switch of the motor ends it too.
- An error of the TCA9555, or a relay that is not as it should be, switches all motors off until the restart.
- Before each restart of the device the relays go off.

## Selector from the web page

POST `/api/v1/water/mode` with `{"MODE": "REMOTE"}`, or the buttons at "Selector and switches". It needs REMOTE_ENABLED and the right to control the water controller.

| MODE | What counts |
|---|---|
| SELECTOR | The selector at the panel: AUTO, MANUAL, and OFF (REMOTE). This is the standard |
| AUTO | The rules of AUTO |
| MANUAL | The switches at the panel, and START and STOP on the page |
| REMOTE | Only START and STOP on the page. All motors are off at first. A motor stops when the water is below sensor 1, and after REMOTE_TIME_S |
| OFF | All motors off |

- **With the selector at the panel on OFF there is no AUTO and no MANUAL, but with REMOTE_ENABLED the page can start motors.** That place is REMOTE. Turning the selector to OFF stops all motors at once, and none starts until somebody presses START on the page.
- So OFF at the panel does not protect a person who works on a pump. Switch off its supply or open the safety chain. Without REMOTE_ENABLED, OFF is off for the page too.
- A fault of the selector stops all motors, also in REMOTE.
- Moving the selector at the panel ends the choice of the page. Whoever stands at the panel has the control. TODO: CONFIRM
- The choice is kept over a restart. In REMOTE the motors stay off after a restart. If the selector was moved meanwhile, the panel counts. TODO: CONFIRM
- Switching REMOTE_ENABLED off ends the choice too.
- The safety chain, MOTORS_ENABLED, MIN_OFF_S and START_GAP_S always count.
- With HARDWIRED_MANUAL the switches are wired to the motors: MANUAL cannot be chosen on the page, and nothing while the panel is at MANUAL.
- Each change is in the activity log with the user.

## Level

SOURCE is FLOAT_ONLY, ULTRASONIC_ONLY or COMBINED (both, they must agree within MISMATCH_LEVEL). LEVEL_FROM says where the measured level comes from:

- ULTRASONIC: a JSN-SR04T on TRIG_PIN and ECHO_PIN. Its echo has 5 V, so the board needs a voltage divider. SENSOR_HEIGHT is its height above the ground of the tank.
- DEVICE: a value of a connected device, LEVEL_DEVICE and LEVEL_POINT. The value must be in ft: set SCALE of the point (m: 3.2808). Older than LEVEL_TIMEOUT_S counts as not valid.

All levels are in ft with 2 decimals.

## State, `/api/v1/water/state`

MODE (what counts now), CHOICE (of the page), PANEL (selector at the panel), STATUS, ERROR, ALARM, SAFETY (CLOSED, OPEN, NOT CONNECTED), MOTORS_ENABLED, REMOTE_ENABLED, REMOTE_TIME_S, HARDWIRED_MANUAL, SOURCE, LEVEL_FROM, LEVEL (null: not measured),
DISTANCE_CM, HIGH_LEVEL, CRITICAL_LEVEL, MAX_LEVEL, SENSORS (NUMBER, LEVEL, WET) and for each of the MOTORS:

| Name | Value |
|---|---|
| ON, SWITCH, DEMAND | Relay is on, switch is on, the rules want it on |
| WAIT_S | Seconds until it may start |
| REMOTE, REMOTE_LEFT_S | An order from the page counts, seconds until it ends |
| ON_SENSOR, ON_LEVEL, OFF_LEVEL | Where it starts and stops |
| RUN_S, TODAY_S, TOTAL_S, STARTS | This run, today, in all, number of starts |
| METER | Number of its energy meter, 0: none |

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
| 1 | 0 OFF, 1 MANUAL, 2 AUTO, 3 fault, 4 REMOTE |
| 2 to 5 | Sensors 1 to 4 |
| 6 to 8 | Motors 1 to 3 |
| 9, 10 | Alarm, error number |
| 11 to 13 | Minutes today, motors 1 to 3 |
| 14, 16, 18 | Minutes in total, U32 |
| 20 | Distance to the water, 0.1 cm |
| 21 to 23 | Number of starts, begins with 0 again after 65535 |

The run times and starts are saved at each stop and every 10 minutes.
