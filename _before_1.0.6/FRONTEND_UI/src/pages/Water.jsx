// The water controller: level, float sensors and motors now, and its settings.
import { useState } from "react";
import { Link, useSearchParams } from "react-router-dom";
import { MdOutlineWaterDrop } from "react-icons/md";
import { Badge, Btn, Card, Facts, Note, Page, ResourceState, Table, Tabs, num, useConfirm } from "../ui";
import { may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { uptimeText } from "../lib/device";
import Tank from "../components/Tank";
import { TopicBody } from "../components/TopicPage";

export const page = {
  to: "/water", label: "Water controller", note: "Tank, sensors and motors", Icon: MdOutlineWaterDrop, need: "WATER", group: "MAIN", order: 60,
  operation: "WATER_CONTROLLER",
};

const WATER = {
  path: "/water", module: "WATER", state: false,
  choices: { SOURCE: { FLOAT_ONLY: "Float sensors", ULTRASONIC_ONLY: "Measured level", COMBINED: "Both" }, LEVEL_FROM: { ULTRASONIC: "Ultrasonic sensor", DEVICE: "Connected device" } },
  sections: [
    { title: "Release", note: "These two work at once, all others after a restart", fields: ["MOTORS_ENABLED", "REMOTE_ENABLED"] },
    { title: "Sensors and motors", note: "C1 to C16 of the input and output module. 0: not used", fields: ["SOURCE", "SENSOR_COUNT", "MOTOR_COUNT", "EXPANDER_ADDRESS", "HARDWIRED_MANUAL", "SENSOR_PINS", "SENSOR_LEVELS", "SWITCH_PINS", "RELAY_PINS", "ON_SENSORS", "OFF_LEVELS"] },
    { title: "Selector, alarm and signal levels", fields: ["SELECTOR_MANUAL_PIN", "SELECTOR_AUTO_PIN", "ALARM_PIN", "INPUT_ACTIVE_LOW", "RELAY_ACTIVE_LOW", "ALARM_ACTIVE_LOW"] },
    { title: "Limits and times", fields: ["HIGH_LEVEL", "CRITICAL_LEVEL", "MAX_LEVEL", "MISMATCH_LEVEL", "MIN_OFF_S", "START_GAP_S", "REMOTE_TIME_S"] },
    { title: "Measured level", fields: ["LEVEL_FROM", "LEVEL_DEVICE", "LEVEL_POINT", "LEVEL_TIMEOUT_S", "TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"] },
    { title: "Safety chain", note: "GPIO numbers of the chip. No motor starts until all three are set", fields: ["GATE_PIN", "HEARTBEAT_PIN", "SAFETY_PIN"] },
  ],
  hide: (v) => {
    const measured = v.SOURCE !== "FLOAT_ONLY";
    const sonic = ["TRIG_PIN", "ECHO_PIN", "SENSOR_HEIGHT", "SAMPLE_COUNT", "MIN_VALID_SAMPLES", "OUTLIER_CM", "SOUND_SPEED"];
    return [...(v.LEVEL_FROM === "DEVICE" ? sonic : ["LEVEL_DEVICE", "LEVEL_POINT"]), ...(measured ? [] : ["OFF_LEVELS", "MISMATCH_LEVEL"])];
  },
};

const MODES = { AUTO: "good", MANUAL: "warn", OFF: "off" };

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
  const [tab, setTab] = useState(useSearchParams()[0].get("tab") || "NOW");
  return (
    <Page title="Water controller" note="Level, sensors and motors">
      {may("WATER", "CONFIGURE") && <Tabs tabs={[{ id: "NOW", label: "Now" }, { id: "SETTINGS", label: "Settings" }]} value={tab} onChange={setTab} />}
      {tab === "NOW" || !may("WATER", "CONFIGURE") ? <Now r={r} /> : (
        <>
          <Note kind="warn">Test each change first with the motors disconnected. Overload protection, emergency stop and dry-run protection must work without this device.</Note>
          <TopicBody topic={WATER} path={WATER.path} />
        </>
      )}
    </Page>
  );
}
