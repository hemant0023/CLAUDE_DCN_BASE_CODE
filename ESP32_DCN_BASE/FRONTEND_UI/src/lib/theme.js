// Light, dark, or as the computer is set. The choice of the person is remembered in this browser, before that the branding decides.
import { useSyncExternalStore } from "react";

const KEY = "DCN_THEME";
const system = window.matchMedia("(prefers-color-scheme: dark)");
const subs = new Set();
const saved = () => {
  try {
    return localStorage.getItem(KEY);
  } catch {
    return null;
  }
};
let theme;
let first = "SYSTEM";
const apply = () => {
  const start = first === "SYSTEM" ? (system.matches ? "dark" : "light") : first.toLowerCase();
  theme = saved() || start;
  document.documentElement.dataset.theme = theme;
  subs.forEach((fn) => fn());
};
apply();
system.addEventListener("change", apply);

/** LIGHT, DARK or SYSTEM, from the branding. */
export const setFirstTheme = (name) => {
  first = name || "SYSTEM";
  apply();
};

export const toggleTheme = () => {
  try {
    localStorage.setItem(KEY, theme === "dark" ? "light" : "dark");
  } catch {
    /* storage blocked: stay with the computer's setting */
  }
  apply();
};
export const useTheme = () =>
  useSyncExternalStore(
    (fn) => {
      subs.add(fn);
      return () => subs.delete(fn);
    },
    () => theme
  );
