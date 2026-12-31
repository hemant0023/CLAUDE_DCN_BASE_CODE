// Long lists: a table with its own scrolling, and the bar below it with page numbers, page size and total.
import { useState } from "react";
import { FiChevronLeft, FiChevronRight, FiChevronsLeft, FiChevronsRight } from "react-icons/fi";
import { Table, num } from "./index";

const SIZES = [10, 25, 50, 100];

/** The page numbers around `page`: 1 … 4 5 6 … 20, with null for a gap. */
const pageNumbers = (page, pages) => {
  const near = [1, page - 1, page, page + 1, pages].filter((n) => n >= 1 && n <= pages);
  const list = [...new Set(near)].sort((a, b) => a - b);
  return list.flatMap((n, i) => (i && n - list[i - 1] > 1 ? [null, n] : [n]));
};

const Step = ({ label, Icon, disabled, onClick }) => (
  <button
    type="button"
    aria-label={label}
    title={label}
    disabled={disabled}
    onClick={onClick}
    className="h-10 w-10 grid place-items-center rounded-box border border-line enabled:hover:bg-panel disabled:opacity-40"
  >
    <Icon size={18} />
  </button>
);

/**
 * total: the rows of all pages. Leave it out when the device does not tell it, and give `more` instead.
 * onSize: only when the page size can be chosen.
 */
export const Pager = ({ page, size, total, more, onChange, onSize, disabled }) => {
  const known = total !== undefined;
  const pages = known ? Math.max(1, Math.ceil(total / size)) : page + (more ? 1 : 0);
  const first = (page - 1) * size + 1;
  if (known ? !total : pages === 1) return null;
  const go = (to) => () => onChange(to);
  return (
    <div className="print:hidden flex flex-wrap items-center justify-between gap-3 mt-3 text-sm">
      <p className="text-mute tabular-nums">
        {known ? `${num(first)} to ${num(Math.min(first + size - 1, total))} of ${num(total)}` : `Page ${page}`}
      </p>
      <nav aria-label="Pages of the list" className="flex items-center gap-1">
        {known && <Step label="First page" Icon={FiChevronsLeft} disabled={disabled || page === 1} onClick={go(1)} />}
        <Step label="Previous page" Icon={FiChevronLeft} disabled={disabled || page === 1} onClick={go(page - 1)} />
        {known &&
          pageNumbers(page, pages).map((n, i) =>
            n ? (
              <button
                key={n}
                type="button"
                disabled={disabled}
                aria-label={`Page ${n}`}
                aria-current={n === page ? "page" : undefined}
                onClick={go(n)}
                className={`h-10 min-w-10 px-2 rounded-box font-semibold tabular-nums ${n === page ? "bg-accent text-onaccent" : "hidden sm:block hover:bg-panel"}`}
              >
                {n}
              </button>
            ) : (
              <span key={`gap${i}`} className="hidden sm:block px-1 text-mute">…</span>
            )
          )}
        <Step label="Next page" Icon={FiChevronRight} disabled={disabled || page >= pages} onClick={go(page + 1)} />
        {known && <Step label="Last page" Icon={FiChevronsRight} disabled={disabled || page >= pages} onClick={go(pages)} />}
      </nav>
      {onSize && (
        <label className="flex items-center gap-2 text-mute">
          Rows on a page
          <select
            value={size}
            onChange={(e) => onSize(+e.target.value)}
            className="h-10 px-2 rounded-box border border-line bg-bg text-ink"
          >
            {SIZES.map((n) => <option key={n} value={n}>{n}</option>)}
          </select>
        </label>
      )}
    </div>
  );
};

/** On a wide screen the table scrolls inside itself, so its headings stay in sight. */
export const ScrollTable = (props) => <Table max="sm:max-h-[70vh]" {...props} />;

/** A list that is in the browser already. `row` turns one item into its cells. A shorter list goes back to its last page. */
export const PagedTable = ({ items, row, start = 25, ...table }) => {
  const [page, setPage] = useState(1);
  const [size, setSize] = useState(start);
  const here = Math.min(page, Math.max(1, Math.ceil(items.length / size)));
  const changeSize = (n) => {
    setPage(Math.floor(((here - 1) * size) / n) + 1);
    setSize(n);
  };
  return (
    <div>
      <ScrollTable {...table} rows={items.slice((here - 1) * size, here * size).map(row)} />
      <Pager page={here} size={size} total={items.length} onChange={setPage} onSize={items.length > SIZES[0] ? changeSize : undefined} />
    </div>
  );
};
