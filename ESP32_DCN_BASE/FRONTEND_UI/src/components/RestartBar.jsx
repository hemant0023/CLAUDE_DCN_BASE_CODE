// Shown while a saved setting waits for a restart, and while the device restarts.
import { useState } from "react";
import { Btn, Dialog, Note, Spin, useConfirm } from "../ui";
import { may, sendNow, useRestartNeeded } from "../lib/api";
import { waitForDevice } from "../lib/device";

/** const [view, restart] = useRestart(); restart(run) asks nothing, it runs `run` (or the restart) and waits for the device. */
export const useRestart = () => {
  const [state, setState] = useState("");
  const go = async (run = () => sendNow("POST", "/device/restart", {}, "The device restarts")) => {
    if (!(await run())) return;
    setState("WAITING");
    if (await waitForDevice()) window.location.reload();
    else setState("LOST");
  };
  const view = state && (
    <Dialog title="The device restarts" onClose={() => state === "LOST" && setState("")}>
      {state === "WAITING" ? (
        <p className="flex items-center gap-3"><Spin /> This page opens again by itself.</p>
      ) : (
        <Note kind="warn">The device does not answer at this address. If its address or network was changed, open the new one.</Note>
      )}
    </Dialog>
  );
  return [view, go];
};

export default function RestartBar() {
  const needed = useRestartNeeded();
  const [dialog, ask] = useConfirm();
  const [view, restart] = useRestart();
  return (
    <>
      {dialog}
      {view}
      {needed && (
        <div className="max-w-[1320px] mx-auto mb-4">
          <Note
            kind="warn"
            action={may("DEVICE", "CONTROL") && (
              <Btn
                kind="light"
                onClick={() => ask({ title: "Restart the device?", text: "Measuring and control stop for some seconds.", yes: "RESTART", danger: true, run: () => restart() })}
              >
                RESTART NOW
              </Btn>
            )}
          >
            A saved setting works after a restart of the device.
          </Note>
        </div>
      )}
    </>
  );
}
