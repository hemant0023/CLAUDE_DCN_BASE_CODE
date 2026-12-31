// The table of rights: one line for each part of the device. Used for roles and for the extra rights of one user.
import { words } from "../lib/labels";

const NAMES = {
  DEVICES: "Slave dashboard", DASHBOARD: "DCN dashboard", ENERGY: "Energy", BATCHES: "Batches", REPORT: "Report", WATER: "Water controller", PID: "PID profiles",
  CONFIGURATION: "DCN configuration", TEMPLATES: "Templates",
  WIFI: "WiFi", ETHERNET: "Ethernet", COMMUNICATION: "Connection choice", GSM: "GSM", LORA: "LoRa", MQTT: "MQTT", HTTP: "HTTP", CERTIFICATES: "Certificates",
  CLOUD_SERVER: "Cloud server", RS232: "RS232", RS485: "RS485", LOGGING: "Report config", REPORT_HEADER: "Report header", FILES: "Files", ALARMS: "Alarms",
  ACTIVITY_LOG: "Activity log", DEVICE: "Device and restart", CLOCK: "Clock", BRANDING: "Branding", USERS: "Users", ROLES: "Roles and login", UPDATE: "Update",
  BACKUP: "Backup", DEBUG: "Debug", PORT_TEST: "Port test",
};
/** In the order of the menu. A module that is not in the list yet comes last. */
const inOrder = (modules) => [...Object.keys(NAMES).filter((m) => modules.includes(m)), ...modules.filter((m) => !NAMES[m])];
const RIGHTS = { VIEW: "See", CONTROL: "Use", CONFIGURE: "Change settings" };

/** most: the rights that each page has.
 * given: rights that come from the role already, they are shown as set and cannot be taken away here. */
export default function Rights({ modules, rights, value, given = {}, most, onChange, disabled }) {
  const has = (m, r) => !!value[m]?.includes(r);
  const toggle = (m, r) => {
    let next = has(m, r) ? value[m].filter((x) => x !== r) : [...(value[m] || []), r];
    // Nobody can use or change what they cannot see.
    if (r !== "VIEW" && next.includes(r) && !given[m]?.includes("VIEW")) next = [...new Set(["VIEW", ...next])];
    if (r === "VIEW" && !next.includes("VIEW")) next = [];
    onChange({ ...value, [m]: rights.filter((x) => next.includes(x)) });
  };
  return (
    <div className="overflow-auto border border-line rounded-card">
      <table className="w-full text-sm">
        <thead className="bg-panel text-mute text-[13px]">
          <tr>
            <th className="px-3 py-2 text-left font-semibold">Page</th>
            {rights.map((r) => <th key={r} className="px-2 py-2 font-semibold text-center">{RIGHTS[r] || words(r)}</th>)}
          </tr>
        </thead>
        <tbody>
          {inOrder(modules).map((m) => (
            <tr key={m} className="border-t border-line">
              <th scope="row" className="px-3 py-1 text-left font-normal">{NAMES[m] || words(m)}</th>
              {rights.map((r) => {
                const fixed = !!given[m]?.includes(r);
                if (most && !most[m]?.includes(r)) return <td key={r} className="text-center px-2 text-mute" title="This page has no such right">–</td>;
                return (
                  <td key={r} className="text-center px-2">
                    <label className="inline-grid place-items-center h-10 w-10">
                      <input
                        type="checkbox"
                        className="h-5 w-5 accent-accent"
                        aria-label={`${NAMES[m] || words(m)}: ${RIGHTS[r] || words(r)}`}
                        checked={fixed || has(m, r)}
                        disabled={disabled || fixed}
                        onChange={() => toggle(m, r)}
                      />
                    </label>
                  </td>
                );
              })}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}
