// One picture of the device: show it, send a new one, delete it. Used by the pages Branding and Report header and footer.
import { useState } from "react";
import axios from "axios";
import toast from "react-hot-toast";
import { Btn, Field, useConfirm } from "../ui";
import { errorText, may, sendNow } from "../lib/api";
import { loadBranding } from "../lib/branding";
import { usePicture } from "../lib/picture";

const LOGO_MAX = 100 * 1024;
export default function LogoBox({ title, url, set, number, dark, note = "The pages show a neutral sign then.", reload }) {
  const [busy, setBusy] = useState(false);
  const [dialog, ask] = useConfirm();
  const picture = usePicture(set ? `${url}?N=${number}` : "");
  const change = may("BRANDING", "CONFIGURE");
  const after = () => {
    loadBranding();
    reload();
  };
  const upload = async (file) => {
    if (!file) return;
    if (file.size > LOGO_MAX) {
      toast.error("The picture is larger than 100 KB");
      return;
    }
    setBusy(true);
    try {
      await axios.post(url, file, { headers: { "Content-Type": file.type || "application/octet-stream" }, timeout: 60000 });
      toast.success("Logo saved");
      after();
    } catch (e) {
      toast.error(errorText(e));
    }
    setBusy(false);
  };
  return (
    <div className="space-y-3">
      {dialog}
      <h3 className="font-semibold text-sm">{title}</h3>
      <div className={`h-28 grid place-items-center rounded-box border border-line p-3 ${dark ? "bg-[#0d0e18]" : "bg-white"}`}>
        {set && picture ? <img src={picture} alt={title} className="max-h-full max-w-full object-contain" /> : <span className="text-sm text-gray-500">{set ? "Loading" : "No picture"}</span>}
      </div>
      {change && (
        <div className="flex flex-wrap gap-2 items-end">
          <Field
            label="PNG, JPEG or WebP, up to 100 KB"
            type="file"
            accept="image/png,image/jpeg,image/webp"
            value={undefined}
            disabled={busy}
            onChange={() => {}}
            onClick={(e) => { e.currentTarget.value = ""; }}
            onInput={(e) => upload(e.target.files?.[0])}
          />
          {set && (
            <Btn
              kind="light"
              busy={busy}
              onClick={() => ask({ title: "Delete this logo?", text: note, yes: "DELETE", danger: true, run: async () => (await sendNow("DELETE", url)) && after() })}
            >
              DELETE
            </Btn>
          )}
        </div>
      )}
    </div>
  );
}
