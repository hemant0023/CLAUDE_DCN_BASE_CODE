// Energy: all meters beside each other, who used the most, its share and its cost, and the days and months of one meter.
import { useState } from "react";
import { FiZap } from "react-icons/fi";
import { Bars, ChartCard, Donut, SERIES } from "../charts";
import EnergyBars from "../components/EnergyBars";
import { SlaveName, SlaveState } from "../components/KindDashboard";
import { Card, Note, Page, Pick, ResourceState, Table, Tabs } from "../ui";
import { may, useResource } from "../lib/api";
import { costText, kwh, momentText, useEnergy } from "../lib/energy";
import { numberText } from "../report/table";

export const page = {
  to: "/energy", label: "Energy meter dashboard", note: "Energy, share and cost of all meters", Icon: FiZap, need: "ENERGY", group: "MAIN", order: 32,
  operation: "ENERGY_METER",
};

const PERIODS = [{ id: "TODAY", label: "Today" }, { id: "YESTERDAY", label: "Yesterday" }, { id: "MONTH", label: "This month" }, { id: "LAST_MONTH", label: "Last month" }];
/** A meter keeps its colour in every period. More meters than colours are one part together. */
const partsOf = (list, sorted) => {
  const most = SERIES.length - 1;
  const colour = (m) => SERIES[list.indexOf(m)];
  if (list.length <= SERIES.length) return sorted.map((m) => ({ name: m.NAME, value: m.used, color: colour(m) }));
  return [...sorted.slice(0, most).map((m, i) => ({ name: m.NAME, value: m.used, color: SERIES[i] })), { name: "Others", value: sorted.slice(most).reduce((a, m) => a + m.used, 0), color: "var(--mute)" }];
};

export default function Energy() {
  const r = useEnergy();
  const live = useResource(may("DEVICES") ? "/devices/live" : null, { poll: 60000 });
  const [period, setPeriod] = useState("MONTH");
  const [chosen, setChosen] = useState(0);
  const all = (r.data?.ITEMS || []).map((m) => ({ ...m, used: m[period] }));
  const meters = (live.data?.ITEMS || []).filter((d) => d.CATEGORY === "ENERGY_METER");
  const never = meters.filter((d) => !all.some((m) => m.DEVICE === d.NUMBER)); // set up, but not read yet
  const nameOf = (m) => {
    const d = meters.find((x) => x.NUMBER === m.DEVICE);
    return d ? <span key="n"><SlaveName d={d} />{(d.STATE === "LOST" || d.BLOCKED) && <span className="block mt-1"><SlaveState d={d} /></span>}</span> : m.NAME;
  };
  const known = all.filter((m) => typeof m.used === "number");
  const sorted = [...known].sort((a, b) => b.used - a.used);
  const sum = known.reduce((a, m) => a + m.used, 0);
  const price = r.data?.PRICE > 0;
  const parts = partsOf(known, sorted);
  const label = PERIODS.find((p) => p.id === period).label.toLowerCase();
  const number = all.some((m) => m.DEVICE === chosen) ? chosen : all[0]?.DEVICE;
  return (
    <Page wide title="Energy meter dashboard" note="All energy meters beside each other">
      <ResourceState r={r} what="the energy" />
      {r.data && !all.length && <Note>{never.length ? "No energy meter has answered yet." : "No energy meter was read yet."}</Note>}
      {never.length > 0 && (
        <Card title="Meters without a reading" note="They are set up, but the device has no value of them yet">
          <Table head={["Meter", "Communication"]} rows={never.map((d) => [<SlaveName key="n" d={d} />, <SlaveState key="s" d={d} />])} />
        </Card>
      )}
      {all.length > 0 && (
        <>
          <Tabs value={period} onChange={setPeriod} tabs={PERIODS} />
          {!known.length && <Note>There is nothing for this period yet. Days and months are counted as soon as the clock is set.</Note>}
          {sum > 0 && (
            <div className="grid lg:grid-cols-2 gap-4 items-start">
              <ChartCard title={`Energy ${label} in kWh`} note={known.length > 1 ? `${sorted[0].NAME} used the most` : undefined}>
                <Bars rows={parts} format={(v) => numberText(v, 1)} label="Energy of the meters" />
              </ChartCard>
              <ChartCard title={`Share of each meter ${label}`}><Donut rows={parts} total="kWh" format={(v) => numberText(v, 1)} label="Share of the meters" /></ChartCard>
            </div>
          )}
          <Card title="Meters" note={price ? `One kWh costs ${r.data.CURRENCY} ${numberText(r.data.PRICE, 2)}` : "The cost is shown when a price is set in Settings, Report header and footer"}>
            <Table
              head={["Meter", "Used", "Share", ...(price ? ["Cost"] : []), "Counter of the meter", "Highest power", "At"]} right={price ? [1, 2, 3, 4, 5] : [1, 2, 3, 4]}
              rows={[
                ...[...sorted, ...all.filter((m) => typeof m.used !== "number")].map((m) => [
                  nameOf(m), kwh(m.used), sum > 0 && typeof m.used === "number" ? `${numberText((m.used / sum) * 100, 1)} %` : "", ...(price ? [costText(m.used, r.data)] : []), kwh(m.COUNTER),
                  typeof m.MAX_KW === "number" ? `${numberText(m.MAX_KW, 2)} kW` : "Not known", typeof m.MAX_KW === "number" ? momentText(m.MAX_AT) : "",
                ]),
                ...(known.length > 1 ? [[<b key="s">Together</b>, <b key="k">{kwh(sum)}</b>, "", ...(price ? [<b key="c">{costText(sum, r.data)}</b>] : []), "", "", ""]] : []),
              ]}
            />
          </Card>
          <Card title="Days and months">
            <div className="space-y-4">
              {all.length > 1 && <div className="max-w-xs"><Pick label="Meter" value={number} onChange={(v) => setChosen(+v)} options={all.map((m) => ({ value: m.DEVICE, label: m.NAME }))} /></div>}
              <EnergyBars key={number} number={number} height={240} />
            </div>
          </Card>
        </>
      )}
    </Page>
  );
}
