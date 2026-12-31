// Modbus dashboard: all modbus slaves beside each other. What it shows is in components/KindValues.jsx.
import { FiCpu } from "react-icons/fi";
import KindValues from "../components/KindValues";

export const page = {
  to: "/modbus-dashboard", label: "Modbus dashboard", note: "All Modbus slaves beside each other", Icon: FiCpu, need: "DEVICES", group: "MAIN", order: 32.6,
  operation: "OTHER",
};

export default function ModbusDashboard() {
  return <KindValues title={page.label} note={page.note} what="the Modbus slaves" kinds={["OTHER"]} />;
}
