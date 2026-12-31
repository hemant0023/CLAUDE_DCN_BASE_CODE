// WiFi: join a network, open an own hotspot, or both.
import { FiWifi } from "react-icons/fi";
import { Note } from "../ui";
import TopicPage from "../components/TopicPage";
import WifiScan, { SECURITIES } from "../components/WifiScan";

export const page = {
  to: "/wifi", label: "WiFi", note: "Join a network, open an own hotspot, or both", Icon: FiWifi, need: "WIFI", group: "SETTINGS", section: "Network", order: 10,
};

const FIXED_ADDRESS = ["STATIC_IP", "SUBNET_MASK", "GATEWAY_IP", "DNS_1", "DNS_2"];

const TOPIC = {
  path: "/wifi", module: "WIFI", title: "WiFi", note: "Join a network, open an own hotspot, or both",
  sections: [
    { title: "Network", fields: ["WIFI_MODE", "SSID", "WIFI_SECURITY", "PASSWORD", "MAX_CONN_RETRY", "STA_AUTO_SWITCHING", "STA_AUTO_SWITCHING_SCAN_RATE"] },
    { title: "Address", fields: ["STATIC_DYNAMIC_IP", ...FIXED_ADDRESS] },
    { title: "Own hotspot", fields: ["AP_SSID", "AP_PASSWORD", "CHANNEL_AP", "MAX_STA_CONN_AP"] },
  ],
  choices: { WIFI_MODE: { STATION: "STATION MODE", HOTSPOT: "ACCESS MODE", BOTH: "HYBRID MODE" }, WIFI_SECURITY: SECURITIES },
  fields: {
    WIFI_SECURITY: { HINT: "The weakest one that is accepted. A network with a weaker one is not joined. Scan and USE set it" },
    DNS_1: { HINT: "0.0.0.0 is the gateway" },
  },
  hide: (v) => [...(v.STATIC_DYNAMIC_IP === "DHCP" ? FIXED_ADDRESS : []), ...(v.STA_AUTO_SWITCHING ? [] : ["STA_AUTO_SWITCHING_SCAN_RATE"])],
  extra: ({ form, change }) => (
    <>
      <WifiScan onUse={change ? (n) => { form.set("SSID", n.SSID); form.set("WIFI_SECURITY", n.SECURITY); } : undefined} />
      {change && <Note kind="warn">After a change here this page can lose the device. Join the new network or the own hotspot of the device, and open its new address.</Note>}
    </>
  ),
};

export default function Wifi() {
  return <TopicPage topic={TOPIC} />;
}
