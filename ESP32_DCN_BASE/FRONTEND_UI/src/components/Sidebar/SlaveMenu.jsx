// The slaves in the side menu, below Home and only while Home is open. A click on a name shows this slave alone and large. The ticks choose several for a grid.
import { useState } from "react";
import { Link, useSearchParams } from "react-router-dom";
import { alarmColor, isActive, worstAlarm } from "../../lib/alarmLook";
import { liveDevices } from "../../lib/live";

const STATE = { GOOD: "var(--good)", TROUBLE: "var(--warn)", LOST: "var(--bad)", WAITING: "var(--info)" };
const MANY = 10;
export const chosenOf = (query) => (query.get("slaves") || "").split(",").map(Number).filter((n) => n > 0);

export default function SlaveMenu({ onChoose }) {
  const [query, setQuery] = useSearchParams();
  const [find, setFind] = useState("");
  const all = liveDevices() || [];
  if (!all.length) return null;
  const one = Number(query.get("slave"));
  const ticked = chosenOf(query);
  const word = find.trim().toLowerCase();
  const list = all.filter((d) => !word || d.NAME.toLowerCase().includes(word));
  const tick = (n, on) => {
    const next = on ? [...ticked, n].sort((a, b) => a - b) : ticked.filter((x) => x !== n);
    setQuery(next.length ? { slaves: next.join(",") } : {});
  };
  return (
    <div className="ml-4 my-1 border-l border-line pl-1" data-slave-menu>
      <div className="flex items-center justify-between px-3 py-1 text-xs text-mute">
        <span className="font-semibold">Slaves</span>
        <Link to="/home" onClick={onChoose} className={`min-h-[28px] inline-flex items-center px-1 hover:underline ${!one && !ticked.length ? "font-semibold text-accent" : ""}`}>All</Link>
      </div>
      {all.length > MANY && <input type="search" aria-label="Find a slave" placeholder="Find" value={find} onChange={(e) => setFind(e.target.value)} className="mx-2 mb-1 h-9 w-[calc(100%-1rem)] px-2 text-sm rounded-box border border-line bg-bg text-ink" />}
      <ul>
        {list.map((d) => {
          const a = worstAlarm(d.ALARMS);
          const color = a && isActive(a) ? alarmColor(a) : STATE[d.STATE] || "var(--mute)";
          return (
            <li key={d.NUMBER} className={`flex items-center rounded-box ${one === d.NUMBER ? "bg-accent text-onaccent" : "text-ink hover:bg-tint"}`}>
              <Link to={`/home?slave=${d.NUMBER}`} onClick={onChoose} aria-current={one === d.NUMBER ? "page" : undefined} title={d.NAME} className="flex-1 min-w-0 flex items-center gap-2.5 pl-3 pr-1 min-h-[40px] text-sm">
                <span className="h-2.5 w-2.5 shrink-0 rounded-full border border-line" style={{ background: color }} />
                <span className="truncate">{d.NAME}</span>
              </Link>
              {all.length > 1 && (
                <label className="h-10 w-10 grid place-items-center shrink-0 cursor-pointer" title="Show in the grid">
                  <input type="checkbox" className="h-4 w-4 accent-accent" aria-label={`Show ${d.NAME} in the grid`} checked={ticked.includes(d.NUMBER)} onChange={(e) => tick(d.NUMBER, e.target.checked)} />
                </label>
              )}
            </li>
          );
        })}
      </ul>
    </div>
  );
}
