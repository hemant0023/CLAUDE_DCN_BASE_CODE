// Looks for WiFi networks. Used by the page WiFi.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { FiSearch } from "react-icons/fi";
import { Btn, Card, Table } from "../ui";
import { errorText, may, send } from "../lib/api";

export const SECURITIES = { OPEN: "Open, no password", WPA: "WPA", WPA2: "WPA2", WPA_WPA2: "WPA or WPA2", WPA3: "WPA3", WPA2_WPA3: "WPA2 or WPA3" };

/** Networks in range. onUse gets the chosen one, with SSID and SECURITY. */
const WifiScan = ({ onUse }) => {
  const [found, setFound] = useState(null);
  const [busy, setBusy] = useState(false);
  const scan = async () => {
    setBusy(true);
    try {
      await send("POST", "/wifi/scan", {});
      const { data } = await axios.get("/wifi/scan");
      setFound([...data.DATA.NETWORKS].sort((a, b) => b.SIGNAL_DBM - a.SIGNAL_DBM));
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy(false);
  };
  return (
    <Card title="Networks in range" Icon={FiSearch} actions={may("WIFI", "CONTROL") && <Btn kind="light" busy={busy} onClick={scan}>SCAN</Btn>}>
      {found ? (
        <Table
          head={["Network", "Signal", "Channel", "Security", ""]}
          empty="No network found"
          max="max-h-[420px]"
          rows={found.map((n, i) => [
            n.SSID || "Hidden network",
            `${n.SIGNAL_DBM} dBm (${n.SIGNAL_PERCENT} %)`,
            n.CHANNEL,
            n.SECURITY === "OTHER" ? "Not possible for this device" : SECURITIES[n.SECURITY],
            n.SSID && onUse && n.SECURITY !== "OTHER" ? <Btn key={i} kind="light" onClick={() => onUse(n)}>USE</Btn> : "",
          ])}
        />
      ) : (
        <p className="text-sm text-mute">Scan to see the networks that the device can reach.</p>
      )}
    </Card>
  );
};

export default WifiScan;
