// A button for a long test on the device, and the card with the test of a server. Shared by several pages.
import { useState } from "react";
import { Btn, Card, Note } from "../ui";
import { errorText, may, send } from "../lib/api";
import { sentence } from "../lib/labels";

/** A button that starts a long test on the device and shows how it ended. */
export const TestButton = ({ url, body = {}, label, disabled }) => {
  const [state, setState] = useState(null);
  const run = async () => {
    setState({ busy: true });
    try {
      const answer = await send("POST", url, body);
      setState({ kind: "good", text: sentence(answer.MESSAGE) || "Done" });
    } catch (e) {
      setState({ kind: "error", text: errorText(e) });
    }
  };
  return (
    <div className="space-y-3">
      <Btn kind="light" busy={state?.busy} disabled={disabled} onClick={run}>{label}</Btn>
      {state?.text && <Note kind={state.kind}>{state.text}</Note>}
    </div>
  );
};

export const ServerTest = ({ url, module }) =>
  may(module, "CONFIGURE") && (
    <Card title="Test" note="Uses the saved settings, so save first">
      <TestButton url={url} label="TEST THE CONNECTION" />
    </Card>
  );
