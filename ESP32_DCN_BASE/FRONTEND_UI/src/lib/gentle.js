// The device has room for few connections at a time. So only some readings run together, the others wait,
// and a reading that found no connection or no free memory (503) is tried again. Commands and saves are never repeated or delayed.
import axios from "axios";

const TOGETHER = 3;
const WAITS_MS = [400, 1200]; // before the second and the third try

const wait = (ms) => new Promise((done) => setTimeout(done, ms));
const LONGEST_MS = 60000; // a reading that never ends would keep its place, and the others would wait for ever
const BUSY = 503;
const noRoom = (error) => error.response?.status === BUSY || (!error.response && error.code === "ERR_NETWORK");

/** Wraps a sender, so that at most `together` readings run at a time. */
export const makeGentle = (send, { together = TOGETHER, waits = WAITS_MS } = {}) => {
  let running = 0;
  const queue = [];
  const next = () => {
    if (running < together && queue.length) {
      running++;
      queue.shift()();
    }
  };
  const turn = () => new Promise((start) => {
    queue.push(start);
    next();
  });
  const sendInTurn = async (config) => {
    await turn();
    try {
      return await send(config);
    } finally {
      running--;
      next();
    }
  };
  return async (config) => {
    if ((config.method || "get").toLowerCase() !== "get") return send(config);
    config.timeout ||= LONGEST_MS;
    for (const ms of waits) {
      try {
        return await sendInTurn(config);
      } catch (error) {
        if (!noRoom(error) || config.signal?.aborted) throw error;
        await wait(ms);
      }
    }
    return sendInTurn(config);
  };
};

export const readGently = () => {
  axios.defaults.adapter = makeGentle(axios.getAdapter(axios.defaults.adapter));
};
