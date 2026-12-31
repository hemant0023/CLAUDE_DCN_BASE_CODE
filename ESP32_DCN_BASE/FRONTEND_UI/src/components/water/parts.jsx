// The parts of the water controller that its template on Home and its dashboard share: alarm, motors, selector, sensors and run time.
import { useState } from "react";
import { Badge, Btn, Note, Table, num, useConfirm } from "../../ui";
import { valueText } from "../../ui/values";
import { may, sendNow } from "../../lib/api";
import { sentence } from "../../lib/labels";
import { CHOICES, HELP, MODE, SAFETY, isShared, known, loadOf, lockOf, motorState, motorsOf, noChoice, percentOf, refused, runText } from "../../lib/water";
import { answers } from "../KindDashboard";

const inUnit = (p) => `${valueText(p)} ${p.UNIT}`;
/** { 1: "2.4 kW" } of the motors whose energy meter answers. */
export const loadsOf = (w, meters) =>
  Object.fromEntries(w.MOTORS.flatMap((m) => {
    const d = meters.find((x) => x.NUMBER === m.METER);
    const power = d && !isShared(w, d.NUMBER) && answers(d) && loadOf(d).power;
    return power ? [[m.NUMBER, inUnit(power)]] : [];
  }));

/** The present fault, and what keeps the motors from running. */
export const Alarms = ({ w }) => (
  <>
    {(w.ALARM || w.ERROR > 0) && <Note kind={w.ALARM ? "error" : "warn"}><b>{sentence(w.STATUS)}</b>{HELP[w.ERROR] && ` ${HELP[w.ERROR]}`}</Note>}
    {w.ERROR !== 3 && w.SAFETY !== "CLOSED" && <Note kind="error"><b>Safety chain {SAFETY[w.SAFETY]?.[1].toLowerCase()}</b> {HELP[3]}</Note>}
    {w.MODE === "REMOTE" && <Note kind="warn"><b>Remote.</b> Motors can be started from this page{w.PANEL === "OFF" ? ", although the selector at the panel is at Off. Off does not protect anyone who works on a pump: switch off its supply first." : "."}</Note>}
    {!w.MOTORS_ENABLED && <Note kind="warn">The motors are not released in the settings. All relays stay off.</Note>}
  </>
);

/** START and STOP from the page: only at REMOTE or MANUAL, and only when the settings allow it. */
const mayOrder = (w) => may("WATER", "CONTROL") && w.REMOTE_ENABLED && ["MANUAL", "REMOTE"].includes(w.MODE);
const Order = ({ w, m, reload }) => {
  const [dialog, ask] = useConfirm();
  const [busy, setBusy] = useState(false);
  const set = async (ON) => {
    setBusy(true);
    if (await sendNow("POST", "/water/motor", { MOTOR: m.NUMBER, ON })) await reload();
    setBusy(false);
  };
  const start = () => ask({
    title: `Start motor ${m.NUMBER}?`, text: w.MODE === "REMOTE" ? `It stops by itself when the water is low, and after ${runText(w.REMOTE_TIME_S)}.` : `MANUAL does not look at the water level. The motor stops by itself after ${runText(w.REMOTE_TIME_S)}.`,
    yes: "START", danger: true, run: () => set(true),
  });
  return (
    <>
      {dialog}
      {m.ON || m.REMOTE
        ? <Btn kind="red" busy={busy} onClick={() => set(false)} aria-label={`Stop motor ${m.NUMBER}`}>STOP</Btn>
        : <Btn busy={busy} disabled={!!lockOf(w)} onClick={start} aria-label={`Start motor ${m.NUMBER}`}>START</Btn>}
    </>
  );
};

const Fact = ({ name, children }) => <div className="min-w-0"><dt className="text-xs text-mute">{name}</dt><dd className="text-sm font-semibold tabular-nums">{children}</dd></div>;
/** Where a motor starts and stops on the height of the tank, with the water as it is now. */
const Band = ({ w, m }) => {
  const stop = w.SOURCE === "FLOAT_ONLY" ? m.ON_LEVEL : m.OFF_LEVEL;
  const [low, high] = [percentOf(w, Math.min(stop, m.ON_LEVEL)), percentOf(w, m.ON_LEVEL)];
  return (
    <div className="relative h-2 rounded-full bg-line" role="img" aria-label={`Starts at ${num(m.ON_LEVEL, 2)} ft, stops at ${w.SOURCE === "FLOAT_ONLY" ? "the same sensor" : `${num(stop, 2)} ft`}`}>
      <span className="absolute inset-y-0 rounded-full bg-accent" style={{ left: `${low}%`, width: `${Math.max(1.5, high - low)}%` }} />
      {known(w.LEVEL) && <span className="absolute -top-1 h-4 w-1 rounded bg-ink move-in" style={{ left: `${percentOf(w, w.LEVEL)}%` }} />}
    </div>
  );
};
/** One motor like its door on a control panel: state, run time, levels, and the load from its energy meter. */
export const MotorCard = ({ w, m, meter, reload }) => {
  const [kind, text] = motorState(w, m);
  const load = meter && answers(meter) ? loadOf(meter) : null;
  return (
    <section aria-label={`Motor ${m.NUMBER}`} data-motor={m.NUMBER} className={`border rounded-card bg-bg p-4 min-w-0 space-y-3 ${m.ON ? "border-good" : "border-line"}`}>
      <div className="flex items-center justify-between gap-2">
        <h3 className="font-semibold">Motor {m.NUMBER}</h3>
        <Badge kind={kind}>{text}</Badge>
      </div>
      <dl className="grid grid-cols-3 gap-x-2 gap-y-2.5">
        <Fact name="This run">{m.ON ? runText(m.RUN_S) : "Not running"}</Fact>
        <Fact name="Today">{runText(m.TODAY_S)}</Fact>
        <Fact name="Total">{runText(m.TOTAL_S)}</Fact>
        <Fact name="Starts">{num(m.STARTS)}</Fact>
        <Fact name="Start level">{num(m.ON_LEVEL, 2)} ft</Fact>
        <Fact name="Stop level">{w.SOURCE === "FLOAT_ONLY" ? `Sensor ${m.ON_SENSOR}` : `${num(m.OFF_LEVEL, 2)} ft`}</Fact>
      </dl>
      <Band w={w} m={m} />
      {meter && isShared(w, meter.NUMBER) && <p className="border-t border-line pt-3 text-sm text-mute">Measured together with the other motors by {meter.NAME}</p>}
      {meter && !isShared(w, meter.NUMBER) && (
        <dl className="grid grid-cols-3 gap-x-2 border-t border-line pt-3">
          {load ? (
            <>
              <Fact name="Power">{load.power ? inUnit(load.power) : "No value"}</Fact>
              <Fact name="Current">{load.current ? inUnit(load.current) : "No value"}</Fact>
            </>
          ) : <div className="col-span-2"><Fact name="Energy meter">No communication</Fact></div>}
          <Fact name="Energy today">{known(meter.ENERGY?.TODAY) ? `${num(meter.ENERGY.TODAY, 2)} kWh` : "Not known"}</Fact>
        </dl>
      )}
      {(m.REMOTE || mayOrder(w)) && <div className="flex items-center justify-between gap-2">
        {m.REMOTE && <span className="text-xs text-mute">{m.REMOTE_LEFT_S > 0 ? `Started from the page, stops in ${runText(m.REMOTE_LEFT_S)}` : "Order from the page"}</span>}
        {mayOrder(w) && <span className="ml-auto"><Order w={w} m={m} reload={reload} /></span>}
      </div>}
    </section>
  );
};
/** A meter that measures several motors: one line for all of them. */
export const SharedMeters = ({ w, meters }) => meters.filter((d) => isShared(w, d.NUMBER)).map((d) => {
  const load = answers(d) ? loadOf(d) : null;
  return (
    <section key={d.NUMBER} aria-label={d.NAME} data-shared={d.NUMBER} className="border border-line rounded-card bg-bg p-4">
      <h3 className="font-semibold text-sm">{motorsOf(w, d)} together</h3>
      <p className="text-xs text-mute mb-2">Energy meter {d.NAME}</p>
      <dl className="grid grid-cols-3 gap-x-2">
        {load ? (
          <>
            <Fact name="Power">{load.power ? inUnit(load.power) : "No value"}</Fact>
            <Fact name="Current">{load.current ? inUnit(load.current) : "No value"}</Fact>
          </>
        ) : <div className="col-span-2"><Fact name="Energy meter">No communication</Fact></div>}
        <Fact name="Energy today">{known(d.ENERGY?.TODAY) ? `${num(d.ENERGY.TODAY, 2)} kWh` : "Not known"}</Fact>
      </dl>
    </section>
  );
});
/** The motors in one line each, for the card on Home. */
export const MotorRows = ({ w, meters, reload }) => {
  const loads = loadsOf(w, meters);
  return (
    <ul className="space-y-2">
      {w.MOTORS.map((m) => {
        const [kind, text] = motorState(w, m);
        return (
          <li key={m.NUMBER} className="border border-line rounded-box px-3 py-2">
            <div className="flex items-center justify-between gap-2"><b className="font-semibold">Motor {m.NUMBER}</b><Badge kind={kind}>{text}</Badge></div>
            <dl className="grid grid-cols-3 gap-2 mt-1.5">
              <Fact name="Today">{runText(m.TODAY_S)}</Fact>
              <Fact name="Starts">{num(m.STARTS)}</Fact>
              <Fact name={loads[m.NUMBER] ? "Power" : "Start level"}>{loads[m.NUMBER] || `${num(m.ON_LEVEL, 2)} ft`}</Fact>
            </dl>
            {mayOrder(w) && <div className="mt-2 text-right"><Order w={w} m={m} reload={reload} /></div>}
          </li>
        );
      })}
    </ul>
  );
};

const PLACES = [["MANUAL", -48, 26, 24], ["OFF", 0, 70, 13], ["AUTO", 48, 114, 24]];
/** The selector from the page. When the one at the panel is moved, that one counts again. */
export const Choice = ({ w, reload }) => {
  const [dialog, ask] = useConfirm();
  const [busy, setBusy] = useState("");
  const why = noChoice(w);
  const set = async (MODE) => {
    setBusy(MODE);
    if (await sendNow("POST", "/water/mode", { MODE })) await reload();
    setBusy("");
  };
  const choose = (id) => {
    if (id === "OFF") return set(id); // stopping never waits for a question
    return ask({ title: id === "SELECTOR" ? "Use the selector at the panel?" : `Set the selector to ${CHOICES[id][0]}?`, text: CHOICES[id][1], yes: id === "SELECTOR" ? "USE PANEL" : `SET ${id}`, danger: true, run: () => set(id) });
  };
  if (!may("WATER", "CONTROL")) return w.CHOICE !== "SELECTOR" && <p className="text-sm text-mute">Set to {CHOICES[w.CHOICE]?.[0]} from the page.</p>;
  return (
    <section aria-label="Selector from the page" className="space-y-2 min-w-0" data-choice={w.CHOICE}>
      {dialog}
      <h4 className="text-sm font-semibold">Set from the page</h4>
      <div className="grid grid-cols-3 sm:grid-cols-5 gap-2">
        {Object.entries(CHOICES).map(([id, [name]]) => (
          <button
            key={id} type="button" aria-pressed={w.CHOICE === id} disabled={!!busy || w.CHOICE === id || refused(w, id)} onClick={() => choose(id)}
            className={`min-h-[44px] px-2 rounded-box border text-sm font-semibold ${w.CHOICE === id ? "bg-accent text-onaccent border-accent" : `border-line bg-panel text-ink ${refused(w, id) ? "opacity-50" : id === "OFF" ? "text-bad-ink" : ""}`}`}
          >
            {busy === id ? "Wait" : name}
          </button>
        ))}
      </div>
      <p className="text-xs text-mute">{why || (w.PANEL === "OFF" ? "The panel is at Off: no Auto and no Manual, motors start only from the page." : w.CHOICE === "SELECTOR" ? "The selector at the panel counts now." : "Counts until the selector at the panel is moved, also after a restart.")}</p>
    </section>
  );
};
/** The selector switch as it stands on the panel, and what counts now. */
export const Selector = ({ w }) => {
  const now = w.PANEL;
  const place = PLACES.find(([id]) => id === now);
  return (
    <div className="text-center min-w-0" data-selector={w.MODE}>
      <svg viewBox="0 0 140 112" className="w-full max-w-[170px] mx-auto block" role="img" aria-label={`Selector at the panel: ${place ? sentence(now) : "not known"}`}>
        <circle cx="70" cy="64" r="38" fill="var(--panel)" stroke="var(--steel)" strokeWidth="3" />
        {PLACES.map(([id, , x, y]) => <text key={id} x={x} y={y} textAnchor="middle" fontSize="11" fontWeight={id === now ? 700 : 400} fill={id === now ? "var(--ink)" : "var(--mute)"}>{sentence(id)}</text>)}
        <g className="move-in" style={{ transform: `rotate(${place ? place[1] : 0}deg)`, transformOrigin: "70px 64px" }}>
          <rect x="62" y="32" width="16" height="60" rx="8" fill={place ? "var(--steel)" : "var(--line)"} />
          <line x1="70" x2="70" y1="37" y2="52" stroke={place ? "var(--bg)" : "var(--mute)"} strokeWidth="3.5" strokeLinecap="round" />
        </g>
      </svg>
      <Badge kind={(MODE[w.MODE] || ["off"])[0]}>{(MODE[w.MODE] || ["", sentence(w.MODE)])[1]}</Badge>
    </div>
  );
};

const Lamp = ({ name, text, kind }) => (
  <li className="flex items-center gap-2.5 border border-line rounded-box px-3 py-2 min-w-0">
    <span className="h-3.5 w-3.5 shrink-0 rounded-full border border-line" style={kind === "off" ? { background: "var(--panel)" } : { background: `var(--${kind})`, boxShadow: `0 0 8px var(--${kind})` }} />
    <span className="min-w-0"><span className="block text-xs text-mute">{name}</span><b className="block text-sm font-semibold">{text}</b></span>
  </li>
);
/** The switches of the motors and all that has to be right before a motor may start. */
export const Switches = ({ w }) => (
  <ul className="grid grid-cols-2 gap-2">
    {w.MOTORS.map((m) => <Lamp key={m.NUMBER} name={`Switch of motor ${m.NUMBER}`} text={m.SWITCH ? "On" : "Off"} kind={m.SWITCH ? "good" : "off"} />)}
    <Lamp name="Safety chain" text={(SAFETY[w.SAFETY] || ["", sentence(w.SAFETY)])[1]} kind={(SAFETY[w.SAFETY] || ["off"])[0]} />
    <Lamp name="Motors" text={w.MOTORS_ENABLED ? "Released" : "Not released"} kind={w.MOTORS_ENABLED ? "good" : "warn"} />
    <Lamp name="Start from the page" text={w.REMOTE_ENABLED ? "Allowed" : "Not allowed"} kind={w.REMOTE_ENABLED ? "good" : "off"} />
    <Lamp name="Alarm" text={w.ALARM ? "On" : "Off"} kind={w.ALARM ? "bad" : "off"} />
  </ul>
);

/** Each float sensor with its height and the motors that start at it. */
export const Floats = ({ w }) => (
  <Table
    head={["Float sensor", "Height", "Starts", "State"]} right={[1]}
    rows={[...w.SENSORS].reverse().map((s) => [
      `Sensor ${s.NUMBER}`, `${num(s.LEVEL, 2)} ft`,
      w.MOTORS.filter((m) => m.ON_SENSOR === s.NUMBER).map((m) => `Motor ${m.NUMBER}`).join(", ") || (s.NUMBER === 1 ? "Dry run protection" : ""),
      <Badge key="b" kind={s.WET ? "good" : "off"}>{s.WET ? "Wet" : "Dry"}</Badge>,
    ])}
  />
);

/** Run time of the motors as bars: today, or in total. */
export const RunBars = ({ w, field = "TODAY_S" }) => {
  const most = Math.max(...w.MOTORS.map((m) => m[field]), 1);
  return (
    <ul className="space-y-2.5">
      {w.MOTORS.map((m) => (
        <li key={m.NUMBER}>
          <div className="flex justify-between gap-2 text-sm"><span className="text-mute">Motor {m.NUMBER}</span><b className="font-semibold tabular-nums">{runText(m[field])}</b></div>
          <div className="led h-3 rounded-sm bg-line overflow-hidden"><div className="h-full fill-in" style={{ width: `${(m[field] / most) * 100}%`, background: `var(--s${m.NUMBER})` }} /></div>
        </li>
      ))}
    </ul>
  );
};
export const RunTable = ({ w }) => (
  <Table
    head={["Motor", "Today", "Total", "Starts", "Average of one run"]} right={[1, 2, 3, 4]}
    rows={w.MOTORS.map((m) => [`Motor ${m.NUMBER}`, runText(m.TODAY_S), runText(m.TOTAL_S), num(m.STARTS), m.STARTS > 0 ? runText(m.TOTAL_S / m.STARTS) : ""])}
  />
);
