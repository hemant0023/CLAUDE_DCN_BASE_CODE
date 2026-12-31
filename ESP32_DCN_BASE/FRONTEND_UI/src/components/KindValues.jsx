// The usual dashboard of a kind of slaves: the same reading of several slaves as a graph, then all values. For sensors, Modbus slaves, inputs and outputs.
import { Bars, ChartCard } from "../charts";
import { num } from "../ui";
import KindDashboard, { ValueRows, sameReading } from "./KindDashboard";

export default function KindValues(props) {
  return (
    <KindDashboard {...props}>
      {(list) => {
        const graphs = sameReading(list);
        return (
          <>
            {graphs.length > 0 && (
              <div className={`grid gap-4 items-start ${graphs.length > 1 ? "lg:grid-cols-2" : ""}`}>
                {graphs.map(({ name, unit, rows }) => {
                  const title = unit ? `${name} in ${unit}` : name;
                  return <ChartCard key={title} title={title}><Bars rows={rows} format={(v) => num(v, 2)} label={title} /></ChartCard>;
                })}
              </div>
            )}
            <ValueRows list={list} />
          </>
        );
      }}
    </KindDashboard>
  );
}
