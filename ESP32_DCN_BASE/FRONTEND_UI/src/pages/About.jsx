// Versions, numbers and memory of this device.
import { FiInfo } from "react-icons/fi";
import { Card, Facts, Loading, Logo, Page, num } from "../ui";
import { useBranding } from "../lib/branding";
import { sentence } from "../lib/labels";
import { useAbout, useDeviceClock } from "../lib/device";

export const page = {
  to: "/about", label: "About", note: "Versions and memory", Icon: FiInfo, group: "HELP", order: 20,
};

const MB = 1048576;
const Meter = ({ label, free, total, unit }) => {
  const used = total ? Math.round(((total - free) / total) * 100) : 0;
  return (
    <div>
      <div className="flex justify-between gap-3 text-sm">
        <span>{label}</span>
        <span className="text-mute tabular-nums">{total ? `${num(free, 1)} ${unit} free of ${num(total, 1)} ${unit}` : "Not fitted"}</span>
      </div>
      <div className="h-2 mt-1.5 rounded-full bg-panel overflow-hidden" role="meter" aria-label={`${label} used`} aria-valuenow={used} aria-valuemin={0} aria-valuemax={100}>
        <div className={`h-full rounded-full ${used > 90 ? "bg-bad" : "bg-accent"}`} style={{ width: `${used}%` }} />
      </div>
    </div>
  );
};

export default function About() {
  const { data: a, error } = useAbout();
  const { COMPANY_NAME, PRODUCT_NAME, HEADER_TEXT } = useBranding();
  const { uptime } = useDeviceClock();
  return (
    <Page title="About" note="Versions, numbers and memory of this device">
      <Card>
        <div className="flex flex-wrap items-center gap-x-6 gap-y-3">
          <Logo className="h-16" />
          <div>
            <h2 className="text-xl font-semibold">{PRODUCT_NAME || "Data logger and controller"}</h2>
            <p className="text-sm text-mute">{COMPANY_NAME || HEADER_TEXT}</p>
          </div>
        </div>
      </Card>
      {!a && !error && <Loading />}
      <Card title="Versions">
        <Facts rows={[["Firmware", a?.FIRMWARE_VERSION], ["Firmware built", a?.BUILD_DATE], ["Web pages", import.meta.env.UI_VERSION], ["Web pages built", import.meta.env.UI_BUILT], ["ESP-IDF", a?.IDF_VERSION]]} />
      </Card>
      {a && (
        <div className="grid menu:grid-cols-2 gap-4">
          <Card title="Device">
            <Facts
              rows={[
                ["Serial number", a.SERIAL_NUMBER],
                ["MAC address", a.MAC_ADDRESS],
                ["Chip", `${String(a.CHIP).toUpperCase()}, revision ${a.CHIP_REVISION}`],
                ["Processor speed", `${a.CPU_MHZ} MHz`],
                ["Flash memory", `${num(a.FLASH_BYTES / MB)} MB`],
                ["Running for", uptime],
                ["Reason of the last start", sentence(String(a.RESET_REASON).replaceAll("_", " "))],
              ]}
            />
          </Card>
          <Card title="Memory">
            <div className="space-y-4">
              <Meter label="Extra memory (PSRAM)" free={a.PSRAM_FREE / MB} total={a.PSRAM_BYTES / MB} unit="MB" />
              <Meter label="SD card" free={a.SD_FREE_MB / 1024} total={a.SD_TOTAL_MB / 1024} unit="GB" />
              <Facts rows={[["Chip memory free now", `${num(a.HEAP_FREE / 1024)} KB`], ["Lowest since the start", `${num(a.HEAP_MIN_FREE / 1024)} KB`]]} />
            </div>
          </Card>
        </div>
      )}
    </Page>
  );
}
