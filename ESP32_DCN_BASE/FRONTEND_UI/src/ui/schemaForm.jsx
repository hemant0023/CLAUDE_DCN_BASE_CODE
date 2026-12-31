// A form made from a field list of the device (?SCHEMA=1), see lib/schema.js. Every settings page and every dialog uses it.
import { useEffect, useMemo, useState } from "react";
import { useBlocker } from "react-router-dom";
import { FiEye, FiEyeOff } from "react-icons/fi";
import { errorText, refusedField } from "../lib/api";
import { choiceText, labelOf } from "../lib/labels";
import { defaultText, isNumber, limitText, problemsOf } from "../lib/schema";
import { Btn, Check, Dialog, Field, Grid, Note, Pick } from "./index";

const isColour = (f) => /COLOUR$/.test(f.NAME);

const Secret = ({ f, label, hint, value, isSet, onChange, ...rest }) => {
  const [show, setShow] = useState(false);
  const remove = value === null;
  return (
    <div>
      <div className="relative">
        <Field
          {...rest}
          label={label}
          type={show ? "text" : "password"}
          value={remove ? "" : value}
          onChange={onChange}
          disabled={rest.disabled || remove}
          hint={hint}
          placeholder={isSet ? "Stored. Leave empty to keep it" : ""}
          autoComplete="new-password"
        />
        <button
          type="button"
          onClick={() => setShow(!show)}
          aria-label={show ? `Hide ${label}` : `Show ${label}`}
          className="absolute right-1 top-[26px] h-10 w-10 grid place-items-center text-mute rounded-box"
        >
          {show ? <FiEyeOff /> : <FiEye />}
        </button>
      </div>
      {isSet && !f.KEEP && <Check label="Delete the stored one" value={remove} disabled={rest.disabled} onChange={(on) => onChange(on ? null : "")} />}
    </div>
  );
};

const Input = ({ f, topic, value, isSet, error, disabled, onChange }) => {
  const label = `${f.LABEL || labelOf(topic, f.NAME)}${f.REQUIRED ? " *" : ""}`;
  const hint = [f.HINT, limitText(f), defaultText(f), f.RESTART && "Works after a restart"].filter(Boolean).join(". ");
  const shared = { label, hint, error, disabled, value, onChange };
  const options = f.OPTIONS || f.CHOICES?.map((c) => ({ value: c, label: choiceText(c) }));

  if (f.LIST) {
    const change = (i) => (x) => onChange(value.map((old, k) => (k === i ? x : old)));
    return (
      <fieldset className="min-w-0 sm:col-span-2 lg:col-span-3" disabled={disabled}>
        <legend className="text-sm font-medium text-ink mb-1">
          {label} {f.UNIT && <span className="text-mute font-normal">({f.UNIT})</span>}
        </legend>
        <div className={`grid gap-2 ${isNumber(f) ? "grid-cols-2 sm:grid-cols-4" : "sm:grid-cols-2 lg:grid-cols-4"}`}>
          {value.map((x, i) =>
            options ? (
              <Pick key={i} label={f.ITEM_LABEL?.(i) || `${i + 1}`} value={x} onChange={change(i)} options={options} disabled={disabled} />
            ) : (
              <Field key={i} label={f.ITEM_LABEL?.(i) || `${i + 1}`} type={isNumber(f) ? "number" : "text"} value={x} onChange={change(i)} disabled={disabled} />
            )
          )}
        </div>
        {error ? <p className="text-xs text-bad-ink mt-1">{error}</p> : <p className="text-xs text-mute mt-1">{hint}</p>}
      </fieldset>
    );
  }
  // A main switch, such as ENABLED or GSM_ENABLED, is a choice with the two words.
  if (f.TYPE === "BOOL" && /(^|_)ENABLED$/.test(f.NAME)) return <Pick {...shared} value={!!value} options={[{ value: true, label: "ENABLE" }, { value: false, label: "DISABLE" }]} />;
  if (f.TYPE === "BOOL") return <Check {...shared} />;
  if (options) return <Pick {...shared} unit={f.UNIT} options={options} />;
  if (f.SECRET) return <Secret f={f} {...shared} isSet={isSet} />;
  if (isColour(f)) {
    return (
      <div className="flex gap-2 items-start">
        <div className="flex-1 min-w-0"><Field {...shared} /></div>
        <input
          type="color"
          aria-label={`${label}, choose`}
          disabled={disabled}
          value={/^#[0-9a-f]{6}$/i.test(value) ? value : "#000000"}
          onChange={(e) => onChange(e.target.value.toUpperCase())}
          className="mt-6 h-11 w-14 rounded-box border border-line bg-bg p-1"
        />
      </div>
    );
  }
  return <Field {...shared} unit={f.UNIT} type={isNumber(f) ? "number" : "text"} />;
};

/**
 * The state of a form. `start` is what toForm made of the values of the device.
 * check() shows every problem and answers if the form can be sent. refuse(error) puts the device's reason beside its field.
 */
export const useSchemaForm = (fields, start) => {
  const [value, setValue] = useState(start);
  const [before, setBefore] = useState(start);
  const [tried, setTried] = useState(false);
  const [refused, setRefused] = useState({ field: "", text: "" });
  const problems = useMemo(() => problemsOf(fields, value), [fields, value]);
  const dirty = JSON.stringify(value) !== JSON.stringify(before);
  return {
    fields,
    value,
    before,
    problems,
    tried,
    refused,
    dirty,
    set: (name, x) => {
      setRefused({ field: "", text: "" });
      setValue((v) => ({ ...v, [name]: x }));
    },
    reset: (next) => {
      setValue(next);
      setBefore(next);
      setTried(false);
      setRefused({ field: "", text: "" });
    },
    check: () => {
      setTried(true);
      return !Object.keys(problems).length;
    },
    refuse: (e) => {
      const why = refusedField(e);
      const known = why && fields.some((f) => f.NAME === why.FIELD);
      setRefused(known ? { field: why.FIELD, text: why.REASON } : { field: "", text: errorText(e) });
    },
  };
};

/** topic: the address of the page, for the words. only: names in the wanted order. isSet(name): is this secret stored. */
export const SchemaFields = ({ form, topic = "", only, hidden = [], disabled, isSet = () => false, cols }) => {
  const [used, setUsed] = useState({});
  const list = only ? only.map((n) => form.fields.find((f) => f.NAME === n)).filter(Boolean) : form.fields;
  return (
    <Grid cols={cols}>
      {list.filter((f) => !hidden.includes(f.NAME)).map((f) => (
        <Input
          key={f.NAME}
          f={f}
          topic={topic}
          value={form.value[f.NAME]}
          isSet={isSet(f.NAME)}
          disabled={disabled || f.DISABLED}
          error={(form.refused.field === f.NAME && form.refused.text) || ((form.tried || used[f.NAME]) && form.problems[f.NAME]) || ""}
          onChange={(x) => {
            setUsed((u) => ({ ...u, [f.NAME]: true }));
            form.set(f.NAME, x);
          }}
        />
      ))}
    </Grid>
  );
};

export const FormProblem = ({ form }) => {
  if (form.refused.field) return <Note kind="error">The device refused a value, see the marked field.</Note>;
  if (form.refused.text) return <Note kind="error">The device refused this: {form.refused.text}</Note>;
  if (form.tried && Object.keys(form.problems).length) return <Note kind="error">Correct the marked fields first.</Note>;
  return null;
};

/** Asks before a page with unsaved changes is left, also when the browser window is closed. */
export const LeaveGuard = ({ when }) => {
  const blocker = useBlocker(({ currentLocation: a, nextLocation: b }) => when && a.pathname !== b.pathname);
  useEffect(() => {
    if (!when) return undefined;
    const ask = (e) => {
      e.preventDefault();
      e.returnValue = "";
    };
    window.addEventListener("beforeunload", ask);
    return () => window.removeEventListener("beforeunload", ask);
  }, [when]);
  if (blocker.state !== "blocked") return null;
  return (
    <Dialog title="Leave without saving?" onClose={() => blocker.reset()}>
      <p className="text-sm mb-5">Your changes on this page are not saved yet.</p>
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => blocker.reset()}>STAY HERE</Btn>
        <Btn kind="red" onClick={() => blocker.proceed()}>LEAVE</Btn>
      </div>
    </Dialog>
  );
};
