// What stands on the template of every slave: its batch and state, slave ID, make, the energy of the batch and its alarms.
// The page of one slave (full) also has the counter at the start and the time of the last reading.
import { FiBell } from "react-icons/fi";
import { Badge } from "../ui";
import { ALARM_TEXT, alarmColor, isActive } from "../lib/alarmLook";
import { stateOf } from "../lib/batches";
import { batchEnergy, costText, kwh } from "../lib/energy";
import { readTime } from "../lib/history";
import { timeText } from "../report/table";

const Fact = ({ label, wide, children }) => (
  <div className={`min-w-0 ${wide ? "col-span-2" : ""}`}>
    <dt className="text-xs text-mute">{label}</dt>
    <dd className="text-sm font-semibold text-ink break-words">{children}</dd>
  </div>
);
const Alarm = ({ a, unit }) => {
  const limits = [a.LOW !== null && `low ${+a.LOW.toFixed(3)}`, a.HIGH !== null && `high ${+a.HIGH.toFixed(3)}`].filter(Boolean).join(", ");
  return (
    <li className="inline-flex items-center gap-1.5 rounded border border-line px-2 py-1 text-xs min-w-0" title={`${limits}${unit ? ` ${unit}` : ""}${a.OUTPUT ? `, output C${a.OUTPUT}` : ""}`}>
      <span className={`h-3 w-3 shrink-0 rounded-full border border-line ${isActive(a) && !a.SILENT ? "ring-now" : ""}`} style={{ background: alarmColor(a) || "transparent" }} />
      <span className="truncate">{a.NAME}</span> <b className="font-semibold">{ALARM_TEXT[a.STATE]}</b>
      {a.OUTPUT > 0 && <span className="text-mute">C{a.OUTPUT}</span>}
    </li>
  );
};

const clock = (ms) => (ms ? timeText(ms - new Date(ms).getTimezoneOffset() * 60000) : "Never");

/** energy: { PRICE, CURRENCY } for the cost of the batch. */
export default function SlaveInfo({ d, batches, energy, full }) {
  const b = batches[0];
  const used = b && batchEnergy(b, d.NUMBER);
  const cost = used && costText(used.used, energy);
  const [kind, text] = b ? stateOf(b) : ["off", "No batch"];
  return (
    <div className="space-y-3 border-b border-line pb-3" data-info={d.NUMBER}>
      <dl className="grid grid-cols-2 sm:grid-cols-4 gap-x-4 gap-y-2">
        <Fact label="Batch">{b ? b.NAME : "None"}{batches.length > 1 && <span className="font-normal text-mute"> and {batches.length - 1} more</span>}</Fact>
        <Fact label="Batch state"><Badge kind={kind}>{text}</Badge></Fact>
        <Fact label="Slave ID">{d.PORT === "BOARD" ? "None" : d.PORT === "LOGIC" ? `Place ${d.SLAVE}` : d.SLAVE}</Fact>
        <Fact label="Make">{[d.MAKE, d.MODEL].filter(Boolean).join(", ") || "Own registers"}</Fact>
        {full && used && <Fact label="Energy at the start">{kwh(used.start)}</Fact>}
        {full && used && <Fact label={b.STATE === "RUNNING" ? "Energy now" : "Energy at last"}>{kwh(used.now)}</Fact>}
        {used && <Fact wide label="Used in this batch">{kwh(used.used)}{cost && `, ${cost}`}</Fact>}
        {full && <Fact label="Last reading">{clock(readTime(d))}</Fact>}
      </dl>
      {b?.TROUBLE && <p className="text-sm text-bad-ink">The last values could not be saved. Look at the SD card.</p>}
      {d.ALARMS?.length > 0 && (
        <ul className="flex flex-wrap items-center gap-1.5" aria-label="Alarms">
          <FiBell size={14} className="text-mute" aria-hidden="true" />
          {d.ALARMS.map((a, i) => <Alarm key={i} a={a} unit={d.POINTS?.find((p) => p.NAME === a.POINT)?.UNIT} />)}
        </ul>
      )}
    </div>
  );
}
