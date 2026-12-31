// The runs of the PID controllers: a saved profile, or only a set point. One reading for all cards of a page.
import { createContext, useState } from "react";
import { useResource } from "./api";

/** { runs, at, reload }: at is the time of the last reading in ms, so the clocks go on between two readings. */
export const PidRunsContext = createContext({ runs: null, at: 0, reload: () => {} });

const ACTIVE = ["RUNNING", "PAUSED", "ENDING"];
export const isActive = (run) => !!run && ACTIVE.includes(run.STATE);
/** Only a run changes by itself. Often only until the output was started. */
const often = (d) => {
  const active = (d?.ITEMS || []).filter(isActive);
  if (!active.length) return 0;
  return active.some((x) => x.STATE === "RUNNING" && !x.STARTED) ? 2000 : 5000;
};

/** on: false leaves the reading out. */
export const usePidRuns = (on) => {
  const r = useResource(on ? "/pid/runs" : null, { poll: often });
  const [kept, setKept] = useState({ data: null, at: 0 });
  if (r.data !== kept.data) setKept({ data: r.data, at: new Date().getTime() });
  return { runs: r.data?.ITEMS || null, at: kept.at, reload: r.reload, r };
};

const two = (n) => String(n).padStart(2, "0");
/** 01:30:05 */
export const hms = (seconds) => {
  const s = Math.max(0, Math.floor(seconds || 0));
  return `${two(Math.floor(s / 3600))}:${two(Math.floor((s % 3600) / 60))}:${two(s % 60)}`;
};
/** Hours, minutes and seconds of a form, as minutes. */
export const minutesOf = (t) => ((+t.H || 0) * 3600 + (+t.M || 0) * 60 + (+t.S || 0)) / 60;
export const toTime = (minutes) => {
  const s = Math.round((+minutes || 0) * 60);
  return { H: String(Math.floor(s / 3600)), M: String(Math.floor((s % 3600) / 60)), S: String(s % 60) };
};
