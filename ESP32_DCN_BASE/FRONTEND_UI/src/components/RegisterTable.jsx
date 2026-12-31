// The register list of an own Modbus device: one line for each value. It becomes a template of the device.
import { useState } from "react";
import { FiPlus, FiX } from "react-icons/fi";
import { Btn, Dialog, Note } from "../ui";
import { errorText } from "../lib/api";
import { ORDERS, TYPES } from "../lib/lists";

const EMPTY = { NAME: "", UNIT: "", FUNCTION: 3, HEX: false, ADDRESS: "", TYPE: "U16", WORD_ORDER: "ABCD", DECIMALS: 0, SCALE: "1", WRITE: false };
const FUNCTIONS = [[3, "3 Holding register"], [4, "4 Input register"], [1, "1 Coil"], [2, "2 Input bit"]];
const LONG = /32|64/;
const BOX = "w-full min-w-0 h-10 px-2 rounded-box border bg-bg text-ink text-sm";

const toRow = (p) => ({ ...EMPTY, ...p, HEX: false, ADDRESS: String(p.ADDRESS ?? ""), SCALE: String(p.SCALE ?? 1), DECIMALS: p.DECIMALS ?? 0, WORD_ORDER: p.WORD_ORDER || "ABCD" });
const addressOf = (r) => (r.HEX ? (/^(0x)?[0-9a-f]{1,4}$/i.test(r.ADDRESS) ? parseInt(r.ADDRESS, 16) : NaN) : /^\d{1,5}$/.test(r.ADDRESS) ? +r.ADDRESS : NaN);
const problem = (r, rows) => {
  if (!/^[A-Za-z0-9_-]{1,15}$/.test(r.NAME)) return "The name needs 1 to 15 letters, digits, _ or -";
  if (rows.filter((x) => x.NAME === r.NAME).length > 1) return "This name is used twice";
  if (!(addressOf(r) <= 65535)) return r.HEX ? "The address goes from 0000 to FFFF" : "The address goes from 0 to 65535";
  if (!r.SCALE || Number.isNaN(+r.SCALE)) return "The factor must be a number";
  if (+r.FUNCTION < 3 && r.TYPE !== "BOOL") return "A coil or an input bit has the type on or off";
  return "";
};
const canWrite = (r) => (+r.FUNCTION === 1 || +r.FUNCTION === 3) && r.BIT === undefined; // coils and holding registers
/** What the device takes. What this table does not show, such as limits for writing, stays as it was. */
const toPoint = ({ HEX, ADDRESS, SCALE, TYPE, WORD_ORDER, DECIMALS, UNIT, WRITE, ...rest }) => {
  const { SCALE: _, OFFSET, ...bit } = { SCALE, ...rest };
  const point = { ...(TYPE === "BOOL" ? bit : rest), UNIT, TYPE, ADDRESS: addressOf({ HEX, ADDRESS }), FUNCTION: +rest.FUNCTION };
  if (TYPE !== "BOOL") Object.assign(point, { SCALE: +SCALE, DECIMALS: +DECIMALS });
  if (LONG.test(TYPE)) point.WORD_ORDER = WORD_ORDER;
  if (WRITE && canWrite(rest)) point.WRITE = true;
  return point;
};

/** points: what is there already. save(points) may throw what the device answered. Lines with a formula are kept and not shown. */
export default function RegisterTable({ title, points = [], most = 64, yes = "SAVE", save, onClose }) {
  const formulas = points.filter((p) => p.FORMULA);
  const [rows, setRows] = useState(() => (points.length > formulas.length ? points.filter((p) => !p.FORMULA).map(toRow) : [EMPTY]));
  const [tried, setTried] = useState(false);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const set = (i, patch) => setRows(rows.map((r, k) => (k === i ? { ...r, ...patch } : r)));
  // 1 decimal mostly means that the device sends 10 times the value. A factor of the person's own stays.
  const decimals = (i, n) => {
    const r = rows[i];
    set(i, { DECIMALS: n, ...(+r.SCALE === +(10 ** -r.DECIMALS).toFixed(6) && { SCALE: String(+(10 ** -n).toFixed(6)) }) });
  };
  const submit = async (e) => {
    e.preventDefault();
    e.stopPropagation();
    setTried(true);
    if (rows.some((r) => problem(r, rows))) return;
    setBusy(true);
    setError("");
    try {
      await save([...rows.map(toPoint), ...formulas]);
      onClose();
    } catch (x) {
      setError(errorText(x));
      setBusy(false);
    }
  };
  const pick = (i, key, options, label, disabled) => (
    <select aria-label={`${label}, line ${i + 1}`} value={rows[i][key]} disabled={disabled} onChange={(e) => set(i, { [key]: e.target.value })} className={`${BOX} border-line disabled:opacity-40`}>
      {options.map(([v, text]) => <option key={v} value={v}>{text}</option>)}
    </select>
  );
  const input = (i, key, label, more = {}) => (
    <input aria-label={`${label}, line ${i + 1}`} value={rows[i][key]} onChange={(e) => set(i, { [key]: e.target.value })} className={`${BOX} border-line`} {...more} />
  );
  return (
    <Dialog wide="full" title={title} onClose={onClose}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <p className="text-sm text-mute">One line for each value, as in the register list of the maker. Addresses start with 0: 40001 in a manual is mostly 0 with function 3. Coils and holding registers can also be written, on Home.</p>
        <div className="stack overflow-auto border border-line rounded-card max-h-[56vh]">
          <table className="min-w-full text-sm">
            <thead className="bg-panel text-mute text-[13px] sticky top-0 z-10">
              <tr>{["", "Name", "Function", "Address as", "Address", "Decimals", "Factor", "Data type", "Word order", "Unit", "Use", ""].map((h, i) => <th key={i} className="px-2 py-2 font-semibold text-left whitespace-nowrap">{h}</th>)}</tr>
            </thead>
            <tbody>
              {rows.map((r, i) => {
                const bad = tried && problem(r, rows);
                const bit = r.TYPE === "BOOL";
                return (
                  <tr key={i} className={`border-t border-line align-top ${bad ? "bg-bad-soft" : ""}`}>
                    <td data-label="Line" className="px-2 py-3 text-mute tabular-nums">{i + 1}</td>
                    <td data-label="Name" className="px-1 py-2 min-w-[130px]">
                      {input(i, "NAME", "Name", { maxLength: 15, placeholder: "VOLTAGE" })}
                      {bad && <span className="block text-xs text-bad-ink mt-1">{bad}</span>}
                    </td>
                    <td data-label="Function" className="px-1 py-2 min-w-[150px]">
                      <select aria-label={`Function, line ${i + 1}`} value={r.FUNCTION} onChange={(e) => set(i, { FUNCTION: +e.target.value, ...(+e.target.value < 3 ? { TYPE: "BOOL" } : bit ? { TYPE: "U16" } : {}) })} className={`${BOX} border-line`}>
                        {FUNCTIONS.map(([v, t]) => <option key={v} value={v}>{t}</option>)}
                      </select>
                    </td>
                    <td data-label="Address as" className="px-1 py-2 min-w-[90px]">
                      <select
                        aria-label={`Address as, line ${i + 1}`} value={r.HEX ? "HEX" : "DEC"} className={`${BOX} border-line`}
                        onChange={(e) => {
                          const HEX = e.target.value === "HEX";
                          const n = addressOf(r);
                          set(i, { HEX, ADDRESS: Number.isNaN(n) ? "" : HEX ? n.toString(16).toUpperCase().padStart(4, "0") : String(n) });
                        }}
                      >
                        <option value="DEC">DEC</option>
                        <option value="HEX">HEX</option>
                      </select>
                    </td>
                    <td data-label="Address" className="px-1 py-2 min-w-[84px]">{input(i, "ADDRESS", "Address", { maxLength: 6, placeholder: r.HEX ? "0000" : "0" })}</td>
                    <td data-label="Decimals" className="px-1 py-2 min-w-[70px]">
                      <select aria-label={`Decimals, line ${i + 1}`} value={r.DECIMALS} disabled={bit} onChange={(e) => decimals(i, +e.target.value)} className={`${BOX} border-line disabled:opacity-40`}>
                        {[0, 1, 2, 3, 4, 5, 6].map((n) => <option key={n} value={n}>{n}</option>)}
                      </select>
                    </td>
                    <td data-label="Factor" className="px-1 py-2 min-w-[84px]">{input(i, "SCALE", "Factor", { inputMode: "decimal", disabled: bit })}</td>
                    <td data-label="Data type" className="px-1 py-2 min-w-[170px]">{pick(i, "TYPE", TYPES.filter((t) => r.FUNCTION > 2 || t.value === "BOOL").map((t) => [t.value, t.label]), "Data type")}</td>
                    <td data-label="Word order" className="px-1 py-2 min-w-[130px]">{pick(i, "WORD_ORDER", ORDERS.map((o) => [o.value, o.label]), "Word order", !LONG.test(r.TYPE))}</td>
                    <td data-label="Unit" className="px-1 py-2 min-w-[70px]">{input(i, "UNIT", "Unit", { maxLength: 9, placeholder: "V" })}</td>
                    <td data-label="Use" className="px-1 py-2 min-w-[130px]">
                      <select aria-label={`Use, line ${i + 1}`} value={r.WRITE && canWrite(r) ? "RW" : "R"} disabled={!canWrite(r)} onChange={(e) => set(i, { WRITE: e.target.value === "RW" })} className={`${BOX} border-line disabled:opacity-40`}>
                        <option value="R">Read</option>
                        <option value="RW">Read and write</option>
                      </select>
                    </td>
                    <td className="px-1 py-2">
                      <button type="button" aria-label={`Remove line ${i + 1}`} disabled={rows.length < 2} onClick={() => setRows(rows.filter((_, k) => k !== i))} className="h-10 w-10 grid place-items-center rounded-box border border-line text-bad enabled:hover:bg-bad-soft disabled:opacity-40"><FiX /></button>
                    </td>
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>
        {formulas.length > 0 && <Note>{formulas.length} calculated values of this template are kept. Change them on the page Templates.</Note>}
        {error && <Note kind="error">The device refused this: {error}</Note>}
        <div className="flex flex-wrap justify-between gap-2">
          <Btn kind="light" disabled={rows.length + formulas.length >= most} onClick={() => setRows([...rows, { ...EMPTY, ADDRESS: Number.isNaN(addressOf(rows.at(-1))) ? "" : String(addressOf(rows.at(-1)) + (LONG.test(rows.at(-1).TYPE) ? 2 : 1)) }])}><FiPlus /> ADD VALUE</Btn>
          <span className="flex gap-2">
            <Btn kind="light" onClick={onClose}>CANCEL</Btn>
            <Btn type="submit" busy={busy}>{yes}</Btn>
          </span>
        </div>
      </form>
    </Dialog>
  );
}
