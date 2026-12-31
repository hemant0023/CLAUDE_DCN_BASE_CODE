// The pins of this board that are used as inputs and outputs. An output can be switched here.
import { FiToggleRight } from "react-icons/fi";
import { Badge, Btn, Card, num } from "../ui";
import { may, sendNow, useResource } from "../lib/api";

export default function PinValues() {
  const r = useResource("/io-pins/state", { poll: 10000 });
  const pins = r.data?.WATER_USES_PINS ? [] : r.data?.PINS || [];
  if (!pins.length) return null;
  const control = may("DEVICES", "CONTROL") && r.data.RUNNING;
  const turn = async (p) => (await sendNow("POST", "/io-pins/output", { PIN: p.PIN, ON: !p.ON }, `${p.NAME || `Pin C${p.PIN}`}: ${p.ON ? "off" : "on"}`)) && r.reload();
  return (
    <Card title="Pins" Icon={FiToggleRight} note="Inputs and outputs of this board" actions={!r.data.RUNNING && <Badge kind="warn">Not working</Badge>}>
      <ul className="divide-y divide-line">
        {pins.map((p) => (
          <li key={p.PIN} className="flex items-center gap-3 py-2 text-sm">
            <span className="flex-1 min-w-0"><b className="font-semibold">{p.NAME || `C${p.PIN}`}</b><span className="block text-xs text-mute">C{p.PIN}, {p.OUTPUT ? "output" : "input"}{p.COUNT !== undefined ? `, counted ${num(p.COUNT)}` : ""}</span></span>
            <Badge kind={p.ON === null ? "off" : p.ON ? "good" : "off"}>{p.ON === null ? "Not known" : p.ON ? "On" : "Off"}</Badge>
            {p.OUTPUT && control && <Btn kind="light" aria-label={`Switch ${p.NAME || `C${p.PIN}`} ${p.ON ? "off" : "on"}`} onClick={() => turn(p)}>{p.ON ? "SWITCH OFF" : "SWITCH ON"}</Btn>}
          </li>
        ))}
      </ul>
    </Card>
  );
}
