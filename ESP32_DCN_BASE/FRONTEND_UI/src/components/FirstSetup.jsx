// The first start: nobody can sign in yet, so the first master admin is made here with the setup code of this device.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { Btn } from "../ui";
import { FormProblem, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import Entrance from "./Entrance";

const FIELDS = [
  { NAME: "SETUP_CODE", TYPE: "TEXT", LABEL: "Setup code", HINT: "The device prints it on its USB log at each start, until the first admin is saved", REQUIRED: true },
  { NAME: "USER_ID", TYPE: "TEXT", LABEL: "User ID", HINT: "Letters, digits, _ and -", MIN_LENGTH: 3, MAX_LENGTH: 15, REQUIRED: true },
  { NAME: "USER_NAME", TYPE: "TEXT", LABEL: "Name", MAX_LENGTH: 25 },
  { NAME: "USER_PASSWORD", TYPE: "TEXT", LABEL: "Password", SECRET: true, MIN_LENGTH: 8, MAX_LENGTH: 32, REQUIRED: true },
  { NAME: "AGAIN", TYPE: "TEXT", LABEL: "Password again", SECRET: true, REQUIRED: true },
];

export default function FirstSetup({ onDone }) {
  const form = useSchemaForm(FIELDS, { SETUP_CODE: "", USER_ID: "", USER_NAME: "", USER_PASSWORD: "", AGAIN: "" });
  const [busy, setBusy] = useState(false);
  const submit = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    const { AGAIN, SETUP_CODE, ...user } = form.value;
    if (AGAIN !== user.USER_PASSWORD) {
      form.refuse(new Error("Both passwords must be the same"));
      return;
    }
    setBusy(true);
    try {
      await axios.post("/setup", { SETUP_CODE: SETUP_CODE.trim(), ...user });
      toast.success("Saved. Now sign in.");
      onDone();
    } catch (err) {
      form.refuse(err);
      setBusy(false);
    }
  };
  return (
    <Entrance title="First start" note="Make the first master admin of this device" onSubmit={submit}>
      <SchemaFields form={form} cols="" />
      <FormProblem form={form} />
      <Btn type="submit" busy={busy} className="w-full">SAVE</Btn>
    </Entrance>
  );
}
