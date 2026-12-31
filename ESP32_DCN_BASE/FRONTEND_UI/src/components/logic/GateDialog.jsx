// A gate or an arithmetic block of the toolbar: choose its inputs. A gate becomes contacts, a calculation a MOVE block.
import { useState } from "react";
import { FiPlus } from "react-icons/fi";
import { Btn, Dialog, Field, Note, Pick } from "../../ui";
import { FORMULA_HINT, contactFits, mathText, outputFits, partOf, placeText } from "../../lib/logic";
import { PartSymbol } from "./Symbol";

const MOST = 8; // inputs of a gate

export default function GateDialog({ part, tags, slaves, save, onClose }) {
  const info = partOf(part);
  const gate = part.kind === "gate";
  const [ins, setIns] = useState(info.one ? [""] : ["", ""]);
  const [to, setTo] = useState("");
  const [tried, setTried] = useState(false);
  const name = (i) => `Input ${info.one ? "" : i + 1}`.trim();
  const put = (i, v) => setIns(ins.map((x, k) => (k === i ? v : x)));
  const listed = (list) => list.map((t) => ({ value: t.NAME, label: [t.NAME, t.LABEL, placeText(t, slaves)].filter(Boolean).join(", ") }));
  const signals = tags.filter((t) => contactFits("NO", t));
  const targets = tags.filter((t) => outputFits("MOVE", t));
  const submit = (e) => {
    e.preventDefault();
    e.stopPropagation();
    setTried(true);
    if (ins.some((x) => !x.trim()) || (!gate && !to)) return;
    save(gate ? info.make(ins) : { TYPE: "MOVE", TAG: to, VALUE: mathText(part.type, ins.map((x) => x.trim())) });
    onClose();
  };
  return (
    <Dialog title={gate ? `${info.label} gate` : info.label} onClose={onClose}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <div className="flex items-center gap-3 text-ink"><PartSymbol part={part} info={info} /><p className="text-sm text-mute">{info.hint ? `${info.hint}.` : "Works while the rung has power."}</p></div>
        {ins.map((x, i) => gate
          ? <Pick key={i} label={name(i)} value={x} options={listed(signals)} error={tried && !x ? "Choose a tag" : ""} onChange={(v) => put(i, v)} />
          : <Field key={i} label={name(i)} value={x} maxLength={24} hint={i ? undefined : FORMULA_HINT} error={tried && !x.trim() ? "This is needed" : ""} onChange={(v) => put(i, v)} />)}
        {gate && !info.one && !info.two && ins.length < MOST && <Btn kind="light" onClick={() => setIns([...ins, ""])}><FiPlus /> ADD INPUT</Btn>}
        {!gate && <Pick label="Result to tag" value={to} options={listed(targets)} error={tried && !to ? "Choose a tag" : ""} onChange={setTo} />}
        {!(gate ? signals : targets).length && <Note kind="warn">No tag fits here yet. Add one to the tag list first.</Note>}
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit">USE</Btn>
        </div>
      </form>
    </Dialog>
  );
}
