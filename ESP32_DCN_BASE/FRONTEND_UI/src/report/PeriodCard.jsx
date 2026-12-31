// How much of the chosen files is read, and how far the reading is. The files are read page after page, so it can be stopped at any time.
import { useEffect, useRef, useState } from "react";
import axios from "axios";
import { FiClock } from "react-icons/fi";
import { Btn, Card, Field, Note, Pick } from "../ui";
import { errorText } from "../lib/api";
import { OWN_TIMES, PERIODS, firstPeriod, firstTimes, readPeriod } from "./pages";
import { batchText, sizeText } from "./card";

const percent = (p) => (p.of ? Math.round((p.done / p.of) * 100) : 0);

const EACH_MOST = 8;
const isWrong = (x) => (!x.from && !x.to) || (x.from && x.to && x.from > x.to);

/** One line for each file: its slave, its batch, and its own from and to. */
const Times = ({ files, each, busy, onChange }) => (
  <div className="space-y-2" data-times>
    {files.map((f) => {
      const x = each?.[f.path];
      const set = (patch) => onChange({ ...each, [f.path]: { ...x, ...patch } });
      return (
        <fieldset key={f.path} disabled={busy || !x} className="grid grid-cols-1 sm:grid-cols-3 gap-x-3 gap-y-1 items-end border-t border-line pt-2">
          <legend className="sr-only">{f.slave}, {f.name}</legend>
          <div className="min-w-0 pb-2"><b className="block truncate">{f.slave}</b><span className="text-sm text-mute">Batch {batchText(f.batch)}{f.part > 1 ? `, part ${f.part}` : ""}</span></div>
          <Field label="From" type="datetime-local" value={x?.from || ""} max={x?.to || undefined} onChange={(from) => set({ from })} />
          <Field label="To" type="datetime-local" value={x?.to || ""} min={x?.from || undefined} onChange={(to) => set({ to })} />
        </fieldset>
      );
    })}
  </div>
);

/** ownTimes: each file can have its own time. files: what is read. button: its name. now: start at once. onRead(list, period) gets [{ file, table }]. onClose: only with a way back. */
export default function PeriodCard({ files, title, button, now, ownTimes, onRead, onClose }) {
  const [period, setPeriod] = useState(() => (ownTimes && files.length <= EACH_MOST ? { ...firstPeriod(files), kind: OWN_TIMES.value } : firstPeriod(files)));
  const [progress, setProgress] = useState(null);
  const [error, setError] = useState("");
  const stopper = useRef(null);
  const size = files.reduce((a, f) => a + f.size, 0);
  const own = period.kind === "OWN";
  const each = period.kind === OWN_TIMES.value;
  const wrong = each ? !period.each || files.some((f) => isWrong(period.each[f.path]) && (period.each[f.path].from || period.each[f.path].to)) : own && isWrong(period);
  const read = async () => {
    stopper.current?.abort();
    const mine = new AbortController();
    stopper.current = mine;
    setError("");
    setProgress({ done: 0, of: 0 });
    try {
      const list = (await readPeriod(files, period, { signal: mine.signal, onProgress: (done, of) => mine === stopper.current && setProgress({ done, of }) })).filter((x) => x.table.rows.length);
      if (mine.signal.aborted) return;
      if (list.length) onRead(list, period);
      else setError(period.kind === "ALL" ? "There are no rows yet." : "There are no rows in this period.");
    } catch (e) {
      if (axios.isCancel(e)) return;
      setError(errorText(e, "The file could not be read"));
    }
    if (mine === stopper.current) setProgress(null);
  };
  const cancel = () => {
    stopper.current?.abort();
    stopper.current = null;
    setProgress(null);
  };
  useEffect(() => {
    if (now) read();
    const first = new AbortController();
    if (each) {
      firstTimes(files, first.signal)
        .then((times) => setPeriod((p) => ({ ...p, each: times })))
        .catch((e) => !axios.isCancel(e) && setError(errorText(e, "The files could not be read")));
    }
    return () => {
      first.abort();
      stopper.current?.abort();
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);
  return (
    <Card title={title} Icon={FiClock} note={`${files.length > 1 ? `${files.length} files, ` : ""}${sizeText(size)} on the SD card. Only the chosen period is read.`} actions={onClose && <Btn kind="light" onClick={onClose}>BACK TO THE FILES</Btn>}>
      <div className="space-y-3" data-period>
        {error && <Note kind="warn">{error}</Note>}
        <div className="grid sm:grid-cols-2 lg:grid-cols-4 gap-3 items-start">
          <Pick label="Period" value={period.kind} disabled={!!progress} options={ownTimes && files.length <= EACH_MOST ? [OWN_TIMES, ...PERIODS] : PERIODS} onChange={(kind) => setPeriod({ ...period, kind })} />
          {own && <Field label="From" type="datetime-local" value={period.from} max={period.to || undefined} onChange={(from) => setPeriod({ ...period, from })} />}
          {own && <Field label="To" type="datetime-local" value={period.to} min={period.from || undefined} onChange={(to) => setPeriod({ ...period, to })} />}
          <div className="sm:pt-7">{progress ? <Btn kind="light" onClick={cancel}>CANCEL</Btn> : <Btn disabled={wrong} onClick={read}>{button}</Btn>}</div>
        </div>
        {each && <Times files={files} each={period.each} busy={!!progress} onChange={(x) => setPeriod({ ...period, each: x })} />}
        {progress && (
          <div>
            <div className="h-2.5 rounded-full bg-line overflow-hidden" role="progressbar" aria-label="Reading the SD card" aria-valuemin={0} aria-valuemax={100} aria-valuenow={percent(progress)}>
              <div className="h-full bg-accent fill-in" style={{ width: `${percent(progress)}%` }} />
            </div>
            <p className="text-sm text-mute mt-1 tabular-nums">{progress.of ? `${percent(progress)} %, ${sizeText(progress.done)} of ${sizeText(progress.of)}` : "Looking for the period in the files"}</p>
          </div>
        )}
      </div>
    </Card>
  );
}
