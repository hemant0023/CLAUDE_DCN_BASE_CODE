// Whom to call, short help for the usual problems, and the files that a service person asks for.
import { useState } from "react";
import { Link } from "react-router-dom";
import axios from "axios";
import toast from "react-hot-toast";
import { FiHelpCircle, FiMail, FiPhone, FiUser } from "react-icons/fi";
import { Btn, Card, Note, Page, saveFile } from "../ui";
import { errorText, fetchFile, may } from "../lib/api";
import { useBranding } from "../lib/branding";
import { usePages } from "../lib/pagesContext";

export const page = {
  to: "/support", label: "Support", note: "Contact and help", Icon: FiHelpCircle, group: "HELP", order: 10,
};

const Contact = () => {
  const { COMPANY_NAME, SUPPORT_PHONE, SUPPORT_EMAIL } = useBranding();
  const lines = [
    [FiUser, COMPANY_NAME],
    [FiPhone, SUPPORT_PHONE, `tel:${String(SUPPORT_PHONE).replace(/[^\d+]/g, "")}`],
    [FiMail, SUPPORT_EMAIL, `mailto:${SUPPORT_EMAIL}`],
  ].filter(([, text]) => text);
  return (
    <Card title="Contact" actions={may("BRANDING", "CONFIGURE") && <Link to="/branding" className="text-sm font-semibold text-accent underline">Change</Link>}>
      {!SUPPORT_PHONE && !SUPPORT_EMAIL && <Note>No phone number or email address is entered yet. They belong to the branding settings.</Note>}
      <ul className="mt-3 space-y-3">
        {lines.map(([Icon, text, link]) => (
          <li key={text} className="flex items-center gap-3">
            <Icon size={18} className="text-accent shrink-0" aria-hidden="true" />
            {link ? <a href={link} className="font-medium underline break-all">{text}</a> : <span className="font-medium">{text}</span>}
          </li>
        ))}
      </ul>
    </Card>
  );
};

// The third part: links with the right that the page needs.
const HELP = [
  ["A device does not answer", [
    "Check that the device has power, and that wire A goes to A and B to B.",
    "Check that the port is switched on, with the baud rate and parity of the device.",
    "Check the slave address. Two devices on one line must not have the same one.",
    "Read one register with the port test to see what comes back.",
  ], [["Setup", "/configuration"], ["RS485", "/rs485"], ["Port test", "/bus-test"]]],
  ["The values make no sense", [
    "Compare them with the display of the device.",
    "Change the word order of the device, for example to CDAB.",
    "Check that the template fits the model of the device.",
  ], [["Setup", "/configuration"], ["Templates", "/templates"]]],
  ["No values arrive at the server", [
    "Look at the connection choice: one way must be connected.",
    "Test MQTT or the HTTP server on its settings page. The test names the reason.",
    "Check that the wanted server is enabled there.",
  ], [["Connection choice", "/communication"], ["MQTT", "/mqtt"], ["Cloud server", "/cloud-server"]]],
  ["Nothing is saved on the SD card", [
    "The card must be formatted as FAT32.",
    "Look at the time between two rows on the page Report config.",
  ], [["Files", "/files"], ["Report config", "/logging"]]],
  ["The date or time is wrong", [
    "Set the time zone and the time by hand, or switch on the time from the internet.",
    "Values are stored with this time, so do it before you start.",
  ], [["Clock", "/clock"]]],
  ["The motors do not start", [
    "Read the state on the page of the water controller.",
    "The motors must be switched on in the settings, and the safety chain must be closed.",
  ], [["Water controller", "/water"]]],
];
const Help = () => {
  const { pages } = usePages();
  return (
    <Card title="Help with common problems">
      <div className="divide-y divide-line">
        {HELP.map(([problem, steps, links]) => (
          <details key={problem} className="py-1">
            <summary className="cursor-pointer min-h-[44px] flex items-center font-semibold">{problem}</summary>
            <ol className="list-decimal pl-6 space-y-1 text-sm">{steps.map((s) => <li key={s}>{s}</li>)}</ol>
            <p className="flex flex-wrap gap-x-4 py-3 text-sm">
              {links.filter(([, to]) => pages.some((p) => p.to === to)).map(([label, to]) => <Link key={to} to={to} className="font-semibold text-accent underline">{label}</Link>)}
            </p>
          </details>
        ))}
      </div>
    </Card>
  );
};

/** Settings and states that help to find a fault. Login data is taken out. */
const PARTS = ["/about", "/device", "/communication", "/rs232", "/rs485/1", "/rs485/2", "/rs485/3", "/rs485/4", "/devices", "/alarms", "/update"];
const PRIVATE = /USER|PASSWORD|SECRET|PIN$|APN|TOKEN|NUMBERS|ADDRESSES/;
const diagnosis = async () => {
  const out = { MADE_ON: new Date().toString(), WEB_PAGES: import.meta.env.UI_VERSION };
  for (const url of PARTS) {
    out[url.slice(1)] = await axios.get(url, { timeout: 20000 }).then(({ data }) => ({ DATA: data.DATA, STATE: data.STATE }), (e) => ({ NOT_READ: errorText(e) }));
  }
  return JSON.stringify(out, (key, value) => (PRIVATE.test(key) ? undefined : value), 2);
};
const FILES = [
  ["Diagnosis file", "Versions, ports, devices and connections. It holds no passwords.", "diagnosis.json", diagnosis, "DEVICE"],
  ["Activity log", "Every login, change and error on the SD card.", "activity_log.csv", () => fetchFile("/activity-log?SOURCE=FILE"), "ACTIVITY_LOG"],
  ["Debug lines", "The last messages of the device.", "debug.txt", () => fetchFile("/debug/file"), "DEBUG"],
];
const Files = () => {
  const [busy, setBusy] = useState("");
  const get = async ([name, , file, read]) => {
    setBusy(name);
    try {
      saveFile(file, await read(), file.endsWith(".json") ? "application/json" : "text/plain");
      toast.success("File downloaded");
    } catch (e) {
      toast.error(errorText(e, "The file could not be read"));
    }
    setBusy("");
  };
  return (
    <Card title="Files for the service" note="Send these when you ask for help">
      <ul className="divide-y divide-line">
        {FILES.filter((f) => may(f[4])).map((f) => (
          <li key={f[0]} className="flex items-center justify-between gap-4 py-3">
            <div className="min-w-0"><div className="font-semibold">{f[0]}</div><div className="text-sm text-mute">{f[1]}</div></div>
            <Btn kind="light" onClick={() => get(f)} busy={busy === f[0]} disabled={!!busy} aria-label={`Download ${f[0]}`}>DOWNLOAD</Btn>
          </li>
        ))}
      </ul>
    </Card>
  );
};

export default function Support() {
  return (
    <Page title="Support" note="Contact, help and files for the service">
      <div className="grid menu:grid-cols-2 gap-4 items-start">
        <Contact />
        <Files />
      </div>
      <Help />
    </Page>
  );
}
