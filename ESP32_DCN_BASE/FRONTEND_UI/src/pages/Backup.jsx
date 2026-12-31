// Backup of the settings as a file, back again, and the factory reset. The factory reset only for the master admin.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { FiArchive } from "react-icons/fi";
import { Btn, Card, Dialog, Field, Note, Page, Table, saveFile, useConfirm } from "../ui";
import { errorText, isMaster, may, send, setRestartNeeded, signOut } from "../lib/api";
import { loadBranding } from "../lib/branding";
import { words, sentence } from "../lib/labels";
import { useRestart } from "../components/RestartBar";

export const page = {
  to: "/backup", label: "Backup and reset", note: "Save, restore, factory reset", Icon: FiArchive, need: "BACKUP", group: "SETTINGS", section: "Service", order: 72,
};

function FactoryReset() {
  const [open, setOpen] = useState(false);
  const [password, setPassword] = useState("");
  const [problem, setProblem] = useState("");
  const [busy, setBusy] = useState(false);
  const [view, restart] = useRestart();
  const show = () => {
    setPassword("");
    setProblem("");
    setOpen(true);
  };
  const reset = async (e) => {
    e.preventDefault();
    setBusy(true);
    setProblem("");
    try {
      // The code of the device works once, also after a wrong password: a new one for each try.
      const a = await send("POST", "/device/factory-reset", {});
      await send("POST", "/device/factory-reset", { CONFIRM_CODE: a.DATA.CONFIRM_CODE, USER_PASSWORD: password });
      setOpen(false);
      await restart(async () => true);
      signOut();
    } catch (error) {
      const wrong = error?.response?.status === 403 && /PASSWORD/.test(errorText(error));
      setProblem(wrong ? "The password is wrong. Nothing was deleted" : errorText(error));
    }
    setBusy(false);
  };
  return (
    <Card title="Factory reset" note="Everything as on the first day">
      {view}
      {open && (
        <Dialog title="Delete everything?" onClose={() => setOpen(false)}>
          <form onSubmit={reset} className="space-y-4">
            <Note kind="error">All settings, users, devices, templates and stored passwords are deleted. This cannot be undone. Make a backup first.</Note>
            <Field label="Your password" type="password" value={password} onChange={setPassword} autoComplete="current-password" error={problem} />
            <div className="flex justify-end gap-2">
              <Btn kind="light" onClick={() => setOpen(false)}>CANCEL</Btn>
              <Btn type="submit" kind="red" busy={busy} disabled={!password}>DELETE EVERYTHING</Btn>
            </div>
          </form>
        </Dialog>
      )}
      <p className="text-sm mb-4">The device restarts without users. The setup code of the device makes the first master admin again. Files on the SD card stay.</p>
      <Btn kind="red" onClick={show}>FACTORY RESET</Btn>
    </Card>
  );
}

export default function Backup() {
  const [busy, setBusy] = useState("");
  const [result, setResult] = useState(null);
  const [dialog, ask] = useConfirm();
  const save = async () => {
    setBusy("SAVE");
    try {
      const { data } = await axios.get("/device/backup", { timeout: 60000 });
      const day = new Date().toISOString().slice(0, 10);
      saveFile(`backup_${data.DEVICE_NAME || "device"}_${day}.json`, JSON.stringify(data, null, 2), "application/json");
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy("");
  };
  const restore = async (body) => {
    setBusy("RESTORE");
    try {
      const a = await send("POST", "/device/backup", body);
      setResult(a.DATA);
      setRestartNeeded(true);
      loadBranding();
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy("");
  };
  const choose = async (file) => {
    if (!file) return;
    let body;
    try {
      body = JSON.parse(await file.text());
      if (!body.BACKUP) throw new Error();
    } catch {
      toast.error("This file is not a backup of this device");
      return;
    }
    ask({
      title: "Take over this backup?",
      text: `Settings and roles of ${body.DEVICE_NAME || "the device"}, saved ${body.DATE_TIME}, replace the present ones.`,
      yes: "TAKE OVER",
      danger: true,
      run: () => restore(body),
    });
  };
  const wrong = result?.NOT_RESTORED || [];
  return (
    <Page title="Backup and reset" note="Keep the settings as a file">
      {dialog}
      <div className="grid md:grid-cols-2 gap-4 items-start">
        <Card title="Save the settings" note="As a file on this computer">
          <p className="text-sm mb-4">The file has the settings that your role may see{isMaster() ? ", and the roles" : ""}. Passwords, keys, users, logos, templates, devices and PID profiles are not in it. A template can be saved at Templates.</p>
          <Btn busy={busy === "SAVE"} onClick={save}>SAVE BACKUP</Btn>
        </Card>
        {may("BACKUP", "CONFIGURE") && <Card title="Take over a backup" note="From this or another device">
          <Field label="Backup file" type="file" accept=".json" value={undefined} disabled={!!busy} onChange={() => {}} onClick={(e) => { e.currentTarget.value = ""; }} onInput={(e) => choose(e.target.files?.[0])} />
          {result && (
            <div className="mt-4 space-y-3">
              <Note kind={wrong.length ? "warn" : "good"}>{result.RESTORED} groups of settings were taken over{wrong.length ? `, ${wrong.length} were not` : ""}. Passwords must be entered again if this is another device.</Note>
              {wrong.length > 0 && <Table head={["Settings", "Reason"]} rows={wrong.map((x) => [words(x.TOPIC), sentence(x.REASON)])} />}
            </div>
          )}
        </Card>}
      </div>
      {isMaster() && <FactoryReset />}
    </Page>
  );
}
