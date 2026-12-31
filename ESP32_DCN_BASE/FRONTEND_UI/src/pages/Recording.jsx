// How often values are sent to the servers. On the SD card only a batch saves values, with its own time. The other values of the recording are fixed in main/SETTINGS_TOPICS.c.
import { FiSave } from "react-icons/fi";
import TopicPage from "../components/TopicPage";

export const page = {
  to: "/logging", label: "Report config", note: "How often values are sent. The SD card is written by batches", Icon: FiSave, need: "LOGGING", group: "SETTINGS", section: "Records", order: 40,
};

const TOPIC = { path: "/logging", module: "LOGGING", title: "Report config", note: "How often values are sent. The SD card is written by batches", state: false };

export default function Recording() {
  return <TopicPage topic={TOPIC} />;
}
