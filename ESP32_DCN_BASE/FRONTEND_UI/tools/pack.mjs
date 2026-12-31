// Builds the web pages into ../SERVER: index.html, scripts.gz and styles.gz, the names the firmware serves.
// Images are inside the script, so nothing else is needed. Run: npm run pack
import { build } from "vite";
import { mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { gzipSync } from "node:zlib";

const TMP = "build/pack";
const OUT = "../SERVER"; // main/CMakeLists.txt makes storage.bin from this folder
await build({
  logLevel: "warn",
  build: {
    outDir: TMP,
    emptyOutDir: true,
    copyPublicDir: false,
    assetsInlineLimit: 1e6,
    chunkSizeWarningLimit: 5000,
    rollupOptions: { output: { inlineDynamicImports: true, entryFileNames: "scripts.js", assetFileNames: "[name][extname]" } },
  },
});
const files = readdirSync(TMP);
const css = files.filter((f) => f.endsWith(".css"));
const extra = files.filter((f) => !["index.html", "scripts.js", ...css].includes(f));
if (css.length !== 1 || extra.length) throw new Error(`Unexpected build output: ${files.join(", ")}`);
// The folder SETUP stays: its JSON files are written by hand.
mkdirSync(OUT, { recursive: true });
for (const f of readdirSync(OUT, { withFileTypes: true })) if (f.isFile()) rmSync(`${OUT}/${f.name}`);
writeFileSync(`${OUT}/scripts.gz`, gzipSync(readFileSync(`${TMP}/scripts.js`), { level: 9 }));
writeFileSync(`${OUT}/styles.gz`, gzipSync(readFileSync(`${TMP}/${css[0]}`), { level: 9 }));
const html = readFileSync(`${TMP}/index.html`, "utf8").replace("/scripts.js", "/scripts.gz").replace(`/${css[0]}`, "/styles.gz");
if (!html.includes("/scripts.gz") || !html.includes("/styles.gz")) throw new Error("index.html does not point to the packed files");
writeFileSync(`${OUT}/index.html`, html);
let total = 0;
for (const f of readdirSync(OUT, { recursive: true }).sort()) {
  if (!statSync(`${OUT}/${f}`).isFile()) continue;
  const { size } = statSync(`${OUT}/${f}`);
  total += size;
  console.log(f.padEnd(30), `${(size / 1024).toFixed(1)} KB`);
}
console.log("Total".padEnd(30), `${(total / 1024).toFixed(1)} KB`);
