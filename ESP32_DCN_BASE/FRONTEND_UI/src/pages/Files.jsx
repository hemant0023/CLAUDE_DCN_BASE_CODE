// The files on the SD card: open a folder, read a table, download, delete.
import { useState } from "react";
import toast from "react-hot-toast";
import { useNavigate } from "react-router-dom";
import { FiFile, FiFolder } from "react-icons/fi";
import { Badge, Btn, Card, Dialog, Note, Page, Refresh, ResourceState, Table, num, saveFile, useConfirm, when } from "../ui";
import { Pager } from "../ui/paged";
import { errorText, fetchFile, may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";
import FilePages from "../report/FilePages";

export const page = {
  to: "/files", label: "Files", note: "Everything on the SD card", Icon: FiFolder, need: "FILES", group: "SETTINGS", section: "Records", order: 46,
};

const SIZE = 25;
const sizeText = (n) => (n < 1024 ? `${n} B` : n < 1048576 ? `${num(n / 1024)} KB` : `${num(n / 1048576, 1)} MB`);

const Rows = ({ path, onClose }) => (
  <Dialog title={path.split("/").pop()} onClose={onClose} wide><FilePages path={path} max="max-h-[60vh]" /></Dialog>
);

export default function Files() {
  const go = useNavigate();
  const [path, setPath] = useState("");
  const [page, setPage] = useState(1);
  const [rows, setRows] = useState("");
  const [busy, setBusy] = useState("");
  const [dialog, ask] = useConfirm();
  const r = useResource(`/files?LIMIT=${SIZE}&OFFSET=${(page - 1) * SIZE}${path ? `&PATH=${encodeURIComponent(path)}` : ""}`);
  const change = may("FILES", "CONFIGURE");
  const d = r.data;
  const open = (to) => {
    setPath(to);
    setPage(1);
  };
  const full = (name) => `${(d?.PATH || path).replace(/\/$/, "")}/${name}`;
  const download = async (name) => {
    setBusy(name);
    try {
      saveFile(name, await fetchFile(`/files/download?PATH=${encodeURIComponent(full(name))}`));
    } catch (e) {
      toast.error(errorText(e, "The file could not be read"));
    }
    setBusy("");
  };
  const remove = (x) =>
    ask({
      title: `Delete ${x.NAME}?`,
      text: x.TYPE === "FOLDER" ? "The folder and all files in it are deleted for ever." : "The file is deleted for ever.",
      yes: "DELETE",
      danger: true,
      run: async () => (await sendNow("DELETE", `/files?PATH=${encodeURIComponent(full(x.NAME))}`)) && r.reload(),
    });
  const parts = (d?.PATH || path).split("/").filter(Boolean);
  const card = d?.CARD;
  return (
    <Page title="Files" note="Saved values and logs on the SD card" actions={<Refresh onClick={r.reload} busy={r.loading} />}>
      {dialog}
      {rows && <Rows path={rows} onClose={() => setRows("")} />}
      <ResourceState r={r} what="the files" />
      {card && (
        <Card>
          <p className="text-sm flex flex-wrap items-center gap-3">
            <Badge kind={card.STATUS === "READY" ? "good" : "warn"}>{sentence(card.STATUS)}</Badge>
            {num(card.FREE_MB / 1024, 1)} GB free of {num(card.TOTAL_MB / 1024, 1)} GB
            {card.DELETED_FILES > 0 && <span className="text-mute">{num(card.DELETED_FILES)} old files were deleted to make room</span>}
          </p>
        </Card>
      )}
      {card?.STATUS === "FULL" && <Note kind="warn">The card is full.</Note>}
      {d && (
        <>
          <nav aria-label="Folder" className="flex flex-wrap items-center gap-1 text-sm">
            <button type="button" className="font-semibold text-accent underline min-h-[36px]" onClick={() => open("")}>SD card</button>
            {parts.map((p, i) => {
              const to = `/${parts.slice(0, i + 1).join("/")}`;
              return i === 0 && p === "sdcard" ? null : (
                <span key={to}>/ {i === parts.length - 1 ? p : <button type="button" className="font-semibold text-accent underline min-h-[36px]" onClick={() => open(to)}>{p}</button>}</span>
              );
            })}
          </nav>
          <Table
            head={["Name", "Size", "Changed", ""]}
            right={[1]}
            empty="This folder is empty"
            rows={d.ITEMS.map((x) => {
              const folder = x.TYPE === "FOLDER";
              return [
                <span key="n" className="inline-flex items-center gap-2 break-all">
                  {folder ? <FiFolder className="text-accent shrink-0" /> : <FiFile className="text-mute shrink-0" />}
                  {folder ? <button type="button" className="font-semibold underline text-left" onClick={() => open(full(x.NAME))}>{x.NAME}</button> : x.NAME}
                </span>,
                folder ? "" : sizeText(x.SIZE),
                typeof x.MODIFIED === "number" ? when(x.MODIFIED * 1000) : x.MODIFIED,
                <span key="b" className="flex flex-wrap gap-2 justify-end">
                  {!folder && /\.csv$/i.test(x.NAME) && <Btn kind="light" aria-label={`Open ${x.NAME}`} onClick={() => setRows(full(x.NAME))}>OPEN</Btn>}
                  {!folder && /\.csv$/i.test(x.NAME) && <Btn kind="light" aria-label={`Report of ${x.NAME}`} onClick={() => go(`/report?file=${encodeURIComponent(full(x.NAME))}&size=${x.SIZE}`)}>REPORT</Btn>}
                  {!folder && <Btn kind="light" aria-label={`Download ${x.NAME}`} busy={busy === x.NAME} disabled={!!busy} onClick={() => download(x.NAME)}>DOWNLOAD</Btn>}
                  {change && !x.PROTECTED && <Btn kind="light" aria-label={`Delete ${x.NAME}`} onClick={() => remove(x)}>DELETE</Btn>}
                </span>,
              ];
            })}
          />
          <Pager page={page} size={SIZE} total={d.TOTAL} onChange={setPage} />
        </>
      )}
    </Page>
  );
}
