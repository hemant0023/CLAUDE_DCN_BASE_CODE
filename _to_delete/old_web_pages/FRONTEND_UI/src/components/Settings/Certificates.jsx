// The certificates for MQTT, for the HTTP server and for these web pages. The texts never come back from the device.
import { useState } from "react";
import toast from "react-hot-toast";
import { Badge, Btn, Card, Field, Grid, Note, Page, ResourceState, Table, useConfirm, when } from "../../ui";
import { errorText, may, send, sendNow, useResource } from "../../lib/api";
import { pemProblem } from "../../lib/pem";

const PARTS = {
  CA: ["Certificate of the server's authority (CA)", "CERTIFICATE"], CLIENT_CERT: ["Certificate of this device", "CERTIFICATE"], CLIENT_KEY: ["Private key of this device", "PRIVATE KEY"],
};
const DAY = 86400000;
const LARGEST_FILE = 20000;
const stateOf = (c) => {
  if (!c?.SET) return ["off", "Not stored"];
  const days = c.EXPIRES ? (c.EXPIRES * 1000 - Date.now()) / DAY : Infinity;
  if (days < 0) return ["bad", "Expired"];
  return days < 30 ? ["warn", "Expires soon"] : ["good", "Stored"];
};

const Pem = ({ label, kind, value, onChange }) => {
  const problem = value && pemProblem(value, kind);
  const read = async (file) => {
    if (!file) return;
    if (file.size > LARGEST_FILE) toast.error("This file is too large for a certificate");
    else onChange(await file.text());
  };
  return (
    <div className="space-y-2 min-w-0">
      <Field
        label={label}
        type="file"
        accept=".pem,.crt,.cer,.key"
        value={undefined}
        onChange={() => {}}
        onClick={(e) => { e.currentTarget.value = ""; }} // the same file can be chosen again after it was corrected
        onInput={(e) => read(e.target.files?.[0])}
      />
      <textarea
        aria-label={`${label}, PEM text`}
        value={value}
        onChange={(e) => onChange(e.target.value)}
        rows={4}
        spellCheck={false}
        placeholder={`Or paste the text: -----BEGIN ${kind}-----`}
        className="w-full border border-line rounded-box bg-bg text-ink p-3 font-mono text-xs focus:ring-2 focus:ring-accent focus:outline-none"
      />
      {problem && <Note kind="error">{problem}</Note>}
    </div>
  );
};

function Block({ title, note, names, r, fixed, extra }) {
  const [text, setText] = useState({});
  const [busy, setBusy] = useState(false);
  const [dialog, ask] = useConfirm();
  const change = may("SERVER", "CONFIGURE");
  const given = Object.entries(text).filter(([, x]) => x.trim());
  const wrong = given.some(([n, x]) => pemProblem(x, names[n][1]));
  const save = async () => {
    setBusy(true);
    try {
      await send("POST", "/certificates", Object.fromEntries(given.map(([n, x]) => [n, `${x.trim()}\n`])));
      toast.success("Certificate saved");
      setText({});
      r.reload();
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy(false);
  };
  const remove = (name, label) =>
    ask({
      title: `Remove: ${label}?`, text: "An encrypted connection that needs it stops working.", yes: "REMOVE", danger: true,
      run: async () => (await sendNow("DELETE", `/certificates?NAME=${name}`)) && r.reload(),
    });
  return (
    <Card title={title} note={note}>
      {dialog}
      <div className="space-y-4">
        <Table
          head={["Certificate", "State", "Issued to", "Valid until", ""]}
          rows={Object.entries(names).map(([name, [label]]) => {
            const c = r.data.CERTIFICATES.find((x) => x.NAME === name);
            const [kind, state] = stateOf(c);
            return [
              label,
              <Badge key="s" kind={kind}>{state}</Badge>,
              c?.SUBJECT || "",
              c?.EXPIRES ? when(c.EXPIRES * 1000).slice(0, 10) : "",
              c?.SET && change && !fixed && <Btn key="d" kind="light" onClick={() => remove(name, label)}>REMOVE</Btn>,
            ];
          })}
        />
        {change && (
          <>
            <Grid cols="md:grid-cols-2">
              {Object.entries(names).map(([name, [label, kind]]) => (
                <Pem key={name} label={label} kind={kind} value={text[name] || ""} onChange={(x) => setText({ ...text, [name]: x })} />
              ))}
            </Grid>
            <div className="flex flex-wrap justify-end gap-2">
              {extra}
              <Btn busy={busy} disabled={!given.length || wrong} onClick={save}>SAVE</Btn>
            </div>
          </>
        )}
      </div>
    </Card>
  );
}
const namesOf = (link) => Object.fromEntries(Object.entries(PARTS).map(([k, v]) => [`${link}_${k}`, v]));
const WEB = { WEB_CERT: ["Certificate of these pages", "CERTIFICATE"], WEB_KEY: ["Private key of these pages", "PRIVATE KEY"] };

export default function Certificates() {
  const r = useResource("/certificates");
  const [dialog, ask] = useConfirm();
  const renew = () =>
    ask({
      title: "Make a new certificate?",
      text: "The browser shows its warning again, because it does not know the new certificate. It works after a restart.",
      yes: "MAKE NEW",
      run: async () => (await sendNow("POST", "/certificates/new-web", {})) && r.reload(),
    });
  return (
    <Page title="Certificates" note="For encrypted connections. Stored texts and keys are never shown">
      {dialog}
      <ResourceState r={r} what="the certificates" />
      {r.data && (
        <>
          <Block title="MQTT" note="Needed for the transport TLS or WSS" names={namesOf("MQTT")} r={r} />
          <Block title="HTTP server" note="Needed for an https address with its own authority" names={namesOf("HTTP")} r={r} />
          <Block
            title="These web pages" note="Certificate and key come together" names={WEB} r={r} fixed
            extra={<Btn kind="light" onClick={renew}>MAKE A NEW ONE</Btn>}
          />
        </>
      )}
    </Page>
  );
}
