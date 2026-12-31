// The connected devices: add one, change it, and what one device has different from its template.
import { useMemo, useState } from "react";
import { Link } from "react-router-dom";
import { FiPlus } from "react-icons/fi";
import { Btn, Card, Dialog, Field, Grid, Note, Page, ResourceState, Table, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { DeviceState, agoText } from "../ui/values";
import { may, send, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { CATEGORY_TEXT, OWN_POINT, deviceFields, deviceHide, portText } from "../lib/lists";
import { fromForm, toForm } from "../lib/schema";
import toast from "react-hot-toast";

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
        rows={template.POINTS.map((p) => {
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
  const change = may("DEVICES", "CONFIGURE");
  const fields = useMemo(
    () => deviceFields(templates.map((t) => ({ value: t.ID, label: `${t.NAME}${t.MAKER ? `, ${t.MAKER}` : ""} (${CATEGORY_TEXT[t.CATEGORY] || t.CATEGORY})` }))),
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
  const points = chosen === stored.TEMPLATE || !stored.TEMPLATE ? own : own.filter((o) => t.data?.POINTS.some((p) => p.NAME === o.NAME));
  const dirty = form.dirty || JSON.stringify(own) !== JSON.stringify(stored.POINTS || []);
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    const body = { ...fromForm(fields.filter((f) => !hidden.includes(f.NAME)), form.value), POINTS: points };
    try {
      await send(number ? "PUT" : "POST", number ? `/devices/${number}` : "/devices", body);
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
      <Card title={number ? `Device ${number}` : "New device"}>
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
const EditStored = ({ number, ...rest }) => {
  const r = useResource(`/devices/${number}`);
  return r.data ? <Editor number={number} stored={r.data} {...rest} /> : <ResourceState r={r} what="this device" />;
};

export default function Devices() {
  const r = useResource("/devices", { poll: 5000 });
  const t = useResource(may("TEMPLATES") ? "/templates" : null);
  const [edit, setEdit] = useState(null); // 0: a new one
  const [dialog, ask] = useConfirm();
  const change = may("DEVICES", "CONFIGURE");
  const d = r.data;
  const close = () => setEdit(null);
  const saved = () => {
    close();
    r.reload();
  };
  const remove = (x) =>
    ask({
      title: `Delete ${x.NAME}?`,
      text: "It is not read any more. Values that were saved stay on the card.",
      yes: "DELETE",
      danger: true,
      run: async () => (await sendNow("DELETE", `/devices/${x.NUMBER}`)) && r.reload(),
    });
  const templates = t.data?.ITEMS;
  return (
    <Page
      title="Devices"
      note="Energy meters, sensors, PID controllers and other Modbus devices"
      actions={change && edit === null && templates && (
        <Btn onClick={() => setEdit(0)} disabled={d && d.ITEMS.length >= d.DEVICES_MAX}><FiPlus /> ADD DEVICE</Btn>
      )}
    >
      {dialog}
      <ResourceState r={r} what="the list of devices" />
      {t.error && <ResourceState r={t} what="the templates" />}
      {edit === 0 && <Editor stored={{}} templates={templates} onClose={close} onSaved={saved} />}
      {edit > 0 && templates && <EditStored number={edit} templates={templates} onClose={close} onSaved={saved} />}
      {d && edit === null && (
        <>
          <Table
            head={["No.", "Name", "Template", "Connected to", "State", "Last answer", "Errors", ""]}
            right={[6]}
            empty="No device yet"
            rows={d.ITEMS.map((x) => [
              x.NUMBER,
              <b key="n">{x.NAME}</b>,
              templates?.find((k) => k.ID === x.TEMPLATE)?.NAME || x.TEMPLATE,
              `${portText(x.PORT)}${x.SLAVE ? `, address ${x.SLAVE}` : ""}`,
              <span key="s"><DeviceState state={x.STATE} />{x.ERROR && <span className="block text-xs text-mute mt-1">{sentence(x.ERROR)}</span>}</span>,
              agoText(x.LAST_ANSWER_S),
              `${x.ERRORS} of ${x.READS}`,
              <span key="b" className="flex gap-2 justify-end">
                {templates && <Btn kind="light" aria-label={`${change ? "Change" : "Show"} ${x.NAME}`} onClick={() => setEdit(x.NUMBER)}>{change ? "CHANGE" : "SHOW"}</Btn>}
                {change && <Btn kind="light" aria-label={`Delete ${x.NAME}`} onClick={() => remove(x)}>DELETE</Btn>}
              </span>,
            ])}
          />
          <p className="text-sm text-mute">
            {d.ITEMS.length} of {d.DEVICES_MAX} devices and {d.POINTS} of {d.POINTS_MAX} values are in use. A port must be switched on first:{" "}
            <Link to="/rs485" className="underline">RS485</Link>, <Link to="/rs232" className="underline">RS232</Link>.
          </p>
        </>
      )}
    </Page>
  );
}
