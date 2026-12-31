// Port test: one question to a slave, one write, or free bytes on a port. For the first contact with a new device.
import { useState } from "react";
import { FiSend } from "react-icons/fi";
import { Btn, Card, Dialog, Facts, Field, Grid, Note, Page, Pick, Table, Tabs, num } from "../ui";
import { errorText, may, send } from "../lib/api";
import { sentence } from "../lib/labels";
import { PORTS } from "../lib/lists";

export const page = {
  to: "/bus-test", label: "Port test", note: "Read and write registers by hand", Icon: FiSend, need: "PORT_TEST", group: "SETTINGS", section: "Service", order: 76,
};

const READ = [{ value: 3, label: "3, holding registers" }, { value: 4, label: "4, input registers" }, { value: 1, label: "1, coils" }, { value: 2, label: "2, input bits" }];
const WRITE = [{ value: 6, label: "6, one register" }, { value: 16, label: "16, registers" }, { value: 5, label: "5, one coil" }, { value: 15, label: "15, coils" }];
const hex = (n) => `0x${n.toString(16).toUpperCase().padStart(4, "0")}`;
const signed = (n) => (n > 32767 ? n - 65536 : n);
/** Two registers as a decimal number, first word first. */
const float = (a, b) => {
  const v = new DataView(new ArrayBuffer(4));
  v.setUint16(0, a);
  v.setUint16(2, b);
  const x = v.getFloat32(0);
  return Number.isFinite(x) && (x === 0 || (Math.abs(x) > 1e-6 && Math.abs(x) < 1e12)) ? String(+x.toPrecision(7)) : "";
};

function Modbus({ write }) {
  const [v, setV] = useState({ PORT: "RS485_1", HOST: "", TCP_PORT: "502", SLAVE: "1", FUNCTION: write ? 6 : 3, ADDRESS: "0", COUNT: "10", VALUES: "" });
  const [answer, setAnswer] = useState(null);
  const [sure, setSure] = useState(false);
  const set = (key) => (x) => setV({ ...v, [key]: x });
  const values = v.VALUES.split(/[\s,;]+/).filter(Boolean).map(Number);
  const go = async () => {
    setSure(false);
    setAnswer({ busy: true });
    const body = {
      PORT: v.PORT, SLAVE: +v.SLAVE, FUNCTION: v.FUNCTION, ADDRESS: +v.ADDRESS,
      ...(v.PORT === "TCP" && { HOST: v.HOST.trim(), TCP_PORT: +v.TCP_PORT }),
      ...(write ? { VALUES: values } : { COUNT: +v.COUNT }),
    };
    try {
      const a = await send("POST", write ? "/modbus/write" : "/modbus/read", body);
      setAnswer({ ok: true, text: sentence(a.MESSAGE) || "The device answered", data: a.DATA, from: +v.ADDRESS, bits: v.FUNCTION < 3 });
    } catch (e) {
      setAnswer({ text: errorText(e) });
    }
  };
  const list = answer?.data?.VALUES;
  const start = (e) => {
    e.preventDefault();
    if (write) setSure(true);
    else go();
  };
  return (
    <form onSubmit={start} className="space-y-4">
      {sure && (
        <Dialog title="Write to this device?" onClose={() => setSure(false)}>
          <p className="text-sm mb-5">
            The value{values.length > 1 ? "s" : ""} <b>{values.join(", ")}</b> go to address {v.ADDRESS} of slave {v.SLAVE}{+v.SLAVE === 0 && ", which means all devices on the line"}. This can start or stop a machine.
          </p>
          <div className="flex justify-end gap-2">
            <Btn kind="light" onClick={() => setSure(false)}>CANCEL</Btn>
            <Btn kind="red" onClick={go}>WRITE</Btn>
          </div>
        </Dialog>
      )}
      <Card>
        <Grid>
          <Pick label="Port" value={v.PORT} onChange={set("PORT")} options={PORTS.filter((p) => p.value !== "BOARD" && p.value !== "LOGIC")} />
          {v.PORT === "TCP" && <Field label="IP address" value={v.HOST} onChange={set("HOST")} placeholder="192.168.1.50" />}
          {v.PORT === "TCP" && <Field label="TCP port" type="number" value={v.TCP_PORT} onChange={set("TCP_PORT")} />}
          <Field label="Slave address" type="number" value={v.SLAVE} onChange={set("SLAVE")} hint={write ? "0: all devices on the line, without an answer" : "1 to 247"} />
          <Pick label="Function" value={v.FUNCTION} onChange={set("FUNCTION")} options={write ? WRITE : READ} />
          <Field label="Address" type="number" value={v.ADDRESS} onChange={set("ADDRESS")} hint="As on the line, from 0. 40001 in a manual is mostly 0" />
          {write
            ? <Field label="Values" value={v.VALUES} onChange={set("VALUES")} hint="One, or several with a comma between. 0 to 65535" />
            : <Field label="How many" type="number" value={v.COUNT} onChange={set("COUNT")} hint="1 to 125" />}
        </Grid>
        <div className="flex justify-end mt-4">
          <Btn type="submit" busy={answer?.busy} disabled={write && (!values.length || values.some(Number.isNaN))}>{write ? "WRITE" : "READ"}</Btn>
        </div>
      </Card>
      {answer?.text && <Note kind={answer.ok ? "good" : "error"}>{answer.text}</Note>}
      {answer?.data && <Facts rows={[["Answer time", `${num(answer.data.TIME_MS)} ms`]]} />}
      {list && (answer.bits ? (
        <Table head={["Address", "Value"]} rows={list.map((x, i) => [answer.from + i, x ? "On" : "Off"])} />
      ) : (
        <Table
          head={["Address", "Number", "With sign", "Hexadecimal", "Decimal ABCD", "Decimal CDAB"]}
          right={[1, 2, 3, 4, 5]}
          rows={list.map((x, i) => [
            answer.from + i, x, signed(x), hex(x),
            i + 1 < list.length ? float(x, list[i + 1]) : "", i + 1 < list.length ? float(list[i + 1], x) : "",
          ])}
        />
      ))}
    </form>
  );
}

function Serial() {
  const [v, setV] = useState({ PORT: "RS232", KIND: "TEXT", DATA: "" });
  const [answer, setAnswer] = useState(null);
  const go = async (e) => {
    e.preventDefault();
    setAnswer({ busy: true });
    try {
      const a = await send("POST", "/serial/send", { PORT: v.PORT, [v.KIND]: v.DATA });
      setAnswer({ ok: true, text: sentence(a.MESSAGE) || "Sent", data: a.DATA });
    } catch (error) {
      setAnswer({ text: errorText(error) });
    }
  };
  return (
    <form onSubmit={go} className="space-y-4">
      <Card>
        <Grid>
          <Pick label="Port" value={v.PORT} onChange={(PORT) => setV({ ...v, PORT })} options={PORTS.filter((p) => /^RS/.test(p.value))} />
          <Pick label="Send as" value={v.KIND} onChange={(KIND) => setV({ ...v, KIND })} options={[{ value: "TEXT", label: "Text" }, { value: "HEX", label: "Bytes, such as 01 03 00 00" }]} />
          <Field label="What to send" value={v.DATA} onChange={(DATA) => setV({ ...v, DATA })} />
        </Grid>
        <div className="flex justify-end mt-4"><Btn type="submit" busy={answer?.busy} disabled={!v.DATA}>SEND</Btn></div>
      </Card>
      {answer?.text && <Note kind={answer.ok ? "good" : "error"}>{answer.text}</Note>}
      {answer?.data && <Facts rows={[["Bytes in the answer", answer.data.BYTES], ["As bytes", answer.data.HEX || "None"], ["As text", answer.data.TEXT || "None"]]} />}
    </form>
  );
}

export default function BusTest() {
  const [tab, setTab] = useState("READ");
  return (
    <Page title="Port test" note="Talk to one device on a port, to find its address and registers">
      {!may("PORT_TEST", "CONTROL") ? <Note kind="warn">Your role may not use the port test.</Note> : (
        <>
          <Tabs tabs={[{ id: "READ", label: "Read registers" }, { id: "WRITE", label: "Write registers" }, { id: "SERIAL", label: "Free text or bytes" }]} value={tab} onChange={setTab} />
          {tab === "SERIAL" ? <Serial /> : <Modbus key={tab} write={tab === "WRITE"} />}
        </>
      )}
    </Page>
  );
}
