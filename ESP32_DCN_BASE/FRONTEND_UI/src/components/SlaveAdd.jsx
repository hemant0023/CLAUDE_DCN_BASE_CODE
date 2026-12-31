// Adds a slave step by step: slave address, name, type, and then only the steps that belong to that type.
// The steps come from the JSON files in the device, see lib/setup.js. A choice that is added there is shown here by itself.
import { useState } from "react";
import { FiList, FiPlus } from "react-icons/fi";
import { Btn, Field, Loading, Note, Pick, ResourceState } from "../ui";
import RegisterTable from "./RegisterTable";
import { errorText, may, refusedField, send, useResource } from "../lib/api";
import { choiceText } from "../lib/labels";
import { PORTS, portText } from "../lib/lists";
import { groupOf, topOf, topTypes, needsChange, walkSteps, workTogether } from "../lib/setup";

const LINE = ["PROTOCOL", "BAUD_RATE", "PARITY", "DATA_BITS", "STOP_BITS"];
const PROTOCOL_TEXT = { MODBUS_RTU: "Modbus RTU", MODBUS_ASCII: "Modbus ASCII" };
/** Four numbers from 0 to 255. */
const isIp = (t) => /^(\d{1,3}\.){3}\d{1,3}$/.test(t) && t.split(".").every((n) => +n <= 255);
const isSerial = (port) => port !== "TCP" && port !== "BOARD" && port !== "LOGIC";
const LOGIC_PLACES = 4; // of programs. The device checks how many it has
const portModule = (port) => (port === "RS232" ? "RS232" : "RS485");
const portPath = (port) => (port === "RS232" ? "/rs232" : `/rs485/${port.slice(-1)}`);

/** The first address on this line that nobody uses. For a logic program its place. */
const freeSlave = (devices, port, host) => {
  const used = new Set(devices.filter((d) => d.PORT === port && (port !== "TCP" || d.HOST === host)).map((d) => d.SLAVE));
  for (let n = 1; n <= (port === "LOGIC" ? LOGIC_PLACES : 247); n++) if (!used.has(n)) return String(n);
  return "";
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

/** Speed and format of the line. Closed at first, because the usual values fit most devices. */
const LineSettings = ({ line, others, anyProtocol, onChange }) => (
  <details className="border border-line rounded-box px-3">
    <summary className="cursor-pointer min-h-[44px] flex items-center text-sm">
      <span>Line: <b>{anyProtocol && `${PROTOCOL_TEXT[line.PROTOCOL]}, `}{line.BAUD_RATE} baud, {line.PARITY === "NONE" ? "no" : choiceText(line.PARITY).toLowerCase()} parity, {line.DATA_BITS} data bits, {line.STOP_BITS} stop</b> <span className="text-accent font-semibold">Change</span></span>
    </summary>
    <div className="grid grid-cols-2 gap-3 pb-3">
      {anyProtocol && (
        <div className="col-span-2">
          <Pick label="Protocol" value={line.PROTOCOL} disabled={others > 0} onChange={(v) => onChange({ PROTOCOL: v })} options={Object.entries(PROTOCOL_TEXT).map(([value, label]) => ({ value, label }))} />
        </div>
      )}
      <Pick label="Speed" unit="baud" value={line.BAUD_RATE} onChange={(v) => onChange({ BAUD_RATE: v })} options={[1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200]} empty={String(line.BAUD_RATE)} />
      <Pick label="Parity" value={line.PARITY} onChange={(v) => onChange({ PARITY: v })} options={["NONE", "EVEN", "ODD"].map((v) => ({ value: v, label: choiceText(v) }))} />
      <Pick label="Data bits" value={line.DATA_BITS} onChange={(v) => onChange({ DATA_BITS: v })} options={[7, 8]} />
      <Pick label="Stop bits" value={line.STOP_BITS} onChange={(v) => onChange({ STOP_BITS: v })} options={[1, 2]} />
      {others > 0 && <p className="col-span-2 text-xs text-mute">These count for all slaves on this port.</p>}
    </div>
  </details>
);

/** How often the slave is read. Closed at first, because the settings of the port fit most devices. */
const ReadSettings = ({ x, bad, set }) => (
  <details open={bad.SCAN_MS || bad.TIMEOUT_MS ? true : undefined} className="border border-line rounded-box px-3">
    <summary className="cursor-pointer min-h-[44px] flex items-center text-sm">
      <span>Reading: <b>{x.scan ? `every ${x.scan} ms` : "as the port is set"}</b> <span className="text-accent font-semibold">Change</span></span>
    </summary>
    <div className="grid grid-cols-2 gap-3 pb-3">
      <Field label="Read every" unit="ms" inputMode="numeric" value={x.scan} error={bad.SCAN_MS} placeholder="As the port" onChange={(t) => set({ scan: t.trim() })} />
      <Field label="Wait for an answer" unit="ms" inputMode="numeric" value={x.wait} error={bad.TIMEOUT_MS} placeholder="As the port" onChange={(t) => set({ wait: t.trim() })} />
    </div>
  </details>
);

/** types: the list of /setup-menu. type: the one that works now. devices: all stored slaves. ports: those that this board has. */
export default function SlaveAdd({ types, type: now, templates, devices, ports, onAdded, onClose }) {
  const [x, setX] = useState({ slave: null, name: "", type: now, picks: {}, port: "RS485_1", host: "", tcp: "502", scan: "", wait: "", line: {} });
  const [bad, setBad] = useState({});
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);
  const [registers, setRegisters] = useState(false);
  const menu = useResource(`/setup-menu/${x.type}`);
  const set = (patch) => {
    setX({ ...x, ...patch });
    setBad({});
    setError("");
  };
  const plan = walkSteps(menu.data?.STEPS, x.picks);
  const port = plan.SET.PORT || x.port;
  const tcp = port === "TCP";
  const serial = isSerial(port);
  const mayLine = may(portModule(port), "CONFIGURE");
  const stored = useResource(serial && may(portModule(port)) ? portPath(port) : null);

  const mine = devices.filter((d) => workTogether(types, d.TYPE, x.type)); // these work at the same time
  const logic = port === "LOGIC";
  // The places of programs are the same for all systems.
  const slave = x.slave ?? freeSlave(logic ? devices : mine, port, x.host);
  const twin = mine.find((d) => d.PORT === port && port !== "BOARD" && String(d.SLAVE) === slave && (!tcp || d.HOST === x.host));
  const others = mine.filter((d) => d.PORT === port).length;
  // Only what the steps ask for, and what is changed here, is different from the stored line.
  const modbus = PROTOCOL_TEXT[stored.data?.PROTOCOL] ? stored.data.PROTOCOL : "MODBUS_RTU";
  const line = stored.data && { ...Object.fromEntries(LINE.map((k) => [k, stored.data[k]])), PROTOCOL: modbus, ...Object.fromEntries(LINE.filter((k) => plan.SET[k] !== undefined).map((k) => [k, plan.SET[k]])), ...x.line };
  const lineChange = line && Object.fromEntries([["ENABLED", true], ...Object.entries(line)].filter(([k, v]) => stored.data[k] !== v));
  const clash = line && others > 0 && stored.data.ENABLED && line.PROTOCOL !== stored.data.PROTOCOL;
  const alsoHere = devices.filter((d) => d.PORT === port && !mine.includes(d)).length;
  const disturbs = alsoHere > 0 && lineChange && Object.keys(lineChange).some((k) => k !== "ENABLED");
  const lineLocked = lineChange && Object.keys(lineChange).length > 0 && !mayLine;
  const changesType = needsChange(types, now, x.type);
  const typeName = (id) => types.find((t) => t.ID === id)?.LABEL || id;
  const own = plan.done && !plan.TEMPLATE;
  const top = topOf(types, x.type);
  const group = groupOf(types, top);
  const choice = (t) => ({ value: t.ID, label: t.WORKS ? t.LABEL : `${t.LABEL} (${t.ERROR ? "file has a mistake" : "not ready yet"})`, disabled: !t.WORKS });
  const template = templates.find((t) => t.ID === plan.TEMPLATE);
  const lost = plan.done && plan.TEMPLATE && !template;

  const check = () => {
    const b = {};
    if (!x.name.trim()) b.NAME = "Enter a name";
    if (port !== "BOARD" && (!/^\d+$/.test(slave) || +slave > (tcp ? 255 : logic ? LOGIC_PLACES : 247) || (!tcp && +slave < 1))) b.SLAVE = tcp ? "0 to 255" : logic ? `1 to ${LOGIC_PLACES}. Remove a program first if all are used` : "1 to 247";
    if (!b.SLAVE && twin) b.SLAVE = `${twin.NAME} has this address on the same line already`;
    if (tcp && !isIp(x.host)) b.HOST = "Four numbers from 0 to 255, such as 192.168.1.50";
    if (tcp && !(+x.tcp >= 1 && +x.tcp <= 65535)) b.TCP_PORT = "1 to 65535";
    if (x.scan && !(+x.scan <= 86400000)) b.SCAN_MS = "0 to 86400000";
    if (x.wait && !(+x.wait <= 10000)) b.TIMEOUT_MS = "0 to 10000";
    setBad(b);
    return !Object.keys(b).length;
  };
  /** The line first, because the slave needs it. The type last, so nothing changes when the slave is refused. */
  const add = async (TEMPLATE) => {
    if (lineChange && Object.keys(lineChange).length) await send("PUT", portPath(port), lineChange);
    const more = Object.fromEntries(["SCAN_MS", "TIMEOUT_MS", "WORD_ORDER"].filter((k) => plan.SET[k] !== undefined).map((k) => [k, plan.SET[k]]));
    if (x.scan) more.SCAN_MS = +x.scan;
    if (x.wait) more.TIMEOUT_MS = +x.wait;
    await send("POST", "/devices", { NAME: x.name.trim(), TYPE: x.type, TEMPLATE, PORT: port, ...(port !== "BOARD" && { SLAVE: +slave }), ...(tcp && { HOST: x.host, TCP_PORT: +x.tcp }), ...more });
    if (changesType) await send("PUT", "/device", { OPERATION: x.type });
  };
  const refuse = (e) => {
    const why = refusedField(e);
    if (["NAME", "SLAVE", "HOST", "TCP_PORT", "PORT", "SCAN_MS", "TIMEOUT_MS"].includes(why?.FIELD)) setBad({ [why.FIELD]: why.REASON });
    else setError(errorText(e));
  };
  const submit = async (e) => {
    e.preventDefault();
    e.stopPropagation();
    if (!check()) return;
    if (own) return setRegisters(true);
    setBusy(true);
    try {
      await add(plan.TEMPLATE);
      onAdded(x.name.trim());
    } catch (error_) {
      refuse(error_);
      setBusy(false);
    }
  };
  const addOwn = async (points) => {
    const ID = freeId(templates, x.name);
    await send("POST", "/templates", { ID, NAME: x.name.trim(), CATEGORY: "OTHER", POINTS: points });
    try {
      await add(ID);
    } catch (e) {
      // Without its slave nobody needs this template, and the next try makes it again.
      await send("DELETE", `/templates/${ID}`).catch(() => {});
      throw e;
    }
    onAdded(x.name.trim());
  };
  const waiting = devices.filter((d) => d.IN_USE && !mine.includes(d)).length;
  const withOthers = types.find((t) => t.ID === x.type)?.WITH_OTHERS;
  return (
    <form onSubmit={submit} noValidate className="space-y-4">
      {registers && <RegisterTable title={`Values of ${x.name}`} points={plan.DEFAULT?.POINTS} yes="ADD SLAVE" save={addOwn} onClose={() => setRegisters(false)} />}
      <div className="grid grid-cols-[130px_1fr] gap-3">
        <Field label={logic ? "Place" : "Slave address"} inputMode="numeric" maxLength={3} value={port === "BOARD" ? "" : slave} error={bad.SLAVE} disabled={port === "BOARD"} hint={port === "BOARD" ? "Not needed" : ""} onChange={(t) => set({ slave: t.trim() })} />
        <Field label="Slave name" value={x.name} maxLength={31} error={bad.NAME} placeholder="Main panel" autoFocus onChange={(t) => set({ name: t })} />
      </div>
      <Pick
        label="Slave type" value={top} onChange={(t) => set({ type: t, picks: {}, line: {} })}
        options={topTypes(types).map(choice)}
      />
      {group.length > 0 && (
        <Pick
          label="Controller" value={x.type} onChange={(t) => set({ type: t, picks: {}, line: {} })}
          options={group.map((t) => (t.ID === top ? { ...choice(t), label: "Own controller, of this project" } : choice(t)))}
        />
      )}
      {changesType && <Note kind="warn">{!withOthers && "A custom system works alone. "}The device changes to {typeName(x.type)}{waiting ? `, and ${waiting === 1 ? "1 slave waits" : `${waiting} slaves wait`} until you change back` : ""}{withOthers && ". Energy meters, PID controllers, sensors and Modbus slaves go on beside it. It starts after a restart"}.</Note>}
      {!menu.data && <ResourceState r={menu} what="the choices" />}
      {plan.shown.map(({ key, step, chosen }) => (
        <Pick
          key={key} label={step.LABEL || step.ID} value={chosen?.ID || ""} empty="Choose" hint={chosen?.NOTE || step.NOTE}
          onChange={(id) => set({ picks: { ...x.picks, [key]: id }, line: {} })} options={(step.OPTIONS || []).map((o) => ({ value: o.ID, label: o.LABEL || o.ID }))}
        />
      ))}
      {plan.done && menu.data && (
        <>
          {!plan.SET.PORT && <Pick label="Connected to" value={x.port} error={bad.PORT} onChange={(p) => set({ port: p, line: {} })} options={ports} />}
          {tcp && (
            <div className="grid grid-cols-[1fr_100px] gap-3">
              <Field label="IP address" value={x.host} error={bad.HOST} placeholder="192.168.1.50" onChange={(t) => set({ host: t.trim() })} />
              <Field label="TCP port" inputMode="numeric" value={x.tcp} error={bad.TCP_PORT} onChange={(t) => set({ tcp: t })} />
            </div>
          )}
          {serial && stored.loading && !stored.data && <Loading text="Reading the port" />}
          {line && mayLine && !clash && <LineSettings line={line} others={others} anyProtocol={own && !plan.SET.PROTOCOL} onChange={(patch) => setX({ ...x, line: { ...x.line, ...patch } })} />}
          {logic && <Note kind="warn">The outputs of this program start to work at once. Make sure that nobody is at the machine.</Note>}
          {own && port !== "BOARD" && <ReadSettings x={x} bad={bad} set={set} />}
          {clash && <Note kind="warn">The slaves on {portText(port)} use {choiceText(stored.data.PROTOCOL)}. One port works with one protocol, so choose another port.</Note>}
          {disturbs && !clash && <Note kind="warn">{alsoHere} {alsoHere === 1 ? "slave" : "slaves"} of another system also {alsoHere === 1 ? "uses" : "use"} {portText(port)}. The new line settings count for {alsoHere === 1 ? "it" : "them"} too.</Note>}
          {lineLocked && <Note kind="warn">This port is not set for this slave yet. Ask a master admin.</Note>}
          {lost && <Note kind="warn">The device has no template {plan.TEMPLATE}. The file of this choice in the device names it.</Note>}
        </>
      )}
      {error && <Note kind="error">The device refused this: {error}</Note>}
      <div className="flex justify-end gap-2 pt-1">
        <Btn kind="light" onClick={onClose}>CANCEL</Btn>
        <Btn type="submit" busy={busy} disabled={!menu.data || !plan.done || lost || clash || lineLocked || (serial && !line && may(portModule(port)))}>{own ? <><FiList /> NEXT: VALUES</> : <><FiPlus /> ADD SLAVE</>}</Btn>
      </div>
    </form>
  );
}
export const SLAVE_PORTS = PORTS.filter((p) => p.value !== "BOARD" && p.value !== "LOGIC");
