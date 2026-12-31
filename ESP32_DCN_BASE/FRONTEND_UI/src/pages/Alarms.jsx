// What is wrong now, and who gets a message.
import { FiAlertTriangle } from "react-icons/fi";
import { Badge, Card, Facts, Table, num } from "../ui";
import { TestButton } from "../components/TestButton";
import TopicPage from "../components/TopicPage";
import { may } from "../lib/api";
import { sentence, words } from "../lib/labels";

export const page = {
  to: "/alarms", label: "Alarms", note: "What is wrong now, and who gets a message", Icon: FiAlertTriangle, need: "ALARMS", group: "SETTINGS", section: "Records", order: 47,
};

const AlarmState = ({ state }) => (
  <>
    <Card title="Alarms now">
      <Table
        head={["Alarm", "State", "What"]}
        rows={(state.ALARMS || []).map((a) => [words(a.NAME), <Badge key="b" kind={a.ACTIVE ? "bad" : "good"}>{a.ACTIVE ? "Active" : "Good"}</Badge>, a.TEXT])}
      />
    </Card>
    <Card title="Messages">
      <Facts rows={[["Waiting", num(state.WAITING)], ["SMS", sentence(state.SMS)], ["Last SMS", state.LAST_SMS || "None yet"], ["Email", sentence(state.EMAIL)], ["Last email", state.LAST_EMAIL || "None yet"]]} />
      {may("ALARMS", "CONTROL") && (
        <div className="grid sm:grid-cols-2 gap-4 mt-4">
          <TestButton url="/alarms/test" body={{ WAY: "SMS" }} label="SEND A TEST SMS" />
          <TestButton url="/alarms/test" body={{ WAY: "EMAIL" }} label="SEND A TEST EMAIL" />
        </div>
      )}
    </Card>
  </>
);

const TOPIC = {
  path: "/alarms", module: "ALARMS", title: "Alarms", note: "What is wrong now, and who gets a message", State: AlarmState,
  leave: ["WAITING", "SMS", "EMAIL", "LAST_SMS", "LAST_EMAIL"],
  sections: [
    { title: "Which alarms", fields: ["ALARM_CONNECTION", "ALARM_STORAGE"] },
    { title: "Hooter for all slaves", fields: ["HOOTER", "HOOTER_BUTTON"] },
    { title: "Who gets a message", fields: ["SMS_NUMBERS", "EMAIL_ADDRESSES"] },
    { title: "Mail server", fields: ["SMTP_HOST", "SMTP_PORT", "SMTP_USER", "SMTP_SECRET", "SMTP_FROM"] },
  ],
};

export default function Alarms() {
  return <TopicPage topic={TOPIC} />;
}
