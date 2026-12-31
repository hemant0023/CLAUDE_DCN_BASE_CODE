// Gyroscope and tilt: the position as an artificial horizon and a compass, how fast it turns, and the acceleration.
import { useId } from "react";
import { FiCompass } from "react-icons/fi";
import { Big, Compass, Levels, Wheel } from "../graphics";
import { isGood, parts } from "../tools";

export const view = {
  id: "GYROSCOPE", label: "Gyroscope and tilt", Icon: FiCompass,
  match: ({ has }) => (has(null, /\b(roll|pitch|yaw|gyro|tilt|inclin)/i) || has(/^°\/s$/) ? 15 : 0),
};

const Horizon = ({ roll, pitch }) => {
  const id = useId();
  return (
    <svg viewBox="0 0 120 120" className="w-full max-w-[160px]" role="img" aria-label={`Roll ${roll} degrees, pitch ${pitch} degrees`}>
      <defs><clipPath id={id}><circle cx="60" cy="60" r="54" /></clipPath></defs>
      <g clipPath={`url(#${id})`}>
        <g className="move-in" style={{ transformOrigin: "60px 60px", transform: `rotate(${-roll}deg) translateY(${Math.max(-50, Math.min(50, pitch))}px)` }}>
          <rect x="-60" y="-120" width="240" height="180" fill="var(--water)" />
          <rect x="-60" y="60" width="240" height="180" fill="var(--steel)" />
          <line x1="-60" x2="180" y1="60" y2="60" stroke="#fff" strokeWidth="2" />
          {[-30, -20, -10, 10, 20, 30].map((a) => <line key={a} x1={a % 20 ? 50 : 42} x2={a % 20 ? 70 : 78} y1={60 - a} y2={60 - a} stroke="#fff" strokeWidth="1" />)}
        </g>
      </g>
      <circle cx="60" cy="60" r="54" fill="none" stroke="var(--line)" strokeWidth="4" />
      <path d="M28 60h20l5 6M92 60H72l-5 6" fill="none" stroke="var(--s4)" strokeWidth="4" strokeLinecap="round" />
      <circle cx="60" cy="60" r="2.5" fill="var(--s4)" />
    </svg>
  );
};

export const slides = ({ all, one }) => {
  const angles = all(/^°$/);
  const [ax, ay, az] = parts(angles, ["X", "Y", "Z"]);
  const roll = one(/^°$/, /roll/i) || ax;
  const pitch = one(/^°$/, /pitch/i) || ay;
  const yaw = one(/^°$/, /yaw|heading/i) || az;
  const list = [roll, pitch, yaw].filter(Boolean);
  const turn = all(/^°\/s$/).slice(0, 3);
  const push = all(/^g$|^m\/s²$/).slice(0, 3);
  return [
    {
      title: "Position",
      points: list,
      graph: list,
      show: (
        <div className="space-y-4">
          <div className="grid grid-cols-2 gap-3 items-start justify-items-center">
            {isGood(roll) && isGood(pitch) && <Horizon roll={roll.VALUE} pitch={pitch.VALUE} />}
            <Compass p={yaw} />
          </div>
          <div className="grid grid-cols-2 gap-3">{[roll, pitch].filter(Boolean).map((p) => <Big key={p.NAME} p={p} small />)}</div>
        </div>
      ),
    },
    { title: "Turning speed", points: turn, show: <div className="grid grid-cols-3 gap-2">{turn.map((p) => <Wheel key={p.NAME} p={p} />)}</div> },
    { title: "Acceleration", points: push, show: <Levels points={push} /> },
  ];
};
