// The energy of one meter for each day or month as columns, with the highest power of each.
import { useState } from "react";
import { ChartCard, Columns } from "../charts";
import { ResourceState, Tabs } from "../ui";
import { costText, dateText, momentText, useMeter } from "../lib/energy";
import { numberText } from "../report/table";

const TABS = [{ id: "DAYS", label: "Days" }, { id: "MONTHS", label: "Months" }];

export default function EnergyBars({ number, height = 170 }) {
  const r = useMeter(number);
  const [kind, setKind] = useState("DAYS");
  const rows = r.meter?.[kind] || []; // the newest first
  const inOrder = [...rows].reverse();
  const price = r.data?.PRICE > 0;
  return (
    <div className="space-y-3" data-energy-bars>
      <Tabs value={kind} onChange={setKind} tabs={TABS} />
      <ResourceState r={r} what="the energy" />
      {r.meter && !rows.length && <p className="text-sm text-mute">The days are counted as soon as the clock is set.</p>}
      {rows.length > 0 && (
        <ChartCard
          title={kind === "DAYS" ? "Energy of each day in kWh" : "Energy of each month in kWh"}
          table={{ head: [kind === "DAYS" ? "Day" : "Month", "kWh", ...(price ? ["Cost"] : []), "Highest kW", "At"], rows: rows.map((x) => [dateText(x[0]), numberText(x[1], 2), ...(price ? [costText(x[1], r.data)] : []), x[2] === null ? "" : numberText(x[2], 2), x[3] ? momentText(x[3]) : ""]) }}
        >
          <Columns height={height} labels={inOrder.map((x) => dateText(x[0]))} series={[{ name: "kWh", values: inOrder.map((x) => x[1]) }]} format={(v) => `${numberText(v, 1)} kWh`} label="Energy" />
        </ChartCard>
      )}
    </div>
  );
}
