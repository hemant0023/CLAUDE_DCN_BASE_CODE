// The RS232 port.
import { FiTerminal } from "react-icons/fi";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/rs232", label: "RS232", note: "One serial port", Icon: FiTerminal, need: "RS232", group: "SETTINGS", section: "Ports", order: 30,
};

const TOPIC = { module: "RS232", path: "/rs232", title: "RS232", note: "One serial port" };

export default function Rs232() {
  return <TopicPage topic={TOPIC} />;
}
