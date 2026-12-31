/** The tank from the side, with its float sensors and warning levels. */
export default function Tank({ w, small }) {
  const top = w.MAX_LEVEL || 1;
  const known = w.LEVEL !== null && w.LEVEL !== undefined;
  const at = (level) => `${Math.min(100, Math.max(0, (level / top) * 100))}%`;
  const wet = (w.SENSORS || []).filter((s) => s.WET).map((s) => s.LEVEL);
  const shown = known ? w.LEVEL : Math.max(0, ...wet);
  return (
    <div className="flex gap-3 items-stretch">
      <div
        className={`relative flex-1 min-w-0 border-2 border-t-0 border-line rounded-b-xl overflow-hidden bg-panel ${small ? "h-32" : "h-64"}`}
        role="img"
        aria-label={known ? `Level ${w.LEVEL} ft of ${top} ft` : `Water at least at ${shown} ft`}
      >
        <div className="absolute inset-x-0 bottom-0 bg-water transition-[height] duration-700" style={{ height: at(shown) }} />
        {!small && (
          <>
            <div className="absolute inset-x-0 border-t-2 border-dashed border-warn" style={{ bottom: at(w.HIGH_LEVEL) }} />
            <div className="absolute inset-x-0 border-t-2 border-dashed border-bad" style={{ bottom: at(w.CRITICAL_LEVEL) }} />
          </>
        )}
        {(w.SENSORS || []).map((s) => (
          <span
            key={s.NUMBER}
            title={`Sensor ${s.NUMBER}, ${s.LEVEL} ft`}
            className={`absolute left-3 h-4 w-4 -mb-2 rounded-full border-2 border-white ${s.WET ? "bg-accent" : "bg-gray-400"}`}
            style={{ bottom: at(s.LEVEL) }}
          />
        ))}
      </div>
      {!small && (
        <div className="relative w-28 text-xs text-mute tabular-nums" aria-hidden="true">
          <span className="absolute -translate-y-0 text-bad-ink" style={{ bottom: at(w.CRITICAL_LEVEL) }}>{w.CRITICAL_LEVEL} ft critical</span>
          <span className="absolute translate-y-full text-warn-ink" style={{ bottom: at(w.HIGH_LEVEL) }}>{w.HIGH_LEVEL} ft high</span>
          <span className="absolute bottom-0">0 ft</span>
        </div>
      )}
    </div>
  );
}
