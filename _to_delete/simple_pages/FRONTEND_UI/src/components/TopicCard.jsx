// Some settings of one topic in one card. A page can have several of these cards and one SAVE button for all of them.
//   const cards = useCards();
//   <TopicCard cards={cards} id="REC" path="/logging" only={["DEVICE_STORAGE_RATE"]} title="Recording" Icon={FiSave} />
//   <Btn disabled={!cards.dirty} onClick={cards.save}>SAVE</Btn>
import { useEffect, useMemo, useRef, useState } from "react";
import toast from "react-hot-toast";
import { Card, ResourceState } from "../ui";
import { FormProblem, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { send, useResource } from "../lib/api";
import { choiceText } from "../lib/labels";
import { fromForm, toForm } from "../lib/schema";

export const useCards = () => {
  const list = useRef(new Map());
  const [changed, setChanged] = useState([]);
  const [busy, setBusy] = useState(false);
  const save = async () => {
    const wanted = [...list.current.values()].filter((c) => c.dirty);
    // Every card shows its own problems, so all of them are checked before the first one is sent.
    if (wanted.map((c) => c.check()).includes(false)) return;
    setBusy(true);
    let restart = false;
    let bad = 0;
    for (const c of wanted) {
      try {
        restart = (await c.send())?.RESTART || restart;
      } catch (e) {
        bad++;
        c.refuse(e);
      }
    }
    setBusy(false);
    if (bad) toast.error("Not everything was saved, see the marked card");
    else toast.success(restart ? "Saved. It works after a restart" : "Saved");
  };
  return {
    dirty: changed.length > 0,
    busy,
    save,
    undo: () => list.current.forEach((c) => c.undo()),
    isDirty: (id) => changed.includes(id),
    put: (id, card) => list.current.set(id, card),
    drop: (id) => {
      list.current.delete(id);
      setChanged((c) => c.filter((x) => x !== id));
    },
    mark: (id, on) => setChanged((c) => (c.includes(id) === on ? c : on ? [...c, id] : c.filter((x) => x !== id))),
  };
};

export default function TopicCard({ cards, id, path, only, title, note, Icon, actions, fields: words = {}, before, after, cols = "sm:grid-cols-2" }) {
  const schema = useResource(`${path}?SCHEMA=1`);
  const r = useResource(path);
  const names = only.join();
  const fields = useMemo(
    () => names.split(",").map((n) => schema.data?.FIELDS.find((f) => f.NAME === n)).filter(Boolean)
      .map((f) => ({ ...f, ...(f.CHOICES && { OPTIONS: f.CHOICES.map((c) => ({ value: c, label: choiceText(c) })) }), ...words[f.NAME] })),
    // eslint-disable-next-line react-hooks/exhaustive-deps -- the words of a card never change
    [schema.data, names]
  );
  const form = useSchemaForm(fields, {});
  const ready = !!r.data && fields.length > 0;
  const { reset, dirty } = form;
  useEffect(() => {
    if (ready) reset(toForm(fields, r.data));
    // eslint-disable-next-line react-hooks/exhaustive-deps -- only new values of the device are taken
  }, [ready, r.data, fields]);

  const { put, drop, mark } = cards;
  useEffect(() => {
    put(id, {
      dirty,
      check: form.check,
      refuse: form.refuse,
      undo: () => reset(form.before),
      send: async () => {
        const answer = await send("PUT", path, fromForm(fields, form.value, form.before));
        r.reload();
        return answer;
      },
    });
    mark(id, dirty);
  });
  // eslint-disable-next-line react-hooks/exhaustive-deps -- only when the card goes away
  useEffect(() => () => drop(id), [id]);

  return (
    <Card title={title} note={note} Icon={Icon} actions={actions?.(form)}>
      <div className="space-y-4">
        {before?.({ form, state: r.live, data: r.data })}
        {!r.data && <ResourceState r={r} what="these settings" />}
        {!schema.data && schema.error && <ResourceState r={schema} what="the field list" />}
        {ready && form.value[fields[0].NAME] !== undefined && <SchemaFields form={form} topic={path} disabled={cards.busy} cols={cols} isSet={(n) => !!r.data[`${n}_SET`]} />}
        <FormProblem form={form} />
        {after?.({ form, state: r.live, data: r.data })}
      </div>
    </Card>
  );
}
