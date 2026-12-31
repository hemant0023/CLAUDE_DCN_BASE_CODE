// Filters that are made from the columns of the open file: a period for times, limits for numbers, a choice for few texts.
import { useState } from "react";
import { FiX } from "react-icons/fi";
import { Field, Pick } from "../ui";
import { sentence } from "../lib/labels";
import { headText, numberText, summary, timeText } from "./table";

const inputOf = (ms) => new Date(ms).toISOString().slice(0, 16);

function One({ table, column: c, at, value = {}, onChange }) {
  const set = (more) => onChange({ ...value, ...more });
  if (c.type === "CHOICE") {
    return (
      <Pick
        label={headText(c)}
        value={value.is?.[0] || ""}
        onChange={(v) => onChange(v ? { is: [v] } : {})}
        options={[{ value: "", label: "All" }, ...c.choices.map((x) => ({ value: x, label: sentence(x) }))]}
      />
    );
  }
  if (c.type === "TEXT") return <Field label={headText(c)} type="search" hint="Shows rows that contain this text" value={value.has} onChange={(has) => set({ has })} />;
  const s = summary(table, at);
  if (!s) return <p className="text-sm text-mute">{headText(c)} has no values.</p>;
  const time = c.type === "TIME";
  const text = (v) => (time ? timeText(v) : numberText(v, c.digits));
  const limits = time ? { type: "datetime-local", min: inputOf(s.low.value), max: inputOf(s.high.value) } : { type: "number" };
  return (
    <fieldset className="min-w-0">
      <legend className="sr-only">{headText(c)}</legend>
      <div className={`grid items-end gap-2 ${time ? "grid-cols-1 min-[480px]:grid-cols-2" : "grid-cols-2"}`}>
        <Field label={time ? "From" : `${headText(c)} from`} {...limits} value={value.from} onChange={(from) => set({ from })} />
        <Field label="to" {...limits} value={value.to} onChange={(to) => set({ to })} />
      </div>
      <p className="text-xs text-mute mt-1">In the file: {text(s.low.value)} to {text(s.high.value)}</p>
    </fieldset>
  );
}

export default function Filters({ table, filters, onChange }) {
  const [added, setAdded] = useState([]);
  // Time and choices are always there, the others come when they are wanted.
  const always = (c) => c.type === "TIME" || (c.type === "CHOICE" && c.choices.length > 1);
  const useful = (c) => c.type !== "CHOICE" || c.choices.length > 1;
  const shown = table.columns.filter((c) => always(c) || added.includes(c.key));
  const more = table.columns.filter((c) => useful(c) && !shown.includes(c));
  const set = (key, value) => onChange({ ...filters, [key]: value });
  const remove = (key) => {
    setAdded(added.filter((k) => k !== key));
    set(key, undefined);
  };
  return (
    <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4 items-start">
      {shown.map((c) => (
        <div key={c.key} className={`flex items-start gap-1 ${c.type === "TIME" ? "sm:col-span-2" : ""}`}>
          <div className="flex-1 min-w-0">
            <One table={table} column={c} at={table.columns.indexOf(c)} value={filters[c.key]} onChange={(v) => set(c.key, v)} />
          </div>
          {!always(c) && (
            <button type="button" aria-label={`Remove the filter ${c.name}`} title="Remove this filter" onClick={() => remove(c.key)} className="mt-7 h-9 w-9 grid place-items-center rounded-box hover:bg-panel">
              <FiX />
            </button>
          )}
        </div>
      ))}
      {more.length > 0 && (
        <Pick label="Add a filter" value="" empty="Choose a column" onChange={(key) => setAdded([...added, key])} options={more.map((c) => ({ value: c.key, label: headText(c) }))} />
      )}
    </div>
  );
}
