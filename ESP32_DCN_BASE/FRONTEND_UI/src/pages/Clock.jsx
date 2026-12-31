// Time zone, internet time and setting the clock by hand.
import { useState } from "react";
import { FiClock } from "react-icons/fi";
import { Btn, Card, Field } from "../ui";
import TopicPage from "../components/TopicPage";
import { may, sendNow } from "../lib/api";

export const page = {
  to: "/clock", label: "Clock", note: "Time zone and time from the internet", Icon: FiClock, need: "CLOCK", group: "SETTINGS", section: "This device", order: 52,
};

const two = (n) => String(n).padStart(2, "0");
const localText = (d) => `${d.getFullYear()}-${two(d.getMonth() + 1)}-${two(d.getDate())}T${two(d.getHours())}:${two(d.getMinutes())}:${two(d.getSeconds())}`;
const SetClock = ({ reload }) => {
  const [text, setText] = useState("");
  if (!may("CLOCK", "CONTROL")) return null;
  const set = async (DATE_TIME) => {
    if (await sendNow("POST", "/clock/set", { DATE_TIME })) reload();
  };
  return (
    <Card title="Set the clock by hand" note="The time of day at the device's time zone">
      <div className="flex flex-wrap items-end gap-3">
        <Field label="Date and time" type="datetime-local" step="1" value={text} onChange={setText} />
        <Btn kind="light" disabled={!text} onClick={() => set(text.length === 16 ? `${text}:00` : text)}>SET</Btn>
        <Btn kind="light" onClick={() => set(localText(new Date()))}>TAKE THE TIME OF THIS COMPUTER</Btn>
      </div>
    </Card>
  );
};

const TOPIC = {
  path: "/clock", module: "CLOCK", title: "Clock", note: "Time zone and time from the internet", leave: ["UNIX_TIME"],
  hide: (v) => (v.NTP_ENABLED ? [] : ["NTP_SERVER"]),
  After: SetClock,
};

export default function Clock() {
  return <TopicPage topic={TOPIC} />;
}
