// The toolbar of the ladder editor: all components in groups. Press one and then a place in a rung, or drag it there.
import { useState } from "react";
import { FiX } from "react-icons/fi";
import { PALETTE, partOf } from "../../lib/logic";
import { PartSymbol } from "./Symbol";

export default function Palette({ part, onPick }) {
  const [group, setGroup] = useState(PALETTE[0].label);
  const info = part && partOf(part);
  return (
    <div className="sticky top-14 z-10 bg-panel border border-line rounded-card mb-3" role="group" aria-label="Ladder components">
      <div className="flex overflow-x-auto border-b border-line" role="tablist" aria-label="Component groups">
        {PALETTE.map((g) => (
          <button key={g.label} type="button" role="tab" aria-selected={g.label === group} onClick={() => setGroup(g.label)}
            className={`px-3 min-h-[40px] text-sm whitespace-nowrap font-semibold border-b-2 ${g.label === group ? "border-accent text-accent" : "border-transparent text-mute hover:text-ink"}`}>
            {g.label}
          </button>
        ))}
      </div>
      <div className="flex overflow-x-auto gap-1 p-2" role="tabpanel" aria-label={group}>
        {PALETTE.find((g) => g.label === group).items.map((x) => {
          const it = partOf(x);
          const on = part?.kind === x.kind && part.type === x.type;
          return (
            <button key={x.kind + x.type} type="button" aria-label={it.label} aria-pressed={on} title={`${it.label}${it.hint ? `\n${it.hint}` : ""}`}
              draggable onDragStart={(e) => { e.dataTransfer.setData("text/plain", x.type); e.dataTransfer.effectAllowed = "copy"; setTimeout(() => onPick(x)); }}
              onClick={() => onPick(on ? null : x)}
              className={`shrink-0 min-w-[68px] px-1 pt-1.5 pb-1 rounded-box border text-center cursor-grab ${on ? "border-accent bg-tint text-accent" : "border-line bg-bg text-ink hover:border-accent"}`}>
              <PartSymbol part={x} info={it} />
              <span className="block text-[11px] leading-4 font-semibold">{x.type}</span>
            </button>
          );
        })}
      </div>
      <p className="px-3 pb-2 min-h-[28px] text-xs text-mute flex items-center gap-2" aria-live="polite">
        {info ? (
          <>
            <span><b className="text-ink">{info.label}</b>. {info.hint ? `${info.hint}. ` : ""}Now press a marked place in a rung.</span>
            <button type="button" aria-label="Choose no component" className="ml-auto shrink-0 h-7 w-7 grid place-items-center rounded-box hover:bg-tint" onClick={() => onPick(null)}><FiX aria-hidden="true" /></button>
          </>
        ) : "Choose a component."}
      </p>
    </div>
  );
}
