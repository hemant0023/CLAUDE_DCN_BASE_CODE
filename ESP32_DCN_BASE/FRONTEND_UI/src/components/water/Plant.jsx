// The plant as a mimic diagram: tank with its float sensors and level sensor, suction line, motors with pumps, discharge line.
// What runs moves. The colours of the levels and motors are those of the other pages.
import { useId } from "react";
import { num } from "../../ui";
import { known, levelOf, lockOf, motorState, percentOf, runText } from "../../lib/water";

const TANK = { x: 40, y: 44, w: 146, h: 200 };
const BOTTOM = TANK.y + TANK.h;
const PUMP_Y = { 1: [145], 2: [100, 190], 3: [76, 146, 216] };
const SUCTION = 212;
const DISCHARGE = 376;
const COLOUR = { good: "var(--good)", wait: "var(--warn)", off: "var(--mute)" };

const Pipe = ({ d }) => (
  <>
    <path d={d} fill="none" stroke="var(--steel)" strokeWidth="10" strokeLinejoin="round" />
    <path d={d} fill="none" stroke="var(--panel)" strokeWidth="6.5" strokeLinejoin="round" />
  </>
);
const Flow = ({ d }) => (
  <>
    <path d={d} fill="none" stroke="var(--water)" strokeWidth="6.5" strokeLinejoin="round" opacity="0.45" />
    <path d={d} fill="none" stroke="var(--water)" strokeWidth="4" strokeLinejoin="round" strokeDasharray="7 5" className="run-dash" style={{ "--time": "0.9s" }} />
  </>
);
const Halo = (p) => <text fill="var(--ink)" stroke="var(--bg)" strokeWidth="3.5" paintOrder="stroke" {...p} />;

/** Motor with its pump: the wheel turns while the motor runs. */
const Pump = ({ w, m, y, load }) => {
  const [kind, text] = motorState(w, m);
  return (
    <g data-pump={m.NUMBER} data-on={m.ON}>
      <rect x="236" y={y + 17} width="36" height="6" rx="1.5" fill="var(--steel)" />
      <circle cx="254" cy={y} r="19" fill="var(--bg)" stroke={COLOUR[kind]} strokeWidth="4" className={kind === "wait" ? "blink" : ""} />
      <g className={m.ON ? "spin" : ""} style={{ "--time": "1.1s" }}>
        <circle cx="254" cy={y} r="14" fill="none" />
        {[0, 120, 240].map((a) => <path key={a} d={`M254 ${y}c-5 -5 -3 -11 3 -13c1 5 1 9 -3 13z`} fill={COLOUR[kind]} transform={`rotate(${a} 254 ${y})`} />)}
      </g>
      <circle cx="254" cy={y} r="2.8" fill="var(--steel)" />
      <text x="283" y={y - 11} fontSize="12" fontWeight="600" fill="var(--ink)">Motor {m.NUMBER}</text>
      <text x="283" y={y + 17} fontSize="11" fill={kind === "good" ? "var(--good-ink)" : kind === "wait" ? "var(--warn-ink)" : "var(--mute)"}>{text}</text>
      <text x="283" y={y + 30} fontSize="10.5" fill="var(--mute)">{load || (m.ON ? `for ${runText(m.RUN_S)}` : "")}</text>
    </g>
  );
};

/** The mark of a level across the tank. up: the words stand above the line. */
const Mark = ({ y, text, colour, up }) => (
  <g>
    <line x1={TANK.x} x2={TANK.x + TANK.w} y1={y} y2={y} stroke={colour} strokeWidth="2" strokeDasharray="6 4" />
    <Halo x={TANK.x + TANK.w - 5} y={up ? y - 4 : y + 12} textAnchor="end" fontSize="10.5">{text}</Halo>
  </g>
);

/** The level sensor on top of the tank with its sound down to the water, or the sensor of a connected device. */
const LevelSensor = ({ w, y }) => {
  const sonic = w.LEVEL_FROM !== "DEVICE";
  const bad = !known(w.LEVEL);
  return (
    <g>
      <rect x="92" y="26" width="28" height="13" rx="2.5" fill={bad ? "var(--bad)" : "var(--accent)"} />
      <path d="M98 39h16l-3 6h-10z" fill="var(--steel)" />
      {sonic && !bad && y > 60 && <line x1="106" x2="106" y1="47" y2={y - 2} stroke="var(--accent)" strokeWidth="1.5" strokeDasharray="4 4" className="run-dash" style={{ "--time": "1.6s" }} />}
      <text x="113" y="19" textAnchor="middle" fontSize="10.5" fill="var(--mute)">
        {bad ? "No valid level" : sonic && known(w.DISTANCE_CM) ? `Ultrasonic, ${num(w.DISTANCE_CM, 1)} cm to the water` : sonic ? "Ultrasonic sensor" : "Level sensor"}
      </text>
    </g>
  );
};

/** loads: { 1: "2.4 kW" } what the energy meter of a motor shows. */
export default function Plant({ w, loads = {} }) {
  const id = useId();
  const { value, measured } = levelOf(w);
  const top = w.MAX_LEVEL || 1;
  const at = (level) => BOTTOM - (Math.min(top, Math.max(0, level)) / top) * TANK.h;
  const y = at(value);
  const pumps = PUMP_Y[w.MOTORS.length] || PUMP_Y[3];
  const shell = `M${TANK.x} ${TANK.y}V${BOTTOM - 10}Q${TANK.x} ${BOTTOM} ${TANK.x + 10} ${BOTTOM}H${TANK.x + TANK.w - 10}Q${TANK.x + TANK.w} ${BOTTOM} ${TANK.x + TANK.w} ${BOTTOM - 10}V${TANK.y}`;
  const suction = (p) => `M${TANK.x + TANK.w - 1} 232H${SUCTION}V${p}H236`;
  const discharge = (p) => `M272 ${p}H${DISCHARGE}V24H396`;
  const lock = lockOf(w);
  const steps = Math.max(1, Math.ceil(top / 5));
  const scale = Array.from({ length: Math.floor(top / steps) + 1 }, (_, i) => i * steps);
  const close = Math.abs(at(w.HIGH_LEVEL) - at(w.CRITICAL_LEVEL)) < 14;
  return (
    <svg
      viewBox="0 0 404 284" className="w-full max-w-[860px] mx-auto block" role="img"
      aria-label={`Tank ${measured ? `with ${num(value, 2)} ft of ${num(top, 2)} ft` : `with water at least at ${num(value, 2)} ft`}. ${w.MOTORS.map((m) => `Motor ${m.NUMBER} ${motorState(w, m)[1].toLowerCase()}`).join(". ")}.`}
    >
      <defs><clipPath id={id}><path d={`${shell}z`} /></clipPath></defs>
      {/* lines: first all pipes, then the flow of the motors that run */}
      {pumps.map((p) => <Pipe key={`s${p}`} d={suction(p)} />)}
      {pumps.map((p) => <Pipe key={`d${p}`} d={discharge(p)} />)}
      {w.MOTORS.map((m, i) => m.ON && <g key={m.NUMBER}><Flow d={suction(pumps[i])} /><Flow d={discharge(pumps[i])} /></g>)}
      <path d="M390 15l12 9l-12 9z" fill={w.MOTORS.some((m) => m.ON) ? "var(--water)" : "var(--steel)"} />
      <text x="366" y="14" textAnchor="end" fontSize="10.5" fill="var(--mute)">Discharge</text>
      {/* tank */}
      <path d={`${shell}z`} fill="var(--panel)" />
      <g clipPath={`url(#${id})`}>
        <g className="move-in" style={{ transform: `translateY(${y - 4}px)` }}>
          <path className="wave wave-slow" d={`M-88 2${"q22 -7 44 0t44 0".repeat(5)}V260H-88z`} fill="var(--water)" opacity="0.4" />
          <path className="wave" d={`M-88 5${"q22 6 44 0t44 0".repeat(5)}V260H-88z`} fill="var(--water)" opacity="0.8" />
        </g>
      </g>
      <path d={shell} fill="none" stroke="var(--steel)" strokeWidth="4" strokeLinecap="round" />
      {scale.map((v) => (
        <g key={v}>
          <line x1={TANK.x - 8} x2={TANK.x - 2} y1={at(v)} y2={at(v)} stroke="var(--mute)" />
          <text x={TANK.x - 11} y={at(v) + 3.5} textAnchor="end" fontSize="10" fill="var(--mute)">{num(v)}</text>
        </g>
      ))}
      <text x={TANK.x - 11} y={TANK.y - 9} textAnchor="end" fontSize="10" fill="var(--mute)">ft</text>
      <Mark y={at(w.CRITICAL_LEVEL)} text={`Critical ${num(w.CRITICAL_LEVEL, 2)}`} colour="var(--bad)" up={close} />
      <Mark y={at(w.HIGH_LEVEL)} text={`High ${num(w.HIGH_LEVEL, 2)}`} colour="var(--warn)" />
      {/* float sensors on their rod */}
      {w.SOURCE !== "ULTRASONIC_ONLY" && (
        <>
          <line x1="54" x2="54" y1={TANK.y - 6} y2={at(w.SENSORS[0]?.LEVEL || 0)} stroke="var(--steel)" strokeWidth="2" />
          {w.SENSORS.map((s) => (
            <g key={s.NUMBER} data-float={s.NUMBER} data-wet={s.WET}>
              <line x1="54" x2="64" y1={at(s.LEVEL)} y2={at(s.LEVEL)} stroke="var(--steel)" strokeWidth="2" />
              <ellipse cx="69" cy={at(s.LEVEL)} rx="7" ry="5" fill={s.WET ? "var(--good)" : "var(--bg)"} stroke="var(--steel)" strokeWidth="1.5" transform={`rotate(${s.WET ? 0 : 35} 62 ${at(s.LEVEL)})`} />
              <Halo x="80" y={at(s.LEVEL) + 3.5} fontSize="10.5" fontWeight="600">S{s.NUMBER}</Halo>
            </g>
          ))}
        </>
      )}
      {w.SOURCE !== "FLOAT_ONLY" && <LevelSensor w={w} y={y} />}
      <text x={TANK.x + TANK.w / 2} y="272" textAnchor="middle" fontSize="18" fontWeight="600" fill="var(--ink)" data-level>
        {!measured && <tspan fontSize="11" fontWeight="400">at least </tspan>}{num(value, 2)}<tspan fontSize="11" fontWeight="400"> ft, {num(percentOf(w, value))} %</tspan>
      </text>
      {w.MOTORS.map((m, i) => <Pump key={m.NUMBER} w={w} m={m} y={pumps[i]} load={loads[m.NUMBER]} />)}
      {lock && <text x="300" y="272" textAnchor="middle" fontSize="11" fontWeight="600" fill="var(--bad-ink)">Motors locked: {lock.toLowerCase()}</text>}
    </svg>
  );
}
