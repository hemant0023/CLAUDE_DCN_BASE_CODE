// Signal and state of the whole system: alarms, network, running batches, memory, SD card and a new version.
// All of it comes from one answer, see lib/device.js. On a small screen the panel also has the clock and the uptime.
import { Link } from "react-router-dom";
import { MdCheckCircle, MdError, MdSettingsEthernet, MdWarning } from "react-icons/md";
import { FiWifiOff } from "react-icons/fi";
import { useRestartNeeded } from "../../lib/api";
import { freshAbout, networkOf, useAbout, useDeviceClock, useReachable } from "../../lib/device";
import { usePages } from "../../lib/pagesContext";
import { Facts, num } from "../../ui";
import Popover from "../../ui/popover";

/** Four bars, filled by the strength. */
const Bars = ({ percent }) => (
  <svg viewBox="0 0 20 16" width="22" height="18" aria-hidden="true">
    {[0, 1, 2, 3].map((i) => <rect key={i} x={i * 5} y={12 - i * 4} width="3.5" height={4 + i * 4} rx="1" fill="currentColor" opacity={percent > i * 25 ? 1 : 0.3} />)}
  </svg>
);
const strength = (percent) => (percent >= 70 ? "strong" : percent >= 40 ? "good" : percent >= 20 ? "weak" : "very weak");

export default function SystemStatus() {
  const { data: about } = useAbout();
  const bar = about?.BAR;
  const alarms = bar?.ALARMS || 0;
  const { clock, uptime } = useDeviceClock();
  const link = useReachable();
  const mayOpen = (to) => pages.some((p) => p.to === to);
  const { pages } = usePages();
  const restart = useRestartNeeded();
  const net = networkOf(bar);
  const known = typeof net?.percent === "number";

  const [Icon, colour, text] = link === "LOST"
    ? [MdError, "text-[#ff8a8a]", "Not reachable"]
    : alarms
      ? [MdWarning, "text-[#ffc04d]", alarms === 1 ? "1 alarm" : `${alarms} alarms`]
      : restart ? [MdWarning, "text-[#ffc04d]", "Restart needed"] : [MdCheckCircle, "text-[#5fd97a]", "All good"];
  const signal = !bar ? "" : !net ? "No network" : known ? `${net.name} ${net.percent} %` : net.name;
  const button = (
    <>
      {bar && <span className="shrink-0">{!net ? <FiWifiOff size={19} /> : known ? <Bars percent={net.percent} /> : <MdSettingsEthernet size={21} />}</span>}
      {/* The bar can have any colour, so the sign stands on a dark circle of its own. */}
      <span className={`lg:hidden shrink-0 rounded-full bg-black/60 ${colour}`}><Icon size={19} /></span>
      <span className="hidden lg:block text-left leading-tight whitespace-nowrap">
        <span className="flex items-center gap-1 text-sm font-semibold"><span className={`rounded-full bg-black/60 ${colour}`}><Icon size={15} /></span>{text}</span>
        <span className="block text-xs opacity-80">{signal || "System status"}</span>
      </span>
    </>
  );
  return (
    <Popover label={`System status: ${text}. ${signal}`} button={button} className="flex items-center gap-2 min-h-[44px] px-2 sm:px-3 rounded-box bar-hover" onOpen={freshAbout}>
      {(close) => (
        <div className="p-4 space-y-4 text-ink">
          <h2 className="font-semibold">System status</h2>
          <Facts
            rows={[
              ["System", text],
              bar && ["Signal", net ? (known ? `${net.name}, ${strength(net.percent)}, ${net.percent} %` : `${net.name}, connected`) : "No network"],
              bar && ["MQTT server", bar.MQTT ? "Connected" : "Not connected"],
              bar && ["Batches", bar.BATCHES ? `${bar.BATCHES} ${bar.BATCHES === 1 ? "runs" : "run"}` : "None runs"],
              about && ["Free memory", `${num(about.HEAP_FREE / 1024)} KB`],
              about && ["SD card", about.SD_TOTAL_MB ? `${num(about.SD_FREE_MB / 1024, 1)} GB free` : "No card"],
              ["Date and time", clock ? `${clock.slice(0, 10).split("-").reverse().join("/")} ${clock.slice(11, 19)}` : "Clock not set"],
              ["Uptime", uptime],
              about && ["Firmware", bar?.UPDATE ? `${about.FIRMWARE_VERSION}, version ${bar.UPDATE} is ready` : about.FIRMWARE_VERSION],
            ].filter(Boolean)}
          />
          <div className="flex flex-wrap gap-x-4 gap-y-1 text-sm font-semibold text-accent">
            {mayOpen("/alarms") && <Link to="/alarms" onClick={close} className="underline">Alarms</Link>}
            {mayOpen("/communication") && <Link to="/communication" onClick={close} className="underline">Connection choice</Link>}
            {bar?.UPDATE && mayOpen("/update") && <Link to="/update" onClick={close} className="underline">Update</Link>}
            {mayOpen("/dashboard") && <Link to="/dashboard" onClick={close} className="underline">DCN dashboard</Link>}
            <Link to="/about" onClick={close} className="underline">About this device</Link>
          </div>
        </div>
      )}
    </Popover>
  );
}
