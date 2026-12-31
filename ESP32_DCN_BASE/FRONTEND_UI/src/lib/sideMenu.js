// The side menu: a drawer on a phone, open or closed on a wide screen. Closed gives the page the whole width.
// The wide choice is remembered in this browser.
import { useSyncExternalStore } from "react";

const KEY = "DCN_MENU";
const saved = () => {
  try {
    return localStorage.getItem(KEY) === "CLOSED";
  } catch {
    return false;
  }
};
let state = { drawer: false, closed: saved() };
const subs = new Set();
const put = (part) => {
  state = { ...state, ...part };
  subs.forEach((fn) => fn());
};

export const closeDrawer = () => state.drawer && put({ drawer: false });
export const toggleDrawer = () => put({ drawer: !state.drawer });
export const toggleMenu = () => {
  put({ closed: !state.closed });
  try {
    localStorage.setItem(KEY, state.closed ? "CLOSED" : "OPEN");
  } catch {
    /* storage blocked: the choice lasts until the page is loaded again */
  }
};
// A drawer left open would cover the page after a phone is turned to a wide screen.
window.matchMedia("(min-width: 940px)").addEventListener("change", closeDrawer);

export const useSideMenu = () =>
  useSyncExternalStore(
    (fn) => {
      subs.add(fn);
      return () => subs.delete(fn);
    },
    () => state
  );
