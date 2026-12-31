// A button that opens a small panel. It closes on Escape, a click outside, or when `children` calls close.
import { useEffect, useRef, useState } from "react";

export default function Popover({ label, button, className = "", onOpen, children }) {
  const [open, setOpen] = useState(false);
  const box = useRef(null);

  useEffect(() => {
    if (!open) return undefined;
    const outside = (e) => !box.current?.contains(e.target) && setOpen(false);
    const escape = (e) => e.key === "Escape" && setOpen(false);
    document.addEventListener("pointerdown", outside);
    document.addEventListener("keydown", escape);
    return () => {
      document.removeEventListener("pointerdown", outside);
      document.removeEventListener("keydown", escape);
    };
  }, [open]);

  const toggle = () => {
    if (!open) onOpen?.();
    setOpen(!open);
  };
  return (
    <div ref={box} className="relative">
      <button type="button" onClick={toggle} aria-label={label} title={label} aria-expanded={open} className={className}>
        {button}
      </button>
      {open && (
        <div className="page-in fixed inset-x-2 top-16 sm:absolute sm:inset-x-auto sm:right-0 sm:top-full sm:mt-2 z-50 sm:w-80 max-h-[75vh] overflow-y-auto bg-bg border border-line rounded-card shadow-xl">
          {children(() => setOpen(false))}
        </div>
      )}
    </div>
  );
}
