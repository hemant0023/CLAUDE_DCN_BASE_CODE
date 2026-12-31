// The live connection: the state of the device and the values of all connected devices.
// Only the home page uses it, see useLiveConnection. The other pages read what they need with plain requests.
import { useEffect } from "react";
import axios from "axios";
import { may, setReachable } from "./api";
import { createStore } from "./store";

const store = createStore({ link: "CONNECTING", data: null, devices: null, hooter: null, batchChanges: null });
let socket = null;
let timer = null;
let wanted = false;
let wait = 1000;
let turn = 0; // counts up at each stop, so a connection that was asked for before it is not opened any more

const again = () => {
  if (!wanted) return;
  store.set({ link: "LOST" });
  clearTimeout(timer);
  timer = setTimeout(connect, wait);
  wait = Math.min(wait * 2, 15000);
};
async function connect() {
  clearTimeout(timer);
  if (!wanted) return;
  const mineTurn = turn;
  try {
    // A ticket is good for one connection and a short time, so the login token is never in an address.
    const { data } = await axios.post("/live-ticket", {}, { timeout: 10000 });
    if (mineTurn !== turn) return;
    socket = new WebSocket(`${window.location.origin.replace(/^http/, "ws")}/api/v1/live?TICKET=${data.DATA.TICKET}`);
  } catch {
    if (mineTurn === turn) again();
    return;
  }
  const mine = socket;
  socket.onopen = () => {
    if (mine !== socket) return;
    wait = 1000;
    store.set({ link: "OPEN" });
    setReachable(true);
  };
  socket.onmessage = (e) => {
    if (mine !== socket) return; // closed, but a last text was on its way
    try {
      const data = JSON.parse(e.data);
      store.set(data.EVENT === "DEVICES" ? { link: "OPEN", devices: data.ITEMS, hooter: data.HOOTER || null, batchChanges: data.BATCH_CHANGES } : { link: "OPEN", data });
    } catch {
      /* a damaged text is left out, the next one comes soon */
    }
  };
  socket.onclose = () => mine === socket && again();
}
const startLive = () => {
  if (wanted || !may("DEVICES")) return;
  wanted = true;
  connect();
};
const stopLive = () => {
  turn++;
  wanted = false;
  clearTimeout(timer);
  const old = socket;
  socket = null;
  old?.close();
  store.set({ link: "CONNECTING", data: null, devices: null, hooter: null, batchChanges: null });
};

/** Opens the connection while this page is shown, and closes it when the person goes to another page. */
export const useLiveConnection = () => {
  useEffect(() => {
    startLive();
    return stopLive;
  }, []);
  return store.use();
};
/** The slaves of the open connection, for the side menu. null on every page without one. */
export const liveDevices = () => store.use().devices;
