// The dashboard: only this device itself (the DCN). How well it works, what is connected, its processor and memory, errors,
// recent activity and records. The values of the slaves are on the page Home. No live connection, it asks every 10 seconds
// while it is open.
import { Link } from "react-router-dom";
import {
  FiActivity, FiAlertTriangle, FiClock, FiCloud, FiCpu, FiDatabase, FiFileText, FiGrid, FiHardDrive, FiList, FiMonitor, FiRadio, FiServer, FiSmartphone,
  FiThermometer, FiWifi,
} from "react-icons/fi";
import { MdOutlineSettingsInputComponent, MdSettingsEthernet } from "react-icons/md";
import { Badge, Card, Facts, Page, ResourceState, Note, num } from "../ui";
import { Donut, Gauge, Trend } from "../charts";
import { may, useResource } from "../lib/api";
import { ACTIVITY, activityName, activityTime } from "../lib/activity";
import { useAbout, useDeviceClock } from "../lib/device";
import { sentence } from "../lib/labels";
import { systemName } from "../lib/setup";
import PinValues from "../components/PinValues";
import { usePages } from "../lib/pagesContext";

export const page = {
  to: "/dashboard", label: "DCN dashboard", note: "State of the DCN itself", Icon: FiGrid, need: "DASHBOARD", group: "MAIN", order: 20,
};

const KB = 1024;
const MB = KB * KB;
const PARTS = {
  ETHERNET: ["Ethernet", MdSettingsEthernet, "/ethernet"], WIFI: ["WiFi", FiWifi, "/wifi"], GSM: ["Mobile network", FiSmartphone, "/gsm"], LORA: ["LoRa", FiRadio, "/lora"],
  MQTT: ["MQTT server", FiActivity, "/mqtt"], LOCAL_SERVER: ["Local HTTP server", FiServer, "/http"], CLOUD_SERVER: ["Cloud server", FiCloud, "/cloud-server"],
  SD_CARD: ["SD card", FiHardDrive, "/files"], CLOCK: ["Date and time", FiClock, "/clock"], CLOCK_CHIP: ["Clock chip", FiClock], INPUT_OUTPUT_CHIP: ["Input and output chip", MdOutlineSettingsInputComponent],
  DISPLAY: ["Display", FiMonitor], RS232: ["RS232", MdOutlineSettingsInputComponent, "/rs232"],
};
const partOf = (id) => PARTS[id] || [id.replace("_", " port "), MdOutlineSettingsInputComponent, "/rs485"];
const KIND = { GOOD: "good", WARN: "warn", BAD: "bad", OFF: "off", MISSING: "off" };
const CORES = [["Core 1", "var(--s1)"], ["Core 2", "var(--s2)"]];
const last = (list) => list?.[list.length - 1];
/** "5 min", "20 s": how long ago each reading was, the last one is now. */
const agoLabels = (count, every) => Array.from({ length: count }, (_, i) => {
  const s = (count - 1 - i) * every;
  return s === 0 ? "now" : s < 60 ? `-${s} s` : `-${+(s / 60).toFixed(1)} min`;
});

/** What a person should look at, the most important first. */
const troubles = (s, a, alarms) => [
  ...s.PARTS.filter((p) => p.STATE === "BAD").map((p) => ["bad", `${partOf(p.ID)[0]}: ${sentence(p.TEXT).toLowerCase()}`]),
  ...(alarms ? [["bad", alarms === 1 ? "1 alarm is active" : `${alarms} alarms are active`]] : []),
  ...(s.MEMORY.MIN_FREE < 20 * KB ? [["bad", `Chip memory was down to ${num(s.MEMORY.MIN_FREE / KB)} KB`]] : []),
  ...(last(s.CPU?.[0]) > 90 || last(s.CPU?.[1]) > 90 ? [["warn", "The processor is very busy"]] : []),
  ...(s.CHIP_TEMPERATURE > 75 ? [["warn", `The chip is hot, ${num(s.CHIP_TEMPERATURE)} °C`]] : []),
  ...(s.MESSAGES.LOST ? [["warn", `${num(s.MESSAGES.LOST)} messages were lost`]] : []),
  ...(a?.SD_TOTAL_MB && a.SD_FREE_MB / a.SD_TOTAL_MB < 0.1 ? [["warn", "The SD card is nearly full"]] : []),
  ...s.PARTS.filter((p) => p.STATE === "WARN").map((p) => ["warn", `${partOf(p.ID)[0]}: ${sentence(p.TEXT).toLowerCase()}`]),
];

const Tile = ({ label, value, unit, note, Icon, to }) => {
  const inside = (
    <>
      <span className="grid h-10 w-10 shrink-0 place-items-center rounded-box bg-tint text-accent"><Icon size={19} aria-hidden="true" /></span>
      <span className="min-w-0">
        <span className="block text-xs text-mute">{label}</span>
        <span className="block text-xl font-semibold tabular-nums leading-tight">{value}{unit && <span className="text-sm font-normal text-mute"> {unit}</span>}</span>
        {note && <span className="block text-xs text-mute">{note}</span>}
      </span>
    </>
  );
  const look = "flex items-center gap-3 border border-line rounded-card p-3 bg-bg min-w-0";
  return to ? <Link to={to} className={`${look} card-lift`}>{inside}</Link> : <div className={look}>{inside}</div>;
};
const Fill = ({ label, used, text }) => (
  <div>
    <div className="flex justify-between gap-3 text-sm"><span>{label}</span><span className="text-mute tabular-nums">{text}</span></div>
    <div className="led h-3 mt-1.5 rounded-sm bg-line overflow-hidden" role="meter" aria-label={label} aria-valuenow={Math.round(used * 100)} aria-valuemin={0} aria-valuemax={100}>
      <div className="h-full fill-in" style={{ width: `${Math.min(100, used * 100)}%`, background: used > 0.9 ? "var(--bad)" : used > 0.75 ? "var(--warn)" : "var(--s1)" }} />
    </div>
  </div>
);
const Part = ({ p, mayOpen }) => {
  const [name, Icon, to] = partOf(p.ID);
  const inside = (
    <>
      <span className={`grid h-9 w-9 shrink-0 place-items-center rounded-box ${p.STATE === "OFF" || p.STATE === "MISSING" ? "bg-panel text-mute" : "bg-tint text-accent"}`}><Icon size={18} aria-hidden="true" /></span>
      <span className="min-w-0 flex-1">
        <span className="block text-sm font-semibold truncate">{name}</span>
        <Badge kind={KIND[p.STATE]}>{sentence(p.TEXT)}{p.PERCENT !== undefined && p.ID !== "SD_CARD" ? `, ${p.PERCENT} %` : ""}</Badge>
        {p.SENT !== undefined && p.STATE !== "OFF" && <span className="block text-xs text-mute mt-1 tabular-nums">{num(p.SENT)} sent, {num(p.RECEIVED)} received, {num(p.ERRORS)} errors</span>}
      </span>
    </>
  );
  const look = "flex items-start gap-3 border border-line rounded-box p-3 h-full";
  return mayOpen(to) ? <Link to={to} className={`${look} hover:bg-panel`}>{inside}</Link> : <div className={look}>{inside}</div>;
};

const Activity = () => {
  const r = useResource("/activity-log?LIMIT=8");
  return (
    <Card title="Recent activity" Icon={FiList} actions={<Link to="/activity-log" className="text-sm font-semibold text-accent underline">All</Link>}>
      <ResourceState r={r} what="the activity log" />
      <ul className="divide-y divide-line">
        {(r.data?.ENTRIES || []).slice(0, 8).map((e, i) => (
          <li key={`${e.UPTIME_S} ${i}`} className="py-2 text-sm">
            <span className="flex items-center justify-between gap-2"><Badge kind={ACTIVITY[e.TYPE]?.[0]}>{activityName(e.TYPE)}</Badge><span className="text-xs text-mute tabular-nums">{activityTime(e)}</span></span>
            <span className="block mt-1 break-words">{e.MESSAGE}{e.USER && <span className="text-mute"> ({e.USER})</span>}</span>
          </li>
        ))}
      </ul>
    </Card>
  );
};

export default function Dashboard() {
  const r = useResource("/system-status", { poll: 10000 });
  const { data: a } = useAbout();
  const { uptime } = useDeviceClock();
  const { pages } = usePages();
  const mayOpen = (to) => !!to && pages.some((p) => p.to === to);
  const s = r.data;
  if (!s) return <Page wide title="DCN dashboard" note="State of the DCN itself"><ResourceState r={r} what="the state of the device" /></Page>;
  const alarms = s.ALARMS;
  const list = troubles(s, a, alarms);
  const inUse = s.PARTS.filter((p) => !["OFF", "MISSING"].includes(p.STATE));
  const good = inUse.filter((p) => p.STATE === "GOOD").length;
  const bad = inUse.filter((p) => p.STATE === "BAD").length;
  const load = (s.CPU || []).map(last).filter((x) => x !== undefined);
  const mean = load.length ? load.reduce((x, y) => x + y, 0) / load.length : null;
  const m = s.MEMORY;
  const count = s.CPU?.[0]?.length || 0;
  const answered = s.REQUESTS.ALL - s.REQUESTS.REFUSED - s.REQUESTS.FAILED;
  const sdUsed = a?.SD_TOTAL_MB ? 1 - a.SD_FREE_MB / a.SD_TOTAL_MB : 0;
  return (
    <Page wide title="DCN dashboard" note={`State of the DCN itself${a?.DEVICE_NAME ? `, ${a.DEVICE_NAME}` : ""}`}>
      {r.error && <Note kind="error">No new state: {r.error}</Note>}
      <div className="grid lg:grid-cols-2 xl:grid-cols-3 gap-4 items-stretch">
        <Card title={!list.length ? "Everything works" : list[0][0] === "bad" ? "Please check" : "Works, with remarks"} Icon={list.length ? FiAlertTriangle : FiActivity} note={`${good} of ${inUse.length} parts in use are good`}>
          <Donut
            size={130} total="parts" label="State of the parts in use"
            rows={[{ name: "Good", value: good, color: "var(--good)" }, { name: "Needs a look", value: inUse.length - good - bad, color: "var(--warn)" }, { name: "Error", value: bad, color: "var(--bad)" }]}
          />
          {list.length > 0 && <ul className="mt-4 space-y-1.5 text-sm">{list.slice(0, 5).map(([kind, text]) => <li key={text} className="flex items-start gap-2"><span className="h-2.5 w-2.5 mt-1.5 shrink-0 rounded-full" style={{ background: `var(--${kind})` }} />{text}</li>)}</ul>}
          {list.length > 5 && <p className="text-xs text-mute mt-2">and {list.length - 5} more, see below</p>}
        </Card>
        <Card title="Processor" Icon={FiCpu} note={`Load, ${s.TASKS} tasks run`}>
          <Gauge value={mean} min={0} max={100} unit="%" digits={0} label="Processor load" color={mean > 85 ? "var(--bad)" : "var(--s1)"} />
          <div className="space-y-3 mt-3">{load.map((x, i) => <Fill key={i} label={CORES[i][0]} used={x / 100} text={`${num(x)} %`} />)}</div>
        </Card>
        <Card title="Memory" Icon={FiDatabase} note="How much is used">
          <div className="space-y-3">
            <Fill label="Chip memory" used={1 - m.FREE / m.TOTAL} text={`${num(m.FREE / KB)} KB free of ${num(m.TOTAL / KB)} KB`} />
            {m.PSRAM_TOTAL > 0 && <Fill label="Extra memory (PSRAM)" used={1 - m.PSRAM_FREE / m.PSRAM_TOTAL} text={`${num(m.PSRAM_FREE / MB, 1)} MB free of ${num(m.PSRAM_TOTAL / MB, 1)} MB`} />}
            {m.SETTINGS_TOTAL > 0 && <Fill label="Memory for settings" used={m.SETTINGS_USED / m.SETTINGS_TOTAL} text={`${num((m.SETTINGS_USED / m.SETTINGS_TOTAL) * 100)} % used`} />}
            {a?.SD_TOTAL_MB > 0 && <Fill label="SD card" used={sdUsed} text={`${num(a.SD_FREE_MB / KB, 1)} GB free of ${num(a.SD_TOTAL_MB / KB, 1)} GB`} />}
            <p className="text-xs text-mute">The least free chip memory since the start was {num(m.MIN_FREE / KB)} KB. The largest free piece is {num(m.LARGEST / KB)} KB.</p>
          </div>
        </Card>
      </div>
      <div className="grid grid-cols-2 md:grid-cols-3 xl:grid-cols-6 gap-3">
        <Tile label="Running for" value={uptime || "Reading"} Icon={FiClock} note={a && `Started by: ${sentence(String(a.RESET_REASON).replaceAll("_", " ")).toLowerCase()}`} />
        <Tile label="Chip temperature" value={s.CHIP_TEMPERATURE === null ? "Not known" : num(s.CHIP_TEMPERATURE, 1)} unit={s.CHIP_TEMPERATURE === null ? "" : "°C"} Icon={FiThermometer} />
        <Tile label="Errors since the start" value={num(s.ERRORS)} Icon={FiAlertTriangle} to={mayOpen("/activity-log") ? "/activity-log" : undefined} />
        <Tile label="Active alarms" value={num(alarms)} Icon={FiAlertTriangle} to={mayOpen("/alarms") ? "/alarms" : undefined} />
        <Tile label="Answer time" value={num(s.REQUESTS.AVERAGE_MS)} unit="ms" Icon={FiServer} note={`Longest ${num(s.REQUESTS.LONGEST_MS)} ms`} />
        <Tile label="Messages waiting" value={num(s.MESSAGES.WAITING_BYTES / KB, 1)} unit="KB" Icon={FiCloud} note={`${num(s.MESSAGES.SENT_LATER)} sent later, ${num(s.MESSAGES.LOST)} lost`} />
      </div>
      <Card title="Connected parts" Icon={MdOutlineSettingsInputComponent} note="Networks, servers, ports and chips of this device">
        <ul className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 xl:grid-cols-4 gap-3">{s.PARTS.map((p) => <li key={p.ID}><Part p={p} mayOpen={mayOpen} /></li>)}</ul>
      </Card>
      <PinValues />
      <div className="grid lg:grid-cols-2 gap-4">
        <Card title="Processor load" note="Last minutes, in %">
          {count > 1 ? <Trend labels={agoLabels(count, s.EVERY_S)} series={s.CPU.map((values, i) => ({ name: CORES[i][0], color: CORES[i][1], values }))} height={200} label="Processor load of each core" /> : <Note>The graph starts after some seconds.</Note>}
        </Card>
        <Card title="Free chip memory" note="Last minutes, in KB">
          {m.HISTORY_KB?.length > 1 ? <Trend area labels={agoLabels(m.HISTORY_KB.length, s.EVERY_S)} series={[{ name: "Free memory", values: m.HISTORY_KB, color: "var(--s3)" }]} height={200} label="Free chip memory" /> : <Note>The graph starts after some seconds.</Note>}
        </Card>
      </div>
      <div className="grid lg:grid-cols-2 xl:grid-cols-3 gap-4 items-start">
        {may("ACTIVITY_LOG") && <Activity />}
        <Card title="Requests to this device" Icon={FiServer} note={`${num(s.REQUESTS.ALL)} since the start`}>
          <Donut
            size={130} total="requests" label="Answers to the requests"
            rows={[{ name: "Answered", value: Math.max(0, answered), color: "var(--good)" }, { name: "Refused", value: s.REQUESTS.REFUSED, color: "var(--warn)" }, { name: "Failed", value: s.REQUESTS.FAILED, color: "var(--bad)" }]}
          />
          <p className="text-xs text-mute mt-3">Refused: without a login or right, or with a wrong value. Failed: the device could not do it.</p>
        </Card>
        <Card title="Records and versions" Icon={FiFileText} actions={mayOpen("/report") && <Link to="/report" className="text-sm font-semibold text-accent underline">Open the report</Link>}>
          <Facts
            rows={[
              ["SD card", a ? (a.SD_TOTAL_MB ? `${num(sdUsed * 100)} % used` : sentence(a.SD_STATUS || "NO CARD")) : ""],
              ["Works as", systemName(a)], ["Firmware", a?.FIRMWARE_VERSION], ["Web pages", import.meta.env.UI_VERSION], ["Serial number", a?.SERIAL_NUMBER],
            ]}
          />
        </Card>
      </div>
    </Page>
  );
}
