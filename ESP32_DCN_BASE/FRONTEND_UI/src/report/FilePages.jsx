// The rows of one file, page after page, the newest first. Each page is one small reading at its place in the file.
import { useCallback, useEffect, useRef, useState } from "react";
import axios from "axios";
import { FiChevronLeft, FiChevronRight, FiChevronsLeft, FiChevronsRight } from "react-icons/fi";
import { Btn, Field, Loading, Note, Table } from "../ui";
import { errorText } from "../lib/api";
import { sizeText } from "./card";
import { isNumber, showCell } from "./fileParts";
import { placeOf, readHead, readPage } from "./pages";
import { headText, readCsv, timeOf } from "./table";

const BYTES = 4096; // about 30 to 60 rows

export default function FilePages({ path, max }) {
  const [state, setState] = useState({ busy: true, error: "", page: null, table: null });
  const [at, setAt] = useState("");
  const head = useRef(null);
  const stopper = useRef(null);
  /** place: { from }, { before } or nothing for the end. ms: the first row at or after this time. */
  const go = useCallback(async (place, ms) => {
    stopper.current?.abort();
    const mine = new AbortController();
    stopper.current = mine;
    setState((s) => ({ ...s, busy: true, error: "" }));
    try {
      const { signal } = mine;
      if (!head.current || ms !== undefined) head.current = await readHead(path, signal);
      const page = await readPage(path, { ...(ms === undefined ? place : { from: await placeOf(path, head.current, ms, signal) }), bytes: BYTES, signal });
      const table = readCsv(page.from < head.current.end ? page.text : head.current.text + page.text);
      if (mine === stopper.current) setState({ busy: false, error: "", page, table });
    } catch (e) {
      if (!axios.isCancel(e) && mine === stopper.current) setState((s) => ({ ...s, busy: false, error: errorText(e, "The file could not be read") }));
    }
  }, [path]);
  useEffect(() => {
    go();
    return () => stopper.current?.abort();
  }, [go]);
  const { page, table, busy, error } = state;
  const start = page && page.from <= (head.current?.end || 0);
  const end = page && page.to >= page.size;
  const share = (x) => Math.round((x / (page.size || 1)) * 100);
  const Step = ({ label, Icon, off, place }) => <Btn kind="light" aria-label={label} title={label} disabled={busy || off} onClick={() => go(place)}><Icon size={18} /></Btn>;
  return (
    <div className="space-y-3" data-pages>
      {error && <Note kind="error">{error}</Note>}
      {!table && busy && <Loading text="Reading the newest rows" />}
      {table && (
        <>
          <Table
            head={table.columns.map(headText)} right={table.columns.flatMap((c, i) => (isNumber(c) ? [i] : []))} max={max} empty="This file has no rows yet"
            rows={[...table.rows].reverse().map((r) => r.map((v, i) => <span key={i} className="whitespace-nowrap tabular-nums">{showCell(v, table.columns[i])}</span>))}
          />
          <div className="flex flex-wrap items-end gap-2">
            <Step label="Newest rows" Icon={FiChevronsLeft} off={end} place={undefined} />
            <Step label="Newer rows" Icon={FiChevronLeft} off={end} place={{ from: page.to }} />
            <Step label="Older rows" Icon={FiChevronRight} off={start} place={{ before: page.from }} />
            <Step label="Oldest rows" Icon={FiChevronsRight} off={start} place={{ from: 0 }} />
            <p className="text-sm text-mute tabular-nums mr-auto py-2">{table.rows.length} rows, {share(page.from)} % to {share(page.to)} % of {sizeText(page.size)}</p>
            <div className="w-56"><Field label="Go to" type="datetime-local" value={at} onChange={setAt} /></div>
            <Btn kind="light" disabled={busy || !at} onClick={() => go(null, timeOf(at))}>SHOW</Btn>
          </div>
        </>
      )}
    </div>
  );
}
