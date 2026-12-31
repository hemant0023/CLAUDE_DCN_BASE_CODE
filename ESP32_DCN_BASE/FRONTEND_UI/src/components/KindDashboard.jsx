// The dashboard of one kind of slaves, for example of all PID controllers: how many answer, all of them beside each other in a graph,
// and a table. Used by the pages PidDashboard, SensorDashboard, ModbusDashboard and IoDashboard. The energy meters have a page of their own.
import { Link } from "react-router-dom";
import { Badge, Card, Note, Page, ResourceState, Table } from "../ui";
import { DeviceState, agoText, valueText } from "../ui/values";
import { useResource } from "../lib/api";
import { isActive, worstAlarm } from "../lib/alarmLook";

const STATE_OF_VALUE = { LOW: ["warn", "Low"], HIGH: ["warn", "High"], OLD: ["off", "Old value"], ERROR: ["bad", "Error"] };
export const isNumber = (p) => !!p && !p.BOOL && typeof p.VALUE === "number" && p.STATE !== "OLD";
/** Only a slave that answers has values. A lost one never shows an old number or a 0. */
export const answers = (d) => (d.STATE === "GOOD" || d.STATE === "TROUBLE") && d.LAST_ANSWER_S !== null && !d.BLOCKED;

const Count = ({ label, value, kind }) => (
  <div className="border border-line rounded-card bg-bg p-4 min-w-0">
    <p className="text-sm text-mute">{label}</p>
    <p className={`text-3xl font-semibold tabular-nums ${kind && value ? { good: "text-good-ink", bad: "text-bad-ink" }[kind] : "text-ink"}`}>{value}</p>
  </div>
);
/** The name opens the slave alone on Home. */
export const SlaveName = ({ d }) => <Link to={`/home?slave=${d.NUMBER}`} className="font-semibold text-accent underline">{d.NAME}</Link>;
export const SlaveState = ({ d }) => (
  <span>
    <DeviceState state={d.BLOCKED ? "BLOCKED" : d.STATE} />
    {!answers(d) && <span className="block text-xs text-mute mt-1">Last answer: {agoText(d.LAST_ANSWER_S).toLowerCase()}</span>}
  </span>
);

/** One row for each value of each slave. A slave without an answer has one row. */
export const ValueRows = ({ list }) => (
  <Card title="Values">
    <Table
      head={["Slave", "Value", "Reading", "State of the value", "Communication"]} right={[2]}
      rows={list.flatMap((d) =>
        (answers(d) && d.POINTS.length ? d.POINTS : [null]).map((p, i) => {
          const [kind, text] = STATE_OF_VALUE[p?.STATE] || [];
          return [
            i === 0 ? <SlaveName key="n" d={d} /> : "", p ? p.LABEL || p.NAME : "", p ? <span key="v" className="whitespace-nowrap"><b>{valueText(p)}</b> {p.VALUE !== null && p.UNIT}</span> : "",
            text ? <Badge key="b" kind={kind}>{text}</Badge> : p && answers(d) ? "Good" : "", i === 0 ? <SlaveState key="s" d={d} /> : "",
          ];
        })
      )}
    />
  </Card>
);
/** The same reading of several slaves is one graph: [{ name, unit, rows }]. Settings that can be written are left out. */
export const sameReading = (list) => {
  const found = {};
  list.filter(answers).forEach((d) => d.POINTS.filter((p) => isNumber(p) && !p.WRITE).forEach((p) => {
    const name = p.LABEL || p.NAME;
    (found[`${name} ${p.UNIT}`] ||= { name, unit: p.UNIT, rows: [] }).rows.push({ name: d.NAME, value: p.VALUE });
  }));
  return Object.values(found).filter(({ rows }) => rows.length > 1 && rows.every((x) => x.value >= 0));
};

/** kinds: the CATEGORY of the slaves. children(list): what is below the counts. */
export default function KindDashboard({ title, note, what, kinds, children }) {
  const r = useResource("/devices/live", { poll: 5000 });
  const list = (r.data?.ITEMS || []).filter((d) => kinds.includes(d.CATEGORY));
  const good = list.filter(answers).length;
  const lost = list.filter((d) => d.STATE === "LOST" || d.BLOCKED).length;
  const alarms = list.filter((d) => {
    const a = worstAlarm(d.ALARMS);
    return a && isActive(a);
  }).length;
  return (
    <Page wide title={title} note={note}>
      <ResourceState r={r} what={what} />
      {r.data && !list.length && <Note>No slave of this kind is set up.</Note>}
      {list.length > 0 && (
        <>
          <div className="grid grid-cols-2 lg:grid-cols-4 gap-4">
            <Count label="Slaves" value={list.length} />
            <Count label="Communication good" value={good} kind="good" />
            <Count label="No communication" value={lost} kind="bad" />
            <Count label="With an alarm" value={alarms} kind="bad" />
          </div>
          {children(list)}
        </>
      )}
    </Page>
  );
}
