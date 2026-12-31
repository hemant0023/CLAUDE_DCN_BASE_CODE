// Small shared stores. A page reads one with store.use() and is drawn again when it changes.
import { useSyncExternalStore } from "react";
import axios from "axios";
import { errorText, isMissing } from "./api";

export const createStore = (state) => {
  const readers = new Set();
  const get = () => state;
  const subscribe = (reader) => {
    readers.add(reader);
    return () => {
      readers.delete(reader);
    };
  };
  return {
    get,
    subscribe,
    set: (patch) => {
      state = { ...state, ...patch };
      readers.forEach((reader) => reader());
    },
    use: () => useSyncExternalStore(subscribe, get),
  };
};

/**
 * A store that loads itself again every `every` ms while a page shows it, and rests when no page does.
 * All pages share one request, and a page opened again starts with the values it had.
 */
export const createPolled = (load, every) => {
  const store = createStore({ data: null, loading: true, error: "", missing: false, at: 0 });
  let shown = 0;
  let timer = null;
  let running = null;

  const reload = () => {
    running ||= load()
      .then((data) => store.set({ data, loading: false, error: "", missing: false, at: Date.now() }))
      .catch((e) => store.set({ loading: false, missing: isMissing(e), error: isMissing(e) ? "" : errorText(e) }))
      .finally(() => {
        running = null;
      });
    return running;
  };
  const tick = () => document.visibilityState === "visible" && !store.get().missing && reload();
  // A browser stops the timers of a hidden page, so an old value is read again when the person comes back.
  const seen = () => document.visibilityState === "visible" && Date.now() - store.get().at > every && tick();
  const subscribe = (reader) => {
    const leave = store.subscribe(reader);
    shown++;
    if (shown === 1) {
      if (Date.now() - store.get().at > every) reload();
      timer = setInterval(tick, every);
      document.addEventListener("visibilitychange", seen);
    }
    return () => {
      leave();
      shown--;
      if (!shown) {
        clearInterval(timer);
        document.removeEventListener("visibilitychange", seen);
      }
    };
  };
  const nothing = () => () => {};
  return {
    reload,
    get: store.get,
    /** With `wanted` false nothing is loaded. */
    use: (wanted = true) => ({ ...useSyncExternalStore(wanted ? subscribe : nothing, store.get), reload }),
  };
};

export const polledUrl = (url, every, select = (data) => data) =>
  createPolled(() => axios.get(url, { timeout: 25000 }).then(({ data }) => select(data.DATA, data.STATE)), every);
