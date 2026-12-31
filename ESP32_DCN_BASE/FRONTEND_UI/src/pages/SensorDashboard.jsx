// Sensor dashboard: all sensors beside each other. What it shows is in components/KindValues.jsx.
import { FiActivity } from "react-icons/fi";
import KindValues from "../components/KindValues";

export const page = {
  to: "/sensor-dashboard", label: "Sensor dashboard", note: "All sensors beside each other", Icon: FiActivity, need: "DEVICES", group: "MAIN", order: 32.4,
  operation: "SENSOR",
};

export default function SensorDashboard() {
  return <KindValues title={page.label} note={page.note} what="the sensors" kinds={["SENSOR"]} />;
}
