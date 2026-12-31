// Finds the files with saved values on the SD card: folder of the device / Dnn_slave / batch.CSV
import { useEffect, useState } from "react";
import axios from "axios";
import { errorText } from "../lib/api";

const AT_ONCE = 50; // the most entries that the device gives at a time
/** Together the files must fit in the memory of a phone. */
export const FILES_MOST = 62;

/** All entries of a folder, the device gives them in pieces and in no order. */
export const listFolder = async (path) => {
  const list = [];
  for (let total = 1; list.length < total; ) {
    const { data } = await axios.get("/files", { params: { PATH: path || undefined, LIMIT: AT_ONCE, OFFSET: list.length } });
    const d = data.DATA;
    list.push(...d.ITEMS.map((x) => ({ ...x, PATH: `${d.PATH.replace(/\/$/, "")}/${x.NAME}` })));
    total = d.ITEMS.length ? d.TOTAL : 0;
  }
  return list;
};
const foldersOf = async (path) => (await listFolder(path)).filter((x) => x.TYPE === "FOLDER");
const FOLDER = /^D(\d+)_(.*)$/;
const BATCH = /^(.*?)(?:\.(\d+))?\.csv$/i;
/** Newest first: by the last change, then by the part of the batch. */
export const newestFirst = (a, b) => b.changed.localeCompare(a.changed) || b.part - a.part || a.path.localeCompare(b.path);
/** Lot_12.CSV holds the values of the batch Lot 12, a long batch goes on in Lot_12.2.CSV */
export const batchText = (name) => name.replaceAll("_", " ");
/** What the path of a file says about it. */
export const fileFacts = (path) => {
  const steps = path.split("/");
  const [, batch, part] = BATCH.exec(steps[steps.length - 1]) || [null, steps[steps.length - 1], 1];
  const folder = steps[steps.length - 2] || "";
  const [, number, name] = FOLDER.exec(folder) || [null, 0, ""];
  return { path, name: steps[steps.length - 1], batch, part: +(part || 1), folder, number: +number, slave: name.replaceAll("_", " ") || `Slave ${+number}` };
};

const filesOf = async (folder, card) =>
  (await listFolder(folder.PATH))
    .filter((x) => x.TYPE === "FILE" && /\.csv$/i.test(x.NAME))
    .map((x) => {
      const changed = String(x.MODIFIED || "");
      // A file that was written while the clock was not set has a day long ago.
      return { ...fileFacts(x.PATH), card, size: x.SIZE, changed, day: +changed.slice(0, 4) > 2020 ? changed.slice(0, 10) : "" };
    });
/** All files with saved values. onPart gets each piece of the list as soon as it is read, and how far it is. */
const findAll = async (onPart) => {
  const folders = [];
  for (const root of await foldersOf("")) {
    const inside = await foldersOf(root.PATH).catch(() => []);
    inside.filter((x) => FOLDER.test(x.NAME)).forEach((x) => folders.push({ x, card: root.NAME }));
  }
  if (!folders.length) onPart([], 0, 0);
  for (let i = 0; i < folders.length; i++) onPart(await filesOf(folders[i].x, folders[i].card), i + 1, folders.length);
};

let known = null; // the list stays while these pages are open
/** The files of the card, newest first. The list grows while the card is read. */
export function useCardFiles() {
  const [state, setState] = useState(() => known || { list: [], done: 0, of: 0, ready: false, error: "" });
  const [turn, setTurn] = useState(0);
  useEffect(() => {
    if (known) return undefined;
    let on = true;
    let list = [];
    findAll((part, done, of) => {
      list = [...list, ...part].sort(newestFirst);
      const next = { list, done, of, ready: done === of, error: "" };
      if (next.ready) known = next;
      if (on) setState(next);
    }).catch((e) => on && setState({ list, done: 0, of: 0, ready: true, error: errorText(e, "The SD card could not be read") }));
    return () => {
      on = false;
    };
  }, [turn]);
  const reload = () => {
    known = null;
    setState({ list: [], done: 0, of: 0, ready: false, error: "" });
    setTurn(turn + 1);
  };
  return { ...state, reload };
}

export const dayText = (day) => (day ? day.split("-").reverse().join("/") : "Clock was not set");
export const sizeText = (n) => (n < 1024 ? `${n} B` : n < 1048576 ? `${Math.round(n / 1024)} KB` : `${(n / 1048576).toFixed(1)} MB`);
