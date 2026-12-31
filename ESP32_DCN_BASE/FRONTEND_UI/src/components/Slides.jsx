// The slides of a slave: arrows, dots, the arrow keys, or a swipe on a phone.
import { useRef, useState } from "react";
import { FiChevronLeft, FiChevronRight } from "react-icons/fi";
import ErrorBoundary from "../ErrorBoundary";

const SWIPE_PX = 45;
const Arrow = ({ label, onClick, children }) => (
  <button type="button" aria-label={label} onClick={onClick} className="h-10 w-10 shrink-0 grid place-items-center rounded-box border border-line hover:bg-panel">{children}</button>
);

export default function Slides({ slides }) {
  const [at, setAt] = useState(0);
  const [side, setSide] = useState(1);
  const from = useRef(null);
  const here = Math.min(at, slides.length - 1);
  const slide = slides[here];
  const go = (step) => {
    setSide(step);
    setAt((here + step + slides.length) % slides.length);
  };
  if (!slide) return null;
  const many = slides.length > 1;
  const key = (e) => {
    if (!many || !["ArrowLeft", "ArrowRight"].includes(e.key) || /INPUT|SELECT/.test(e.target.tagName)) return;
    e.preventDefault();
    go(e.key === "ArrowLeft" ? -1 : 1);
  };
  const up = (e) => {
    const far = from.current === null ? 0 : e.clientX - from.current;
    from.current = null;
    if (many && Math.abs(far) > SWIPE_PX) go(far > 0 ? -1 : 1);
  };
  return (
    <div role="group" aria-roledescription="slides" aria-label={slide.title} onKeyDown={key}>
      <div className="flex items-center justify-between gap-2 mb-3">
        {many && <Arrow label="Slide before" onClick={() => go(-1)}><FiChevronLeft /></Arrow>}
        <div className="min-w-0 flex-1 text-center">
          <h3 className="font-semibold text-sm truncate">{slide.title}</h3>
          {many && (
            <div className="flex justify-center flex-wrap">
              {slides.map((s, i) => (
                <button key={s.title} type="button" aria-label={s.title} aria-current={i === here} title={s.title} onClick={() => { setSide(i > here ? 1 : -1); setAt(i); }} className="h-5 px-[3px] grid place-items-center">
                  <span className={`h-2 rounded-full transition-all ${i === here ? "w-5 bg-accent" : "w-2 bg-line hover:bg-mute"}`} />
                </button>
              ))}
            </div>
          )}
        </div>
        {many && <Arrow label="Next slide" onClick={() => go(1)}><FiChevronRight /></Arrow>}
      </div>
      <div
        key={slide.title}
        className="slide-in overflow-hidden touch-pan-y"
        style={{ "--side": side }}
        onPointerDown={(e) => { from.current = e.pointerType === "mouse" ? null : e.clientX; }}
        onPointerUp={up}
        onPointerCancel={() => { from.current = null; }}
      >
        <ErrorBoundary key={slide.title}>{slide.show}</ErrorBoundary>
      </div>
    </div>
  );
}
