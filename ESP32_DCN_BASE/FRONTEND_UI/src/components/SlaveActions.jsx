// What a person can do with a connected slave: change a value, or send a command of its template.
import { useState } from "react";
import { Btn, Check, Dialog, Field, ResourceState, useConfirm } from "../ui";
import { valueText } from "../ui/values";
import { sendNow, useResource } from "../lib/api";

export function Change({ device, point, onClose, onDone }) {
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

/** Only for a blocked slave: its errors are 0 again, and the device reads it as before. */
export const CommReset = ({ device, onDone }) => {
  const [busy, setBusy] = useState(false);
  const press = async () => {
    setBusy(true);
    if (await sendNow("POST", "/devices/comm-reset", { DEVICE: device.NUMBER }, `${device.NAME} is read again`)) onDone?.();
    setBusy(false);
  };
  return <Btn busy={busy} onClick={press} aria-label={`Reset the communication of ${device.NAME}`}>COMM RESET</Btn>;
};

/** The commands of a template, such as start and stop. The template is read only when somebody wants them. */
export const Commands = ({ device }) => {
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
