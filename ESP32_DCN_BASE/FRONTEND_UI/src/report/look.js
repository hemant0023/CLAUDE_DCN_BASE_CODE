// The heading, footer, logo and colour of the PDF reports, from the page "Report header and footer".
// What is empty there comes from the branding of the pages.
import axios from "axios";
import { fetchFile } from "../lib/api";

/** settings: the values of /report-settings. logo: an address of a picture, or "". device: its name. */
export const lookOf = (settings, brand, { logo = "", device = "" } = {}) => {
  const S = settings || {};
  const name = S.HEADER_NAME || brand.COMPANY_NAME || brand.PRODUCT_NAME || "Report";
  const own = [S.HEADER_LINE_1, S.HEADER_LINE_2].filter(Boolean);
  const lines = own.length ? own : [brand.HEADER_TEXT].filter((t) => t && t !== name);
  return {
    name,
    lines: [...lines, ...(S.SHOW_DEVICE !== false && device ? [`Device: ${device}`] : [])],
    colour: /^#[0-9a-f]{6}$/i.test(S.COLOUR || "") ? S.COLOUR : "#1f4e9e",
    logo,
    logoRight: S.LOGO_PLACE === "RIGHT",
    footer: S.FOOTER_TEXT || brand.FOOTER_TEXT || brand.COMPANY_NAME,
    user: S.SHOW_USER !== false,
    pageNumbers: S.SHOW_PAGE_NUMBERS !== false,
    signatures: (S.SIGNATURES || []).filter(Boolean),
  };
};

const asAddress = (blob) => new Promise((done, bad) => {
  const reader = new FileReader();
  reader.onload = () => done(reader.result);
  reader.onerror = bad;
  reader.readAsDataURL(blob);
});

/** Reads everything from the device. A part that cannot be read must not stop the report. */
export const readLook = async (brand) => {
  const [settings, about] = await Promise.all(["/report-settings", "/about"].map((url) => axios.get(url, { timeout: 10000 }).then((r) => r.data, () => null)));
  const S = settings?.DATA;
  let logo = S?.LOGO === "NONE" ? "" : brand.logo;
  if (S?.LOGO === "OWN" && settings.STATE?.REPORT_LOGO_SET) logo = await fetchFile(`/report-settings/logo?N=${settings.STATE.REPORT_LOGO_NUMBER}`).then(asAddress).catch(() => brand.logo);
  return lookOf(S, brand, { logo, device: about?.DATA?.DEVICE_NAME });
};
