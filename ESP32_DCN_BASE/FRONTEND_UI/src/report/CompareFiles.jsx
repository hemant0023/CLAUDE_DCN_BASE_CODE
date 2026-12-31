// Compares the chosen files: by slave, batch or file. list: [{ file, table }]
import { useMemo, useState } from "react";
import { FiColumns } from "react-icons/fi";
import { Btn, Card, Note, Pick } from "../ui";
import CompareResult from "./CompareResult";
import { batchText } from "./card";
import { COMPARE_MOST, layOf, sourcesOf, spanOf, waysOf } from "./selection";
import { timeText } from "./table";

export default function CompareFiles({ list, onClose }) {
  const files = list.map((x) => x.file);
  const ways = waysOf(files);
  const [by, setBy] = useState(ways[0]?.value);
  const way = ways.find((w) => w.value === by);
  const sources = useMemo(() => (way ? sourcesOf(list, way) : []), [list, way]);
  const bad = sources.find((s) => !s.table.rows.length || !s.table.columns.some((c) => c.type === "TIME"));
  const facts = [["Files", String(files.length)], ["Batch", [...new Set(files.map((f) => batchText(f.batch)))].join(", ")],
    ...(bad ? [] : sources.map((s) => {
      const { from, to } = spanOf(s.table);
      return [`Time of ${s.name}`, `${timeText(from)} to ${timeText(to)}`];
    }))];
  return (
    <>
      <Card title="Compare" Icon={FiColumns} note="Values with the same name and unit are compared" actions={<Btn kind="light" onClick={onClose}>BACK TO THE FILES</Btn>}>
        {ways.length > 0
          ? <div className="max-w-xs"><Pick label="Compare" value={by} onChange={setBy} options={ways} /></div>
          : <Note kind="warn">These files cannot be compared. Choose files of 2 to {COMPARE_MOST} slaves, batches or files.</Note>}
        {bad && <Note kind="warn">{bad.name} has no rows with date and time.</Note>}
      </Card>
      {way && !bad && <CompareResult key={by} sources={sources} lay={layOf(sources)} facts={facts} name={`Compare_${way.label}`} />}
    </>
  );
}
