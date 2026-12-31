// The first page: is everything good, and what the devices measure now.
import { Link } from "react-router-dom";
import { FiActivity, FiAlertTriangle, FiCloud, FiHardDrive } from "react-icons/fi";
import { MdOutlineWaterDrop } from "react-icons/md";
import { Badge, Card, Note, Page, ResourceState, num } from "../ui";
import { DeviceState, Value } from "../ui/values";
import { may, useResource } from "../lib/api";
import { useAlarms } from "../lib/alarms";
import { useAbout, useLinks } from "../lib/device";
import { words, sentence } from "../lib/labels";
import { Tank } from "./Water";

const Tile = ({ Icon, label, kind, state, text, to }) => {
  const inside = (
    <>
      <span className="flex items-center gap-2 text-sm text-mute"><Icon className="text-accent" size={18} aria-hidden="true" />{label}</span>
      <span className="block mt-2"><Badge kind={kind}>{state}</Badge></span>
      <span className="block text-sm text-mute mt-2">{text}</span>
    </>
  );
  const look = "block border border-line rounded-card p-4 bg-bg min-w-0";
  return to ? <Link to={to} className={`${look} hover:bg-panel`}>{inside}</Link> : <div className={look}>{inside}</div>;
};

const SD = { READY: ["good", "Ready"], FULL: ["warn", "Full"], "NO CARD": ["off", "No card"], MISSING: ["off", "No card"] };

export default function Home() {
  const mayDevices = may("DEVICES");
  const live = useResource(mayDevices ? "/devices/live" : null, { poll: 5000 });
  const water = useResource(may("WATER") ? "/water/state" : null, { poll: 5000 });
  const { data: about } = useAbout();
  const { data: links } = useLinks(may("NETWORK"));
  const { data: alarms } = useAlarms(may("ALARMS"));
  const devices = live.data?.ITEMS || [];
  const good = devices.filter((d) => d.STATE === "GOOD").length;
  const off = devices.filter((d) => d.STATE === "OFF").length;
  const bad = devices.length - good - off;
  const active = alarms || [];
  const [sdKind, sdText] = SD[about?.SD_STATUS] || ["warn", sentence(about?.SD_STATUS || "")];
  const w = water.data;
  return (
    <Page title="Home" note="The state of this device">
      <div className="grid grid-cols-2 lg:grid-cols-4 gap-3">
        {mayDevices && (
          <Tile
            Icon={FiActivity} label="Devices" to="/live"
            kind={!devices.length ? "off" : bad ? "warn" : "good"}
            state={!devices.length ? "None yet" : bad ? `${bad} with errors` : "All good"}
            text={`${good} of ${devices.length} answer${off ? `, ${off} off` : ""}`}
          />
        )}
        {may("ALARMS") && (
          <Tile
            Icon={FiAlertTriangle} label="Alarms" to="/alarms" kind={active.length ? "bad" : "good"}
            state={active.length ? `${active.length} active` : "None"}
            text={active.length ? words(active[0].NAME) : "Nothing is wrong now"}
          />
        )}
        {may("NETWORK") && (
          <Tile
            Icon={FiCloud} label="Connection" to="/communication" kind={links?.ACTIVE && links.ACTIVE !== "NONE" ? "good" : "off"}
            state={links?.ACTIVE && links.ACTIVE !== "NONE" ? words(links.ACTIVE) : "Not connected"}
            text="Way to the server"
          />
        )}
        <Tile
          Icon={FiHardDrive} label="SD card" to={may("FILES") ? "/files" : undefined} kind={about ? sdKind : "off"} state={about ? sdText : "Reading"}
          text={about?.SD_TOTAL_MB ? `${num(about.SD_FREE_MB / 1024, 1)} GB free of ${num(about.SD_TOTAL_MB / 1024, 1)} GB` : "Values are not kept on a card"}
        />
      </div>
      {w?.RUNNING && (
        <Card title="Water controller" Icon={MdOutlineWaterDrop} actions={<Badge kind={w.ALARM ? "bad" : "good"}>{sentence(w.STATUS)}</Badge>}>
          <Link to="/water" className="grid sm:grid-cols-2 gap-4 items-center">
            <Tank w={w} small />
            <span className="space-y-2 text-sm">
              <span className="block">Selector: <b>{sentence(w.MODE)}</b></span>
              {w.LEVEL !== null && w.LEVEL !== undefined && <span className="block">Level: <b>{num(w.LEVEL, 2)} ft</b></span>}
              {w.MOTORS.map((m) => <span key={m.NUMBER} className="block">Motor {m.NUMBER}: <b>{m.ON ? "Runs" : "Off"}</b></span>)}
            </span>
          </Link>
        </Card>
      )}
      {mayDevices && !live.data && <ResourceState r={live} what="the live values" />}
      {live.data && !devices.length && (
        <Note>No device is set up yet. {may("DEVICES", "CONFIGURE") && <Link to="/devices" className="font-semibold underline">Add the first device</Link>}</Note>
      )}
      <div className="grid md:grid-cols-2 gap-4 items-start">
        {devices.map((d) => (
          <Card key={d.NUMBER} title={d.NAME} actions={<DeviceState state={d.STATE} />}>
            <div className="grid grid-cols-2 sm:grid-cols-3 gap-2">{d.POINTS.slice(0, 6).map((p) => <Value key={p.NAME} p={p} />)}</div>
            {d.POINTS.length > 6 && <Link to="/live" className="inline-block mt-3 text-sm font-semibold text-accent underline">All {d.POINTS.length} values</Link>}
          </Card>
        ))}
      </div>
    </Page>
  );
}
