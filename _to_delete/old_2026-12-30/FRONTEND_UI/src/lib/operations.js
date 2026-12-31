// The picture of each kind of device. id is CATEGORY of the templates.
import { FiActivity, FiCpu, FiTarget, FiToggleRight, FiZap } from "react-icons/fi";
import { MdOutlineWaterDrop } from "react-icons/md";

const ICONS = { ENERGY_METER: FiZap, PID_CONTROLLER: FiTarget, WATER_CONTROLLER: MdOutlineWaterDrop, SENSOR: FiActivity, INPUT_OUTPUT: FiToggleRight };
export const kindIcon = (id) => ICONS[id] || FiCpu;
