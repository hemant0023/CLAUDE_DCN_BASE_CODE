// DCN configuration, the tab "Pins": the 16 pins of the TCA9555 as inputs and outputs. An input shows its level or counts its edges.
import { useEffect, useMemo, useState } from "react";
import toast from "react-hot-toast";
import { FiToggleRight } from "react-icons/fi";
import { Btn, Card, Check, Note, Page, Pick, ResourceState, Table } from "../ui";
import { LeaveGuard } from "../ui/schemaForm";
import { errorText, may, send, useResource } from "../lib/api";

export const page = {
  to: "/pins", label: "Pins", note: "TCA9555: inputs and outputs of this board", Icon: FiToggleRight, master: true, group: "SETTINGS", section: "Ports", order: 34,
};

const USES = [{ value: "OFF", label: "Not used" }, { value: "INPUT", label: "Input" }, { value: "OUTPUT", label: "Output" }];
const TRIGGERS = [
  { value: "LEVEL", label: "Level" }, { value: "RISING_EDGE", label: "Edge, rising" }, { value: "FALLING_EDGE", label: "Edge, falling" }, { value: "BOTH_EDGES", label: "Edge, both" },
];
const LISTS = ["PIN_USE", "PIN_TRIGGER", "PIN_ACTIVE_LOW", "PIN_NAMES"];
const BOX = "h-10 px-2 rounded-box border border-line bg-bg text-ink text-sm w-full min-w-0 disabled:opacity-40";
const Select = ({ options, ...p }) => <select className={BOX} {...p}>{options.map((o) => <option key={o.value} value={o.value}>{o.label}</option>)}</select>;

export default function Pins() {
  const r = useResource("/io-pins");
  const state = useResource("/io-pins/state", { poll: 5000 }).data;
  const [form, setForm] = useState(null);
  const [busy, setBusy] = useState(false);
  const before = useMemo(() => r.data && { ADDRESS: String(r.data.EXPANDER_ADDRESS), ...Object.fromEntries(LISTS.map((k) => [k, r.data[k]])) }, [r.data]);
  useEffect(() => setForm(before), [before]);
  const dirty = !!form && JSON.stringify(form) !== JSON.stringify(before);
  const change = may("DEVICES", "CONFIGURE");
  const put = (key, i, value) => setForm({ ...form, [key]: form[key].map((x, k) => (k === i ? value : x)) });
  const save = async () => {
    setBusy(true);
    try {
      const { ADDRESS, ...lists } = form;
      const answer = await send("PUT", "/io-pins", { EXPANDER_ADDRESS: Number(ADDRESS), ...lists });
      toast.success(answer?.RESTART ? "Saved. It works after a restart" : "Saved");
      r.reload();
    } catch (e) {
      toast.error(errorText(e), { duration: 10000 });
    }
    setBusy(false);
  };
  const water = state?.WATER_USES_PINS;
  return (
    <Page
      title="Pins" note="TCA9555: set each pin as input or output"
      actions={!water && (
        <>
          <Btn kind="light" disabled={!dirty || busy} onClick={() => setForm(before)}>UNDO</Btn>
          <Btn busy={busy} disabled={!dirty || !change} onClick={save}>SAVE</Btn>
        </>
      )}
    >
      <LeaveGuard when={dirty && !busy} />
      {!form && <ResourceState r={r} what="the pins" />}
      {water && <Note>The water controller uses all 16 pins now. They are free with another type of operation.</Note>}
      {state && !water && !state.RUNNING && form?.PIN_USE.some((u) => u !== "OFF") && <Note kind="warn">The pins do not work now. Restart the device after a change, and check the TCA9555 and its address.</Note>}
      {form && !water && (
        <Card note="Level: on while the signal is there. Edge: counts each change. Outputs are off after a restart.">
          <Table
            head={["Pin", "Name", "Use", "Works on", "Active low"]}
            rows={form.PIN_USE.map((use, i) => [
              `C${i + 1}`,
              <input key="n" aria-label={`Name of pin C${i + 1}`} className={BOX} maxLength={19} disabled={use === "OFF" || !change} value={form.PIN_NAMES[i]} onChange={(e) => put("PIN_NAMES", i, e.target.value)} />,
              <Select key="u" aria-label={`Use of pin C${i + 1}`} options={USES} disabled={!change} value={use} onChange={(e) => put("PIN_USE", i, e.target.value)} />,
              use === "INPUT" ? <Select key="t" aria-label={`Pin C${i + 1} works on`} options={TRIGGERS} disabled={!change} value={form.PIN_TRIGGER[i]} onChange={(e) => put("PIN_TRIGGER", i, e.target.value)} /> : "",
              use === "OFF" ? "" : <Check key="l" label="Yes" disabled={!change} value={form.PIN_ACTIVE_LOW[i]} onChange={(on) => put("PIN_ACTIVE_LOW", i, on)} />,
            ])}
          />
          <details className="mt-3 border-t border-line pt-1">
            <summary className="cursor-pointer min-h-[44px] flex items-center text-sm font-semibold text-accent">Address of the TCA9555</summary>
            <div className="max-w-xs"><Pick label="Address" value={form.ADDRESS} disabled={!change} onChange={(v) => setForm({ ...form, ADDRESS: v })} options={Array.from({ length: 8 }, (_, i) => ({ value: String(32 + i), label: `0x${(32 + i).toString(16)}` }))} /></div>
          </details>
        </Card>
      )}
    </Page>
  );
}
