// import React, { useState } from "react";
// import { useSelector, useDispatch } from "react-redux";
// import {
//   toggleDeviceSelection,
//   updateParameterColor,
//   updateSetValueColor,
// } from "../../slice/graphSlice";

// const DeviceSidebar = () => {
//   const dispatch = useDispatch();
//   const { data, selectedDevices, parameterColors, setValueColors } = useSelector(
//     (state) => state.pidLiveData
//   );
//   const [expandedDevice, setExpandedDevice] = useState(false); // Track expanded device

//   console.log("Data : ", data);
  

//   if (!data || Object.keys(data).length === 0) return <p>Loading devices...</p>;

//   const handleDeviceClick = (deviceName) => {
//     if (expandedDevice === deviceName) {
//       setExpandedDevice(null); // Collapse if already expanded
//     } else {
//       setExpandedDevice(deviceName); // Expand the clicked device
//     }
//   };

//   return (
//     <div className="w-96 p-4 bg-gray-200">
//       <h2 className="font-bold mb-4 text-center text-orange-500">DEVICES</h2>
//       {Object.keys(data).map((key) => {
//         const device = data[key];
//         if (!device.DEVICE_NAME) return null;
//           console.log("deviceSidebar : ",device);
          
//         const isExpanded = expandedDevice === device.DEVICE_NAME;
//         const paramValue = device.SLIDE_1?.PARA_1?.PARAMETER_VALUE || "N/A";
//         const setValue = device.SLIDE_1?.PARA_1?.SET_VALUE || "N/A";

//         return (
//           <div key={device.DEVICE_NAME} className="mb-2">
//             <div
//               className="flex items-center space-x-2 cursor-pointer justify-between bg-white p-2 rounded"
              
//             >
//               <span onClick={() => handleDeviceClick(device.DEVICE_NAME)} className="font-medium">{device.DEVICE_NAME}</span>
//               {/* <span onClick={() => setExpandedDevice((prev))} className="font-medium">{device.DEVICE_NAME}</span> */}

//               <input
//                 type="checkbox"
//                 checked={selectedDevices.includes(device.DEVICE_NAME)}
//                 onChange={() => dispatch(toggleDeviceSelection(device.DEVICE_NAME))}
//               />
//             </div>
//             {/* {isExpanded && ( */}
//               <div className="ml-2 p-1 mt-2 shadow text-sm bg-gray-100">
//                 <div className="flex justify-between items-center space-x-2">
//                   <div className="font-bold">PV : </div>
//                   <div>{paramValue}</div>
//                   <input
//                     type="color"
//                     value={parameterColors[device.DEVICE_NAME] || "#ff0000"} // Default to red
//                     onChange={(e) =>
//                       dispatch(
//                         updateParameterColor({
//                           deviceName: device.DEVICE_NAME,
//                           color: e.target.value,
//                         })
//                       )
//                     }
//                   />
//                 </div>
//                 <div className="flex justify-between items-center space-x-2">
//                  <div className="font-bold">SV : </div>
//                  <div>{setValue}</div>
//                   <input
//                     type="color"
//                     value={setValueColors[device.DEVICE_NAME] || "#0000ff"} // Default to blue
//                     onChange={(e) =>
//                       dispatch(
//                         updateSetValueColor({
//                           deviceName: device.DEVICE_NAME,
//                           color: e.target.value,
//                         })
//                       )
//                     }
//                   />
//                 </div>
//               </div>
//             {/* )} */}
//           </div>
//         );
//       })}
//     </div>
//   );
// };

// export default DeviceSidebar;

// import React, { useState } from "react";
// import { useSelector, useDispatch } from "react-redux";
// import {
//   toggleDevice,
//   updateParameterColor,
//   updateSetValueColor,
// } from "../../slice/graphSlice";

// const DeviceSidebar = () => {
//   const dispatch = useDispatch();
//   const { data, selectedDevices, parameterColors, setValueColors, availableDevices } = useSelector(
//     (state) => state.pidLiveData
//   );

//   if (!data || Object.keys(data).length === 0) return <p>Loading devices...</p>;

//   return (
//     <div className="w-96 p-4 bg-gray-200">
//       <h2 className="font-bold mb-4 text-center text-orange-500">DEVICES</h2>
//       {availableDevices.map((deviceInfo) => {
//         const device = data[deviceInfo.deviceKey];
//         if (!device.DEVICE_NAME) return null;

//         const isPID = device.DEVICE_TYPE === "PID";
//         const paramValue = device.SLIDE_1?.PARA_1?.PARAMETER_VALUE || "N/A";
//         const setValue = device.SLIDE_1?.PARA_1?.SET_VALUE || "N/A";

//         return (
//           <div key={device.DEVICE_NAME} className="mb-2">
//             <div className="flex items-center space-x-2 cursor-pointer justify-between bg-white p-2 rounded">
//               <span className="font-medium">{device.DEVICE_NAME}</span>
//               <input
//                 type="checkbox"
//                 checked={selectedDevices.includes(device.DEVICE_NAME)}
//                 onChange={() => dispatch(toggleDevice(device.DEVICE_NAME))}
//               />
//             </div>

//             <div className="ml-2 p-1 mt-2 shadow text-sm bg-gray-100">
//               {isPID ? (
//                 <>
//                   <div className="flex justify-between items-center space-x-2">
//                     <div className="font-bold">PV : </div>
//                     <div>{paramValue}</div>
//                     <input
//                       type="color"
//                       value={parameterColors[device.DEVICE_NAME] || "#ff0000"}
//                       onChange={(e) =>
//                         dispatch(
//                           updateParameterColor({
//                             deviceName: device.DEVICE_NAME,
//                             color: e.target.value,
//                           })
//                         )
//                       }
//                     />
//                   </div>
//                   <div className="flex justify-between items-center space-x-2">
//                     <div className="font-bold">SV : </div>
//                     <div>{setValue}</div>
//                     <input
//                       type="color"
//                       value={setValueColors[device.DEVICE_NAME] || "#0000ff"}
//                       onChange={(e) =>
//                         dispatch(
//                           updateSetValueColor({
//                             deviceName: device.DEVICE_NAME,
//                             color: e.target.value,
//                           })
//                         )
//                       }
//                     />
//                   </div>
//                 </>
//               ) : (
//                 <>
//                   {deviceInfo.parameters.slice(0, 4).map((param, idx) => (
//                     <div key={idx} className="flex justify-between items-center space-x-2 mb-1">
//                       <div className="font-bold text-xs">{param.name}:</div>
//                       <div className="text-xs">{param.value} {param.unit}</div>
//                       <input
//                         type="color"
//                         value={parameterColors[param.fullName] || "#ff0000"}
//                         onChange={(e) =>
//                           dispatch(
//                             updateParameterColor({
//                               deviceName: param.fullName,
//                               color: e.target.value,
//                             })
//                           )
//                         }
//                       />
//                     </div>
//                   ))}
//                   {deviceInfo.parameters.length > 4 && (
//                     <div className="text-xs text-gray-500 mt-1">
//                       +{deviceInfo.parameters.length - 4} more parameters
//                     </div>
//                   )}
//                 </>
//               )}
//             </div>
//           </div>
//         );
//       })}
//     </div>
//   );
// };

// export default DeviceSidebar;




import React, { useState } from "react";
import { useSelector, useDispatch } from "react-redux";
import {
  toggleDevice,
  updateParameterColor,
  updateSetValueColor,
} from "../../slice/graphSlice";

const DeviceSidebar = () => {
  const dispatch = useDispatch();
  const { data, selectedDevices, parameterColors, setValueColors, availableDevices } = useSelector(
    (state) => state.pidLiveData
  );

  if (!data || Object.keys(data).length === 0) return <p>Loading devices...</p>;

  return (
    <div className="w-96 p-4 bg-gray-200">
      <h2 className="font-bold mb-4 text-center text-orange-500">DEVICES</h2>
      {availableDevices.map((deviceInfo) => {
        const device = data[deviceInfo.deviceKey];
        if (!device.DEVICE_NAME) return null;

        const isPID = device.DEVICE_TYPE === "PID";
        const paramValue = device.SLIDE_1?.PARA_1?.PARAMETER_VALUE || "N/A";
        const setValue = device.SLIDE_1?.PARA_1?.SET_VALUE || "N/A";

        return (
          <div key={device.DEVICE_NAME} className="mb-2">
            <div className="flex items-center space-x-2 cursor-pointer justify-between bg-white p-2 rounded">
              <span className="font-medium">{device.DEVICE_NAME}</span>
              <input
                type="checkbox"
                checked={selectedDevices.includes(device.DEVICE_NAME)}
                onChange={() => dispatch(toggleDevice(device.DEVICE_NAME))}
              />
            </div>

            <div className="ml-2 p-1 mt-2 shadow text-sm bg-gray-100">
              {isPID ? (
                <>
                  <div className="flex justify-between items-center space-x-2">
                    <div className="font-bold">PV : </div>
                    <div>{paramValue}</div>
                    <input
                      type="color"
                      value={parameterColors[device.DEVICE_NAME] || "#ff0000"}
                      onChange={(e) =>
                        dispatch(
                          updateParameterColor({
                            deviceName: device.DEVICE_NAME,
                            color: e.target.value,
                          })
                        )
                      }
                    />
                  </div>
                  <div className="flex justify-between items-center space-x-2">
                    <div className="font-bold">SV : </div>
                    <div>{setValue}</div>
                    <input
                      type="color"
                      value={setValueColors[device.DEVICE_NAME] || "#0000ff"}
                      onChange={(e) =>
                        dispatch(
                          updateSetValueColor({
                            deviceName: device.DEVICE_NAME,
                            color: e.target.value,
                          })
                        )
                      }
                    />
                  </div>
                </>
              ) : (
                <>
                  {deviceInfo.parameters.map((param, idx) => {
                    // Get the color for this specific parameter
                    const paramColor = parameterColors[param.fullName] || "#ff0000";
                    
                    return (
                      <div key={idx} className="flex justify-between items-center space-x-2 mb-1">
                        <div className="font-bold text-xs">{param.name}:</div>
                        <div className="text-xs">{param.value} {param.unit}</div>
                        <input
                          type="color"
                          value={paramColor}
                          onChange={(e) =>
                            dispatch(
                              updateParameterColor({
                                deviceName: param.fullName,
                                color: e.target.value,
                              })
                            )
                          }
                        />
                      </div>
                    );
                  })}
                </>
              )}
            </div>
          </div>
        );
      })}
    </div>
  );
};

export default DeviceSidebar;