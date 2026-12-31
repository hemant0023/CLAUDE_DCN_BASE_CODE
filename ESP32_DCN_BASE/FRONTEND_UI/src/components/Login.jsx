import { useState } from "react";
import axios from "axios";
import { FiLock } from "react-icons/fi";
import { Btn, Note } from "../ui";
import { SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { errorText, startSession } from "../lib/api";
import Entrance from "./Entrance";

const FIELDS = [
  { NAME: "USER_ID", TYPE: "TEXT", LABEL: "User ID" },
  { NAME: "USER_PASSWORD", TYPE: "TEXT", LABEL: "Password", SECRET: true },
];

export default function Login({ onDone }) {
  const form = useSchemaForm(FIELDS, { USER_ID: "", USER_PASSWORD: "" });
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const { USER_ID, USER_PASSWORD } = form.value;
  const submit = async (e) => {
    e.preventDefault();
    if (!USER_ID || !USER_PASSWORD) return;
    setBusy(true);
    setError("");
    try {
      const { data } = await axios.post("/login", { USER_ID: USER_ID.trim(), USER_PASSWORD });
      startSession(data.DATA);
      onDone();
    } catch (err) {
      setError(err.response?.status === 401 ? "User ID or password is wrong" : errorText(err));
      setBusy(false);
    }
  };
  return (
    <Entrance title="Sign in" note="Sign in to see the values and settings of this device" onSubmit={submit}>
      <SchemaFields form={form} cols="" />
      {error && <Note kind="error">{error}</Note>}
      <Btn type="submit" busy={busy} disabled={!USER_ID || !USER_PASSWORD} className="w-full">
        {!busy && <FiLock />} SIGN IN
      </Btn>
    </Entrance>
  );
}
