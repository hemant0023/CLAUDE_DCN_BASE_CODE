import React from 'react';
import { getComponentForType } from '../../utils/deviceTemplates';

const DeviceCardResolver = ({ slave, dcnName, isSelected }) => {
  const DeviceComponent = getComponentForType(slave?.DEVICE_TYPE);
  
  if (!DeviceComponent) return null;

  return (
    <div className="transition-all duration-300 hover:transform hover:-translate-y-1">
      <DeviceComponent 
        slave={slave} 
        DCN_NAME={dcnName} 
        selectedParams={[]} // Can be used for detailed view later
        isSelected={isSelected}
      />
    </div>
  );
};

export default React.memo(DeviceCardResolver);
