// The same program as Structured Text (IEC 61131-3), only to read and to copy into documents.
import toast from "react-hot-toast";
import { FiFileText } from "react-icons/fi";
import { Btn, saveFile } from "../../ui";
import { structuredText } from "../../lib/logic";

export default function StructuredText({ logic }) {
  const text = structuredText(logic);
  if (!text) return null;
  const copy = async () => {
    try {
      await navigator.clipboard.writeText(text);
      toast.success("Copied");
    } catch {
      saveFile("program.st", text, "text/plain"); // the browser does not allow the clipboard here
    }
  };
  return (
    <details className="bg-bg border border-line rounded-card px-4">
      <summary className="cursor-pointer min-h-[52px] flex items-center gap-2 text-[17px] font-semibold"><FiFileText className="text-accent" aria-hidden="true" /> Structured Text (ST)</summary>
      <div className="pb-4 space-y-3">
        <div className="flex flex-wrap items-center gap-2 justify-between"><p className="text-sm text-mute">The ladder diagram as statements, for documents and review. It is made from the ladder and cannot be edited.</p><Btn kind="light" onClick={copy}>COPY</Btn></div>
        <pre className="text-[13px] leading-5 overflow-auto max-h-[480px] p-3 rounded-box bg-panel border border-line font-mono" tabIndex={0}>{text}</pre>
      </div>
    </details>
  );
}
