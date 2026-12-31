// Send values to an MQTT broker.
import { FiCloud } from "react-icons/fi";
import { ServerTest } from "../components/TestButton";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/mqtt", label: "MQTT", note: "Connection of this DCN to a broker", Icon: FiCloud, need: "MQTT", group: "SETTINGS", section: "Servers", order: 20,
};

const TOPIC = {
  path: "/mqtt", module: "MQTT", title: "MQTT", note: "Connection of this DCN to a broker",
  sections: [
    { title: "Broker", fields: ["ENABLED", "HOST", "TRANSPORT", "PORT", "WS_PATH", "VERIFY_SERVER"] },
    { title: "Login", fields: ["CLIENT_ID", "USER_NAME", "SECRET"] },
    { title: "Session", fields: ["KEEP_ALIVE_S", "TIMEOUT_MS", "CLEAN_SESSION", "ONLINE_STATE"] },
    { title: "Messages", fields: ["BASE_TOPIC", "PUBLISH_INTERVAL_S", "QOS", "BUFFER_BYTES", "RETAIN"] },
  ],
  fields: { ONLINE_STATE: { HINT: "On the topic status. The broker says OFFLINE by itself when the DCN is gone" } },
  hide: (v) => [...(/TLS|WSS/.test(v.TRANSPORT) ? [] : ["VERIFY_SERVER"]), ...(/WS/.test(v.TRANSPORT) ? [] : ["WS_PATH"])],
  After: () => <ServerTest module="MQTT" url="/mqtt/test" />,
};

export default function Mqtt() {
  return <TopicPage topic={TOPIC} />;
}
