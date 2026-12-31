// All settings of one connected device, and what it has different from its template. used by the DCN configuration.
import { useMemo, useState } from "react";
import toast from "react-hot-toast";
import { Btn, Card, Dialog, Field, Grid, Note, ResourceState, Table } from "../ui";
import FormDialog from "../ui/formDialog";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { may, send, useResource } from "../lib/api";
import { CATEGORY_TEXT, OWN_POINT, deviceFields, deviceHide } from "../lib/lists";
import { VIEWS } from "../deviceViews";
import { pointsOf } from "../lib/logic";
import { fromForm, toForm } from "../lib/schema";

const short = (n) => String(+n.toPrecision(10));

/** Two known pairs of register and real value give factor and offset, such as 4 mA = 0 bar and 20 mA = 10 bar. */
function TwoPoints({ form }) {
  const [x, setX] = useState({ r1: "4000", v1: "", r2: "20000", v2: "" });
  const [open, setOpen] = useState(false);
  const field = (key, label) => <Field label={label} type="number" value={x[key]} onChange={(t) => setX({ ...x, [key]: t })} />;
  const ok = Object.values(x).every((t) => t !== "" && !Number.isNaN(+t)) && +x.r1 !== +x.r2;
  const use = () => {
    const scale = (+x.v2 - +x.v1) / (+x.r2 - +x.r1);
    form.set("SCALE", short(scale));
    form.set("OFFSET", short(+x.v1 - +x.r1 * scale));
    setOpen(false);
  };
  if (!open) return <Btn kind="light" onClick={() => setOpen(true)}>CALCULATE FACTOR AND OFFSET</Btn>;
  return (
    <div className="border border-line rounded-box p-3 space-y-3">
      <p className="text-sm text-mute">Enter the register and the real value at two points. The numbers here fit a module that gives 4 to 20 mA as 4000 to 20000.</p>
      <Grid cols="grid-cols-2">
        {field("r1", "First register")}
        {field("v1", "Real value there")}
        {field("r2", "Second register")}
        {field("v2", "Real value there")}
      </Grid>
      <div className="flex justify-end"><Btn disabled={!ok || +x.v1 === +x.v2} onClick={use}>USE</Btn></div>
    </div>
  );
}

/** The values of the template, with what is different in this device. */
function Points({ template, own, onChange, disabled }) {
  const [edit, setEdit] = useState(null);
  const mine = (name) => own.find((o) => o.NAME === name) || {};
  const put = (p, values) => {
    // Only what is different is kept, so a new version of the template still counts for the rest.
    const base = { LABEL: p.LABEL || "", UNIT: p.UNIT || "", SCALE: p.SCALE ?? 1, OFFSET: p.OFFSET ?? 0, DECIMALS: p.DECIMALS ?? 0, USED: true };
    const different = Object.entries(values).filter(([k, v]) => v !== "" && v !== base[k]);
    const rest = own.filter((o) => o.NAME !== p.NAME);
    onChange(different.length ? [...rest, { NAME: p.NAME, ...Object.fromEntries(different) }] : rest);
  };
  return (
    <>
      {edit && (
        <FormDialog
          title={`${edit.LABEL || edit.NAME} of this device`}
          fields={OWN_POINT}
          data={{ LABEL: "", UNIT: "", SCALE: 1, OFFSET: 0, DECIMALS: 0, USED: true, ...edit, ...mine(edit.NAME) }}
          hide={() => (edit.FORMULA ? ["SCALE", "OFFSET"] : [])}
          onClose={() => setEdit(null)}
          yes="USE"
          save={async (values) => put(edit, values)}
        >
          {(form) => !edit.FORMULA && edit.TYPE !== "BOOL" && <TwoPoints form={form} />}
        </FormDialog>
      )}
      <Table
        head={["Value", "Unit", "Low limit", "High limit", "Read", ""]}
        right={[2, 3]}
        max="max-h-[420px]"
        rows={pointsOf(template).map((p) => {
          const x = { ...p, ...mine(p.NAME) };
          return [
            <span key="n">{x.LABEL || x.NAME} <span className="text-mute">{x.NAME}</span></span>,
            x.UNIT || "",
            x.LOW ?? "",
            x.HIGH ?? "",
            x.USED === false ? "No" : "Yes",
            !disabled && <Btn key="b" kind="light" aria-label={`Change ${x.LABEL || x.NAME}`} onClick={() => setEdit(p)}>CHANGE</Btn>,
          ];
        })}
      />
    </>
  );
}

function Editor({ number, stored, templates, onClose, onSaved }) {
  const change = may("CONFIGURATION", "CONFIGURE");
  const fields = useMemo(
    () => deviceFields(templates.map((t) => ({ value: t.ID, label: `${t.NAME}${t.MAKER ? `, ${t.MAKER}` : ""} (${CATEGORY_TEXT[t.CATEGORY] || t.CATEGORY})` })), VIEWS.map((v) => ({ value: v.id, label: v.label }))),
    [templates]
  );
  const form = useSchemaForm(fields, toForm(fields, stored));
  const [own, setOwn] = useState(stored.POINTS || []);
  const [busy, setBusy] = useState(false);
  const [sure, setSure] = useState(false);
  const chosen = form.value.TEMPLATE;
  const t = useResource(chosen ? `/templates/${chosen}` : null);
  const hidden = deviceHide(form.value);
  // Another template has other values, so the differences belong only to the stored one.
  const points = chosen === stored.TEMPLATE || !stored.TEMPLATE ? own : own.filter((o) => pointsOf(t.data).some((p) => p.NAME === o.NAME));
  const dirty = form.dirty || JSON.stringify(own) !== JSON.stringify(stored.POINTS || []);
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    const body = { ...fromForm(fields.filter((f) => !hidden.includes(f.NAME)), form.value), TYPE: stored.TYPE || "", POINTS: points, ...(stored.ALARMS && { ALARMS: stored.ALARMS }) }; // the alarms have a window of their own
    try {
      await send("PUT", `/devices/${number}`, body);
      toast.success("Device saved");
      onSaved();
    } catch (error) {
      form.refuse(error);
      setBusy(false);
    }
  };
  return (
    <form onSubmit={save} noValidate className="space-y-4">
      <LeaveGuard when={dirty && !busy} />
      {sure && (
        <Dialog title="Close without saving?" onClose={() => setSure(false)}>
          <p className="text-sm mb-5">Your changes are not saved yet.</p>
          <div className="flex justify-end gap-2">
            <Btn kind="light" onClick={() => setSure(false)}>STAY HERE</Btn>
            <Btn kind="red" onClick={onClose}>CLOSE</Btn>
          </div>
        </Dialog>
      )}
      <Card title={`Device ${number}`}>
        <SchemaFields form={form} hidden={hidden} disabled={!change || busy} />
        {t.data?.NOTE && <div className="mt-4"><Note>{t.data.NOTE}</Note></div>}
      </Card>
      {chosen && (
        <Card title="Values" note="Names, units, limits and factors of this device only">
          {t.data ? <Points template={t.data} own={points} onChange={setOwn} disabled={!change || busy} /> : <ResourceState r={t} what="this template" />}
        </Card>
      )}
      <FormProblem form={form} />
      <div className="flex justify-end gap-2">
        <Btn kind="light" onClick={() => (dirty ? setSure(true) : onClose())}>{change ? "CANCEL" : "CLOSE"}</Btn>
        {change && <Btn type="submit" busy={busy} disabled={!dirty}>SAVE</Btn>}
      </div>
    </form>
  );
}
/** One stored device with all its settings. */
const EditStored = ({ number, ...rest }) => {
  const r = useResource(`/devices/${number}`);
  return r.data ? <Editor number={number} stored={r.data} {...rest} /> : <ResourceState r={r} what="this device" />;
};

export default EditStored;
