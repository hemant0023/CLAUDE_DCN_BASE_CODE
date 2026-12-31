// The heading, footer and logo of the PDF reports.
import { FiFileText } from "react-icons/fi";
import { Card, Grid, Note } from "../ui";
import LogoBox from "../components/LogoBox";
import TopicPage from "../components/TopicPage";
import { useBranding } from "../lib/branding";
import { useAbout } from "../lib/device";
import { usePicture } from "../lib/picture";
import { lookOf } from "../report/look";

export const page = {
  to: "/report-settings", label: "Report header", note: "Company, logo, footer and signatures of the PDF", Icon: FiFileText,
  need: "REPORT_HEADER", group: "SETTINGS", section: "Records", order: 44,
};

const Logo = ({ state, reload }) => (
  <Card title="Logo of the reports" note="Used when the logo below is set to Own">
    <Grid cols="sm:grid-cols-2">
      <LogoBox title="Report logo" url="/report-settings/logo" set={state.REPORT_LOGO_SET} number={state.REPORT_LOGO_NUMBER} note="The reports use the logo of the pages then." reload={reload} />
    </Grid>
  </Card>
);

/** A small sheet of paper that follows what is typed. It is always white, as the PDF is. */
function Preview({ form, state }) {
  const brand = useBranding();
  const device = useAbout().data?.DEVICE_NAME;
  const own = usePicture(state?.REPORT_LOGO_SET ? `/report-settings/logo?N=${state.REPORT_LOGO_NUMBER}` : "");
  const v = form.value;
  const logo = v.LOGO === "NONE" ? "" : v.LOGO === "OWN" && own ? own : brand.logo;
  const L = lookOf(v, brand, { logo, device });
  return (
    <Card title="Preview" note="The first page of a report">
      {v.LOGO === "OWN" && !state?.REPORT_LOGO_SET && <div className="mb-3"><Note kind="warn">No own logo is stored yet, so the logo of the pages is used.</Note></div>}
      <div className="bg-white text-[#14110f] border border-line rounded-box p-4 sm:p-6 max-w-2xl text-xs" data-preview="report">
        <div className={`flex items-center gap-3 pb-2 border-b-2 ${L.logoRight ? "flex-row-reverse justify-between" : ""}`} style={{ borderColor: L.colour }}>
          {logo && <img src={logo} alt="" className="h-10 max-w-[130px] object-contain" />}
          <div className="min-w-0">
            <p className="text-base font-bold break-words">{L.name}</p>
            {L.lines.slice(0, 3).map((l, i) => <p key={i} className="text-[#5a5f6b] break-words">{l}</p>)}
          </div>
        </div>
        <p className="text-base font-bold mt-3">Title of the report</p>
        <p className="font-bold mt-2" style={{ color: L.colour }}>Values</p>
        <div className="h-5 mt-1 rounded-sm" style={{ background: L.colour }} />
        <div className="h-5 bg-[#f3f4f6]" />
        <div className="h-5" />
        <div className="h-5 bg-[#f3f4f6]" />
        {L.signatures.length > 0 && (
          <div className="flex gap-6 mt-12">
            {L.signatures.map((s, i) => <p key={i} className="flex-1 min-w-0 border-t border-[#5a5f6b] pt-1 text-[#5a5f6b] break-words">{s}</p>)}
          </div>
        )}
        <div className="flex justify-between gap-3 border-t border-[#d9dce2] mt-8 pt-2 text-[#5a5f6b]">
          <span className="min-w-0 break-words">{[L.footer, L.user ? "Made by Name on 01 Jan 10:00:00" : "Made on 01 Jan 10:00:00"].filter(Boolean).join("   ")}</span>
          {L.pageNumbers && <span className="shrink-0">Page 1 of 3</span>}
        </div>
      </div>
    </Card>
  );
}

const TOPIC = {
  path: "/report-settings", module: "REPORT_HEADER", title: "Report header and footer", note: "Company, logo, footer and signatures of the PDF, and the price of energy. An empty text is taken from the branding",
  leave: ["LOGO_SET", "LOGO_NUMBER", "LOGO_DARK_SET", "LOGO_DARK_NUMBER", "REPORT_LOGO_SET", "REPORT_LOGO_NUMBER"],
  After: Logo,
  extra: ({ form, state }) => <Preview form={form} state={state} />,
  sections: [
    { title: "Header", fields: ["HEADER_NAME", "HEADER_LINE_1", "HEADER_LINE_2", "LOGO", "LOGO_PLACE", "COLOUR", "SHOW_DEVICE"] },
    { title: "Footer", fields: ["FOOTER_TEXT", "SHOW_USER", "SHOW_PAGE_NUMBERS", "SIGNATURES"] },
    { title: "Energy cost", fields: ["ENERGY_PRICE", "CURRENCY"] },
  ],
};

export default function ReportSettings() {
  return <TopicPage topic={TOPIC} />;
}
