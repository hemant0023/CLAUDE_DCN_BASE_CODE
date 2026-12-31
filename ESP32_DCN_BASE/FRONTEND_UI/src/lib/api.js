// One place for talking to the device: address, login tokens, rights, jobs and error texts.
import axios from "axios";
import { sentence } from "./labels";
import toast from "react-hot-toast";
import { useCallback, useEffect, useRef, useState, useSyncExternalStore } from "react";
import { readGently } from "./gentle";

axios.defaults.baseURL = "/api/v1";
const KEY = "DCN_SESSION";
const JOB_LONGEST_MS = 120000;

/* ---------- session ---------- */
let session = null;
try {
  session = JSON.parse(sessionStorage.getItem(KEY));
} catch {
  session = null;
}
const listeners = new Set();
export const getSession = () => session;
export const setSession = (next) => {
  session = next;
  if (next) sessionStorage.setItem(KEY, JSON.stringify(next));
  else sessionStorage.removeItem(KEY);
  listeners.forEach((fn) => fn());
};
/** Takes the answer of /login, /setup or /refresh. */
export const startSession = (d) =>
  setSession({ ...session, access: d.ACCESS_TOKEN, refresh: d.REFRESH_TOKEN || session?.refresh, user: d.USER || session?.user });
export const useSession = () =>
  useSyncExternalStore(
    (fn) => {
      listeners.add(fn);
      return () => listeners.delete(fn);
    },
    getSession
  );

/** Rights: VIEW, CONTROL, CONFIGURE. The device checks them again, the pages only hide what would be refused. */
export const may = (module, right = "VIEW") => !module || !!session?.user?.PERMISSIONS?.[module]?.includes(right);
export const isMaster = () => session?.user?.USER_ROLE === 0;

/* ---------- is the device there? ---------- */
// Every answer says it, so no request is needed only for this. null: nothing was asked yet.
let reachable = null;
const reachReaders = new Set();
export const setReachable = (on) => {
  if (on === reachable) return;
  reachable = on;
  reachReaders.forEach((fn) => fn());
};
export const useReach = () =>
  useSyncExternalStore(
    (fn) => {
      reachReaders.add(fn);
      return () => reachReaders.delete(fn);
    },
    () => reachable
  );

/* ---------- requests ---------- */
readGently();
const NO_TOKEN = /^\/(login|refresh|setup)$/;

axios.interceptors.request.use((config) => {
  if (session?.access && !config.headers.Authorization && !NO_TOKEN.test(config.url)) config.headers.Authorization = `Bearer ${session.access}`;
  return config;
});

// The refresh token is replaced on every use, so parallel 401s must share one refresh.
let refreshing = null;
const refresh = () => {
  refreshing ||= axios
    .post("/refresh", {}, { headers: { Authorization: `Bearer ${session.refresh}` } })
    .then(({ data }) => startSession(data.DATA))
    .finally(() => {
      refreshing = null;
    });
  return refreshing;
};
const loginNeeded = () => {
  setSession(null);
  window.dispatchEvent(new Event("login-needed"));
};
axios.interceptors.response.use(
  (r) => {
    setReachable(true);
    return r;
  },
  async (error) => {
    const { config, response } = error;
    if (!axios.isCancel(error)) setReachable(!!response);
    if (response?.status !== 401 || !config || NO_TOKEN.test(config.url)) throw error;
    if (session?.refresh && !config.retried) {
      try {
        await refresh();
      } catch (e) {
        // Only the device can end a login. When it is out of reach for a moment, the login stays.
        if (e.response && e.response.status < 500) loginNeeded();
        throw error;
      }
      config.retried = true;
      config.headers.Authorization = `Bearer ${session.access}`;
      return axios(config);
    }
    loginNeeded();
    throw error;
  }
);

export const signOut = async () => {
  await axios.post("/logout", {}).catch(() => {});
  loginNeeded();
};

/* ---------- errors ---------- */
export const isMissing = (error) => [404, 405].includes(error?.response?.status);
/** { FIELD, REASON, ALLOWED } when the device names a field, else null. */
export const refusedField = (error) => (error?.response?.data?.ERROR?.FIELD ? error.response.data.ERROR : null);
export const errorText = (error, fallback = "The device did not answer") => {
  const e = error?.response?.data?.ERROR;
  if (e?.REASON) return `${e.FIELD ? `${e.FIELD} ` : ""}${e.REASON}`;
  if (error?.response) return `${fallback} (${error.response.status})`;
  if (error?.code === "ECONNABORTED") return "The device took too long to answer";
  return error?.message && error.message !== "Network Error" ? error.message : fallback;
};

/* ---------- restart ---------- */
// Some settings work only after a restart. The device says so, and the pages show it until it was restarted.
let restartNeeded = sessionStorage.getItem("DCN_RESTART") === "1";
const restartReaders = new Set();
export const setRestartNeeded = (on) => {
  restartNeeded = on;
  sessionStorage.setItem("DCN_RESTART", on ? "1" : "0");
  restartReaders.forEach((fn) => fn());
};
export const useRestartNeeded = () =>
  useSyncExternalStore(
    (fn) => {
      restartReaders.add(fn);
      return () => restartReaders.delete(fn);
    },
    () => restartNeeded
  );

/* ---------- changes and jobs ---------- */
const sleep = (ms) => new Promise((done) => setTimeout(done, ms));
const waitForJob = async (number, longest) => {
  const end = Date.now() + longest;
  while (Date.now() < end) {
    const { data } = await axios.get(`/jobs/${number}`);
    if (data.DATA.STATE === "DONE" || data.DATA.STATE === "FAILED") return data.DATA;
    await sleep(500);
  }
  throw new Error("The device is still working on it. Look again later.");
};

/** Sends a change. A long task is followed to its end, and its refusal is thrown like any other error. Answers the device's answer. */
export const send = async (method, url, body, longest = JOB_LONGEST_MS) => {
  let { status, data } = await axios({ method, url, data: body });
  if (status === 202 && data?.DATA?.JOB) {
    const job = await waitForJob(data.DATA.JOB, longest);
    data = job.ANSWER || {};
    if (job.STATE === "FAILED") throw Object.assign(new Error("Failed"), { response: { status: 400, data } });
  }
  if (data?.RESTART) setRestartNeeded(true);
  return data;
};

/** The same with a message on the screen. Answers the device's answer, or null when it was refused. */
export const sendNow = async (method, url, body, text) => {
  try {
    const answer = await send(method, url, body);
    toast.success(text || sentence(answer?.MESSAGE) || "Done");
    return answer;
  } catch (e) {
    toast.error(errorText(e), { duration: 10000 });
    return null;
  }
};

/** Files need the login too, so a plain link is not enough. */
export const fetchFile = (url, onProgress) => axios.get(url, { responseType: "blob", timeout: 0, onDownloadProgress: onProgress }).then((r) => r.data);

/* ---------- reading ---------- */
const EMPTY = { data: null, live: null, loading: true, error: "", missing: false, saved: undefined };

/** GET an address. data is DATA, live is STATE of the answer. poll in ms reads it again and again while the page is in sight.
 * It can be a function of the data, so nothing is asked while nothing can change. */
export function useResource(url, { poll: wish = 0 } = {}) {
  const [state, setState] = useState({ ...EMPTY, url, loading: !!url });
  const turn = useRef(0);
  const reload = useCallback(async () => {
    if (!url) return;
    const mine = ++turn.current;
    setState((s) => ({ ...(s.url === url ? s : EMPTY), url, loading: true }));
    try {
      const { data } = await axios.get(url, { timeout: 25000 });
      if (mine === turn.current) setState({ ...EMPTY, url, data: data.DATA, live: data.STATE, saved: data.SAVED, loading: false });
    } catch (e) {
      if (mine === turn.current) setState((s) => ({ ...s, loading: false, missing: isMissing(e), error: isMissing(e) ? "" : errorText(e) }));
    }
  }, [url]);
  useEffect(() => {
    const last = turn;
    reload();
    return () => {
      last.current++; // an answer that is still on its way does not count any more
    };
  }, [reload]);
  const { missing } = state;
  const poll = typeof wish === "function" ? wish(state.url === url ? state.data : null) : wish;
  useEffect(() => {
    if (!poll || missing) return undefined;
    // The next reading starts only after the last one ended, so a slow device is not asked twice at a time.
    let on = true;
    let timer;
    const next = () => {
      timer = setTimeout(async () => {
        if (document.visibilityState === "visible") await reload();
        if (on) next();
      }, poll);
    };
    next();
    return () => {
      on = false;
      clearTimeout(timer);
    };
  }, [poll, missing, reload]);
  return { ...(state.url === url ? state : EMPTY), reload };
}
