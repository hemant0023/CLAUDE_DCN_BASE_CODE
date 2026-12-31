# Logic programs, like in a PLC

A master admin makes logic on the page **Logic builder**, without new firmware. A program is a template with tags and rungs
(ladder). Up to 4 programs run on the ESP32-S3 at the same time (1 on the ESP32 with 4 MB). Each running program is a slave of
this device with the port LOGIC, so its values are on the slave dashboard, in graphs, alarms, batches, reports and the cloud.

Checked in the emulator with simulated chips. **Not tested on a real board.** Start with motors and outputs disconnected.
It does not replace an emergency stop, a safety relay or overload protection: these must work without this device.

## Make a program

1. Logic builder, NEW PROGRAM: empty, or one of the 14 program templates below.
2. ADD TAG for everything the logic reads or switches.
3. ADD RUNG. Choose a component in the toolbar and press a marked place in a rung, or drag it there with the mouse. Without the toolbar:
   `+` adds a contact in series, `+ OR` a parallel branch, `+ AND` goes on after the group, `+ OUTPUT` adds a coil or function block.
   Press an element to change it.
4. SAVE. The device checks everything. A line that it refuses is marked red.
5. RUN. The outputs work at once. LIVE VIEW shows in green where the power goes through, and the present value of each tag.

The card Structured Text (ST) shows the same program as IEC 61131-3 Structured Text, to read, copy and print. It is not an input.

COPY and FILE give a second version or a file, OPEN A FILE takes it into another device.

## Tags

| Kind | What | Where |
|---|---|---|
| INPUT | On or off | C1 to C16 of the TCA9555, or a free GPIO |
| OUTPUT | On or off. INTERLOCK: never on together with other outputs. SAFE: its state while the program is stopped | C1 to C16, or a free GPIO |
| PWM | 0 to 100 %, 5 Hz to 40 kHz | A free GPIO |
| ADC | An analog input, scaled to its unit | ADS1115 channel 1 to 4, or a free GPIO of ADC 1 |
| DAC | An analog output, scaled from its unit | MCP4728 channel 1 to 4 |
| SLAVE | A value of another slave: RS485, RS232, Modbus TCP. With WRITE the program sends it | A stored slave |
| BIT | Memory, or a switch or push button on the web page | Inside |
| NUMBER | Setpoint, parameter or result, with limits | Inside |
| TIMER, COUNTER | Time or count, and their contact | Inside |

KEEP (retentive): the value stays after a power cut. A totalizer is saved about every 60 s, so a power cut can cost the last minute. The words for the API are at the start of `main/LOGIC.h`.

## Components

The words and symbols follow IEC 61131-3. SCALE, BLINK, TONR, HYSTERESIS with two switching points and the math functions with formulas are usual in PLC software but are not all in the standard.

| Group | Components |
|---|---|
| Contacts | NO, NC, rising edge P, falling edge N, signal failure (LOST) |
| Logic gates | AND, OR, NOT, NAND, NOR, XOR, XNOR. The page draws them with contacts, the device knows only contacts |
| Compare | EQ, NE, GT, GE, LT, LE |
| Coils and latches | Output coil, negated coil, set, reset, rising edge coil, falling edge coil, toggle, SR, RS |
| Timers and counters | TON, TOF, TP, TONR (retentive), CTU, CTD |
| Math | MOVE with an expression, and ready ones such as ADD, SUB, MUL, DIV, MOD, MIN, MAX, AVG, ABS, SQRT, POW, LIMIT and SEL |
| Process control | PID, HYSTERESIS, SCALE, RAMP, LAG1, INTEGRAL (totalizer, hour meter), BLINK |

Function blocks in the JSON of a template. TAG is the output. Each parameter is a number, a tag or an expression.

| TYPE | Parameters | What it does |
|---|---|---|
| TON, TOF, TP, TONR | VALUE: preset time in s | Timer. TONR keeps its time until RESET |
| CTU, CTD | VALUE of CTU: preset | Counter |
| MOVE | VALUE: expression | Writes the result |
| SCALE | IN, IN_MIN, IN_MAX, OUT_MIN, OUT_MAX | Linear, limited to its ends |
| HYSTERESIS | IN, ON_AT, OFF_AT | On-off with dead band. ON_AT above OFF_AT: cooling or draining. Below: heating or filling |
| PID | PV, SP, KP, TI, TD, OUT_MIN, OUT_MAX, AUTO, MAN, DIRECT | See below |
| RAMP | IN, UP, DOWN | Follows IN, limited in units per second |
| LAG1 | IN, T | First-order low-pass filter, T in s |
| INTEGRAL | IN, PER_S | Adds IN over the time. PER_S 60: IN is per minute. 3600: IN is per hour. IN 1 with 3600 is an hour meter |
| BLINK | ON_S, OFF_S | Flasher |
| SR, RS | R | Latch. SR: set wins. RS: reset wins |
| NCOIL, PCOIL, FCOIL, TOGGLE | none | Coils |

PID: output = KP * (error + integral of error / TI + TD * change of PV), TI and TD in s, 0 switches that part off. The derivative works on PV and is filtered
with TD / 8. The integral stops at the output limits (anti-windup). AUTO 0 gives MAN, and the change between both is bumpless.
Without DIRECT the output rises when PV is below SP (heating, pressure). DIRECT is for cooling. The tuning values of the templates are only a start: tune at the plant.

When the rung is FALSE: coils, HYSTERESIS and BLINK are off, a PID gives the safe value of its output (OUT_MIN for a number), the others keep their value.
When IN or PV has no value (sensor lost), a PWM or DAC output goes to its safe value.

## Program templates

| Group | Templates |
|---|---|
| Motor control | Direct-on-line (DOL) starter, star-delta starter, forward-reverse starter, VFD speed reference with ramp |
| Pumps and level | Duty-standby pump changeover, tank level control |
| Closed-loop control | Temperature PID control, constant pressure with VFD, fan speed by temperature |
| Alarm handling | Alarm annunciator, 2 points |
| Counting and dosing | Flow totalizer and batch dosing, piece counter with batch stop |
| Sequence control | Fill, mix and drain sequence, conveyor line, 3 belts |

They are in `FRONTEND_UI/src/lib/logicExamples.js`. Check every address, contact type (NO or NC), time and limit against the machine before RUN.

## How it behaves

- All rungs run from the first to the last, again and again. The time for this is CYCLE_MS, 20 to 5000 ms.
- An output has one coil. More conditions for it are branches of one rung. Or it has SET and RESET, in as many rungs as needed.
- A contact of a tag without a value (slave lost, wire broken) is off, also a "is off" contact. The contact "has no value" sees it.
- A calculated value stays as it was when its rung goes off. Write 0 to it in another rung if it must go back.
- Interlock: if both outputs are wanted, the one that is on already stays on.
- After a power cut the programs start by themselves. Values without KEEP begin with their start value.
- A change of a running program stops it for a moment, and its outputs go to their safe state. KEEP values stay.
- A program that is stopped, or whose slave type waits, has its outputs at SAFE. A removed program switches them off.
- A pin belongs to one user only: a program, an alarm, the settings of the board or the water controller. The device refuses a second one and says who has it.
- If the TCA9555 does not answer, its inputs have no value and nothing more is switched on. The device tries again by itself.

## Wiring

### Inputs

An input has a resistor to 3.3 V, so a contact connects the pin to ground. "On while its contact is closed" (INVERT) fits start buttons and
sensors that close. For stop, fault and dry run take a contact that opens, without INVERT: a broken wire then stops the machine too.
24 V signals need an optocoupler or a relay. TODO: CONFIRM the input circuit of the board, it is not known from the drawing.

### ADS1115, four analog inputs, I2C address 0x48

- Supply 3.3 V, not 5 V: with 5 V the I2C level of the ESP32 is too low for it, and its level is too high for the ESP32. ADDR to GND.
- At most 3.3 V at the inputs. The driver measures 0 to 4096 mV with 0.125 mV steps, all four channels about every 20 ms one after the other.
- 4 to 20 mA: 150 ohm (0.1 %) from the input to GND. 600 mV is 4 mA, 3000 mV is 20 mA. Below 300 mV the wire counts as broken.
- 0 to 10 V: divider 22 k and 10 k. 10 V gives 3125 mV. Enter MV_TO 3125.

### MCP4728, four analog outputs, I2C address 0x60

- Supply 3.3 V, for the same reason. LDAC to GND. Its own reference is used: 0 to 2048 mV.
- 0 to 10 V needs an amplifier with factor 4.88 and its own supply. 4 to 20 mA needs a converter module.
- After power on the chip gives the values of its own memory until the program starts. The driver does not write this memory. TODO: CONFIRM on the first chip that it is 0.

### Another chip

`main/ANALOG_CHIPS.c` has one table, CHIPS: name, address, number of channels, and the functions START, READ and WRITE. A new chip is a new line and
two short functions. Programs name only the channel, so they stay as they are.

### GPIO pins

The page shows which pins are free, under "Pins and channels of this board". On the drawing V1.0 the pins 4, 5, 6, 7, 15, 21 and 41 have a use, 14, 47 and 48 have none.
The page shows a note at the pins with a use.

## Storage

Templates, own slave types and KEEP values have their own part of the flash: `templates`, 1 MB. Up to 64 own templates. Templates of an older version are
moved there at the first start. An update over the network does not delete it, but the new partition table itself must be flashed over USB once.
TODO: CONFIRM the numbers 4 programs and 64 templates (`LOGIC_PROGRAMS_MAX` and `TEMPLATES_MAX` in `main/BOARD_CONFIG.h`).
