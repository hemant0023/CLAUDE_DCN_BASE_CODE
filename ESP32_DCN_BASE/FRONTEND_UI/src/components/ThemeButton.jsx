import { FiMoon, FiSun } from "react-icons/fi";
import { toggleTheme, useTheme } from "../lib/theme";

export default function ThemeButton({ className = "", text }) {
  const dark = useTheme() === "dark";
  const label = dark ? "Light mode" : "Dark mode";
  return (
    <button type="button" onClick={toggleTheme} aria-label={label} title={label} className={`${className} bar-hover`}>
      {dark ? <FiSun size={18} /> : <FiMoon size={18} />} {text && label}
    </button>
  );
}
