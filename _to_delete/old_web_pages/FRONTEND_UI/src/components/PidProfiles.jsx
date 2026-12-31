// PID controllers: profiles with ramps and hold times, and the runs of them.
import { useState } from "react";
import { FiArrowUp, FiPlus } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Field, Note, Page, Pick, ResourceState, Table, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import { may, send, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { PROFILE_FIELDS } from "../lib/lists";

const RUN = {
  RUNNING: ["good", "Running"], PAUSED: ["warn", "Paused"], ENDING: ["wait", "Ending"], DONE: ["good", "Done"], STOPPED: ["off", "Stopped"], NONE: ["off", "Not started"],
};
const timeText = (minutes) => {
  const m = Math.round(minutes);
  return m < 60 ? `${m} min` : `${Math.floor(m / 60)} h ${m % 60} min`;
};
const minutesOf = (steps) => steps.reduce((sum, s) => sum + (+s.RAMP_MIN || 0) + (+s.HOLD_MIN || 0), 0);

/** The set value over the time. The first ramp starts from the value that the controller has then, so it is drawn level. */
const Curve = ({ steps }) => {
  const total = minutesOf(steps);
  const targets = steps.map((s) => +s.TARGET || 0);
  if (!total || targets.length < 2) return null;
  const low = Math.min(...targets);
  const high = Math.max(...targets);
  const y = (v) => (high === low ? 40 : 74 - ((v - low) / (high - low)) * 68);
  let t = 0;
  const points = [`0,${y(targets[0])}`];
  steps.forEach((s, i) => {
    t += +s.RAMP_MIN || 0;
    points.push(`${(t / total) * 400},${y(targets[i])}`);
    t += +s.HOLD_MIN || 0;
    points.push(`${(t / total) * 400},${y(targets[i])}`);
  });
  return (
    <figure className="text-xs text-mute">
      <div className="flex gap-2">
        <span className="flex flex-col justify-between text-right tabular-nums"><span>{high}</span><span>{low}</span></span>
        <svg viewBox="0 0 400 80" preserveAspectRatio="none" className="h-24 w-full border-l border-b border-line" role="img" aria-label={`Set value from ${low} to ${high} in ${timeText(total)}`}>
          <polyline points={points.join(" ")} fill="none" stroke="currentColor" strokeWidth="2" vectorEffect="non-scaling-stroke" className="text-accent" />
        </svg>
      </div>
      <figcaption className="text-right mt-1">{timeText(total)}</figcaption>
    </figure>
  );
};

const EMPTY_STEP = { TARGET: "", RAMP_MIN: "0", HOLD_MIN: "0" };
function ProfileDialog({ profile, most, onClose, onSaved }) {
  const [steps, setSteps] = useState(profile.STEPS?.map((s) => ({ TARGET: String(s.TARGET), RAMP_MIN: String(s.RAMP_MIN || 0), HOLD_MIN: String(s.HOLD_MIN || 0) })) || [EMPTY_STEP]);
  const set = (i, key, x) => setSteps(steps.map((s, k) => (k === i ? { ...s, [key]: x } : s)));
  const save = async (values) => {
    if (steps.some((s) => s.TARGET === "" || Number.isNaN(+s.TARGET))) {
      const e = new Error();
      e.response = { data: { ERROR: { FIELD: "", REASON: "Each step needs a set value" } } };
      throw e;
    }
    const STEPS = steps.map((s) => ({ TARGET: +s.TARGET, RAMP_MIN: +s.RAMP_MIN || 0, HOLD_MIN: +s.HOLD_MIN || 0 }));
    await send(profile.NUMBER ? "PUT" : "POST", profile.NUMBER ? `/pid/profiles/${profile.NUMBER}` : "/pid/profiles", { ...values, STEPS });
    onSaved();
  };
  return (
    <FormDialog wide title={profile.NUMBER ? `Profile ${profile.NAME}` : "New profile"} fields={PROFILE_FIELDS} data={profile} save={save} onClose={onClose}>
      {() => (
        <div className="space-y-3">
          <p className="text-sm font-medium">Steps</p>
          {steps.map((s, i) => (
            <div key={i} className="grid grid-cols-3 sm:grid-cols-[1fr_1fr_1fr_auto] gap-2 items-end border border-line rounded-box p-3">
              <Field label={`${i + 1}. Set value`} type="number" value={s.TARGET} onChange={(x) => set(i, "TARGET", x)} />
              <Field label="Reach it in" unit="min" type="number" value={s.RAMP_MIN} onChange={(x) => set(i, "RAMP_MIN", x)} />
              <Field label="Then hold it" unit="min" type="number" value={s.HOLD_MIN} onChange={(x) => set(i, "HOLD_MIN", x)} />
              <span className="flex gap-2 col-span-3 sm:col-span-1">
                <Btn
                  kind="light"
                  className="!px-3"
                  aria-label={`Move step ${i + 1} up`}
                  disabled={!i}
                  onClick={() => setSteps(steps.map((x, k) => (k === i - 1 ? steps[i] : k === i ? steps[i - 1] : x)))}
                >
                  <FiArrowUp />
                </Btn>
                <Btn kind="light" disabled={steps.length < 2} aria-label={`Remove step ${i + 1}`} onClick={() => setSteps(steps.filter((_, k) => k !== i))}>REMOVE</Btn>
              </span>
            </div>
          ))}
          <Btn kind="light" disabled={steps.length >= most} onClick={() => setSteps([...steps, EMPTY_STEP])}><FiPlus /> ADD STEP</Btn>
          <Curve steps={steps} />
        </div>
      )}
    </FormDialog>
  );
}

function StartDialog({ devices, profiles, first, onClose, onDone }) {
  const [device, setDevice] = useState(devices[0]?.NUMBER);
  const [profile, setProfile] = useState(first || profiles[0]?.NUMBER);
  const [busy, setBusy] = useState(false);
  const start = async () => {
    setBusy(true);
    const answer = await sendNow("POST", "/pid/runs", { DEVICE: device, ACTION: "START", PROFILE: profile });
    setBusy(false);
    if (answer) {
      onDone();
      onClose();
    }
  };
  return (
    <Dialog title="Start a profile" onClose={onClose}>
      <div className="space-y-4">
        <Pick label="Controller" value={device} onChange={setDevice} options={devices.map((d) => ({ value: d.NUMBER, label: d.NAME }))} empty="No PID controller found" />
        <Pick label="Profile" value={profile} onChange={setProfile} options={profiles.map((p) => ({ value: p.NUMBER, label: p.NAME }))} />
        <Note kind="warn">The device now changes the set value of the controller by itself.</Note>
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn busy={busy} disabled={!device || !profile} onClick={start}>START</Btn>
        </div>
      </div>
    </Dialog>
  );
}

function Runs({ r, names, control }) {
  const [dialog, ask] = useConfirm();
  const act = async (x, ACTION) => (await sendNow("POST", "/pid/runs", { DEVICE: x.DEVICE, ACTION })) && r.reload();
  return (
    <>
      {dialog}
      <Table
        head={["Controller", "Profile", "State", "Step", "Set value", "Rest of the step", ""]}
        right={[4]}
        empty="No profile was started"
        rows={(r.data?.ITEMS || []).map((x) => {
          const [kind, text] = RUN[x.STATE] || ["off", x.STATE];
          const on = x.STATE === "RUNNING" || x.STATE === "PAUSED";
          return [
            <b key="n">{names[x.DEVICE] || `Device ${x.DEVICE}`}</b>,
            x.PROFILE_NAME || `Profile ${x.PROFILE}`,
            <span key="s"><Badge kind={kind}>{text}</Badge>{(x.ERROR || x.STATUS) && <span className="block text-xs text-mute mt-1">{sentence(x.ERROR || x.STATUS)}</span>}</span>,
            `${x.STEP} of ${x.STEPS}${x.ROUNDS > 1 ? `, round ${x.ROUND} of ${x.ROUNDS}` : ""}`,
            x.SET_VALUE ?? "",
            on && x.SECONDS_LEFT !== undefined ? timeText(x.SECONDS_LEFT / 60) : "",
            control && on && (
              <span key="b" className="flex flex-wrap gap-2 justify-end">
                {x.STATE === "RUNNING" ? <Btn kind="light" onClick={() => act(x, "PAUSE")}>PAUSE</Btn> : <Btn kind="light" onClick={() => act(x, "CONTINUE")}>CONTINUE</Btn>}
                {x.STATE === "RUNNING" && <Btn kind="light" onClick={() => ask({ title: "Go to the next step?", text: "The rest of this step is left out.", yes: "NEXT STEP", run: () => act(x, "SKIP") })}>NEXT STEP</Btn>}
                <Btn kind="light" onClick={() => ask({ title: "Stop this profile?", text: "The last set value stays in the controller.", yes: "STOP", danger: true, run: () => act(x, "STOP") })}>STOP</Btn>
              </span>
            ),
          ];
        })}
      />
    </>
  );
}

export default function PidProfiles() {
  const r = useResource("/pid/profiles");
  const runs = useResource("/pid/runs", { poll: 3000 });
  const devices = useResource("/devices");
  const templates = useResource(may("TEMPLATES") ? "/templates" : null);
  const [edit, setEdit] = useState(null);
  const [start, setStart] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("DEVICES", "CONFIGURE");
  const control = may("DEVICES", "CONTROL");
  const all = devices.data?.ITEMS || [];
  const kinds = templates.data?.ITEMS;
  const controllers = kinds ? all.filter((d) => kinds.find((t) => t.ID === d.TEMPLATE)?.CATEGORY === "PID_CONTROLLER") : all;
  const profiles = r.data?.ITEMS || [];
  return (
    <Page
      title="PID profiles"
      note="Changes the set value of a PID controller step by step"
      actions={control && profiles.length > 0 && <Btn onClick={() => setStart({})} disabled={!devices.data}>START A PROFILE</Btn>}
    >
      {dialog}
      {start && <StartDialog devices={controllers} profiles={profiles} first={start.first} onClose={() => setStart(null)} onDone={runs.reload} />}
      {edit && <ProfileDialog profile={edit} most={r.data.STEPS_MAX} onClose={() => setEdit(null)} onSaved={r.reload} />}
      <Card title="Runs">
        {!runs.data && <ResourceState r={runs} what="the runs" />}
        {runs.data && runs.error && <Note kind="error">No new state: {runs.error}</Note>}
        {runs.data && <Runs r={runs} control={control} names={Object.fromEntries(all.map((d) => [d.NUMBER, d.NAME]))} />}
      </Card>
      <Card
        title="Profiles"
        actions={change && r.data && <Btn kind="light" disabled={profiles.length >= r.data.PROFILES_MAX} onClick={() => setEdit({})}><FiPlus /> ADD PROFILE</Btn>}
      >
        <ResourceState r={r} what="the profiles" />
        {r.data && !profiles.length && <Note>No profile yet. A profile has steps: reach a set value in some minutes, then hold it.</Note>}
        <div className="grid md:grid-cols-2 gap-4">
          {profiles.map((p) => (
            <div key={p.NUMBER} className="border border-line rounded-box p-3 space-y-3">
              <div>
                <h3 className="font-semibold">{p.NAME}</h3>
                <p className="text-sm text-mute">{p.STEPS.length} steps, {timeText(minutesOf(p.STEPS))}{p.REPEAT > 1 ? `, ${p.REPEAT} times` : ""}</p>
              </div>
              <Curve steps={p.STEPS} />
              <div className="flex flex-wrap gap-2">
                {control && <Btn kind="light" onClick={() => setStart({ first: p.NUMBER })}>START</Btn>}
                {change && <Btn kind="light" onClick={() => setEdit(p)}>CHANGE</Btn>}
                {change && (
                  <Btn
                    kind="light"
                    onClick={() => ask({ title: `Delete ${p.NAME}?`, text: "The profile is removed from this device.", yes: "DELETE", danger: true, run: async () => (await sendNow("DELETE", `/pid/profiles/${p.NUMBER}`)) && r.reload() })}
                  >
                    DELETE
                  </Btn>
                )}
              </div>
            </div>
          ))}
        </div>
      </Card>
    </Page>
  );
}
