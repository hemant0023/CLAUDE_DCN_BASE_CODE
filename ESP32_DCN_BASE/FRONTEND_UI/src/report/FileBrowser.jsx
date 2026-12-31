// All files with saved values on the SD card: the latest ones, or folder by folder. Filter, pages, and a choice of files that stays
// from page to page and from folder to folder. batch, slave: what the filter shows at first, slave is its number. onOpen(files), onCompare(files), onPdf(files)
import { useMemo, useState } from "react";
import { FiChevronRight, FiClock, FiDownload, FiFileText, FiFolder, FiHardDrive, FiX } from "react-icons/fi";
import { Btn, Card, Field, Loading, Note, Pick, Refresh, Table, Tabs, num } from "../ui";
import { Pager } from "../ui/paged";
import { FILES_MOST, dayText, batchText, newestFirst, sizeText, useCardFiles } from "./card";

const ORDERS = [{ value: "NEW", label: "Newest first" }, { value: "OLD", label: "Oldest first" }, { value: "LARGE", label: "Largest first" }, { value: "NAME", label: "By name" }];
const SORT = {
  NEW: newestFirst, OLD: (a, b) => newestFirst(b, a), LARGE: (a, b) => b.size - a.size,
  NAME: (a, b) => a.slave.localeCompare(b.slave) || newestFirst(a, b),
};
const VIEWS = [{ id: "LATEST", label: "Latest files", Icon: FiClock }, { id: "FOLDERS", label: "Folders", Icon: FiFolder }];
const EMPTY = { find: "", batch: "", slave: "", from: "", to: "" };
const LEVELS = ["card", "folder"];
const sum = (list) => list.reduce((a, f) => a + f.size, 0);
const changedText = (f) => (f.day ? `${dayText(f.changed.slice(0, 10))} ${f.changed.slice(11, 16)}` : dayText(""));
const different = (list, key) => [...new Set(list.map((f) => f[key]))];

const Tick = ({ label, on, some, onChange }) => (
  <input type="checkbox" className="h-5 w-5 accent-accent" aria-label={label} checked={on} ref={(e) => e && (e.indeterminate = !on && some)} onChange={(e) => onChange(e.target.checked)} />
);

/** The folders below a place, the one with the newest file first. */
const foldersIn = (files, level) => {
  const key = LEVELS[level];
  const map = new Map();
  files.forEach((f) => map.set(f[key], [...(map.get(f[key]) || []), f]));
  return [...map].map(([name, list]) => ({ name, list, newest: [...list].sort(newestFirst)[0] })).sort((a, b) => newestFirst(a.newest, b.newest));
};
const folderText = (level, name, list) => (level === 1 ? `${list[0].number}. ${list[0].slave}` : name);

export default function FileBrowser({ batch = "", slave = 0, busy, onOpen, onCompare, onPdf }) {
  const card = useCardFiles();
  const [view, setView] = useState("LATEST");
  const [filter, setFilter] = useState({ ...EMPTY, batch });
  const [order, setOrder] = useState("NEW");
  const [place, setPlace] = useState([]); // names of the open folders
  const [ticked, setTicked] = useState([]);
  const [page, setPage] = useState(1);
  const [size, setSize] = useState(10);
  // The number of the slave is known at once, its folder only when the card is read.
  const wanted = slave > 0 && card.list.find((f) => f.number === slave)?.folder;
  const [asked, setAsked] = useState(false);
  if (wanted && !asked) {
    setAsked(true);
    setFilter({ ...filter, slave: wanted });
  }
  const change = (patch) => {
    setFilter({ ...filter, ...patch });
    setPage(1);
  };
  const fits = useMemo(() => {
    const word = filter.find.trim().toLowerCase();
    return card.list.filter((f) =>
      (!word || `${f.name} ${f.slave} ${batchText(f.batch)} ${dayText(f.day)}`.toLowerCase().includes(word)) && (!filter.batch || f.batch === filter.batch) &&
      (!filter.slave || f.folder === filter.slave) && (!filter.from || f.day >= filter.from) && (!filter.to || (f.day && f.day <= filter.to)));
  }, [card.list, filter]);
  // A card with one main folder starts inside it.
  const roots = different(card.list, "card");
  const start = roots.length === 1 ? 1 : 0;
  const open = view === "FOLDERS" ? (start && !place.length ? [roots[0]] : place) : [];
  const here = fits.filter((f) => open.every((name, i) => f[LEVELS[i]] === name));
  const asFolders = view === "FOLDERS" && open.length < LEVELS.length;
  const items = asFolders ? foldersIn(here, open.length) : [...here].sort(SORT[order]);
  const now = Math.min(page, Math.max(1, Math.ceil(items.length / size)));
  const shown = items.slice((now - 1) * size, now * size);

  const isOn = new Set(ticked);
  const chosen = card.list.filter((f) => isOn.has(f.path));
  const tick = (files, on) => setTicked(on ? [...new Set([...ticked, ...files.map((f) => f.path)])] : ticked.filter((p) => !files.some((f) => f.path === p)));
  const shownFiles = asFolders ? shown.flatMap((x) => x.list) : shown;
  const all = shownFiles.length > 0 && shownFiles.every((f) => isOn.has(f.path));
  const slaves = different(chosen, "folder").length;
  const tooMany = chosen.length > FILES_MOST;
  const goTo = (next) => {
    setPlace(next);
    setPage(1);
  };
  const active = Object.values(filter).filter(Boolean).length;
  const fileRow = (f) => [
    <Tick key="t" label={`Choose ${f.name} of ${f.slave}`} on={isOn.has(f.path)} onChange={(on) => tick([f], on)} />,
    <button key="n" type="button" disabled={busy} onClick={() => onOpen([f])} className="inline-flex items-center gap-2 font-semibold text-accent hover:underline text-left"><FiFileText className="shrink-0" /> {f.name}</button>,
    `${f.number}. ${f.slave}`, `${batchText(f.batch)}${f.part > 1 ? `, part ${f.part}` : ""}`, changedText(f), sizeText(f.size),
  ];
  const folderRow = (x) => {
    const some = x.list.some((f) => isOn.has(f.path));
    const name = folderText(open.length, x.name, x.list);
    return [
      <Tick key="t" label={`Choose all files of ${name}`} on={x.list.every((f) => isOn.has(f.path))} some={some} onChange={(on) => tick(x.list, on)} />,
      <button key="n" type="button" onClick={() => goTo([...open, x.name])} className="inline-flex items-center gap-2 font-semibold text-accent hover:underline text-left"><FiFolder className="shrink-0" /> {name}</button>,
      num(x.list.length), dayText(x.newest.day), sizeText(sum(x.list)),
    ];
  };
  const head = <Tick key="all" label="Choose all on this page" on={all} some={shownFiles.some((f) => isOn.has(f.path))} onChange={(on) => tick(shownFiles, on)} />;

  return (
    <Card title="SD card" Icon={FiHardDrive} note="Files with saved values, newest first" actions={<Refresh onClick={card.reload} busy={!card.ready} />}>
      <div className="space-y-4">
        {card.error && <Note kind="warn">The SD card cannot be read: {card.error}</Note>}
        {!card.ready && <Loading text={card.of ? `Reading the SD card: folder ${card.done} of ${card.of}` : "Reading the SD card"} />}
        {card.ready && !card.error && !card.list.length && <Note>No values are saved on the card yet. A batch saves them, start one on the page Batches.</Note>}
        {card.list.length > 0 && (
          <>
            <Tabs value={view} onChange={(v) => { setView(v); goTo([]); }} tabs={VIEWS} />
            <div className="grid grid-cols-2 lg:grid-cols-6 gap-3">
              <Field label="Search" type="search" value={filter.find} onChange={(find) => change({ find })} />
              <Pick label="Batch" value={filter.batch} onChange={(batch) => change({ batch })} options={[{ value: "", label: "All" }, ...[...new Set([...different(card.list, "batch"), ...(filter.batch ? [filter.batch] : [])])].sort().map((g) => ({ value: g, label: batchText(g) }))]} />
              <Pick label="Slave" value={filter.slave} onChange={(slave) => change({ slave })} options={[{ value: "", label: "All" }, ...different(card.list, "folder").sort().map((s) => ({ value: s, label: `${+s.slice(1).split("_")[0]}. ${s.replace(/^D\d+_/, "").replaceAll("_", " ")}` }))]} />
              <Field label="From" type="date" value={filter.from} max={filter.to || undefined} onChange={(from) => change({ from })} />
              <Field label="To" type="date" value={filter.to} min={filter.from || undefined} onChange={(to) => change({ to })} />
              <Pick label="Order" value={asFolders ? "NEW" : order} disabled={asFolders} onChange={setOrder} options={ORDERS} />
            </div>
            {view === "FOLDERS" && (
              <nav aria-label="Open folder" className="flex flex-wrap items-center gap-1 text-sm">
                {(start ? open : ["", ...open]).map((name, i) => {
                  const depth = start ? i + 1 : i;
                  const files = card.list.filter((f) => open.slice(0, depth).every((n, k) => f[LEVELS[k]] === n));
                  return (
                    <span key={depth} className="inline-flex items-center gap-1">
                      {i > 0 && <FiChevronRight className="text-mute" />}
                      <button type="button" disabled={depth === open.length} onClick={() => goTo(open.slice(0, depth))} className="min-h-[36px] px-1 font-semibold enabled:text-accent enabled:hover:underline">{i === 0 ? "SD card" : folderText(depth - 1, name, files)}</button>
                    </span>
                  );
                })}
              </nav>
            )}
            <div>
              {asFolders
                ? <Table head={[head, "Folder", "Files", "Newest", "Size"]} right={[2, 4]} empty="No folder fits the filter" rows={shown.map(folderRow)} />
                : <Table head={[head, "File", "Slave", "Batch", "Last change", "Size"]} right={[5]} empty="No file fits the filter" rows={shown.map(fileRow)} />}
              <Pager page={now} size={size} total={items.length} onChange={setPage} onSize={(n) => { setSize(n); setPage(1); }} />
            </div>
            <div className="flex flex-wrap items-center gap-2">
              {active > 0 && <Btn kind="light" onClick={() => { setFilter(EMPTY); setPage(1); }}><FiX /> CLEAR FILTER</Btn>}
              {here.length > 0 && <Btn kind="light" onClick={() => tick(here, true)}>CHOOSE ALL {num(here.length)}</Btn>}
            </div>
          </>
        )}
        {chosen.length > 0 && (
          <div className="sticky bottom-20 lg:bottom-4 z-10 border border-accent rounded-card bg-bg shadow-lg p-3 flex flex-wrap items-center gap-2" data-chosen>
            <span className="font-semibold mr-auto">{num(chosen.length)} {chosen.length === 1 ? "file" : "files"} of {slaves} {slaves === 1 ? "slave" : "slaves"}, {sizeText(sum(chosen))}</span>
            <Btn busy={busy} disabled={tooMany || slaves > 1} title={slaves > 1 ? "Files of different slaves are compared" : undefined} onClick={() => onOpen(chosen)}>{chosen.length > 1 ? "OPEN TOGETHER" : "OPEN"}</Btn>
            <Btn busy={busy} disabled={tooMany || chosen.length < 2} onClick={() => onCompare(chosen)}>COMPARE</Btn>
            <Btn busy={busy} disabled={tooMany} onClick={() => onPdf(chosen)}><FiDownload /> PDF</Btn>
            <Btn kind="light" onClick={() => setTicked([])}>CLEAR</Btn>
            {tooMany && <span className="w-full text-sm text-bad-ink">Up to {FILES_MOST} files can be used at once.</span>}
            {!tooMany && slaves > 1 && <span className="w-full text-sm text-mute">Files of different slaves cannot be one table. Compare them, or make a PDF.</span>}
          </div>
        )}
      </div>
    </Card>
  );
}
