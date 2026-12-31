// All pages of one group as tiles with a search. Used by the pages Settings and Configuration.
import { useState } from "react";
import { Link } from "react-router-dom";
import { Field, Page } from "../ui";
import { usePages } from "../lib/pagesContext";

export default function Overview({ group, title, note }) {
  const { pages } = usePages();
  const [find, setFind] = useState("");
  const items = pages.filter((p) => p.group === group && !p.hidden && `${p.label} ${p.note}`.toLowerCase().includes(find.trim().toLowerCase()));
  const sections = [...new Set(items.map((p) => p.section))];
  return (
    <Page title={title} note={note} actions={<div className="w-56"><Field label="Find" type="search" value={find} onChange={setFind} /></div>}>
      {sections.map((section) => (
        <section key={section || "ALL"} aria-label={section} className="space-y-2">
          {section && <h2 className="text-sm font-semibold text-mute">{section}</h2>}
          <ul className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-3">
            {items.filter((p) => p.section === section).map(({ to, label, note: text, Icon }) => (
              <li key={to}>
                <Link to={to} className="flex items-center gap-3 h-full border border-line rounded-card p-4 bg-bg card-lift hover:border-accent">
                  <span className="grid h-11 w-11 shrink-0 place-items-center rounded-card bg-tint text-accent"><Icon size={22} aria-hidden="true" /></span>
                  <span className="min-w-0">
                    <span className="block font-semibold">{label}</span>
                    <span className="block text-sm text-mute">{text}</span>
                  </span>
                </Link>
              </li>
            ))}
          </ul>
        </section>
      ))}
      {!items.length && <p className="text-sm text-mute">{find ? "No page fits this word." : "Your role may not open any of these pages."}</p>}
    </Page>
  );
}
