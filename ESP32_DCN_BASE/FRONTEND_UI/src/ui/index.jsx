// Shared building blocks in the look of V16. Colours are the names in tailwind.config.js.
import { createPortal } from "react-dom";
import { useEffect, useId, useRef, useState } from "react";
import { FiCpu } from "react-icons/fi";
import { MdCheckCircle, MdError, MdHourglassEmpty, MdInfo, MdRefresh, MdWarning, MdRemoveCircle } from "react-icons/md";
import { usePages } from "../lib/pagesContext";
import { useTheme } from "../lib/theme";
import { useBranding } from "../lib/branding";

/** The logo of the branding settings, or a neutral sign while there is none. */
export const Logo = ({ className = "" }) => {
  const { logo, logoDark, COMPANY_NAME, PRODUCT_NAME } = useBranding();
  const picture = useTheme() === "dark" ? logoDark : logo;
  const name = COMPANY_NAME || PRODUCT_NAME || "Device";
  if (picture) return <img src={picture} alt={name} className={`w-auto max-w-[180px] object-contain ${className}`} />;
  return (
    <span role="img" aria-label={name} className={`grid place-items-center aspect-square rounded-box bg-accent text-onaccent ${className}`}>
      <FiCpu className="h-1/2 w-1/2" />
    </span>
  );
};

/** wide: for pages with many tiles, they use the whole width of a large screen. */
/** quiet: the title is only for screen readers, and there is no icon. */
export const Page = ({ title, note, actions, wide, quiet, children }) => {
  const Icon = usePages().here?.Icon;
  return (
    <div className={`${wide ? "max-w-[2200px]" : "max-w-[1320px]"} mx-auto space-y-4 page-in`}>
      <div className={`flex flex-wrap items-center gap-3 ${quiet ? "justify-end" : "justify-between"}`}>
        {quiet && <h1 className="sr-only">{title}</h1>}
        <div className={quiet ? "hidden" : "flex items-center gap-3 min-w-0"}>
          {Icon && (
            <span className="hidden sm:grid h-11 w-11 shrink-0 place-items-center rounded-card bg-tint text-accent">
              <Icon size={22} />
            </span>
          )}
          <div className="min-w-0">
            {!quiet && <h1 className="text-2xl sm:text-[28px] leading-tight font-semibold text-ink">{title}</h1>}
            {note && <p className="text-sm text-mute">{note}</p>}
          </div>
        </div>
        {actions && <div className="flex flex-wrap items-center gap-2">{actions}</div>}
      </div>
      {children}
    </div>
  );
};

/** A small tile with an icon, to find a block by its picture. */
const IconTile = ({ Icon }) => (
  <span className="grid h-9 w-9 shrink-0 place-items-center rounded-box bg-tint text-accent">
    <Icon size={18} aria-hidden="true" />
  </span>
);

export const Card = ({ title, Icon, note, actions, children, className = "", style }) => (
  <section style={style} className={`bg-bg border border-line rounded-card p-4 min-w-0 ${className}`}>
    {(title || actions) && (
      <div className="flex flex-wrap items-start justify-between gap-2 mb-4">
        <div className="flex items-center gap-3 min-w-0">
          {Icon && <IconTile Icon={Icon} />}
          <div className="min-w-0">
            <h2 className="text-[17px] font-semibold text-ink">{title}</h2>
            {note && <p className="text-sm text-mute">{note}</p>}
          </div>
        </div>
        {actions && <div className="flex flex-wrap items-center gap-2">{actions}</div>}
      </div>
    )}
    {children}
  </section>
);

const KINDS = {
  dark: "bg-accent text-onaccent hover:opacity-90",
  light: "bg-bg text-ink border border-line hover:bg-panel hover:border-mute",
  red: "bg-bad text-bg hover:opacity-90",
};
export const Btn = ({ kind = "dark", busy, disabled, children, className = "", ...p }) => (
  <button
    type="button"
    disabled={disabled || busy}
    className={`px-4 py-2 min-h-[40px] rounded-box font-semibold text-sm inline-flex items-center justify-center gap-2 transition disabled:opacity-50 disabled:cursor-not-allowed ${KINDS[kind]} ${className}`}
    {...p}
  >
    {busy && <Spin small />}
    {children}
  </button>
);
export const Spin = ({ small }) => (
  <span
    className={`inline-block rounded-full border-2 border-current border-t-transparent animate-spin ${small ? "h-4 w-4" : "h-8 w-8"}`}
    role="status"
    aria-label="Loading"
  />
);
export const Refresh = ({ onClick, busy }) => (
  <Btn kind="light" onClick={() => onClick()} busy={busy}>
    {!busy && <MdRefresh size={18} />} REFRESH
  </Btn>
);
export const Loading = ({ text = "Loading" }) => (
  <div className="flex items-center justify-center gap-3 py-10 text-mute">
    <Spin /> {text}
  </div>
);

const NOTES = {
  info: ["bg-info-soft border-info text-info-ink", MdInfo],
  warn: ["bg-warn-soft border-warn text-warn-ink", MdWarning],
  error: ["bg-bad-soft border-bad text-bad-ink", MdError],
  good: ["bg-good-soft border-good text-good-ink", MdCheckCircle],
};
export const Note = ({ kind = "info", children, action }) => {
  const [look, Icon] = NOTES[kind];
  return (
    <div className={`flex items-start gap-2 border rounded-box px-3 py-2 text-sm ${look}`} role={kind === "error" ? "alert" : undefined}>
      <Icon size={18} className="shrink-0 mt-0.5" />
      <div className="flex-1 min-w-0">{children}</div>
      {action}
    </div>
  );
};
export const Missing = ({ what, children }) => (
  <Note kind="warn">
    <b>The firmware on this device does not provide {what} yet.</b> {children}
  </Note>
);
/** Loading, missing or failed. Shows nothing once there is data. */
export const ResourceState = ({ r, what, children }) => {
  if (r.reason) return <Note kind="warn">{r.reason}</Note>;
  if (r.missing) return <Missing what={what}>{children}</Missing>;
  if (r.error)
    return (
      <Note kind="error" action={<Btn kind="light" onClick={r.reload}>TRY AGAIN</Btn>}>
        Could not load {what}: {r.error}
      </Note>
    );
  if (r.loading && !r.data) return <Loading />;
  return null;
};

const BADGES = {
  good: ["bg-good-soft text-good-ink", MdCheckCircle],
  warn: ["bg-warn-soft text-warn-ink", MdWarning],
  bad: ["bg-bad-soft text-bad-ink", MdError],
  wait: ["bg-info-soft text-info-ink", MdHourglassEmpty],
  off: ["bg-panel text-ink", MdRemoveCircle],
};
export const Badge = ({ kind = "off", children }) => {
  const [look, Icon] = BADGES[kind];
  return (
    <span className={`inline-flex items-center gap-1 px-2 py-0.5 rounded text-xs font-semibold whitespace-nowrap ${look}`}>
      <Icon size={14} /> {children}
    </span>
  );
};

export const BOX =
  "w-full border border-line px-3 py-2 min-h-[44px] rounded-box text-base bg-bg text-ink focus-visible:outline focus-visible:outline-2 focus-visible:outline-offset-0 focus-visible:outline-accent disabled:bg-panel disabled:text-mute disabled:cursor-not-allowed";
export const Labelled = ({ id, label, unit, hint, error, children }) => (
  <div className="min-w-0">
    <label htmlFor={id} className="block text-sm font-medium text-ink mb-1">
      {label}
      {unit && <span className="text-mute font-normal"> ({unit})</span>}
    </label>
    {children}
    {error ? <p className="text-xs text-bad-ink mt-1">{error}</p> : hint && <p className="text-xs text-mute mt-1">{hint}</p>}
  </div>
);
export const Field = ({ label, unit, hint, error, value, onChange, type = "text", ...p }) => {
  const id = useId();
  return (
    <Labelled {...{ id, label, unit, hint, error }}>
      <input
        id={id}
        type={type === "number" ? "text" : type}
        inputMode={type === "number" ? "decimal" : undefined}
        value={value ?? ""}
        className={`${BOX} ${error ? "border-bad" : ""}`}
        onChange={(e) => {
          const v = e.target.value;
          if (type === "number" && !/^-?\d*\.?\d*$/.test(v)) return;
          onChange(v);
        }}
        {...p}
      />
    </Labelled>
  );
};
export const Pick = ({ label, unit, hint, error, value, onChange, options, empty, ...p }) => {
  const id = useId();
  const list = options.map((o) => (typeof o === "object" ? o : { value: o, label: String(o) }));
  const known = list.some((o) => String(o.value) === String(value));
  return (
    <Labelled {...{ id, label, unit, hint, error }}>
      <select
        id={id}
        value={known ? value : ""}
        className={BOX}
        onChange={(e) => {
          const hit = list.find((o) => String(o.value) === e.target.value);
          if (hit) onChange(hit.value);
        }}
        {...p}
      >
        {!known && <option value="">{empty || (value ? `${value} (not in list)` : "Select")}</option>}
        {list.map((o) => (
          <option key={o.value} value={o.value} disabled={o.disabled}>
            {o.label}
          </option>
        ))}
      </select>
    </Labelled>
  );
};
export const Check = ({ label, hint, error, value, onChange, disabled }) => (
  <label className={`flex items-start gap-2 text-sm text-ink py-1 ${disabled ? "opacity-60" : "cursor-pointer"}`}>
    <input
      type="checkbox"
      className="h-5 w-5 accent-accent shrink-0"
      checked={!!value}
      disabled={disabled}
      onChange={(e) => onChange(e.target.checked)}
    />
    <span>
      {label}
      {error
        ? <span className="block text-xs text-bad-ink">{error}</span>
        : hint && <span className="block text-xs text-mute">{hint}</span>}
    </span>
  </label>
);
export const Grid = ({ children, cols = "sm:grid-cols-2 lg:grid-cols-3" }) => (
  <div className={`grid grid-cols-1 ${cols} gap-4 items-start`}>
    {children}
  </div>
);
export const Group = ({ title, Icon, children }) => (
  <fieldset className="border-t border-line pt-3 min-w-0">
    <legend className="text-sm font-semibold text-ink pr-3">
      <span className="inline-flex items-center gap-2">{Icon && <Icon className="text-accent" aria-hidden="true" />}{title}</span>
    </legend>
    {children}
  </fieldset>
);
export const Facts = ({ rows }) => (
  <dl className="grid grid-cols-[repeat(auto-fill,minmax(min(190px,45%),1fr))] gap-x-6 gap-y-3 text-sm">
    {rows.map(([k, v]) => (
      <div key={k} className="min-w-0">
        <dt className="text-mute text-xs">{k}</dt>
        <dd className="text-ink font-medium break-words">{v === null || v === undefined || v === "" ? "Not known" : v}</dd>
      </div>
    ))}
  </dl>
);
export const Tabs = ({ tabs, value, onChange }) => (
  <div role="tablist" className="flex gap-1 overflow-x-auto border-b border-line">
    {tabs.map((t) => {
      const { id, label, Icon, flag } = typeof t === "string" ? { id: t, label: t } : t;
      const on = id === value;
      return (
        <button
          key={id}
          type="button"
          role="tab"
          aria-selected={on}
          onClick={() => onChange(id)}
          className={`inline-flex items-center gap-2 px-3 py-2 min-h-[40px] text-sm whitespace-nowrap border-b-2 font-semibold ${on ? "border-accent text-accent" : "border-transparent text-mute hover:text-ink"}`}
        >
          {Icon && <Icon aria-hidden="true" />}
          {label}
          {flag ? <span className="text-xs px-1.5 rounded bg-bad-soft text-bad-ink">{flag}</span> : null}
        </button>
      );
    })}
  </div>
);

export const Table = ({ head, rows, empty = "Nothing to show", right = [], max = "" }) => (
  <div className={`stack overflow-auto border border-line rounded-card ${max}`}>
    <table className="min-w-full text-sm">
      <thead className="bg-panel text-mute text-[13px] sticky top-0 z-10">
        <tr>
          {head.map((h, i) => (
            <th key={i} className={`px-3 py-2 font-semibold whitespace-nowrap ${right.includes(i) ? "text-right" : "text-left"}`}>
              {h}
            </th>
          ))}
        </tr>
      </thead>
      <tbody>
        {rows.map((r, i) => (
          <tr key={i} className="border-t border-line hover:bg-panel">
            {r.map((c, j) => (
              <td
                key={j}
                data-label={typeof head[j] === "string" ? head[j] : ""}
                className={`px-3 py-2 align-top ${right.includes(j) ? "text-right tabular-nums whitespace-nowrap" : ""}`}
              >
                {c}
              </td>
            ))}
          </tr>
        ))}
        {!rows.length && (
          <tr>
            <td colSpan={head.length} className="px-3 py-6 text-center text-mute">
              {empty}
            </td>
          </tr>
        )}
      </tbody>
    </table>
  </div>
);
export const Dialog = ({ title, onClose, children, wide }) => {
  const box = useRef(null);
  const close = useRef(onClose);
  close.current = onClose;
  useEffect(() => {
    const back = document.activeElement;
    box.current?.focus();
    const key = (e) => e.key === "Escape" && close.current();
    window.addEventListener("keydown", key);
    return () => {
      window.removeEventListener("keydown", key);
      back?.focus?.();
    };
  }, []);
  // Beside the page and not inside it, because a window with a form can be opened from a form.
  return createPortal(
    <div
      className="fixed inset-0 z-[60] bg-black/50 flex items-center justify-center p-3"
      onMouseDown={(e) => e.target === e.currentTarget && onClose()}
    >
      <div
        ref={box}
        tabIndex={-1}
        role="dialog"
        aria-modal="true"
        aria-label={title}
        className={`bg-bg text-ink border border-line rounded-xl shadow-2xl w-full max-h-[92vh] overflow-auto p-5 outline-none page-in ${wide === "full" ? "max-w-[1280px]" : wide ? "max-w-3xl" : "max-w-md"}`}
      >
        <div className="flex justify-between items-start gap-3 mb-3">
          <h2 className="text-lg font-semibold text-ink">{title}</h2>
          <button type="button" aria-label="Close" onClick={onClose} className="h-9 w-9 rounded hover:bg-panel text-xl leading-none">
            ×
          </button>
        </div>
        {children}
      </div>
    </div>,
    document.body
  );
};
/** const [dialog, ask] = useConfirm(); ask({title, text, yes, danger, run}) */
export const useConfirm = () => {
  const [ask, setAsk] = useState(null);
  const view = ask && (
    <Dialog title={ask.title} onClose={() => setAsk(null)}>
      <p className="text-sm text-ink mb-5">{ask.text}</p>
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => setAsk(null)}>
          CANCEL
        </Btn>
        <Btn
          kind={ask.danger ? "red" : "dark"}
          onClick={() => {
            setAsk(null);
            ask.run();
          }}
        >
          {ask.yes}
        </Btn>
      </div>
    </Dialog>
  );
  return [view, setAsk];
};

export const num = (x, digits = 0) =>
  x === null || x === undefined || x === "" || !Number.isFinite(+x)
    ? "Not known"
    : Number(x).toLocaleString("en-IN", { minimumFractionDigits: digits, maximumFractionDigits: digits });
export const when = (ms) => {
  if (!ms) return "";
  const d = new Date(ms);
  const p = (n) => String(n).padStart(2, "0");
  return `${p(d.getDate())}/${p(d.getMonth() + 1)}/${d.getFullYear()} ${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}`;
};
export const saveFile = (name, content, type = "text/csv") => {
  const url = URL.createObjectURL(content instanceof Blob ? content : new Blob([content], { type }));
  const a = document.createElement("a");
  a.href = url;
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 5000);
};
/** Cells that start like a formula are quoted so a spreadsheet does not run them. */
export const toCsv = (rows) =>
  rows
    .map((r) =>
      r
        .map((c) => {
          let s = String(c ?? "");
          if (/^[=+@\t]|^-(?!\d)/.test(s)) s = `'${s}`;
          return /[",\n]/.test(s) ? `"${s.replaceAll('"', '""')}"` : s;
        })
        .join(",")
    )
    .join("\r\n");
