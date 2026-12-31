// Report: saved values from the SD card of the device. Folders and files, the newest first; open, compare or print the chosen ones.
import { useEffect, useState } from "react";
import { useSearchParams } from "react-router-dom";
import { FiFileText, FiList } from "react-icons/fi";
import { Card, Note, Page } from "../ui";
import { may } from "../lib/api";
import CompareFiles from "../report/CompareFiles";
import FileBrowser from "../report/FileBrowser";
import FilePages from "../report/FilePages";
import OpenedFile from "../report/OpenedFile";
import PeriodCard from "../report/PeriodCard";
import SelectionPdf from "../report/SelectionPdf";
import { batchText, fileFacts } from "../report/card";
import { isSmall } from "../report/pages";
import { joinTables } from "../report/table";

export const page = {
  to: "/report", label: "Report", note: "Saved values from the SD card: filter, compare, graph and PDF", Icon: FiFileText, need: "REPORT", group: "MAIN", order: 40,
};

export default function Report() {
  const [query, setQuery] = useSearchParams();
  const path = query.get("file");
  const [ask, setAsk] = useState(null); // the files that are chosen: { kind: OPEN, COMPARE or PDF, files, id }
  const [work, setWork] = useState(null); // what was read of them: { list: [{ file, table }], table, id }
  const start = (kind, files) => {
    setWork(null);
    setAsk({ kind, files, id: Date.now() });
  };
  // The page Files opens a table here with ?file=
  useEffect(() => {
    if (!path) return;
    const facts = fileFacts(path);
    // Any other table, such as the activity log, has no slave.
    start("OPEN", [{ ...facts, ...(!facts.number && { slave: facts.batch, batch: "" }), size: +query.get("size") || 0, day: "", changed: "" }]);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [path]);
  const close = () => {
    setAsk(null);
    setWork(null);
    if (path) setQuery({}, { replace: true });
  };
  const read = (list) => setWork({ list, id: Date.now(), table: ask.kind === "OPEN" ? joinTables(list.map((x) => x.table)) : null });
  const one = ask?.kind === "OPEN" && ask.files.length === 1;
  const files = work?.list.map((x) => x.file) || [];
  return (
    <Page wide title="Report" note="Saved values from the SD card of this device">
      {!may("REPORT") && <Note kind="warn">Your role may not read the files.</Note>}
      {ask && !(work && ask.kind !== "OPEN") && (
        <PeriodCard
          key={ask.id} files={ask.files} ownTimes={ask.kind === "COMPARE"} now={!one && ask.kind !== "COMPARE" && isSmall(ask.files)} onRead={read} onClose={work ? undefined : close}
          title={one ? `${ask.files[0].slave}, ${ask.files[0].name}` : { OPEN: "Open together", COMPARE: "Compare", PDF: "PDF" }[ask.kind]}
          button={{ OPEN: "GRAPH, FILTER AND PDF", COMPARE: "COMPARE", PDF: "MAKE THE PDF" }[ask.kind]}
        />
      )}
      {one && !work && <Card title="Rows" Icon={FiList} note="Newest first, read page by page"><FilePages path={ask.files[0].path} max="max-h-[65vh]" /></Card>}
      {work && ask.kind === "OPEN" && (
        <OpenedFile
          key={work.id} onClose={close}
          file={{ device: files[0].slave, batch: files[0].batch && [...new Set(files.map((f) => batchText(f.batch)))].join(", "), names: files.map((f) => f.name), size: files.reduce((a, f) => a + f.size, 0), table: work.table }}
        />
      )}
      {work && ask.kind === "COMPARE" && <CompareFiles key={work.id} list={work.list} onClose={close} />}
      {work && ask.kind === "PDF" && <SelectionPdf key={work.id} list={work.list} onClose={close} />}
      {/* The browser stays, with its filter, its page and the chosen files. */}
      <div className={ask && ask.kind !== "PDF" ? "hidden" : ""}>
        <FileBrowser batch={query.get("batch") || ""} slave={+query.get("slave") || 0} busy={!!ask} onOpen={(list) => start("OPEN", list)} onCompare={(list) => start("COMPARE", list)} onPdf={(list) => start("PDF", list)} />
      </div>
    </Page>
  );
}
