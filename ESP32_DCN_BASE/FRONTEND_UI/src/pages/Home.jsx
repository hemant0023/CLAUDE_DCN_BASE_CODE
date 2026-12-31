// The first page: the slaves of the type that is set up, large, each in the template of its kind.
//   /home              all slaves in a grid       /home?slaves=1,3   only these in a grid, chosen in the side menu
//   /home?slave=2      one slave alone, minimized like in the grid       /home?slave=2&details=1   its whole template
// This is the only page with a live connection (WebSocket). It is closed when another page is opened.
import { useEffect, useMemo, useState } from "react";
import { Link, useSearchParams } from "react-router-dom";
import { FiArrowLeft, FiArrowRight, FiGrid, FiHome } from "react-icons/fi";
import { Badge, Btn, Card, Note, Page, ResourceState } from "../ui";
import { Pager } from "../ui/paged";
import AllSlaves from "../components/AllSlaves";
import HooterButton from "../components/HooterButton";
import { chosenOf } from "../components/Sidebar/SlaveMenu";
import SlaveCard from "../components/SlaveCard";
import Slides from "../components/Slides";
import { may, useResource } from "../lib/api";
import { batchesOf } from "../lib/batches";
import { useAbout } from "../lib/device";
import { PidRunsContext, usePidRuns } from "../lib/pidRuns";
import { useEnergy } from "../lib/energy";
import { readValues, remember } from "../lib/history";
import { useLiveConnection } from "../lib/live";
import { sentence } from "../lib/labels";
import { usePages } from "../lib/pagesContext";
import { WaterContext, metersOf } from "../lib/water";
import { slidesOf, viewOf } from "../deviceViews";

export const page = {
  to: "/home", label: "Home", note: "Live values of every slave", Icon: FiHome, need: "DEVICES", group: "MAIN", order: 10,
};

const ON_A_PAGE = 8;
const LIVE = { OPEN: ["good", "Live"], CONNECTING: ["wait", "Connecting"], LOST: ["warn", "Connects again"] };
const COLUMNS = { AUTO: "lg:grid-cols-2 2xl:grid-cols-3", 1: "", 2: "md:grid-cols-2", 3: "md:grid-cols-2 xl:grid-cols-3" };
const KEY = "DCN_GRID";
const savedColumns = () => {
  try {
    const v = localStorage.getItem(KEY);
    return COLUMNS[v] === undefined ? "AUTO" : v;
  } catch {
    return "AUTO";
  }
};

const Columns = ({ value, onChange }) => (
  <div role="group" aria-label="Columns of the grid" className="hidden md:inline-flex items-center border border-line rounded-box overflow-hidden">
    <span className="px-2 text-mute"><FiGrid aria-hidden="true" /></span>
    {["AUTO", "1", "2", "3"].map((v) => (
      <button key={v} type="button" aria-pressed={value === v} aria-label={v === "AUTO" ? "Columns by the width" : `${v} in a row`} onClick={() => onChange(v)} className={`h-10 px-3 text-sm font-semibold ${value === v ? "bg-accent text-onaccent" : "bg-bg text-ink hover:bg-tint"}`}>{v === "AUTO" ? "Auto" : v}</button>
    ))}
  </div>
);
/** The water controller without a slave of its own (template WATER, port BOARD) has the same slides, but no graph. */
const WATER = { NUMBER: 0, TEMPLATE: "WATER", POINTS: [] };
const WaterCard = ({ w, others }) => (
  <Card title="Water controller" Icon={viewOf(WATER).Icon} actions={<Badge kind={w.ALARM ? "bad" : w.ERROR ? "warn" : "good"}>{sentence(w.STATUS)}</Badge>}>
    <Slides slides={slidesOf(WATER, viewOf(WATER), others)} />
  </Card>
);

export default function Home() {
  const mayDevices = may("DEVICES");
  const { link, devices: sent, hooter: sentHooter, batchChanges } = useLiveConnection();
  // A role without the right for the live connection, or a fifth browser, still gets its values.
  const read = useResource(mayDevices && !sent ? "/devices/live" : null, { poll: 5000 });
  // The live connection says when a batch was changed. The energy of a running batch is read once a minute.
  const { data: list0, reload: readBatches } = useResource(mayDevices ? "/batches" : null, { poll: (d) => (d?.ITEMS.some((b) => b.STATE === "RUNNING") ? 60000 : 0) });
  const batches = list0?.ITEMS;
  const [changes, setChanges] = useState(null);
  useEffect(() => {
    if (batchChanges === null || batchChanges === changes) return;
    if (changes !== null) readBatches();
    setChanges(batchChanges);
  }, [batchChanges, changes, readBatches]);
  const { data: about } = useAbout();
  const isWater = about?.OPERATION === "WATER_CONTROLLER";
  const waterRead = useResource(isWater && may("WATER") ? "/water/state" : null, { poll: 3000 });
  const water = waterRead.data;
  const reloadWater = waterRead.reload;
  const { pages } = usePages();
  const [turn, setTurn] = useState(1);
  const [columns, setColumns] = useState(savedColumns);
  const [kept, setKept] = useState(null);
  const [query, setQuery] = useSearchParams();
  const items = sent || read.data?.ITEMS;
  const devices = useMemo(() => readValues(items), [items]);
  if (devices && devices !== kept) {
    remember(devices); // the graphs draw these values
    setKept(devices);
  }
  const all = devices || [];
  const plant = useMemo(() => ({ w: water || null, error: waterRead.error, reload: reloadWater, meters: metersOf(water, devices) }), [water, waterRead.error, reloadWater, devices]);
  const energy = useEnergy(all.some((d) => d.ENERGY), true).data; // for the price
  const pid = usePidRuns(all.some((d) => viewOf(d).id === "PID_CONTROLLER"));
  const ticked = chosenOf(query);
  const list = ticked.length ? all.filter((d) => ticked.includes(d.NUMBER)) : all;
  const here = Math.min(turn, Math.max(1, Math.ceil(list.length / ON_A_PAGE)));
  const [liveKind, liveText] = LIVE[link];
  const live = mayDevices && <Badge kind={liveKind}>{liveText}</Badge>;
  const changed = () => !sent && read.reload();
  const hooter = mayDevices && <HooterButton hooter={sentHooter || read.data?.HOOTER} devices={all} onDone={changed} />;
  const number = Number(query.get("slave"));
  const at = all.findIndex((d) => d.NUMBER === number);
  const chosen = all[at];
  const details = query.get("details") === "1";
  if (number > 0) {
    const go = (step) => setQuery({ slave: all[(at + step + all.length) % all.length].NUMBER });
    return (
      <Page
        wide title={chosen ? chosen.NAME : "Slave"} note="Live values of this slave"
        actions={(
          <>
            {hooter}{live}
            {chosen && all.length > 1 && <Btn kind="light" aria-label="Slave before" onClick={() => go(-1)}><FiArrowLeft /></Btn>}
            {chosen && all.length > 1 && <Btn kind="light" aria-label="Next slave" onClick={() => go(1)}><FiArrowRight /></Btn>}
            <Btn kind="light" onClick={() => setQuery({})}><FiGrid /> ALL SLAVES</Btn>
          </>
        )}
      >
        {chosen && <WaterContext.Provider value={plant}><PidRunsContext.Provider value={pid}><div className={details ? "space-y-4" : "max-w-3xl mx-auto"}><SlaveCard key={number} d={chosen} others={plant.meters} alone full={details} energy={energy} batches={batchesOf(batches, number)} onView={() => setQuery(details ? { slave: number } : { slave: number, details: 1 })} onChanged={changed} /></div></PidRunsContext.Provider></WaterContext.Provider>}
        {!chosen && (devices ? <Note>This slave is not there any more.</Note> : <ResourceState r={read} what="the live values" />)}
      </Page>
    );
  }
  const choose = (v) => {
    setColumns(v);
    try {
      localStorage.setItem(KEY, v);
    } catch {
      /* storage blocked: the choice lasts until the page is loaded again */
    }
  };
  return (
    <Page wide quiet title="Home" actions={<>{hooter}{live}{list.length > 1 && <Columns value={columns} onChange={choose} />}</>}>
      {mayDevices && !devices && <ResourceState r={read} what="the live values" />}
      {devices && !all.length && !water?.RUNNING && (
        <Note>No slave is set up yet. {pages.some((p) => p.to === "/configuration") && <Link to="/configuration" className="font-semibold underline">Add the first slave</Link>}</Note>
      )}
      {all.length > 0 && !list.length && <Note>The chosen slaves are not there any more.</Note>}
      <WaterContext.Provider value={plant}><PidRunsContext.Provider value={pid}><div className={`grid gap-5 items-start ${COLUMNS[list.length === 1 ? 1 : columns]}`} data-grid={columns}>
        {water?.RUNNING && !all.some((d) => d.TEMPLATE === "WATER") && <div className="min-w-0"><WaterCard w={water} others={plant.meters} /></div>}
        {list.slice((here - 1) * ON_A_PAGE, here * ON_A_PAGE).map((d) => (
          <div key={d.NUMBER} className="min-w-0">
            <SlaveCard d={d} others={plant.meters} energy={energy} batches={batchesOf(batches, d.NUMBER)} onView={() => setQuery({ slave: d.NUMBER })} onChanged={changed} />
          </div>
        ))}
      </div></PidRunsContext.Provider></WaterContext.Provider>
      {list.length > ON_A_PAGE && <Pager page={here} size={ON_A_PAGE} total={list.length} onChange={setTurn} />}
      {list.length > 1 && <AllSlaves devices={list} />}
    </Page>
  );
}
