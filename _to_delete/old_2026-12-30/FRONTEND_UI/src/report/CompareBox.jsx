// Compare saved values from the SD card: 2 to 8 devices in the same period, or different days of one device. A part of the page Report.
import { useState } from "react";
import { FiCalendar, FiCpu } from "react-icons/fi";
import { Btn, Card, Check, Field, Loading, Note } from "../ui";
import { errorText } from "../lib/api";
import CompareResult from "./CompareResult";
import { CardProblem, useDeviceChoice } from "./FileChooser";
import { FILES_MOST, dayText, filesOfDevice, readFiles, useCard } from "./card";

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

const KINDS = {
  DEVICES: { title: "Choose devices and a period", Icon: FiCpu, View: Devices },
  DAYS: { title: "Choose a device and days", Icon: FiCalendar, View: Days },
};
/** kind: DEVICES or DAYS */
export default function CompareBox({ kind }) {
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
  const { title, Icon, View } = KINDS[kind];
  return (
    <>
      <Card title={title} Icon={Icon} note="2 to 8 of them. Values with the same name and unit are compared.">
        <View onRun={run} busy={!!busy} />
      </Card>
      {busy && <Loading text={busy} />}
      {error && <Note kind="error">{error}</Note>}
      {result && <CompareResult key={result.id} {...result} />}
    </>
  );
}
