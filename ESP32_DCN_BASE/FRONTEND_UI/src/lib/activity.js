// How the entries of the activity log are shown. Used by the pages Activity log and Dashboard.
import { words } from "./labels";

export const ACTIVITY = {
  LOGIN: ["good", "Login"], REFUSED: ["bad", "Refused"], CONFIG_CHANGE: ["wait", "Settings changed"], NETWORK_CHANGE: ["off", "Network"],
  OUTPUT_CHANGE: ["off", "Output switched"], ALARM: ["warn", "Alarm"], WATER: ["off", "Water controller"], PROFILE: ["off", "PID profile"],
  BATCH: ["off", "Batch"], SD_CARD: ["off", "SD card"], ERROR: ["bad", "Error"], IO_ERROR: ["bad", "Input or output error"], BOOT: ["off", "Device started"],
  RESTART: ["warn", "Restart"], RESET_REQUEST: ["warn", "Restart asked for"], SYSTEM: ["off", "System"],
};
export const activityName = (type) => ACTIVITY[type]?.[1] || words(type);
export const activityTime = (e) => (/^\d/.test(e.DATE_TIME) ? e.DATE_TIME : `${e.UPTIME_S} s after the start`);
