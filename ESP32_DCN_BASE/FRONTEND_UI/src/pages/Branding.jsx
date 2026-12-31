// Names, logos and colours of these pages.
import { FiImage } from "react-icons/fi";
import { Card, Grid } from "../ui";
import LogoBox from "../components/LogoBox";
import TopicPage from "../components/TopicPage";
import { loadBranding } from "../lib/branding";

export const page = {
  to: "/branding", label: "Branding", note: "Name, logo, texts and colours of these pages", Icon: FiImage, need: "BRANDING", group: "SETTINGS", section: "This device", order: 56,
};

const Logos = ({ state, reload }) => (
  <Card title="Logo">
    <Grid cols="sm:grid-cols-2">
      <LogoBox title="Logo" url="/branding/logo" set={state.LOGO_SET} number={state.LOGO_NUMBER} reload={reload} />
      <LogoBox title="Second logo for dark mode" url="/branding/logo-dark" set={state.LOGO_DARK_SET} number={state.LOGO_DARK_NUMBER} dark reload={reload} />
    </Grid>
  </Card>
);

const TOPIC = {
  path: "/branding", module: "BRANDING", title: "Branding", note: "Name, logo, texts and colours of these pages", leave: ["LOGO_SET", "LOGO_NUMBER", "LOGO_DARK_SET", "LOGO_DARK_NUMBER", "REPORT_LOGO_SET", "REPORT_LOGO_NUMBER"],
  State: Logos, afterSave: loadBranding,
};

export default function Branding() {
  return <TopicPage topic={TOPIC} />;
}
