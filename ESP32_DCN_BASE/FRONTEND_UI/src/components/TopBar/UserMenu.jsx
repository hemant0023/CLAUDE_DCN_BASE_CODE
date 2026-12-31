import { useState } from "react";
import { FiKey, FiLogOut } from "react-icons/fi";
import { signOut, useSession } from "../../lib/api";
import { useAbout, useDeviceClock } from "../../lib/device";
import { Facts } from "../../ui";
import Popover from "../../ui/popover";
import ThemeButton from "../ThemeButton";
import OwnPassword from "../OwnPassword";

const ROW = "flex items-center gap-2.5 px-3 w-full min-h-[44px] rounded-box text-sm hover:bg-tint";

export default function UserMenu() {
  const user = useSession()?.user;
  const { data: about } = useAbout();
  const { clock, uptime } = useDeviceClock();
  const [password, setPassword] = useState(false);
  if (!user) return null;
  const name = user.USER_NAME || user.USER_ID;
  const button = (
    <>
      <span className="h-9 w-9 shrink-0 grid place-items-center rounded-full bg-accent text-onaccent font-bold">{name[0].toUpperCase()}</span>
      <span className="hidden md:block text-left leading-tight min-w-0">
        <span className="block text-sm font-semibold truncate max-w-[140px]">{name}</span>
        <span className="block text-xs opacity-80">{user.ROLE_NAME}</span>
      </span>
    </>
  );
  return (
    <>
      {password && <OwnPassword onClose={() => setPassword(false)} />}
      <Popover label="User and device" button={button} className="flex items-center gap-2 min-h-[44px] px-1.5 rounded-box bar-hover">
        {(close) => (
          <div className="p-3 space-y-3 text-ink">
            <div>
              <div className="font-semibold">{name}</div>
              <div className="text-sm text-mute">{user.ROLE_NAME}</div>
            </div>
            <Facts
              rows={[
                ["Device", about?.DEVICE_NAME],
                ["Date and time", clock || "Clock not set"],
                ["Uptime", uptime],
                ["Firmware", about?.FIRMWARE_VERSION],
              ]}
            />
            <div className="border-t border-line pt-2">
              <button type="button" className={ROW} onClick={() => { close(); setPassword(true); }}><FiKey size={18} /> Change my password</button>
              <ThemeButton className={ROW} text />
              <button type="button" onClick={signOut} className={ROW}><FiLogOut size={18} /> Sign out</button>
            </div>
          </div>
        )}
      </Popover>
    </>
  );
}
