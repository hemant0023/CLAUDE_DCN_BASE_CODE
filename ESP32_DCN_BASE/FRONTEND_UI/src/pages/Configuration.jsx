// DCN configuration: the system type, and its slaves. Home follows it. Energy meters, PID controllers, sensors and Modbus slaves
// work together, and also beside the water controller. Every other custom controller is a system of its own.
// The types and their steps are JSON files in the device (SERVER/SETUP), so a new choice needs no new page.
import { useState } from "react";
import { Link, useNavigate } from "react-router-dom";
import axios from "axios";
import toast from "react-hot-toast";
import { FiActivity, FiBell, FiCpu, FiList, FiPlus, FiSettings, FiSliders, FiTrash2 } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Note, Page, ResourceState, Table, useConfirm } from "../ui";
import { DeviceState, agoText } from "../ui/values";
import DeviceEditor from "../components/DeviceEditor";
import RegisterTable from "../components/RegisterTable";
import SlaveAlarms from "../components/SlaveAlarms";
import { TopicBody } from "../components/TopicPage";
import SlaveAdd, { SLAVE_PORTS } from "../components/SlaveAdd";
import { reloadAbout } from "../lib/device";
import { errorText, may, send, sendNow, useResource } from "../lib/api";
import { useAbout } from "../lib/device";
import { sentence } from "../lib/labels";
import { portText } from "../lib/lists";
import { groupOf, topOf, topTypes, typeIcon, workTogether } from "../lib/setup";

export const page = {
  to: "/configuration", label: "DCN configuration", note: "The system type and its slaves", Icon: FiSliders,
  need: "CONFIGURATION", group: "CONFIGURATION", order: 5,
};

// Errors of a slave, and when the device stops asking it.
const COMM = {
  title: "Communication errors", window: true, cols: "", module: "CONFIGURATION", state: false, hide: (v) => (v.COMM_ERROR_BLOCK ? [] : ["TEST_AGAIN_S"]),
};
const IconBtn = ({ Icon, label, red, ...p }) => (
  <button type="button" aria-label={label} title={label} className={`h-10 w-10 grid place-items-center shrink-0 rounded-box border border-line enabled:hover:bg-tint disabled:opacity-40 ${red ? "text-bad" : "text-ink"}`} {...p}>
    <Icon size={17} aria-hidden="true" />
  </button>
);
const Type = ({ t, on, disabled, onClick }) => {
  const Icon = typeIcon(t.ID);
  return (
    <button
      type="button" aria-pressed={on} disabled={disabled || !t.WORKS} onClick={onClick}
      className={`flex sm:flex-col items-center sm:items-start gap-3 text-left rounded-card border p-3 min-w-0 transition-colors ${on ? "border-accent bg-tint" : "border-line bg-bg enabled:hover:border-accent"} ${t.WORKS ? "" : "opacity-60"}`}
    >
      <span className={`grid h-9 w-9 shrink-0 place-items-center rounded-box ${on ? "bg-accent text-onaccent" : "bg-tint text-accent"}`}><Icon size={20} aria-hidden="true" /></span>
      <span className="min-w-0">
        <span className="block font-semibold text-sm">{t.LABEL}</span>
        <span className={`block text-xs ${t.ERROR ? "text-bad-ink" : "text-mute"}`}>{t.ERROR ? `Its file has a mistake: ${sentence(t.ERROR)}` : t.WORKS ? t.NOTE : "Not ready yet"}</span>
      </span>
    </button>
  );
};

export default function Configuration() {
  const menu = useResource("/setup-menu");
  const r = useResource("/devices", { poll: (d) => (d?.ITEMS?.some((x) => x.IN_USE && x.STATE === "WAITING") ? 5000 : 0) });
  const t = useResource(may("TEMPLATES") ? "/templates" : null);
  const fitted = useAbout().data?.RS485_PORTS || 1;
  const [adding, setAdding] = useState(false);
  const [comm, setComm] = useState(false);
  const [edit, setEdit] = useState(null);
  const [alarms, setAlarms] = useState(null); // the slave whose alarms are open
  const [registers, setRegisters] = useState(null);
  const [dialog, ask] = useConfirm();
  const navigate = useNavigate();
  const now = menu.data?.OPERATION;
  const types = menu.data?.ITEMS || [];
  const type = types.find((x) => x.ID === now);
  const devices = r.data?.ITEMS || [];
  const templates = t.data?.ITEMS;
  const list = devices.filter((x) => x.IN_USE);
  const waiting = devices.filter((x) => !x.IN_USE);
  const labelOf = (id) => types.find((x) => x.ID === id)?.LABEL || id;
  const templateOf = (x) => templates?.find((k) => k.ID === x.TEMPLATE);
  const group = groupOf(types, topOf(types, now));
  // The types that work at the same time are one choice.
  const joint = types.filter((x) => x.TOGETHER);
  const mixed = joint.length > 0 && {
    ID: joint.some((x) => x.ID === now) ? now : joint[0].ID, WORKS: true, LABEL: joint.map((x) => x.LABEL).join(", "), NOTE: "Slaves of these types work together",
  };
  const typeCard = (x) => (
    <Type
      key={x.ID} t={x} on={x.ID === now || (!x.GROUP && x.ID === topOf(types, now) && !group.includes(x))} disabled={!may("DEVICE", "CONFIGURE")}
      onClick={() => x.ID !== now && change(x)}
    />
  );
  const kindText = (x) => [templateOf(x)?.MAKER, templateOf(x)?.NAME || x.TEMPLATE].filter(Boolean).join(", ");

  const change = (to) => {
    const stop = list.filter((x) => !workTogether(types, x.TYPE, to.ID)); // these wait then
    ask({
      title: `Change to ${to.LABEL}?`,
      text: stop.length === 1 ? `${stop[0].NAME} stays saved and waits until you change back.` : stop.length ? `${stop.length} slaves stay saved and wait until you change back.` : list.length ? "The slaves that work now go on." : to.WITH_OTHERS ? "Energy meters, PID controllers, sensors and Modbus slaves can work beside it." : "Only its slaves work then.",
      yes: "CHANGE",
      run: async () => {
        if (!(await sendNow("PUT", "/device", { OPERATION: to.ID }))) return;
        reloadAbout();
        menu.reload();
        r.reload();
      },
    });
  };
  const remove = (x) => {
    // The list of values that was made together with this slave. A ready template, or one that another slave uses, stays.
    const k = templateOf(x);
    const own = k && !k.READY && k.CATEGORY === "OTHER" && x.PORT !== "LOGIC" && k.NAME === x.NAME && may("TEMPLATES", "CONFIGURE") && !devices.some((y) => y !== x && y.TEMPLATE === x.TEMPLATE) ? k : null;
    ask({
      title: `Remove ${x.NAME}?`, text: `It is not read any more. Values that were saved stay on the card.${own ? " Its list of values is removed too." : ""}`, yes: "REMOVE", danger: true,
      run: async () => {
        if (!(await sendNow("DELETE", `/devices/${x.NUMBER}`))) return;
        if (own) await send("DELETE", `/templates/${own.ID}`).catch(() => {}); // it stays when something else needs it
        reloadAbout(); // the menu shows only the pages of the slaves that are there
        r.reload();
        if (own) t.reload();
      },
    });
  };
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
      <Page title="DCN configuration" note="All settings of one slave">
        {templates && <DeviceEditor number={edit} templates={templates} onClose={close} onSaved={() => { close(); r.reload(); }} />}
      </Page>
    );
  }
  const full = r.data && devices.length >= r.data.DEVICES_MAX;
  return (
    <Page title="DCN configuration" note="Choose the system type, then add its slaves">
      {dialog}
      {alarms && <SlaveAlarms number={alarms.NUMBER} name={alarms.NAME} onClose={() => setAlarms(null)} onSaved={r.reload} />}
      {comm && (
        <Dialog title={COMM.title} onClose={() => { setComm(false); r.reload(); }}>
          <TopicBody topic={COMM} path="/slave-communication" />
        </Dialog>
      )}
      {adding && (
        <Dialog title="Add a slave" onClose={() => setAdding(false)}>
          <SlaveAdd
            types={types} type={now} templates={templates} devices={devices} onClose={() => setAdding(false)}
            ports={SLAVE_PORTS.filter((p) => !p.value.startsWith("RS485") || +p.value.slice(-1) <= fitted)}
            onAdded={(name) => {
              toast.success(`${name} was added`);
              setAdding(false);
              reloadAbout();
              menu.reload();
              r.reload();
              t.reload();
            }}
          />
        </Dialog>
      )}
      {registers && (
        <RegisterTable
          title={`Values of ${registers.NAME}`} points={registers.POINTS} most={t.data.CHOICES.POINTS_MAX} onClose={() => setRegisters(null)}
          save={async (POINTS) => {
            await send("PUT", `/templates/${registers.ID}`, { ...registers, POINTS });
            toast.success("Saved");
            r.reload();
          }}
        />
      )}
      <Card title="System type" note="Slaves of different types work together. They also work beside the water controller. Every other custom controller works alone.">
        {!menu.data && <ResourceState r={menu} what="the types" />}
        <div role="group" aria-label="System type" className="grid grid-cols-1 sm:grid-cols-2 gap-2">
          {[mixed, ...topTypes(types).filter((x) => !x.TOGETHER)].filter(Boolean).map(typeCard)}
        </div>
        {group.length > 0 && (
          <div role="group" aria-label="Controller" className="border-t border-line mt-3 pt-3">
            <p className="text-sm font-semibold mb-2">Which controller</p>
            <div className="grid grid-cols-1 sm:grid-cols-3 gap-2">{group.map(typeCard)}</div>
          </div>
        )}
        {now === "WATER_CONTROLLER" && (
          <p className="text-sm mt-3"><Link to="/water?tab=SETTINGS" className="font-semibold text-accent underline">Sensors, motors and levels of the water controller</Link></p>
        )}
      </Card>
      {!r.data && <ResourceState r={r} what="the slaves" />}
      {t.error && <ResourceState r={t} what="the templates" />}
      {r.data && menu.data && (
        <Card
          title={type?.TOGETHER || type?.WITH_OTHERS ? "Slaves" : `Slaves: ${type?.LABEL || now}`} Icon={FiCpu}
          note={list.length ? `${list.length} set up` : "None yet"}
          actions={<><Btn kind="light" onClick={() => setComm(true)}><FiActivity /> COMMUNICATION ERRORS</Btn><Btn disabled={!templates || full} onClick={() => setAdding(true)}><FiPlus /> ADD SLAVE</Btn></>}
        >
          {full && <div className="mb-3"><Note kind="warn">The list is full. Remove a slave first.</Note></div>}
          <Table
            head={["Slave address", "Name", "Slave type", "Connected to", "State", ""]}
            empty="No slave yet. Press ADD SLAVE."
            rows={list.map((x) => [
              x.PORT === "BOARD" ? "None" : x.PORT === "LOGIC" ? `Place ${x.SLAVE}` : x.SLAVE,
              <span key="n" className="block min-w-0"><b className="font-semibold">{x.NAME}</b><span className="block text-xs text-mute">{kindText(x)}</span></span>,
              x.TYPE ? labelOf(x.TYPE) : "Any",
              `${portText(x.PORT)}${x.HOST ? `, ${x.HOST}` : ""}`,
              <span key="t"><DeviceState state={x.BLOCKED ? "BLOCKED" : x.STATE} /><span className="block text-xs text-mute mt-1">{x.ERROR ? sentence(x.ERROR) : agoText(x.LAST_ANSWER_S)}</span></span>,
              <span key="b" className="flex gap-1.5 justify-end">
                {templateOf(x) && !templateOf(x).READY && may("TEMPLATES", "CONFIGURE") && <IconBtn Icon={FiList} label={`Values of ${x.NAME}`} onClick={() => (x.PORT === "LOGIC" ? navigate(`/logic?DEVICE=${x.NUMBER}`) : openRegisters(x))} />}
                {templates && <IconBtn Icon={FiBell} label={`Alarms of ${x.NAME}`} onClick={() => setAlarms(x)} />}
                {templates && <IconBtn Icon={FiSettings} label={`Settings of ${x.NAME}`} onClick={() => setEdit(x.NUMBER)} />}
                <IconBtn Icon={FiTrash2} red label={`Remove ${x.NAME}`} onClick={() => remove(x)} />
              </span>,
            ])}
          />
          {waiting.length > 0 && (
            <details className="mt-3 border-t border-line pt-1">
              <summary className="cursor-pointer min-h-[44px] flex items-center text-sm font-semibold text-accent">{waiting.length} of another system, saved and waiting</summary>
              <ul className="divide-y divide-line">
                {waiting.map((x) => (
                  <li key={x.NUMBER} className="flex items-center gap-3 py-2 text-sm">
                    <span className="flex-1 min-w-0"><b className="font-semibold">{x.NAME}</b><span className="block text-xs text-mute">{kindText(x)}</span></span>
                    <Badge>{labelOf(x.TYPE)}</Badge>
                    <IconBtn Icon={FiTrash2} red label={`Remove ${x.NAME}`} onClick={() => remove(x)} />
                  </li>
                ))}
              </ul>
            </details>
          )}
        </Card>
      )}
    </Page>
  );
}
