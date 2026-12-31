// The bell: how many alarms are active, from the answer for the top bar. The list is read when it is opened.
import { Link } from "react-router-dom";
import { FiBell, FiCheckCircle } from "react-icons/fi";
import { MdWarning } from "react-icons/md";
import { useResource } from "../../lib/api";
import { useAbout, uptimeText } from "../../lib/device";
import { words } from "../../lib/labels";
import { ResourceState } from "../../ui";
import Popover from "../../ui/popover";
import { ICON_BUTTON } from "./TopBar";

/** One active alarm. */
const AlarmRow = ({ item, onClick }) => (
  <Link to="/alarms" onClick={onClick} className="flex gap-3 px-4 py-3 hover:bg-tint text-ink">
    <MdWarning size={20} className="shrink-0 mt-0.5 text-warn" />
    <span className="min-w-0">
      <span className="block font-semibold text-sm break-words">{words(item.NAME)}</span>
      <span className="block text-sm text-mute break-words">{item.TEXT}</span>
      <span className="block text-xs text-mute">For {uptimeText(item.FOR_S)}</span>
    </span>
  </Link>
);

const List = ({ close }) => {
  const r = useResource("/alarms");
  const active = (r.live?.ALARMS || []).filter((a) => a.ACTIVE);
  return (
    <>
      <h2 className="px-4 py-3 font-semibold border-b border-line">Active alarms{r.live ? ` (${active.length})` : ""}</h2>
      <ResourceState r={r} what="the alarms" />
      {active.length > 0 && <div className="divide-y divide-line">{active.map((a) => <AlarmRow key={a.NAME} item={a} onClick={close} />)}</div>}
      {r.live && !active.length && <p className="flex items-center gap-2 px-4 py-6 text-sm text-mute"><FiCheckCircle className="text-good" size={18} /> No alarm is active.</p>}
    </>
  );
};

export default function Notifications() {
  const count = useAbout().data?.BAR?.ALARMS || 0;
  const button = (
    <>
      <FiBell size={20} />
      {count > 0 && (
        <span className="absolute top-1 right-1 min-w-[18px] h-[18px] px-1 grid place-items-center rounded-full bg-[#c62828] text-white text-[11px] font-bold">
          {count}
        </span>
      )}
    </>
  );
  return (
    <Popover label={`Alarms, ${count} active`} button={button} className={ICON_BUTTON}>
      {(close) => <List close={close} />}
    </Popover>
  );
}
