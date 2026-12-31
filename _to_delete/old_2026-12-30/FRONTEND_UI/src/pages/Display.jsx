// What the LCD or OLED shows, with a preview.
import { FiMonitor } from "react-icons/fi";
import { Card } from "../ui";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/display", label: "Display", note: "LCD with 4 lines or OLED", Icon: FiMonitor, master: true, group: "SETTINGS", section: "This device", order: 54,
};

const DisplayPreview = ({ state }) => (
  <Card title="Preview" note={`Page ${state.PAGE} is on the display now. Empty pages are left out`}>
    <div className="grid sm:grid-cols-2 lg:grid-cols-4 gap-3">
      {(state.PREVIEW || []).map((lines, i) => (
        <pre key={i} className="rounded-box p-3 text-sm leading-6 overflow-hidden bg-[#123b63] text-[#e6f3ff]" aria-label={`Page ${i + 1}`}>
          {lines.map((l) => l.padEnd(20)).join("\n")}
        </pre>
      ))}
    </div>
  </Card>
);

const TOPIC = {
  path: "/display", module: "DISPLAY", title: "Display", note: "LCD with 4 lines or OLED", State: DisplayPreview, leave: ["PAGE"],
  fields: { DISPLAY_PAGES: { LABEL: "Pages and lines", HINT: "4 pages with 4 lines", ITEM_LABEL: (i) => `Page ${Math.floor(i / 4) + 1}, line ${(i % 4) + 1}` } },
};

export default function Display() {
  return <TopicPage topic={TOPIC} />;
}
