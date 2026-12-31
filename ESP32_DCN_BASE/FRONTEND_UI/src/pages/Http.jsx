// The web server of this DCN, and the local server that gets its values.
import { useState } from "react";
import { FiServer } from "react-icons/fi";
import { Link } from "react-router-dom";
import { Note, Page, Tabs } from "../ui";
import { ServerTest } from "../components/TestButton";
import { TopicBody } from "../components/TopicPage";

export const page = {
  to: "/http", label: "HTTP", note: "Web server of this DCN, and sending to a local server", Icon: FiServer, need: "HTTP", group: "SETTINGS", section: "Servers", order: 22,
};

const TOPICS = {
  "/web-server": {
    path: "/web-server", module: "HTTP", leave: ["CLIENT_CHECK"],
    hide: (v) => ["CLIENT_CHECK", ...(v.HTTP_REDIRECT ? [] : ["HTTP_PORT"]), ...(v.KEEP_ALIVE ? [] : ["KEEP_ALIVE_S"])], // CLIENT_CHECK is on the page Certificates
    extra: ({ form, change }) => (
      <>
        {change && (
          <Note kind="warn">
            The web server starts again after each change. Open the page again then, at https://{window.location.hostname}{Number(form.value.HTTPS_PORT) === 443 ? "" : `:${form.value.HTTPS_PORT}`}
          </Note>
        )}
        <Note>The session time, how long a login lasts without use, is on the page <Link className="underline" to="/roles">Roles and login</Link></Note>
      </>
    ),
  },
  "/http": {
    path: "/http", module: "HTTP",
    fields: { SERVER_URL: { HINT: "Empty: nothing is sent" } },
    hide: (v) => (v.AUTH_TYPE === "NONE" ? ["USER_NAME", "SECRET"] : v.AUTH_TYPE === "BEARER" ? ["USER_NAME"] : []),
    After: () => <ServerTest module="HTTP" url="/http/test" />,
  },
};

export default function Http() {
  const [tab, setTab] = useState("/web-server");
  return (
    <Page title="HTTP" note="Only for this DCN. The cloud server has a page of its own">
      <Tabs tabs={[{ id: "/web-server", label: "Web server of this DCN" }, { id: "/http", label: "Send to a local server" }]} value={tab} onChange={setTab} />
      <TopicBody key={tab} topic={TOPICS[tab]} path={tab} />
    </Page>
  );
}
