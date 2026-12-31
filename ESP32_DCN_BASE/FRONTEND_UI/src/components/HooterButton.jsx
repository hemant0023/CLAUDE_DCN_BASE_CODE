// The hooter: its present state, and the feedback button that switches it off. The alarms stay until the values are good again.
import { useState } from "react";
import { FiBell, FiBellOff } from "react-icons/fi";
import { may, sendNow } from "../lib/api";
import { isActive } from "../lib/alarmLook";

export default function HooterButton({ hooter, devices, onDone }) {
  const [busy, setBusy] = useState(false);
  if (!hooter) return null;
  const waiting = devices.reduce((n, d) => n + (d.ALARMS || []).filter((a) => isActive(a) && !a.SILENT).length, 0);
  const fault = hooter.PIN > 0 && hooter.WANTED && !hooter.ON;
  const text = hooter.ON ? "HOOTER ON" : "HOOTER OFF";
  const note = fault ? "Its output does not answer" : !hooter.PIN ? "No output is set" : waiting ? `${waiting} new ${waiting === 1 ? "alarm" : "alarms"}` : "No new alarm";
  const Icon = hooter.ON ? FiBell : FiBellOff;
  const press = async () => {
    setBusy(true);
    if (await sendNow("POST", "/devices/alarm", {}, "Hooter off, the alarms are acknowledged")) onDone?.();
    setBusy(false);
  };
  return (
    <button
      type="button" onClick={press} disabled={busy || !waiting || !may("DEVICES", "CONTROL")} data-hooter={hooter.ON ? "ON" : "OFF"}
      aria-label={`${text}. ${note}. Press to switch the hooter off`} title="Hooter feedback: switches the hooter off and acknowledges the alarms"
      className={`inline-flex items-center gap-3 rounded-card border-2 px-4 py-2 min-h-[52px] text-left disabled:cursor-default ${hooter.ON ? "bg-bad text-bg border-bad" : waiting || fault ? "bg-warn-soft text-warn-ink border-warn" : "bg-bg text-ink border-line"}`}
    >
      <Icon size={22} className={`shrink-0 ${hooter.ON ? "ring-now" : ""}`} aria-hidden="true" />
      <span className="leading-tight">
        <span className="block font-bold text-sm">{text}</span>
        <span className="block text-xs">{waiting && may("DEVICES", "CONTROL") ? `${note}, press for feedback` : note}</span>
      </span>
    </button>
  );
}
