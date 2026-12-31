// One contact, coil or function block of a rung.
import { useState } from "react";
import { FiArrowLeft, FiArrowRight } from "react-icons/fi";
import { Btn, Check, Dialog, Field, Note, Pick } from "../../ui";
import { CONTACTS, FORMULA_HINT, FUNCTIONS, KINDS, OUTPUTS, argsOf, contactFits, outputFits, placeText } from "../../lib/logic";
import { PartSymbol } from "./Symbol";

/** The kind of a new internal tag that fits here. */
const kindFor = (out, type) => (out ? ["TIMER", "COUNTER", "BIT", "NUMBER"] : ["BIT", "NUMBER"]).find((KIND) => (out ? outputFits : contactFits)(type, { KIND }));

/** item: null for a new one, then type comes from the toolbar. before, after: it can go one place to that side. full: no more tags. */
export default function ItemDialog({ out, type: first, item, tags, slaves, full, save, remove, before, after, move, onClose }) {
  const types = out ? OUTPUTS : CONTACTS;
  const fits = out ? outputFits : contactFits;
  const [x, setX] = useState(() => ({ TYPE: first || (out ? "COIL" : "NO"), TAG: "", ...Object.fromEntries(Object.entries(item || {}).map(([k, v]) => [k, typeof v === "number" ? String(v) : v])) }));
  const [fresh, setFresh] = useState(null); // the name of a new tag
  const [tried, setTried] = useState(false);
  const type = types[x.TYPE];
  const args = argsOf(out, x.TYPE);
  const list = tags.filter((t) => fits(x.TYPE, t));
  const tag = list.find((t) => t.NAME.toUpperCase() === x.TAG.toUpperCase());
  const name = fresh?.trim();
  const nameBad = fresh === null ? "" : !/^[A-Za-z][A-Za-z0-9_]{0,14}$/.test(name) ? "1 to 15 letters, digits and _, starting with a letter" : tags.some((t) => t.NAME.toUpperCase() === name.toUpperCase()) ? "This tag exists already" : "";
  const text = (a) => (x[a.name] ?? "").trim();
  const submit = (e) => {
    e.preventDefault();
    e.stopPropagation();
    setTried(true);
    if ((fresh === null ? !tag : nameBad) || args.some((a) => !a.optional && !text(a))) return;
    const number = (v) => (/^-?(\d+\.?\d*|\.\d+)$/.test(v) ? +v : v);
    save(
      { TYPE: x.TYPE, TAG: fresh === null ? tag.NAME : name, ...Object.fromEntries(args.filter(text).map((a) => [a.name, number(text(a))])), ...(type.yes && x[type.yes.name] && { [type.yes.name]: true }) },
      fresh === null ? undefined : { NAME: name, KIND: kindFor(out, x.TYPE) }
    );
    onClose();
  };
  const go = (by) => {
    move(by);
    onClose();
  };
  return (
    <Dialog wide={args.length > 3} title={`${item ? "Change" : "New"} ${out ? (type.box ? "function block" : "coil") : "contact"}`} onClose={onClose}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <Pick label={out ? "Instruction" : "Contact type"} value={x.TYPE} onChange={(TYPE) => { setX({ ...x, TYPE }); setFresh(null); }} options={Object.entries(types).map(([v, t]) => ({ value: v, label: t.label }))} />
        <div className="flex items-center gap-3"><PartSymbol part={{ kind: out ? "out" : "contact", type: x.TYPE }} info={type} /><p className="text-sm text-mute">{type.hint || "Passes power while the comparison is TRUE"}.</p></div>
        {fresh === null ? (
          <div className="flex flex-wrap items-end gap-2">
            <div className="flex-1 min-w-[200px]">
              <Pick
                label="Tag" value={tag?.NAME || ""} error={tried && !tag ? "Choose a tag" : ""} onChange={(TAG) => setX({ ...x, TAG })}
                options={list.map((t) => ({ value: t.NAME, label: [t.NAME, t.LABEL || KINDS[t.KIND].label, placeText(t, slaves)].filter(Boolean).join(", ") }))}
              />
            </div>
            {!full && <Btn kind="light" onClick={() => setFresh("")}>NEW INTERNAL TAG</Btn>}
          </div>
        ) : (
          <div className="flex flex-wrap items-end gap-2">
            <div className="flex-1 min-w-[200px]"><Field label={`New tag: ${KINDS[kindFor(out, x.TYPE)].label}`} value={fresh} maxLength={15} error={tried ? nameBad : ""} onChange={setFresh} /></div>
            <Btn kind="light" onClick={() => setFresh(null)}>USE A TAG OF THE LIST</Btn>
          </div>
        )}
        {!list.length && fresh === null && <Note kind="warn">No tag fits here yet. Make a new internal tag, or add a field input or output to the tag list.</Note>}
        {args.length > 0 && (
          <div className={args.length > 3 ? "grid sm:grid-cols-2 gap-4" : "space-y-4"}>
            {args.map((a) => (
              <Field key={a.name} label={a.label} unit={a.unit} value={x[a.name] ?? ""} maxLength={63} error={tried && !a.optional && !text(a) ? "This is needed" : ""}
                hint={a.hint || (a.optional ? `Default ${a.optional}` : args.length > 3 ? undefined : FORMULA_HINT)} onChange={(v) => setX({ ...x, [a.name]: v })} />
            ))}
          </div>
        )}
        {type.yes && <Check label={type.yes.label} value={!!x[type.yes.name]} onChange={(v) => setX({ ...x, [type.yes.name]: v })} />}
        {args.length > 0 && <p className="text-xs text-mute">Each parameter is a number, a tag or an expression with {FUNCTIONS}.</p>}
        <div className="flex flex-wrap justify-end gap-2">
          {item && <Btn kind="light" className="mr-auto !text-bad" onClick={() => { remove(); onClose(); }}>REMOVE</Btn>}
          {before && <Btn kind="light" className="!px-3" aria-label={out ? "Move up" : "Move to the left"} onClick={() => go(-1)}><FiArrowLeft className={out ? "rotate-90" : ""} /></Btn>}
          {after && <Btn kind="light" className="!px-3" aria-label={out ? "Move down" : "Move to the right"} onClick={() => go(1)}><FiArrowRight className={out ? "rotate-90" : ""} /></Btn>}
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit">USE</Btn>
        </div>
      </form>
    </Dialog>
  );
}
