// The bar above every page: company logo, clock, uptime, signal, system status, notifications, theme and user.
import { Link } from "react-router-dom";
import { FiClock, FiDownload, FiHardDrive, FiLayers, FiMenu, FiX, FiZap } from "react-icons/fi";
import { may } from "../../lib/api";
import { useBranding } from "../../lib/branding";
import { useAbout, useDeviceClock } from "../../lib/device";
import { toggleDrawer, toggleMenu, useSideMenu } from "../../lib/sideMenu";
import { Logo, num } from "../../ui";
import ThemeButton from "../ThemeButton";
import Notifications from "./Notifications";
import SystemStatus from "./SystemStatus";
import UserMenu from "./UserMenu";

export const ICON_BUTTON = "h-11 w-11 grid place-items-center rounded-box bar-hover relative";

const Info = ({ Icon, top, bottom, title }) => (
  <div className="flex items-center gap-2 px-3 border-l bar-line leading-tight" title={title}>
    <Icon size={18} className="shrink-0 opacity-80" />
    <div className="whitespace-nowrap tabular-nums">
      <div className="text-sm font-semibold">{top}</div>
      <div className="text-xs opacity-80">{bottom}</div>
    </div>
  </div>
);

const Clock = () => {
  const { clock, uptime } = useDeviceClock();
  return (
    <div className="hidden xl:flex">
      <Info
        Icon={FiClock}
        title="Clock of the device"
        top={clock ? clock.slice(11, 19) : "Clock not set"}
        bottom={clock ? clock.slice(0, 10).split("-").reverse().join("/") : "Set it on the page Clock"}
      />
      <Info Icon={FiZap} title="Time since the device started" top={uptime || "Not known"} bottom="Uptime" />
    </div>
  );
};

/** What counts for the DCN itself: running batches and the SD card, and a new version when there is one. */
const Important = () => {
  const { data: a } = useAbout();
  if (!a?.BAR) return null;
  const { BATCHES, UPDATE } = a.BAR;
  return (
    <div className="hidden 2xl:flex" data-bar="important">
      <Info Icon={FiLayers} title="Running batches" top={BATCHES || "None"} bottom={BATCHES === 1 ? "Batch runs" : "Batches run"} />
      <Info Icon={FiHardDrive} title="SD card" top={a.SD_TOTAL_MB ? `${num((1 - a.SD_FREE_MB / a.SD_TOTAL_MB) * 100)} %` : "No card"} bottom="SD card used" />
      {UPDATE && <Link to="/update"><Info Icon={FiDownload} title="A newer version is ready to install" top={UPDATE} bottom="New version" /></Link>}
    </div>
  );
};

export default function TopBar() {
  const { drawer, closed } = useSideMenu();
  const { HEADER_TEXT, PRODUCT_NAME } = useBranding();
  const text = closed ? "Open the side menu" : "Close the side menu";
  return (
    <header className="print:hidden sticky top-0 z-40 h-14 px-2 sm:px-4 flex items-center gap-1 bg-header text-onheader border-b border-line">
      {/* On a phone the button opens the drawer. On a wide screen it opens and closes the menu. */}
      <button type="button" onClick={toggleDrawer} aria-label="Menu" aria-expanded={drawer} className={`menu:hidden ${ICON_BUTTON}`}>
        {drawer ? <FiX size={22} /> : <FiMenu size={22} />}
      </button>
      <button
        type="button"
        onClick={toggleMenu}
        aria-label={text}
        title={text}
        aria-expanded={!closed}
        className={`!hidden menu:!grid ${ICON_BUTTON}`}
      >
        <FiMenu size={22} />
      </button>
      <Link to="/" aria-label="Home" className="shrink-0">
        <Logo className="h-9" />
      </Link>
      <span className="ml-2 text-sm font-semibold truncate max-w-[34vw]">{HEADER_TEXT || PRODUCT_NAME}</span>
      <div className="flex-1" />
      <Important />
      <Clock />
      <SystemStatus />
      {may("ALARMS") && <Notifications />}
      <ThemeButton className={`hidden sm:grid ${ICON_BUTTON}`} />
      <UserMenu />
    </header>
  );
}
