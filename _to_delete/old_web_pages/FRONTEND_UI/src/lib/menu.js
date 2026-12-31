// The pages: one list for the side menu, the addresses and the icon beside each page title.
// need: the module whose VIEW right shows the page. master: only for the master admin.
import {
  FiActivity, FiAlertTriangle, FiArchive, FiBookOpen, FiClock, FiCloud, FiCpu, FiDatabase, FiFolder, FiGitBranch, FiGlobe, FiHardDrive,
  FiHelpCircle, FiHome, FiImage, FiInfo, FiList, FiMonitor, FiRadio, FiRefreshCw, FiSend, FiServer, FiShield, FiSliders, FiSmartphone,
  FiTerminal, FiThermometer, FiTool, FiUserCheck, FiUsers, FiWifi,
} from "react-icons/fi";
import { MdOutlineWaterDrop } from "react-icons/md";

export const MENU = [
  {
    items: [
      { to: "/home", label: "Home", Icon: FiHome },
      { to: "/live", label: "Live values", Icon: FiActivity, need: "DEVICES" },
      { to: "/water", label: "Water controller", Icon: MdOutlineWaterDrop, need: "WATER" },
      { to: "/pid", label: "PID profiles", Icon: FiThermometer, need: "DEVICES" },
      { to: "/alarms", label: "Alarms", Icon: FiAlertTriangle, need: "ALARMS" },
    ],
  },
  {
    label: "Connected devices",
    items: [
      { to: "/devices", label: "Devices", Icon: FiCpu, need: "DEVICES" },
      { to: "/templates", label: "Templates", Icon: FiBookOpen, need: "TEMPLATES" },
      { to: "/log-groups", label: "Data log", Icon: FiDatabase, need: "LOGGING" },
    ],
  },
  {
    label: "Network",
    items: [
      { to: "/wifi", label: "WiFi", Icon: FiWifi, need: "NETWORK" },
      { to: "/ethernet", label: "Ethernet", Icon: FiGlobe, need: "NETWORK" },
      { to: "/communication", label: "Connection choice", Icon: FiGitBranch, need: "NETWORK" },
      { to: "/gsm", label: "GSM", Icon: FiSmartphone, need: "NETWORK" },
      { to: "/lora", label: "LoRa", Icon: FiRadio, need: "NETWORK" },
    ],
  },
  {
    label: "Ports and servers",
    items: [
      { to: "/rs232", label: "RS232", Icon: FiTerminal, need: "SERIAL" },
      { to: "/rs485", label: "RS485", Icon: FiSliders, need: "SERIAL" },
      { to: "/mqtt", label: "MQTT", Icon: FiCloud, need: "SERVER" },
      { to: "/http", label: "HTTP server", Icon: FiServer, need: "SERVER" },
      { to: "/certificates", label: "Certificates", Icon: FiShield, need: "SERVER" },
    ],
  },
  {
    label: "System",
    items: [
      { to: "/device", label: "Device", Icon: FiHardDrive, need: "DEVICE" },
      { to: "/clock", label: "Clock", Icon: FiClock, need: "CLOCK" },
      { to: "/display", label: "Display", Icon: FiMonitor, need: "DISPLAY" },
      { to: "/branding", label: "Branding", Icon: FiImage, need: "BRANDING" },
      { to: "/users", label: "Users", Icon: FiUsers, need: "USERS" },
      { to: "/roles", label: "Roles and login", Icon: FiUserCheck, need: "ROLES" },
      { to: "/files", label: "Files", Icon: FiFolder, need: "FILES" },
      { to: "/activity-log", label: "Activity log", Icon: FiList, need: "ACTIVITY_LOG" },
      { to: "/debug", label: "Debug", Icon: FiTool, need: "DEBUG" },
      { to: "/bus-test", label: "Port test", Icon: FiSend, need: "DEBUG" },
      { to: "/update", label: "Update", Icon: FiRefreshCw, need: "UPDATE" },
      { to: "/backup", label: "Backup and reset", Icon: FiArchive, master: true },
    ],
  },
  {
    label: "Help",
    items: [
      { to: "/support", label: "Support", Icon: FiHelpCircle },
      { to: "/about", label: "About", Icon: FiInfo },
    ],
  },
];
const ALL = MENU.flatMap((g) => g.items);
export const menuItem = (pathname) => ALL.find((m) => m.to === pathname);
