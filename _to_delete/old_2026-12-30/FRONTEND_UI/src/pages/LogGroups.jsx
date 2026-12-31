// Data log: which values are saved and sent, and how often.
import { useState } from "react";
import { FiDatabase, FiPlus } from "react-icons/fi";
import { Btn, Card, Check, Note, Page, Pick, ResourceState, Table, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import { may, send, sendNow, useResource } from "../lib/api";
import { GROUP_FIELDS } from "../lib/lists";
import { TopicBody } from "../components/TopicPage";

export const page = {
  to: "/log-groups", label: "Data log", note: "Which values are saved and sent, and how often", Icon: FiDatabase, master: true, group: "SETTINGS", section: "Records", order: 42,
};

const LOGGING = { path: "/logging", module: "LOGGING", state: false };

/** Per device: nothing, everything or chosen values. */
function Choice({ devices, lines, onChange }) {
  const of = (n) => lines.filter((l) => l.DEVICE === n);
  const others = (n) => lines.filter((l) => l.DEVICE !== n);
  const mode = (n) => (!of(n).length ? "NO" : of(n).some((l) => !l.POINT) ? "ALL" : "SOME");
  const set = (d, to) => onChange([...others(d.NUMBER), ...(to === "NO" ? [] : to === "ALL" ? [{ DEVICE: d.NUMBER }] : d.POINTS.slice(0, 1).map((p) => ({ DEVICE: d.NUMBER, POINT: p.NAME })))]);
  const toggle = (d, name, on) => onChange(on ? [...lines, { DEVICE: d.NUMBER, POINT: name }] : lines.filter((l) => l.DEVICE !== d.NUMBER || l.POINT !== name));
  return (
    <div className="space-y-3">
      <p className="text-sm font-medium">Which values</p>
      {!lines.length && <Note>Nothing is chosen, so all values of all devices are in this group.</Note>}
      {devices.map((d) => (
        <div key={d.NUMBER} className="border border-line rounded-box p-3 space-y-2">
          <Pick
            label={d.NAME}
            value={mode(d.NUMBER)}
            onChange={(to) => set(d, to)}
            options={[{ value: "NO", label: "Not in this group" }, { value: "ALL", label: "All its values" }, { value: "SOME", label: "Only the values that I choose" }]}
          />
          {mode(d.NUMBER) === "SOME" && (
            <div className="grid grid-cols-2 sm:grid-cols-3 gap-x-3">
              {d.POINTS.map((p) => (
                <Check key={p.NAME} label={p.LABEL || p.NAME} value={of(d.NUMBER).some((l) => l.POINT === p.NAME)} onChange={(on) => toggle(d, p.NAME, on)} />
              ))}
            </div>
          )}
        </div>
      ))}
    </div>
  );
}

function GroupDialog({ group, devices, onClose, onSaved }) {
  const [lines, setLines] = useState(group.POINTS || []);
  const save = async (values) => {
    await send(group.NUMBER ? "PUT" : "POST", group.NUMBER ? `/log-groups/${group.NUMBER}` : "/log-groups", { ...values, POINTS: lines });
    onSaved();
  };
  return (
    <FormDialog wide title={group.NUMBER ? `Log group ${group.NAME}` : "New log group"} fields={GROUP_FIELDS} data={group} save={save} onClose={onClose}>
      {() => <Choice devices={devices} lines={lines} onChange={setLines} />}
    </FormDialog>
  );
}

const whereText = (g) => [g.SD_CARD && "SD card", g.MQTT && "MQTT", g.HTTP && "HTTP server"].filter(Boolean).join(", ") || "Nowhere";

export default function LogGroups() {
  const r = useResource("/log-groups");
  const devices = useResource(may("DEVICES") ? "/devices/live" : null);
  const [edit, setEdit] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("LOGGING", "CONFIGURE");
  const items = r.data?.ITEMS || [];
  const names = Object.fromEntries((devices.data?.ITEMS || []).map((d) => [d.NUMBER, d.NAME]));
  const whatText = (g) => {
    if (!g.POINTS.length) return "All values of all devices";
    return [...new Set(g.POINTS.map((l) => l.DEVICE))]
      .map((n) => {
        const some = g.POINTS.filter((l) => l.DEVICE === n && l.POINT);
        return `${names[n] || `Device ${n}`}${some.length ? ` (${some.length} values)` : ""}`;
      })
      .join(", ");
  };
  const remove = (g) =>
    ask({
      title: `Delete ${g.NAME}?`, text: "This group is not saved and sent any more. Files on the card stay.", yes: "DELETE", danger: true,
      run: async () => (await sendNow("DELETE", `/log-groups/${g.NUMBER}`)) && r.reload(),
    });
  return (
    <Page title="Data log" note="Which values are saved and sent, and how often">
      {dialog}
      {edit && <GroupDialog group={edit} devices={devices.data?.ITEMS || []} onClose={() => setEdit(null)} onSaved={r.reload} />}
      <Card
        title="Log groups"
        actions={change && r.data && (
          <Btn kind="light" disabled={items.length >= r.data.GROUPS_MAX} onClick={() => setEdit({})}><FiPlus /> ADD GROUP</Btn>
        )}
      >
        <ResourceState r={r} what="the log groups" />
        {items[0]?.NUMBER === 0 && <div className="mb-3"><Note>This is the standard group. It counts until you add your own one.</Note></div>}
        {r.data && (
          <Table
            head={["Name", "Values", "Every", "To", "In use", ""]}
            rows={items.map((g) => [
              <b key="n">{g.NAME}</b>,
              whatText(g),
              `${g.EVERY_S ? `${g.EVERY_S} s` : "As set below"}${g.ON_CHANGE ? ", and on a change" : ""}`,
              whereText(g),
              g.ENABLED ? "Yes" : "No",
              change && g.NUMBER > 0 && (
                <span key="b" className="flex gap-2 justify-end">
                  <Btn kind="light" aria-label={`Change ${g.NAME}`} onClick={() => setEdit(g)}>CHANGE</Btn>
                  <Btn kind="light" aria-label={`Delete ${g.NAME}`} onClick={() => remove(g)}>DELETE</Btn>
                </span>
              ),
            ])}
          />
        )}
      </Card>
      <TopicBody topic={LOGGING} path={LOGGING.path} />
    </Page>
  );
}
