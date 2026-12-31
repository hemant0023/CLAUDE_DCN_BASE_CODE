// The fields of the lists that the device checks but does not describe with ?SCHEMA=1: devices, templates, log groups, profiles.
const text = (NAME, LABEL, MAX_LENGTH, more) => ({ NAME, LABEL, TYPE: "TEXT", MAX_LENGTH, DEFAULT: "", ...more });
const number = (NAME, LABEL, MIN, MAX, more) => ({ NAME, LABEL, TYPE: "NUMBER", MIN, MAX, DECIMALS: 0, ...more });
const free = (NAME, LABEL, more) => ({ NAME, LABEL, TYPE: "NUMBER", OPTIONAL: true, ...more });
const yes = (NAME, LABEL, more) => ({ NAME, LABEL, TYPE: "BOOL", ...more });
const pick = (NAME, LABEL, OPTIONS, more) => ({ NAME, LABEL, TYPE: "CHOICE", OPTIONS, ...more });

export const CATEGORY_TEXT = {
  ENERGY_METER: "Energy meter", SENSOR: "Sensor", PID_CONTROLLER: "PID controller", INPUT_OUTPUT: "Inputs and outputs",
  WATER_CONTROLLER: "Water controller", OTHER: "Other",
};
export const PORTS = [
  { value: "RS485_1", label: "RS485 port 1" }, { value: "RS485_2", label: "RS485 port 2" },
  { value: "RS485_3", label: "RS485 port 3" }, { value: "RS485_4", label: "RS485 port 4" },
  { value: "RS232", label: "RS232" }, { value: "TCP", label: "Network (Modbus TCP)" }, { value: "BOARD", label: "Pins of this device" },
  { value: "LOGIC", label: "Logic of this device" },
];
export const portText = (port) => PORTS.find((p) => p.value === port)?.label || port;
export const ORDERS = [
  { value: "ABCD", label: "ABCD, most common" }, { value: "CDAB", label: "CDAB, words exchanged" },
  { value: "BADC", label: "BADC, bytes exchanged" }, { value: "DCBA", label: "DCBA, all turned" },
];
export const TYPES = [
  { value: "BOOL", label: "On or off (one bit)" }, { value: "U16", label: "U16, 0 to 65535" }, { value: "I16", label: "I16, with sign" },
  { value: "U32", label: "U32, 2 registers" }, { value: "I32", label: "I32, 2 registers with sign" }, { value: "F32", label: "F32, 2 registers, decimal" },
  { value: "U64", label: "U64, 4 registers" }, { value: "I64", label: "I64, 4 registers with sign" }, { value: "F64", label: "F64, 4 registers, decimal" },
];

export const deviceFields = (templates, views) => [
  text("NAME", "Name", 31, { REQUIRED: true }),
  pick("TEMPLATE", "Template", templates, { REQUIRED: true, HINT: "The kind of device" }),
  pick("PORT", "Connected to", PORTS, { DEFAULT: "RS485_1" }),
  text("HOST", "IP address", 63, { HINT: "Such as 192.168.1.50" }),
  number("TCP_PORT", "TCP port", 1, 65535, { DEFAULT: 502 }),
  number("SLAVE", "Slave address", 0, 255, { DEFAULT: 1, HINT: "As set in the device. On a serial port 1 to 247" }),
  number("SCAN_MS", "Read every", 0, 86400000, { DEFAULT: 0, UNIT: "ms", HINT: "0: as the port is set" }),
  number("TIMEOUT_MS", "Wait for an answer", 0, 10000, { DEFAULT: 0, UNIT: "ms", HINT: "0: as the port is set" }),
  pick("WORD_ORDER", "Word order", [{ value: "", label: "From the template" }, ...ORDERS], { DEFAULT: "", OPTIONAL: true, HINT: "Change it if the values make no sense" }),
  pick("VIEW", "Look on the dashboard", [{ value: "", label: "By its values" }, ...views], { DEFAULT: "", OPTIONAL: true }),
  yes("ENABLED", "Read this device", { DEFAULT: true }),
];
export const deviceHide = (v) => [
  ...(v.PORT === "TCP" ? [] : ["HOST", "TCP_PORT"]),
  ...(v.PORT === "BOARD" ? ["SLAVE", "WORD_ORDER", "TIMEOUT_MS"] : []),
  ...(v.PORT === "LOGIC" ? ["WORD_ORDER", "TIMEOUT_MS"] : []),
];

/** What one device can have different from its template. */
export const OWN_POINT = [
  text("LABEL", "Name", 31),
  text("UNIT", "Unit", 9),
  free("SCALE", "Factor", { HINT: "Value = register x factor + offset" }),
  free("OFFSET", "Offset"),
  number("DECIMALS", "Decimals", 0, 6, { OPTIONAL: true }),
  free("LOW", "Low limit", { HINT: "Below it there is an alarm. Empty: no limit" }),
  free("HIGH", "High limit", { HINT: "Above it there is an alarm. Empty: no limit" }),
  yes("USED", "Read this value"),
];

export const TEMPLATE_FIELDS = (categories) => [
  text("ID", "ID", 15, { REQUIRED: true, HINT: "Letters, digits, _ and -, such as MY-METER" }),
  text("NAME", "Name", 31, { REQUIRED: true }),
  text("MAKER", "Maker", 31),
  pick("CATEGORY", "Kind", categories.map((value) => ({ value, label: CATEGORY_TEXT[value] || value })), { DEFAULT: "OTHER" }),
  pick("WORD_ORDER", "Word order", ORDERS, { DEFAULT: "ABCD", HINT: "For values of 2 and 4 registers" }),
  number("MAX_REGISTERS", "Most registers in one question", 4, 125, { DEFAULT: 60 }),
  number("READ_GAPS", "Unused registers read along", 0, 50, { DEFAULT: 0, HINT: "Makes fewer questions. 0 if the device refuses them" }),
  yes("WRITE_MULTIPLE", "Write one register with function 16", { HINT: "For devices that refuse function 6" }),
  text("NOTE", "Note for the user", 127),
];
export const POINT_FIELDS = [
  text("NAME", "Short name", 15, { REQUIRED: true, HINT: "Letters, digits, _ and -. Used in files and messages" }),
  text("LABEL", "Name", 31),
  text("UNIT", "Unit", 9),
  pick("KIND", "Comes from", [{ value: "REGISTER", label: "A register of the device" }, { value: "FORMULA", label: "A calculation" }], { DEFAULT: "REGISTER" }),
  text("FORMULA", "Calculation", 63, { HINT: "Such as V1 * I1 / 1000. Only names of the lines above it" }),
  pick("FUNCTION", "Read with", [
    { value: 3, label: "3, holding register" }, { value: 4, label: "4, input register" }, { value: 1, label: "1, coil" }, { value: 2, label: "2, input bit" },
  ], { DEFAULT: 3 }),
  number("ADDRESS", "Address", 0, 65535, { DEFAULT: 0, HINT: "As on the line, from 0. 40001 in a manual is mostly 0" }),
  pick("TYPE", "Type", TYPES, { DEFAULT: "U16" }),
  number("BIT", "Bit", 0, 15, { DEFAULT: 0 }),
  pick("WORD_ORDER", "Word order", [{ value: "", label: "As the template" }, ...ORDERS], { DEFAULT: "", OPTIONAL: true }),
  free("SCALE", "Factor", { DEFAULT: 1, HINT: "Value = register x factor + offset" }),
  free("OFFSET", "Offset", { DEFAULT: 0 }),
  number("DECIMALS", "Decimals", 0, 6, { DEFAULT: 0 }),
  yes("DOT", "Decimals come from the controller", { HINT: "From the value with the short name DP" }),
  yes("WRITE", "Can be changed from here"),
  free("MIN", "Smallest value to write"),
  free("MAX", "Largest value to write"),
  free("RAW_MIN", "Smallest good register", { HINT: "Below it the value counts as an error, such as a broken wire" }),
  free("RAW_MAX", "Largest good register"),
  number("SLIDE", "Slide in the live message", 0, 10, { DEFAULT: 0, HINT: "0: on no slide. The headings are SLIDES in the template" }),
];
export const pointHide = (v) =>
  v.KIND === "FORMULA"
    ? ["FUNCTION", "ADDRESS", "TYPE", "BIT", "WORD_ORDER", "SCALE", "OFFSET", "DOT", "WRITE", "MIN", "MAX", "RAW_MIN", "RAW_MAX"]
    : [
        "FORMULA",
        ...(v.TYPE === "BOOL" && +v.FUNCTION > 2 ? [] : ["BIT"]),
        ...(v.TYPE === "BOOL" ? ["SCALE", "OFFSET", "DECIMALS", "DOT", "RAW_MIN", "RAW_MAX"] : []),
        ...(/32|64/.test(v.TYPE) ? [] : ["WORD_ORDER"]),
        ...(v.WRITE ? [] : ["MIN", "MAX"]),
      ];
export const COMMAND_FIELDS = [
  text("NAME", "Short name", 15, { REQUIRED: true }),
  text("LABEL", "Text on the button", 31),
  pick("FUNCTION", "Write with", [{ value: 5, label: "5, one coil" }, { value: 6, label: "6, one register" }, { value: 16, label: "16, registers" }], { DEFAULT: 6 }),
  number("ADDRESS", "Address", 0, 65535, { DEFAULT: 0 }),
  number("VALUE", "Value", 0, 65535, { DEFAULT: 1 }),
];

export const GROUP_FIELDS = [
  text("NAME", "Name", 15, { REQUIRED: true, HINT: "Letters, digits, _ and -. Also the name of the folder" }),
  number("EVERY_S", "Save every", 0, 86400, { DEFAULT: 0, UNIT: "s", HINT: "0: as set below on this page" }),
  yes("ENABLED", "In use", { DEFAULT: true }),
  yes("ON_CHANGE", "Save also when a value changes"),
  yes("SD_CARD", "Save on the SD card", { DEFAULT: true }),
  yes("MQTT", "Send with MQTT"),
  yes("HTTP", "Send to the HTTP server"),
];

export const PROFILE_FIELDS = [
  text("NAME", "Name", 31, { REQUIRED: true }),
  free("TOLERANCE", "Near enough", { DEFAULT: 0, HINT: "A hold time starts when the actual value is this near. 0: at once" }),
  number("REPEAT", "Run it", 1, 10000, { DEFAULT: 1, UNIT: "times" }),
  free("END_DELAY_MIN", "Process end delay", { DEFAULT: 5, UNIT: "min", HINT: "Time at the last set value, then the output stops" }),
  free("END_VALUE", "Set value after the end", { HINT: "Empty: the last one stays" }),
  number("WRITE_EVERY_S", "Send a new set value every", 5, 3600, { DEFAULT: 60, UNIT: "s", HINT: "Some controllers wear out if this is short" }),
  text("POINT", "Short name of the set value", 15, { DEFAULT: "SV" }),
  text("ACTUAL", "Short name of the actual value", 15, { DEFAULT: "PV" }),
  yes("CONTINUE", "Go on after a power cut", { DEFAULT: true }),
  number("RESUME_WITHIN_MIN", "Profile time up: longest power cut", 0, 1440, { DEFAULT: 30, UNIT: "min", HINT: "0: always goes on. After a longer cut the profile is over and the output stops" }),
];
