// A running logic program: where the power is in each rung, and the tags with their values. Asked only while this is open.
import { useState } from "react";
import { Badge, Btn, Card, Facts, Note, ResourceState, Table } from "../../ui";
import { may, sendNow, useResource } from "../../lib/api";
import { sentence } from "../../lib/labels";
import { KINDS, placeText, valueText } from "../../lib/logic";
import { Change } from "../SlaveActions";
import Ladder from "./Ladder";
import StructuredText from "./StructuredText";

const EVERY_MS = 1000;
export const ProgramState = ({ p }) => <Badge kind={p.STATE === "ERROR" ? "bad" : p.STATE === "STOP" ? "off" : p.ERROR ? "warn" : "good"}>{p.STATE === "ERROR" ? "Fault" : p.STATE === "STOP" ? "Stopped" : "Running"}</Badge>;

export default function LiveProgram({ number, devices }) {
  const r = useResource(`/logic?DEVICE=${number}`, { poll: EVERY_MS });
  const p = r.data?.ITEMS?.[0];
  const t = useResource(p ? `/templates/${p.TEMPLATE}` : null);
  const [edit, setEdit] = useState(null);
  const control = may("DEVICES", "CONTROL");
  if (!r.data || !t.data) return r.data && !p ? <Note kind="warn">This logic does not run now.</Note> : <ResourceState r={r.data ? t : r} what="the logic" />;
  if (!p) return <Note kind="warn">This logic does not run now.</Note>;
  const { TAGS: tags, RUNGS: rungs = [] } = t.data.LOGIC;
  const run = p.STATE === "RUN";
  const put = async (tag, VALUE) => (await sendNow("POST", "/devices/command", { DEVICE: number, POINT: tag.NAME, VALUE }, `${tag.LABEL || tag.NAME}: sent`)) && r.reload();
  const control1 = (tag) => {
    if (!tag.WRITE || tag.KIND === "SLAVE" || !control || !run) return null;
    const on = !!p.TAGS[tag.NAME]?.VALUE;
    if (tag.KIND === "NUMBER") return <Btn kind="light" aria-label={`Change ${tag.NAME}`} onClick={() => setEdit(tag)}>CHANGE</Btn>;
    if (tag.PULSE) return <Btn kind="light" aria-label={`Press ${tag.NAME}`} onClick={() => put(tag, 1)}>PRESS</Btn>;
    return <Btn kind="light" aria-label={`Set ${tag.NAME} ${on ? "FALSE" : "TRUE"}`} onClick={() => put(tag, on ? 0 : 1)}>{on ? "SET FALSE" : "SET TRUE"}</Btn>;
  };
  return (
    <div className="space-y-4">
      {edit && <Change device={{ NUMBER: number, NAME: p.NAME }} point={{ ...edit, VALUE: p.TAGS[edit.NAME]?.VALUE ?? null, STATE: "GOOD" }} onClose={() => setEdit(null)} onDone={r.reload} />}
      {r.error && <Note kind="error">The device does not answer now, so these values are old: {r.error}</Note>}
      {p.ERROR && <Note kind={p.STATE === "ERROR" ? "error" : "warn"}>{sentence(p.ERROR)}</Note>}
      <Card title={p.NAME} note={`Program slot ${p.SLOT}`} actions={<ProgramState p={p} />}>
        <Facts rows={[["Template", t.data.NAME], ["Scan time", `${p.CYCLE_MS} ms`], ["Longest scan", `${(p.LONGEST_US / 1000).toFixed(1)} ms`], ["Scan cycles", p.CYCLES.toLocaleString("en-IN")], ["Scan overruns", p.LATE]]} />
      </Card>
      {run && (
        <Card title="Ladder diagram" note="Green shows the power flow">
          <ol className="space-y-3">
            {rungs.map((rung, i) => (
              <li key={i} aria-label={`Rung ${i + 1}`} className="border border-line rounded-card min-w-0">
                <div className="flex items-center gap-2 px-3 py-2 border-b border-line bg-panel rounded-t-card text-sm">
                  <span className="font-semibold tabular-nums">{i + 1}</span><span className="flex-1 min-w-0">{rung.NOTE}</span>
                  {rung.OFF && <Badge>Disabled</Badge>}
                </div>
                <div className="px-2"><Ladder rung={rung} tags={tags} slaves={devices} live={p.TAGS} power={rung.OFF ? null : p.RUNGS[i]} /></div>
              </li>
            ))}
          </ol>
        </Card>
      )}
      <StructuredText logic={t.data.LOGIC} />
      <Card title="Tag monitor">
        <Table
          head={["Tag", "Description", "Address", "Value", ""]} right={[3]}
          rows={tags.map((tag) => {
            const x = p.TAGS?.[tag.NAME];
            const lamp = KINDS[tag.KIND].onOff && !KINDS[tag.KIND].value;
            return [
              <b key="n">{tag.NAME}</b>, tag.LABEL || "", placeText(tag, devices) || "Internal",
              <span key="v">{lamp && x?.VALUE !== null && x ? <Badge kind={x.BLOCKED ? "bad" : x.VALUE ? "good" : "off"}>{x.BLOCKED ? "Interlocked" : valueText(tag, x)}</Badge> : valueText(tag, x)}</span>,
              <span key="b" className="flex justify-end">{control1(tag)}</span>,
            ];
          })}
        />
      </Card>
    </div>
  );
}
