// Writes a PDF by itself: text, lines, areas, pictures and tables. No library and nothing from the internet.
// Positions are in points (1/72 inch) from the top left corner of the page.
const WIDTHS = [
  "278 278 355 556 556 889 667 191 333 333 389 584 278 333 278 278 556 556 556 556 556 556 556 556 556 556 278 278 584 584 584 556 1015 667 667 722 722 667 611 778 722 278 500 667 556 833 722 778 667 778 722 667 611 722 667 944 667 667 611 278 278 278 469 556 333 556 556 500 556 556 278 556 556 222 222 500 222 833 556 556 556 556 333 500 278 556 500 722 500 500 500 334 260 334 584",
  "278 333 474 556 556 889 722 238 333 333 389 584 278 333 278 278 556 556 556 556 556 556 556 556 556 556 333 333 584 584 584 611 975 722 722 722 722 667 611 778 722 278 556 722 611 833 722 778 667 778 722 667 611 722 667 944 667 667 611 333 278 333 584 556 333 556 611 556 611 556 333 611 611 278 278 556 278 889 611 611 611 611 389 556 333 611 556 778 556 556 500 389 280 389 584",
].map((s) => s.split(" ").map(Number));
const SPECIAL = { "€": 0x80, "…": 0x85, "‘": 0x91, "’": 0x92, "“": 0x93, "”": 0x94, "•": 0x95, "–": 0x96, "—": 0x97, "™": 0x99, "−": 0x2d, "μ": 0xb5 };
export const A4 = [595, 842];
export const A3 = [842, 1191];

/** The code of a letter in the font, or 0 when the font does not have it. */
const codeOf = (ch) => {
  const c = ch.codePointAt(0);
  if ((c >= 32 && c < 127) || (c >= 160 && c <= 255)) return c;
  return SPECIAL[ch] || 0;
};
const inFont = (s) => [...s].every(codeOf);
export const textWidth = (s, size, bold) => {
  let sum = 0;
  for (const ch of s) {
    const c = codeOf(ch);
    sum += (c >= 32 && c < 127 ? WIDTHS[bold ? 1 : 0][c - 32] : c === 176 ? 400 : 600);
  }
  return (sum * size) / 1000;
};
/** Cuts a text at its end so that it fits. */
export const fitText = (s, width, size, bold) => {
  if (textWidth(s, size, bold) <= width) return s;
  let cut = s;
  while (cut && textWidth(`${cut}…`, size, bold) > width) cut = cut.slice(0, -1);
  return `${cut.trimEnd()}…`;
};
/** Lines that fit the width. A word that is too long is cut into pieces. */
export const wrapText = (s, width, size, bold) => {
  const lines = [];
  let line = "";
  String(s).split(/\s+/).forEach((word) => {
    let rest = word;
    if (line && textWidth(`${line} ${rest}`, size, bold) <= width) {
      line += ` ${rest}`;
      return;
    }
    if (line) lines.push(line);
    while (rest.length > 1 && textWidth(rest, size, bold) > width) {
      let n = rest.length - 1;
      while (n > 1 && textWidth(rest.slice(0, n), size, bold) > width) n--;
      lines.push(rest.slice(0, n));
      rest = rest.slice(n);
    }
    line = rest;
  });
  if (line) lines.push(line);
  return lines.length ? lines : [""];
};

const n2 = (x) => String(Math.round(x * 100) / 100);
const rgb = (hex) => [1, 3, 5].map((i) => n2(parseInt(hex.slice(i, i + 2), 16) / 255)).join(" ");
const latin = (s) => Uint8Array.from(s, (c) => c.charCodeAt(0) & 255);
const escaped = (s) => [...s].map((ch) => {
  const c = String.fromCharCode(codeOf(ch) || 63);
  return "()\\".includes(c) ? `\\${c}` : c;
}).join("");
const packed = async (bytes) => {
  if (typeof CompressionStream === "undefined") return null;
  return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new CompressionStream("deflate"))).arrayBuffer());
};
const jpegOf = (canvas) => latin(atob(canvas.toDataURL("image/jpeg", 0.92).split(",")[1]));

/** A picture of an address as { bytes, w, h }, on white because a JPEG has no see-through parts. Null when it cannot be read. */
export const loadPicture = (url) => new Promise((done) => {
  if (!url) return done(null);
  const img = new Image();
  img.onerror = () => done(null);
  img.onload = () => {
    try {
      const w = img.naturalWidth || 300;
      const h = img.naturalHeight || 100;
      const k = Math.min(1, 600 / w);
      const canvas = Object.assign(document.createElement("canvas"), { width: Math.round(w * k), height: Math.round(h * k) });
      const g = canvas.getContext("2d");
      g.fillStyle = "#fff";
      g.fillRect(0, 0, canvas.width, canvas.height);
      g.drawImage(img, 0, 0, canvas.width, canvas.height);
      done({ bytes: jpegOf(canvas), w: canvas.width, h: canvas.height });
    } catch {
      done(null);
    }
  };
  img.src = url;
  return undefined;
});

export class Pdf {
  constructor(title) {
    this.title = title;
    this.pages = [];
    this.pictures = [];
    this.words = new Map();
  }
  addPage([w, h]) {
    this.page = { w, h, ops: [] };
    this.pages.push(this.page);
    return this.page;
  }
  op(s) {
    this.page.ops.push(s);
  }
  y(y) {
    return n2(this.page.h - y);
  }
  /** y is the line on which the letters stand. */
  text(x, y, s, { size = 9, bold = false, colour = "#14110f", align = "left", back = "#ffffff" } = {}) {
    const text = String(s ?? "");
    if (!text) return;
    if (!inFont(text)) {
      this.drawnText(x, y, text, { size, bold, colour, align, back });
      return;
    }
    const w = align === "left" ? 0 : textWidth(text, size, bold);
    const left = align === "right" ? x - w : align === "center" ? x - w / 2 : x;
    this.op(`BT ${rgb(colour)} rg /F${bold ? 2 : 1} ${n2(size)} Tf ${n2(left)} ${this.y(y)} Td (${escaped(text)}) Tj ET`);
  }
  /** Letters that the font of the PDF does not have, such as Devanagari, are drawn by the browser as a small picture. */
  drawnText(x, y, text, { size, bold, colour, align, back }) {
    const key = [text, size, bold, colour, back].join("|");
    let word = this.words.get(key);
    if (!word) {
      const k = 4;
      const canvas = document.createElement("canvas");
      const g = canvas.getContext("2d");
      const font = `${bold ? "bold " : ""}${size * k}px sans-serif`;
      g.font = font;
      canvas.width = Math.ceil(g.measureText(text).width) + 2;
      canvas.height = Math.ceil(size * k * 1.4);
      g.fillStyle = back;
      g.fillRect(0, 0, canvas.width, canvas.height);
      g.font = font;
      g.fillStyle = colour;
      g.fillText(text, 0, size * k);
      word = { bytes: jpegOf(canvas), w: canvas.width, h: canvas.height, k };
      this.words.set(key, word);
    }
    const w = word.w / word.k;
    this.picture(align === "right" ? x - w : align === "center" ? x - w / 2 : x, y - size, w, word.h / word.k, word);
  }
  box(x, y, w, h, colour) {
    this.op(`${rgb(colour)} rg ${n2(x)} ${this.y(y + h)} ${n2(w)} ${n2(h)} re f`);
  }
  line(points, colour = "#d9dce2", width = 0.5) {
    if (points.length < 2) return;
    this.op(`${rgb(colour)} RG ${n2(width)} w 1 j 1 J ${points.map(([x, y], i) => `${n2(x)} ${this.y(y)} ${i ? "l" : "m"}`).join(" ")} S`);
  }
  shape(points, colour) {
    this.op(`${rgb(colour)} rg ${points.map(([x, y], i) => `${n2(x)} ${this.y(y)} ${i ? "l" : "m"}`).join(" ")} h f`);
  }
  picture(x, y, w, h, pic) {
    let at = this.pictures.indexOf(pic);
    if (at < 0) at = this.pictures.push(pic) - 1;
    this.op(`q ${n2(w)} 0 0 ${n2(h)} ${n2(x)} ${this.y(y + h)} cm /P${at} Do Q`);
  }

  async blob() {
    const out = [];
    let size = 0;
    const at = [];
    const put = (x) => {
      const bytes = typeof x === "string" ? latin(x) : x;
      out.push(bytes);
      size += bytes.length;
    };
    const object = (number, dict, stream) => {
      at[number] = size;
      put(`${number} 0 obj\n${dict}\n`);
      if (stream) {
        put("stream\n");
        put(stream);
        put("\nendstream\n");
      }
      put("endobj\n");
    };
    const n = this.pages.length;
    const firstPicture = 6 + 2 * n;
    put("%PDF-1.4\n%\xe2\xe3\xcf\xd3\n");
    object(1, "<< /Type /Catalog /Pages 2 0 R >>");
    object(2, `<< /Type /Pages /Count ${n} /Kids [${this.pages.map((_, i) => `${6 + 2 * i} 0 R`).join(" ")}] >>`);
    ["Helvetica", "Helvetica-Bold"].forEach((f, i) => object(3 + i, `<< /Type /Font /Subtype /Type1 /BaseFont /${f} /Encoding /WinAnsiEncoding >>`));
    object(5, `<< /Title (${escaped(this.title)}) /Producer (DCN) >>`);
    const pictures = this.pictures.map((_, i) => `/P${i} ${firstPicture + i} 0 R`).join(" ");
    for (let i = 0; i < n; i++) {
      const p = this.pages[i];
      const plain = latin(p.ops.join("\n"));
      const small = await packed(plain);
      object(6 + 2 * i, `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ${p.w} ${p.h}] /Contents ${7 + 2 * i} 0 R /Resources << /Font << /F1 3 0 R /F2 4 0 R >> /XObject << ${pictures} >> >> >>`);
      object(7 + 2 * i, `<< /Length ${(small || plain).length}${small ? " /Filter /FlateDecode" : ""} >>`, small || plain);
    }
    this.pictures.forEach((p, i) =>
      object(firstPicture + i, `<< /Type /XObject /Subtype /Image /Width ${p.w} /Height ${p.h} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length ${p.bytes.length} >>`, p.bytes));
    const start = size;
    put(`xref\n0 ${at.length}\n0000000000 65535 f \n${at.slice(1).map((x) => `${String(x).padStart(10, "0")} 00000 n \n`).join("")}`);
    put(`trailer\n<< /Size ${at.length} /Root 1 0 R /Info 5 0 R >>\nstartxref\n${start}\n%%EOF\n`);
    return new Blob(out, { type: "application/pdf" });
  }
}
