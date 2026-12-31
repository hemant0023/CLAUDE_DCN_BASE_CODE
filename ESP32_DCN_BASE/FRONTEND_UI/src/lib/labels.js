// The words for the names that the device uses. labels.json comes from docs/SETTINGS.md, see tools/labels.mjs.
import fromDocument from "./labels.json";

const MORE = {
  wifi: { DNS_1: "First DNS server", DNS_2: "Second DNS server" },
  communication: { UART2_USE: "Module on serial port 2 (UART2)" },
  lora: { LORA_CONNECTION: "LoRa module connected with" },
  "web-server": {
    HTTPS_PORT: "HTTPS port", HTTP_REDIRECT: "Send browsers from http to https", HTTP_PORT: "HTTP port", WAIT_S: "Time limit of a request",
    CLIENT_CHECK: "Only clients with a certificate", KEEP_ALIVE: "Keep alive: ask silent clients whether they are still there", KEEP_ALIVE_S: "Ask after",
    CONNECTIONS: "Open connections", CONNECTIONS_MAX: "Most connections", HEADER_MAX_BYTES: "Longest header of a request (bytes)",
  },
  "cloud-server": {
    ENABLED: "Cloud server", PROTOCOL: "Protocol", SERVER_URL: "Server address", PORT: "Port", CLIENT_ID: "Client ID", CLOUD_DEVICE_ID: "Node ID", USER_NAME: "User name",
    SECRET: "Password or token", BASE_TOPIC: "Base topic", SYNC_INTERVAL_S: "Send the state of the DCN every", TIMEOUT_MS: "Time limit", MAX_RETRY: "Tries",
    VERIFY_SERVER: "Check the server's certificate", KEEP_ALIVE_S: "Keep alive", REMOTE_USER: "User for remote access",
  },
  mqtt: {
    TRANSPORT: "Connection", KEEP_ALIVE_S: "Keep alive", ONLINE_STATE: "Tell the broker ONLINE and OFFLINE", TIMEOUT_MS: "Time limit", BUFFER_BYTES: "Message buffer",
    WS_PATH: "WebSocket path",
  },
  http: { KEEP_ALIVE: "Keep the connection open between two messages", HEADER_BYTES: "Longest header" },
  debug: {
    TCA_DEBUG: "TCA", UART_DEBUG: "UART", MODBUS_DEBUG: "MODBUS", HTTP_SERVER_DEBUG: "Web server", MQTT_DEBUG: "MQTT", REPORT_DEBUG: "Reports", HEAP_DEBUG: "Memory",
    SYSTEM_DEBUG: "SYSTEM", WDT_DEBUG: "Watchdog", MDNS_DEBUG: "mDNS", PROFILE_DEBUG: "Profile", SOFT_ALARM_DEBUG: "Alarms",
    DATE_TIME_DEBUG: "Clock",
  },
  alarms: {
    HOOTER: "Output of the hooter", HOOTER_BUTTON: "Feedback button of the hooter",
    SMTP_HOST: "Mail server", SMTP_PORT: "Mail server port", SMTP_USER: "Mail server user", SMTP_SECRET: "Mail server password",
    SMTP_FROM: "Sender address",
  },
  logging: { DEVICE_STORAGE_RATE: "Send values to the cloud server every" },
  "slave-communication": {
    COMM_ERROR_BLOCK: "Communication error block: stop sending to a slave with too many errors", MAX_ERROR_COUNT: "Max error count, one after the other",
    TEST_AGAIN_S: "Test a blocked slave again every (0: only with COMM RESET)",
  },
  "update/settings": { SERVER_URL: "Address of the update file", AUTO_SEARCH: "Search by itself", SEARCH_HOURS: "Search every" },
  water: {
    SENSOR_COUNT: "Number of float sensors", MOTOR_COUNT: "Number of motors", SENSOR_PINS: "Pins of the sensors",
    RELAY_PINS: "Pins of the motor relays", SWITCH_PINS: "Pins of the motor switches", SELECTOR_MANUAL_PIN: "Selector pin for MANUAL",
    SELECTOR_AUTO_PIN: "Selector pin for AUTO", ALARM_PIN: "Alarm pin", INPUT_ACTIVE_LOW: "An input is on at level 0",
    RELAY_ACTIVE_LOW: "A relay is on at level 0", ALARM_ACTIVE_LOW: "The alarm is on at level 0", HIGH_LEVEL: "High level",
    CRITICAL_LEVEL: "Critical level", MAX_LEVEL: "Highest possible level", MIN_OFF_S: "Pause of a motor after a stop",
    START_GAP_S: "Time between two starts", LEVEL_DEVICE: "Number of the device with the level", LEVEL_POINT: "Name of its value",
    LEVEL_TIMEOUT_S: "Oldest age of the level", TRIG_PIN: "Ultrasonic sensor, trigger pin", ECHO_PIN: "Ultrasonic sensor, echo pin",
    SAMPLE_COUNT: "Measurements for one level", MIN_VALID_SAMPLES: "Good measurements needed", OUTLIER_CM: "Leave out a measurement that is off by",
    SOUND_SPEED: "Speed of sound", GATE_PIN: "Safety chain, gate pin", HEARTBEAT_PIN: "Safety chain, heartbeat pin",
    SAFETY_PIN: "Safety chain, safety input pin", MOTOR_METERS: "Energy meter of each motor",
  },
  "report-settings": {
    LOGO: "Logo", LOGO_PLACE: "Place of the logo", HEADER_NAME: "Company or site name", HEADER_LINE_1: "First line below it", HEADER_LINE_2: "Second line below it",
    COLOUR: "Colour of headings and tables", SHOW_DEVICE: "Show the name of this device", FOOTER_TEXT: "Footer text", SHOW_USER: "Show who made the report",
    SHOW_PAGE_NUMBERS: "Show page numbers", SIGNATURES: "Places to sign, such as Prepared by", ENERGY_PRICE: "Price of one kWh, 0 for no cost", CURRENCY: "Currency",
  },
  users: {
    USER_ID: "User ID", USER_NAME: "Name", USER_DESIGNATION: "Designation", USER_ROLE: "Role", USER_PASSWORD: "Password",
    USER_ACTIVE: "May sign in", EXTRA_PERMISSIONS: "Extra rights",
  },
  roles: { IDLE_LOGOUT_MIN: "Sign out after no use for", MAX_WRONG_LOGINS: "Wrong passwords before a pause", MIN_PASSWORD_LEN: "Shortest password", ROLE_NAME: "Name of the role" },
};

// Abbreviations stay in capital letters.
const KEEP = new Set("MQTT MQTTS HTTP HTTPS SD GSM SMS LORA WIFI IP DNS TCP TLS WS WSS PID CA QOS USB RS232 RS485 SPI UART OLED LCD CSV ID MAC NTP CPU UTC DHCP ABCD CDAB BADC DCBA U16 I16 U32 I32 F32 U64 I64 F64 GET POST PUT".split(" "));
const FIXED = { DBM: "dBm", SSID: "SSID", SMTP: "SMTP", TCA: "TCA",  LORA: "LoRa", WIFI: "WiFi", MODBUS: "Modbus" };

/** "STORAGE_RATE" to "Storage rate". */
export const words = (name) => {
  const text = String(name).split("_").filter(Boolean).map((w) => FIXED[w] || (KEEP.has(w) ? w : w.toLowerCase())).join(" ");
  return text.charAt(0).toUpperCase() + text.slice(1);
};

const CHOICES = {
  OPEN: "Open, no password", WPA: "WPA", WPA2: "WPA2", WPA_WPA2: "WPA or WPA2", WPA3: "WPA3", WPA2_WPA3: "WPA2 or WPA3",
  SAME_AS_PAGES: "Same as on the pages", OWN: "Own logo",
  DHCP: "Automatic (DHCP)", STATIC: "Fixed address", BOTH: "Join a network and own hotspot", STATION: "Join a network", HOTSPOT: "Own hotspot",
  AUTO: "Automatic", LCD_20X4: "LCD, 20 x 4 characters", MODBUS_RTU: "Modbus RTU", MODBUS_ASCII: "Modbus ASCII", MODBUS_TCP: "Modbus TCP", ESC_POS: "ESC/POS",
};
export const choiceText = (value) => {
  if (typeof value !== "string" || !/^[A-Z][A-Z0-9_]*$/.test(value)) return String(value);
  return CHOICES[value] || words(value);
};

const topicOf = (path) => { const p = path.replace(/^\//, ""); return MORE[p] ? p : p.split("/")[0]; };
export const labelOf = (path, name) => MORE[topicOf(path)]?.[name] || fromDocument[topicOf(path)]?.[name] || words(name);

/** The device writes in capital letters: "NO SD CARD" to "No SD card". Abbreviations and names of settings stay. */
export const sentence = (text) => {
  if (!text) return "";
  const out = String(text)
    .split(" ")
    .map((w) => {
      const [, name] = /^\W*([\w-]*)/.exec(w);
      if (FIXED[name]) return w.replace(name, FIXED[name]);
      return KEEP.has(name) || name.includes("_") || name !== name.toUpperCase() ? w : w.toLowerCase();
    })
    .join(" ");
  return out.charAt(0).toUpperCase() + out.slice(1);
};
