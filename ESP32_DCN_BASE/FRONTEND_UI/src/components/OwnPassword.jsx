import { useMemo, useState } from "react";
import toast from "react-hot-toast";
import { Btn, Dialog } from "../ui";
import { FormProblem, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { getSession, send, startSession } from "../lib/api";

export default function OwnPassword({ onClose }) {
  const fields = useMemo(() => [
    { NAME: "OLD_PASSWORD", TYPE: "TEXT", LABEL: "Password now", SECRET: true, REQUIRED: true },
    { NAME: "USER_PASSWORD", TYPE: "TEXT", LABEL: "New password", SECRET: true, REQUIRED: true, MIN_LENGTH: getSession()?.user?.MIN_PASSWORD_LEN || 8, MAX_LENGTH: 32 },
    { NAME: "AGAIN", TYPE: "TEXT", LABEL: "New password again", SECRET: true, REQUIRED: true },
  ], []);
  const form = useSchemaForm(fields, { OLD_PASSWORD: "", USER_PASSWORD: "", AGAIN: "" });
  const [busy, setBusy] = useState(false);
  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    const { AGAIN, ...body } = form.value;
    if (AGAIN !== body.USER_PASSWORD) {
      form.refuse(new Error("Both new passwords must be the same"));
      return;
    }
    setBusy(true);
    try {
      const { DATA } = await send("PUT", "/me", body);
      if (DATA?.ACCESS_TOKEN) startSession(DATA); // the old login ends with the old password
      toast.success("Password changed");
      onClose();
    } catch (error) {
      form.refuse(error);
      setBusy(false);
    }
  };
  return (
    <Dialog title="Change my password" onClose={onClose}>
      <form onSubmit={save} noValidate className="space-y-4">
        <SchemaFields form={form} cols="" />
        <FormProblem form={form} />
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>CANCEL</Btn>
          <Btn type="submit" busy={busy}>SAVE</Btn>
        </div>
      </form>
    </Dialog>
  );
}
