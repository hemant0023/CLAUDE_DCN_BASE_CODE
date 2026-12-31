/*
 * SENSOR.c
 *
 * Ready templates of the category sensor. Every other sensor with 4-20 mA or 0-10 V works through an analogue input
 * module: the device sets label, unit, SCALE and OFFSET for each channel. See docs/TEMPLATES.md. None was tested with
 * a real sensor.
 */
#include "APP_DEVICE.h"

/* clang-format off */
/* RAW_MIN 3600: below 3.6 mA the wire is broken or the sensor is defective, so there is no value. */
#define CHANNEL_MA(NAME_, LABEL_, ADDRESS_) \
    {"NAME": NAME_, "LABEL": LABEL_, "UNIT": "mA", "FUNCTION": 4, "ADDRESS": ADDRESS_, "SCALE": 0.001, "DECIMALS": 3, "RAW_MIN": 3600, "RAW_MAX": 21000}
#define CHANNEL_V(NAME_, LABEL_, ADDRESS_) \
    {"NAME": NAME_, "LABEL": LABEL_, "UNIT": "V", "FUNCTION": 4, "ADDRESS": ADDRESS_, "SCALE": 0.001, "DECIMALS": 3}

const char *const SENSOR_TEMPLATES[] = {
TEMPLATE_TEXT({"ID": "XY-MD02", "NAME": "SHT20 temperature, humidity", "MAKER": "XY-MD02", "CATEGORY": "SENSOR",
  "NOTE": "Default 9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "FUNCTION": 4, "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "H", "LABEL": "Relative humidity", "UNIT": "%", "FUNCTION": 4, "ADDRESS": 2, "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT_WITH_MACROS({"ID": "WS-AI8-420", "NAME": "8-channel AI module, 4-20 mA", "MAKER": "Waveshare", "CATEGORY": "SENSOR",
  "NOTE": "Commissioning: send RANGE_1 to RANGE_8 once for each used channel and set the jumpers to current.",
  "POINTS": [CHANNEL_MA("AI1", "Analog input 1", 0), CHANNEL_MA("AI2", "Analog input 2", 1), CHANNEL_MA("AI3", "Analog input 3", 2),
             CHANNEL_MA("AI4", "Analog input 4", 3), CHANNEL_MA("AI5", "Analog input 5", 4), CHANNEL_MA("AI6", "Analog input 6", 5),
             CHANNEL_MA("AI7", "Analog input 7", 6), CHANNEL_MA("AI8", "Analog input 8", 7)],
  "COMMANDS": [
    {"NAME": "RANGE_1", "LABEL": "Set input 1 to 4-20 mA", "ADDRESS": 4096, "VALUE": 3},
    {"NAME": "RANGE_2", "LABEL": "Set input 2 to 4-20 mA", "ADDRESS": 4097, "VALUE": 3},
    {"NAME": "RANGE_3", "LABEL": "Set input 3 to 4-20 mA", "ADDRESS": 4098, "VALUE": 3},
    {"NAME": "RANGE_4", "LABEL": "Set input 4 to 4-20 mA", "ADDRESS": 4099, "VALUE": 3},
    {"NAME": "RANGE_5", "LABEL": "Set input 5 to 4-20 mA", "ADDRESS": 4100, "VALUE": 3},
    {"NAME": "RANGE_6", "LABEL": "Set input 6 to 4-20 mA", "ADDRESS": 4101, "VALUE": 3},
    {"NAME": "RANGE_7", "LABEL": "Set input 7 to 4-20 mA", "ADDRESS": 4102, "VALUE": 3},
    {"NAME": "RANGE_8", "LABEL": "Set input 8 to 4-20 mA", "ADDRESS": 4103, "VALUE": 3}]}),
TEMPLATE_TEXT_WITH_MACROS({"ID": "WS-AI8-V", "NAME": "8-channel AI module, voltage", "MAKER": "Waveshare", "CATEGORY": "SENSOR",
  "NOTE": "0-5 V, the version B has 0-10 V. Set the jumpers to voltage.",
  "POINTS": [CHANNEL_V("AI1", "Analog input 1", 0), CHANNEL_V("AI2", "Analog input 2", 1), CHANNEL_V("AI3", "Analog input 3", 2),
             CHANNEL_V("AI4", "Analog input 4", 3), CHANNEL_V("AI5", "Analog input 5", 4), CHANNEL_V("AI6", "Analog input 6", 5),
             CHANNEL_V("AI7", "Analog input 7", 6), CHANNEL_V("AI8", "Analog input 8", 7)]}),
TEMPLATE_TEXT({"ID": "UT-1403", "NAME": "Temperature, humidity sensor", "MAKER": "UNITECH", "CATEGORY": "SENSOR",
  "NOTE": "Addresses from the old project of EMERTECH.",
  "POINTS": [
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "H", "LABEL": "Relative humidity", "UNIT": "%", "ADDRESS": 1, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OFF_T", "LABEL": "Temperature offset", "UNIT": "°C", "ADDRESS": 4, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "OFF_H", "LABEL": "Humidity offset", "UNIT": "%", "ADDRESS": 5, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "S-PH-01", "NAME": "pH and temperature transmitter", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "Default 9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "PH", "LABEL": "pH value", "UNIT": "pH", "FUNCTION": 4, "ADDRESS": 1, "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "S-EC-01", "NAME": "EC, TDS, salinity transmitter", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "Default 9600 baud, no parity, address 1. The sensor calculates TDS and salinity from the conductivity.",
  "POINTS": [
    {"NAME": "TDS", "LABEL": "Total dissolved solids (TDS)", "UNIT": "mg/L", "FUNCTION": 4, "ADDRESS": 4},
    {"NAME": "EC", "LABEL": "Electrical conductivity (EC)", "UNIT": "µS/cm", "FUNCTION": 4, "ADDRESS": 2},
    {"NAME": "SAL", "LABEL": "Salinity", "UNIT": "mg/L", "FUNCTION": 4, "ADDRESS": 3},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "FUNCTION": 4, "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "WTVB01", "NAME": "WTVB01-485 vibration sensor", "MAKER": "WitMotion", "CATEGORY": "SENSOR",
  "NOTE": "Default 9600 baud, no parity, address 80.",
  "POINTS": [
    {"NAME": "VX", "LABEL": "Vibration velocity X", "UNIT": "mm/s", "ADDRESS": 58, "TYPE": "I16"},
    {"NAME": "VY", "LABEL": "Vibration velocity Y", "UNIT": "mm/s", "ADDRESS": 59, "TYPE": "I16"},
    {"NAME": "VZ", "LABEL": "Vibration velocity Z", "UNIT": "mm/s", "ADDRESS": 60, "TYPE": "I16"},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 64, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "DX", "LABEL": "Vibration displacement X", "UNIT": "µm", "ADDRESS": 65, "TYPE": "I16"},
    {"NAME": "DY", "LABEL": "Vibration displacement Y", "UNIT": "µm", "ADDRESS": 66, "TYPE": "I16"},
    {"NAME": "DZ", "LABEL": "Vibration displacement Z", "UNIT": "µm", "ADDRESS": 67, "TYPE": "I16"},
    {"NAME": "FX", "LABEL": "Vibration frequency X", "UNIT": "Hz", "ADDRESS": 68, "TYPE": "I16"},
    {"NAME": "FY", "LABEL": "Vibration frequency Y", "UNIT": "Hz", "ADDRESS": 69, "TYPE": "I16"},
    {"NAME": "FZ", "LABEL": "Vibration frequency Z", "UNIT": "Hz", "ADDRESS": 70, "TYPE": "I16"}]}),
TEMPLATE_TEXT({"ID": "WT-GYRO", "NAME": "Inclination and gyro sensor", "MAKER": "WitMotion", "CATEGORY": "SENSOR",
  "NOTE": "For sensors with the standard Modbus protocol of WitMotion. Default 9600 baud, no parity, address 80.",
  "POINTS": [
    {"NAME": "ROLL", "LABEL": "Roll", "UNIT": "°", "ADDRESS": 61, "TYPE": "I16", "SCALE": 0.0054931640625, "DECIMALS": 2},
    {"NAME": "PITCH", "LABEL": "Pitch", "UNIT": "°", "ADDRESS": 62, "TYPE": "I16", "SCALE": 0.0054931640625, "DECIMALS": 2},
    {"NAME": "YAW", "LABEL": "Yaw", "UNIT": "°", "ADDRESS": 63, "TYPE": "I16", "SCALE": 0.0054931640625, "DECIMALS": 2},
    {"NAME": "GX", "LABEL": "Angular velocity X", "UNIT": "°/s", "ADDRESS": 55, "TYPE": "I16", "SCALE": 0.06103515625, "DECIMALS": 1},
    {"NAME": "GY", "LABEL": "Angular velocity Y", "UNIT": "°/s", "ADDRESS": 56, "TYPE": "I16", "SCALE": 0.06103515625, "DECIMALS": 1},
    {"NAME": "GZ", "LABEL": "Angular velocity Z", "UNIT": "°/s", "ADDRESS": 57, "TYPE": "I16", "SCALE": 0.06103515625, "DECIMALS": 1},
    {"NAME": "AX", "LABEL": "Acceleration X", "UNIT": "g", "ADDRESS": 52, "TYPE": "I16", "SCALE": 0.00048828125, "DECIMALS": 3},
    {"NAME": "AY", "LABEL": "Acceleration Y", "UNIT": "g", "ADDRESS": 53, "TYPE": "I16", "SCALE": 0.00048828125, "DECIMALS": 3},
    {"NAME": "AZ", "LABEL": "Acceleration Z", "UNIT": "g", "ADDRESS": 54, "TYPE": "I16", "SCALE": 0.00048828125, "DECIMALS": 3},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 64, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2}]}),
/* Kinds of industrial sensors. The source of each list is in docs/TEMPLATES.md. */
TEMPLATE_TEXT({"ID": "PTA8D08", "NAME": "PT100 RTD input module", "MAKER": "Eletechsup", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1. Inputs 1 to 4 are in the source, the other inputs are not.",
  "POINTS": [
    {"NAME": "T1", "LABEL": "Temperature 1", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T2", "LABEL": "Temperature 2", "UNIT": "°C", "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T3", "LABEL": "Temperature 3", "UNIT": "°C", "ADDRESS": 2, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T4", "LABEL": "Temperature 4", "UNIT": "°C", "ADDRESS": 3, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "QDW90A", "NAME": "QDW90A pressure transmitter", "MAKER": "QDW90A", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1. Set the engineering unit as configured in the transmitter.",
  "POINTS": [
    {"NAME": "P", "LABEL": "Pressure", "UNIT": "MPa", "ADDRESS": 22, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "UNIT", "LABEL": "Unit code", "ADDRESS": 2}]}),
TEMPLATE_TEXT({"ID": "PM200", "NAME": "PM200 submersible level sensor", "MAKER": "Robu PM200", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1. For 3 decimal places in m. Look at DOT and UNIT, and change SCALE.",
  "POINTS": [
    {"NAME": "L", "LABEL": "Level", "UNIT": "m", "ADDRESS": 4, "TYPE": "I16", "SCALE": 0.001, "DECIMALS": 3},
    {"NAME": "DOT", "LABEL": "Decimal point position", "ADDRESS": 3},
    {"NAME": "UNIT", "LABEL": "Unit code, 9 is m", "ADDRESS": 2}]}),
TEMPLATE_TEXT({"ID": "ULTRASONIC-A01", "NAME": "A01 ultrasonic level sensor", "MAKER": "A01", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1. Shows the distance to the surface. Level: SCALE -0.1 and OFFSET as the height in cm.",
  "POINTS": [
    {"NAME": "D", "LABEL": "Distance", "UNIT": "cm", "ADDRESS": 256, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 258, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "L-MAG", "NAME": "Electromagnetic flow meter", "MAKER": "L-MAG", "CATEGORY": "SENSOR",
  "NOTE": "Set the engineering units as configured in the meter. If the values are implausible, set WORD_ORDER to CDAB.",
  "POINTS": [
    {"NAME": "Q", "LABEL": "Flow rate", "UNIT": "m³/h", "FUNCTION": 4, "ADDRESS": 4112, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "V", "LABEL": "Flow velocity", "UNIT": "m/s", "FUNCTION": 4, "ADDRESS": 4114, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "SUM", "LABEL": "Totalized flow", "UNIT": "m³", "FUNCTION": 4, "ADDRESS": 4120, "TYPE": "U32"},
    {"NAME": "EMPTY", "LABEL": "Empty pipe alarm", "FUNCTION": 4, "ADDRESS": 4132},
    {"NAME": "ALARM", "LABEL": "System alarm", "FUNCTION": 4, "ADDRESS": 4133}]}),
TEMPLATE_TEXT({"ID": "TUF-2000", "NAME": "Ultrasonic flow meter", "MAKER": "TUF-2000", "CATEGORY": "SENSOR",
  "WORD_ORDER": "CDAB", "NOTE": "Set the meter to Modbus RTU, its standard is ASCII. If the values are implausible, set WORD_ORDER to ABCD.",
  "POINTS": [
    {"NAME": "Q", "LABEL": "Flow rate", "UNIT": "m³/h", "ADDRESS": 0, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "V", "LABEL": "Flow velocity", "UNIT": "m/s", "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 3},
    {"NAME": "SUM", "LABEL": "Totalized flow", "UNIT": "m³", "ADDRESS": 8, "TYPE": "I32"}]}),
TEMPLATE_TEXT({"ID": "SEN0680", "NAME": "Dissolved oxygen transmitter", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "DO", "LABEL": "Dissolved oxygen", "UNIT": "mg/L", "ADDRESS": 2, "TYPE": "F32", "DECIMALS": 2},
    {"NAME": "SAT", "LABEL": "Oxygen saturation", "UNIT": "%", "ADDRESS": 0, "TYPE": "F32", "SCALE": 100, "DECIMALS": 1},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 4, "TYPE": "F32", "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "S-PH-ORP-01A", "NAME": "pH, ORP, temperature sensor", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "PH", "LABEL": "pH value", "UNIT": "pH", "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "ORP", "LABEL": "Redox potential (ORP)", "UNIT": "mV", "ADDRESS": 2, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "RS-ORP-N01", "NAME": "ORP transmitter", "MAKER": "Renke", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "ORP", "LABEL": "Redox potential (ORP)", "UNIT": "mV", "ADDRESS": 0, "TYPE": "I16"}]}),
TEMPLATE_TEXT({"ID": "S-DTS210-01", "NAME": "Turbidity transmitter", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity. Its address is 1 or 50, the manual has both.",
  "POINTS": [
    {"NAME": "TURB", "LABEL": "Turbidity", "UNIT": "NTU", "ADDRESS": 257, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 256, "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "SEN0712", "NAME": "Residual chlorine transmitter", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "CL", "LABEL": "Residual chlorine", "UNIT": "mg/L", "ADDRESS": 0, "SCALE": 0.01, "DECIMALS": 2}]}),
TEMPLATE_TEXT({"ID": "SEN0659", "NAME": "CO2 transmitter 400-5000 ppm", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "CO2", "LABEL": "CO2 concentration", "UNIT": "ppm", "ADDRESS": 0}]}),
TEMPLATE_TEXT({"ID": "SEEED-O2", "NAME": "Oxygen (O2) transmitter", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "O2", "LABEL": "Oxygen concentration", "UNIT": "%", "ADDRESS": 3, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "PA", "LABEL": "Barometric pressure", "UNIT": "mbar", "ADDRESS": 2, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "H2SWS", "NAME": "H2S gas, temperature, humidity", "MAKER": "Renke", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1. Not a gas safety device for personal protection.",
  "POINTS": [
    {"NAME": "H2S", "LABEL": "H2S concentration", "UNIT": "ppm", "ADDRESS": 2},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "H", "LABEL": "Relative humidity", "UNIT": "%", "ADDRESS": 0, "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "RS-FSXCS", "NAME": "Weather station", "MAKER": "Renke", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1. Which values there are depends on the type.",
  "POINTS": [
    {"NAME": "WS", "LABEL": "Wind speed", "UNIT": "m/s", "ADDRESS": 500, "SCALE": 0.01, "DECIMALS": 2},
    {"NAME": "WD", "LABEL": "Wind direction", "UNIT": "°", "ADDRESS": 503},
    {"NAME": "T", "LABEL": "Temperature", "UNIT": "°C", "ADDRESS": 505, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "H", "LABEL": "Relative humidity", "UNIT": "%", "ADDRESS": 504, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "NOISE", "LABEL": "Sound level", "UNIT": "dB", "ADDRESS": 506, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "PM25", "LABEL": "PM2.5", "UNIT": "µg/m³", "ADDRESS": 507},
    {"NAME": "PM10", "LABEL": "PM10", "UNIT": "µg/m³", "ADDRESS": 508},
    {"NAME": "PA", "LABEL": "Barometric pressure", "UNIT": "kPa", "ADDRESS": 509, "SCALE": 0.1, "DECIMALS": 1},
    {"NAME": "LUX", "LABEL": "Illuminance", "UNIT": "lx", "ADDRESS": 510, "TYPE": "U32"},
    {"NAME": "RAIN", "LABEL": "Rainfall", "UNIT": "mm", "ADDRESS": 513, "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "SEN0483", "NAME": "Wind speed sensor", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 2.",
  "POINTS": [
    {"NAME": "WS", "LABEL": "Wind speed", "UNIT": "m/s", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "SEN0482", "NAME": "Wind direction sensor", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 2.",
  "POINTS": [
    {"NAME": "WD", "LABEL": "Wind direction", "UNIT": "°", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "RS-ZS-N01", "NAME": "Noise level transmitter", "MAKER": "Renke", "CATEGORY": "SENSOR",
  "NOTE": "4800 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "NOISE", "LABEL": "Sound level", "UNIT": "dB", "ADDRESS": 0, "SCALE": 0.1, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "SEN0644", "NAME": "Illuminance (light) sensor", "MAKER": "DFRobot", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1.",
  "POINTS": [
    {"NAME": "LUX", "LABEL": "Illuminance", "UNIT": "lx", "ADDRESS": 2, "TYPE": "U32", "SCALE": 0.001, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "S-SOIL-MT-02", "NAME": "Soil moisture, temperature", "MAKER": "Seeed", "CATEGORY": "SENSOR",
  "NOTE": "9600 baud, no parity, address 1. Verify the moisture reading once, the manual has two scales.",
  "POINTS": [
    {"NAME": "M", "LABEL": "Soil moisture", "UNIT": "%", "ADDRESS": 1, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 1},
    {"NAME": "T", "LABEL": "Soil temperature", "UNIT": "°C", "ADDRESS": 0, "TYPE": "I16", "SCALE": 0.01, "DECIMALS": 1}]}),
TEMPLATE_TEXT({"ID": "QL-MT01", "NAME": "Weighing transmitter", "MAKER": "QL-MT01", "CATEGORY": "SENSOR",
  "NOTE": "Set SCALE 0.1, 0.01 or 0.001 as the display has decimal places.",
  "POINTS": [
    {"NAME": "NET", "LABEL": "Net weight", "UNIT": "kg", "ADDRESS": 1, "TYPE": "I16"},
    {"NAME": "GROSS", "LABEL": "Gross weight", "UNIT": "kg", "ADDRESS": 2, "TYPE": "I16"}]}),
TEMPLATE_TEXT({"ID": "DHR", "NAME": "DHR laser distance sensor", "MAKER": "Hinson", "CATEGORY": "SENSOR",
  "NOTE": "115200 baud, no parity, address 127. Verify the reading once, the resolution can be set in the sensor.",
  "POINTS": [
    {"NAME": "D", "LABEL": "Distance", "UNIT": "mm", "FUNCTION": 4, "ADDRESS": 1000, "TYPE": "U32", "SCALE": 0.1, "DECIMALS": 1}]}),
NULL};
