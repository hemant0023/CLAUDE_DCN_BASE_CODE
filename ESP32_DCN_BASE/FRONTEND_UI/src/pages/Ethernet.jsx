// Network cable.
import { FiGlobe } from "react-icons/fi";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/ethernet", label: "Ethernet", note: "Network cable, with a W5500 module", Icon: FiGlobe, need: "ETHERNET", group: "SETTINGS", section: "Network", order: 12,
};

const FIXED_ADDRESS = ["STATIC_IP", "SUBNET_MASK", "GATEWAY_IP", "DNS_1", "DNS_2"];

const TOPIC = {
  path: "/ethernet", module: "ETHERNET", title: "Ethernet", note: "Network cable, with a W5500 module",
  choices: { IP_MODE: { DHCP: "AUTOMATIC (DHCP)", STATIC: "STATIC ADDRESS" } },
  hide: (v) => (v.IP_MODE === "DHCP" ? FIXED_ADDRESS : []),
};

export default function Ethernet() {
  return <TopicPage topic={TOPIC} />;
}
