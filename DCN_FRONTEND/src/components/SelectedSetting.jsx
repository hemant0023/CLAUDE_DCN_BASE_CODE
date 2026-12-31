// import axios from "axios";
// import React, { useEffect, useState } from "react";
// import { useLocation, useNavigate } from "react-router-dom";
// import Button from "./Button";
// import toast from "react-hot-toast";
// import { setOriginalSettings,setAddress,updateAddress } from "../settingSlice";
// import { useDispatch, useSelector } from "react-redux";
// import LoadingIcon from "./LoadingIcon"
// import SettingResponse from "./SettingResponse";

// const SelectedSettings = () => {
//     const [settings, setSettings] = useState({});
//     const [updatedValues, setUpdatedValues] = useState({});
//     const [selectedRows, setSelectedRows] = useState({});
//     const [errors, setErrors] = useState({});
//     const location = useLocation();
//     const rawData = location.state;
//     const dispatch = useDispatch();
//     const [responseLoading, setResponseLoading] = useState(false);
//     const [loading, setLoading] = useState(false);
//     const [error, setError] = useState(null)
//     const [responseData, setresponseData] = useState({});
//     const [refreshState, setRefreshstate] = useState(false);

//     const Navigate = useNavigate()


//     useEffect(() => {
//         fetchSettingData("FALSE");
//     }, []);


//     useEffect(() => {
//         fetchSettingData("FALSE");
//     }, [refreshState]);


//     const fetchSettingData = async (REFRESHSTATE) => {


//         console.log("setting data called ", REFRESHSTATE);
        
//         setLoading(true)
//         try {
//             const response = await axios.get(
//                 `/SAVED_DEVICE_SETTING_DATA_GET?REFRESH=${REFRESHSTATE}&SLAVE_ID=${rawData?.SLAVE_ID}&SLAVE_NAME=${rawData?.SLAVE_NAME}&SLAVE_MAKE=${rawData?.SLAVE_MAKE}&SLAVE_MODEL=${rawData?.SLAVE_MODEL}&SLAVE_NO=${rawData?.SLAVE_NO}&MODE=SELECTED_PARAMETER`
//             );
            
//             console.log(response?.data);
//             setSettings(response?.data?.PID_SETTING || {});
//             dispatch(setOriginalSettings(response?.data || {}));
//         } catch (error) {
//             setError(error?.response?.data)
//             console.error("Error fetching data:", error);
//         } finally {
//             setLoading(false)
//         }
//     };

   
//     const handleInputChange = (group, key, value, MIN_VALUE, MAX_VALUE, INPUT_TYPE) => {
//         if (value === "") {
//             setUpdatedValues((prev) => ({
//                 ...prev,
//                 [group]: {
//                     ...(prev[group] || {}),
//                     [key]: "", // or undefined, depending on your preference
//                 },
//             }));
//             return;
//         }
    
//         const numericValue = Number(value);
    
//         if (INPUT_TYPE === "OPTION") {
//             setUpdatedValues((prev) => ({
//                 ...prev,
//                 [group]: {
//                     ...(prev[group] || {}),
//                     [key]: numericValue,
//                 },
//             }));
//             return;
//         }
    
//         if (!isNaN(numericValue) && numericValue >= MIN_VALUE && numericValue <= MAX_VALUE) {
//             setUpdatedValues((prev) => ({
//                 ...prev,
//                 [group]: {
//                     ...(prev[group] || {}),
//                     [key]: numericValue,
//                 },
//             }));
//             setErrors((prev) => ({
//                 ...prev,
//                 [group]: { ...(prev[group] || {}), [key]: "" },
//             }));
//         } else {
//             setErrors((prev) => ({
//                 ...prev,
//                 [group]: { ...(prev[group] || {}), [key]: "Input not in range" },
//             }));
//         }
//     };

//     const handleRefresh = () => {
//         fetchSettingData("TRUE")
//     }

//     const handleCheckboxChange = (group, paramKey) => {
//         setSelectedRows((prev) => {
//             const newSelectedRows = {
//                 ...prev,
//                 [group]: {
//                     ...(prev[group] || {}),
//                     [paramKey]: !prev[group]?.[paramKey], 
//                 },
//             };
            
//             dispatch(setAddress(newSelectedRows)); 
//             return newSelectedRows;
//         });
//     };
    

//     const handleSubmit = async () => {
//         const selectedData = {};
//         setResponseLoading(true)

 
//             Object.entries(selectedRows).forEach(([group, params]) => {
//                 Object.entries(params).forEach(([paramKey, isChecked]) => {
//                     if (isChecked) {
//                         const originalData = settings[group][paramKey]; 
//                         const updatedValue = updatedValues[group]?.[paramKey]; 
                        
//                         let finalUpdatedValue = updatedValue;
//                         if (originalData.INPUT_TYPE === "OPTION" && updatedValue) {
//                             const selectedOption = originalData.OPTIONS.find(opt => opt.value === updatedValue || opt.key === updatedValue);
//                             finalUpdatedValue = selectedOption ? selectedOption.key : updatedValue;
//                         }
//                         // selectedData[group][paramKey] = {
//                         selectedData[paramKey] = {
//                             PARAMETER_NAME: originalData.PARAMETER_NAME,
//                             CURRENT_VALUE: originalData.CURRENT_VALUE,
//                             MAX_VALUE: originalData.MAX_VALUE || "--",
//                             MIN_VALUE: originalData.MIN_VALUE || "--",
//                             CURRENT_VALUE_POSITION: originalData.CURRENT_VALUE_POSITION,
//                             // UPDATED_VALUE: finalUpdatedValue !== undefined ? finalUpdatedValue : originalData.CURRENT_VALUE, 
//                             // UPDATED_VALUE: (finalUpdatedValue !== undefined ? finalUpdatedValue : Number(originalData.CURRENT_VALUE)),
//                             UPDATED_VALUE:originalData?.INPUT_TYPE === "OPTION" 
//                                     ? (finalUpdatedValue !== undefined 
//                                         ? finalUpdatedValue 
//                                         : Number(originalData.CURRENT_VALUE)) 
//                                     : (finalUpdatedValue !== undefined 
//                                         ? 
//                                         // (originalData.VALUE_TYPE === "FLOAT" 
//                                         //     ? Number(finalUpdatedValue) * 10 
//                                         //     : Number(finalUpdatedValue)) 
//                                         (Number(finalUpdatedValue) % 1 !== 0 
//                                             ? Number(finalUpdatedValue) * 10 
//                                             : Number(finalUpdatedValue))
//                                         : (originalData.VALUE_TYPE === "FLOAT" 
//                                             ? Number(originalData.CURRENT_VALUE) * 10 
//                                             : Number(originalData.CURRENT_VALUE))
//                                     ),
//                         };
//                     }
//                 });
//             });
    
    
            
//             selectedData["SETTING_MODE"] = "SELECTED_PARAMETER"
//             // selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce((sum, group) => sum + Object.keys(selectedRows[group]).length, 0);
//             selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce((sum, group) => {
//                 const checkedParams = Object.entries(selectedRows[group])
//                     .filter(([_, isChecked]) => isChecked)
//                     .length;
//                 return sum + checkedParams;
//             }, 0);
//             selectedData["SLAVE_ID"] = rawData?.SLAVE_ID;
//             selectedData["SLAVE_NO"] = rawData?.SLAVE_NO;
//             selectedData["SLAVE_NAME"] = rawData?.SLAVE_NAME;
//             selectedData["SLAVE_MAKE"] = rawData?.SLAVE_MAKE;
//             selectedData["SLAVE_MODEL"] = rawData?.SLAVE_MODEL
    
//             const finalDataToSent = {
//                 PID_SETTING : selectedData
//             }
    

//             console.log("data to sent --- >>>>>>",finalDataToSent);
            
//             try {
//                 const response = await axios.put(`/UPDATED_DEVICE_SETTING_DATA?SLAVE_ID=${rawData?.SLAVE_ID}&SLAVE_NAME=${rawData?.SLAVE_NAME}&SLAVE_MAKE=${rawData?.SLAVE_MAKE}&SLAVE_MODEL=${rawData?.SLAVE_MODEL}&SLAVE_NO=${rawData?.SLAVE_NO}`,finalDataToSent);
//                setresponseData(response?.data)
//                console.log(response?.data)
//                 setSelectedRows({});
//                 setError(null);

//             } catch (error) {
//                 toast.error(`${error?.response?.data || "FAILED UPDATING PARAMETER"}`,{
//                     duration:1500
//                 })
//             } finally{
//                 setResponseLoading(false)
//             }
//         }

 
//         console.log("response -----",responseLoading);
        
//         // setresponseData

//     return (
//         <>
//         {
//  (
//                 <>
               
//                 <div className="p-4 flex flex-row h-screen gap-1">
//             <div className="w- h-screen p-4">
//                     <Button label="LOGIN" variant="secondary" onClick={() => Navigate("/settingLogin",{state:rawData})}/>
//             </div>

//             <div className="flex-1">
//             <div className="flex justify-between mx-40 items-center gap-4 items-center rounded p-2">
//                 <div className="flex flex-row gap-10 border-2 p-2 shadow rounded">
//                     <div><span className="xl:text-sm 2xl:text-lg font-bold">SLAVE ID : </span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_ID}</span></div>
//                     <div><span className="xl:text-sm 2xl:text-lg font-bold">DEVICE NAME : </span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_NAME}</span></div>
//             </div>
//             <div><span className="xl:text-sm 2xl:text-md font-bold"> </span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_MAKE} ({rawData?.SLAVE_MODEL})</span></div>

//                 <div className="flex flex-row gap-4">
//                     <Button
//                     label="REFRESH"
//                     variant="secondary"
//                     onClick={handleRefresh}

//                     />
                  
//                     <Button 
//                     onClick={handleSubmit} 
//                     disabled={ Object.values(selectedRows).every(params => Object.values(params).every(isChecked => !isChecked))}
//                     className="bg-blue-500 text-white rounded"
//                     label="SUBMIT"
//                 />

//         </div>
//             </div>

//             {
//                 loading ? <div className="flex justify-center items-center mt-10"><LoadingIcon/></div>
//                 : error ? <div className="flex justify-center items-center text-red-500 font-bold mt-10">{error}</div> : 
//             Object.entries(settings).map(([groupKey, groupData]) => (
//                 <div key={groupKey} className="mb-8 p-10 shadow-lg rounded-xl xl:mx-10 2xl:mx-40">
//                     <h2 className="text-xl font-semibold mb-4">{groupData.GROUP_NAME}</h2>
//                     <table className="w-full border-collapse border border-gray-300 text-center xl:text-sm 2xl:text-md">
//                         <thead>
//                             <tr className="bg-orange-200">
//                                 <th className="border border-gray-300 p-2 w-60">PARAMETER NAME</th>
//                                 <th className="border border-gray-300 p-2 w-60">MIN VALUE</th>
//                                 <th className="border border-gray-300 p-2 w-60">MAX VALUE</th>
//                                 <th className="border border-gray-300 p-2 w-60">CURRENT VALUE</th>
//                                 <th className="border border-gray-300 p-2 w-24">UNIT</th>
//                                 <th className="border border-gray-300 p-2 w-60">SET</th>
//                                 <th className="border border-gray-300 p-2 w-24">ACTION</th>
//                             </tr>
//                         </thead>
//                         <tbody>
//                             {Object.entries(groupData).map(([paramKey, paramData]) => {
//                                 if (typeof paramData !== "object" || !paramData.PARAMETER_NAME) return null;

//                                 return (
//                                   <>
//                                     <tr key={paramKey} className="border border-gray-300">
//                                         <td className="border border-gray-300 p-2">{paramData.PARAMETER_NAME}</td>
//                                         <td className="border border-gray-300 p-2">{paramData.MIN_VALUE || "-"}</td>
//                                         <td className="border border-gray-300 p-2">{paramData.MAX_VALUE || "-"}</td>
//                                         <td className="border border-gray-300 p-2">
//                                             {paramData.INPUT_TYPE === "OPTION" 
//                                                 ? (paramData?.OPTIONS.find(option => option.key === paramData?.CURRENT_VALUE.toString()))?.value  
//                                                 : paramData.CURRENT_VALUE}
//                                         </td>
//                                         <td className="border border-gray-300 p-2">{paramData.UNIT}</td>
//                                         <td className="border border-gray-300 p-2 relative">
//                                             {errors[groupKey]?.[paramKey] && (
//                                                 <div className="absolute top-[-40px] left-0 text-red-500 text-xs bg-white p-1 rounded shadow font-bold">
//                                                     {errors[groupKey][paramKey]}
//                                                 </div>
//                                             )}

//                                             {paramData.INPUT_TYPE === "INPUT_FIELD" ? (
//                                     <input
//                                         type="number"
//                                         className={`border p-1 w-full ${
//                                             errors[groupKey]?.[paramKey] ? "border-red-500" : ""
//                                         } text-center`}
//                                         placeholder="ENTER VALUE"
//                                         value={updatedValues[groupKey]?.[paramKey] === undefined ? "" : updatedValues[groupKey]?.[paramKey] ?? ""}
//                                         onChange={(e) => {
//                                             let inputValue = e.target.value.trim();
                                            
//                                             if (inputValue === "") {
//                                                 // If the input is cleared, set the value to an empty string
//                                                 handleInputChange(groupKey, paramKey, "", paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                                 setErrors((prev) => ({
//                                                     ...prev,
//                                                     [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                                 }));
//                                                 return;
//                                             }

//                                             let numericValue = parseFloat(inputValue);

//                                             if (paramData.VALUE_TYPE === "FLOAT") {
//                                                 if (!isNaN(numericValue)) {
//                                                     numericValue = parseFloat(numericValue.toFixed(1)); // Limit to 1 decimal place
                                                    
//                                                     if (numericValue >= paramData.MIN_VALUE && numericValue <= paramData.MAX_VALUE) {
//                                                         handleInputChange(groupKey, paramKey, numericValue, paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                                         setErrors((prev) => ({
//                                                             ...prev,
//                                                             [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                                         }));
//                                                     } else {
//                                                         setErrors((prev) => ({
//                                                             ...prev,
//                                                             [groupKey]: {
//                                                                 ...(prev[groupKey] || {}),
//                                                                 [paramKey]: `VALUE SHOULD BE IN RANGE ${paramData?.MIN_VALUE} TO ${paramData?.MAX_VALUE}`,
//                                                             },
//                                                         }));
//                                                     }
//                                                 }
//                                             } else {
//                                                 // If VALUE_TYPE is "INTEGER", allow only whole numbers
//                                                 if (!isNaN(numericValue) && Number.isInteger(numericValue)) {
//                                                     if (numericValue >= paramData.MIN_VALUE && numericValue <= paramData.MAX_VALUE) {
//                                                         handleInputChange(groupKey, paramKey, numericValue, paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                                         setErrors((prev) => ({
//                                                             ...prev,
//                                                             [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                                         }));
//                                                     } else {
//                                                         setErrors((prev) => ({
//                                                             ...prev,
//                                                             [groupKey]: {
//                                                                 ...(prev[groupKey] || {}),
//                                                                 [paramKey]: `VALUE SHOULD BE IN RANGE ${paramData?.MIN_VALUE} TO ${paramData?.MAX_VALUE}`,
//                                                             },
//                                                         }));
//                                                     }
//                                                 } else {
//                                                     setErrors((prev) => ({
//                                                         ...prev,
//                                                         [groupKey]: {
//                                                             ...(prev[groupKey] || {}),
//                                                             [paramKey]: "INTEGER VALUES CANNOT CONTAIN DECIMALS",
//                                                         },
//                                                     }));
//                                                 }
//                                             }
//                                         }}
//                                         step={paramData.VALUE_TYPE === "FLOAT" ? "0.1" : "1"} // Step 0.1 for FLOAT, 1 for INTEGER
//                                     />
//                                 ) : paramData.INPUT_TYPE === "OPTION" ? (
//                                     <select
//                                       className="border p-1 w-full text-center bg-gray-50"
//                                       value={updatedValues[groupKey]?.[paramKey] ?? paramData.CURRENT_VALUE} // Ensure display updates
//                                       onChange={(e) => {
//                                         const selectedValue = Number(e.target.value); // Convert to number
//                                         handleInputChange(groupKey, paramKey, selectedValue, 0, 0, paramData?.INPUT_TYPE);
//                                       }}
//                                     >
//                                       {paramData.OPTIONS.map((option) => (
//                                         <option key={option.key} value={option.key}>
//                                           {option.value}
//                                         </option>
//                                       ))}
//                                     </select>
                                  
                                  
//                                 ) : null}
//                                         </td>
//                                         <td className="border border-gray-300 p-2 text-center">
//                                             <input
//                                                 type="checkbox"
//                                                 checked={selectedRows[groupKey]?.[paramKey] || false}
//                                                 disabled={paramData?.INPUT_TYPE === "INPUT_FIELD" ? updatedValues[groupKey]?.[paramKey] === undefined || updatedValues[groupKey]?.[paramKey] === null : null}

//                                                 onChange={() => handleCheckboxChange(groupKey, paramKey)}
//                                             />
//                                         </td>
//                                     </tr>
//                                   </>
//                                 );
//                             })}
//                         </tbody>
//                     </table>
//                 </div>
//             ))}
//             </div>
//             </div>
//         {
//             responseData && (
//                 <SettingResponse responseData={responseData} setresponseData = {setresponseData} setRefreshstate={setRefreshstate}/>
//             )
//         }
//         {
//             responseLoading && (
//                 <>
//                  <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10 ">
//                 <div className="bg-white shadow-lg w-96 p-2 rounded">
//                 <div className=" flex flex-row items-center justify-between"><span className="text-3xl font-bold text-blue-500">PROCESSING... </span> <div><LoadingIcon/></div></div>

//                 </div>
//                 </div>
//                 </>
//             )
//         }
//          </>
                
//             )
//         }
            
//         </>
//     );
// };

// export default SelectedSettings;





import React, { useEffect, useState } from "react";
import { useLocation, useNavigate } from "react-router-dom";
import { useDispatch, useSelector } from "react-redux";
import Button from "./Button";
import toast from "react-hot-toast";
import LoadingIcon from "./LoadingIcon";
import SettingResponse from "./SettingResponse";
import axios from "axios";
import { BASE_URL } from "../config";
import { fetchSettingData, setAddress, updateAddress } from "../slice/settingSlice";

const SelectedSettings = () => {
  const [settings, setSettings] = useState({});
  const [updatedValues, setUpdatedValues] = useState({});
  const [selectedRows, setSelectedRows] = useState({});
  const [errors, setErrors] = useState({});
  const [responseLoading, setResponseLoading] = useState(false);
  const [responseData, setResponseData] = useState({});
  const [refreshState, setRefreshState] = useState(false);
  const status = useSelector((state)=>state.settings.status);
  const [decimalPointInteger, setdecimalPointInteger] = useState(null);

  const location = useLocation();
  const rawData = location.state;
  const dispatch = useDispatch();
  const navigate = useNavigate();

  // Select state from Redux store
  const { originalSettings, loading, error } = useSelector((state) => state.settings);

  // Fetch data on mount and when refreshState changes
  useEffect(() => {
    dispatch(fetchSettingData({ refreshState: "FALSE", rawData }));
    // setdecimalPointInteger(settings?.DECIMAL_POINT_INTEGER)
    console.log("dci",decimalPointInteger);
    
  }, [dispatch, rawData]);

  useEffect(() => {
    if (refreshState) {
      setErrors({})
      dispatch(fetchSettingData({ refreshState: "TRUE", rawData }));
      // setdecimalPointInteger(settings?.DECIMAL_POINT_INTEGER)
    console.log("dci",decimalPointInteger);

    }
  }, [refreshState, dispatch, rawData]);

  // Update local settings state when originalSettings changes
  useEffect(() => {
    if (originalSettings?.PID_SETTING) {
      setSettings(originalSettings.PID_SETTING);
      setdecimalPointInteger(originalSettings?.PID_SETTING?.DECIMAL_POINT_INTEGER)
    console.log("dci",decimalPointInteger);


    }
  }, [originalSettings]);

  const handleInputChange = (group, key, value, MIN_VALUE, MAX_VALUE, INPUT_TYPE, VALUE_TYPE) => {
    console.log("VALUE TYPE",VALUE_TYPE);
    
    if (value === "" ) {
        setUpdatedValues((prev) => ({
            ...prev,
            [group]: {
                ...(prev[group] || {}),
                [key]: "",
            },
        }));
        setErrors((prev) => ({
            ...prev,
            [group]: { ...(prev[group] || {}), [key]: "" },
        }));
        return;
    }

    if (INPUT_TYPE === "OPTION") {
        const numericValue = Number(value);
        setUpdatedValues((prev) => ({
            ...prev,
            [group]: {
                ...(prev[group] || {}),
                [key]: numericValue,
            },
        }));
        return;
    }

    let numericValue = Number(value);
    let errorMessage = "";
    if (VALUE_TYPE === "INTEGER") {
      console.log("VALUE TYPE INTEGER");
      
        if (!Number.isInteger(numericValue)) {
            errorMessage = "Decimal not allowed";
        }
    }
    
    
    else if (VALUE_TYPE === "FLOAT" ) {
      console.log(decimalPointInteger);
      console.log("TYPE FLOAT");
      
        if (decimalPointInteger === 10) {
            console.log("inside 10 >>>>>>");
            
            const decimalRegex = /^\d*\.?\d{0,1}$/;
            if (!decimalRegex.test(value)) {
                errorMessage = "Only one decimal place allowed";
            } else {
                numericValue = parseFloat(numericValue.toFixed(1));
            }
        } else if (decimalPointInteger === 1) {
            if (!Number.isInteger(numericValue)) {
                errorMessage = "Decimal points not allowed";
            }
        }
    }

    if (!errorMessage && !isNaN(numericValue) && numericValue >= MIN_VALUE && numericValue <= MAX_VALUE) {
        setUpdatedValues((prev) => ({
            ...prev,
            [group]: {
                ...(prev[group] || {}),
                [key]: numericValue,
            },
        }));
        setErrors((prev) => ({
            ...prev,
            [group]: { ...(prev[group] || {}), [key]: "" },
        }));
    } else {
        setErrors((prev) => ({
            ...prev,
            [group]: { 
                ...(prev[group] || {}), 
                [key]: errorMessage || `Input not in range ${MIN_VALUE} to ${MAX_VALUE} ` 
            },
        }));
    }
};


  const handleRefresh = () => {
    setRefreshState(true);
  };

  const handleCheckboxChange = (group, paramKey) => {
    setSelectedRows((prev) => {
      const newSelectedRows = {
        ...prev,
        [group]: {
          ...(prev[group] || {}),
          [paramKey]: !prev[group]?.[paramKey],
        },
      };
      dispatch(setAddress(newSelectedRows));
      return newSelectedRows;
    });
  };

  const handleSubmit = async () => {
    const selectedData = {};
    setResponseLoading(true);

    Object.entries(selectedRows).forEach(([group, params]) => {
      Object.entries(params).forEach(([paramKey, isChecked]) => {
        if (isChecked) {
          const originalData = settings[group][paramKey];
          const updatedValue = updatedValues[group]?.[paramKey];

          let finalUpdatedValue = updatedValue;
          if (originalData.INPUT_TYPE === "OPTION" && updatedValue) {
            const selectedOption = originalData.OPTIONS.find(
              (opt) => opt.value === updatedValue || opt.key === updatedValue
            );
            finalUpdatedValue = selectedOption ? selectedOption.key : updatedValue;
          }

          selectedData[paramKey] = {
            PARAMETER_NAME: originalData.PARAMETER_NAME,
            CURRENT_VALUE: originalData.CURRENT_VALUE,
            MAX_VALUE: originalData.MAX_VALUE || "--",
            MIN_VALUE: originalData.MIN_VALUE || "--",
            CURRENT_VALUE_POSITION: originalData.CURRENT_VALUE_POSITION,
            UPDATED_VALUE: originalData.INPUT_TYPE === "OPTION"
                                ? (finalUpdatedValue !== undefined 
                                    ? finalUpdatedValue 
                                    : Number(originalData.CURRENT_VALUE))
                                : (finalUpdatedValue !== undefined 
                                    ? (originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
                                        ? Number(finalUpdatedValue) * 10
                                        : Number(finalUpdatedValue))
                                    : (originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
                                        ? Number(originalData.CURRENT_VALUE) * 10
                                        : Number(originalData.CURRENT_VALUE))
                                ),
          };
        }
      });
    });

    selectedData["SETTING_MODE"] = "SELECTED_PARAMETER";
    selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce((sum, group) => {
      const checkedParams = Object.entries(selectedRows[group]).filter(
        ([_, isChecked]) => isChecked
      ).length;
      return sum + checkedParams;
    }, 0);
    selectedData["SLAVE_ID"] = rawData?.SLAVE_ID;
    selectedData["SLAVE_NO"] = rawData?.SLAVE_NO;
    selectedData["SLAVE_NAME"] = rawData?.SLAVE_NAME;
    selectedData["SLAVE_MAKE"] = rawData?.SLAVE_MAKE;
    selectedData["SLAVE_MODEL"] = rawData?.SLAVE_MODEL;

    const finalDataToSend = {
      PID_SETTING: selectedData,
    };


    console.log("finalData to sent : ",finalDataToSend);
    

    try {
      const data = await updateDeviceSettings(rawData, finalDataToSend);
      setResponseData(data);
      setSelectedRows({});
    } catch (error) {
      toast.error(`${error || "FAILED UPDATING PARAMETER"}`, {
        duration: 1500,
      });
    } finally {
      setResponseLoading(false);
    }
  };

    if (status === "loading") {
        return   <div className="flex justify-center items-center mt-10">
        <LoadingIcon />
      </div>
      
    }
    

  return (
    <>
    <div className="flex font-bold text-xl justify-center mt-4 text-blue-500">SELECTED PARAMETER SETTINGS</div>
      <div className="p-4 flex flex-row h-screen gap-1">
        <div className="w- h-screen p-4">
          <Button
            label="LOGIN"
            variant="secondary"
            onClick={() => navigate("/settingLogin", { state: rawData })}
          />
        </div>

        <div className="flex-1">
          <div className="flex justify-between mx-40 items-center gap-4 items-center rounded p-2">
            <div className="flex flex-row gap-10 border-2 p-2 shadow rounded">
              <div>
                <span className="xl:text-sm 2xl:text-lg font-bold">SLAVE ID : </span>
                <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_ID}</span>
              </div>
              <div>
                <span className="xl:text-sm 2xl:text-lg font-bold">DEVICE NAME : </span>
                <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_NAME}</span>
              </div>
            </div>
            <div>
              <span className="xl:text-sm 2xl:text-md font-bold"> </span>
              <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">
                {rawData?.SLAVE_MAKE} ({rawData?.SLAVE_MODEL})
              </span>
            </div>

            <div className="flex flex-row gap-4">
              <Button label="REFRESH" variant="secondary" onClick={handleRefresh} />
              <Button
                onClick={handleSubmit}
                disabled={Object.values(selectedRows).every((params) =>
                  Object.values(params).every((isChecked) => !isChecked)
                )}
                className="bg-blue-500 text-white rounded"
                label="SUBMIT"
              />
            </div>
          </div>
  
            {status === "failed" ? <div className="flex justify-center text-red-500 font-semibold mt-10">SETTING PAGE NOT AVAILABLE</div> : Object.entries(settings).filter(([groupKey]) => groupKey !== "D_P_I").map(([groupKey, groupData]) => (
              <div key={groupKey} className="mb-8 p-10 shadow-lg rounded-xl xl:mx-10 2xl:mx-40">
                <h2 className="text-xl font-semibold mb-4">{groupData.G_N}</h2>
                <table className="w-full border-collapse border border-gray-300 text-center xl:text-sm 2xl:text-md">
                  <thead>
                    <tr className="bg-orange-200">
                      <th className="border border-gray-300 p-2 w-60">PARAMETER NAME</th>
                      <th className="border border-gray-300 p-2 w-60">MIN VALUE</th>
                      <th className="border border-gray-300 p-2 w-60">MAX VALUE</th>
                      <th className="border border-gray-300 p-2 w-60">CURRENT VALUE</th>
                      <th className="border border-gray-300 p-2 w-24">UNIT</th>
                      <th className="border border-gray-300 p-2 w-60">SET</th>
                      <th className="border border-gray-300 p-2 w-24">ACTION</th>
                    </tr>
                  </thead>
                  <tbody>
                    {Object.entries(groupData).map(([paramKey, paramData]) => {
                      if (typeof paramData !== "object" || !paramData.P_N) return null;

                      return (
                        <tr key={paramKey} className="border border-gray-300">
                          <td className="border border-gray-300 p-2">{paramData.P_N}</td>
                          <td className="border border-gray-300 p-2">{paramData.MIN_V || "-"}</td>
                          <td className="border border-gray-300 p-2">{paramData.MAX_V || "-"}</td>
                          <td className="border border-gray-300 p-2">
                            {paramData.I_T === "OPTION"
                              ? paramData?.OPTIONS.find((option) => option.key === paramData?.C_V.toString())
                                  ?.value
                              : paramData.C_V}
                          </td>
                          <td className="border border-gray-300 p-2">{paramData.U}</td>
                          <td className="border border-gray-300 p-2 relative">
                            {errors[groupKey]?.[paramKey] && (
                              <div className="absolute top-[-20px] left-0 text-red-500 text-xs bg-white p-1 rounded shadow font-bold">
                                {errors[groupKey][paramKey]}
                              </div>
                            )}

                            {paramData.I_T === "INPUT_FIELD" ? (
                              <input
                                        type="number"
                                        className={`border p-1 w-full ${
                                            errors[groupKey]?.[paramKey] ? "border-red-500" : ""
                                        } text-center`}
                                        placeholder="ENTER VALUE"
                                        value={updatedValues[groupKey]?.[paramKey] === undefined ? "" : updatedValues[groupKey]?.[paramKey]}
                                        onChange={(e) => {
                                            let inputValue = e.target.value.trim();
                                            handleInputChange(
                                                groupKey, 
                                                paramKey, 
                                                inputValue, 
                                                paramData.MIN_V, 
                                                paramData.MAX_V, 
                                                paramData.I_T,
                                                paramData.V_T
                                            );
                                        }}
                                        step={paramData.V_T === "INTEGER" ? "1" : 
                                            (paramData.V_T === "FLOAT" && (decimalPointInteger === 1 || decimalPointInteger === 10) ? "1" : "0.1")}
                                    />
                            ) : paramData.I_T === "OPTION" ? (
                              <select
                                className="border p-1 w-full text-center bg-gray-50"
                                value={updatedValues[groupKey]?.[paramKey] ?? paramData.C_V}
                                onChange={(e) => {
                                  const selectedValue = Number(e.target.value);
                                  handleInputChange(groupKey, paramKey, selectedValue, 0, 0, paramData?.I_T);
                                }}
                              >
                                {paramData.OPTIONS.map((option) => (
                                  <option key={option.k} value={option.k}>
                                    {option.v}
                                  </option>
                                ))}
                              </select>
                            ) : null}
                          </td>
                          <td className="border border-gray-300 p-2 text-center">
                            <input
                              type="checkbox"
                              checked={selectedRows[groupKey]?.[paramKey] || false}
                              disabled={
                                paramData?.I_T === "INPUT_FIELD"
                                  ? updatedValues[groupKey]?.[paramKey] === undefined ||
                                    updatedValues[groupKey]?.[paramKey] === null
                                  : null
                              }
                              onChange={() => handleCheckboxChange(groupKey, paramKey)}
                            />
                          </td>
                        </tr>
                      );
                    })}
                  </tbody>
                </table>
              </div>
            ))}

        </div>
      </div>

      {responseData && (
        <SettingResponse
          responseData={responseData}
          setresponseData={setResponseData}
          setRefreshstate={setRefreshState}
        />
      )}

      {responseLoading && (
        <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10">
          <div className="bg-white shadow-lg w-96 p-2 rounded">
            <div className="flex flex-row items-center justify-between">
              <span className="text-3xl font-bold text-blue-500">PROCESSING... </span>
              <div>
                <LoadingIcon />
              </div>
            </div>
          </div>
        </div>
      )}
    </>
  );
};

export default SelectedSettings;











// import React, { useEffect, useState } from "react";
// import { useLocation, useNavigate } from "react-router-dom";
// import { useDispatch, useSelector } from "react-redux";
// import Button from "./Button";
// import toast from "react-hot-toast";
// import LoadingIcon from "./LoadingIcon";
// import SettingResponse from "./SettingResponse";
// import axios from "axios";
// import { fetchSettingData, setAddress, updateAddress } from "../slice/settingSlice";

// const SelectedSettings = () => {
//   const [settings, setSettings] = useState({});
//   const [updatedValues, setUpdatedValues] = useState({});
//   const [selectedRows, setSelectedRows] = useState({});
//   const [errors, setErrors] = useState({});
//   const [responseLoading, setResponseLoading] = useState(false);
//   const [responseData, setResponseData] = useState({});
//   const [refreshState, setRefreshState] = useState(false);
//   const status = useSelector((state)=>state.settings.status)

//   const location = useLocation();
//   const rawData = location.state;
//   const dispatch = useDispatch();
//   const navigate = useNavigate();

//   // Select state from Redux store
//   const { originalSettings, loading, error } = useSelector((state) => state.settings);

//   // Fetch data on mount and when refreshState changes
//   useEffect(() => {
//     dispatch(fetchSettingData({ refreshState: "FALSE", rawData }));
//   }, [dispatch, rawData]);

//   useEffect(() => {
//     if (refreshState) {
//       dispatch(fetchSettingData({ refreshState: "TRUE", rawData }));
//     }
//   }, [refreshState, dispatch, rawData]);

//   // Update local settings state when originalSettings changes
//   useEffect(() => {
//     if (originalSettings?.PID_SETTING) {
//       setSettings(originalSettings.PID_SETTING);
//     }
//   }, [originalSettings]);

//   const handleInputChange = (group, key, value, MIN_VALUE, MAX_VALUE, INPUT_TYPE) => {
//     if (value === "") {
//       setUpdatedValues((prev) => ({
//         ...prev,
//         [group]: { ...(prev[group] || {}), [key]: "" },
//       }));
//       return;
//     }

//     const numericValue = Number(value);

//     if (INPUT_TYPE === "OPTION") {
//       setUpdatedValues((prev) => ({
//         ...prev,
//         [group]: { ...(prev[group] || {}), [key]: numericValue },
//       }));
//       return;
//     }

//     if (!isNaN(numericValue) && numericValue >= MIN_VALUE && numericValue <= MAX_VALUE) {
//       setUpdatedValues((prev) => ({
//         ...prev,
//         [group]: { ...(prev[group] || {}), [key]: numericValue },
//       }));
//       setErrors((prev) => ({
//         ...prev,
//         [group]: { ...(prev[group] || {}), [key]: "" },
//       }));
//     } else {
//       setErrors((prev) => ({
//         ...prev,
//         [group]: { ...(prev[group] || {}), [key]: "Input not in range" },
//       }));
//     }
//   };

//   const handleRefresh = () => {
//     setRefreshState(true);
//   };

//   const handleCheckboxChange = (group, paramKey) => {
//     setSelectedRows((prev) => {
//       const newSelectedRows = {
//         ...prev,
//         [group]: {
//           ...(prev[group] || {}),
//           [paramKey]: !prev[group]?.[paramKey],
//         },
//       };
//       dispatch(setAddress(newSelectedRows));
//       return newSelectedRows;
//     });
//   };

//   const handleSubmit = async () => {
//     const selectedData = {};
//     setResponseLoading(true);

//     Object.entries(selectedRows).forEach(([group, params]) => {
//       Object.entries(params).forEach(([paramKey, isChecked]) => {
//         if (isChecked) {
//           const originalData = settings[group][paramKey];
//           const updatedValue = updatedValues[group]?.[paramKey];

//           let finalUpdatedValue = updatedValue;
//           if (originalData.INPUT_TYPE === "OPTION" && updatedValue) {
//             const selectedOption = originalData.OPTIONS.find(
//               (opt) => opt.value === updatedValue || opt.key === updatedValue
//             );
//             finalUpdatedValue = selectedOption ? selectedOption.key : updatedValue;
//           }

//           selectedData[paramKey] = {
//             PARAMETER_NAME: originalData.PARAMETER_NAME,
//             CURRENT_VALUE: originalData.CURRENT_VALUE,
//             MAX_VALUE: originalData.MAX_VALUE || "--",
//             MIN_VALUE: originalData.MIN_VALUE || "--",
//             CURRENT_VALUE_POSITION: originalData.CURRENT_VALUE_POSITION,
//             UPDATED_VALUE:
//               originalData?.INPUT_TYPE === "OPTION"
//                 ? finalUpdatedValue !== undefined
//                   ? finalUpdatedValue
//                   : Number(originalData.CURRENT_VALUE)
//                 : finalUpdatedValue !== undefined
//                 ? Number(finalUpdatedValue) % 1 !== 0
//                   ? Number(finalUpdatedValue) * 10
//                   : Number(finalUpdatedValue)
//                 : originalData.VALUE_TYPE === "FLOAT"
//                 ? Number(originalData.CURRENT_VALUE) * 10
//                 : Number(originalData.CURRENT_VALUE),
//             // UPDATED_VALUE:
//             // originalData?.INPUT_TYPE === "OPTION"
//             // ? finalUpdatedValue !== undefined
//             //   ? finalUpdatedValue
//             //   : Number(originalData.CURRENT_VALUE)
//             // : finalUpdatedValue !== undefined
//             // ? Number(finalUpdatedValue) * 10
//             // : originalData.VALUE_TYPE === "FLOAT"
//             // ? Number(originalData.CURRENT_VALUE) * 10
//             // : Number(originalData.CURRENT_VALUE)
//           };
//         }
//       });
//     });

//     selectedData["SETTING_MODE"] = "SELECTED_PARAMETER";
//     selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce((sum, group) => {
//       const checkedParams = Object.entries(selectedRows[group]).filter(
//         ([_, isChecked]) => isChecked
//       ).length;
//       return sum + checkedParams;
//     }, 0);
//     selectedData["SLAVE_ID"] = rawData?.SLAVE_ID;
//     selectedData["SLAVE_NO"] = rawData?.SLAVE_NO;
//     selectedData["SLAVE_NAME"] = rawData?.SLAVE_NAME;
//     selectedData["SLAVE_MAKE"] = rawData?.SLAVE_MAKE;
//     selectedData["SLAVE_MODEL"] = rawData?.SLAVE_MODEL;

//     const finalDataToSend = {
//       PID_SETTING: selectedData,
//     };


//     console.log("finalData to sent : ",finalDataToSend);
    

//     try {
//       const response = await axios.put(
//         `/UPDATED_DEVICE_SETTING_DATA?SLAVE_ID=${rawData?.SLAVE_ID}&SLAVE_NAME=${rawData?.SLAVE_NAME}&SLAVE_MAKE=${rawData?.SLAVE_MAKE}&SLAVE_MODEL=${rawData?.SLAVE_MODEL}&SLAVE_NO=${rawData?.SLAVE_NO}`,
//         finalDataToSend
//       );
//       setResponseData(response?.data);
//       setSelectedRows({});
//     } catch (error) {
//       toast.error(`${error?.response?.data || "FAILED UPDATING PARAMETER"}`, {
//         duration: 1500,
//       });
//     } finally {
//       setResponseLoading(false);
//     }
//   };

//     if (status === "loading") {
//         return   <div className="flex justify-center items-center mt-10">
//         <LoadingIcon />
//       </div>
      
//     }
    

//   return (
//     <>
//     <div className="flex font-bold text-xl justify-center mt-4 text-blue-500">SELECTED PARAMETER SETTINGS</div>
//       <div className="p-4 flex flex-row h-screen gap-1">
//         <div className="w- h-screen p-4">
//           <Button
//             label="LOGIN"
//             variant="secondary"
//             onClick={() => navigate("/settingLogin", { state: rawData })}
//           />
//         </div>

//         <div className="flex-1">
//           <div className="flex justify-between mx-40 items-center gap-4 items-center rounded p-2">
//             <div className="flex flex-row gap-10 border-2 p-2 shadow rounded">
//               <div>
//                 <span className="xl:text-sm 2xl:text-lg font-bold">SLAVE ID : </span>
//                 <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_ID}</span>
//               </div>
//               <div>
//                 <span className="xl:text-sm 2xl:text-lg font-bold">DEVICE NAME : </span>
//                 <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_NAME}</span>
//               </div>
//             </div>
//             <div>
//               <span className="xl:text-sm 2xl:text-md font-bold"> </span>
//               <span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">
//                 {rawData?.SLAVE_MAKE} ({rawData?.SLAVE_MODEL})
//               </span>
//             </div>

//             <div className="flex flex-row gap-4">
//               <Button label="REFRESH" variant="secondary" onClick={handleRefresh} />
//               <Button
//                 onClick={handleSubmit}
//                 disabled={Object.values(selectedRows).every((params) =>
//                   Object.values(params).every((isChecked) => !isChecked)
//                 )}
//                 className="bg-blue-500 text-white rounded"
//                 label="SUBMIT"
//               />
//             </div>
//           </div>
  
//             {status === "failed" ? <div>no data available</div> : Object.entries(settings).filter(([groupKey]) => groupKey !== "DECIMAL_POINT_INTEGER").map(([groupKey, groupData]) => (
//               <div key={groupKey} className="mb-8 p-10 shadow-lg rounded-xl xl:mx-10 2xl:mx-40">
//                 <h2 className="text-xl font-semibold mb-4">{groupData.GROUP_NAME}</h2>
//                 <table className="w-full border-collapse border border-gray-300 text-center xl:text-sm 2xl:text-md">
//                   <thead>
//                     <tr className="bg-orange-200">
//                       <th className="border border-gray-300 p-2 w-60">PARAMETER NAME</th>
//                       <th className="border border-gray-300 p-2 w-60">MIN VALUE</th>
//                       <th className="border border-gray-300 p-2 w-60">MAX VALUE</th>
//                       <th className="border border-gray-300 p-2 w-60">CURRENT VALUE</th>
//                       <th className="border border-gray-300 p-2 w-24">UNIT</th>
//                       <th className="border border-gray-300 p-2 w-60">SET</th>
//                       <th className="border border-gray-300 p-2 w-24">ACTION</th>
//                     </tr>
//                   </thead>
//                   <tbody>
//                     {Object.entries(groupData).map(([paramKey, paramData]) => {
//                       if (typeof paramData !== "object" || !paramData.PARAMETER_NAME) return null;

//                       return (
//                         <tr key={paramKey} className="border border-gray-300">
//                           <td className="border border-gray-300 p-2">{paramData.PARAMETER_NAME}</td>
//                           <td className="border border-gray-300 p-2">{paramData.MIN_VALUE || "-"}</td>
//                           <td className="border border-gray-300 p-2">{paramData.MAX_VALUE || "-"}</td>
//                           <td className="border border-gray-300 p-2">
//                             {paramData.INPUT_TYPE === "OPTION"
//                               ? paramData?.OPTIONS.find((option) => option.key === paramData?.CURRENT_VALUE.toString())
//                                   ?.value
//                               : paramData.CURRENT_VALUE}
//                           </td>
//                           <td className="border border-gray-300 p-2">{paramData.UNIT}</td>
//                           <td className="border border-gray-300 p-2 relative">
//                             {errors[groupKey]?.[paramKey] && (
//                               <div className="absolute top-[-40px] left-0 text-red-500 text-xs bg-white p-1 rounded shadow font-bold">
//                                 {errors[groupKey][paramKey]}
//                               </div>
//                             )}

//                             {paramData.INPUT_TYPE === "INPUT_FIELD" ? (
//                               <input
//                                 type="number"
//                                 className={`border p-1 w-full ${
//                                   errors[groupKey]?.[paramKey] ? "border-red-500" : ""
//                                 } text-center`}
//                                 placeholder="ENTER VALUE"
//                                 value={
//                                   updatedValues[groupKey]?.[paramKey] === undefined
//                                     ? ""
//                                     : updatedValues[groupKey]?.[paramKey] ?? ""
//                                 }
//                                 onChange={(e) => {
//                                   let inputValue = e.target.value.trim();

//                                   if (inputValue === "") {
//                                     handleInputChange(groupKey, paramKey, "", paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                     setErrors((prev) => ({
//                                       ...prev,
//                                       [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                     }));
//                                     return;
//                                   }

//                                   let numericValue = parseFloat(inputValue);

//                                   if (paramData.VALUE_TYPE === "FLOAT") {
//                                     if (!isNaN(numericValue)) {
//                                       numericValue = parseFloat(numericValue.toFixed(1));
//                                       if (numericValue >= paramData.MIN_VALUE && numericValue <= paramData.MAX_VALUE) {
//                                         handleInputChange(groupKey, paramKey, numericValue, paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                         setErrors((prev) => ({
//                                           ...prev,
//                                           [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                         }));
//                                       } else {
//                                         setErrors((prev) => ({
//                                           ...prev,
//                                           [groupKey]: {
//                                             ...(prev[groupKey] || {}),
//                                             [paramKey]: `VALUE SHOULD BE IN RANGE ${paramData?.MIN_VALUE} TO ${paramData?.MAX_VALUE}`,
//                                           },
//                                         }));
//                                       }
//                                     }
//                                   } else {
//                                     if (!isNaN(numericValue) && Number.isInteger(numericValue)) {
//                                       if (numericValue >= paramData.MIN_VALUE && numericValue <= paramData.MAX_VALUE) {
//                                         handleInputChange(groupKey, paramKey, numericValue, paramData.MIN_VALUE, paramData.MAX_VALUE);
//                                         setErrors((prev) => ({
//                                           ...prev,
//                                           [groupKey]: { ...(prev[groupKey] || {}), [paramKey]: "" },
//                                         }));
//                                       } else {
//                                         setErrors((prev) => ({
//                                           ...prev,
//                                           [groupKey]: {
//                                             ...(prev[groupKey] || {}),
//                                             [paramKey]: `VALUE SHOULD BE IN RANGE ${paramData?.MIN_VALUE} TO ${paramData?.MAX_VALUE}`,
//                                           },
//                                         }));
//                                       }
//                                     } else {
//                                       setErrors((prev) => ({
//                                         ...prev,
//                                         [groupKey]: {
//                                           ...(prev[groupKey] || {}),
//                                           [paramKey]: "INTEGER VALUES CANNOT CONTAIN DECIMALS",
//                                         },
//                                       }));
//                                     }
//                                   }
//                                 }}
//                                 step={paramData.VALUE_TYPE === "FLOAT" ? "0.1" : "1"}
//                               />
//                             ) : paramData.INPUT_TYPE === "OPTION" ? (
//                               <select
//                                 className="border p-1 w-full text-center bg-gray-50"
//                                 value={updatedValues[groupKey]?.[paramKey] ?? paramData.CURRENT_VALUE}
//                                 onChange={(e) => {
//                                   const selectedValue = Number(e.target.value);
//                                   handleInputChange(groupKey, paramKey, selectedValue, 0, 0, paramData?.INPUT_TYPE);
//                                 }}
//                               >
//                                 {paramData.OPTIONS.map((option) => (
//                                   <option key={option.key} value={option.key}>
//                                     {option.value}
//                                   </option>
//                                 ))}
//                               </select>
//                             ) : null}
//                           </td>
//                           <td className="border border-gray-300 p-2 text-center">
//                             <input
//                               type="checkbox"
//                               checked={selectedRows[groupKey]?.[paramKey] || false}
//                               disabled={
//                                 paramData?.INPUT_TYPE === "INPUT_FIELD"
//                                   ? updatedValues[groupKey]?.[paramKey] === undefined ||
//                                     updatedValues[groupKey]?.[paramKey] === null
//                                   : null
//                               }
//                               onChange={() => handleCheckboxChange(groupKey, paramKey)}
//                             />
//                           </td>
//                         </tr>
//                       );
//                     })}
//                   </tbody>
//                 </table>
//               </div>
//             ))}

//         </div>
//       </div>

//       {responseData && (
//         <SettingResponse
//           responseData={responseData}
//           setResponseData={setResponseData}
//           setRefreshState={setRefreshState}
//         />
//       )}

//       {responseLoading && (
//         <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10">
//           <div className="bg-white shadow-lg w-96 p-2 rounded">
//             <div className="flex flex-row items-center justify-between">
//               <span className="text-3xl font-bold text-blue-500">PROCESSING... </span>
//               <div>
//                 <LoadingIcon />
//               </div>
//             </div>
//           </div>
//         </div>
//       )}
//     </>
//   );
// };

// export default SelectedSettings;


