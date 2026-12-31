// Who did what and when: logins, changes, errors, restarts, alarms.
import { useState } from "react";
import toast from "react-hot-toast";
import { Badge, Btn, Field, Grid, Note, Page, Pick, Refresh, ResourceState, saveFile } from "../ui";
import { Pager, ScrollTable } from "../ui/paged";
import { errorText, fetchFile, useResource } from "../lib/api";
import { words } from "../lib/labels";
import { TopicBody } from "./Settings/TopicPage";
import { LOG_SIZE } from "./Settings/topics";

const TYPES = {
  LOGIN: ["good", "Login"], REFUSED: ["bad", "Refused"], CONFIG_CHANGE: ["wait", "Settings changed"], NETWORK_CHANGE: ["off", "Network"],
  OUTPUT_CHANGE: ["off", "Output switched"], ALARM: ["warn", "Alarm"], WATER: ["off", "Water controller"], PROFILE: ["off", "PID profile"],
  SD_CARD: ["off", "SD card"], ERROR: ["bad", "Error"], IO_ERROR: ["bad", "Input or output error"], BOOT: ["off", "Device started"],
  RESTART: ["warn", "Restart"], RESET_REQUEST: ["warn", "Restart asked for"], SYSTEM: ["off", "System"],
};
const typeName = (type) => TYPES[type]?.[1] || words(type);
const SIZE = 25;
const second = (day, end) => Math.floor(new Date(`${day}T${end ? "23:59:59" : "00:00:00"}`).getTime() / 1000);

export default function ActivityLog() {
  const [days, setDays] = useState({ from: "", to: "" });
  const [type, setType] = useState("");
  const [page, setPage] = useState(1);
  const [busy, setBusy] = useState("");
  const query = [
    `LIMIT=${SIZE}`, `OFFSET=${(page - 1) * SIZE}`, "SOURCE=CARD", type && `TYPE=${type}`,
    days.from && `FROM=${second(days.from)}`, days.to && `TO=${second(days.to, true)}`,
  ].filter(Boolean).join("&");
  const r = useResource(`/activity-log?${query}`);
  const change = (set) => (x) => {
    set(x);
    setPage(1);
  };
  const file = async (source, name) => {
    setBusy(source);
    try {
      saveFile(name, await fetchFile(`/activity-log?SOURCE=${source}`));
    } catch (e) {
      toast.error(errorText(e, "The file could not be read"));
    }
    setBusy("");
  };
  const d = r.data;
  return (
    <Page
      title="Activity log"
      note="Logins, changes, errors and restarts, newest first"
      actions={(
        <>
          {d?.SD_CARD && <Btn kind="light" busy={busy === "FILE"} onClick={() => file("FILE", "activity_log.csv")}>DOWNLOAD</Btn>}
          {d?.SD_CARD && <Btn kind="light" busy={busy === "OLD"} onClick={() => file("OLD", "activity_log_old.csv")}>OLDER FILE</Btn>}
          <Refresh onClick={r.reload} busy={r.loading} />
        </>
      )}
    >
      <Grid>
        <Field label="From" type="date" value={days.from} max={days.to || undefined} onChange={change((from) => setDays({ ...days, from }))} />
        <Field label="To" type="date" value={days.to} min={days.from || undefined} onChange={change((to) => setDays({ ...days, to }))} />
        <Pick
          label="Type"
          value={type}
          onChange={change(setType)}
          options={[{ value: "", label: "All types" }, ...Object.keys(TYPES).map((value) => ({ value, label: typeName(value) }))]}
        />
      </Grid>
      <ResourceState r={r} what="the activity log" />
      {d?.SOURCE === "RAM" && <Note kind="warn">The SD card cannot be read. Only the newest entries are shown, and they are lost at a restart.</Note>}
      {d && (
        <div>
          <ScrollTable
            head={["Date and time", "Type", "User", "What happened"]}
            empty="Nothing in this period"
            rows={d.ENTRIES.map((e) => [
              <span key="d" className="whitespace-nowrap tabular-nums">{/^\d/.test(e.DATE_TIME) ? e.DATE_TIME : `${e.UPTIME_S} s after the start`}</span>,
              <Badge key="t" kind={TYPES[e.TYPE]?.[0]}>{typeName(e.TYPE)}</Badge>,
              e.USER,
              <span key="m" className="break-words">{e.MESSAGE}</span>,
            ])}
          />
          <Pager page={page} size={SIZE} total={d.TOTAL} onChange={setPage} />
        </div>
      )}
      <TopicBody topic={LOG_SIZE} path={LOG_SIZE.path} />
    </Page>
  );
}
