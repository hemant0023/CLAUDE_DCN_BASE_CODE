// Who may sign in, with which role, and extra rights of one person.
import { useMemo, useState } from "react";
import { FiPlus } from "react-icons/fi";
import { Badge, Btn, Note, Page, ResourceState, Table, useConfirm } from "../ui";
import FormDialog from "../ui/formDialog";
import Rights from "../ui/rights";
import { getSession, isMaster, may, send, sendNow, useResource } from "../lib/api";

const count = (rights = {}) => Object.values(rights).reduce((n, list) => n + list.length, 0);

function UserDialog({ user, schema, roles, onClose, onSaved }) {
  const isNew = !user.USER_ID;
  const permissions = schema.find((f) => f.TYPE === "PERMISSIONS");
  const [extra, setExtra] = useState(user.EXTRA_PERMISSIONS || {});
  const fields = useMemo(
    () => schema.filter((f) => f.TYPE !== "PERMISSIONS").map((f) => {
      if (f.NAME === "USER_ID") return { ...f, REQUIRED: true, DISABLED: !isNew };
      if (f.NAME === "USER_ROLE") return { NAME: f.NAME, TYPE: "CHOICE", OPTIONS: roles.map((r) => ({ value: r.ROLE, label: r.ROLE_NAME })), DEFAULT: roles.at(-1)?.ROLE };
      if (f.NAME === "USER_PASSWORD") return { ...f, REQUIRED: isNew, KEEP: true };
      return f;
    }),
    [schema, roles, isNew]
  );
  const save = async (values) => {
    const { USER_ID, ...rest } = values;
    const body = { ...rest, EXTRA_PERMISSIONS: extra };
    await (isNew ? send("POST", "/users", { USER_ID, ...body }) : send("PUT", `/users?USER_ID=${encodeURIComponent(user.USER_ID)}`, body));
    onSaved();
  };
  return (
    <FormDialog wide title={isNew ? "New user" : user.USER_ID} topic="/users" fields={fields} data={user} isSet={(n) => n === "USER_PASSWORD" && !isNew} save={save} onClose={onClose}>
      {(form) => {
        const role = roles.find((r) => r.ROLE === form.value.USER_ROLE);
        return (
          <details className="border border-line rounded-box p-3">
            <summary className="cursor-pointer font-semibold text-sm">Extra rights for this person only ({count(extra)})</summary>
            <p className="text-sm text-mute my-3">What the role gives is set already. Here you can add more.</p>
            {role?.PERMISSIONS
              ? <Rights modules={permissions.MODULES} rights={permissions.RIGHTS} value={extra} given={role.PERMISSIONS} onChange={setExtra} />
              : <Note>Your role may not see the rights of the roles.</Note>}
          </details>
        );
      }}
    </FormDialog>
  );
}

export default function Users() {
  const r = useResource("/users");
  const schema = useResource("/users?SCHEMA=1");
  const roles = useResource("/roles");
  const [edit, setEdit] = useState(null);
  const [dialog, ask] = useConfirm();
  const change = may("USERS", "CONFIGURE");
  const items = r.data?.ITEMS || [];
  const known = roles.data?.ITEMS || [...new Map(items.map((u) => [u.USER_ROLE, { ROLE: u.USER_ROLE, ROLE_NAME: u.ROLE_NAME }])).values()];
  const mine = getSession()?.user?.USER_ID;
  const ready = schema.data && (roles.data || roles.error || roles.missing);
  const remove = (u) =>
    ask({
      title: `Delete ${u.USER_ID}?`, text: "This person cannot sign in any more, and is signed out now.", yes: "DELETE", danger: true,
      run: async () => (await sendNow("DELETE", `/users?USER_ID=${encodeURIComponent(u.USER_ID)}`)) && r.reload(),
    });
  return (
    <Page
      title="Users"
      note="Who may sign in"
      actions={change && ready && <Btn disabled={items.length >= schema.data.MAX_ITEMS} onClick={() => setEdit({})}><FiPlus /> ADD USER</Btn>}
    >
      {dialog}
      {edit && <UserDialog user={edit} schema={schema.data.FIELDS} roles={known} onClose={() => setEdit(null)} onSaved={r.reload} />}
      <ResourceState r={r} what="the users" />
      {r.data && (
        <Table
          head={["User ID", "Name", "Job title", "Role", "State", ""]}
          rows={items.map((u) => [
            <b key="i">{u.USER_ID}{u.USER_ID === mine && <span className="font-normal text-mute"> (you)</span>}</b>,
            u.USER_NAME,
            u.USER_DESIGNATION,
            `${u.ROLE_NAME}${count(u.EXTRA_PERMISSIONS) ? `, ${count(u.EXTRA_PERMISSIONS)} extra rights` : ""}`,
            <Badge key="s" kind={u.USER_ACTIVE ? "good" : "off"}>{u.USER_ACTIVE ? "May sign in" : "Locked"}</Badge>,
            change && ready && (u.USER_ROLE !== 0 || isMaster()) && (
              <span key="b" className="flex gap-2 justify-end">
                <Btn kind="light" aria-label={`Change ${u.USER_ID}`} onClick={() => setEdit(u)}>CHANGE</Btn>
                {u.USER_ID !== mine && <Btn kind="light" aria-label={`Delete ${u.USER_ID}`} onClick={() => remove(u)}>DELETE</Btn>}
              </span>
            ),
          ])}
        />
      )}
    </Page>
  );
}
