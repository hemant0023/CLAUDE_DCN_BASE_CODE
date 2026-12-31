// The frame of the login page and of the first setup: a picture beside the form, or above it on a phone.
import { useBranding } from "../lib/branding";
import { Logo } from "../ui";
import ThemeButton from "./ThemeButton";

/** A quiet drawing of measured values. It needs no file and follows the colours. */
const Curves = () => (
  <svg viewBox="0 0 800 600" preserveAspectRatio="xMidYMid slice" className="absolute inset-0 h-full w-full" aria-hidden="true">
    <rect width="800" height="600" fill="var(--accent)" />
    <g stroke="var(--on-accent)" strokeOpacity="0.12">
      {Array.from({ length: 15 }, (_, i) => <path key={i} d={`M0 ${(i + 1) * 40}H800`} />)}
      {Array.from({ length: 19 }, (_, i) => <path key={`v${i}`} d={`M${(i + 1) * 40} 0V600`} />)}
    </g>
    <g fill="none" stroke="var(--on-accent)" strokeWidth="4" strokeLinejoin="round" strokeLinecap="round">
      <path strokeOpacity="0.9" d="M0 420C80 410 100 300 180 300S290 380 360 360 450 180 540 190 660 290 800 230" />
      <path strokeOpacity="0.45" d="M0 500C120 480 160 440 260 450S400 330 500 350 700 420 800 380" />
      <path strokeOpacity="0.25" d="M0 250C100 260 160 160 270 170S420 260 520 240 690 120 800 130" />
    </g>
    <g fill="var(--on-accent)">
      <circle cx="180" cy="300" r="8" /><circle cx="540" cy="190" r="8" /><circle cx="260" cy="450" r="6" opacity="0.6" />
    </g>
  </svg>
);

export default function Entrance({ title, note, onSubmit, children }) {
  const { COMPANY_NAME, PRODUCT_NAME, FOOTER_TEXT } = useBranding();
  return (
    <div className="min-h-screen bg-panel grid grid-rows-[auto_1fr] menu:grid-rows-1 menu:grid-cols-[1.25fr_1fr]">
      <div className="relative h-32 sm:h-52 menu:h-auto overflow-hidden"><Curves /></div>
      <div className="flex flex-col items-center justify-center gap-4 p-4 sm:p-8 relative">
        <ThemeButton className="absolute top-3 right-3 h-11 w-11 grid place-items-center rounded-box" />
        <form onSubmit={onSubmit} noValidate className="bg-bg border border-line rounded-xl p-6 sm:p-8 w-full max-w-sm space-y-4 page-in">
          <div className="flex items-center gap-3">
            <Logo className="h-14" />
            <div className="min-w-0">
              <div className="font-semibold break-words">{PRODUCT_NAME}</div>
              <div className="text-sm text-mute break-words">{COMPANY_NAME}</div>
            </div>
          </div>
          <div>
            <h1 className="text-2xl font-semibold">{title}</h1>
            <p className="text-sm text-mute">{note}</p>
          </div>
          {children}
        </form>
        {FOOTER_TEXT && <p className="text-sm text-mute">{FOOTER_TEXT}</p>}
      </div>
    </div>
  );
}
