// Update of the firmware or of these pages: from a server that is searched for new versions, or from a file without internet.
import { useState } from "react";
import axios from "axios";
import { FiRefreshCw } from "react-icons/fi";
import { Badge, Btn, Card, Facts, Field, Grid, Note, Page, Pick, ResourceState, num, useConfirm, when } from "../ui";
import { errorText, may, send, useResource } from "../lib/api";
import { freshAbout } from "../lib/device";
import CertBlock from "../components/CertBlock";
import { TopicBody } from "../components/TopicPage";
import { sentence } from "../lib/labels";
import { sha256 } from "../lib/sha256";
import { useRestart } from "../components/RestartBar";

export const page = {
  to: "/update", label: "Update", note: "New firmware or web pages", Icon: FiRefreshCw, need: "UPDATE", group: "SETTINGS", section: "Service", order: 70,
};

/** Name and version of a firmware file. They are at a fixed place in it (esp_app_desc_t). null: not a firmware. */
const firmwareFacts = (bytes) => {
  if (bytes.length < 176 || bytes[0] !== 0xe9 || new DataView(bytes.buffer).getUint32(32, true) !== 0xabcd5432) return null;
  const text = (at) => new TextDecoder().decode(bytes.slice(at, at + 32)).split("\0")[0];
  return { version: text(48), project: text(80) };
};

const KINDS = {
  firmware: { label: "Firmware", file: "DCN_BASE.bin" },
  web: { label: "Web pages", file: "storage.bin" },
};

const SEARCH = { NEVER: ["off", "Not searched yet"], UP_TO_DATE: ["good", "This is the newest version"], NEWER: ["warn", "A newer version is ready"], FAILED: ["bad", "The search failed"] };
const INSTALL_LONGEST_MS = 900000;

/** The server with new versions. The device looks by itself, and only this button installs. */
function FromServer({ u, reload }) {
  const [busy, setBusy] = useState("");
  const [problem, setProblem] = useState("");
  const [dialog, ask] = useConfirm();
  const s = u.SEARCH;
  const [kind, text] = SEARCH[s.STATE];
  const work = async (what) => {
    setBusy(what);
    setProblem("");
    const look = what === "install" && setInterval(reload, 3000); // the progress
    try {
      await send("POST", `/update/${what}`, {}, INSTALL_LONGEST_MS);
    } catch (e) {
      setProblem(errorText(e));
    }
    clearInterval(look);
    setBusy("");
    reload();
    freshAbout();
  };
  return (
    <Card title="New version" note="From the server below" actions={may("UPDATE", "CONTROL") && <Btn kind="light" busy={busy === "search"} disabled={!!busy} onClick={() => work("search")}><FiRefreshCw /> CHECK FOR UPDATES</Btn>}>
      {dialog}
      <div className="space-y-4">
        <Facts
          rows={[
            ["Result", <Badge key="k" kind={kind}>{text}</Badge>],
            ["Version now", u.RUNNING_VERSION],
            s.VERSION && ["Version on the server", s.VERSION],
            s.AT > 0 && ["Last search", when(s.AT * 1000)],
          ].filter(Boolean)}
        />
        {s.NOTES && <p className="text-sm break-words">{s.NOTES}</p>}
        {(problem || s.WHY) && <Note kind="error">{problem || sentence(s.WHY)}</Note>}
        {busy === "install" && <div><progress className="w-full h-3 accent-accent" max="100" value={u.PROGRESS} aria-label="Installed" /><p className="text-sm">{sentence(u.STATE)}. This can take some minutes. Do not switch the device off.</p></div>}
        {s.STATE === "NEWER" && may("UPDATE", "CONFIGURE") && (
          <div className="flex justify-end">
            <Btn
              busy={busy === "install"} disabled={!!busy}
              onClick={() => ask({ title: `Install version ${s.VERSION}?`, text: "The device loads the files, checks them and installs them. Keep the power on until it has finished. It is used after a restart.", yes: "INSTALL", run: () => work("install") })}
            >
              INSTALL
            </Btn>
          </div>
        )}
      </div>
    </Card>
  );
}

const SERVER = { path: "/update/settings", module: "UPDATE", state: false, sections: [{ title: "Server for updates", note: "The address of the small file that names the newest version. It must begin with https://", fields: ["SERVER_URL", "AUTO_SEARCH", "SEARCH_HOURS"] }], hide: (v) => (v.AUTO_SEARCH ? [] : ["SEARCH_HOURS"]) };
const CA = { UPDATE_CA: ["Certificate that checks the server for updates", "CERTIFICATE"] };
function ServerParts() {
  const r = useResource("/update/certificate");
  return (
    <>
      <TopicBody topic={SERVER} path={SERVER.path} />
      <ResourceState r={r} what="the certificate" />
      {r.data && (
        <CertBlock
          title="CA certificate" note="Only needed when the server has an authority of its own. Without it, the well-known public authorities are trusted" names={CA} r={r}
          path="/update/certificate" module="UPDATE" removeText="Only the well-known public authorities are trusted then."
        />
      )}
    </>
  );
}

/** Asked again only while the device works on an update. */
const whileBusy = (d) => (["RECEIVING", "VERIFYING"].includes(d?.STATE) ? 2000 : d && !d.CONFIRMED ? 15000 : 0);

export default function Update() {
  const r = useResource("/update", { poll: whileBusy });
  const [kind, setKind] = useState("firmware");
  const [file, setFile] = useState(null);
  const [problem, setProblem] = useState("");
  const [sent, setSent] = useState(null); // percent while sending
  const [done, setDone] = useState("");
  const [dialog, ask] = useConfirm();
  const [view, restart] = useRestart();
  const u = r.data;
  const change = may("UPDATE", "CONFIGURE");
  const most = kind === "web" ? u?.WEB_SIZE : u?.MAX_SIZE;

  const choose = async (f) => {
    setFile(null);
    setProblem("");
    setDone("");
    if (!f) return;
    const bytes = new Uint8Array(await f.arrayBuffer());
    const facts = kind === "firmware" ? firmwareFacts(bytes) : null;
    if (kind === "firmware" && !facts) setProblem("This is not a firmware file for an ESP32");
    else if (facts && u?.PROJECT && facts.project !== u.PROJECT) setProblem(`This is the firmware of another project: ${facts.project}`);
    else if (kind === "web" && most && bytes.length !== most) setProblem("This is not a storage.bin for this device");
    else if (most && bytes.length > most) setProblem(`The file is too large. There is room for ${num(most / 1024)} KB`);
    else setFile({ name: f.name, size: bytes.length, body: f, hash: sha256(bytes), version: facts?.version });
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
    <Page title="Update" note="Firmware and web pages">
      {dialog}
      {view}
      {!u && <ResourceState r={r} what="the update" />}
      {u && (
        <Card title="Now">
          <Facts
            rows={[
              ["Firmware", u.RUNNING_VERSION],
              ["State of it", u.CONFIRMED ? <Badge key="c" kind="good">Confirmed</Badge> : <Badge key="c" kind="wait">On trial, 1 minute</Badge>],
              ["Web pages", import.meta.env.UI_VERSION],
              ["Update", sentence(u.STATE)],
            ]}
          />
          {u.MESSAGE && <div className="mt-3"><Note kind={u.STATE === "FAILED" ? "error" : "info"}>{sentence(u.MESSAGE)}</Note></div>}
        </Card>
      )}
      {u && <FromServer u={u} reload={r.reload} />}
      {u && change && (
        <Card title="Update from a file" note="Choose the file, it is checked, then press UPDATE">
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
            {file && <Facts rows={[["Check", <Badge key="c" kind="good">The file is good</Badge>], ["File", file.name], ...(file.version ? [["Version in it", file.version], ["Version now", u.RUNNING_VERSION]] : []), ["Size", `${num(file.size / 1024)} KB`], ["SHA-256", <code key="h" className="text-xs break-all">{file.hash}</code>]]} />}
            {sent !== null && (
              <div>
                <progress className="w-full h-3 accent-accent" max="100" value={sent} aria-label="Sent" />
                <p className="text-sm">{sent < 100 ? `${sent} % sent` : "The device checks and saves the file. This can take some minutes, and other pages wait until it is ready"}. Do not switch the device off.</p>
              </div>
            )}
            <div className="flex flex-wrap gap-2 justify-end">
              <Btn
                disabled={!file}
                busy={sent !== null}
                onClick={() => ask({ title: "Update with this file?", text: `${file.name} is sent to the device. Keep the power on until it has finished.`, yes: "UPDATE", run: install })}
              >
                UPDATE
              </Btn>
            </div>
          </div>
        </Card>
      )}
      {u && change && <ServerParts />}
    </Page>
  );
}
