// Compare: values of 2 to 8 devices, of different days of one device, of CSV files, or the values of this moment.
import { useMemo, useState } from "react";
import { FiActivity, FiCalendar, FiCopy, FiCpu, FiMonitor } from "react-icons/fi";
import { Btn, Card, Check, Field, Loading, Note, Page, ResourceState, Tabs } from "../ui";
import { errorText, may, useResource } from "../lib/api";
import { historyOf, remember } from "../lib/history";
import CompareResult from "../report/CompareResult";
import { CardProblem, LocalFiles, useDeviceChoice } from "../report/FileChooser";
import { FILES_MOST, dayText, filesOfDevice, readFiles, useCard } from "../report/card";
import { readCsv } from "../report/table";

export const page = {
  to: "/compare", label: "Compare", note: "Devices, days or files side by side", Icon: FiCopy, need: "DEVICES", group: "MAIN", order: 50,
};

const MOST = 8;
const toggled = (list, x, on) => (on ? [...list, x] : list.filter((y) => y !== x));
/** Ticks for 2 to 8 things. items: [{ id, label }] */
const Choose = ({ items, value, onChange }) => (
  <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-x-4 max-h-64 overflow-auto border border-line rounded-box px-3 py-1">
    {items.map((x) => {
      const on = value.includes(x.id);
      return <Check key={x.id} label={x.label} value={on} disabled={!on && value.length >= MOST} onChange={(yes) => onChange(toggled(value, x.id, yes))} />;
    })}
  </div>
);
const withTime = (sources) => {
  const bad = sources.find((s) => !s.table.columns.some((c) => c.type === "TIME") || !s.table.rows.length);
  if (bad) throw new Error(`${bad.name} has no rows with date and time in this period.`);
  return sources;
};

/** Several devices in the same period. */
function Devices({ onRun, busy }) {
  const choice = useDeviceChoice();
  const [ticked, setTicked] = useState([]);
  const [days, setDays] = useState({ from: "", to: "" });
  const list = choice.devices.list || [];
  const chosen = list.filter((d) => ticked.includes(d.path));
  const run = () =>
    onRun(async (tell) => {
      tell("Looking for the files");
      const found = [];
      for (const d of chosen) found.push({ d, files: (await filesOfDevice(d.path)).filter((f) => f.day) });
      // Without a period: the last day that all of them have.
      const common = found[0].files.map((f) => f.day).find((day) => found.every((x) => x.files.some((f) => f.day === day)));
      const from = days.from || (days.to ? "" : common) || "";
      const to = days.to || (days.from ? "" : common) || "9";
      if (!days.from && !days.to && !common) throw new Error("There is no day on which all of them have saved values. Set a period.");
      const wanted = found.map((x) => ({ ...x, files: x.files.filter((f) => f.day >= from && f.day <= to) }));
      const none = wanted.find((x) => !x.files.length);
      if (none) throw new Error(`${none.d.name} has no saved values in this period.`);
      const count = wanted.reduce((a, x) => a + x.files.length, 0);
      if (count > FILES_MOST) throw new Error(`These are ${count} files, and up to ${FILES_MOST} can be compared at once. Choose a shorter period.`);
      const sources = [];
      for (const x of wanted) {
        tell(`Reading ${x.d.name}`);
        sources.push({ name: x.d.name, table: await readFiles(x.files) });
      }
      const all = wanted.flatMap((x) => x.files.map((f) => f.day)).sort();
      return { sources: withTime(sources), name: "Compare_devices", facts: [["Log group", choice.groupName], ["Period", all[0] === all[all.length - 1] ? dayText(all[0]) : `${dayText(all[0])} to ${dayText(all[all.length - 1])}`]] };
    });
  return (
    <div className="space-y-4">
      <CardProblem choice={choice} />
      {list.length > 0 && (
        <>
          <div className="grid grid-cols-1 sm:grid-cols-3 gap-4">
            {choice.groupPick}
            <Field label="From" type="date" value={days.from} max={days.to || undefined} hint="Empty: the last day that all have" onChange={(from) => setDays({ ...days, from })} />
            <Field label="To" type="date" value={days.to} min={days.from || undefined} onChange={(to) => setDays({ ...days, to })} />
          </div>
          <Choose items={list.map((d) => ({ id: d.path, label: `${d.number}. ${d.name}` }))} value={chosen.map((d) => d.path)} onChange={setTicked} />
          <Btn busy={busy} disabled={chosen.length < 2} onClick={run}>COMPARE {chosen.length > 1 ? chosen.length : ""} DEVICES</Btn>
        </>
      )}
    </div>
  );
}

/** Different days of one device, laid over each other. */
function Days({ onRun, busy }) {
  const choice = useDeviceChoice();
  const files = useCard("files", choice.device?.path);
  const [ticked, setTicked] = useState([]);
  const list = (files.list || []).filter((f) => f.day);
  const days = [...new Set(list.map((f) => f.day))];
  const chosen = days.filter((d) => ticked.includes(d)).reverse();
  const run = () =>
    onRun(async (tell) => {
      const sources = [];
      for (const day of chosen) {
        tell(`Reading ${dayText(day)}`);
        sources.push({ name: dayText(day), table: await readFiles(list.filter((f) => f.day === day)) });
      }
      return { sources: withTime(sources), byClock: true, name: `Compare_${choice.device.name}`, facts: [["Device", choice.device.name], ["Log group", choice.groupName]] };
    });
  return (
    <div className="space-y-4">
      <CardProblem choice={choice} />
      {choice.devices.list?.length > 0 && <div className="grid grid-cols-1 sm:grid-cols-2 gap-4 max-w-2xl">{choice.groupPick}{choice.devicePick}</div>}
      {files.error && <Note kind="error">{files.error}</Note>}
      {days.length > 0 && <Choose items={days.map((d) => ({ id: d, label: dayText(d) }))} value={chosen} onChange={setTicked} />}
      {files.list && !days.length && <Note>This device has no days with a date yet.</Note>}
      {days.length > 0 && <Btn busy={busy} disabled={chosen.length < 2} onClick={run}>COMPARE {chosen.length > 1 ? chosen.length : ""} DAYS</Btn>}
    </div>
  );
}

/** The values that this browser has seen since the page was opened, so it works without an SD card. */
const seenTable = (d) => {
  const h = historyOf(d.NUMBER);
  const points = d.POINTS.filter((p) => !p.BOOL);
  const own = new Date().getTimezoneOffset() * 60000;
  return {
    columns: [
      { key: "time", name: "Date and time", unit: "", type: "TIME", digits: 0 },
      ...points.map((p) => ({ key: `${p.LABEL || p.NAME}|${p.UNIT}`.toLowerCase(), name: p.LABEL || p.NAME, unit: p.UNIT, type: "NUMBER", digits: p.DECIMALS || 0 })),
    ],
    rows: h.at.map((at, i) => [at - own, ...points.map((p) => h.values[p.NAME]?.[i] ?? null)]),
  };
};
function Now() {
  const r = useResource("/devices/live", { poll: 2000 });
  const [ticked, setTicked] = useState([]);
  const [taken, setTaken] = useState(null);
  if (r.data && r.data !== taken) {
    remember(r.data.ITEMS);
    setTaken(r.data);
  }
  const list = (r.data?.ITEMS || []).filter((d) => d.STATE !== "OFF");
  const chosen = list.filter((d) => ticked.includes(d.NUMBER));
  const sources = useMemo(
    () => (taken?.ITEMS || []).filter((d) => ticked.includes(d.NUMBER) && d.STATE !== "OFF").map((d) => ({ name: d.NAME, table: seenTable(d) })),
    [taken, ticked]
  );
  return (
    <>
      <Card title="Choose devices" Icon={FiCpu} note="2 to 8 devices. The result changes with the live values.">
        {!r.data && <ResourceState r={r} what="the devices" />}
        {r.data && !list.length && <Note>No device is set up yet.</Note>}
        {list.length > 0 && <Choose items={list.map((d) => ({ id: d.NUMBER, label: `${d.NAME} (${d.TEMPLATE})` }))} value={chosen.map((d) => d.NUMBER)} onChange={setTicked} />}
      </Card>
      {chosen.length > 1 && <CompareResult key={ticked.join()} sources={sources} live name="Compare_now" facts={[["Values", "Live, since this page was opened"]]} />}
    </>
  );
}

const TABS = [
  { id: "NOW", label: "Values now", Icon: FiActivity },
  { id: "DEVICES", label: "Devices, saved values", Icon: FiCpu, need: "FILES" },
  { id: "DAYS", label: "Days of one device", Icon: FiCalendar, need: "FILES" },
  { id: "LOCAL", label: "Files of this computer", Icon: FiMonitor },
];
export default function Compare() {
  const [tab, setTab] = useState("NOW");
  const [busy, setBusy] = useState("");
  const [error, setError] = useState("");
  const [result, setResult] = useState(null);
  const run = async (job) => {
    setError("");
    setResult(null);
    setBusy("Reading");
    try {
      setResult({ ...(await job(setBusy)), id: Date.now() });
    } catch (e) {
      setError(errorText(e, "The values could not be read"));
    }
    setBusy("");
  };
  const local = (files) =>
    run(async () => {
      if (files.length < 2 || files.length > MOST) throw new Error(`Choose 2 to ${MOST} files together.`);
      const sources = await Promise.all(files.map(async (f) => ({ name: f.name.replace(/\.csv$/i, ""), table: readCsv(await f.text()) })));
      return { sources: withTime(sources), name: "Compare_files", facts: [] };
    });
  const go = (to) => {
    setTab(to);
    setResult(null);
    setError("");
  };
  return (
    <Page wide title="Compare" note="The same values of different devices, days or files side by side">
      <Tabs value={tab} onChange={go} tabs={TABS.filter((t) => may(t.need))} />
      {tab === "NOW" && <Now />}
      {tab !== "NOW" && (
        <Card title={{ DEVICES: "Choose devices and a period", DAYS: "Choose a device and days", LOCAL: "Choose files" }[tab]} Icon={TABS.find((t) => t.id === tab).Icon} note="2 to 8 of them. Values with the same name and unit are compared.">
          {tab === "DEVICES" && <Devices onRun={run} busy={!!busy} />}
          {tab === "DAYS" && <Days onRun={run} busy={!!busy} />}
          {tab === "LOCAL" && <LocalFiles several onFiles={local} />}
        </Card>
      )}
      {busy && <Loading text={busy} />}
      {error && <Note kind="error">{error}</Note>}
      {result && <CompareResult key={result.id} {...result} />}
    </Page>
  );
}
