// The menu beside every page. The pages name their own place in it, see lib/pages.js. Only what the role may see is shown.
import { Fragment, useState } from "react";
import { Link, useLocation } from "react-router-dom";
import { FiChevronDown } from "react-icons/fi";
import { may } from "../../lib/api";
import { GROUPS, usePages } from "../../lib/pagesContext";
import SlaveMenu from "./SlaveMenu";

const Entry = ({ item: { to, label, Icon }, here, onClick }) => (
  <li>
    <Link
      to={to}
      onClick={onClick}
      aria-current={here ? "page" : undefined}
      className={`relative flex items-center gap-2.5 px-3 min-h-[40px] rounded-box text-sm whitespace-nowrap transition-colors ${here ? "bg-accent text-onaccent font-semibold" : "text-ink hover:bg-tint"}`}
    >
      <Icon size={17} className="shrink-0" /> {label}
    </Link>
  </li>
);

const SHORT = 6;
const KEY = "DCN_MENU_OPEN";
const saved = () => {
  try {
    return JSON.parse(localStorage.getItem(KEY)) || {};
  } catch {
    return {};
  }
};

export default function Sidebar({ onChoose }) {
  const { pathname } = useLocation();
  const { pages } = usePages();
  const [open, setOpen] = useState(saved);
  const toggle = (id, on) => {
    const next = { ...open, [id]: on };
    setOpen(next);
    localStorage.setItem(KEY, JSON.stringify(next));
  };
  return (
    <nav aria-label="Pages" className="h-full overflow-y-auto overflow-x-hidden bg-panel border-r border-line px-2 py-3">
      {GROUPS.map((group) => {
        const items = pages.filter((p) => p.group === group.id && !p.hidden && (!p.unused || p.to === pathname));
        // A short list needs no headings.
        const heading = (i) => items.length > SHORT && items[i].section !== items[i - 1]?.section && items[i].section;
        const inside = items.some((p) => p.to === pathname);
        const folds = !!group.to;
        // The group of the open page is always unfolded, so the menu shows where one is.
        const shown = !folds || inside || open[group.id];
        if (!items.length) return null;
        return (
          <Fragment key={group.id}>
            <div className="mb-3">
              {group.label && !folds && <div className="px-3 py-1 text-xs font-semibold text-mute">{group.label}</div>}
              {folds && (
                <div className={`flex items-center rounded-box ${pathname === group.to && !items.some((p) => p.to === pathname) ? "bg-accent text-onaccent" : "text-mute"}`}>
                  <Link to={pages.some((p) => p.to === group.to) ? group.to : items[0].to} onClick={onChoose} className="flex-1 px-3 py-2 text-xs font-semibold hover:underline">{group.label}</Link>
                  <button
                    type="button"
                    aria-expanded={!!shown}
                    aria-label={`${shown ? "Fold" : "Unfold"} ${group.label}`}
                    disabled={inside}
                    onClick={() => toggle(group.id, !shown)}
                    className="h-10 w-10 grid place-items-center rounded-box enabled:hover:bg-tint disabled:opacity-40"
                  >
                    <FiChevronDown className={`transition-transform ${shown ? "rotate-180" : ""}`} />
                  </button>
                </div>
              )}
              {shown && (
                <ul>
                  {items.map((item, i) => (
                    <Fragment key={item.to}>
                      {heading(i) && <li className="px-3 pt-3 pb-1 text-xs text-mute">{item.section}</li>}
                      <Entry item={item} here={pathname === item.to} onClick={onChoose} />
                      {item.to === "/home" && pathname === "/home" && may("DEVICES") && <li><SlaveMenu onChoose={onChoose} /></li>}
                    </Fragment>
                  ))}
                </ul>
              )}
            </div>
          </Fragment>
        );
      })}
    </nav>
  );
}
