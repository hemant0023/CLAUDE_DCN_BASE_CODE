// Water controller dashboard: the plant with its levels, motors, sensors, switches and run times, the energy meters that are set up
// beside it, and the settings of the controller. The parts are in components/water, the same as on the card on Home.
import { useMemo, useState } from "react";
import { Link, useSearchParams } from "react-router-dom";
import { FiActivity, FiClock, FiDroplet, FiPower, FiSettings, FiSliders, FiZap } from "react-icons/fi";
import { MdOutlineWaterDrop } from "react-icons/md";
import { Bars, ChartCard, SERIES, Trend, thin } from "../charts";
import { SlaveName, SlaveState } from "../components/KindDashboard";
import { TopicBody } from "../components/TopicPage";
import Plant from "../components/water/Plant";
import { Alarms, Choice, Floats, MotorCard, RunTable, Selector, SharedMeters, Switches, loadsOf } from "../components/water/parts";
import { LevelFacts, meterSlides } from "../deviceViews/kinds/WaterController";
import { may, useResource } from "../lib/api";
import { useAbout } from "../lib/device";
import { costText, kwh, useEnergy } from "../lib/energy";
import { sentence } from "../lib/labels";
import { MODE, known, levelOf, loadOf, metersOf, motorsOf, percentOf, runText } from "../lib/water";
import { Badge, Card, Note, Page, ResourceState, Tabs, num } from "../ui";

export const page = {
  to: "/water", label: "Water dashboard", note: "Level, motors, sensors, run time and energy", Icon: MdOutlineWaterDrop, need: "WATER", group: "MAIN", order: 32.4,
  operation: "WATER_CONTROLLER",
};

const WATER = {
  path: "/water", module: "WATER", state: false,
  choices: { SOURCE: { FLOAT_ONLY: "Float sensors", ULTRASONIC_ONLY: "Measured level", COMBINED: "Both" }, LEVEL_FROM: { ULTRASONIC: "Ultrasonic sensor", DEVICE: "Connected device" } },
  sections: [
    { title: "Release", note: "These and the energy meters work at once, all others after a restart", fields: ["MOTORS_ENABLED", "REMOTE_ENABLED", "REMOTE_TIME_S"] },
    { title: "Sensors and motors", note: "C1 to C16 of the input and output module. 0: not used", fields: ["SOURCE", "SENSOR_COUNT", "MOTOR_COUNT", "EXPANDER_ADDRESS", "HARDWIRED_MANUAL", "SENSOR_PINS", "SENSOR_LEVELS", "SWITCH_PINS", "RELAY_PINS", "ON_SENSORS", "OFF_LEVELS"] },
    { title: "Energy meters of the motors", note: "The dashboard shows power and energy at the motor. Choose one meter for each motor, or the same meter for all motors. Not needed for the control", fields: ["MOTOR_METERS"] },
    { title: "Selector, alarm and signal levels", fields: ["SELECTOR_MANUAL_PIN", "SELECTOR_AUTO_PIN", "ALARM_PIN", "INPUT_ACTIVE_LOW", "RELAY_ACTIVE_LOW", "ALARM_ACTIVE_LOW"] },
    { title: "Limits and times", fields: ["HIGH_LEVEL", "CRITICAL_LEVEL", "MAX_LEVEL", "MISMATCH_LEVEL", "MIN_OFF_S", "START_GAP_S"] },
    { title: "Measured level", fields: ["LEVEL_FROM", "LEVEL_DEVICE", "LEVEL_POINT", "LEVEL_TIMEOUT_S", "TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"] },
    { title: "Safety chain", note: "GPIO numbers of the chip. No motor starts until all three are set", fields: ["GATE_PIN", "HEARTBEAT_PIN", "SAFETY_PIN"] },
  ],
  hide: (v) => {
    const measured = v.SOURCE !== "FLOAT_ONLY";
    const sonic = ["TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"];
    return [...(v.LEVEL_FROM === "DEVICE" ? sonic : ["LEVEL_DEVICE", "LEVEL_POINT"]), ...(measured ? [] : ["OFF_LEVELS", "MISMATCH_LEVEL"])];
  },
};

const KIND = { good: "text-good-ink", warn: "text-warn-ink", bad: "text-bad-ink" };
const Tile = ({ label, value, note, kind, share }) => (
  <div className="border border-line rounded-card bg-bg p-4 min-w-0">
    <p className="text-sm text-mute">{label}</p>
    <p className={`text-xl sm:text-2xl font-semibold tabular-nums leading-tight mt-0.5 ${KIND[kind] || "text-ink"}`}>{value}</p>
    {share !== undefined && <div className="h-1.5 mt-2 rounded-full bg-line overflow-hidden"><div className="h-full rounded-full fill-in bg-water" style={{ width: `${share}%` }} /></div>}
    {note && <p className="text-xs text-mute mt-1">{note}</p>}
  </div>
);
const Summary = ({ w, meters, energy }) => {
  const { value, measured } = levelOf(w);
  const on = w.MOTORS.filter((m) => m.ON);
  const used = meters.map((d) => d.ENERGY?.TODAY).filter(known);
  const sum = used.reduce((a, x) => a + x, 0);
  const levelKind = value >= w.CRITICAL_LEVEL ? "bad" : value >= w.HIGH_LEVEL ? "warn" : undefined;
  const [modeKind, mode] = MODE[w.MODE] || ["", sentence(w.MODE)];
  return (
    <div className={`grid grid-cols-2 md:grid-cols-3 gap-3 ${meters.length ? "xl:grid-cols-6" : "xl:grid-cols-5"}`}>
      <Tile label="Water level" value={`${num(value, 2)} ft`} note={measured ? `${num(percentOf(w, value))} % of ${num(w.MAX_LEVEL, 2)} ft` : "At least, by the float sensors"} kind={levelKind} share={percentOf(w, value)} />
      <Tile label="State" value={sentence(w.STATUS)} note={w.ERROR ? `Error number ${w.ERROR}` : "No error"} kind={w.ALARM ? "bad" : w.ERROR ? "warn" : "good"} />
      <Tile label="Selector" value={mode} kind={modeKind === "good" ? undefined : modeKind} note={w.CHOICE === "SELECTOR" ? "From the panel" : "Set from the page"} />
      <Tile label="Motors running" value={`${on.length} of ${w.MOTORS.length}`} note={on.map((m) => `Motor ${m.NUMBER}`).join(", ") || "None"} />
      <Tile label="Run time today" value={runText(w.MOTORS.reduce((a, m) => a + m.TODAY_S, 0))} note="All motors together" />
      {meters.length > 0 && <Tile label="Energy today" value={used.length ? kwh(sum) : "Not known"} note={(used.length > 0 && costText(sum, energy)) || (meters.length > 1 ? `${meters.length} energy meters` : meters[0].NAME)} />}
    </div>
  );
};

const MOST = 900; // readings of this page, half an hour
const TWO = (n) => String(n).padStart(2, "0");
/** The level since this page was opened. Older values are in the report. */
const useLevels = (w) => {
  const [seen, setSeen] = useState({ w: null, rows: [] });
  if (w && w !== seen.w) setSeen({ w, rows: [...seen.rows, [new Date(), known(w.LEVEL) ? w.LEVEL : null]].slice(-MOST) });
  return seen.rows;
};
const LevelTrend = ({ w, rows }) => {
  const labels = rows.map(([t]) => `${TWO(t.getHours())}:${TWO(t.getMinutes())}:${TWO(t.getSeconds())}`);
  const cut = thin(labels, [{ name: "Water level", color: "var(--water)", values: rows.map((x) => x[1]) }], 400);
  return (
    <ChartCard title="Water level in ft" note="Since this page was opened. Older values are in the report.">
      <Trend {...cut} area height={220} format={(v) => num(v, 2)} limits={[{ name: "High", at: w.HIGH_LEVEL }, { name: "Critical", at: w.CRITICAL_LEVEL }]} label="Water level" />
    </ChartCard>
  );
};

/** One meter with everything that the energy template has. */
const Energy = ({ w, meters }) => {
  const [chosen, setChosen] = useState(0);
  const d = meters.find((x) => x.NUMBER === chosen) || meters[0];
  const motors = motorsOf(w, d);
  const { power } = loadOf(d);
  return (
    <Card
      title="Energy" Icon={FiZap} note={motors ? `Energy meter of ${motors.toLowerCase()}` : "Energy meter beside the water controller"}
      actions={<span className="flex flex-wrap items-center gap-3 text-sm"><SlaveName d={d} /><SlaveState d={d} />{power && <b className="tabular-nums">{num(power.VALUE, power.DECIMALS || 0)} {power.UNIT}</b>}</span>}
    >
      {meters.length > 1 && <Tabs value={d.NUMBER} onChange={setChosen} tabs={meters.map((x) => ({ id: x.NUMBER, label: x.NAME }))} />}
      <div key={d.NUMBER} className="columns-1 md:columns-2 xl:columns-3 gap-4 mt-3" data-energy={d.NUMBER}>
        {meterSlides(d).map((s) => (
          <section key={s.title} aria-label={s.title} className="break-inside-avoid mb-4 border border-line rounded-card p-4">
            <h3 className="font-semibold text-sm mb-3">{s.title}</h3>
            {s.show}
          </section>
        ))}
      </div>
    </Card>
  );
};

const RunTime = ({ w }) => {
  const [field, setField] = useState("TODAY_S");
  return (
    <Card title="Motor run time" Icon={FiClock} actions={<Tabs value={field} onChange={setField} tabs={[{ id: "TODAY_S", label: "Today" }, { id: "TOTAL_S", label: "Total" }]} />}>
      <div className="grid lg:grid-cols-2 gap-5 items-center">
        {w.MOTORS.some((m) => m[field] > 0)
          ? <Bars rows={w.MOTORS.map((m, i) => ({ name: `Motor ${m.NUMBER}`, value: m[field], color: SERIES[i] }))} format={runText} label="Run time of the motors" />
          : <p className="text-sm text-mute">No motor has run{field === "TODAY_S" ? " today" : ""}.</p>}
        <RunTable w={w} />
      </div>
    </Card>
  );
};

const Now = ({ r }) => {
  const w = r.data?.RUNNING ? r.data : null;
  const about = useAbout().data;
  const withMeters = !!w && may("DEVICES") && !!about?.OPERATIONS?.includes("ENERGY_METER");
  const live = useResource(withMeters ? "/devices/live" : null, { poll: 5000 });
  const meters = metersOf(w, live.data?.ITEMS);
  const energy = useEnergy(meters.length > 0 && may("ENERGY"), true).data; // for the price
  const levels = useLevels(w);
  if (!r.data) return <ResourceState r={r} what="the state of the water controller" />;
  if (!w) {
    return (
      <Note>
        The water controller does not run on this device. Choose it as the system type at{" "}
        <Link to="/configuration" className="font-semibold underline">DCN configuration</Link> and restart.
      </Note>
    );
  }
  return (
    <div className="space-y-4">
      {r.error && <Note kind="error">No new state: {r.error}</Note>}
      <Alarms w={w} />
      <Summary w={w} meters={meters} energy={energy} />
      <div className="grid xl:grid-cols-[minmax(0,3fr)_minmax(0,2fr)] gap-4 items-start">
        <Card title="Plant" Icon={MdOutlineWaterDrop} note="Tank, float sensors, level sensor and motors as they are now"><Plant w={w} loads={loadsOf(w, meters)} /></Card>
        <Card title="Selector and switches" Icon={FiSliders}>
          <div className="grid sm:grid-cols-[170px_minmax(0,1fr)] xl:grid-cols-1 gap-4 items-center"><Selector w={w} /><div className="space-y-4 min-w-0"><Choice w={w} reload={r.reload} /><Switches w={w} /></div></div>
        </Card>
      </div>
      <Card title="Motors" Icon={FiPower} note={may("WATER", "CONTROL") ? (w.REMOTE_ENABLED ? "START and STOP are here while the selector is at Remote or Manual" : "Starting from the page is not allowed in the settings") : undefined}>
        <div className="grid md:grid-cols-2 xl:grid-cols-3 gap-4">
          {w.MOTORS.map((m) => <MotorCard key={m.NUMBER} w={w} m={m} meter={meters.find((d) => d.NUMBER === m.METER)} reload={r.reload} />)}
          <SharedMeters w={w} meters={meters} />
        </div>
      </Card>
      <div className="grid lg:grid-cols-2 gap-4 items-start">
        <Card title="Level and float sensors" Icon={FiDroplet}><div className="space-y-4"><LevelFacts w={w} /><Floats w={w} /></div></Card>
        {w.SOURCE !== "FLOAT_ONLY" && <LevelTrend w={w} rows={levels} />}
      </div>
      <RunTime w={w} />
      {meters.length > 0 && <Energy w={w} meters={meters} />}
    </div>
  );
};

const Settings = () => {
  const devices = useResource(may("DEVICES") ? "/devices" : null).data?.ITEMS;
  const topic = useMemo(() => {
    const meters = (devices || []).filter((d) => d.CATEGORY === "ENERGY_METER" || d.TYPE === "ENERGY_METER");
    const field = { ITEM_LABEL: (i) => `Motor ${i + 1}` };
    if (devices) field.OPTIONS = [{ value: "0", label: "None" }, ...meters.map((d) => ({ value: String(d.NUMBER), label: d.NAME }))];
    return { ...WATER, fields: { MOTOR_METERS: field } };
  }, [devices]);
  return (
    <>
      <Note kind="warn">Test each change first with the motors disconnected. Overload protection, emergency stop and dry-run protection must work without this device.</Note>
      <TopicBody topic={topic} path={WATER.path} />
    </>
  );
};

export default function Water() {
  const r = useResource("/water/state", { poll: 2000 });
  const [tab, setTab] = useState(useSearchParams()[0].get("tab") || "NOW");
  const mayChange = may("WATER", "CONFIGURE");
  const w = r.data?.RUNNING ? r.data : null;
  return (
    <Page wide title="Water controller dashboard" note={page.note} actions={w && <Badge kind={w.ALARM ? "bad" : w.ERROR ? "warn" : "good"}>{sentence(w.STATUS)}</Badge>}>
      {mayChange && <Tabs tabs={[{ id: "NOW", label: "Dashboard", Icon: FiActivity }, { id: "SETTINGS", label: "Settings", Icon: FiSettings }]} value={tab} onChange={setTab} />}
      {tab === "NOW" || !mayChange ? <Now r={r} /> : <Settings />}
    </Page>
  );
}
