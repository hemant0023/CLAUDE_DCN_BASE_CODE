// Draws one rung of a ladder diagram: contacts from the left rail, coils and function blocks to the right one. With power it shows the
// power flow. Every element has a height that is known before it is drawn, so the wires meet without measuring.
import { useState } from "react";
import { FiPlus } from "react-icons/fi";
import { CONTACTS, KINDS, MATH, OUTPUTS, mathOf, placeText, powerOf, valueText } from "../../lib/logic";
import Symbol from "./Symbol";

const HIGH = 76; // of a contact or a coil
const WIRE = 36; // from the top of an element to its wire
const PIN = 18; // of one line on a function block
const colour = (on) => (on === undefined ? "bg-ink" : on ? "bg-good" : "bg-line");
const Line = ({ on, className = "left-0 right-0" }) => <span aria-hidden="true" className={`absolute h-[3px] ${colour(on)} ${className}`} style={{ top: WIRE - 1 }} />;
/** The wire that joins parallel branches. high: from the first wire to the last one. */
const Down = ({ high, on, side }) => high > 0 && <span aria-hidden="true" className={`absolute w-[3px] z-[1] ${colour(on)} ${side}`} style={{ top: WIRE - 1, height: high + 3 }} />;
const Wire = ({ on, className = "w-3" }) => <span className={`relative shrink-0 ${className}`} style={{ height: HIGH }}><Line on={on} /></span>;
const isNumber = (v) => /^-?[\d.]+$/.test(v);

/** The lines of a function block below its first one: [pin, value]. */
const pinsOf = (item) => {
  const type = OUTPUTS[item.TYPE];
  const math = item.TYPE === "MOVE" && mathOf(String(item.VALUE));
  const list = math ? math.in.map((v, i) => [`IN${i + 1}`, v]) : type.args.filter((a) => item[a.name] !== undefined).map((a) => [a.pin || a.name, `${item[a.name]}${a.unit && isNumber(item[a.name]) ? ` ${a.unit}` : ""}`]);
  return { title: math ? math.type : type.sign, list: [...list, ...(item.DIRECT ? [["ACT", "Direct"]] : [])] };
};
export const heightOf = (item) => (OUTPUTS[item.TYPE]?.box ? Math.max(HIGH, WIRE + 14 + PIN * (pinsOf(item).list.length + 1) + 6) : HIGH);

const Frame = ({ onClick, what, place, high, className, children }) => {
  const Box = onClick ? "button" : "div";
  return (
    <Box
      {...(onClick && { type: "button", onClick, "aria-label": `Change ${what}` })} title={`${what}${place ? `\n${place}` : ""}`}
      className={`relative shrink-0 ${className} ${onClick ? "rounded-box hover:bg-tint focus-visible:bg-tint" : ""}`} style={{ height: high }}
    >
      {children}
    </Box>
  );
};

const Block = ({ item, tag, now, place, what, before, on, onClick }) => {
  const { title, list } = pinsOf(item);
  const type = OUTPUTS[item.TYPE];
  const value = now && tag ? valueText(tag, now) : "";
  const Row = ({ pin, children }) => <span className="flex justify-between gap-3 leading-[18px]"><span className="text-mute">{pin}</span><span className="truncate text-ink">{children}</span></span>;
  return (
    <Frame onClick={onClick} what={what} place={place} high={heightOf(item)} className="w-[184px] px-3 text-xs">
      <span className={`block truncate text-center font-semibold leading-[17px] ${tag ? "text-ink" : "text-bad"}`}>{item.TAG}</span>
      <Line on={before} className="left-0 w-3" />
      <Line on={before} className="right-0 w-3" />
      <span className={`block rounded-[3px] border-2 px-1.5 pt-[6px] pb-1.5 text-left ${on === undefined ? "border-ink" : on ? "border-good bg-good-soft" : "border-mute"} ${on ? "" : "bg-bg"}`}>
        <span className="flex justify-between leading-[18px]"><span className="text-mute">{type.in}</span><b className="text-[13px] text-ink">{title}</b><span className="text-mute">{type.now || ["SR", "RS"].includes(item.TYPE) ? "Q" : "ENO"}</span></span>
        {list.map(([pin, v]) => <Row key={pin} pin={pin}>{v}</Row>)}
        <Row pin={type.now || "OUT"}>{value ? <b>{now?.BLOCKED ? "Interlocked" : value}</b> : place}</Row>
      </span>
    </Frame>
  );
};

/** One contact, coil or function block. onClick: it can be changed. */
const Item = ({ item, out, tags, live, slaves, before, after, on, onClick }) => {
  const type = (out ? OUTPUTS : CONTACTS)[item.TYPE];
  const tag = tags.find((t) => t.NAME.toUpperCase() === item.TAG.toUpperCase());
  const now = live?.[tag?.NAME];
  const place = tag ? placeText(tag, slaves) : "Tag is missing";
  const below = !out && type.value ? `${type.sign} ${item.VALUE}` : "";
  const math = out && item.TYPE === "MOVE" && mathOf(String(item.VALUE));
  const what = `${item.TAG}${tag?.LABEL ? `, ${tag.LABEL}` : ""}: ${math ? MATH[math.type].label : type.label}${below ? ` ${below}` : ""}`;
  if (type.box) return <Block {...{ item, tag, now, place, what, before, on, onClick }} />;
  const value = now && tag && KINDS[tag.KIND].value ? valueText(tag, now) : "";
  const blocked = out && now?.BLOCKED;
  return (
    <Frame onClick={onClick} what={what} place={place} high={HIGH} className="min-w-[104px] max-w-[190px] px-1 flex flex-col items-center text-center text-xs">
      <span className={`w-full truncate font-semibold leading-[21px] ${tag ? "text-ink" : "text-bad"}`}>{item.TAG}</span>
      <Line on={before} className="left-0 w-1/2" />
      <Line on={after} className="right-0 w-1/2" />
      <Symbol kind={out ? "out" : "contact"} sign={type.sign} on={on} className={`relative h-7 w-11 ${on === undefined ? "text-ink" : on ? "text-good" : "text-mute"}`} />
      <span className={`w-full truncate leading-[17px] ${blocked ? "text-bad font-semibold" : "text-mute"}`}>
        {blocked ? "Interlocked" : below || place}{value && <b className="text-ink"> {below || place ? "· " : ""}{value}</b>}
      </span>
    </Frame>
  );
};

/** A place for a new element. marked: the chosen component fits here. */
const Add = ({ label, marked, onPut, children }) => {
  const [over, setOver] = useState(false);
  return (
    <button
      type="button" aria-label={label} title={label} onClick={onPut}
      onDragOver={(e) => { if (marked) { e.preventDefault(); setOver(true); } }} onDragLeave={() => setOver(false)} onDrop={(e) => { e.preventDefault(); setOver(false); if (marked) onPut(); }}
      className={`relative z-[2] h-8 min-w-[32px] px-1.5 rounded-box border border-accent text-xs font-bold inline-grid place-items-center ${marked ? "bg-accent text-onaccent" : "bg-bg text-accent hover:bg-tint"} ${over ? "ring-4 ring-accent/40" : ""}`}
    >
      {children || <FiPlus aria-hidden="true" />}
    </button>
  );
};

/**
 * power: the text of the device for this rung. live: the tags of the device now. part: chosen in the toolbar.
 * open({ g, b, c } or { o }, true: use the chosen component): an element is to be changed. A place after the last one is a new one.
 */
export default function Ladder({ rung, tags, slaves, power: text, live, open, part }) {
  const power = powerOf(rung, text);
  const groups = rung.IN || [];
  const outs = rung.OUT || [];
  const all = { tags, slaves, live };
  const n = groups.length;
  const last = power ? power.on : undefined;
  const single = part?.kind === "contact";
  const place = (where, marked) => ({ marked, onPut: () => open(where, marked) });
  return (
    <div className={`overflow-x-auto ${rung.OFF ? "opacity-50" : ""}`}>
      <div className="flex items-stretch min-w-max w-full py-1">
        <span aria-hidden="true" className={`w-[5px] shrink-0 ${colour(power ? true : undefined)}`} />
        <Wire on={power ? true : undefined} />
        {groups.map((group, g) => {
          const p = power?.groups[g];
          return (
            <div key={g} className="flex shrink-0">
              <div className="relative">
                <Down high={(group.length - 1) * HIGH} on={p?.into} side="left-0" />
                <Down high={(group.length - 1) * HIGH} on={p?.out} side="right-0" />
                {group.map((branch, b) => (
                  <div key={b} className="flex" style={{ height: HIGH }}>
                    {group.length > 1 && <Wire on={p?.into} className="w-2" />}
                    {branch.map((item, c) => {
                      const x = p?.branches[b][c];
                      return <Item key={c} item={item} {...all} before={x?.before} after={x?.after} on={x?.contact} onClick={open && (() => open({ g, b, c }))} />;
                    })}
                    {open && <span className="relative grid place-items-center px-0.5" style={{ height: WIRE * 2 }}><Line /><Add label={`Add a contact in series, group ${g + 1}, branch ${b + 1}`} {...place({ g, b, c: branch.length }, single)} /></span>}
                    <Wire on={p?.branches[b][branch.length - 1]?.after} className="flex-1 min-w-[8px]" />
                  </div>
                ))}
                {open && <div className="px-2 pb-1"><Add label={`Add a parallel branch to group ${g + 1}`} {...place({ g, b: group.length, c: 0 }, single)}>+ OR</Add></div>}
              </div>
              <Wire on={p?.out} />
            </div>
          );
        })}
        {open && <span className="relative grid place-items-center px-1 shrink-0" style={{ height: WIRE * 2 }}><Line /><Add label={n ? "Add a contact after this group" : "Add the first contact"} {...place({ g: n, b: 0, c: 0 }, single || part?.kind === "gate")}>{n ? "+ AND" : "+ CONTACT"}</Add></span>}
        <Wire on={last} className="flex-1 min-w-[24px]" />
        <div className="relative shrink-0">
          <Down high={outs.slice(0, -1).reduce((sum, x) => sum + heightOf(x), 0)} on={last} side="left-0" />
          <Down high={outs.slice(0, -1).reduce((sum, x) => sum + heightOf(x), 0)} on={last} side="right-0" />
          {outs.map((item, o) => {
            const on = power ? (["TON", "TOF", "TP", "TONR", "CTU", "CTD", "SET", "RESET"].includes(item.TYPE) || !KINDS[tags.find((t) => t.NAME === item.TAG)?.KIND]?.onOff ? power.on : !!live?.[item.TAG]?.ON) : undefined;
            return <div key={o} className="flex" style={{ height: heightOf(item) }}><Wire on={last} className="flex-1 min-w-[8px]" /><Item item={item} out {...all} before={last} after={last} on={on} onClick={open && (() => open({ o }))} /><Wire on={last} className="flex-1 min-w-[8px]" /></div>;
          })}
          {open && <div className="px-2 pb-1 text-center" style={outs.length ? undefined : { paddingTop: WIRE - 16 }}><Add label="Add a coil or function block" {...place({ o: outs.length }, ["out", "math"].includes(part?.kind))}>+ OUTPUT</Add></div>}
        </div>
        <Wire on={last} />
        <span aria-hidden="true" className={`w-[5px] shrink-0 ${colour(power ? true : undefined)}`} />
      </div>
    </div>
  );
}
