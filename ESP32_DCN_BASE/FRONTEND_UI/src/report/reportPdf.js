// The layout of a report on paper: heading with logo, details, results, charts and the table. Used by the pages Report and Compare.
import { A3, A4, Pdf, fitText, loadPicture, textWidth, wrapText } from "./pdf";

/** The most columns of one table. The width of each column and the size of the letters adjust themselves. */
export const PDF_COLUMNS_MAX = 25;
/** More rows make a file that nobody prints. The report says so when rows are left out. */
export const PDF_ROWS_MAX = 10000;

const EDGE = 28;
const FOOT = 34;
const INK = "#14110f";
const SOFT = "#5a5f6b";
const LINE = "#d9dce2";
const PANEL = "#f3f4f6";
// The same colours as --s1 to --s8 on a light background.
const COLOURS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"];
/** Black or white, whichever can be read on this colour. */
const textOn = (hex) => {
  const [r, g, b] = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
  return r * 0.299 + g * 0.587 + b * 0.114 > 160 ? INK : "#ffffff";
};
const flat = ([w, h]) => [h, w];

/* ---------- table ---------- */
const PAD = 3;
/** The widths that the columns need at this letter size. Headings may use several lines. */
const needs = (t, size) => t.head.map((h, i) => {
  const words = Math.max(...h.split(/\s+/).map((w) => textWidth(w, size, true)));
  return Math.max(words, t.longest[i] ? textWidth(t.longest[i], size, t.foot) : 0, size * 2) + 2 * PAD;
});
const sum = (list) => list.reduce((a, b) => a + b, 0);
/** The widest text of each column, measured once. */
const measured = (t) => ({
  ...t,
  longest: t.head.map((_, i) => {
    let best = "";
    let most = 0;
    [...t.rows, ...(t.foot ? [t.foot] : [])].forEach((r) => {
      const s = String(r[i] ?? "");
      if (s.length <= most * 0.6 && s.length < best.length) return;
      const w = textWidth(s, 1);
      if (w > most) {
        most = w;
        best = s;
      }
    });
    return best;
  }),
});
/** The largest letters with which the table fits this width. */
const sizeFor = (t, width, largest = 8.5) => {
  for (let size = largest; size >= 4; size -= 0.25) if (sum(needs(t, size)) <= width) return size;
  return 0;
};
/** The smallest paper on which the table can be read well. */
const paperFor = (tables) => {
  const fits = (paper, least) => tables.every((t) => sizeFor(t, paper[0] - 2 * EDGE) >= least);
  if (fits(A4, 7)) return A4;
  if (fits(flat(A4), 5.5)) return flat(A4);
  return flat(A3);
};

/* ---------- the parts of a report ---------- */
class Report {
  constructor(paper, { title, look, logo, made }) {
    Object.assign(this, { paper, title, look, logo, made, doc: new Pdf(title), y: 0, colour: look.colour, onColour: textOn(look.colour) });
    this.width = paper[0] - 2 * EDGE;
    this.next(true);
  }
  next(first) {
    const { doc, paper, look, logo, title } = this;
    doc.addPage(paper);
    if (first) {
      const k = logo ? Math.min(110 / logo.w, 34 / logo.h) : 0;
      const wide = logo ? logo.w * k + 12 : 0;
      const right = look.logoRight;
      if (logo) doc.picture(right ? paper[0] - EDGE - logo.w * k : EDGE, 24, logo.w * k, logo.h * k, logo);
      const x = right ? EDGE : EDGE + wide;
      // The name and up to three smaller lines, each one cut before it runs into the logo.
      const lines = look.lines.slice(0, 3);
      let y = lines.length > 1 ? 32 : 38;
      doc.text(x, y, fitText(look.name, this.width - wide, 13, true), { size: 13, bold: true });
      lines.forEach((l) => {
        y += lines.length > 1 ? 11 : 14;
        doc.text(x, y, fitText(l, this.width - wide, 9), { size: 9, colour: SOFT });
      });
      const under = Math.max(66, y + 8);
      doc.line([[EDGE, under], [paper[0] - EDGE, under]], this.colour, 1.5);
      this.y = under + 22;
      wrapText(title, this.width, 16, true).forEach((l) => {
        doc.text(EDGE, this.y, l, { size: 16, bold: true });
        this.y += 19;
      });
      this.y += 4;
    } else {
      doc.text(EDGE, 28, fitText(title, this.width, 9, true), { bold: true, colour: SOFT });
      doc.line([[EDGE, 34], [paper[0] - EDGE, 34]]);
      this.y = 48;
    }
  }
  room(height) {
    if (this.y + height > this.paper[1] - FOOT - 8) this.next();
  }
  heading(text, with_ = 60) {
    this.room(with_);
    this.y += 10;
    this.doc.text(EDGE, this.y, text, { size: 11.5, bold: true, colour: this.colour });
    this.y += 9;
  }
  note(text) {
    wrapText(text, this.width, 8.5).forEach((l) => {
      this.room(12);
      this.y += 9;
      this.doc.text(EDGE, this.y, l, { size: 8.5, colour: SOFT });
      this.y += 2;
    });
    this.y += 3;
  }
  facts(list) {
    const across = Math.max(2, Math.floor(this.width / 170));
    const w = this.width / across;
    for (let i = 0; i < list.length; i += across) {
      const line = list.slice(i, i + across).map(([k, v]) => [k, wrapText(v || "Not known", w - 10, 9, true).slice(0, 4)]);
      const h = 14 + 11 * Math.max(...line.map((x) => x[1].length));
      this.room(h);
      line.forEach(([k, lines], n) => {
        this.doc.text(EDGE + n * w, this.y + 8, fitText(k, w - 10, 7.5), { size: 7.5, colour: SOFT });
        lines.forEach((l, m) => this.doc.text(EDGE + n * w, this.y + 19 + m * 11, l, { size: 9, bold: true }));
      });
      this.y += h;
    }
    this.y += 4;
  }

  table(t) {
    const { doc } = this;
    const size = sizeFor(t, this.width) || 4;
    let widths = needs(t, size);
    const spare = this.width - sum(widths);
    if (spare >= 0) widths = widths.map((w) => w + Math.min(spare / widths.length, 60));
    else widths = widths.map((w) => (w * this.width) / sum(widths));
    const xs = widths.map((_, i) => EDGE + sum(widths.slice(0, i)));
    const right = EDGE + sum(widths);
    const row = size * 1.7;
    const heads = t.head.map((h, i) => wrapText(h, widths[i] - 2 * PAD, size, true));
    const headH = Math.max(...heads.map((h) => h.length)) * size * 1.2 + size * 0.7;
    const cell = (i, s, y, options) => {
      const r = t.right.includes(i);
      doc.text(r ? xs[i] + widths[i] - PAD : xs[i] + PAD, y, fitText(String(s ?? ""), widths[i] - 2 * PAD + 0.1, size, options.bold), { size, align: r ? "right" : "left", ...options });
    };
    const top = () => {
      doc.box(EDGE, this.y, right - EDGE, headH, this.colour);
      heads.forEach((lines, i) => lines.forEach((l, k) => cell(i, l, this.y + size * 1.15 + k * size * 1.2, { bold: true, colour: this.onColour, back: this.colour })));
      this.y += headH;
    };
    this.heading(t.title, 40 + headH + 3 * row);
    if (t.note) this.note(t.note);
    this.y += 3;
    top();
    const line = (r, k, bold) => {
      if (this.y + row > this.paper[1] - FOOT - 8) {
        this.next();
        top();
      }
      const back = bold ? "#e4e8f0" : k % 2 ? PANEL : "#ffffff";
      if (back !== "#ffffff") doc.box(EDGE, this.y, right - EDGE, row, back);
      r.forEach((s, i) => cell(i, s, this.y + size * 1.2, { bold, colour: INK, back }));
      this.y += row;
    };
    t.rows.forEach((r, k) => line(r, k));
    if (t.foot) line(t.foot, 0, true);
    doc.line([[EDGE, this.y], [right, this.y]]);
    this.y += 6;
  }

  legend(items, colours, x0, width) {
    let x = x0;
    items.forEach((name, i) => {
      const w = 16 + textWidth(name, 8) + 14;
      if (x + w > x0 + width && x > x0) {
        x = x0;
        this.y += 12;
      }
      this.doc.box(x, this.y + 3, 10, 3, colours[i]);
      this.doc.text(x + 14, this.y + 8, name, { size: 8 });
      x += w;
    });
    this.y += 14;
  }

  /** xs and xName: values below the graph in place of labels. dots: no lines. colour: hex, or { slot } of the fixed order. */
  chart({ title, labels, series: given, xs, xName, dots }) {
    const { doc } = this;
    const series = given.map((s, i) => ({ ...s, colour: typeof s.colour === "string" ? s.colour : COLOURS[s.colour?.slot] || (s.colour ? SOFT : COLOURS[i]) }));
    const all = series.flatMap((s) => s.values).filter((v) => v !== null);
    if (!all.length) return;
    const height = 150;
    this.heading(title, height + 60);
    if (series.length > 1) this.legend(series.map((s) => s.name), series.map((s) => s.colour), EDGE, this.width);
    const low = Math.min(...all);
    const high = Math.max(...all);
    const raw = (high - low || Math.abs(high) || 1) / 4;
    const unit = 10 ** Math.floor(Math.log10(raw));
    const step = [1, 2, 2.5, 5, 10].map((k) => k * unit).find((s) => s >= raw * 0.999);
    const from = Math.floor(low / step) * step;
    const count = Math.max(1, Math.ceil((high - from) / step - 1e-9));
    const digits = Math.max(0, Math.min(6, -Math.floor(Math.log10(step)) + (step / unit === 2.5 ? 1 : 0)));
    const say = (v) => v.toLocaleString("en-IN", { maximumFractionDigits: digits });
    const left = EDGE + Math.max(...[from, from + count * step].map((v) => textWidth(say(v), 7.5))) + 12;
    const right = EDGE + this.width;
    const y0 = this.y + 6;
    const known = (xs || []).filter((v) => v !== null && v !== undefined);
    const xLow = Math.min(...known);
    const xWide = Math.max(...known) - xLow || 1;
    const X = (i) => (xs ? left + ((xs[i] - xLow) / xWide) * (right - left) : labels.length < 2 ? (left + right) / 2 : left + (i * (right - left)) / (labels.length - 1));
    const Y = (v) => y0 + height - ((v - from) / (count * step)) * height;
    for (let k = 0; k <= count; k++) {
      const v = from + k * step;
      doc.line([[left, Y(v)], [right, Y(v)]], k ? LINE : SOFT);
      doc.text(left - 5, Y(v) + 2.5, say(v), { size: 7.5, colour: SOFT, align: "right" });
    }
    if (xs) {
      const say3 = (v) => v.toLocaleString("en-IN", { maximumSignificantDigits: 4 });
      [0, 0.25, 0.5, 0.75, 1].forEach((k) => doc.text(left + k * (right - left), y0 + height + 11, say3(xLow + k * xWide), { size: 7.5, colour: SOFT, align: k === 0 ? "left" : k === 1 ? "right" : "center" }));
      doc.text((left + right) / 2, y0 + height + 21, xName, { size: 7.5, colour: SOFT, align: "center" });
    }
    const fit = xs ? 0 : Math.max(2, Math.floor((right - left) / (Math.max(...labels.map((l) => textWidth(l, 7.5))) + 18)));
    const marks = Math.min(fit, labels.length);
    for (let k = 0; k < marks; k++) {
      const i = marks === 1 ? 0 : Math.round((k * (labels.length - 1)) / (marks - 1));
      doc.text(X(i), y0 + height + 11, labels[i], { size: 7.5, colour: SOFT, align: marks === 1 ? "center" : k === 0 ? "left" : k === marks - 1 ? "right" : "center" });
    }
    series.forEach((s) => {
      const { colour } = s;
      if (xs || dots) {
        s.values.forEach((v, i) => v !== null && v !== undefined && (!xs || (xs[i] !== null && xs[i] !== undefined)) && doc.box(X(i) - 1, Y(v) - 1, 2, 2, colour));
        return;
      }
      let run = [];
      const end = () => {
        if (run.length === 1) doc.box(run[0][0] - 1.2, run[0][1] - 1.2, 2.4, 2.4, colour);
        doc.line(run, colour, 1.3);
        run = [];
      };
      s.values.forEach((v, i) => (v === null || v === undefined ? end() : run.push([X(i), Y(v)])));
      end();
    });
    this.y = y0 + height + (xs ? 30 : 20);
  }

  pie({ title, rows, say = (v) => v.toLocaleString("en-IN", { maximumFractionDigits: 2 }) }) {
    const { doc } = this;
    const list = rows.map((r, i) => ({ ...r, colour: r.colour || COLOURS[i] || "#8a8a8a" })).filter((r) => r.value > 0);
    const all = sum(list.map((r) => r.value));
    if (!all) return;
    const R = 52;
    this.heading(title, 2 * R + 40);
    const cx = EDGE + R + 4;
    const cy = this.y + R + 6;
    let a = -Math.PI / 2;
    const at = (angle, r) => [cx + r * Math.cos(angle), cy + r * Math.sin(angle)];
    list.forEach((r) => {
      const turn = (r.value / all) * Math.PI * 2;
      const n = Math.max(2, Math.ceil(turn / 0.05));
      const outer = Array.from({ length: n + 1 }, (_, k) => at(a + (turn * k) / n, R));
      const inner = Array.from({ length: n + 1 }, (_, k) => at(a + turn - (turn * k) / n, R * 0.58));
      doc.shape([...outer, ...inner], r.colour);
      a += turn;
      r.end = a;
    });
    if (list.length > 1) list.forEach((r) => doc.line([at(r.end, R * 0.58), at(r.end, R)], "#ffffff", 1.5));
    const x = EDGE + 2 * R + 28;
    const names = Math.min(this.width - 2 * R - 170, Math.max(...list.map((r) => textWidth(r.name, 9))) + 24);
    const top = cy - (list.length * 14) / 2;
    list.forEach((r, i) => {
      const y = top + i * 14 + 9;
      doc.box(x, y - 7, 8, 8, r.colour);
      doc.text(x + 14, y, fitText(r.name, names, 9));
      doc.text(x + 14 + names + 40, y, `${((r.value / all) * 100).toFixed(1)} %`, { bold: true, align: "right" });
      doc.text(x + 14 + names + 50, y, say(r.value), { colour: SOFT });
    });
    this.y = Math.max(cy + R, top + list.length * 14) + 10;
  }

  /** Lines to sign on, at the end of the report. */
  signatures() {
    const { signatures } = this.look;
    if (!signatures.length) return;
    this.room(70);
    this.y += 48;
    const w = this.width / Math.max(signatures.length, 2);
    signatures.forEach((name, i) => {
      const x = EDGE + i * w;
      this.doc.line([[x, this.y], [x + w - 24, this.y]], SOFT);
      this.doc.text(x, this.y + 11, fitText(name, w - 24, 8.5), { size: 8.5, colour: SOFT });
    });
    this.y += 18;
  }

  footers() {
    const { doc, paper, look, made } = this;
    doc.pages.forEach((p, i) => {
      doc.page = p;
      const y = paper[1] - 20;
      doc.line([[EDGE, y - 12], [paper[0] - EDGE, y - 12]]);
      const left = [look.footer, made].filter(Boolean).join("   ");
      doc.text(EDGE, y, fitText(left, this.width - 80, 7.5), { size: 7.5, colour: SOFT });
      if (look.pageNumbers) doc.text(paper[0] - EDGE, y, `Page ${i + 1} of ${doc.pages.length}`, { size: 7.5, colour: SOFT, align: "right" });
    });
  }
}

/**
 * look: heading, footer, logo and colour, see look.js.
 * parts: a list in the order of the paper, each one of
 *   { facts: [[name, text]], title? }   { note: text }   { chart: { title, labels, series } }   { pie: { title, rows } }
 *   { table: { title, note?, head: [text], rows: [[text]], right: [numbers of the columns], foot?: [text] } }
 */
export const reportPdf = async ({ title, look, made, parts }) => {
  const ready = parts.map((p) => {
    if (!p.table) return p;
    if (p.table.head.length > PDF_COLUMNS_MAX) throw new Error(`A PDF table can have up to ${PDF_COLUMNS_MAX} columns. Choose fewer columns.`);
    const { rows } = p.table;
    const cut = rows.length > PDF_ROWS_MAX;
    const note = cut ? `Only the first ${PDF_ROWS_MAX.toLocaleString("en-IN")} of ${rows.length.toLocaleString("en-IN")} rows are in this file. Use a filter or a longer average for the rest.` : p.table.note;
    return { table: measured({ ...p.table, note, rows: cut ? rows.slice(0, PDF_ROWS_MAX) : rows }) };
  });
  const r = new Report(paperFor(ready.flatMap((p) => (p.table ? [p.table] : []))), { title, look, made, logo: await loadPicture(look.logo) });
  for (const p of ready) {
    if (p.facts) {
      if (p.title) r.heading(p.title);
      r.facts(p.facts);
    } else if (p.note) r.note(p.note);
    else if (p.chart) r.chart(p.chart);
    else if (p.pie) r.pie(p.pie);
    else if (p.table) r.table(p.table);
    await new Promise((go) => setTimeout(go)); // the page stays alive while a long report is made
  }
  r.signatures();
  r.footers();
  return r.doc.blob();
};
