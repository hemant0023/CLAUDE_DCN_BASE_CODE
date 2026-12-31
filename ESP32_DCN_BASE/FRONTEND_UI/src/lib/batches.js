// Batches in the pages: names of the states, and which batches belong to a slave now.
export const BATCH_STATE = {
  READY: ["wait", "Not started"], RUNNING: ["good", "Running"], PAUSED: ["warn", "Paused"], COMPLETED: ["off", "Completed"], CANCELLED: ["off", "Cancelled"],
};
/** The state on the page. A batch that waits for its time says so. */
export const stateOf = (b) => (b.STATE === "READY" && b.START_AT ? ["wait", "Scheduled"] : BATCH_STATE[b.STATE] || ["off", b.STATE]);
export const isFinished = (b) => b.STATE === "COMPLETED" || b.STATE === "CANCELLED";
const ORDER = ["RUNNING", "PAUSED", "READY", "COMPLETED", "CANCELLED"];
export const batchOrder = (a, b) => ORDER.indexOf(a.STATE) - ORDER.indexOf(b.STATE) || b.STARTED - a.STARTED;
/** The batches of a slave that are not finished, the running one first. */
export const batchesOf = (list = [], number) => list.filter((b) => !isFinished(b) && b.SLAVES.includes(number)).sort(batchOrder);
