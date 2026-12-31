// The certificate of this DCN, and one that checks the other side. Both count for HTTP and MQTT. The texts never come back.
import { FiShield } from "react-icons/fi";
import { Badge, Btn, Card, Page, ResourceState, useConfirm } from "../ui";
import CertBlock from "../components/CertBlock";
import { may, sendNow, useResource } from "../lib/api";
import { sentence } from "../lib/labels";

export const page = {
  to: "/certificates", label: "Certificates", note: "Of this DCN, and for client verification", Icon: FiShield, need: "CERTIFICATES", group: "SETTINGS", section: "Servers", order: 24,
};

const DCN = {
  DCN_CERT: ["Certificate of this DCN", "CERTIFICATE"],
  DCN_KEY: ["Private key of this DCN", "PRIVATE KEY"],
  DCN_CA: ["Certificate of the authority above it, optional", "CERTIFICATE", true],
};
const CLIENT = { CLIENT_CA: ["Certificate for client verification", "CERTIFICATE"] };

/** Lets only browsers in that have a certificate. */
function ClientCheck({ stored }) {
  const r = useResource(may("HTTP") ? "/web-server" : null);
  const [dialog, ask] = useConfirm();
  const on = r.data?.CLIENT_CHECK;
  const change = () =>
    ask({
      title: on ? "Let every browser in again?" : "Only browsers with a certificate?",
      text: on
        ? "The login with user ID and password stays."
        : "Install a certificate that is signed by the certificate for client verification in this browser first. If no browser with one connects within 5 minutes, the device switches this off again.",
      yes: on ? "SWITCH OFF" : "SWITCH ON",
      danger: !on,
      run: async () => (await sendNow("PUT", "/web-server", { CLIENT_CHECK: !on })) && r.reload(),
    });
  return (
    <Card title="Check browsers" note="Only browsers with a certificate that the client verification accepts can open these pages">
      {dialog}
      <ResourceState r={r} what="this setting" />
      {r.data && (
        <div className="flex flex-wrap items-center justify-between gap-3">
          <Badge kind={on ? "good" : "off"}>{on ? sentence(r.live?.CLIENT_CHECK) : "Off"}</Badge>
          {may("HTTP", "CONFIGURE") && <Btn kind="light" disabled={!on && !stored} onClick={change}>{on ? "SWITCH OFF" : "SWITCH ON"}</Btn>}
        </div>
      )}
    </Card>
  );
}

export default function Certificates() {
  const r = useResource("/certificates");
  const [dialog, ask] = useConfirm();
  const renew = () =>
    ask({
      title: "Make a new certificate?",
      text: "The browser shows its warning again, because it does not know the new certificate. An uploaded certificate is deleted.",
      yes: "MAKE NEW",
      run: async () => (await sendNow("POST", "/certificates/new-dcn", {})) && r.reload(),
    });
  return (
    <Page title="Certificates" note="For HTTP and MQTT. Stored texts and keys are never shown">
      {dialog}
      <ResourceState r={r} what="the certificates" />
      {r.data && (
        <>
          <CertBlock
            title="DCN certificate" note="For the web pages of this device and for its MQTT and HTTP connections" names={DCN} r={r}
            removeText="The device uses the certificate again that it made itself."
            extra={<Btn kind="light" onClick={renew}>MAKE A NEW ONE</Btn>}
          />
          <CertBlock
            title="Client verification" note="Checks the MQTT broker and the HTTP server, and the browsers if you switch that on below. Without it, the well-known public authorities are trusted" names={CLIENT} r={r}
            removeText="A server with its own authority is refused then."
          />
          <ClientCheck stored={r.data.CERTIFICATES.some((c) => c.NAME === "CLIENT_CA" && c.SET)} />
        </>
      )}
    </Page>
  );
}
