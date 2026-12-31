// The water controller of this device: the plant, its motors, sensors, selector and run times, then the energy meters that are set up
// beside it, with the slides of the energy template. The state comes from the page (lib/water.js), so it is asked for only once.
// A role that may not see the water controller gets the values that the slave has like every other slave.
import { useContext } from "react";
import { MdOutlineWaterDrop } from "react-icons/md";
import { Link } from "react-router-dom";
import { Facts, Note, num } from "../../ui";
import { may } from "../../lib/api";
import { SOURCE, WaterContext, known, motorsOf, runText } from "../../lib/water";
import { answers } from "../../components/KindDashboard";
import Plant from "../../components/water/Plant";
import { Alarms, Choice, Floats, MotorRows, RunBars, Selector, SharedMeters, Switches, loadsOf } from "../../components/water/parts";
import { Big, ChangeContext, Lamps, Levels, Vessel } from "../graphics";
import { toolsFor } from "../tools";
import { slides as energySlides } from "./EnergyMeter";

export const view = {
  id: "WATER_CONTROLLER", label: "Water controller", Icon: MdOutlineWaterDrop,
  match: ({ d }) => (d.TEMPLATE === "WATER" ? 30 : 0),
};

/** Draws with the state of the controller, or says why there is none. */
const Now = ({ children }) => {
  const { w, error, meters, reload } = useContext(WaterContext);
  if (!w) return <p className="text-sm text-mute">{error || "Reading"}</p>;
  return w.RUNNING ? children(w, meters, reload) : <p className="text-sm text-mute">The water controller does not work now.</p>;
};
const Dashboard = () => <Link to="/water" className="inline-flex items-center min-h-[40px] text-sm font-semibold text-accent underline">Open the water controller dashboard</Link>;

/** Where the level comes from, with the limits. */
export const LevelFacts = ({ w }) => (
  <Facts
    rows={[
      ["Level", known(w.LEVEL) ? `${num(w.LEVEL, 2)} ft` : w.SOURCE === "FLOAT_ONLY" ? "Float sensors only" : "No valid level"],
      ...(w.SOURCE !== "FLOAT_ONLY" && w.LEVEL_FROM !== "DEVICE" ? [["Distance to the water", known(w.DISTANCE_CM) ? `${num(w.DISTANCE_CM, 1)} cm` : "Not measured"]] : []),
      ["Level is taken from", SOURCE[w.SOURCE] || w.SOURCE],
      ["High, critical, highest", `${num(w.HIGH_LEVEL, 2)}, ${num(w.CRITICAL_LEVEL, 2)}, ${num(w.MAX_LEVEL, 2)} ft`],
    ]}
  />
);

/** The slides of the energy template for one meter. They ask with the number of the meter, and nothing can be changed on them. */
const TOOLS = {}; // one for each meter, so it stays the same
export const meterSlides = (d) => {
  if (!answers(d)) return [{ title: "Energy", show: <Note kind="error">{d.NAME} does not answer. Its values come back by themselves.</Note> }];
  const tools = (TOOLS[d.NUMBER] ||= { number: d.NUMBER });
  return energySlides(toolsFor(d))
    .filter((s) => s.always || s.points.some(Boolean))
    .map((s) => ({ ...s, show: <ChangeContext.Provider value={tools}>{s.show}</ChangeContext.Provider> }));
};
/** On the card on Home. The dashboard has all of them. */
const ON_HOME = ["Active energy", "Energy", "Energy of days and months", "Power"];

const own = ({ all }) => {
  const every = all();
  const state = (title, show) => ({ title, points: [], always: true, show });
  return [
    { ...state("Tank and motors", <Now>{(w, meters) => <div className="space-y-3"><Alarms w={w} /><Plant w={w} loads={loadsOf(w, meters)} /><Dashboard /></div>}</Now>), points: every, graph: [every.find((p) => p.NAME === "LEVEL")] },
    state("Motors", <Now>{(w, meters, reload) => <div className="space-y-2"><MotorRows w={w} meters={meters} reload={reload} /><SharedMeters w={w} meters={meters} /></div>}</Now>),
    state("Level and float sensors", <Now>{(w) => <div className="space-y-4"><LevelFacts w={w} /><Floats w={w} /></div>}</Now>),
    state("Selector and switches", <Now>{(w, meters, reload) => <div className="space-y-4"><Selector w={w} /><Choice w={w} reload={reload} /><Switches w={w} /></div>}</Now>),
    state("Motor run time", <Now>{(w) => (
      <div className="space-y-5">
        <section><h4 className="text-sm font-semibold mb-2">Today, {runText(w.MOTORS.reduce((a, m) => a + m.TODAY_S, 0))}</h4><RunBars w={w} /></section>
        <section><h4 className="text-sm font-semibold mb-2">Total, {runText(w.MOTORS.reduce((a, m) => a + m.TOTAL_S, 0))}</h4><RunBars w={w} field="TOTAL_S" /></section>
      </div>
    )}</Now>),
  ];
};
/** From the values of the slave alone, without the right for the water controller. */
const plain = ({ all, one }) => {
  const level = one(null, /^LEVEL\b/);
  const lamps = all(null, /^(S|M)\d (sensor|motor) \d$|^ALARM\b/i);
  const today = all(/^min$/, /today/i);
  const total = all(/^min$/, /total/i);
  return [
    { title: "Water level", points: [level], graph: [level], show: <div className="grid grid-cols-2 gap-3 items-center"><Vessel p={level} /><Big p={level} /></div> },
    { title: "Sensors and motors", points: lamps, show: <Lamps points={lamps} kinds={{ ALARM: "bad" }} /> },
    { title: "Motor run time", points: [...today, ...total], show: <div className="space-y-5"><Levels points={today} /><Levels points={total} /></div> },
  ];
};

/** others: the energy meters of the water controller. With many of them each has one slide, so the card stays short. */
export const slides = (tools, others) => [
  ...(may("WATER") ? own(tools) : plain(tools)),
  ...others.flatMap((d) =>
    meterSlides(d).filter((s) => ON_HOME.slice(0, others.length > 2 ? 2 : 4).includes(s.title)).map((s) => ({
      title: `${d.NAME}: ${s.title.toLowerCase()}`, points: [], always: true,
      show: <div className="space-y-3"><MeterOf d={d} />{s.show}</div>,
    }))
  ),
];
const MeterOf = ({ d }) => {
  const text = motorsOf(useContext(WaterContext).w, d);
  return text ? <p className="text-sm text-mute">Energy meter of {text.toLowerCase()}</p> : null;
};
