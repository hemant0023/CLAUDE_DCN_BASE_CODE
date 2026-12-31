// The water controller: level, float sensors and motors now, and its settings.
import { useState } from "react";
import { Link } from "react-router-dom";
import { Badge, Btn, Card, Facts, Note, Page, ResourceState, Table, Tabs, num, useConfirm } from "../ui";
import { may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { uptimeText } from "../lib/device";
import { TopicBody } from "./Settings/TopicPage";
import { WATER } from "./Settings/topics";

const MODES = { AUTO: "good", MANUAL: "warn", OFF: "off" };

/** The tank from the side, with its float sensors and warning levels. */
export const Tank = ({ w, small }) => {
  const top = w.MAX_LEVEL || 1;
  const known = w.LEVEL !== null && w.LEVEL !== undefined;
  const at = (level) => `${Math.min(100, Math.max(0, (level / top) * 100))}%`;
  const wet = (w.SENSORS || []).filter((s) => s.WET).map((s) => s.LEVEL);
  const shown = known ? w.LEVEL : Math.max(0, ...wet);
  return (
    <div className="flex gap-3 items-stretch">
      <div
        className={`relative flex-1 min-w-0 border-2 border-t-0 border-line rounded-b-xl overflow-hidden bg-panel ${small ? "h-32" : "h-64"}`}
        role="img"
        aria-label={known ? `Level ${w.LEVEL} ft of ${top} ft` : `Water at least at ${shown} ft`}
      >
        <div className="absolute inset-x-0 bottom-0 bg-water transition-[height] duration-700" style={{ height: at(shown) }} />
        {!small && (
          <>
            <div className="absolute inset-x-0 border-t-2 border-dashed border-warn" style={{ bottom: at(w.HIGH_LEVEL) }} />
            <div className="absolute inset-x-0 border-t-2 border-dashed border-bad" style={{ bottom: at(w.CRITICAL_LEVEL) }} />
          </>
        )}
        {(w.SENSORS || []).map((s) => (
          <span
            key={s.NUMBER}
            title={`Sensor ${s.NUMBER}, ${s.LEVEL} ft`}
            className={`absolute left-3 h-4 w-4 -mb-2 rounded-full border-2 border-white ${s.WET ? "bg-accent" : "bg-gray-400"}`}
            style={{ bottom: at(s.LEVEL) }}
          />
        ))}
      </div>
      {!small && (
        <div className="relative w-28 text-xs text-mute tabular-nums" aria-hidden="true">
          <span className="absolute -translate-y-0 text-bad-ink" style={{ bottom: at(w.CRITICAL_LEVEL) }}>{w.CRITICAL_LEVEL} ft critical</span>
          <span className="absolute translate-y-full text-warn-ink" style={{ bottom: at(w.HIGH_LEVEL) }}>{w.HIGH_LEVEL} ft high</span>
          <span className="absolute bottom-0">0 ft</span>
        </div>
      )}
    </div>
  );
};

function Motors({ w, reload }) {
  const [dialog, ask] = useConfirm();
  const [busy, setBusy] = useState(0);
  const remote = may("WATER", "CONTROL") && w.REMOTE_ENABLED && w.MODE === "MANUAL";
  const set = async (m, ON) => {
    setBusy(m.NUMBER);
    if (await sendNow("POST", "/water/motor", { MOTOR: m.NUMBER, ON })) await reload();
    setBusy(0);
  };
  const doing = (m) => {
    if (m.ON) return <Badge kind="good">Runs</Badge>;
    return m.WAIT_S > 0 ? <Badge kind="wait">Starts in {m.WAIT_S} s</Badge> : <Badge>Off</Badge>;
  };
  return (
    <Card title="Motors">
      {dialog}
      <Table
        head={["Motor", "State", "Starts at", "Stops at", "Today", "In all", "Starts", ""]}
        right={[2, 3, 4, 5, 6]}
        rows={w.MOTORS.map((m) => [
          <b key="n">Motor {m.NUMBER}</b>,
          <span key="s">{doing(m)}{m.REMOTE && <span className="block text-xs text-mute mt-1">By order from here</span>}</span>,
          `${num(m.ON_LEVEL, 2)} ft`,
          w.SOURCE === "FLOAT_ONLY" ? "Its sensor" : `${num(m.OFF_LEVEL, 2)} ft`,
          uptimeText(m.TODAY_S),
          uptimeText(m.TOTAL_S),
          num(m.STARTS),
          remote && (m.ON || m.REMOTE ? (
            <Btn key="b" kind="red" busy={busy === m.NUMBER} onClick={() => set(m, false)}>STOP</Btn>
          ) : (
            <Btn
              key="b"
              busy={busy === m.NUMBER}
              onClick={() => ask({
                title: `Start motor ${m.NUMBER}?`,
                text: "MANUAL does not look at the water level. The motor stops by itself after the time in the settings.",
                yes: "START",
                danger: true,
                run: () => set(m, true),
              })}
            >
              START
            </Btn>
          )),
        ])}
      />
      {!remote && may("WATER", "CONTROL") && (
        <p className="text-sm text-mute mt-3">
          {w.REMOTE_ENABLED ? "Motors can be started from here only while the selector is at MANUAL." : "Starting motors from here is switched off in the settings."}
        </p>
      )}
    </Card>
  );
}

const Now = ({ r }) => {
  const w = r.data;
  if (!w) return <ResourceState r={r} what="the state of the water controller" />;
  if (!w.RUNNING) {
    return (
      <Note>
        The water controller does not run on this device. To use it, set the work of the device to water controller at{" "}
        <Link to="/device" className="font-semibold underline">Device</Link> and restart.
      </Note>
    );
  }
  return (
    <div className="space-y-4">
      {r.error && <Note kind="error">No new state: {r.error}</Note>}
      {w.ALARM && <Note kind="error"><b>{sentence(w.STATUS)}</b></Note>}
      {!w.MOTORS_ENABLED && <Note kind="warn">The motors are switched off in the settings. All relays stay off.</Note>}
      {w.SAFETY !== "CLOSED" && <Note kind="warn">Safety chain {w.SAFETY.toLowerCase()}. No motor can run.</Note>}
      <div className="grid menu:grid-cols-[minmax(0,2fr)_minmax(0,3fr)] gap-4 items-start">
        <Card title="Tank"><Tank w={w} /></Card>
        <Card title="State" actions={<Badge kind={MODES[w.MODE] || "bad"}>{sentence(w.MODE)}</Badge>}>
          <Facts
            rows={[
              ["State", sentence(w.STATUS)],
              ["Error number", w.ERROR || "None"],
              ["Level", w.LEVEL === null || w.LEVEL === undefined ? "Not measured" : `${num(w.LEVEL, 2)} ft`],
              ["Distance to the water", w.DISTANCE_CM === null || w.DISTANCE_CM === undefined ? "Not measured" : `${num(w.DISTANCE_CM, 1)} cm`],
              ["Safety chain", sentence(w.SAFETY)],
            ]}
          />
          <h3 className="font-semibold mt-5 mb-2">Float sensors</h3>
          <Table
            head={["Sensor", "At", "State"]}
            right={[1]}
            rows={w.SENSORS.map((s) => [`Sensor ${s.NUMBER}`, `${num(s.LEVEL, 2)} ft`, <Badge key="b" kind={s.WET ? "wait" : "off"}>{s.WET ? "Wet" : "Dry"}</Badge>])}
          />
        </Card>
      </div>
      <Motors w={w} reload={r.reload} />
    </div>
  );
};

export default function Water() {
  const r = useResource("/water/state", { poll: 2000 });
  const [tab, setTab] = useState("NOW");
  return (
    <Page title="Water controller" note="Level, sensors and motors">
      <Tabs tabs={[{ id: "NOW", label: "Now" }, { id: "SETTINGS", label: "Settings" }]} value={tab} onChange={setTab} />
      {tab === "NOW" ? <Now r={r} /> : (
        <>
          <Note kind="warn">Test each change first with the motors disconnected. Overload protection, emergency stop and dry-run protection must work without this device.</Note>
          <TopicBody topic={WATER} path={WATER.path} />
        </>
      )}
    </Page>
  );
}
