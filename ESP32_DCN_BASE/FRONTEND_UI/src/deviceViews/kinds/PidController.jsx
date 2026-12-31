// PID controller. The fields are those of SLAVE_SYSTEM_MAIN.c: actual value, set value with its limits, run or stop,
// the lamps AL1, AL2, OUT 1, OUT 2 and MAN, and the steps of a profile.
import { useContext } from "react";
import { FiEdit2, FiTarget } from "react-icons/fi";
import { num } from "../../ui";
import { valueText } from "../../ui/values";
import { OutputButton, RunBars, RunButtons, RunNote, RunRows, RunState } from "../../components/PidRun";
import { may } from "../../lib/api";
import { PidRunsContext } from "../../lib/pidRuns";
import { Big, ChangeContext, Lamps, Ring, Thermometer, Tiles } from "../graphics";
import { isGood } from "../tools";

const ACTUAL = /^PV\b|actual value|process value/i;
const WANTED = /^(SV|SP)\b|set ?(value|point)(?!.*(low|high|limit))/i;
const LIMIT = /(set|SV|SP).*(low|high|limit)|^(LSV|HSV|SV_LOW|SV_HIGH)\b/i;
export const view = {
  id: "PID_CONTROLLER", label: "PID controller", Icon: FiTarget,
  match: ({ has }) => (has(null, ACTUAL) && has(null, WANTED) ? 12 : 0),
};

/** OUT1, OUT2, AL1 and AL2 beside the actual value, lit when on. A set value of an alarm is no lamp. */
const Lamp = ({ p, name, bad }) => p && (
  <span className="flex items-center gap-1.5 text-xs font-semibold" title={p.LABEL || p.NAME}>
    <span className={`h-2.5 w-2.5 rounded-full border border-line ${bad && p.VALUE ? "blink" : ""}`} style={{ background: p.VALUE ? `var(--${bad ? "bad" : "good"})` : "var(--panel)" }} />
    <span className={p.VALUE ? "text-ink" : "text-mute"}>{name}</span>
  </span>
);
const text = (p) => (isGood(p) ? valueText(p) : "--");

/** The first slide of the first program: lamps, actual value, set value / target, output, steps and time. */
const Main = ({ d, pv, sv, lamps }) => {
  const { runs, reload } = useContext(PidRunsContext);
  const { change, changed } = useContext(ChangeContext);
  const run = runs?.find((x) => x.DEVICE === d.NUMBER);
  const done = async () => {
    changed?.();
    await reload();
  };
  return (
    <div className="space-y-3" data-pid={d.NUMBER}>
      <div className="grid grid-cols-[auto_1fr] gap-4 items-center">
        <div className="space-y-2">{["OUT1", "OUT2", "AL1", "AL2"].map((n) => <Lamp key={n} name={n} p={lamps[n]} bad={n.startsWith("A")} />)}</div>
        <div className="text-center min-w-0">
          <p className="text-xs text-mute">PV</p>
          <p className="leading-none"><b className="text-5xl font-semibold tabular-nums">{text(pv)}</b> <span className="text-mute">{pv?.UNIT}</span></p>
          <p className="mt-2 text-2xl tabular-nums text-accent" title="Set value / target of the profile">
            {text(sv)} / {run ? num(run.TARGET, sv?.DECIMALS || 0) : "--"}
            {change && sv?.WRITE && <button type="button" aria-label="Change the set value" onClick={() => change(sv)} className="ml-1 h-8 w-8 inline-grid place-items-center rounded text-accent hover:bg-panel align-middle"><FiEdit2 size={15} /></button>}
          </p>
        </div>
      </div>
      {runs && <p className="text-center"><RunState run={run} /></p>}
      {runs && <div className="flex flex-wrap justify-center gap-2"><OutputButton d={d} run={run} onDone={done} /><RunButtons d={d} run={run} onDone={done} /></div>}
      <RunBars run={run} />
      <RunNote run={run} />
    </div>
  );
};
const Rows = ({ d, unit }) => {
  const { runs } = useContext(PidRunsContext);
  const run = runs?.find((x) => x.DEVICE === d.NUMBER);
  return run ? <div className="space-y-2"><p className="text-center"><RunState run={run} /></p><RunRows run={run} unit={unit} /></div> : <p className="text-sm text-mute text-center py-6">Config new batch. No profile and no set point was started on this controller.</p>;
};

export const slides = ({ d, one, all }) => {
  const pv = one(null, ACTUAL);
  const sv = all(null, WANTED).find((p) => !LIMIT.test(`${p.NAME} ${p.LABEL}`)) || null;
  const limits = all(null, LIMIT);
  const outputs = all(/^%$/, /out|heat|cool/i);
  const run = d.POINTS.filter((p) => p.BOOL || /^(RUN|STOP|MAN|MANUAL|AT)$/i.test(p.NAME));
  const lamp = (name) => run.find((p) => p.BOOL && (p.NAME === `${name}_ON` || p.NAME === name));
  const lamps = Object.fromEntries(["OUT1", "OUT2", "AL1", "AL2"].map((n) => [n, lamp(n)]));
  const kinds = Object.fromEntries(run.filter((p) => /AL|fault|error/i.test(p.NAME)).map((p) => [p.NAME, "bad"]));
  const settings = d.POINTS.filter((p) => ![pv, sv, ...limits, ...outputs, ...run].includes(p) && /band|integral|derivative|alarm|delay|ramp|decimal|^(PB|P|I|D|TI|TD|AL\d|MODE)$/i.test(`${p.NAME} ${p.LABEL}`));
  const off = isGood(pv) && isGood(sv) ? pv.VALUE - sv.VALUE : null;
  const digits = pv?.DECIMALS || 0;
  return [
    ...(may("PID") || may("DEVICES") ? [
      { title: "Controller", points: [pv, sv], graph: [pv, sv], show: <Main d={d} pv={pv} sv={sv} lamps={lamps} /> },
      { title: "Profile", points: [], always: true, show: <Rows d={d} unit={pv?.UNIT} /> },
    ] : []),
    {
      title: "Actual and set value",
      points: [pv, sv, ...limits],
      graph: [pv, sv],
      show: (
        <div className="grid grid-cols-[minmax(0,150px)_1fr] gap-4 items-center">
          <Thermometer p={pv} marks={[{ p: sv, name: "Set" }, ...limits.map((p) => ({ p, name: /low|LSV/i.test(p.NAME) ? "Low" : "High" }))]} />
          <div className="space-y-3 min-w-0">
            <Big p={pv} />
            <Big p={sv} small />
            {off !== null && <p className="text-sm text-mute">{Math.abs(off) < 10 ** -digits ? "Exactly at the set value" : `${Math.abs(off).toFixed(digits)} ${pv.UNIT || ""} ${off > 0 ? "above" : "below"} the set value`}</p>}
          </div>
        </div>
      ),
    },
    {
      title: "Outputs and alarms",
      points: [...outputs, ...run],
      show: (
        <div className="space-y-4">
          <div className="grid grid-cols-2 gap-3">{outputs.map((p, i) => <Ring key={p.NAME} p={p} color={["var(--s2)", "var(--s1)"][i % 2]} />)}</div>
          <Lamps points={run} kinds={kinds} />
        </div>
      ),
    },
    { title: "Settings of the controller", points: settings, show: <Tiles points={settings} /> },
  ];
};
