// The overview of the group Settings.
import { FiSettings } from "react-icons/fi";
import Overview from "../components/Overview";

export const page = { to: "/settings", label: "Settings", note: "Network, clock, display, users and care of this device", Icon: FiSettings, group: "SETTINGS", order: 0, hidden: true };

export default function Settings() {
  return <Overview group="SETTINGS" title="Settings" note={page.note} />;
}
