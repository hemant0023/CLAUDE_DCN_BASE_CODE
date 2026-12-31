// What some settings pages show beside their form: tests, scans, the clock, logos and the state of links.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { FiSearch } from "react-icons/fi";
import { Badge, Btn, Card, Facts, Field, Grid, Note, ResourceState, Table, num, useConfirm } from "../../ui";
import { errorText, may, send, sendNow, useResource } from "../../lib/api";
import { loadBranding } from "../../lib/branding";
import { words, sentence } from "../../lib/labels";
import { stateRows } from "./TopicPage";
import { useRestart } from "../RestartBar";

/** A button that starts a long test on the device and shows how it ended. */
export const TestButton = ({ url, body = {}, label, disabled }) => {
  const [state, setState] = useState(null);
  const run = async () => {
    setState({ busy: true });
    try {
      const answer = await send("POST", url, body);
      setState({ kind: "good", text: sentence(answer.MESSAGE) || "Done" });
    } catch (e) {
      setState({ kind: "error", text: errorText(e) });
    }
  };
  return (
    <div className="space-y-3">
      <Btn kind="light" busy={state?.busy} disabled={disabled} onClick={run}>{label}</Btn>
      {state?.text && <Note kind={state.kind}>{state.text}</Note>}
    </div>
  );
};

export const ServerTest = ({ url }) =>
  may("SERVER", "CONFIGURE") && (
    <Card title="Test" note="Uses the saved settings, so save first">
      <TestButton url={url} label="TEST THE CONNECTION" />
    </Card>
  );

/* ---------- WiFi ---------- */
/** Networks in range. onUse puts the name into the form. */
export const WifiScan = ({ onUse }) => {
  const [found, setFound] = useState(null);
  const [busy, setBusy] = useState(false);
  const scan = async () => {
    setBusy(true);
    try {
      await send("POST", "/wifi/scan", {});
      const { data } = await axios.get("/wifi/scan");
      setFound([...data.DATA.NETWORKS].sort((a, b) => b.SIGNAL_DBM - a.SIGNAL_DBM));
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy(false);
  };
  return (
    <Card title="Networks in range" Icon={FiSearch} actions={may("NETWORK", "CONTROL") && <Btn kind="light" busy={busy} onClick={scan}>SCAN</Btn>}>
      {found ? (
        <Table
          head={["Network", "Signal", "Channel", "Password", ""]}
          empty="No network found"
          max="max-h-[420px]"
          rows={found.map((n, i) => [
            n.SSID || "Hidden network",
            `${n.SIGNAL_DBM} dBm (${n.SIGNAL_PERCENT} %)`,
            n.CHANNEL,
            n.PASSWORD_NEEDED ? "Needed" : "Open",
            n.SSID && onUse ? <Btn key={i} kind="light" onClick={() => onUse(n.SSID)}>USE</Btn> : "",
          ])}
        />
      ) : (
        <p className="text-sm text-mute">Scan to see the networks that the device can reach.</p>
      )}
    </Card>
  );
};

/* ---------- connection choice ---------- */
export const Links = ({ state }) => (
  <Card title="Ways to the server">
    <Table
      head={["Way", "State", ""]}
      rows={(state.LINKS || []).map((l) => [
        words(l.TYPE),
        <Badge key="b" kind={l.CONNECTED ? "good" : l.STATUS === "OFF" ? "off" : "warn"}>{sentence(l.STATUS)}</Badge>,
        l.TYPE === state.ACTIVE ? "In use now" : "",
      ])}
    />
    <h3 className="font-semibold mt-5 mb-2">Messages kept for later</h3>
    <Table
      head={["For", "State", "Bytes waiting", "Kept", "Sent", "Lost"]}
      right={[2, 3, 4, 5]}
      rows={["MQTT", "HTTP"].map((k) => {
        const s = state[`STORED_${k}`] || {};
        return [k, sentence(s.STATUS), num(s.BYTES), num(s.KEPT), num(s.SENT), num(s.LOST)];
      })}
    />
  </Card>
);

/* ---------- GSM ---------- */
export const GsmParts = () => {
  const r = useResource("/gsm/state", { poll: 10000 });
  const [to, setTo] = useState("");
  const [text, setText] = useState("Test message");
  return (
    <>
      <Card title="Module">
        <ResourceState r={r} what="the state of the module" />
        {r.data && <Facts rows={stateRows(r.data)} />}
      </Card>
      {may("NETWORK", "CONFIGURE") && (
        <Card title="Send a test SMS" note="Your operator can charge for it">
          <Grid cols="sm:grid-cols-2">
            <Field label="Phone number" type="tel" value={to} onChange={setTo} hint="With country code, such as +91 9812345678" />
            <Field label="Text" value={text} onChange={setText} maxLength={160} />
          </Grid>
          <div className="mt-4"><TestButton url="/gsm/sms" body={{ NUMBER: to, TEXT: text }} label="SEND SMS" disabled={!to || !text} /></div>
        </Card>
      )}
    </>
  );
};

/* ---------- clock ---------- */
const two = (n) => String(n).padStart(2, "0");
const localText = (d) => `${d.getFullYear()}-${two(d.getMonth() + 1)}-${two(d.getDate())}T${two(d.getHours())}:${two(d.getMinutes())}:${two(d.getSeconds())}`;
export const SetClock = ({ reload }) => {
  const [text, setText] = useState("");
  if (!may("CLOCK", "CONTROL")) return null;
  const set = async (DATE_TIME) => {
    if (await sendNow("POST", "/clock/set", { DATE_TIME })) reload();
  };
  return (
    <Card title="Set the clock by hand" note="The time of day at the device's time zone">
      <div className="flex flex-wrap items-end gap-3">
        <Field label="Date and time" type="datetime-local" step="1" value={text} onChange={setText} />
        <Btn kind="light" disabled={!text} onClick={() => set(text.length === 16 ? `${text}:00` : text)}>SET</Btn>
        <Btn kind="light" onClick={() => set(localText(new Date()))}>TAKE THE TIME OF THIS COMPUTER</Btn>
      </div>
    </Card>
  );
};

/* ---------- display ---------- */
export const DisplayPreview = ({ state }) => (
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

/* ---------- branding ---------- */
const LOGO_MAX = 100 * 1024;
const LogoBox = ({ title, url, set, number, dark, reload }) => {
  const [busy, setBusy] = useState(false);
  const [dialog, ask] = useConfirm();
  const change = may("BRANDING", "CONFIGURE");
  const after = () => {
    loadBranding();
    reload();
  };
  const upload = async (file) => {
    if (!file) return;
    if (file.size > LOGO_MAX) {
      toast.error("The picture is larger than 100 KB");
      return;
    }
    setBusy(true);
    try {
      await axios.post(url, file, { headers: { "Content-Type": file.type || "application/octet-stream" }, timeout: 60000 });
      toast.success("Logo saved");
      after();
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy(false);
  };
  return (
    <div className="space-y-3">
      {dialog}
      <h3 className="font-semibold text-sm">{title}</h3>
      <div className={`h-28 grid place-items-center rounded-box border border-line p-3 ${dark ? "bg-[#0d0e18]" : "bg-white"}`}>
        {set ? <img src={`/api/v1${url}?N=${number}`} alt={title} className="max-h-full max-w-full object-contain" /> : <span className="text-sm text-gray-500">No picture</span>}
      </div>
      {change && (
        <div className="flex flex-wrap gap-2 items-end">
          <Field
            label="PNG, JPEG or WebP, up to 100 KB"
            type="file"
            accept="image/png,image/jpeg,image/webp"
            value={undefined}
            disabled={busy}
            onChange={() => {}}
            onClick={(e) => { e.currentTarget.value = ""; }}
            onInput={(e) => upload(e.target.files?.[0])}
          />
          {set && (
            <Btn
              kind="light"
              busy={busy}
              onClick={() => ask({ title: "Delete this logo?", text: "The pages show a neutral sign then.", yes: "DELETE", danger: true, run: async () => (await sendNow("DELETE", url)) && after() })}
            >
              DELETE
            </Btn>
          )}
        </div>
      )}
    </div>
  );
};
export const Logos = ({ state, reload }) => (
  <Card title="Logo">
    <Grid cols="sm:grid-cols-2">
      <LogoBox title="Logo" url="/branding/logo" set={state.LOGO_SET} number={state.LOGO_NUMBER} reload={reload} />
      <LogoBox title="Second logo for dark mode" url="/branding/logo-dark" set={state.LOGO_DARK_SET} number={state.LOGO_DARK_NUMBER} dark reload={reload} />
    </Grid>
  </Card>
);

/* ---------- alarms ---------- */
export const AlarmState = ({ state }) => (
  <>
    <Card title="Alarms now">
      <Table
        head={["Alarm", "State", "What"]}
        rows={(state.ALARMS || []).map((a) => [words(a.NAME), <Badge key="b" kind={a.ACTIVE ? "bad" : "good"}>{a.ACTIVE ? "Active" : "Good"}</Badge>, a.TEXT])}
      />
    </Card>
    <Card title="Messages">
      <Facts rows={[["Waiting", num(state.WAITING)], ["SMS", sentence(state.SMS)], ["Last SMS", state.LAST_SMS || "None yet"], ["Email", sentence(state.EMAIL)], ["Last email", state.LAST_EMAIL || "None yet"]]} />
      {may("ALARMS", "CONTROL") && (
        <div className="grid sm:grid-cols-2 gap-4 mt-4">
          <TestButton url="/alarms/test" body={{ WAY: "SMS" }} label="SEND A TEST SMS" />
          <TestButton url="/alarms/test" body={{ WAY: "EMAIL" }} label="SEND A TEST EMAIL" />
        </div>
      )}
    </Card>
  </>
);

/* ---------- device ---------- */
export const RestartCard = () => {
  const [dialog, ask] = useConfirm();
  const [view, restart] = useRestart();
  if (!may("DEVICE", "CONTROL")) return null;
  return (
    <Card title="Restart" note="Measuring and control stop for some seconds">
      {dialog}
      {view}
      <Btn kind="red" onClick={() => ask({ title: "Restart the device?", text: "Measuring and control stop for some seconds.", yes: "RESTART", danger: true, run: () => restart() })}>
        RESTART DEVICE
      </Btn>
    </Card>
  );
};
