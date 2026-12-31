// The roles with their rights, and the rules for the login.
import { useState } from "react";
import toast from "react-hot-toast";
import { FiPlus, FiUserCheck } from "react-icons/fi";
import { Badge, Btn, Card, Note, Page, ResourceState, Table, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import Rights from "../ui/rights";
import { may, send, sendNow, useResource } from "../lib/api";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { fromForm, toForm } from "../lib/schema";

export const page = {
  to: "/roles", label: "Roles and login", note: "What each role may see and do", Icon: FiUserCheck, need: "ROLES", group: "SETTINGS", section: "Users", order: 62,
};

function RoleDialog({ role, fields, readOnly, onClose, onSaved }) {
  const permissions = fields.find((f) => f.TYPE === "PERMISSIONS");
  const [rights, setRights] = useState(role.PERMISSIONS || {});
  const isNew = role.ROLE === undefined;
  const save = async (values) => {
    await send(isNew ? "POST" : "PUT", isNew ? "/roles" : `/roles?ROLE=${role.ROLE}`, { ...values, PERMISSIONS: rights });
    onSaved();
  };
  return (
    <FormDialog
      wide
      title={isNew ? "New role" : role.ROLE_NAME}
      topic="/roles"
      fields={fields.filter((f) => f.TYPE !== "PERMISSIONS").map((f) => ({ ...f, REQUIRED: true }))}
      data={role}
      save={save}
      disabled={readOnly}
      onClose={onClose}
    >
      {() => <Rights modules={permissions.MODULES} rights={permissions.RIGHTS} most={permissions.MOST} value={rights} onChange={setRights} disabled={readOnly} />}
    </FormDialog>
  );
}

function LoginRules({ fields, data, reload }) {
  const form = useSchemaForm(fields, toForm(fields, data));
  const [busy, setBusy] = useState(false);
  const change = may("ROLES", "CONFIGURE");
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    try {
      await send("PUT", "/roles", fromForm(fields, form.value, form.before));
      toast.success("Saved");
      form.reset(form.value);
      reload();
    } catch (error) {
      form.refuse(error);
    }
    setBusy(false);
  };
  return (
    <form onSubmit={save} noValidate>
      <LeaveGuard when={form.dirty} />
      <Card title="Login" note="Counts for all users">
        <SchemaFields form={form} topic="/roles" disabled={!change || busy} />
        <div className="mt-4 space-y-3">
          <FormProblem form={form} />
          {change && <div className="flex justify-end"><Btn type="submit" busy={busy} disabled={!form.dirty}>SAVE</Btn></div>}
        </div>
      </Card>
    </form>
  );
}

export default function Roles() {
  const r = useResource("/roles");
  const schema = useResource("/roles?SCHEMA=1");
  const [edit, setEdit] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("ROLES", "CONFIGURE");
  const items = r.data?.ITEMS || [];
  const parts = (p) => Object.values(p || {}).filter((x) => x.length).length;
  const remove = (x) =>
    ask({
      title: `Delete ${x.ROLE_NAME}?`, text: "No user may have this role then.", yes: "DELETE", danger: true,
      run: async () => (await sendNow("DELETE", `/roles?ROLE=${x.ROLE}`)) && r.reload(),
    });
  return (
    <Page
      title="Roles and login"
      note="What the users may see and do"
      actions={change && schema.data && <Btn disabled={items.length >= schema.data.MAX_ITEMS} onClick={() => setEdit({})}><FiPlus /> ADD ROLE</Btn>}
    >
      {dialog}
      {edit && (
        <RoleDialog role={edit} fields={schema.data.ROLE_FIELDS} readOnly={!change || edit.FIXED} onClose={() => setEdit(null)} onSaved={r.reload} />
      )}
      <ResourceState r={r} what="the roles" />
      {r.data && (
        <>
          <Table
            head={["Role", "Users", "Parts of the device", ""]}
            right={[1]}
            rows={items.map((x) => [
              <span key="n"><b>{x.ROLE_NAME}</b> {x.FIXED && <Badge>Cannot be changed</Badge>}</span>,
              x.USERS,
              `${parts(x.PERMISSIONS)} of ${Object.keys(x.PERMISSIONS).length}`,
              schema.data && (
                <span key="b" className="flex gap-2 justify-end">
                  <Btn kind="light" aria-label={`Rights of ${x.ROLE_NAME}`} onClick={() => setEdit(x)}>{change && !x.FIXED ? "CHANGE" : "SHOW"}</Btn>
                  {change && !x.FIXED && <Btn kind="light" disabled={x.USERS > 0} aria-label={`Delete ${x.ROLE_NAME}`} onClick={() => remove(x)}>DELETE</Btn>}
                </span>
              ),
            ])}
          />
          <Note>A changed role counts for its users at their next request.</Note>
          {schema.data && r.data.LOGIN && <LoginRules fields={schema.data.FIELDS} data={r.data.LOGIN} reload={r.reload} />}
        </>
      )}
    </Page>
  );
}
