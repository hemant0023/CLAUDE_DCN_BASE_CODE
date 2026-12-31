// DCN configuration, the tab "This device": its name, its recording, WiFi and the serial ports.
// The other tabs are pages of their own, see `tab` in lib/pages.js.
import { useState } from "react";
import { Link } from "react-router-dom";
import { FiHardDrive, FiSave, FiSliders, FiWifi } from "react-icons/fi";
import { Btn, Dialog, Note, Page, Pick } from "../ui";
import { LeaveGuard } from "../ui/schemaForm";
import TopicCard, { useCards } from "../components/TopicCard";
import WifiScan from "../components/WifiScan";
import { useResource } from "../lib/api";
import { networkOf, useAbout, useDeviceClock, useLinks } from "../lib/device";

export const page = {
  to: "/collector", label: "This device and ports", tabLabel: "This device", note: "Name, recording, network and serial ports", Icon: FiSliders,
  need: "LOGGING", right: "CONFIGURE", group: "CONFIGURATION", order: 14, tab: 25,
};

const Fact = ({ label, value }) => (
  <div className="border border-line rounded-card bg-bg px-4 py-3 min-w-0">
    <p className="text-xs text-mute">{label}</p>
    <p className="text-sm font-semibold break-words tabular-nums">{value || "Not known"}</p>
  </div>
);
const Status = () => {
  const { data: about } = useAbout();
  const { data: links } = useLinks();
  const { clock } = useDeviceClock();
  const net = networkOf(links);
  const signal = !net ? "No network" : net.percent === undefined ? `${net.name}, connected` : `${net.name}, ${net.percent} % (${net.dbm} dBm)`;
  return (
    <div className="grid grid-cols-2 lg:grid-cols-4 gap-3">
      <Fact label="Signal" value={signal} />
      <Fact label="Serial number" value={about?.SERIAL_NUMBER} />
      <Fact label="MAC address" value={about?.MAC_ADDRESS} />
      <Fact label="Time of the device" value={clock || "Clock not set"} />
    </div>
  );
};

const PORT_FIELDS = ["ENABLED", "PROTOCOL", "BAUD_RATE", "PARITY", "DATA_BITS", "STOP_BITS"];
const PORTS = [{ value: "/rs485/1", label: "RS485 port 1" }, { value: "/rs485/2", label: "RS485 port 2" }, { value: "/rs485/3", label: "RS485 port 3" }, { value: "/rs485/4", label: "RS485 port 4" }, { value: "/rs232", label: "RS232" }];

const Scan = ({ form }) => {
  const [open, setOpen] = useState(false);
  return (
    <>
      <Btn kind="light" onClick={() => setOpen(true)}>SCAN WIFI</Btn>
      {open && (
        <Dialog wide title="Choose a network" onClose={() => setOpen(false)}>
          <WifiScan onUse={(ssid) => { form.set("SSID", ssid); setOpen(false); }} />
        </Dialog>
      )}
    </>
  );
};
const More = ({ to, children }) => <p className="text-sm"><Link to={to} className="font-semibold text-accent underline">{children}</Link></p>;

export default function Collector() {
  const cards = useCards();
  const [port, setPort] = useState(PORTS[0].value);
  const rs485 = useResource("/rs485");
  const count = rs485.data?.RS485_PORT_COUNT || 1;
  const fitted = PORTS.filter((p, i) => i === 4 || i < count);
  return (
    <Page
      title="This device and ports"
      note="Name, recording, network and serial ports"
      actions={
        <>
          <Btn kind="light" disabled={!cards.dirty || cards.busy} onClick={cards.undo}>UNDO</Btn>
          <Btn busy={cards.busy} disabled={!cards.dirty} onClick={cards.save}>SAVE</Btn>
        </>
      }
    >
      <LeaveGuard when={cards.dirty && !cards.busy} />
      <Status />
      <div className="grid lg:grid-cols-2 gap-4 items-start">
        <div className="space-y-4 min-w-0">
          <TopicCard
            cards={cards} id="DEVICE" path="/device" only={["DEVICE_NAME", "ZONE_NAME", "AREA_NAME"]} Icon={FiHardDrive}
            title="Data collector" note="Its name and place"
          />
          <TopicCard
            cards={cards} id="RECORDING" path="/logging" only={["DEVICE_DATA_SCAN_RATE", "DEVICE_STORAGE_RATE", "DEVICE_STORAGE_COUNT", "DEVICE_COMM_ERR_COUNT"]} Icon={FiSave}
            title="Recording" note="How often the devices are read and the values are saved"
            after={() => <More to="/log-groups">Choose the values that are saved</More>}
          />
        </div>
        <div className="space-y-4 min-w-0">
          <TopicCard
            key={port}
            cards={cards} id="PORT" path={port} only={PORT_FIELDS} Icon={FiSliders}
            title="Serial port" note="Must be the same as in the connected devices"
            before={() => (
              <Pick
                label="Port" value={port} onChange={setPort} options={fitted} disabled={cards.isDirty("PORT")}
                hint={cards.isDirty("PORT") ? "Save this port before you choose another one" : ""}
              />
            )}
            after={() => <More to={port === "/rs232" ? "/rs232" : "/rs485"}>All settings of this port</More>}
          />
          <TopicCard
            cards={cards} id="WIFI" path="/wifi" only={["WIFI_MODE", "SSID", "PASSWORD"]} Icon={FiWifi}
            title="WiFi" note="The network of this device"
            actions={(form) => <Scan form={form} />}
            after={() => (
              <>
                {cards.isDirty("WIFI") && <Note kind="warn">After this change the page can lose the device. Join the new network or its own hotspot, and open its new address.</Note>}
                <More to="/wifi">Fixed address and own hotspot</More>
              </>
            )}
          />
        </div>
      </div>
    </Page>
  );
}
