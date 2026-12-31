// The template of each kind of slave on the home page. Every file in ./kinds is one kind and is found by itself:
// a new kind is one new file, and no other file has to be changed. A file exports
//   view = { id, label, Icon, match }   match(tools) answers how well it fits: 0 not at all, the highest number wins
//   slides(tools, others)               the slides of the template, in their order. others: slaves that this template also shows,
//                                       such as the energy meters of the water controller:
//     { title, points, show, graph?, always? }
//       points  the values that the slide shows. Without any of them the slide is left out, except with always: true
//       show    what is drawn, made with ./graphics.jsx
//       graph   which values come first in the graphs (only the first slide, else its values)
// Values of the slave that are on no slide come by themselves on the slides "More values".
import { FiCpu } from "react-icons/fi";
import MoreValues from "./MoreValues";
import { createElement } from "react";
import { canDraw } from "../lib/history";
import { toolsFor } from "./tools";

const files = import.meta.glob("./kinds/*.jsx", { eager: true });
export const VIEWS = Object.values(files)
  .filter((f) => f.view && f.slides)
  .map((f) => ({ Icon: FiCpu, ...f.view, slides: f.slides }))
  .sort((a, b) => a.label.localeCompare(b.label));

/** The kind that the person chose at the device, or else the one that fits its values best. */
export const viewOf = (device) => {
  const chosen = VIEWS.find((v) => v.id === device.VIEW);
  if (chosen) return chosen;
  const tools = toolsFor(device);
  return VIEWS.map((v) => ({ v, fit: v.match(tools) })).reduce((a, b) => (b.fit > a.fit ? b : a)).v;
};

const ON_A_SLIDE = 6;
/** All slides of a device: those of its template, then the extra values of its own. */
export const slidesOf = (device, view, others = []) => {
  const list = view.slides(toolsFor(device), others)
    .map((s) => ({ ...s, points: s.points.filter(Boolean) }))
    .filter((s) => s.always || s.points.length);
  const shown = new Set(list.flatMap((s) => s.points.map((p) => p.NAME)));
  const rest = device.POINTS.filter((p) => !shown.has(p.NAME));
  const count = Math.ceil(rest.length / ON_A_SLIDE);
  for (let i = 0; i < count; i++) {
    const points = rest.slice(i * ON_A_SLIDE, (i + 1) * ON_A_SLIDE);
    const title = list.length ? "More values" : "Values";
    list.push({ title: count > 1 ? `${title}, ${i + 1} of ${count}` : title, points, extra: true, show: createElement(MoreValues, { points }) });
  }
  return list;
};
/** The values in the order of the template, those of its graph first. For the graphs that come by themselves. */
export const graphOrder = (slides) => {
  const own = slides.filter((s) => !s.extra);
  return [...new Set([...(own[0]?.graph || []), ...own.flatMap((s) => s.points)].filter((p) => p && canDraw(p)).map((p) => p.NAME))];
};
