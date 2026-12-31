// Name and place of this device, and its restart.
import { FiHardDrive } from "react-icons/fi";
import { Btn, Card, useConfirm } from "../ui";
import TopicPage from "../components/TopicPage";
import { useRestart } from "../components/RestartBar";
import { may } from "../lib/api";

export const page = {
  to: "/device", label: "Device", note: "Name and place of this device", Icon: FiHardDrive, need: "DEVICE", group: "SETTINGS", section: "This device", order: 50,
};

const RestartCard = () => {
  const [dialog, ask] = useConfirm();
  const [view, restart] = useRestart();
  if (!may("DEVICE", "CONTROL")) return null;
  return (
    <Card title="Restart" note="Measuring and control stop for some seconds">
      {dialog}
      {view}
      <Btn kind="red" onClick={() => ask({ title: "Restart the device?", text: "Measuring and control stop for some seconds.", yes: "RESTART", danger: true, run: () => restart() })}>
        RESTART DEVICE
      </Btn>
    </Card>
  );
};

const TOPIC = {
  path: "/device", module: "DEVICE", title: "Device", note: "Name and place of this device", state: false,
  defaultsNeed: "CONFIGURATION", // they change the type of operation too
  hide: () => ["OPERATION"], // it is chosen on the page DCN configuration
  fields: { SERIAL_NUMBER: { HINT: "Can be set once" } },
  After: RestartCard,
};

export default function Device() {
  return <TopicPage topic={TOPIC} />;
}
