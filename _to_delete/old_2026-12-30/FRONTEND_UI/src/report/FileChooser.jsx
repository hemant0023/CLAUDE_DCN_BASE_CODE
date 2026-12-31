// Choose saved values from the SD card of the device: by log group, device and day.
import { useState } from "react";
import { FiHardDrive } from "react-icons/fi";
import { Btn, Card, Field, Loading, Note, Pick, Table } from "../ui";
import { Pager } from "../ui/paged";
import { FILES_MOST, dayText, sizeText, useCard } from "./card";

/** The group and device lists. children gets the chosen device. */
export function useDeviceChoice() {
  const groups = useCard("groups");
  const [group, setGroup] = useState("");
  const chosen = group || groups.list?.[0]?.path || "";
  const devices = useCard("devices", chosen);
  const [device, setDevice] = useState("");
  const known = devices.list?.find((d) => d.path === device) || devices.list?.[0];
  return {
    groups, devices, group: chosen, device: known, groupName: groups.list?.find((g) => g.path === chosen)?.name || "",
    error: groups.error || devices.error, loading: groups.loading || devices.loading,
    empty: groups.list?.length === 0 || devices.list?.length === 0,
    groupPick: <Pick label="Log group" value={chosen} onChange={setGroup} options={(groups.list || []).map((g) => ({ value: g.path, label: g.label }))} />,
    devicePick: <Pick label="Device" value={known?.path} onChange={setDevice} options={(devices.list || []).map((d) => ({ value: d.path, label: `${d.number}. ${d.name}` }))} />,
  };
}
export const CardProblem = ({ choice }) => (
  <>
    {choice.error && <Note kind="warn">The SD card cannot be read: {choice.error}</Note>}
    {!choice.error && choice.loading && <Loading text="Looking at the SD card" />}
    {!choice.error && !choice.loading && choice.empty && <Note>No values are saved on the card yet. The page Data log sets what is saved and how often.</Note>}
  </>
);

const SIZE = 10;
function CardFiles({ busy, onOpen }) {
  const choice = useDeviceChoice();
  const files = useCard("files", choice.device?.path);
  const [days, setDays] = useState({ from: "", to: "" });
  const [ticked, setTicked] = useState([]);
  const [page, setPage] = useState(1);
  const list = (files.list || []).filter((f) => (!days.from || f.day >= days.from) && (!days.to || (f.day && f.day <= days.to)));
  const here = Math.min(page, Math.max(1, Math.ceil(list.length / SIZE)));
  const shown = list.slice((here - 1) * SIZE, here * SIZE);
  const chosen = list.filter((f) => ticked.includes(f.path));
  const all = list.length > 0 && chosen.length === list.length;
  const open = (some) => onOpen(some, { device: choice.device.name, group: choice.groupName });
  return (
    <div className="space-y-4">
      <CardProblem choice={choice} />
      {!choice.error && !choice.empty && choice.groups.list && (
        <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
          {choice.groupPick}
          {choice.devicePick}
          <Field label="From" type="date" value={days.from} max={days.to || undefined} onChange={(from) => { setDays({ ...days, from }); setPage(1); }} />
          <Field label="To" type="date" value={days.to} min={days.from || undefined} onChange={(to) => { setDays({ ...days, to }); setPage(1); }} />
        </div>
      )}
      {files.error && <Note kind="error">{files.error}</Note>}
      {files.list && (
        <div>
          <Table
            head={["", "Day", "File", "Size", ""]}
            right={[3]}
            empty="No files in this period"
            rows={shown.map((f) => [
              <input
                key="t" type="checkbox" className="h-5 w-5 accent-accent" aria-label={`Choose ${f.name}`} checked={ticked.includes(f.path)}
                onChange={(e) => setTicked(e.target.checked ? [...ticked, f.path] : ticked.filter((p) => p !== f.path))}
              />,
              f.day ? dayText(f.day) : "Clock was not set",
              f.name,
              sizeText(f.size),
              <span key="o" className="flex justify-end"><Btn kind="light" aria-label={`Open ${f.name}`} disabled={busy} onClick={() => open([f])}>OPEN</Btn></span>,
            ])}
          />
          <Pager page={here} size={SIZE} total={list.length} onChange={setPage} />
          {list.length > 1 && (
            <div className="flex flex-wrap items-center gap-2 mt-3">
              <Btn disabled={!chosen.length || chosen.length > FILES_MOST} busy={busy} onClick={() => open(chosen)}>
                {chosen.length ? `OPEN ${chosen.length} TOGETHER` : "OPEN CHOSEN FILES"}
              </Btn>
              <Btn kind="light" onClick={() => setTicked(all ? [] : list.map((f) => f.path))}>{all ? "CHOOSE NONE" : `CHOOSE ALL ${list.length}`}</Btn>
              {chosen.length > FILES_MOST && <span className="text-sm text-bad-ink">Up to {FILES_MOST} files can be opened together.</span>}
            </div>
          )}
        </div>
      )}
    </div>
  );
}

/** onOpen(files, { device, group }) */
export default function FileChooser({ busy, onOpen }) {
  return (
    <Card title="SD card of the device" Icon={FiHardDrive} note="Open one day, or several days of a device together">
      <CardFiles busy={busy} onOpen={onOpen} />
    </Card>
  );
}
