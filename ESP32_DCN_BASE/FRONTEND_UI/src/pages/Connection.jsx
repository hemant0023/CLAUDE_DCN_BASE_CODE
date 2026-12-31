// Which way the messages to the server take.
import { FiGitBranch } from "react-icons/fi";
import { Badge, Card, Table, num } from "../ui";
import TopicPage from "../components/TopicPage";
import { sentence, words } from "../lib/labels";

export const page = {
  to: "/communication", label: "Connection choice", note: "Which way the messages to the server take", Icon: FiGitBranch, need: "COMMUNICATION", group: "SETTINGS", section: "Network", order: 14,
};

const Links = ({ state }) => (
  <Card title="Ways to the server">
    <Table
      head={["Way", "State", ""]}
      rows={(state.LINKS || []).map((l) => [
        words(l.TYPE),
        <Badge key="b" kind={l.CONNECTED ? "good" : l.STATUS === "OFF" ? "off" : "warn"}>{sentence(l.STATUS)}</Badge>,
        l.TYPE === state.ACTIVE ? "In use now" : "",
      ])}
    />
    <h3 className="font-semibold mt-5 mb-2">Messages kept for later</h3>
    <Table
      head={["For", "State", "Bytes waiting", "Kept", "Sent", "Lost"]}
      right={[2, 3, 4, 5]}
      rows={["MQTT", "HTTP"].map((k) => {
        const s = state[`STORED_${k}`] || {};
        return [k, sentence(s.STATUS), num(s.BYTES), num(s.KEPT), num(s.SENT), num(s.LOST)];
      })}
    />
  </Card>
);

const TOPIC = {
  path: "/communication", module: "COMMUNICATION", title: "Connection choice", note: "Which way the messages to the server take", State: Links,
  hide: (v) => (v.TYPE === "AUTO" ? [] : ["ETHERNET_IN_AUTO", "FALLBACK_AFTER_S"]),
};

export default function Connection() {
  return <TopicPage topic={TOPIC} />;
}
