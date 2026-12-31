import { readFileSync } from "node:fs";
import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

const { version } = JSON.parse(readFileSync("package.json", "utf8"));
// npm run dev shows the pages from this computer with the data of a real device: DEVICE=https://192.168.1.50 npm run dev
const target = process.env.DEVICE || "https://192.168.4.1";
const proxy = {
  target,
  changeOrigin: true,
  secure: false, // the certificate of the device is its own
  ws: true,
  // The device takes requests only from its own address.
  configure: (p) => {
    const own = (request) => request.setHeader("Origin", target);
    p.on("proxyReq", own);
    p.on("proxyReqWs", own);
  },
};

export default defineConfig({
  plugins: [react()],
  // Shown on the About page.
  define: {
    "import.meta.env.UI_VERSION": JSON.stringify(version),
    "import.meta.env.UI_BUILT": JSON.stringify(new Date().toLocaleString("en-IN")),
  },
  server: { port: 5173, proxy: { "/api": proxy } },
});
