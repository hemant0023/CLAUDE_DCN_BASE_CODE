// Certificates with their state and the form to store them. Used by the pages Certificates and Cloud server.
// names: { name in the device: [text on the page, what the PEM text must hold, true when optional] }
import { useState } from "react";
import toast from "react-hot-toast";
import { Badge, Btn, Card, Field, Grid, Note, Table, useConfirm, when } from "../ui";
import { errorText, may, send, sendNow } from "../lib/api";
import { pemProblem } from "../lib/pem";

const DAY = 86400000;
const LARGEST_FILE = 20000;
const stateOf = (c) => {
  if (!c?.SET) return ["off", "Not stored"];
  const days = c.EXPIRES ? (c.EXPIRES * 1000 - Date.now()) / DAY : Infinity;
  if (days < 0) return ["bad", "Expired"];
  if (c.SELF_MADE) return ["good", "Made by the device"];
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

export default function CertBlock({ title, note, names, r, removeText, extra, path = "/certificates", module = "CERTIFICATES" }) {
  const [text, setText] = useState({});
  const [busy, setBusy] = useState(false);
  const [dialog, ask] = useConfirm();
  const change = may(module, "CONFIGURE");
  const given = Object.entries(text).filter(([, x]) => x.trim());
  const wrong = given.some(([n, x]) => pemProblem(x, names[n][1]));
  const needed = Object.keys(names).filter((n) => !names[n][2]);
  const there = needed.filter((n) => text[n]?.trim()).length;
  // A certificate and its key belong together. An optional one can also come alone.
  const all = given.length > 0 && (there === needed.length || there === 0);
  const save = async () => {
    setBusy(true);
    try {
      await send("POST", path, Object.fromEntries(given.map(([n, x]) => [n, `${x.trim()}\n`])));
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
      title: `Remove: ${label}?`, text: removeText, yes: "REMOVE", danger: true,
      run: async () => (await sendNow("DELETE", `${path}?NAME=${name}`)) && r.reload(),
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
              c?.SET && !c.SELF_MADE && !name.endsWith("_KEY") && change && <Btn key="d" kind="light" onClick={() => remove(name, label)}>REMOVE</Btn>,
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
              <Btn busy={busy} disabled={!all || wrong} onClick={save}>SAVE</Btn>
            </div>
          </>
        )}
      </div>
    </Card>
  );
}
