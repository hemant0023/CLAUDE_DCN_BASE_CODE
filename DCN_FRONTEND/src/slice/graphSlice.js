// import { createSlice } from "@reduxjs/toolkit";

// const initialState = {
//   data: {},
//   selectedDevices: [],
//   timeSeriesData: {},
//   parameterColors: {}, // Stores colors for PARAMETER_VALUE
//   setValueColors: {}, // Stores colors for SET_VALUE
//   setValues: {}, // Stores SET_VALUE for each device
// };

// const graphSlice = createSlice({
//   name: "pidLiveData",
//   initialState,
//   reducers: {
//     setData: (state, action) => {
//       const newData = action.payload;
//       state.data = newData;

//       Object.keys(newData).forEach((key) => {
//         if (newData[key]?.DEVICE_NAME) {
//           const deviceName = newData[key].DEVICE_NAME;
//           const paramValue = parseFloat(newData[key]?.SLIDE_1?.PARA_1?.PARAMETER_VALUE || 0);
//           const setValue = parseFloat(newData[key]?.SLIDE_1?.PARA_1?.SET_VALUE || 0);

//           // Store time-series data
//           if (!state.timeSeriesData[deviceName]) {
//             state.timeSeriesData[deviceName] = [];
//           }
//           state.timeSeriesData[deviceName].push({
//             x: new Date().toLocaleTimeString(),
//             y: paramValue,
//           });

//           // Store SET_VALUE for reference
//           state.setValues[deviceName] = setValue;

//           // Limit data to last 50 points
//           if (state.timeSeriesData[deviceName].length > 50) {
//             state.timeSeriesData[deviceName].shift();
//           }
//         }
//       });
//     },
//     setData: (state, action) => {
//       const newData = action.payload;
//       state.data = newData;
    
//       Object.keys(newData).forEach((key) => {
//         if (newData[key]?.DEVICE_NAME) {
//           const deviceName = newData[key].DEVICE_NAME;
//           const paramValue = parseFloat(newData[key]?.SLIDE_1?.PARA_1?.PARAMETER_VALUE || 0);
//           const setValue = parseFloat(newData[key]?.SLIDE_1?.PARA_1?.SET_VALUE || 0);
    
//           if (!state.timeSeriesData[deviceName]) {
//             state.timeSeriesData[deviceName] = [];
//           }
    
//           state.timeSeriesData[deviceName].push({
//             x: new Date().toLocaleTimeString(),
//             y: paramValue,
//           });
    
//           if (!state.setValues[deviceName]) {
//             state.setValues[deviceName] = [];
//           }
    
//           state.setValues[deviceName].push({
//             x: new Date().toLocaleTimeString(),
//             y: setValue,
//           });
    
//           // Limit data to last 50 points
//           if (state.timeSeriesData[deviceName].length > 50) {
//             state.timeSeriesData[deviceName].shift();
//           }
//           if (state.setValues[deviceName].length > 50) {
//             state.setValues[deviceName].shift();
//           }
//         }
//       });
//     },
    
//     toggleDeviceSelection: (state, action) => {
//       const deviceName = action.payload;
//       if (state.selectedDevices.includes(deviceName)) {
//         state.selectedDevices = state.selectedDevices.filter((d) => d !== deviceName);
//       } else {
//         state.selectedDevices.push(deviceName);
//       }
//     },
//     updateParameterColor: (state, action) => {
//       const { deviceName, color } = action.payload;
//       state.parameterColors[deviceName] = color;
//     },
//     updateSetValueColor: (state, action) => {
//       const { deviceName, color } = action.payload;
//       state.setValueColors[deviceName] = color;
//     },
//   },
// });

// export const {
//   setData,
//   toggleDeviceSelection,
//   updateParameterColor,
//   updateSetValueColor,
// } = graphSlice.actions;
// export default graphSlice.reducer;





// import { createSlice } from "@reduxjs/toolkit";

// // Utility to extract numeric parameters from any device type
// const extractNumericParameters = (device) => {
//   const parameters = [];
  
//   if (!device) return parameters;

//   const isNumeric = (val) => {
//     if (typeof val === 'number') return true;
//     if (typeof val === 'string') {
//       const cleaned = val.replace(/[°C°F%A-Za-z\s]/g, '').trim();
//       return cleaned !== '' && cleaned !== '---' && cleaned !== '--' && !isNaN(parseFloat(cleaned));
//     }
//     return false;
//   };

//   const parseValue = (val) => {
//     if (typeof val === 'number') return val;
//     if (typeof val === 'string') {
//       const cleaned = val.replace(/[°C°F%A-Za-z\s]/g, '').trim();
//       return parseFloat(cleaned);
//     }
//     return null;
//   };

//   Object.keys(device).forEach(key => {
//     if (key.startsWith('SLIDE_')) {
//       const slide = device[key];
      
//       Object.keys(slide).forEach(paramKey => {
//         if (paramKey.startsWith('PARA_')) {
//           const param = slide[paramKey];
          
//           // Handle PID controller format
//           if (typeof param === 'object' && !Array.isArray(param)) {
//             if (param.PARAMETER_VALUE && isNumeric(param.PARAMETER_VALUE)) {
//               parameters.push({
//                 name: 'PV',
//                 fullName: `${device.DEVICE_NAME} PV`,
//                 value: parseValue(param.PARAMETER_VALUE),
//                 unit: param.INDICATOR_UNIT_STR || '',
//                 type: 'PV'
//               });
//             }
//             if (param.SET_VALUE && isNumeric(param.SET_VALUE)) {
//               parameters.push({
//                 name: 'SV',
//                 fullName: `${device.DEVICE_NAME} SV`,
//                 value: parseValue(param.SET_VALUE),
//                 unit: param.INDICATOR_UNIT_STR || '',
//                 type: 'SV'
//               });
//             }
//           } 
//           // Handle Sensor/Energy meter array format [label, value, unit]
//           else if (Array.isArray(param) && param.length >= 2) {
//             if (isNumeric(param[1])) {
//               const label = param[0].replace(/:/g, '').trim();
//               parameters.push({
//                 name: label,
//                 fullName: `${device.DEVICE_NAME} - ${label}`,
//                 value: parseValue(param[1]),
//                 unit: param[2] || '',
//                 type: 'SENSOR'
//               });
//             }
//           }
//         }
//       });
//     }
//   });

//   return parameters;
// };

// const generateColor = (str) => {
//   let hash = 0;
//   for (let i = 0; i < str.length; i++) {
//     hash = str.charCodeAt(i) + ((hash << 5) - hash);
//   }
//   const hue = hash % 360;
//   return `hsl(${hue}, 70%, 50%)`;
// };

// const initialState = {
//   data: null,
//   selectedDevices: [],
//   timeSeriesData: {},
//   setValues: {}, // Keep for backward compatibility
//   parameterColors: {},
//   setValueColors: {}, // Keep for backward compatibility
//   availableDevices: [], // List of all devices with their parameters
// };

// const graphSlice = createSlice({
//   name: "pidLiveData",
//   initialState,
//   reducers: {
//     setData: (state, action) => {
//       state.data = action.payload;
//       const timestamp = new Date().toLocaleTimeString();
      
//       // Extract all devices and their parameters
//       const devices = [];
      
//       Object.keys(action.payload).forEach(key => {
//         if (key.startsWith('SLAVE_')) {
//           const device = action.payload[key];
//           const parameters = extractNumericParameters(device);
          
//           if (parameters.length > 0) {
//             devices.push({
//               deviceKey: key,
//               deviceName: device.DEVICE_NAME,
//               deviceType: device.DEVICE_TYPE,
//               parameters: parameters
//             });
            
//             // Update time series data for each parameter
//             parameters.forEach(param => {
//               const paramKey = param.fullName;
              
//               if (!state.timeSeriesData[device.DEVICE_NAME]) {
//                 state.timeSeriesData[device.DEVICE_NAME] = [];
//               }
              
//               // Store all parameters in a unified format
//               if (param.type === 'PV') {
//                 state.timeSeriesData[device.DEVICE_NAME] = [
//                   ...(state.timeSeriesData[device.DEVICE_NAME] || []).slice(-49),
//                   { x: timestamp, y: param.value }
//                 ];
//               } else if (param.type === 'SV') {
//                 if (!state.setValues[device.DEVICE_NAME]) {
//                   state.setValues[device.DEVICE_NAME] = [];
//                 }
//                 state.setValues[device.DEVICE_NAME] = [
//                   ...(state.setValues[device.DEVICE_NAME] || []).slice(-49),
//                   { x: timestamp, y: param.value }
//                 ];
//               } else {
//                 // For sensor data, create separate time series
//                 if (!state.timeSeriesData[paramKey]) {
//                   state.timeSeriesData[paramKey] = [];
//                 }
//                 state.timeSeriesData[paramKey] = [
//                   ...(state.timeSeriesData[paramKey] || []).slice(-49),
//                   { x: timestamp, y: param.value }
//                 ];
//               }
              
//               // Generate colors
//               if (!state.parameterColors[paramKey]) {
//                 state.parameterColors[paramKey] = generateColor(paramKey);
//               }
//               if (param.type === 'SV' && !state.setValueColors[device.DEVICE_NAME]) {
//                 state.setValueColors[device.DEVICE_NAME] = generateColor(paramKey + '_sv');
//               }
//             });
//           }
//         }
//       });
      
//       state.availableDevices = devices;
//     },
    
//     toggleDevice: (state, action) => {
//       const deviceName = action.payload;
//       if (state.selectedDevices.includes(deviceName)) {
//         state.selectedDevices = state.selectedDevices.filter(d => d !== deviceName);
//       } else {
//         state.selectedDevices.push(deviceName);
//       }
//     },
    
//     updateParameterColor: (state, action) => {
//       const { deviceName, color } = action.payload;
//       state.parameterColors[deviceName] = color;
//     },
    
//     updateSetValueColor: (state, action) => {
//       const { deviceName, color } = action.payload;
//       state.setValueColors[deviceName] = color;
//     },
    
//     clearSelection: (state) => {
//       state.selectedDevices = [];
//     }
//   },
// });

// export const { setData, toggleDevice, updateParameterColor, updateSetValueColor, clearSelection } = graphSlice.actions;
// export default graphSlice.reducer;





import { createSlice } from "@reduxjs/toolkit";

// Utility to extract numeric parameters from any device type
const extractNumericParameters = (device) => {
  const parameters = [];
  
  if (!device) return parameters;

  const isNumeric = (val) => {
    if (typeof val === 'number') return true;
    if (typeof val === 'string') {
      const cleaned = val.replace(/[°C°F%A-Za-z\s]/g, '').trim();
      return cleaned !== '' && cleaned !== '---' && cleaned !== '--' && !isNaN(parseFloat(cleaned));
    }
    return false;
  };

  const parseValue = (val) => {
    if (typeof val === 'number') return val;
    if (typeof val === 'string') {
      const cleaned = val.replace(/[°C°F%A-Za-z\s]/g, '').trim();
      return parseFloat(cleaned);
    }
    return null;
  };

  Object.keys(device).forEach(key => {
    if (key.startsWith('SLIDE_')) {
      const slide = device[key];
      
      Object.keys(slide).forEach(paramKey => {
        if (paramKey.startsWith('PARA_')) {
          const param = slide[paramKey];
          
          // Handle PID controller format
          if (typeof param === 'object' && !Array.isArray(param)) {
            if (param.PARAMETER_VALUE && isNumeric(param.PARAMETER_VALUE)) {
              parameters.push({
                name: 'PV',
                fullName: `${device.DEVICE_NAME} PV`,
                value: parseValue(param.PARAMETER_VALUE),
                unit: param.INDICATOR_UNIT_STR || '',
                type: 'PV'
              });
            }
            if (param.SET_VALUE && isNumeric(param.SET_VALUE)) {
              parameters.push({
                name: 'SV',
                fullName: `${device.DEVICE_NAME} SV`,
                value: parseValue(param.SET_VALUE),
                unit: param.INDICATOR_UNIT_STR || '',
                type: 'SV'
              });
            }
          } 
          // Handle Sensor/Energy meter array format [label, value, unit]
          else if (Array.isArray(param) && param.length >= 2) {
            if (isNumeric(param[1])) {
              const label = param[0].replace(/:/g, '').trim();
              parameters.push({
                name: label,
                fullName: `${device.DEVICE_NAME} - ${label}`,
                value: parseValue(param[1]),
                unit: param[2] || '',
                type: 'SENSOR'
              });
            }
          }
        }
      });
    }
  });

  return parameters;
};

// Convert HSL to Hex
const hslToHex = (h, s, l) => {
  s /= 100;
  l /= 100;
  const c = (1 - Math.abs(2 * l - 1)) * s;
  const x = c * (1 - Math.abs((h / 60) % 2 - 1));
  const m = l - c / 2;
  let r = 0, g = 0, b = 0;
  
  if (0 <= h && h < 60) {
    r = c; g = x; b = 0;
  } else if (60 <= h && h < 120) {
    r = x; g = c; b = 0;
  } else if (120 <= h && h < 180) {
    r = 0; g = c; b = x;
  } else if (180 <= h && h < 240) {
    r = 0; g = x; b = c;
  } else if (240 <= h && h < 300) {
    r = x; g = 0; b = c;
  } else if (300 <= h && h < 360) {
    r = c; g = 0; b = x;
  }
  
  const toHex = (val) => {
    const hex = Math.round((val + m) * 255).toString(16);
    return hex.length === 1 ? '0' + hex : hex;
  };
  
  return `#${toHex(r)}${toHex(g)}${toHex(b)}`;
};

const generateColor = (str) => {
  let hash = 0;
  for (let i = 0; i < str.length; i++) {
    hash = str.charCodeAt(i) + ((hash << 5) - hash);
  }
  // Add more variation by using different parts of the hash
  const hue = Math.abs(hash % 360);
  const saturation = 60 + (Math.abs(hash >> 8) % 30); // 60-90%
  const lightness = 45 + (Math.abs(hash >> 16) % 15); // 45-60%
  return hslToHex(hue, saturation, lightness);
};

const initialState = {
  data: null,
  selectedDevices: [],
  timeSeriesData: {},
  setValues: {}, // Keep for backward compatibility
  parameterColors: {},
  setValueColors: {}, // Keep for backward compatibility
  availableDevices: [], // List of all devices with their parameters
};

const graphSlice = createSlice({
  name: "pidLiveData",
  initialState,
  reducers: {
    setData: (state, action) => {
      state.data = action.payload;
      const timestamp = new Date().toLocaleTimeString();
      
      // Extract all devices and their parameters
      const devices = [];
      
      Object.keys(action.payload).forEach(key => {
        if (key.startsWith('SLAVE_')) {
          const device = action.payload[key];
          const parameters = extractNumericParameters(device);
          
          if (parameters.length > 0) {
            devices.push({
              deviceKey: key,
              deviceName: device.DEVICE_NAME,
              deviceType: device.DEVICE_TYPE,
              parameters: parameters
            });
            
            // Update time series data for each parameter
            parameters.forEach(param => {
              const paramKey = param.fullName;
              
              if (!state.timeSeriesData[device.DEVICE_NAME]) {
                state.timeSeriesData[device.DEVICE_NAME] = [];
              }
              
              // Store all parameters in a unified format
              if (param.type === 'PV') {
                state.timeSeriesData[device.DEVICE_NAME] = [
                  ...(state.timeSeriesData[device.DEVICE_NAME] || []).slice(-49),
                  { x: timestamp, y: param.value }
                ];
              } else if (param.type === 'SV') {
                if (!state.setValues[device.DEVICE_NAME]) {
                  state.setValues[device.DEVICE_NAME] = [];
                }
                state.setValues[device.DEVICE_NAME] = [
                  ...(state.setValues[device.DEVICE_NAME] || []).slice(-49),
                  { x: timestamp, y: param.value }
                ];
              } else {
                // For sensor data, create separate time series
                if (!state.timeSeriesData[paramKey]) {
                  state.timeSeriesData[paramKey] = [];
                }
                state.timeSeriesData[paramKey] = [
                  ...(state.timeSeriesData[paramKey] || []).slice(-49),
                  { x: timestamp, y: param.value }
                ];
              }
              
              // Generate colors with better variation
              if (!state.parameterColors[paramKey]) {
                state.parameterColors[paramKey] = generateColor(paramKey + param.name + param.type);
              }
              if (!state.parameterColors[device.DEVICE_NAME]) {
                state.parameterColors[device.DEVICE_NAME] = generateColor(device.DEVICE_NAME + '_pv');
              }
              if (param.type === 'SV' && !state.setValueColors[device.DEVICE_NAME]) {
                state.setValueColors[device.DEVICE_NAME] = generateColor(device.DEVICE_NAME + '_sv');
              }
            });
          }
        }
      });
      
      state.availableDevices = devices;
    },
    
    toggleDevice: (state, action) => {
      const deviceName = action.payload;
      if (state.selectedDevices.includes(deviceName)) {
        state.selectedDevices = state.selectedDevices.filter(d => d !== deviceName);
      } else {
        state.selectedDevices.push(deviceName);
      }
    },
    
    updateParameterColor: (state, action) => {
      const { deviceName, color } = action.payload;
      state.parameterColors[deviceName] = color;
    },
    
    updateSetValueColor: (state, action) => {
      const { deviceName, color } = action.payload;
      state.setValueColors[deviceName] = color;
    },
    
    clearSelection: (state) => {
      state.selectedDevices = [];
    }
  },
});

export const { setData, toggleDevice, updateParameterColor, updateSetValueColor, clearSelection } = graphSlice.actions;
export default graphSlice.reducer;