// Company name, logo, colours and first theme, from /branding. It can be read without a login, the login page needs it.
import axios from "axios";
import { createStore } from "./store";
import { setFirstTheme } from "./theme";

const store = createStore({ COMPANY_NAME: "", PRODUCT_NAME: "", HEADER_TEXT: "", FOOTER_TEXT: "", logo: "", logoDark: "" });
export const useBranding = store.use;

const parts = (hex) => [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
const linear = (c) => (c / 255 <= 0.03928 ? c / 255 / 12.92 : ((c / 255 + 0.055) / 1.055) ** 2.4);
const light = (rgb) => 0.2126 * linear(rgb[0]) + 0.7152 * linear(rgb[1]) + 0.0722 * linear(rgb[2]);
const contrast = (a, b) => (Math.max(light(a), light(b)) + 0.05) / (Math.min(light(a), light(b)) + 0.05);
const mix = (rgb, to, share) => rgb.map((c, i) => Math.round(c + (to[i] - c) * share));
const css = (rgb) => `rgb(${rgb.join(" ")})`;
const WHITE = [255, 255, 255];
const DARK = [13, 14, 24];
const onColour = (rgb) => css(contrast(rgb, WHITE) >= contrast(rgb, DARK) ? WHITE : DARK);
/** The chosen colour, moved towards black or white until it can be read on this background. */
const readable = (rgb, back) => {
  const to = light(back) > 0.5 ? [0, 0, 0] : WHITE;
  let share = 0;
  while (contrast(mix(rgb, to, share), back) < 4.5 && share < 1) share += 0.05;
  return mix(rgb, to, share);
};

const sheet = document.createElement("style");
document.head.append(sheet);
const paint = ({ HEADER_COLOUR, ACCENT_COLOUR }) => {
  const known = (c) => /^#[0-9a-f]{6}$/i.test(c || "");
  const accent = (back, tint) => {
    if (!known(ACCENT_COLOUR)) return "";
    const c = readable(parts(ACCENT_COLOUR), back);
    return `--accent:${css(c)};--on-accent:${onColour(c)};--tint:${css(mix(back, c, tint))};`;
  };
  const header = known(HEADER_COLOUR) ? `--header:${HEADER_COLOUR};--on-header:${onColour(parts(HEADER_COLOUR))};` : "";
  sheet.textContent = `:root{${accent(WHITE, 0.09)}${header}}[data-theme="dark"]{${accent(DARK, 0.2)}}`;
};

export const loadBranding = async () => {
  try {
    const { data } = await axios.get("/branding", { timeout: 10000 });
    const S = data.STATE || {};
    const logo = S.LOGO_SET ? `/api/v1/branding/logo?N=${S.LOGO_NUMBER}` : "";
    store.set({ ...data.DATA, logo, logoDark: S.LOGO_DARK_SET ? `/api/v1/branding/logo-dark?N=${S.LOGO_DARK_NUMBER}` : logo });
    paint(data.DATA);
    setFirstTheme(data.DATA.DEFAULT_THEME);
    document.title = data.DATA.PRODUCT_NAME || data.DATA.COMPANY_NAME || "Device";
  } catch {
    /* the pages have colours of their own */
  }
};
