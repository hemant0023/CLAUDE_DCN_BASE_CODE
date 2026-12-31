// DCN configuration, the tab "Operations and slaves": what this device works with, and the devices on its lines.
// Everything here comes from the templates in the device, so a new kind of device needs no new page.
import { useMemo, useState } from "react";
import { Link } from "react-router-dom";
import axios from "axios";
import toast from "react-hot-toast";
import { FiCpu, FiList, FiPlus, FiSettings, FiTrash2 } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Page, ResourceState, Table, useConfirm } from "../ui";
import { LeaveGuard } from "../ui/schemaForm";
import { DeviceState, agoText } from "../ui/values";
import DeviceAdd from "../components/DeviceAdd";
import DeviceEditor from "../components/DeviceEditor";
import OperationPick from "../components/OperationPick";
import RegisterTable from "../components/RegisterTable";
import { errorText, may, send, sendNow, useResource } from "../lib/api";
import { useAbout } from "../lib/device";
import { sentence } from "../lib/labels";
import { PORTS, deviceFields, portText } from "../lib/lists";
import { operationsOf } from "../lib/operations";
import { fromForm, toForm } from "../lib/schema";

export const page = {
  to: "/devices", label: "Operations and slaves", note: "Energy meters, PID, sensors, water: add and change", Icon: FiCpu, need: "DEVICES", right: "CONFIGURE",
  group: "CONFIGURATION", order: 10, tab: 20,
};

const SERIAL = PORTS.filter((p) => !["TCP", "BOARD"].includes(p.value));
const BOX = "h-10 px-2 rounded-box border bg-bg text-ink text-sm w-full";

const IconBtn = ({ Icon, label, red, ...p }) => (
  <button type="button" aria-label={label} title={label} className={`h-10 w-10 grid place-items-center shrink-0 rounded-box border border-line enabled:hover:bg-tint disabled:opacity-40 ${red ? "text-bad" : "text-ink"}`} {...p}>
    <Icon size={17} aria-hidden="true" />
  </button>
);

/** The water controller is a work of this device itself, so it is switched on here and set on its own page. */
const WaterCard = () => {
  const r = useResource(may("DEVICE") ? "/device" : null);
  const [dialog, ask] = useConfirm();
  const mode = r.data?.DEVICE_MODE;
  if (!mode) return null;
  const on = mode === "WATER_CONTROLLER";
  const change = () =>
    ask({
      title: on ? "Switch the water controller off?" : "Switch the water controller on?",
      text: on ? "The pump motors are not controlled any more after the next restart." : "It works after the next restart. Set its sensors and motors first. Data logging goes on beside it.",
      yes: on ? "SWITCH OFF" : "SWITCH ON",
      danger: on,
      run: async () => (await sendNow("PUT", "/device", { DEVICE_MODE: on ? "DATA_LOGGER" : "WATER_CONTROLLER" })) && r.reload(),
    });
  return (
    <Card title="Water controller of this device" note="Float sensors, tank level and pump motors on this board" actions={<Badge kind={on ? "good" : "off"}>{on ? "On" : "Off"}</Badge>}>
      {dialog}
      <div className="flex flex-wrap items-center gap-2">
        {may("DEVICE", "CONFIGURE") && <Btn kind="light" onClick={change}>{on ? "SWITCH OFF" : "SWITCH ON"}</Btn>}
        {may("WATER", "CONFIGURE") && <Link to="/water?tab=SETTINGS" className="text-sm font-semibold text-accent underline px-2">Sensors, motors and levels</Link>}
      </div>
    </Card>
  );
};

export default function Devices() {
  const r = useResource("/devices", { poll: 5000 });
  const t = useResource(may("TEMPLATES") ? "/templates" : null);
  const board = useResource(may("SERIAL") ? "/rs485" : null).data?.RS485_PORT_COUNT || 4;
  const fitted = SERIAL.filter((p) => p.value === "RS232" || +p.value.slice(-1) <= board);
  const waterOn = useAbout().data?.OPERATIONS?.includes("WATER_CONTROLLER");
  const [kind, setKind] = useState("ALL");
  const [edit, setEdit] = useState(null);
  const [adding, setAdding] = useState(false);
  const [added, setAdded] = useState(0); // a new number clears the form
  const [changes, setChanges] = useState({}); // by number of the device: { NAME, PORT, SLAVE }
  const [bad, setBad] = useState({});
  const [busy, setBusy] = useState(false);
  const [registers, setRegisters] = useState(null);
  const [dialog, ask] = useConfirm();
  const d = r.data;
  const devices = d?.ITEMS || [];
  const templates = t.data?.ITEMS;
  const kinds = t.data?.CHOICES.CATEGORY;
  const fields = useMemo(() => deviceFields((templates || []).map((x) => ({ value: x.ID })), []), [templates]);
  const dirty = Object.keys(changes).length > 0;
  const templateOf = (x) => templates?.find((k) => k.ID === x.TEMPLATE);

  const put = (x, name, value) => {
    const next = { ...changes[x.NUMBER], [name]: value };
    if (String(value) === String(x[name])) delete next[name];
    const { [x.NUMBER]: _, ...rest } = changes;
    setChanges(Object.keys(next).length ? { ...rest, [x.NUMBER]: next } : rest);
    setBad({ ...bad, [x.NUMBER]: "" });
  };
  const submit = async () => {
    const problems = {};
    Object.entries(changes).forEach(([n, c]) => {
      if (c.NAME !== undefined && !c.NAME.trim()) problems[n] = "Enter a name";
      if (c.SLAVE !== undefined && !(/^\d+$/.test(c.SLAVE) && +c.SLAVE >= 1 && +c.SLAVE <= 247)) problems[n] = "The slave ID goes from 1 to 247";
    });
    setBad(problems);
    if (Object.keys(problems).length) return;
    setBusy(true);
    const left = {};
    for (const [n, c] of Object.entries(changes)) {
      try {
        // The rest of the device stays as it is, so it is read first.
        const { data } = await axios.get(`/devices/${n}`);
        const next = { ...data.DATA, ...c };
        const shown = fields.filter((f) => next[f.NAME] !== undefined);
        await send("PUT", `/devices/${n}`, { ...fromForm(shown, toForm(shown, { ...next, SLAVE: +next.SLAVE })), POINTS: next.POINTS || [] });
      } catch (e) {
        left[n] = c;
        problems[n] = errorText(e);
      }
    }
    setChanges(left);
    setBad(problems);
    setBusy(false);
    if (Object.keys(left).length) toast.error("Not every device was saved, see the marked lines");
    else toast.success("Saved");
    r.reload();
  };
  const remove = (x) =>
    ask({
      title: `Remove ${x.NAME}?`, text: "It is not read any more. Values that were saved stay on the card.", yes: "REMOVE", danger: true,
      run: async () => {
        if (!(await sendNow("DELETE", `/devices/${x.NUMBER}`))) return;
        setChanges(({ [x.NUMBER]: _, ...rest }) => rest);
        r.reload();
      },
    });
  const openRegisters = async (x) => {
    try {
      setRegisters((await axios.get(`/templates/${x.TEMPLATE}`)).data.DATA);
    } catch (e) {
      toast.error(errorText(e));
    }
  };

  if (edit) {
    const close = () => setEdit(null);
    return (
      <Page title="Operations and slaves" note="All settings of one device">
        {templates && <DeviceEditor number={edit} templates={templates} onClose={close} onSaved={() => { close(); r.reload(); }} />}
      </Page>
    );
  }
  const form = templates && kinds && d && (
    <DeviceAdd
      key={`${kind} ${added}`} kind={kind} kinds={kinds.filter((k) => k !== "WATER_CONTROLLER" || templates.some((x) => x.CATEGORY === k))} templates={templates} devices={devices} ports={[...fitted, PORTS.find((p) => p.value === "TCP")]}
      full={devices.length >= d.DEVICES_MAX} onClose={adding ? () => setAdding(false) : undefined}
      onAdded={(name) => {
        toast.success(`${name} was added`);
        setAdding(false);
        setAdded(added + 1);
        r.reload();
        t.reload();
      }}
    />
  );
  const list = devices.filter((x) => kind === "ALL" || x.CATEGORY === kind);
  return (
    <Page
      wide title="Operations and slaves" note="What this device works with, and the devices on its lines"
      actions={
        <>
          <Btn className="lg:hidden" kind="light" disabled={!form} onClick={() => setAdding(true)}><FiPlus /> ADD DEVICE</Btn>
          <Btn kind="light" disabled={!dirty || busy} onClick={() => { setChanges({}); setBad({}); }}>UNDO</Btn>
          <Btn busy={busy} disabled={!dirty} onClick={submit}>SAVE</Btn>
        </>
      }
    >
      {dialog}
      <LeaveGuard when={dirty && !busy} />
      {adding && <Dialog title="Add a device" onClose={() => setAdding(false)}>{form}</Dialog>}
      {registers && (
        <RegisterTable
          title={`Registers of ${registers.NAME}`} points={registers.POINTS} most={t.data.CHOICES.POINTS_MAX} onClose={() => setRegisters(null)}
          save={async (POINTS) => {
            await send("PUT", `/templates/${registers.ID}`, { ...registers, POINTS });
            toast.success("Saved");
            r.reload();
          }}
        />
      )}
      {!d && <ResourceState r={r} what="the list of devices" />}
      {t.error && <ResourceState r={t} what="the templates" />}
      {kinds && d && (
        <OperationPick
          operations={operationsOf(kinds).map((o) => (o.id === "WATER_CONTROLLER" && waterOn ? { ...o, text: "This device" } : o))} total={devices.length} value={kind}
          count={(id) => devices.filter((x) => x.CATEGORY === id).length}
          onChange={setKind}
        />
      )}
      {["ALL", "WATER_CONTROLLER"].includes(kind) && <WaterCard />}
      {d && (
        <div className="grid lg:grid-cols-[320px_minmax(0,1fr)] gap-4 items-start">
          <div className="hidden lg:block"><Card title="Add a device">{!adding && (form || <ResourceState r={t} what="the templates" />)}</Card></div>
          <Card title="Connected devices" note={`${devices.length} of ${d.DEVICES_MAX} devices and ${d.POINTS} of ${d.POINTS_MAX} values are in use`}>
            <Table
              head={["No.", "Slave ID", "Device name", "Connected to", "State", ""]}
              empty={kind === "ALL" ? "No device yet" : "No device of this kind yet"}
              rows={list.map((x) => {
                const c = { ...x, ...changes[x.NUMBER] };
                const model = templateOf(x);
                const line = SERIAL.some((p) => p.value === x.PORT);
                const look = (key) => `${BOX} ${changes[x.NUMBER]?.[key] !== undefined ? "border-accent bg-tint" : "border-line"}`;
                return [
                  x.NUMBER,
                  line ? <input key="s" aria-label={`Slave ID of ${x.NAME}`} inputMode="numeric" maxLength={3} value={c.SLAVE} onChange={(e) => put(x, "SLAVE", e.target.value)} className={`${look("SLAVE")} max-w-[72px]`} /> : x.PORT === "TCP" ? x.SLAVE : "",
                  <span key="n" className="block w-full min-w-[150px]">
                    <input aria-label={`Name of ${x.NAME}`} maxLength={31} value={c.NAME} onChange={(e) => put(x, "NAME", e.target.value)} className={look("NAME")} />
                    <span className="block text-xs text-mute mt-1">{[model?.MAKER, model?.NAME || x.TEMPLATE].filter(Boolean).join(", ")}</span>
                    {bad[x.NUMBER] && <span className="block text-xs text-bad-ink mt-1">{bad[x.NUMBER]}</span>}
                  </span>,
                  line ? (
                    <select key="p" aria-label={`Port of ${x.NAME}`} value={c.PORT} onChange={(e) => put(x, "PORT", e.target.value)} className={`${look("PORT")} min-w-[130px]`}>
                      {SERIAL.filter((p) => fitted.includes(p) || p.value === x.PORT).map((p) => <option key={p.value} value={p.value}>{p.label}</option>)}
                    </select>
                  ) : `${portText(x.PORT)}${x.HOST ? `, ${x.HOST}` : ""}`,
                  <span key="t">
                    <DeviceState state={x.STATE} />
                    <span className="block text-xs text-mute mt-1">{x.ERROR ? sentence(x.ERROR) : agoText(x.LAST_ANSWER_S)}</span>
                  </span>,
                  <span key="b" className="flex gap-1.5 justify-end">
                    {model && !model.READY && may("TEMPLATES", "CONFIGURE") && <IconBtn Icon={FiList} label={`Registers of ${x.NAME}`} onClick={() => openRegisters(x)} />}
                    {templates && <IconBtn Icon={FiSettings} disabled={dirty} label={`Settings of ${x.NAME}`} onClick={() => setEdit(x.NUMBER)} />}
                    <IconBtn Icon={FiTrash2} red label={`Remove ${x.NAME}`} onClick={() => remove(x)} />
                  </span>,
                ];
              })}
            />
          </Card>
        </div>
      )}
    </Page>
  );
}
