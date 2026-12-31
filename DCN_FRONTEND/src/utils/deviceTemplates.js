import Autonics from '../components/AutonicsTemplate/Autonics';
import EnergyMeter from '../components/EnergyMeter';
import GenericDeviceCard from '../components/GenericDeviceCard/GenericDeviceCard';

/**
 * Centralized mapping of device types to their respective UI components.
 * Add new device types here to support them across the application.
 */
const COMPONENT_MAP = {
  PID: Autonics,
  ENERGY_METER: EnergyMeter,
  SENSORS: GenericDeviceCard,
  OTHERS: GenericDeviceCard,
};

/**
 * Returns the React component for a given device type.
 * Defaults to GenericDeviceCard if the type is unknown.
 */
export const getComponentForType = (type) => {
  return COMPONENT_MAP[type] || GenericDeviceCard;
};

export default COMPONENT_MAP;
