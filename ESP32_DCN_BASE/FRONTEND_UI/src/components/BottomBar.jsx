// The bar below every page: footer text of the branding, connection to the device and its versions.
import { useAbout, useReachable } from "../lib/device";
import { useBranding } from "../lib/branding";

const LINKS = { OPEN: ["bg-good live-dot", "Connected"], CONNECTING: ["bg-warn", "Connecting"], LOST: ["bg-bad", "Device not reachable"] };

export default function BottomBar() {
  const { FOOTER_TEXT, COMPANY_NAME, PRODUCT_NAME } = useBranding();
  const link = useReachable();
  const { data: about } = useAbout();
  const [dot, text] = LINKS[link];
  return (
    <footer className="print:hidden fixed bottom-0 inset-x-0 z-20 h-9 px-3 sm:px-4 flex items-center gap-4 bg-panel border-t border-line text-xs text-mute whitespace-nowrap">
      <span className="truncate">{FOOTER_TEXT || COMPANY_NAME || PRODUCT_NAME}</span>
      <span className="flex-1" />
      <span className="hidden sm:inline">{about?.DEVICE_NAME}</span>
      {about && <span className="hidden md:inline">Firmware {about.FIRMWARE_VERSION}</span>}
      <span className="hidden md:inline">Pages {import.meta.env.UI_VERSION}</span>
      <span className="inline-flex items-center gap-2 text-ink" role="status">
        <span className={`h-2 w-2 rounded-full ${dot}`} /> {text}
      </span>
    </footer>
  );
}
