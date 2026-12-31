// I/O dashboard: all input and output slaves beside each other. What it shows is in components/KindValues.jsx.
import { FiToggleRight } from "react-icons/fi";
import KindValues from "../components/KindValues";

export const page = {
  to: "/io-dashboard", label: "I/O dashboard", note: "All input and output slaves beside each other", Icon: FiToggleRight, need: "DEVICES", group: "MAIN", order: 32.8,
  operation: "INPUT_OUTPUT",
};

export default function IoDashboard() {
  return <KindValues title={page.label} note={page.note} what="the inputs and outputs" kinds={["INPUT_OUTPUT"]} />;
}
