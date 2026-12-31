// Takes the text of each setting out of ../docs/SETTINGS.md, so the document and the pages say the same.
// Writes src/lib/labels.json: { "wifi": { "SSID": "Network name (SSID)" } }. Run: npm run labels
import { readFileSync, writeFileSync } from "node:fs";

const labels = {};
let topic = "";
for (const line of readFileSync(new URL("../../docs/SETTINGS.md", import.meta.url), "utf8").split(/\r?\n/)) {
  if (line.startsWith("## ")) {
    topic = /^## \/api\/v1\/([\w-]+)/.exec(line)?.[1] || "";
    continue;
  }
  const cells = line.split("|").map((c) => c.trim());
  const names = [...(cells[1] || "").matchAll(/`([A-Z0-9_]+)`/g)].map((m) => m[1]);
  // A line for several settings has one text for all of them: those texts are in src/lib/labels.js.
  if (topic && names.length === 1) (labels[topic] ||= {})[names[0]] = cells[2];
}
writeFileSync(new URL("../src/lib/labels.json", import.meta.url), `${JSON.stringify(labels, null, 1)}\n`);
console.log("labels.json:", Object.values(labels).reduce((n, t) => n + Object.keys(t).length, 0), "settings");
