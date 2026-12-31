// The tabs of the DCN configuration. Every page with `tab` in its `page` is one of them, see lib/pages.js.
// They are real pages, so each one keeps its own file and asks before unsaved changes are lost.
import { NavLink } from "react-router-dom";
import { usePages } from "../lib/pagesContext";

export default function PageTabs() {
  const { pages, here } = usePages();
  const tabs = pages.filter((p) => p.tab && !p.unused).sort((a, b) => a.tab - b.tab);
  // Somebody who may not configure the device sees such a page without the tabs.
  if (!here?.tab || !tabs.some((p) => p.group === "CONFIGURATION")) return null;
  return (
    <nav aria-label="DCN configuration" className="print:hidden max-w-[1320px] mx-auto mb-4 flex gap-1 overflow-x-auto border-b border-line">
      {tabs.map(({ to, label, tabLabel, Icon }) => (
        <NavLink
          key={to}
          to={to}
          className={({ isActive }) => `inline-flex items-center gap-2 px-3 min-h-[44px] text-sm whitespace-nowrap border-b-2 font-semibold ${isActive ? "border-accent text-accent" : "border-transparent text-mute hover:text-ink"}`}
        >
          <Icon aria-hidden="true" /> {tabLabel || label}
        </NavLink>
      ))}
    </nav>
  );
}
