// Energy of the meters: price, totals of a day and a month, and the energy of a batch. The device counts it, see main/ENERGY_METER.c.
import { useResource } from "./api";
import { numberText } from "../report/table";

const EVERY_MS = 60000;
/** { PRICE, CURRENCY, ITEMS } of all meters. on: false asks for nothing. */
/** once: only the price is needed, it is not read again. */
export const useEnergy = (on = true, once = false) => useResource(on ? "/energy" : null, { poll: once ? 0 : EVERY_MS });
/** One meter with its DAYS and MONTHS, each row [date, kWh, highest kW, when]. */
export const useMeter = (number) => {
  const r = useResource(`/energy?DEVICE=${number}`, { poll: EVERY_MS * 5 });
  return { ...r, meter: r.data?.ITEMS[0] };
};
export const kwh = (v) => (typeof v === "number" ? `${numberText(v, 2)} kWh` : "Not known");
/** Empty without a price or without a value. */
export const costText = (v, energy) => (energy?.PRICE > 0 && typeof v === "number" ? `${energy.CURRENCY} ${numberText(v * energy.PRICE, 2)}`.trim() : "");
const TWO = (n) => String(n).padStart(2, "0");
/** 20261229 or 202612 as a short text. */
export const dateText = (n) => (n > 999999 ? `${TWO(n % 100)}/${TWO(Math.floor(n / 100) % 100)}` : `${TWO(n % 100)}/${Math.floor(n / 100)}`);
export const momentText = (s) => {
  if (!s) return "Time not known";
  const d = new Date(s * 1000);
  return `${TWO(d.getDate())}/${TWO(d.getMonth() + 1)}/${d.getFullYear()} ${TWO(d.getHours())}:${TWO(d.getMinutes())}`;
};
/** The energy of a slave in a batch: { start, now, used }, null when it is no energy meter. */
export const batchEnergy = (batch, number) => {
  const row = batch?.ENERGY?.find((r) => r[0] === number);
  return row ? { start: row[1], now: row[2], used: row[3] } : null;
};
