// The settings pages. The fields, limits and defaults come from the device, here is only what the device does not know:
// titles, the order in sections, fields that do not matter now, and the parts beside the form.
import { loadBranding } from "../../lib/branding";
import { Note } from "../../ui";
import { AlarmState, DisplayPreview, GsmParts, Links, Logos, RestartCard, ServerTest, SetClock, WifiScan } from "./parts";

const FIXED_ADDRESS = ["STATIC_IP", "SUBNET_MASK", "GATEWAY_IP", "DNS_1", "DNS_2"];
const portTopic = { module: "SERIAL", poll: 5000 };

export const TOPICS = {
  device: {
    path: "/device", module: "DEVICE", title: "Device", note: "Name, place and work of this device", state: false,
    choices: { DEVICE_MODE: { DATA_LOGGER: "Data logger", WATER_CONTROLLER: "Data logger and water controller" } },
    fields: { SERIAL_NUMBER: { HINT: "Can be set once" } },
    After: RestartCard,
  },
  clock: {
    path: "/clock", module: "CLOCK", title: "Clock", note: "Time zone and time from the internet", leave: ["UNIX_TIME"],
    hide: (v) => (v.NTP_ENABLED ? [] : ["NTP_SERVER"]),
    After: SetClock,
  },
  wifi: {
    path: "/wifi", module: "NETWORK", title: "WiFi", note: "Join a network, open an own hotspot, or both",
    sections: [
      { title: "Network", fields: ["WIFI_MODE", "SSID", "PASSWORD", "MAX_CONN_RETRY", "STA_AUTO_SWITCHING", "STA_AUTO_SWITCHING_SCAN_RATE"] },
      { title: "Address", fields: ["STATIC_DYNAMIC_IP", ...FIXED_ADDRESS] },
      { title: "Own hotspot", fields: ["AP_SSID", "AP_PASSWORD", "CHANNEL_AP", "MAX_STA_CONN_AP"] },
    ],
    hide: (v) => [...(v.STATIC_DYNAMIC_IP === "DHCP" ? FIXED_ADDRESS : []), ...(v.STA_AUTO_SWITCHING ? [] : ["STA_AUTO_SWITCHING_SCAN_RATE"])],
    extra: ({ form, change }) => (
      <>
        <WifiScan onUse={change ? (ssid) => form.set("SSID", ssid) : undefined} />
        {change && <Note kind="warn">After a change here this page can lose the device. Join the new network or the own hotspot of the device, and open its new address.</Note>}
      </>
    ),
  },
  ethernet: {
    path: "/ethernet", module: "NETWORK", title: "Ethernet", note: "Network cable, with a W5500 module",
    hide: (v) => (v.IP_MODE === "DHCP" ? FIXED_ADDRESS : []),
  },
  communication: {
    path: "/communication", module: "NETWORK", title: "Connection choice", note: "Which way the messages to the server take", State: Links,
    hide: (v) => (v.TYPE === "AUTO" ? [] : ["ETHERNET_IN_AUTO", "FALLBACK_AFTER_S"]),
  },
  gsm: { path: "/gsm", module: "NETWORK", title: "GSM", note: "Mobile network for messages and SMS", After: GsmParts },
  lora: {
    path: "/lora", module: "NETWORK", title: "LoRa", note: "Radio for long distances and small messages",
    hide: (v) => [
      ...(v.LORA_RANGE === "CUSTOM" ? [] : ["LORA_SPREADING_FACTOR", "LORA_BANDWIDTH_KHZ", "LORA_CODING_RATE"]),
      ...(v.LORA_CONNECTION === "UART" ? [] : ["LORA_BAUD_RATE"]),
    ],
  },
  rs232: { ...portTopic, path: "/rs232", title: "RS232", note: "One serial port" },
  mqtt: {
    path: "/mqtt", module: "SERVER", title: "MQTT", note: "Send the measured values to an MQTT broker",
    sections: [
      { title: "Broker", fields: ["ENABLED", "HOST", "TRANSPORT", "PORT", "VERIFY_SERVER"] },
      { title: "Login", fields: ["CLIENT_ID", "USER_NAME", "SECRET"] },
      { title: "Messages", fields: ["BASE_TOPIC", "PUBLISH_INTERVAL_S", "QOS", "KEEP_ALIVE_S", "CLEAN_SESSION", "RETAIN"] },
    ],
    hide: (v) => (/TLS|WSS/.test(v.TRANSPORT) ? [] : ["VERIFY_SERVER"]),
    After: () => <ServerTest url="/mqtt/test" />,
  },
  http: {
    path: "/http", module: "SERVER", title: "HTTP server", note: "Send the measured values to a web server",
    hide: (v) => (v.AUTH_TYPE === "NONE" ? ["USER_NAME", "SECRET"] : v.AUTH_TYPE === "BEARER" ? ["USER_NAME"] : []),
    After: () => <ServerTest url="/http/test" />,
  },
  display: {
    path: "/display", module: "DISPLAY", title: "Display", note: "LCD with 4 lines or OLED", State: DisplayPreview, leave: ["PAGE"],
    fields: { DISPLAY_PAGES: { LABEL: "Pages and lines", HINT: "4 pages with 4 lines", ITEM_LABEL: (i) => `Page ${Math.floor(i / 4) + 1}, line ${(i % 4) + 1}` } },
  },
  branding: {
    path: "/branding", module: "BRANDING", title: "Branding", note: "Name, logo, texts and colours of these pages", leave: ["LOGO_SET", "LOGO_NUMBER", "LOGO_DARK_SET", "LOGO_DARK_NUMBER"],
    State: Logos, afterSave: loadBranding,
  },
  alarms: {
    path: "/alarms", module: "ALARMS", title: "Alarms", note: "What is wrong now, and who gets a message", State: AlarmState,
    leave: ["WAITING", "SMS", "EMAIL", "LAST_SMS", "LAST_EMAIL"],
    sections: [
      { title: "Which alarms", fields: ["ALARM_CONNECTION", "ALARM_STORAGE", "ALARM_WATER"] },
      { title: "Who gets a message", fields: ["SMS_NUMBERS", "EMAIL_ADDRESSES"] },
      { title: "Mail server", fields: ["SMTP_HOST", "SMTP_PORT", "SMTP_USER", "SMTP_SECRET", "SMTP_FROM"] },
    ],
  },
};

/** Settings that are a part of another page. */
export const LOGGING = { path: "/logging", module: "LOGGING", state: false };
export const LOG_SIZE = { path: "/activity-log", module: "ACTIVITY_LOG", state: false, of: (data) => data.SETTINGS };
export const DEBUG = {
  path: "/debug", module: "DEBUG", state: false,
  sections: [
    { title: "Debug on this page", fields: ["ENABLED", "LEVEL"] },
    { title: "Which parts write messages", fields: ["UART_DEBUG", "HTTP_SERVER_DEBUG", "MQTT_DEBUG", "REPORT_DEBUG", "HEAP_DEBUG", "SYSTEM_DEBUG", "WDT_DEBUG", "MDNS_DEBUG", "PROFILE_DEBUG", "SOFT_ALARM_DEBUG", "DATE_TIME_DEBUG"] },
  ],
};
export const RS485 = {
  path: "/rs485", module: "SERIAL", state: false,
  fields: { RS485_PORT_COUNT: { OPTIONS: [{ value: "1", label: "1 port" }, { value: "4", label: "4 ports, with a multiplexer" }] } },
};
export const RS485_PORT = portTopic;
export const WATER = {
  path: "/water", module: "WATER", state: false,
  choices: { SOURCE: { FLOAT_ONLY: "Float sensors", ULTRASONIC_ONLY: "Measured level", COMBINED: "Both" }, LEVEL_FROM: { ULTRASONIC: "Ultrasonic sensor", DEVICE: "Connected device" } },
  sections: [
    { title: "Release", note: "These two work at once, all others after a restart", fields: ["MOTORS_ENABLED", "REMOTE_ENABLED"] },
    { title: "Sensors and motors", note: "C1 to C16 of the input and output module. 0: not used", fields: ["SOURCE", "SENSOR_COUNT", "MOTOR_COUNT", "EXPANDER_ADDRESS", "HARDWIRED_MANUAL", "SENSOR_PINS", "SENSOR_LEVELS", "SWITCH_PINS", "RELAY_PINS", "ON_SENSORS", "OFF_LEVELS"] },
    { title: "Selector, alarm and signal levels", fields: ["SELECTOR_MANUAL_PIN", "SELECTOR_AUTO_PIN", "ALARM_PIN", "INPUT_ACTIVE_LOW", "RELAY_ACTIVE_LOW", "ALARM_ACTIVE_LOW"] },
    { title: "Limits and times", fields: ["HIGH_LEVEL", "CRITICAL_LEVEL", "MAX_LEVEL", "MISMATCH_LEVEL", "MIN_OFF_S", "START_GAP_S", "REMOTE_TIME_S"] },
    { title: "Measured level", fields: ["LEVEL_FROM", "LEVEL_DEVICE", "LEVEL_POINT", "LEVEL_TIMEOUT_S", "TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"] },
    { title: "Safety chain", note: "GPIO numbers of the chip. No motor starts until all three are set", fields: ["GATE_PIN", "HEARTBEAT_PIN", "SAFETY_PIN"] },
  ],
  hide: (v) => {
    const measured = v.SOURCE !== "FLOAT_ONLY";
    const sonic = ["TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"];
    return [...(v.LEVEL_FROM === "DEVICE" ? sonic : ["LEVEL_DEVICE", "LEVEL_POINT"]), ...(measured ? [] : ["OFF_LEVELS", "MISMATCH_LEVEL"])];
  },
};
