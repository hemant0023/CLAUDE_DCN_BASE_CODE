// What goes into the PDF. parts: [{ id, label, make: () => [parts for reportPdf] }]
import { useState } from "react";
import { Btn, Check, Dialog, Field, Note, Pick, saveFile } from "../ui";
import { getSession } from "../lib/api";
import { useBranding } from "../lib/branding";
import { useDeviceClock } from "../lib/device";
import { dayText } from "./card";
import { readLook } from "./look";
import { PDF_COLUMNS_MAX, reportPdf } from "./reportPdf";

/** columns: [{ key, label }] when the person may choose. make gets the keys that were chosen.
 *  each: [{ title, name, parts }] when one PDF for each file is possible too. children: more to choose. */
export default function PdfDialog({ title: first, name, parts: together, columns = [], each = [], children, onClose }) {
  const brand = useBranding();
  const { clock } = useDeviceClock();
  const [title, setTitle] = useState(first);
  const [apart, setApart] = useState(false);
  const parts = apart ? each[0].parts : together;
  const [off, setOff] = useState([]);
  const [keys, setKeys] = useState(() => columns.slice(0, PDF_COLUMNS_MAX).map((c) => c.key));
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const full = keys.length >= PDF_COLUMNS_MAX;
  const make = async () => {
    setBusy(true);
    setError("");
    try {
      const user = getSession()?.user;
      const at = clock ? `on ${dayText(clock.slice(0, 10))} ${clock.slice(11, 19)}` : "while the clock was not set";
      const chosen = columns.filter((c) => keys.includes(c.key)).map((c) => c.key);
      const look = await readLook(brand);
      const made = look.user ? `Made by ${user?.USER_NAME || user?.USER_ID} ${at}` : `Made ${at}`;
      for (const file of apart ? each : [{ title, name, parts }]) {
        const blob = await reportPdf({ title: file.title, look, made, parts: file.parts.filter((p) => !off.includes(p.id)).flatMap((p) => p.make(chosen)) });
        saveFile(`${file.name.replace(/[^\p{L}\p{M}\p{N}_-]+/gu, "_")}.pdf`, blob);
        if (apart) await new Promise((go) => setTimeout(go, 400)); // a browser drops files that come all at once
      }
      onClose();
    } catch (e) {
      setError(e.message);
      setBusy(false);
    }
  };
  return (
    <Dialog title="Download as PDF" onClose={onClose} wide={columns.length > 8}>
      <div className="space-y-4">
        {each.length > 1 && (
          <Pick label="How many files" value={apart ? "EACH" : "ONE"} onChange={(v) => setApart(v === "EACH")} options={[{ value: "ONE", label: "One PDF for all" }, { value: "EACH", label: `${each.length} PDFs, one for each file` }]} hint={apart ? "The browser may ask if it may save several files" : undefined} />
        )}
        {children}
        {!apart && <Field label="Title" value={title} maxLength={120} onChange={setTitle} />}
        <div>
          <p className="text-sm font-medium mb-1">What is in it</p>
          <div className="grid sm:grid-cols-2 gap-x-4">
            {parts.map((p) => <Check key={p.id} label={p.label} value={!off.includes(p.id)} onChange={(on) => setOff(on ? off.filter((x) => x !== p.id) : [...off, p.id])} />)}
          </div>
        </div>
        {columns.length > 0 && !off.includes("TABLE") && (
          <div>
            <p className="text-sm font-medium mb-1">Columns of the table: {keys.length} of {columns.length}, up to {PDF_COLUMNS_MAX}</p>
            <div className="grid grid-cols-1 sm:grid-cols-2 md:grid-cols-3 gap-x-4 max-h-56 overflow-auto border border-line rounded-box px-3 py-1">
              {columns.map((c) => {
                const on = keys.includes(c.key);
                return <Check key={c.key} label={c.label} value={on} disabled={!on && full} onChange={(yes) => setKeys(yes ? [...keys, c.key] : keys.filter((k) => k !== c.key))} />;
              })}
            </div>
            <p className="text-xs text-mute mt-1">The widths, the size of the letters and the paper adjust themselves.</p>
          </div>
        )}
        {error && <Note kind="error">{error}</Note>}
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn busy={busy} disabled={parts.every((p) => off.includes(p.id)) || (columns.length > 0 && !keys.length)} onClick={make}>MAKE THE PDF</Btn>
        </div>
      </div>
    </Dialog>
  );
}
