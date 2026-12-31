// What the DCN itself finds out about an energy meter: energy of the day and the month, maximum demand, and how even the phases are.
import { Facts } from "../ui";
import EnergyBars from "../components/EnergyBars";
import { kwh, momentText } from "../lib/energy";
import { numberText } from "../report/table";
import { Dial } from "./graphics";
import { isGood } from "./tools";

export const Used = ({ d }) => (
  <div className="space-y-4">
    <Facts rows={[["Today", kwh(d.ENERGY.TODAY)], ["Yesterday", kwh(d.ENERGY.YESTERDAY)], ["This month", kwh(d.ENERGY.MONTH)], ["Last month", kwh(d.ENERGY.LAST_MONTH)]]} />
    <EnergyBars number={d.NUMBER} />
  </div>
);
export const Highest = ({ e, points }) => (
  <div className="space-y-4">
    {typeof e?.MAX_KW === "number" && (
      <div className="text-center">
        <p className="text-3xl font-semibold tabular-nums">{numberText(e.MAX_KW, 2)} <span className="text-base font-normal text-mute">kW</span></p>
        <p className="text-sm" data-max-at>{momentText(e.MAX_AT)}</p>
        <p className="text-xs text-mute">{e.MAX_FROM === "METER" ? "Maximum demand of the meter" : "Highest power this month. This meter has no maximum demand in kW."}</p>
      </div>
    )}
    <div className="grid grid-cols-2 gap-3">{points.map((p) => <Dial key={p.NAME} p={p} />)}</div>
  </div>
);

const PAIRS = [[0, 1], [1, 2], [2, 0]];
const NAMES = ["R", "Y", "B"];
const Phases = ({ title, points }) => {
  const v = points.map((p) => p.VALUE);
  const unit = points[0].UNIT;
  const digits = points[0].DECIMALS || 0;
  const mean = v.reduce((a, b) => a + b, 0) / 3;
  const off = mean ? (Math.max(...v.map((x) => Math.abs(x - mean))) / Math.abs(mean)) * 100 : 0;
  const most = Math.max(...v.map((x) => Math.abs(x - mean)), 1e-9);
  return (
    <section aria-label={title}>
      <div className="flex justify-between items-baseline"><h4 className="text-sm font-semibold">{title}</h4><b className="tabular-nums">{numberText(off, 1)} %</b></div>
      <p className="text-xs text-mute mb-2">Largest distance from the average of {numberText(mean, digits)} {unit}</p>
      {v.map((x, i) => (
        <div key={NAMES[i]} className="grid grid-cols-[1.25rem_1fr_7rem] items-center gap-2 text-sm">
          <span>{NAMES[i]}</span>
          <span className="relative h-3 rounded-sm bg-line overflow-hidden" aria-hidden="true">
            <span className="absolute inset-y-0 move-in" style={{ background: `var(--s${i + 1})`, width: `${(Math.abs(x - mean) / most) * 50}%`, ...(x < mean ? { right: "50%" } : { left: "50%" }) }} />
            <span className="absolute inset-y-0 left-1/2 w-px bg-ink" />
          </span>
          <span className="text-right tabular-nums">{x >= mean ? "+" : "-"}{numberText(Math.abs(x - mean), digits)} {unit}</span>
        </div>
      ))}
      <dl className="grid grid-cols-3 gap-2 mt-2 text-center">
        {PAIRS.map(([a, b]) => <div key={a}><dt className="text-xs text-mute">{NAMES[a]} and {NAMES[b]}</dt><dd className="text-sm font-semibold tabular-nums">{numberText(Math.abs(v[a] - v[b]), digits)} {unit}</dd></div>)}
      </dl>
    </section>
  );
};
const whole = (points) => points.length === 3 && points.every(isGood);
export const canBalance = (volts, amps) => whole(volts) || whole(amps);
export const Balance = ({ volts, amps }) => (
  <div className="space-y-5" data-balance>
    {whole(volts) && <Phases title="Voltage" points={volts} />}
    {whole(amps) && <Phases title="Current" points={amps} />}
  </div>
);
