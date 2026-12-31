// The symbols of a ladder diagram: contacts, coils and gates. On the ladder and in the toolbar.
const LINE = { fill: "none", stroke: "currentColor", strokeWidth: 2.5 };
const GATE = {
  AND: <path d="M12 4 H21 A10 10 0 0 1 21 24 H12 Z" />,
  OR: <path d="M10 4 Q17 14 10 24 Q25 24 32 14 Q25 4 10 4 Z" />,
  NOT: <path d="M12 4 L30 14 L12 24 Z" />,
};
GATE.XOR = <>{GATE.OR}<path d="M5 4 Q12 14 5 24" /></>;

/** kind: contact, out, gate or box. on: undefined while the state is not known. */
export default function Symbol({ kind, sign = "", type, on, className = "h-7 w-11" }) {
  const soft = on ? "var(--good-soft)" : "var(--bg)";
  if (kind === "gate") {
    const turned = ["NAND", "NOR", "XNOR", "NOT"].includes(type);
    const base = { NAND: "AND", NOR: "OR", XNOR: "XOR" }[type] || type;
    return (
      <svg viewBox="0 0 44 28" className={className} aria-hidden="true" {...LINE} strokeWidth="2">
        <path d={type === "NOT" ? "M3 14 H12" : base === "AND" ? "M3 9 H12 M3 19 H12" : base === "OR" ? "M3 9 H12 M3 19 H12" : "M1 9 H7 M1 19 H7"} />
        {GATE[base]}
        {turned && <circle cx={type === "NOT" ? 33 : 34.5} cy="14" r="2.6" />}
        <path d={turned ? "M37 14 H43" : `M${base === "AND" ? 31 : 32} 14 H43`} />
      </svg>
    );
  }
  if (kind === "box") {
    return (
      <svg viewBox="0 0 44 28" className={className} aria-hidden="true">
        <rect x="5" y="2" width="34" height="24" rx="2" {...LINE} strokeWidth="2" fill={soft} />
        <path d="M0 9 H5 M39 9 H44" {...LINE} strokeWidth="2" />
        <text x="22" y="18.5" textAnchor="middle" fontSize={sign.length > 4 ? 9 : sign.length > 2 ? 11 : 15} fontWeight="700" fill="currentColor">{sign}</text>
      </svg>
    );
  }
  return (
    <svg viewBox="0 0 44 28" className={className} aria-hidden="true">
      <rect x="8" y="1" width="28" height="26" fill="var(--bg)" />
      {kind === "out" ? <path d="M14 2 Q5 14 14 26 M30 2 Q39 14 30 26" {...LINE} fill={on ? soft : "none"} /> : <><rect x="12" y="2" width="20" height="24" fill={on ? soft : "none"} /><path d="M12 2 V26 M32 2 V26" {...LINE} /></>}
      {sign === "/" ? <path d={kind === "out" ? "M15 24 L29 4" : "M9 25 L35 3"} {...LINE} /> : <text x="22" y="19.5" textAnchor="middle" fontSize="16" fontWeight="700" fill="currentColor">{sign}</text>}
    </svg>
  );
}

/** The symbol of one component of the toolbar, with its wires. */
export const PartSymbol = ({ part, info }) => (
  <span className="relative inline-grid place-items-center w-14 h-8">
    {["contact", "out"].includes(part.kind) && !info.box && <span aria-hidden="true" className="absolute inset-x-0 top-1/2 -mt-px h-[2px] bg-current" />}
    <span className="relative inline-grid"><Symbol kind={part.kind === "math" || info.box ? "box" : part.kind} type={part.type} sign={info.sign} /></span>
  </span>
);
