// One slave on the home page. Small: a card with the slides of its template and a small graph. Full: all slides beside each other,
// the graph with its settings and the commands. What the slides show is in src/deviceViews/kinds.
import { useEffect, useMemo, useState } from "react";
import { FiBell, FiMaximize2, FiMinimize2, FiTrendingUp, FiWifiOff } from "react-icons/fi";
import ErrorBoundary from "../ErrorBoundary";
import { Badge, Btn, Card, Dialog, Note } from "../ui";
import { DeviceState, agoText } from "../ui/values";
import { ChangeContext } from "../deviceViews/graphics";
import { graphOrder, slidesOf, viewOf } from "../deviceViews";
import { alarmBorder } from "../lib/alarmLook";
import { may } from "../lib/api";
import { defaultGraphs } from "../lib/graphs";
import { canDraw, historyOf } from "../lib/history";
import { sentence } from "../lib/labels";
import { portText } from "../lib/lists";
import GraphBoard, { GraphPreview } from "./DynamicGraph";
import { Change, CommReset, Commands } from "./SlaveActions";
import SlaveAlarms from "./SlaveAlarms";
import SlaveInfo from "./SlaveInfo";
import Slides from "./Slides";

const TWO = (n) => String(n).padStart(2, "0");
export const liveClock = (ms, span) => {
  const d = new Date(ms);
  if (span > 172800000) return `${TWO(d.getDate())}/${TWO(d.getMonth() + 1)}`;
  return `${TWO(d.getHours())}:${TWO(d.getMinutes())}${span === undefined || span < 600000 ? `:${TWO(d.getSeconds())}` : ""}`;
};
/** The values of the last minutes that this browser has seen, for the graph. */
const graphData = (d) => {
  const h = historyOf(d.NUMBER);
  return { at: h.at, columns: d.POINTS.filter(canDraw).map((p) => ({ key: p.NAME, name: p.LABEL || p.NAME, unit: p.UNIT, digits: p.DECIMALS || 0, values: h.values[p.NAME] || [] })) };
};

/** A slave without an answer has no values, and never a 0 in place of them. */
const Lost = ({ d, onChanged }) => (
  <div className="grid place-items-center gap-1 text-center rounded-box border border-line bg-panel py-10 px-4" data-lost>
    <FiWifiOff size={30} className="text-bad-ink" aria-hidden="true" />
    <b>{d.BLOCKED ? "Communication blocked" : "No communication"}</b>
    <span className="text-sm text-mute">Last answer {agoText(d.LAST_ANSWER_S).toLowerCase()}. Check the cable, the slave ID and the power of the slave.</span>
    {d.BLOCKED && <span className="text-sm text-mute">{d.ERRORS_NOW} errors one after the other.</span>}
    {d.BLOCKED && may("DEVICES", "CONTROL") && <CommReset device={d} onDone={onChanged} />}
  </div>
);
/** alone: the only slave on the page, minimized until its details are opened. full: with its details. batches: those of this slave, the running one first. onView opens it, or changes between both. others: slaves that its template also shows, see lib/water.js. onChanged: a value was sent, so the caller may read again. */
export default function SlaveCard({ d, alone, full, batches = [], energy, others, onView, onChanged }) {
  const [edit, setEdit] = useState(null);
  const [large, setLarge] = useState(false);
  const [alarms, setAlarms] = useState(false);
  const control = may("DEVICES", "CONTROL") && d.STATE !== "OFF" && !d.BLOCKED;
  const lost = d.STATE === "LOST";
  const view = viewOf(d);
  const slides = slidesOf(d, view, others);
  const tools = useMemo(() => ({ number: d.NUMBER, change: control ? setEdit : undefined, changed: onChanged }), [d.NUMBER, control, onChanged]);
  const data = graphData(d);
  // The type, the make and the values of the slave decide the graphs that come by themselves.
  const graph = { data, save: `${d.NUMBER}-${d.TEMPLATE}`, defaults: defaultGraphs(data.columns, graphOrder(slides)), xText: liveClock };
  useEffect(() => {
    if (alone) window.scrollTo(0, 0);
  }, [alone, full]);
  const windows = (
    <>
      {edit && <Change device={d} point={edit} onClose={() => setEdit(null)} onDone={() => onChanged?.()} />}
      {alarms && <SlaveAlarms number={d.NUMBER} name={d.NAME} onClose={() => setAlarms(false)} onSaved={() => onChanged?.()} />}
      {large && <Dialog wide="full" title={`Graphs of ${d.NAME}`} onClose={() => setLarge(false)}><GraphBoard {...graph} /></Dialog>}
    </>
  );
  const error = d.ERROR && <Note kind={d.STATE === "GOOD" ? "warn" : "error"}>Last error: {sentence(d.ERROR)}</Note>;
  const commands = control && d.PORT !== "BOARD" && <Commands device={d} />;
  const bell = may("CONFIGURATION", "CONFIGURE") && (
    <button type="button" onClick={() => setAlarms(true)} aria-label={`Alarms of ${d.NAME}`} title="Alarms" className="h-10 w-10 grid place-items-center rounded-box border border-line hover:bg-tint"><FiBell size={17} aria-hidden="true" /></button>
  );
  if (full) {
    return (
      <ChangeContext.Provider value={tools}>
        {windows}
        <div className="text-sm text-mute">{portText(d.PORT)}. Last answer {agoText(d.LAST_ANSWER_S).toLowerCase()}</div>
        <Card className="alarm-card" style={alarmBorder(d.ALARMS)} title={d.NAME} Icon={view.Icon} note={d.PORT === "LOGIC" && view.id === "OTHER" ? "Logic program" : view.label} actions={<>{bell}<DeviceState state={d.STATE} /><Btn kind="light" onClick={onView} aria-label={`Minimize ${d.NAME}`}><FiMinimize2 /> MINIMIZE</Btn></>}><SlaveInfo full d={d} batches={batches} energy={energy} /></Card>
        {error}
        {lost && <Lost d={d} onChanged={onChanged} />}
        <div className="columns-1 md:columns-2 xl:columns-3 gap-4" data-slides>
          {!lost && slides.map((s) => <div key={s.title} className="break-inside-avoid pb-4"><Card title={s.title}><ErrorBoundary>{s.show}</ErrorBoundary></Card></div>)}
        </div>
        <Card title="Graphs" Icon={FiTrendingUp} note="Each graph has its own settings. Values since these pages were opened, older ones are in the report.">
          {graph.data.at.length < 3 ? <Note>The graph starts when some values have come in.</Note> : <GraphBoard {...graph} />}
        </Card>
        {commands && <Card title="Commands">{commands}</Card>}
      </ChangeContext.Provider>
    );
  }
  return (
    <ChangeContext.Provider value={tools}>
      {windows}
      <Card
        className="card-lift alarm-card"
        style={alarmBorder(d.ALARMS)}
        title={d.NAME}
        Icon={view.Icon}
        note={d.PORT === "LOGIC" && view.id === "OTHER" ? "Logic program" : view.label}
        actions={<>{bell}<DeviceState state={d.STATE} /><Btn kind="light" onClick={onView} aria-label={`${alone ? "Details of" : "View"} ${d.NAME}`}>{alone ? <><FiMaximize2 /> DETAILS</> : "VIEW"}</Btn></>}
      >
        <div className="space-y-3">
          <SlaveInfo d={d} batches={batches} energy={energy} />
          {error}
          {d.STATE === "OFF" && <Badge>Switched off</Badge>}
          {lost && <Lost d={d} onChanged={onChanged} />}
          {d.STATE !== "OFF" && !lost && <Slides slides={slides} />}
          {d.STATE !== "OFF" && (
            <div role="button" tabIndex={0} aria-label={`Open the graphs of ${d.NAME}`} onClick={() => setLarge(true)} onKeyDown={(e) => e.key === "Enter" && setLarge(true)} className="relative block w-full border-t border-line pt-3 cursor-zoom-in group" data-preview>
              <GraphPreview {...graph} />
              <span className="absolute top-2 right-0 h-7 w-7 grid place-items-center rounded bg-bg border border-line text-mute group-hover:text-accent"><FiMaximize2 size={14} /></span>
            </div>
          )}
        </div>
      </Card>
    </ChangeContext.Provider>
  );
}
