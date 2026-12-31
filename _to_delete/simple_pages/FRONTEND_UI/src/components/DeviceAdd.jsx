// The form that adds a device to a line: kind, maker, model, name, port, address. All choices come from the templates.
import { useState } from "react";
import { FiList, FiPlus } from "react-icons/fi";
import { Btn, Field, Note, Pick } from "../ui";
import RegisterTable from "./RegisterTable";
import { may, refusedField, errorText, send } from "../lib/api";
import { CATEGORY_TEXT } from "../lib/lists";

const OWN = "*OWN*"; // a device without a template: the person writes its register list
const NO_MAKER = "Any maker";

/** The first address on this line that nobody uses. */
const freeSlave = (devices, port, host) => {
  const used = new Set(devices.filter((d) => d.PORT === port && (port !== "TCP" || d.HOST === host)).map((d) => d.SLAVE));
  for (let n = 1; n < 248; n++) if (!used.has(n)) return String(n);
  return "";
};
const freeName = (devices, base) => {
  const used = new Set(devices.map((d) => d.NAME.toLowerCase()));
  for (let n = 1; ; n++) {
    const name = `${base.slice(0, 28)} ${n}`;
    if (!used.has(name.toLowerCase())) return name;
  }
};
/** A template needs a short name of its own: letters, digits, _ and -. */
const freeId = (templates, name) => {
  const base = name.toUpperCase().replace(/[^A-Z0-9]+/g, "-").replace(/^-|-$/g, "").slice(0, 12) || "OWN";
  const used = new Set(templates.map((t) => t.ID.toUpperCase()));
  for (let n = 1; ; n++) {
    const id = n === 1 ? base : `${base}-${n}`;
    if (!used.has(id)) return id;
  }
};

/** kind: the operation that is chosen on the page, or "ALL". ports: those that this board has. */
export default function DeviceAdd({ kind, kinds, templates, devices, ports, full, onAdded, onClose }) {
  const [x, setX] = useState({ kind: kind === "ALL" ? kinds[0] : kind, maker: "", model: "", name: null, port: "RS485_1", slave: null, host: "", tcp: "502" });
  const [bad, setBad] = useState({});
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  const [registers, setRegisters] = useState(false);
  const set = (patch) => {
    setX({ ...x, ...patch });
    setBad({});
    setError("");
  };
  const makerOf = (t) => t.MAKER || NO_MAKER;
  const ofKind = templates.filter((t) => t.CATEGORY === x.kind);
  const mayOwn = may("TEMPLATES", "CONFIGURE");
  const makers = [...new Set(ofKind.map(makerOf))].sort();
  const maker = makers.includes(x.maker) || (x.maker === OWN && mayOwn) ? x.maker : makers[0] || (mayOwn ? OWN : "");
  const models = ofKind.filter((t) => makerOf(t) === maker);
  const own = maker === OWN;
  const model = models.find((t) => t.ID === x.model) || models[0];
  const name = x.name ?? freeName(devices, own ? CATEGORY_TEXT[x.kind] || "Device" : model?.NAME || "Device");
  const slave = x.slave ?? freeSlave(devices, x.port, x.host);
  const tcp = x.port === "TCP";
  const twin = devices.find((d) => d.PORT === x.port && String(d.SLAVE) === slave && (!tcp || d.HOST === x.host));

  const check = () => {
    const b = {};
    if (!name.trim()) b.NAME = "Enter a name";
    if (!/^\d+$/.test(slave) || +slave > (tcp ? 255 : 247) || (!tcp && +slave < 1)) b.SLAVE = tcp ? "0 to 255" : "1 to 247";
    if (tcp && !/^(\d{1,3}\.){3}\d{1,3}$/.test(x.host)) b.HOST = "Such as 192.168.1.50";
    if (tcp && !(+x.tcp >= 1 && +x.tcp <= 65535)) b.TCP_PORT = "1 to 65535";
    setBad(b);
    return !Object.keys(b).length;
  };
  const add = (TEMPLATE) => send("POST", "/devices", { NAME: name.trim(), TEMPLATE, PORT: x.port, SLAVE: +slave, ...(tcp && { HOST: x.host, TCP_PORT: +x.tcp }) });
  const refuse = (e) => {
    const why = refusedField(e);
    if (["NAME", "SLAVE", "HOST", "TCP_PORT", "PORT"].includes(why?.FIELD)) setBad({ [why.FIELD]: why.REASON });
    else setError(errorText(e));
  };
  const submit = async (e) => {
    e.preventDefault();
    e.stopPropagation();
    if (!check()) return;
    if (own) return setRegisters(true);
    setBusy(true);
    try {
      await add(model.ID);
      onAdded(name);
    } catch (error_) {
      refuse(error_);
      setBusy(false);
    }
  };
  const addOwn = async (points) => {
    const ID = freeId(templates, name);
    await send("POST", "/templates", { ID, NAME: name.trim(), CATEGORY: x.kind, POINTS: points });
    try {
      await add(ID);
    } catch (e) {
      // Without its device nobody needs this template, and the next try makes it again.
      await send("DELETE", `/templates/${ID}`).catch(() => {});
      throw e;
    }
    onAdded(name);
  };
  return (
    <form onSubmit={submit} noValidate className="space-y-3">
      {registers && <RegisterTable title={`Registers of ${name}`} yes="ADD DEVICE" save={addOwn} onClose={() => setRegisters(false)} />}
      <Pick label="Kind of device" value={x.kind} onChange={(k) => set({ kind: k, maker: "", model: "", name: null })} options={kinds.map((k) => ({ value: k, label: CATEGORY_TEXT[k] || k }))} />
      <Pick
        label="Make" value={maker} onChange={(m) => set({ maker: m, model: "", name: null })}
        options={[...makers.map((m) => ({ value: m, label: m })), ...(mayOwn ? [{ value: OWN, label: "Others, own register list" }] : [])]}
      />
      {!own && <Pick label="Model" value={model?.ID || ""} onChange={(m) => set({ model: m, name: null })} options={models.map((t) => ({ value: t.ID, label: t.NAME }))} />}
      <Field label="Device name" value={name} maxLength={31} error={bad.NAME} onChange={(t) => set({ name: t })} />
      <Pick label="Connected to" value={x.port} error={bad.PORT} onChange={(p) => set({ port: p, slave: null })} options={ports} />
      {tcp && (
        <div className="grid grid-cols-[1fr_100px] gap-3">
          <Field label="IP address" value={x.host} error={bad.HOST} placeholder="192.168.1.50" onChange={(t) => set({ host: t.trim() })} />
          <Field label="TCP port" inputMode="numeric" value={x.tcp} error={bad.TCP_PORT} onChange={(t) => set({ tcp: t })} />
        </div>
      )}
      <Field
        label="Slave ID" inputMode="numeric" value={slave} error={bad.SLAVE} onChange={(t) => set({ slave: t.trim() })}
        hint={twin ? `${twin.NAME} has this address on the same line already` : "As set in the device. This one is free"}
      />
      {error && <Note kind="error">The device refused this: {error}</Note>}
      {full && <Note kind="warn">The list is full. Remove a device first.</Note>}
      <div className="flex justify-end gap-2 pt-1">
        {onClose && <Btn kind="light" onClick={onClose}>CANCEL</Btn>}
        <Btn type="submit" busy={busy} disabled={full || (!own && !model)}>{own ? <><FiList /> REGISTER LIST</> : <><FiPlus /> ADD DEVICE</>}</Btn>
      </div>
    </form>
  );
}
