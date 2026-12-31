// PID dashboard: all PID controllers beside each other, with actual value, set value, output and the state of the profile.
import { FiThermometer } from "react-icons/fi";
import { ChartCard, Columns } from "../charts";
import KindDashboard, { SlaveName, SlaveState, answers } from "../components/KindDashboard";
import { RunState, outputOf } from "../components/PidRun";
import { Badge, Card, Table, num } from "../ui";
import { valueText } from "../ui/values";
import { slidesOf, viewOf } from "../deviceViews";
import { isGood } from "../deviceViews/tools";
import { may } from "../lib/api";
import { usePidRuns } from "../lib/pidRuns";

export const page = {
  to: "/pid-dashboard", label: "PID dashboard", note: "All PID controllers beside each other", Icon: FiThermometer, need: "DEVICES", group: "MAIN", order: 32.2,
  operation: "PID_CONTROLLER",
};

/** Actual and set value are found like on the card of the slave, so every maker fits. */
const valuesOf = (d) => {
  const [pv, sv] = slidesOf(d, viewOf(d)).find((s) => s.graph)?.graph || [];
  return { d, pv, sv, output: outputOf(d.POINTS) };
};
const shown = (p) => (isGood(p) ? <span className="whitespace-nowrap"><b>{valueText(p)}</b> {p.UNIT}</span> : "");

function Body({ list }) {
  const mayRuns = may("PID") || may("DEVICES");
  const { runs } = usePidRuns(mayRuns);
  const rows = list.map(valuesOf);
  const good = rows.filter((x) => answers(x.d) && isGood(x.pv) && isGood(x.sv));
  return (
    <>
      {good.length > 0 && (
        <ChartCard title={`Actual and set value${good[0].pv.UNIT ? ` in ${good[0].pv.UNIT}` : ""}`}>
          <Columns
            labels={good.map((x) => x.d.NAME)} stacked={false} format={(v) => num(v, good[0].pv.DECIMALS || 0)} label="Actual and set value of the controllers"
            series={[{ name: "Actual value", values: good.map((x) => x.pv.VALUE) }, { name: "Set value", values: good.map((x) => x.sv.VALUE) }]}
          />
        </ChartCard>
      )}
      <Card title="Controllers">
        <Table
          head={["Controller", "Communication", "Actual value", "Set value", "Difference", "Output", ...(mayRuns ? ["Profile", "Step"] : [])]} right={[2, 3, 4]}
          rows={rows.map(({ d, pv, sv, output }) => {
            const run = runs?.find((x) => x.DEVICE === d.NUMBER);
            const on = answers(d);
            return [
              <SlaveName key="n" d={d} />, <SlaveState key="s" d={d} />, on ? shown(pv) : "", on ? shown(sv) : "",
              on && isGood(pv) && isGood(sv) ? num(pv.VALUE - sv.VALUE, pv.DECIMALS || 0) : "",
              on && output && output.on !== null ? <Badge key="o" kind={output.on ? "good" : "off"}>{output.on ? "On" : "Off"}</Badge> : "",
              ...(mayRuns ? [runs && <RunState key="r" run={run} />, run && run.PROFILE > 0 ? `${run.STEP} / ${run.STEPS}` : ""] : []),
            ];
          })}
        />
      </Card>
    </>
  );
}
export default function PidDashboard() {
  return <KindDashboard title="PID dashboard" note={page.note} what="the PID controllers" kinds={["PID_CONTROLLER"]}>{(list) => <Body list={list} />}</KindDashboard>;
}
