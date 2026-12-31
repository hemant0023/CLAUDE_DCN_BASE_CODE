// Radio for long distances.
import { FiRadio } from "react-icons/fi";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/lora", label: "LoRa", note: "Radio for long distances and small messages", Icon: FiRadio, need: "LORA", group: "SETTINGS", section: "Network", order: 18,
};

const TOPIC = {
  path: "/lora", module: "LORA", title: "LoRa", note: "Radio for long distances and small messages",
  hide: (v) => (v.LORA_RANGE === "CUSTOM" ? [] : ["LORA_SPREADING_FACTOR", "LORA_BANDWIDTH_KHZ", "LORA_CODING_RATE"]),
};

export default function Lora() {
  return <TopicPage topic={TOPIC} />;
}
