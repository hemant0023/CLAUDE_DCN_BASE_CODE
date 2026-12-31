// The device itself: versions and memory, clock and uptime, and how to restart it. Shared by the bars and the pages.
import { useEffect, useState } from "react";
import axios from "axios";
import { setRestartNeeded, useReach } from "./api";
import { polledUrl } from "./store";

// Everything of the top bar comes from this one small answer. It is read after the login, when somebody opens the system
// status, and every 5 minutes. Between them the browser counts clock and uptime on by itself.
const EVERY_MS = 300000;
const about = polledUrl("/about", EVERY_MS, (d) => ({ ...d, readAt: Date.now() }));
export const useAbout = () => about.use();
export const reloadAbout = () => about.reload();
/** For a panel that is opened: new values, but not twice within some seconds. */
export const freshAbout = () => Date.now() - about.get().at > 10000 && about.reload();

/** The network that is used now: { name, percent }, or null without a network. A cable has no signal strength. */
export const networkOf = (bar) =>
  (bar?.NETWORK ? { name: { ETHERNET: "Cable", WIFI: "WiFi", GSM: "Mobile" }[bar.NETWORK], percent: bar.SIGNAL_PERCENT } : null);

export const uptimeText = (seconds) => {
  const days = Math.floor(seconds / 86400);
  const hours = Math.floor((seconds % 86400) / 3600);
  const minutes = Math.floor((seconds % 3600) / 60);
  if (days) return `${days} d ${hours} h`;
  return hours ? `${hours} h ${minutes} min` : `${minutes} min`;
};

/** Is the device there? OPEN, CONNECTING or LOST. The last request says it. After a failure it is tried every 15 s. */
export const useReachable = () => {
  const on = useReach();
  useEffect(() => {
    if (on !== false) return undefined;
    const timer = setInterval(() => document.visibilityState === "visible" && about.reload(), 15000);
    return () => clearInterval(timer);
  }, [on]);
  return on === null ? "CONNECTING" : on ? "OPEN" : "LOST";
};

/** Clock and uptime are counted on between two readings, so no page needs a live connection for them. */
export const useDeviceClock = () => {
  const { data: a } = useAbout();
  const [now, setNow] = useState(Date.now());
  useEffect(() => {
    const timer = setInterval(() => setNow(Date.now()), 1000);
    return () => clearInterval(timer);
  }, []);
  const text = a?.DATE_TIME || "";
  const set = /^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d/.test(text) && +text.slice(0, 4) > 2020;
  const past = a ? Math.max(0, now - a.readAt) : 0;
  return {
    // Counted as if it were UTC, so the time zone of the browser changes nothing.
    clock: set ? new Date(Date.parse(`${text.slice(0, 19).replace(" ", "T")}Z`) + past).toISOString().slice(0, 19).replace("T", " ") : "",
    uptime: a ? uptimeText(a.UPTIME_S + past / 1000) : "",
  };
};

const sleep = (ms) => new Promise((done) => setTimeout(done, ms));
/** Waits until the device is away and answers again. Used after a restart, an update and a reset. */
export const waitForDevice = async (longest = 90000) => {
  await sleep(4000);
  const end = Date.now() + longest;
  while (Date.now() < end) {
    try {
      await axios.get("/setup", { timeout: 3000 });
      setRestartNeeded(false);
      return true;
    } catch {
      await sleep(1500);
    }
  }
  return false;
};
