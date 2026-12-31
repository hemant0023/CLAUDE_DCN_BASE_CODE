// All values of one connected device, and the changes and commands that its template allows. Shown on the home page.
import { useState } from "react";
import { Btn, Card, Check, Dialog, Field, Note, ResourceState, useConfirm } from "../ui";
import { DeviceState, Value, agoText, valueText } from "../ui/values";
import { may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { portText } from "../lib/lists";

function Change({ device, point, onClose, onDone }) {
  const isBit = !!point.BOOL;
  const [text, setText] = useState(point.VALUE === null ? "" : isBit ? !!point.VALUE : String(point.VALUE));
  const [busy, setBusy] = useState(false);
  const save = async (e) => {
    e.preventDefault();
    setBusy(true);
    const answer = await sendNow("POST", "/devices/command", { DEVICE: device.NUMBER, POINT: point.NAME, VALUE: Number(text) }, "The device took the value");
    setBusy(false);
    if (answer) {
      onDone();
      onClose();
    }
  };
  return (
    <Dialog title={`Change ${point.LABEL || point.NAME}`} onClose={onClose}>
      <form onSubmit={save} className="space-y-4">
        <p className="text-sm text-mute">{device.NAME}, now {valueText(point)} {point.UNIT}</p>
        {isBit
          ? <Check label="On" value={text} onChange={setText} />
          : <Field label="New value" unit={point.UNIT} type="number" value={text} onChange={setText} />}
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit" busy={busy} disabled={text === ""}>SEND</Btn>
        </div>
      </form>
    </Dialog>
  );
}

/** The commands of a template, such as start and stop. The template is read only when somebody wants them. */
const Commands = ({ device }) => {
  const [open, setOpen] = useState(false);
  const [dialog, ask] = useConfirm();
  const [busy, setBusy] = useState("");
  const r = useResource(open ? `/templates/${device.TEMPLATE}` : null);
  const run = async (c) => {
    setBusy(c.NAME);
    await sendNow("POST", "/devices/command", { DEVICE: device.NUMBER, COMMAND: c.NAME }, `${c.LABEL || c.NAME}: done`);
    setBusy("");
  };
  if (!open) return <Btn kind="light" onClick={() => setOpen(true)}>COMMANDS</Btn>;
  const list = r.data?.COMMANDS || [];
  return (
    <div className="flex flex-wrap gap-2 items-center">
      {dialog}
      <ResourceState r={r} what="the commands" />
      {r.data && !list.length && <span className="text-sm text-mute">This kind of device has no commands</span>}
      {list.map((c) => (
        <Btn
          key={c.NAME}
          kind="light"
          busy={busy === c.NAME}
          disabled={!!busy}
          onClick={() => ask({ title: `${c.LABEL || c.NAME}?`, text: `This is sent to ${device.NAME} at once.`, yes: "SEND", run: () => run(c) })}
        >
          {c.LABEL || c.NAME}
        </Btn>
      ))}
    </div>
  );
};

const FIRST = 6;
/** onChanged: a value was sent, so the caller may read again. */
export default function DeviceValues({ d, Icon, onChanged }) {
  const [edit, setEdit] = useState(null);
  const [all, setAll] = useState(false);
  const control = may("DEVICES", "CONTROL") && d.STATE !== "OFF";
  // Voltage, current and power say more at a glance than the counters of a meter.
  const counter = (p) => /arh$|Ah$|Wh$/.test(p.UNIT || "");
  const points = all ? d.POINTS : [...d.POINTS].sort((a, b) => counter(a) - counter(b)).slice(0, FIRST);
  return (
    <Card
      title={d.NAME}
      Icon={Icon}
      note={`${portText(d.PORT)}${d.SLAVE ? `, address ${d.SLAVE}` : ""}. Last answer ${agoText(d.LAST_ANSWER_S).toLowerCase()}`}
      actions={<DeviceState state={d.STATE} />}
    >
      {edit && <Change device={d} point={edit} onClose={() => setEdit(null)} onDone={onChanged} />}
      {d.ERROR && <div className="mb-3"><Note kind={d.STATE === "GOOD" ? "warn" : "error"}>Last error: {sentence(d.ERROR)}</Note></div>}
      <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">
        {points.map((p) => <Value key={p.NAME} p={p} onClick={p.WRITE && control ? () => setEdit(p) : undefined} />)}
      </div>
      <div className="flex flex-wrap gap-2 mt-3 empty:hidden">
        {d.POINTS.length > FIRST && <Btn kind="light" onClick={() => setAll(!all)}>{all ? "FEWER VALUES" : `ALL ${d.POINTS.length} VALUES`}</Btn>}
        {control && d.PORT !== "BOARD" && may("TEMPLATES") && <Commands device={d} />}
      </div>
    </Card>
  );
}
