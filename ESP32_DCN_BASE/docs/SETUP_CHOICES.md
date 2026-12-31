# Choices of the step by step setup

The choices are JSON files in `SERVER/SETUP`, one file for each type. They go into the flash (SPIFFS) of the ESP32
together with the web pages. The page DCN configuration builds its steps from them. No C code has to be changed.

| File | Type |
|---|---|
| ENERGY_METER.json | Energy meter: make, model |
| PID_CONTROLLER.json | PID controller: make, model |
| SENSORS.json | Sensors: kind of sensor, model |
| CUSTOM_CONTROLLER.json | Custom controller: made for one project |
| MODBUS.json | Modbus RTU / ASCII / TCP with own registers |
| WATER_CONTROLLER.json | Water controller, shown under Custom controller |
| SIREN_SYSTEM.json | Siren system, shown under Custom controller (not ready yet) |

`GROUP` in the first level of a file puts a type under another one: `"GROUP": "CUSTOM_CONTROLLER"`.

**Without a file:** the page Slave types (master admin) makes own types with the same questions and answers. They are saved in the device and stay after an
update of the web pages. A ready type can be copied there, not changed. FILE saves a type in the form of these files.

## Add an option

Copy a line in the list `OPTIONS` and change it. Example: a new model of Selec in `ENERGY_METER.json`:

    {"ID": "MFM374", "LABEL": "MFM374", "TEMPLATE": "MFM384", "NOTE": "3 phases"}

- `ID`: a short code, letters, digits, `_` and `-`. Each ID only once in its list.
- `LABEL`: what the page shows. `NOTE`: a small explanation, can be left out.
- `TEMPLATE`: the register list that is used. It must exist in the device, see the page Templates.
  The name above is only an example: the registers of the new device must really be the same as in that template.

## Add a sub category

An option can have `STEPS` of its own. They come right after the option is chosen. Example: a new make with two models:

    {
      "ID": "ABB",
      "LABEL": "ABB",
      "STEPS": [
        {
          "ID": "MODEL",
          "LABEL": "Model",
          "OPTIONS": [
            {"ID": "B23", "LABEL": "B23", "TEMPLATE": "ABB-B23"},
            {"ID": "B24", "LABEL": "B24", "TEMPLATE": "ABB-B24"}
          ]
        }
      ]
    }

Up to 5 steps can follow inside each other.

## Add a type

Make a new file, such as `SERVER/SETUP/WEIGHING.json`. The name of the file and the first `ID` must be the same, in
capital letters, up to 19 characters:

    {
      "ID": "WEIGHING",
      "LABEL": "Weighing scale",
      "NOTE": "Weight over Modbus",
      "STEPS": [
        {
          "ID": "MAKE",
          "LABEL": "Make",
          "OPTIONS": [
            {
              "ID": "OWN",
              "LABEL": "Own values",
              "SET": {"PROTOCOL": "MODBUS_RTU", "BAUD_RATE": 9600, "PARITY": "NONE"},
              "DEFAULT": {
                "POINTS": [
                  {"NAME": "WEIGHT", "LABEL": "Weight", "UNIT": "kg", "FUNCTION": 3, "ADDRESS": 0, "TYPE": "U16"}
                ]
              }
            }
          ]
        }
      ]
    }

- `SET`: values that are set by themselves: PORT (`TCP`, `BOARD`, or `LOGIC` with the TEMPLATE of a logic program), PROTOCOL (`MODBUS_RTU`, `MODBUS_ASCII`),
  BAUD_RATE, PARITY (`NONE`, `EVEN`, `ODD`), DATA_BITS, STOP_BITS, SCAN_MS, TIMEOUT_MS, WORD_ORDER.
- `DEFAULT`: the first values of a device without a template. The person can change them on the page.

## Rules

- A comma between two options, and no comma after the last one. No comments in the file.
- Longest texts: `ID` 23 characters, `LABEL` and the `NAME` of a value 31, `NOTE` 95. A letter such as ° counts as 2.
- A file can have up to 32 KB and 400 options.
- If a file has a mistake, only this type cannot be chosen. The page shows the reason, the other types go on.
- The files go into the ESP32 with the web pages: build and flash the project, or update the web pages.
