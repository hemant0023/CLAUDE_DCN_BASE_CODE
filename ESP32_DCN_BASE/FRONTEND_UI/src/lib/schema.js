// Checks the values of a form against the field list of the device (?SCHEMA=1), and turns them into what the device takes.
// A field: { NAME, TYPE: NUMBER | TEXT | BOOL | CHOICE, MIN, MAX, DECIMALS, UNIT, MIN_LENGTH, MAX_LENGTH, CHARACTERS, CHOICES, LIST, SECRET, RESTART, DEFAULT }
import { choiceText } from "./labels";

const bytes = (text) => new TextEncoder().encode(String(text ?? "")).length;
const blank = (x) => x === undefined || x === null || String(x).trim() === "";
const show = (n) => Number(n).toLocaleString("en-IN", { maximumFractionDigits: 6 });
export const isNumber = (f) => f.TYPE === "NUMBER";
/** Lists of numbers and choices always have all their places. A list of texts can be shorter. */
const isShortList = (f) => f.LIST && f.TYPE === "TEXT";

const valueText = (f, x) => {
  if (f.TYPE === "BOOL") return x ? "on" : "off";
  if (f.TYPE === "CHOICE") return f.OPTIONS?.find((o) => o?.value === x)?.label || choiceText(x);
  if (isNumber(f)) return show(x);
  return x === "" ? "empty" : String(x);
};
export const defaultText = (f) => {
  if (f.DEFAULT === undefined || f.SECRET) return "";
  const list = [f.DEFAULT].flat();
  if (!list.length) return "Default empty";
  // A long list of equal places, such as the display pages, says nothing as a line of text.
  if (list.length > 6) return "";
  return `Default ${list.map((x) => valueText(f, x)).join(", ")}${f.UNIT && isNumber(f) ? ` ${f.UNIT}` : ""}`;
};
export const limitText = (f) => {
  if (isNumber(f) && f.MIN !== undefined) return `${show(f.MIN)} to ${show(f.MAX)}`;
  if (f.TYPE !== "TEXT" || !f.MAX_LENGTH) return "";
  if (f.MIN_LENGTH === f.MAX_LENGTH) return `${f.MAX_LENGTH} characters`;
  return f.MIN_LENGTH > 1 ? `${f.MIN_LENGTH} to ${f.MAX_LENGTH} characters` : `Up to ${f.MAX_LENGTH} characters`;
};

const problemOne = (f, x) => {
  if (isNumber(f)) {
    const text = String(x ?? "").trim();
    const range = f.MIN === undefined ? "" : ` from ${show(f.MIN)} to ${show(f.MAX)}`;
    if (!/^-?(\d+\.?\d*|\.\d+)$/.test(text) || (f.DECIMALS === 0 && !/^-?\d+$/.test(text))) return `Enter a ${f.DECIMALS === 0 ? "whole " : ""}number${range}`;
    if (+text < (f.MIN ?? -Infinity) || +text > (f.MAX ?? Infinity)) return `Enter a number${range}`;
    if (f.DECIMALS && (text.split(".")[1] || "").length > f.DECIMALS) return `At most ${f.DECIMALS} decimals`;
    return "";
  }
  if (f.TYPE !== "TEXT") return f.TYPE === "CHOICE" && blank(x) ? "Choose one" : "";
  const n = bytes(x);
  if (n > (f.MAX_LENGTH ?? Infinity)) return `At most ${f.MAX_LENGTH} characters`;
  // An empty text is judged by the device: only it knows if this setting may be empty now.
  if (n && n < (f.MIN_LENGTH ?? 0)) return `At least ${f.MIN_LENGTH} characters`;
  return "";
};

/** { NAME: what is wrong } for the fields that are wrong. */
export const problemsOf = (fields, value) => {
  const out = {};
  for (const f of fields) {
    const x = value[f.NAME];
    let text = "";
    if (f.OPTIONAL && blank(x)) text = "";
    else if (f.REQUIRED && blank(x)) text = "This is needed";
    else if (f.LIST) text = (x || []).filter((one) => !(isShortList(f) && blank(one))).map((one) => problemOne(f, one)).find(Boolean) || "";
    else if (!(f.SECRET && blank(x))) text = problemOne(f, x);
    if (text) out[f.NAME] = text;
  }
  return out;
};

/** The values of the device as a form needs them: numbers as text, lists with all places, secrets empty. */
export const toForm = (fields, data = {}) =>
  Object.fromEntries(
    fields.map((f) => {
      const x = data[f.NAME] ?? (f.SECRET ? "" : f.DEFAULT);
      if (f.LIST) return [f.NAME, Array.from({ length: f.LIST }, (_, i) => (isNumber(f) ? String(x?.[i] ?? "") : x?.[i] ?? ""))];
      if (f.TYPE === "BOOL") return [f.NAME, !!x];
      return [f.NAME, x === undefined || x === null ? "" : isNumber(f) ? String(x) : x];
    })
  );
const oneBack = (f, x) => (isNumber(f) ? Number(x) : typeof x === "string" && !f.SECRET ? x.trim() : x);

/** The form as the device takes it. With `before` only what was changed. Fields that may be left out and are empty are left out. */
export const fromForm = (fields, value, before) => {
  const out = {};
  for (const f of fields) {
    const x = value[f.NAME];
    if (before && JSON.stringify(x) === JSON.stringify(before[f.NAME])) continue;
    if (f.OPTIONAL && blank(x)) continue;
    // An empty secret means "not changed". null comes from the box "Delete the stored one".
    if (f.SECRET && x === "") continue;
    if (x === null) out[f.NAME] = "";
    else if (f.LIST) out[f.NAME] = x.filter((one) => !(isShortList(f) && blank(one))).map((one) => oneBack(f, one));
    else out[f.NAME] = oneBack(f, x);
  }
  return out;
};
