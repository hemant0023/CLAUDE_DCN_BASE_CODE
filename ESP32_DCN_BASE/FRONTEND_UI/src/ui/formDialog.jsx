// A form in a window: for one user, device, template line and so on. The fields are a field list, see lib/schema.js.
import { useState } from "react";
import { Btn, Dialog } from "./index";
import { FormProblem, SchemaFields, useSchemaForm } from "./schemaForm";
import { fromForm, toForm } from "../lib/schema";

/**
 * save(values) gets what the device takes. It may throw what the device answered, then the reason is shown at its field.
 * hide(value) names the fields that do not matter now, they are not sent.
 */
export default function FormDialog({ title, fields, topic, data, hide, isSet, save, onClose, wide, cols = "sm:grid-cols-2", yes = "SAVE", disabled, children }) {
  const form = useSchemaForm(fields, toForm(fields, data));
  const [busy, setBusy] = useState(false);
  const hidden = hide?.(form.value) || [];
  const submit = async (e) => {
    e.preventDefault();
    e.stopPropagation(); // a window can be open inside a form
    const shown = fields.filter((f) => !hidden.includes(f.NAME));
    if (!form.check() && shown.some((f) => form.problems[f.NAME])) return;
    setBusy(true);
    try {
      await save(fromForm(shown, form.value), form);
      onClose();
    } catch (error) {
      form.refuse(error);
      setBusy(false);
    }
  };
  return (
    <Dialog title={title} onClose={onClose} wide={wide}>
      <form onSubmit={submit} noValidate className="space-y-4">
        <SchemaFields form={form} topic={topic} hidden={hidden} disabled={disabled || busy} isSet={isSet} cols={cols} />
        {children?.(form)}
        <FormProblem form={form} />
        <div className="flex justify-end gap-2">
          <Btn kind="light" onClick={onClose}>{disabled ? "CLOSE" : "CANCEL"}</Btn>
          {!disabled && <Btn type="submit" busy={busy}>{yes}</Btn>}
        </div>
      </form>
    </Dialog>
  );
}
