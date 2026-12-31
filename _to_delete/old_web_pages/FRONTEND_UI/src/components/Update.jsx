// Update of the firmware or of these pages, from a file. Without internet.
import { useState } from "react";
import axios from "axios";
import { Badge, Btn, Card, Facts, Field, Grid, Note, Page, Pick, ResourceState, num, useConfirm } from "../ui";
import { errorText, may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import { sha256 } from "../lib/sha256";
import { useRestart } from "./RestartBar";

const KINDS = {
  firmware: { label: "Firmware", file: "DCN_BASE.bin" },
  web: { label: "Web pages", file: "storage.bin" },
};

export default function Update() {
  const r = useResource("/update", { poll: 5000 });
  const [kind, setKind] = useState("firmware");
  const [file, setFile] = useState(null);
  const [problem, setProblem] = useState("");
  const [sent, setSent] = useState(null); // percent while sending
  const [done, setDone] = useState("");
  const [dialog, ask] = useConfirm();
  const [view, restart] = useRestart();
  const u = r.data;
  const change = may("UPDATE", "CONFIGURE") || may("UPDATE", "CONTROL");
  const most = kind === "web" ? u?.WEB_SIZE : u?.MAX_SIZE;

  const choose = async (f) => {
    setFile(null);
    setProblem("");
    setDone("");
    if (!f) return;
    const bytes = new Uint8Array(await f.arrayBuffer());
    if (kind === "firmware" && bytes[0] !== 0xe9) setProblem("This is not a firmware file for an ESP32");
    else if (most && bytes.length > most) setProblem(`The file is too large. There is room for ${num(most / 1024)} KB`);
    else setFile({ name: f.name, size: bytes.length, body: f, hash: sha256(bytes) });
  };
  const install = async () => {
    setSent(0);
    setProblem("");
    try {
      const { data } = await axios.post(`/update/${kind}`, file.body, {
        headers: { "Content-Type": "application/octet-stream", "X-File-SHA256": file.hash },
        timeout: 0,
        onUploadProgress: (e) => setSent(Math.round((e.loaded / file.size) * 100)),
      });
      setDone(sentence(data.MESSAGE) || "Installed");
      setFile(null);
    } catch (e) {
      setProblem(errorText(e, "The file was not taken"));
    }
    setSent(null);
    r.reload();
  };
  return (
    <Page title="Update" note="Firmware and web pages from a file">
      {dialog}
      {view}
      {!u && <ResourceState r={r} what="the update" />}
      {u && (
        <Card title="Now">
          <Facts
            rows={[
              ["Firmware", u.RUNNING_VERSION],
              ["State of it", u.CONFIRMED ? <Badge key="c" kind="good">Confirmed</Badge> : <Badge key="c" kind="wait">On trial, 1 minute</Badge>],
              ["Version before", u.OLDER_VERSION || "None"],
              ["Web pages", import.meta.env.UI_VERSION],
              ["Update", sentence(u.STATE)],
            ]}
          />
          {u.MESSAGE && <div className="mt-3"><Note kind={u.STATE === "FAILED" ? "error" : "info"}>{sentence(u.MESSAGE)}</Note></div>}
        </Card>
      )}
      {u && change && (
        <Card title="Install a file">
          <div className="space-y-4">
            <Grid>
              <Pick
                label="What"
                value={kind}
                disabled={sent !== null}
                onChange={(k) => { setKind(k); setFile(null); setProblem(""); setDone(""); }}
                options={Object.entries(KINDS).map(([value, k]) => ({ value, label: k.label }))}
              />
              <Field
                key={kind}
                label={`File (${KINDS[kind].file})`}
                type="file"
                accept=".bin"
                value={undefined}
                disabled={sent !== null}
                onChange={() => {}}
                onClick={(e) => { e.currentTarget.value = ""; }} // the same file can be chosen again after a new build
                onInput={(e) => choose(e.target.files?.[0])}
              />
            </Grid>
            {kind === "web" && <Note>This replaces all pages. If it fails, open the address of the device with /rescue at the end and send the file again.</Note>}
            {problem && <Note kind="error">{problem}</Note>}
            {done && (
              <Note
                kind="good"
                action={kind === "web"
                  ? <Btn onClick={() => window.location.reload()}>SHOW THE NEW PAGES</Btn>
                  : may("DEVICE", "CONTROL") && <Btn onClick={() => restart()}>RESTART NOW</Btn>}
              >
                {done}
              </Note>
            )}
            {file && <Facts rows={[["File", file.name], ["Size", `${num(file.size / 1024)} KB`], ["SHA-256", <code key="h" className="text-xs break-all">{file.hash}</code>]]} />}
            {sent !== null && (
              <div>
                <progress className="w-full h-3 accent-accent" max="100" value={sent} aria-label="Sent" />
                <p className="text-sm">{sent < 100 ? `${sent} % sent` : "The device checks and saves the file. This can take some minutes, and other pages wait until it is ready"}. Do not switch the device off.</p>
              </div>
            )}
            <div className="flex flex-wrap gap-2 justify-end">
              <Btn
                kind="light"
                disabled={!u.OLDER_VERSION || sent !== null}
                onClick={() => ask({
                  title: "Go back to the version before?", text: `The device restarts with firmware ${u.OLDER_VERSION}.`, yes: "GO BACK", danger: true,
                  run: () => restart(() => sendNow("POST", "/update/rollback", {})),
                })}
              >
                VERSION BEFORE
              </Btn>
              <Btn
                disabled={!file}
                busy={sent !== null}
                onClick={() => ask({ title: "Install this file?", text: `${file.name} is sent to the device. Keep the power on until it has finished.`, yes: "INSTALL", run: install })}
              >
                INSTALL
              </Btn>
            </div>
          </div>
        </Card>
      )}
    </Page>
  );
}
