// Debug: the messages of the device and the raw bytes on each serial port, like a serial monitor. It only listens.
import { useEffect, useRef, useState } from "react";
import axios from "axios";
import { FiTool } from "react-icons/fi";
import { Badge, Btn, Card, Check, Field, Grid, Note, Page, Pick, Tabs, saveFile } from "../ui";
import { errorText, may, sendNow } from "../lib/api";
import { portText } from "../lib/lists";
import { TopicBody } from "../components/TopicPage";

export const page = {
  to: "/debug", label: "Debug", note: "Messages and raw bytes", Icon: FiTool, need: "DEBUG", group: "SETTINGS", section: "Service", order: 74,
};

const DEBUG = {
  path: "/debug", module: "DEBUG", state: false,
  sections: [
    { title: "Debug on this page", fields: ["ENABLED", "LEVEL"] },
    { title: "Which parts write messages", fields: ["TCA_DEBUG", "UART_DEBUG", "MODBUS_DEBUG", "SYSTEM_DEBUG", "HTTP_SERVER_DEBUG", "MQTT_DEBUG", "REPORT_DEBUG", "HEAP_DEBUG", "WDT_DEBUG", "MDNS_DEBUG", "PROFILE_DEBUG", "SOFT_ALARM_DEBUG", "DATE_TIME_DEBUG"] },
  ],
};

const KEEP = 3000;
const LEVELS = ["ERROR", "WARNING", "INFO", "DEBUG", "VERBOSE"];
const COLOURS = { ERROR: "text-red-300", WARNING: "text-amber-200", INFO: "text-gray-100", DEBUG: "text-gray-400", VERBOSE: "text-gray-400" };
const PORTS = ["RS232", "RS485_1", "RS485_2", "RS485_3", "RS485_4"];

const ascii = (hex) =>
  String(hex || "").trim().split(/\s+/).map((h) => parseInt(h, 16)).map((c) => (c >= 32 && c < 127 ? String.fromCharCode(c) : ".")).join("");
const clock = (ms) => {
  const s = Math.floor(ms / 1000);
  const p = (n, w = 2) => String(n).padStart(w, "0");
  return `${p(Math.floor(s / 3600))}:${p(Math.floor(s / 60) % 60)}:${p(s % 60)}.${p(ms % 1000, 3)}`;
};
// The device keeps the first bytes of a long message. BYTES is its full length.
const cut = (l) => {
  const kept = l.HEX ? l.HEX.trim().split(/\s+/).length : 0;
  return l.BYTES > kept ? ` ... (${l.BYTES} bytes, first ${kept} kept)` : "";
};
const lineText = (l, asText) => (l.KIND === "BUS"
  ? `${l.PORT} ${l.DIR}  ${l.HEX}${cut(l)}${asText ? `  |${ascii(l.HEX)}|` : ""}${l.TEXT ? `  ${l.TEXT}` : ""}`
  : `${l.TAG ? `${l.TAG}: ` : ""}${l.TEXT}`);

function Monitor() {
  const [info, setInfo] = useState({ known: false, enabled: false, error: "" });
  const [lines, setLines] = useState([]);
  const [lost, setLost] = useState(0);
  const [paused, setPaused] = useState(false);
  const [follow, setFollow] = useState(true);
  const [kind, setKind] = useState("ALL");
  const [port, setPort] = useState("ALL");
  const [level, setLevel] = useState("VERBOSE");
  const [find, setFind] = useState("");
  const [asText, setAsText] = useState(true);
  const [turn, setTurn] = useState(0);
  const after = useRef(0);
  const box = useRef(null);

  useEffect(() => {
    if (paused) return undefined;
    let timer;
    let live = true;
    const ask = async () => {
      let next = 1000;
      try {
        const { data } = await axios.get(`/debug/lines?AFTER=${after.current}`, { timeout: 10000 });
        if (!live) return;
        const d = data.DATA;
        if (d.NEXT < after.current) {
          // A smaller number than before means that the device has restarted.
          after.current = 0;
          setLines((l) => [...l, { SEQ: `restart${Date.now()}`, MS: 0, KIND: "LOG", LEVEL: "WARNING", TAG: "PAGE", TEXT: "The device has restarted" }]);
          next = 0;
        } else {
          after.current = d.NEXT;
          if (d.LINES.length) setLines((l) => [...l, ...d.LINES].slice(-KEEP));
          if (d.LOST) setLost((n) => n + d.LOST);
          if (d.LINES.length >= 50) next = 100; // more are waiting
        }
        setInfo({ known: true, enabled: d.ENABLED, error: "" });
        if (!d.ENABLED) next = 4000;
      } catch (e) {
        if (!live) return;
        setInfo((i) => ({ ...i, error: errorText(e) }));
        next = 4000;
      }
      timer = setTimeout(ask, next);
    };
    ask();
    return () => {
      live = false;
      clearTimeout(timer);
    };
  }, [paused, turn]);

  const words = find.toLowerCase();
  const shown = lines.filter(
    (l) =>
      (kind === "ALL" || l.KIND === kind) &&
      (port === "ALL" || l.PORT === port) &&
      (l.KIND === "BUS" || LEVELS.indexOf(l.LEVEL) <= LEVELS.indexOf(level)) &&
      (!words || lineText(l, true).toLowerCase().includes(words))
  );
  useEffect(() => {
    if (follow && box.current) box.current.scrollTop = box.current.scrollHeight;
  }, [shown.length, lines, follow]);

  const onOff = async () => {
    await sendNow("PUT", "/debug", { ENABLED: !info.enabled }, info.enabled ? "Debug is off" : "Debug is on");
    setTurn(turn + 1);
  };
  const [badge, state] = info.error ? ["bad", "No connection"] : !info.enabled ? ["off", "Off"] : paused ? ["warn", "Paused"] : ["good", "Live"];
  return (
    <div className="space-y-4">
      {info.error && <Note kind="error">{info.error}. Trying again.</Note>}
      {lost > 0 && <Note kind="warn">{lost} messages were lost because they came faster than they could be read. Choose a lower level at Settings.</Note>}
      <Card title="Messages" actions={<><Badge kind={badge}>{state}</Badge>{may("DEBUG", "CONFIGURE") && <Btn disabled={!info.known} onClick={onOff}>{info.enabled ? "STOP DEBUG" : "START DEBUG"}</Btn>}</>}>
        <Grid cols="grid-cols-2 md:grid-cols-4">
          <Pick label="Show" value={kind} onChange={setKind} options={[{ value: "ALL", label: "Messages and bytes" }, { value: "LOG", label: "Messages only" }, { value: "BUS", label: "Bytes only" }]} />
          <Pick label="Port" value={port} onChange={setPort} options={[{ value: "ALL", label: "All" }, ...PORTS.map((value) => ({ value, label: portText(value) }))]} />
          <Pick label="Level" value={level} onChange={setLevel} options={[{ value: "VERBOSE", label: "All" }, { value: "INFO", label: "Info and worse" }, { value: "WARNING", label: "Warnings and errors" }, { value: "ERROR", label: "Errors only" }]} />
          <Field label="Find" value={find} onChange={setFind} placeholder="Text or bytes" />
        </Grid>
      </Card>
      <div
        ref={box}
        tabIndex={0}
        aria-label="Messages"
        className="bg-gray-900 rounded-box p-3 h-[50vh] overflow-auto font-mono text-xs leading-5 focus-visible:outline focus-visible:outline-2 focus-visible:outline-accent"
      >
        {shown.slice(-1000).map((l) => (
          <div key={l.SEQ} className={`whitespace-pre-wrap break-all ${l.KIND === "BUS" ? "text-sky-200" : COLOURS[l.LEVEL] || COLOURS.INFO}`}>
            <span className="text-gray-400">{clock(l.MS)}</span> {l.KIND !== "BUS" && <b>{l.LEVEL}</b>} {lineText(l, asText)}
          </div>
        ))}
        {!shown.length && <div className="text-gray-300">{info.enabled ? "Waiting for messages" : "Debug is off"}</div>}
      </div>
      <div className="flex flex-wrap items-center gap-x-5 gap-y-2">
        <Check label="Follow the newest line" value={follow} onChange={setFollow} />
        <Check label="Show bytes as text too" value={asText} onChange={setAsText} />
        <span className="flex-1 text-sm text-mute">{shown.length} of {lines.length} lines</span>
        <Btn kind="light" disabled={!info.enabled && !paused} onClick={() => setPaused(!paused)}>{paused ? "CONTINUE" : "PAUSE"}</Btn>
        <Btn kind="light" disabled={!lines.length} onClick={() => { setLines([]); setLost(0); }}>CLEAR</Btn>
        <Btn
          kind="light"
          disabled={!shown.length}
          onClick={() => saveFile("debug.txt", shown.map((l) => `${clock(l.MS)} ${l.KIND === "BUS" ? "" : l.LEVEL} ${lineText(l, true)}`).join("\r\n"), "text/plain")}
        >
          SAVE TO FILE
        </Btn>
      </div>
    </div>
  );
}

export default function Debug() {
  const [tab, setTab] = useState("LINES");
  return (
    <Page title="Debug" note="Messages of the device and the raw bytes on each serial port">
      <Tabs tabs={[{ id: "LINES", label: "Messages" }, { id: "SETTINGS", label: "Settings" }]} value={tab} onChange={setTab} />
      {tab === "LINES" ? <Monitor /> : <TopicBody topic={DEBUG} path={DEBUG.path} />}
    </Page>
  );
}
