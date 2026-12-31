// The cloud server: end users see and handle this node there. MQTT and HTTP are only for the DCN.
// All messages: docs/CLOUD_SERVER.md
import { FiUploadCloud } from "react-icons/fi";
import { ResourceState } from "../ui";
import CertBlock from "../components/CertBlock";
import { ServerTest } from "../components/TestButton";
import TopicPage from "../components/TopicPage";
import { useResource } from "../lib/api";

export const page = {
  to: "/cloud-server", label: "Cloud server", note: "Data and remote access for the end users", Icon: FiUploadCloud, need: "CLOUD_SERVER", group: "SETTINGS", section: "Servers", order: 26,
};

const NAMES = { CLOUD_CA: ["Certificate that checks the cloud server", "CERTIFICATE"] };

const CloudParts = () => {
  const r = useResource("/cloud-server/certificate");
  return (
    <>
      <ServerTest url="/cloud-server/test" module="CLOUD_SERVER" />
      <ResourceState r={r} what="the certificate" />
      {r.data && (
        <CertBlock
          title="Certificate" note="Only needed when the cloud server has an authority of its own. Without it, the well-known public authorities are trusted" names={NAMES} r={r} path="/cloud-server/certificate" module="CLOUD_SERVER"
          removeText="Only the well-known public authorities are trusted then."
        />
      )}
    </>
  );
};

const TOPIC = {
  path: "/cloud-server", module: "CLOUD_SERVER", title: "Cloud server", note: "End users see this DCN there and handle it from there. MQTT and HTTP are only for the DCN",
  sections: [
    { title: "Server", fields: ["ENABLED", "PROTOCOL", "SERVER_URL", "PORT", "VERIFY_SERVER"] },
    { title: "This node", fields: ["CLIENT_ID", "CLOUD_DEVICE_ID"] },
    { title: "Login", fields: ["USER_NAME", "SECRET"] },
    { title: "Remote access", fields: ["REMOTE_USER"] },
    { title: "Sending", fields: ["BASE_TOPIC", "SYNC_INTERVAL_S", "KEEP_ALIVE_S", "TIMEOUT_MS", "MAX_RETRY"] },
  ],
  fields: {
    PORT: { HINT: "Mostly 443 for HTTPS, 8883 for MQTTS" },
    CLIENT_ID: { HINT: "The customer. End users of this client see only the nodes of this client" },
    CLOUD_DEVICE_ID: { HINT: "Different for each DCN" },
    USER_NAME: { HINT: "Empty: the secret is sent as a token" },
    REMOTE_USER: { HINT: "User ID of this DCN. Requests from the cloud server get the rights of this user. Empty: no remote access, only sending" },
    SYNC_INTERVAL_S: { HINT: "The values of the slaves are sent as set on the page Report config" },
    KEEP_ALIVE_S: { HINT: "HTTPS: the connection stays open this long after a message" },
  },
  hide: (v) => (v.PROTOCOL === "MQTTS" ? [] : ["BASE_TOPIC"]),
  After: CloudParts,
};

export default function CloudServer() {
  return <TopicPage topic={TOPIC} />;
}
