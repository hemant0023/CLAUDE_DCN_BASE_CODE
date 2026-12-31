// The RS485 ports. How many the board has is fixed in the firmware, see RS485_PORT_COUNT in main/BOARD_CONFIG.h.
import { useState } from "react";
import { FiSliders } from "react-icons/fi";
import { Page, Tabs } from "../ui";
import { TopicBody } from "../components/TopicPage";
import { useAbout } from "../lib/device";

export const page = {
  to: "/rs485", label: "RS485", note: "Speed and protocol of each line", Icon: FiSliders, need: "RS485", group: "SETTINGS", section: "Ports", order: 32,
};

const PORT = { module: "RS485" };

export default function Ports() {
  const count = useAbout().data?.RS485_PORTS || 1;
  const [tab, setTab] = useState("1");
  return (
    <Page title="RS485" note="One line can have many slaves">
      {count > 1 && <Tabs tabs={Array.from({ length: count }, (_, i) => ({ id: `${i + 1}`, label: `Port ${i + 1}` }))} value={tab} onChange={setTab} />}
      <TopicBody key={tab} topic={PORT} path={`/rs485/${tab}`} />
    </Page>
  );
}
