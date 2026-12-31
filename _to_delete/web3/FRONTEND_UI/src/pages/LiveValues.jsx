// What the connected devices measure now. A value can be changed here when its template allows it.
import { useState } from "react";
import { Link } from "react-router-dom";
import { FiActivity } from "react-icons/fi";
import { Btn, Card, Check, Dialog, Field, Note, Page, Pick, ResourceState, useConfirm } from "../ui";
import { DeviceState, Value, agoText, valueText } from "../ui/values";
import { may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { portText } from "../lib/lists";

export const page = {
  to: "/live", label: "Live values", note: "All values of all devices, and changes", Icon: FiActivity, need: "DEVICES", group: "MAIN", order: 30,
};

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

export default function LiveValues() {
  const r = useResource("/devices/live", { poll: 2000 });
  const [show, setShow] = useState("ALL");
  const [edit, setEdit] = useState(null);
  const control = may("DEVICES", "CONTROL");
  const all = r.data?.ITEMS || [];
  const devices = all.filter((d) => show === "ALL" || String(d.NUMBER) === show);
  return (
    <Page
      title="Live values"
      note="What the connected devices measure now"
      actions={all.length > 1 && (
        <div className="w-56">
          <Pick label="Show" value={show} onChange={setShow} options={[{ value: "ALL", label: "All devices" }, ...all.map((d) => ({ value: String(d.NUMBER), label: d.NAME }))]} />
        </div>
      )}
    >
      {edit && <Change {...edit} onClose={() => setEdit(null)} onDone={r.reload} />}
      {!r.data && <ResourceState r={r} what="the live values" />}
      {r.data && r.error && <Note kind="error">No new values: {r.error}</Note>}
      {r.data && !all.length && (
        <Note>
          No device is set up yet. {may("DEVICES", "CONFIGURE") && <Link to="/devices" className="font-semibold underline">Add the first device</Link>}
        </Note>
      )}
      {devices.map((d) => (
        <Card
          key={d.NUMBER}
          title={d.NAME}
          note={`${portText(d.PORT)}${d.SLAVE ? `, address ${d.SLAVE}` : ""}. Last answer ${agoText(d.LAST_ANSWER_S).toLowerCase()}`}
          actions={<DeviceState state={d.STATE} />}
        >
          {d.ERROR && <div className="mb-3"><Note kind={d.STATE === "GOOD" ? "warn" : "error"}>Last error: {sentence(d.ERROR)}</Note></div>}
          <div className="grid grid-cols-2 sm:grid-cols-3 md:grid-cols-4 lg:grid-cols-6 gap-2">
            {d.POINTS.map((p) => (
              <Value key={p.NAME} p={p} onClick={p.WRITE && control && d.STATE !== "OFF" ? () => setEdit({ device: d, point: p }) : undefined} />
            ))}
          </div>
          {control && d.STATE !== "OFF" && d.PORT !== "BOARD" && may("TEMPLATES") && <div className="mt-3"><Commands device={d} /></div>}
        </Card>
      ))}
    </Page>
  );
}
