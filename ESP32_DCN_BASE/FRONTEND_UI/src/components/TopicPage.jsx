// One settings page: the state of the part, the form made from ?SCHEMA=1, and the way back to the defaults.
// What is special about a topic (sections, extra buttons) is in the file of its page in src/pages.
import { useEffect, useMemo, useState } from "react";
import toast from "react-hot-toast";
import { Badge, Btn, Card, Facts, Loading, Note, Page, Refresh, ResourceState, useConfirm } from "../ui";
import { FormProblem, LeaveGuard, SchemaFields, useSchemaForm } from "../ui/schemaForm";
import { errorText, may, send, useResource } from "../lib/api";
import { choiceText, words, sentence } from "../lib/labels";
import { fromForm, toForm } from "../lib/schema";

const stateText = (key, x) => {
  if (x === true) return "Yes";
  if (x === false) return "No";
  if (/^LAST_(CONNECTED|SYNC|INTERNET_TIME)$/.test(key) && x > 1e9) return new Date(x * 1000).toLocaleString("en-IN");
  if (key === "LAST_RX") return x > 1e9 ? new Date(x * 1000).toLocaleString("en-IN") : `${x} s after the start`;
  if (/_DBM$/.test(key) && x) return `${x} dBm`;
  if (/_PERCENT$/.test(key)) return `${x} %`;
  if (typeof x === "string" && /^[A-Z][A-Z _,.]+$/.test(x)) return sentence(x.replaceAll("_", " "));
  return x;
};
const STATE_LABELS = {
  FITTED: "Is there", TX_COUNT: "Bytes sent", RX_COUNT: "Bytes received", ERROR_COUNT: "Errors", LAST_RX: "Last message received", OVER: "Goes over",
  SIGNAL_DBM: "Signal strength", SIGNAL_PERCENT: "Signal in percent", SIGNAL: "Signal",
};
/** The state as simple facts. Lists and groups need a page part of their own. */
export const stateRows = (state, leave = []) =>
  Object.entries(state || {})
    .filter(([key, x]) => (x === null || typeof x !== "object") && !leave.includes(key))
    .map(([key, x]) => [STATE_LABELS[key] || words(key), x === null ? "Not yet" : stateText(key, x) === "" ? "None" : stateText(key, x)]);

function Form({ topic, path, schema, r, data, extra }) {
  const fields = useMemo(
    () => schema.map((f) => ({ ...f, ...(f.CHOICES && { OPTIONS: f.CHOICES.map((c) => ({ value: c, label: topic.choices?.[f.NAME]?.[c] || choiceText(c) })) }), ...topic.fields?.[f.NAME] })),
    [schema, topic]
  );
  const form = useSchemaForm(fields, toForm(fields, data));
  const [busy, setBusy] = useState(false);
  const [dialog, ask] = useConfirm();
  const change = may(topic.module, "CONFIGURE");
  const isSet = (name) => !!data[`${name}_SET`];

  // Values that were read again are taken, but never over something that the person has typed.
  const { dirty, reset } = form;
  const [taken, setTaken] = useState(data);
  useEffect(() => {
    if (data !== taken && !dirty) {
      setTaken(data);
      reset(toForm(fields, data));
    }
  }, [data, taken, dirty, reset, fields]);

  const save = async (e) => {
    e.preventDefault();
    if (!form.check()) return;
    setBusy(true);
    try {
      const answer = await send("PUT", path, fromForm(fields, form.value, form.before));
      toast.success(answer.RESTART ? "Saved. It works after a restart" : "Saved");
      form.reset({ ...form.value, ...Object.fromEntries(fields.filter((f) => f.SECRET).map((f) => [f.NAME, ""])) });
      topic.afterSave?.();
      r.reload();
    } catch (error) {
      form.refuse(error);
    }
    setBusy(false);
  };
  const toDefaults = async () => {
    setBusy(true);
    try {
      await send("DELETE", path);
      toast.success("The defaults are back");
      form.reset(form.before);
      topic.afterSave?.();
      r.reload();
    } catch (error) {
      toast.error(errorText(error));
    }
    setBusy(false);
  };

  const hidden = topic.hide?.(form.value) || [];
  const named = (topic.sections || []).flatMap((s) => s.fields);
  const others = fields.map((f) => f.NAME).filter((n) => !named.includes(n));
  const sections = [...(others.length ? [{ title: topic.sections ? "More" : "Settings", fields: others }] : [])];
  const all = topic.sections ? [...topic.sections, ...sections] : sections;
  return (
    <form onSubmit={save} noValidate className="space-y-4">
      {dialog}
      <LeaveGuard when={form.dirty} />
      {!change && <Note>Your role may look at these settings, but not change them.</Note>}
      {extra?.({ form, change, state: r.live, reload: r.reload })}
      {all.map((s) => {
        const names = s.fields.filter((n) => fields.some((f) => f.NAME === n));
        if (names.every((n) => hidden.includes(n))) return null;
        return (
          <Card key={s.title} title={s.title} note={s.note}>
            <SchemaFields form={form} topic={path} only={names} hidden={hidden} disabled={!change || busy} isSet={isSet} cols={topic.cols} />
          </Card>
        );
      })}
      <FormProblem form={form} />
      {change && (
        <div className={`sticky ${topic.window ? "bottom-0" : "bottom-9"} z-10 -mx-1 px-1 py-2 bg-bg flex flex-wrap justify-end gap-2`}>
          {may(topic.defaultsNeed, "CONFIGURE") && (
            <Btn
              kind="light"
              disabled={busy}
              onClick={() => ask({
                title: "Back to the defaults?",
                text: "All settings on this page get their standard values. Stored passwords of this page are deleted.",
                yes: "SET DEFAULTS",
                danger: true,
                run: toDefaults,
              })}
            >
              DEFAULTS
            </Btn>
          )}
          <Btn kind="light" disabled={!form.dirty || busy} onClick={() => form.reset(form.before)}>UNDO</Btn>
          <Btn type="submit" busy={busy} disabled={!form.dirty}>SAVE</Btn>
        </div>
      )}
    </form>
  );
}

/** The state is read when the page opens, after saving and with REFRESH, not again and again.
 * State and form of one address, without a page title. Used for the four RS485 ports too. */
export function TopicBody({ topic, path }) {
  const schema = useResource(`${path}?SCHEMA=1`);
  const r = useResource(path, { poll: topic.poll });
  const State = topic.State;
  const rows = topic.state === false ? [] : stateRows(r.live, topic.leave);
  return (
    <div className="space-y-4">
      {!r.data && <ResourceState r={r} what="these settings" />}
      {r.data && r.error && <Note kind="warn">The values could not be read again: {r.error}</Note>}
      {!schema.data && schema.error && <ResourceState r={schema} what="the field list" />}
      {r.data && !r.saved && topic.state !== false && <p className="text-sm text-mute"><Badge>Defaults</Badge> Nothing was saved on this page yet.</p>}
      {rows.length > 0 && <Card title="Now" actions={<Refresh onClick={r.reload} busy={r.loading} />}><Facts rows={rows} /></Card>}
      {State && r.live && <State state={r.live} data={r.data} reload={r.reload} />}
      {r.data && !schema.data && !schema.error && <Loading />}
      {r.data && schema.data && <Form topic={topic} path={path} schema={schema.data.FIELDS} r={r} data={topic.of ? topic.of(r.data) : r.data} extra={topic.extra} />}
      {topic.After && r.data && <topic.After data={r.data} state={r.live} reload={r.reload} />}
    </div>
  );
}

export default function TopicPage({ topic }) {
  return (
    <Page title={topic.title} note={topic.note}>
      <TopicBody topic={topic} path={topic.path} />
    </Page>
  );
}
