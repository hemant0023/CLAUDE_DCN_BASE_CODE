// The alarms that are active now. The bell and the home page share one reading.
import { polledUrl } from "./store";

const alarms = polledUrl("/alarms", 10000, (data, state) => (state?.ALARMS || []).filter((a) => a.ACTIVE));
export const useAlarms = (wanted = true) => alarms.use(wanted);
