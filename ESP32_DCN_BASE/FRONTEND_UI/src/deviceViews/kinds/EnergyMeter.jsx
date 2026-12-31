// Energy meter. The slides and their fields are those of ENERGY_METER.c of the old project (SLAVE_SYSTEM_MAIN.c):
// active energy with voltage, current, power factor and frequency, then total energy, import and export, power, demand,
// voltage, current, power factor of the phases, demand energy and harmonics. A field that a meter does not have is left out.
// Days and months, phase balance and the time of the maximum demand come from the DCN itself, see ../energySlides.jsx.
import { FiZap } from "react-icons/fi";
import { Big, Counter, Dial, Levels, Pie, Ring, Stream, Towers } from "../graphics";
import { Balance, Highest, Used, canBalance } from "../energySlides";
import { averageOf, parts } from "../tools";

export const view = {
  id: "ENERGY_METER", label: "Energy meter", Icon: FiZap,
  match: ({ has }) => (has(/^k?Wh$|^MWh$/i) ? 10 : 0) || (has(/^k?W$/) && has(/^V$/) ? 9 : 0),
};
const PHASES = ["1", "2", "3"];
const LINES = [/12$|L?1[-_ ]+[LP]?2$/i, /23$|L?2[-_ ]+[LP]?3$/i, /31$|L?3[-_ ]+[LP]?1$/i];
const COLOURS = ["var(--s1)", "var(--s2)", "var(--s3)"];
const OUT = /export|deliver|_OUT\b/i;
const IN = /import|receiv|_IN\b/i;
const DEMAND = /demand|_MAX\b/i;
const HARMONIC = /harmonic|\bTHD/i;
const PHASE = /(L|P|phase ?)[123]\b|[A-Z]_?[123]\b/i;

export const slides = ({ d, all }) => {
  const plain = (unit) => all(unit).filter((p) => !DEMAND.test(`${p.NAME} ${p.LABEL}`) && !HARMONIC.test(`${p.NAME} ${p.LABEL}`));
  const total = (list) => list.find((p) => /total|sum/i.test(p.LABEL || "")) || list.find((p) => !PHASE.test(p.NAME)) || null;
  const side = (list, which) => list.find((p) => which.test(`${p.NAME} ${p.LABEL}`)) || null;

  const active = plain(/^[kM]?Wh$/i);
  const reactive = plain(/^[kM]?varh$/i);
  const apparent = plain(/^[kM]?VAh$/);
  const mainOf = (list) => list.find((p) => !OUT.test(`${p.NAME} ${p.LABEL}`) && !IN.test(`${p.NAME} ${p.LABEL}`)) || side(list, IN) || list[0] || null;
  const energy = mainOf(active);

  const volts = plain(/^k?V$/);
  const between = LINES.map((k) => volts.find((p) => k.test(p.NAME))).filter(Boolean);
  const single = volts.filter((p) => !between.includes(p));
  const phaseV = parts(single, PHASES).filter(Boolean);
  const meanV = single.find((p) => !phaseV.includes(p)) || (phaseV.length > 1 ? averageOf(phaseV, "Voltage average") : null);
  const amps = plain(/^m?A$/);
  const phaseA = parts(amps, PHASES).filter(Boolean);
  const meanA = amps.find((p) => !phaseA.includes(p)) || (phaseA.length > 1 ? averageOf(phaseA, "Current average") : null);

  const factors = all(null, /power factor|cos|^PF/i);
  const phasePF = parts(factors, PHASES).filter(Boolean);
  const factor = factors.find((p) => !phasePF.includes(p)) || averageOf(phasePF, "Power factor average");
  const hertz = all(/^Hz$/i)[0] || null;

  const watts = plain(/^[kM]?W$/);
  const phaseW = parts(watts, PHASES).filter(Boolean);
  const power = total(watts) || watts[0] || null;
  const vars = total(plain(/^k?var$/i));
  const va = total(plain(/^k?VA$/));
  const demand = all(null, DEMAND);
  const demandPower = demand.filter((p) => !/h$/.test(p.UNIT || ""));
  const demandEnergy = demand.filter((p) => /h$/.test(p.UNIT || ""));
  const thd = all(null, HARMONIC);

  const imports = [side(active, IN), side(reactive, IN)];
  const exports = [side(active, OUT), side(reactive, OUT)];

  return [
    {
      title: "Active energy",
      points: [energy, meanV, meanA, factor, hertz],
      graph: [power || energy],
      show: (
        <div className="space-y-4">
          <Counter p={energy} />
          <div className="grid grid-cols-2 gap-3">
            <Dial p={meanV} />
            <Dial p={meanA} color="var(--s2)" />
          </div>
          <div className="grid grid-cols-2 gap-3 items-center">
            <Ring p={factor} max={1} />
            <Dial p={hertz} min={45} max={65} marks={[{ at: 50, name: "50 Hz" }, { at: 60, name: "60 Hz" }]} color="var(--s7)" />
          </div>
        </div>
      ),
    },
    ...(d.ENERGY ? [{ title: "Energy of days and months", points: [], always: true, show: <Used d={d} /> }] : []),
    {
      title: "Power",
      points: [power, vars, va, ...phaseW],
      show: (
        <div className="space-y-4">
          <Big p={power} />
          <Stream p={power} from="Supply" to="Load" color="var(--s4)" />
          <Levels points={[vars, va]} />
          <Pie points={phaseW} title="Share of the phases in the power" />
        </div>
      ),
    },
    {
      title: "Total energy",
      points: [mainOf(reactive), mainOf(apparent)],
      show: <div className="space-y-4"><Counter p={mainOf(reactive)} /><Counter p={mainOf(apparent)} /></div>,
    },
    {
      title: "Import and export energy",
      points: exports.some(Boolean) ? [...imports, ...exports] : [],
      show: (
        <div className="space-y-4">
          <Pie points={[imports[0] || (energy && !OUT.test(energy.LABEL || "") ? energy : null), exports[0]].filter(Boolean)} title="Active energy, import and export" />
          <Levels points={[imports[0], exports[0]]} colors={["var(--s1)", "var(--s2)"]} />
          <Levels points={[imports[1], exports[1]]} colors={["var(--s1)", "var(--s2)"]} />
        </div>
      ),
    },
    {
      title: "Voltage",
      points: [...phaseV, ...between],
      show: (
        <div className="space-y-4">
          <Towers points={phaseV} colors={COLOURS} />
          <Levels points={between} />
        </div>
      ),
    },
    {
      title: "Current",
      points: phaseA,
      show: <div className="space-y-4"><Towers points={phaseA} colors={COLOURS} /><Pie points={phaseA} title="Load of the phases" /></div>,
    },
    { title: "Power factor", points: phasePF, show: <div className="grid grid-cols-3 gap-2">{phasePF.map((p) => <Ring key={p.NAME} p={p} max={1} />)}</div> },
    ...(canBalance(phaseV, phaseA) ? [{ title: "Phase balance", points: [], always: true, show: <Balance volts={phaseV} amps={phaseA} /> }] : []),
    { title: "Maximum demand", points: demandPower, always: typeof d.ENERGY?.MAX_KW === "number", show: <Highest e={d.ENERGY} points={demandPower} /> },
    { title: "Demand energy", points: demandEnergy, show: <Levels points={demandEnergy} /> },
    { title: "Harmonics", points: thd, show: <Levels points={thd} max={thd.every((p) => p.UNIT === "%") ? Math.max(20, ...thd.map((p) => p.VALUE || 0)) : undefined} /> },
  ];
};
