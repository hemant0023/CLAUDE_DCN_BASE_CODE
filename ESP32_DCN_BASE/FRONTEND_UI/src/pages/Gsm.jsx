// Mobile network and a test SMS.
import { useState } from "react";
import { FiSmartphone } from "react-icons/fi";
import { Card, Facts, Field, Grid, Refresh, ResourceState } from "../ui";
import { TestButton } from "../components/TestButton";
import TopicPage, { stateRows } from "../components/TopicPage";
import { may, useResource } from "../lib/api";

export const page = {
  to: "/gsm", label: "GSM", note: "Mobile network for messages and SMS", Icon: FiSmartphone, need: "GSM", group: "SETTINGS", section: "Network", order: 16,
};

const GsmParts = () => {
  const r = useResource("/gsm/state");
  const [to, setTo] = useState("");
  const [text, setText] = useState("Test message");
  return (
    <>
      <Card title="Module" actions={<Refresh onClick={r.reload} busy={r.loading} />}>
        <ResourceState r={r} what="the state of the module" />
        {r.data && <Facts rows={stateRows(r.data)} />}
      </Card>
      {may("GSM", "CONFIGURE") && (
        <Card title="Send a test SMS" note="Your operator can charge for it">
          <Grid cols="sm:grid-cols-2">
            <Field label="Phone number" type="tel" value={to} onChange={setTo} hint="With country code, such as +91 9812345678" />
            <Field label="Text" value={text} onChange={setText} maxLength={160} />
          </Grid>
          <div className="mt-4"><TestButton url="/gsm/sms" body={{ NUMBER: to, TEXT: text }} label="SEND SMS" disabled={!to || !text} /></div>
        </Card>
      )}
    </>
  );
};

const TOPIC = { path: "/gsm", module: "GSM", title: "GSM", note: "Mobile network for messages and SMS", After: GsmParts };

export default function Gsm() {
  return <TopicPage topic={TOPIC} />;
}
