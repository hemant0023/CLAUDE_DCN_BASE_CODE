// The RS485 ports: how many the board has, and the settings of each one.
import { useState } from "react";
import { Note, Page, Tabs } from "../../ui";
import { useResource } from "../../lib/api";
import { TopicBody } from "./TopicPage";
import { RS485, RS485_PORT } from "./topics";

export default function Ports() {
  const r = useResource("/rs485", { poll: 10000 });
  const [tab, setTab] = useState("1");
  const count = r.data?.RS485_PORT_COUNT || 1;
  const tabs = [...Array.from({ length: 4 }, (_, i) => ({ id: `${i + 1}`, label: `Port ${i + 1}` })), { id: "COUNT", label: "Number of ports" }];
  return (
    <Page title="RS485" note="Up to 4 ports with many devices on each line">
      <Tabs tabs={tabs} value={tab} onChange={setTab} />
      {tab === "COUNT" ? <TopicBody topic={RS485} path="/rs485" /> : (
        <>
          {+tab > count && <Note>The device is set to {count} {count === 1 ? "port" : "ports"}, so port {tab} is not used. See Number of ports.</Note>}
          <TopicBody key={tab} topic={RS485_PORT} path={`/rs485/${tab}`} />
        </>
      )}
    </Page>
  );
}
