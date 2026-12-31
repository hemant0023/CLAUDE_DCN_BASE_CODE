// Home: graphs with the values of all slaves, so they can be seen side by side. At first one graph for each unit that several have.
import { useState } from "react";
import { FiMaximize2, FiTrendingUp } from "react-icons/fi";
import { Card, Dialog } from "../ui";
import { graphOrder, slidesOf, viewOf } from "../deviceViews";
import { sharedGraphs } from "../lib/graphs";
import { canDraw, historyOf } from "../lib/history";
import GraphBoard, { GraphPreview } from "./DynamicGraph";
import { liveClock } from "./SlaveCard";

/** One list of times for all slaves. Each slave is read at its own moments, at the others it has no value (undefined). The values of a column are only put together when a graph asks for them. */
const together = (devices) => {
  const sources = devices.filter((d) => d.STATE !== "OFF").map((d) => ({ d, h: historyOf(d.NUMBER) }));
  const at = [...new Set(sources.flatMap((s) => s.h.at))].sort((a, b) => a - b);
  const groups = sources.map(({ d, h }) => {
    const same = h.at.length === at.length;
    const place = same ? null : new Map(h.at.map((t, i) => [t, i]));
    return {
      first: graphOrder(slidesOf(d, viewOf(d))).map((key) => `${d.NUMBER}.${key}`),
      columns: d.POINTS.filter(canDraw).map((p) => ({
        key: `${d.NUMBER}.${p.NAME}`, name: `${d.NAME}: ${p.LABEL || p.NAME}`, unit: p.UNIT, digits: p.DECIMALS || 0,
        get values() {
          const list = h.values[p.NAME] || [];
          return same ? list : at.map((t) => (place.has(t) ? list[place.get(t)] : undefined));
        },
      })),
    };
  });
  return { data: { at, columns: groups.flatMap((g) => g.columns) }, groups };
};

export default function AllSlaves({ devices }) {
  const [large, setLarge] = useState(false);
  const { data, groups } = together(devices);
  const graph = { data, save: "all", defaults: sharedGraphs(groups.filter((g) => g.columns.length)), xText: liveClock };
  return (
    <>
      {large && <Dialog wide="full" title="Graphs of all slaves" onClose={() => setLarge(false)}><GraphBoard {...graph} /></Dialog>}
      <Card className="card-lift" title="All slaves together" Icon={FiTrendingUp} note="Compare the slaves in one graph">
        <div role="button" tabIndex={0} aria-label="Open the graphs of all slaves" onClick={() => setLarge(true)} onKeyDown={(e) => e.key === "Enter" && setLarge(true)} className="relative block w-full cursor-zoom-in group" data-together>
          <GraphPreview {...graph} height={190} />
          <span className="absolute -top-1 right-0 h-7 w-7 grid place-items-center rounded bg-bg border border-line text-mute group-hover:text-accent"><FiMaximize2 size={14} /></span>
        </div>
      </Card>
    </>
  );
}
