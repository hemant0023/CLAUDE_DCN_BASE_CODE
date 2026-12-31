import React, { useEffect, useState } from "react";
import { useLocation, useNavigate } from "react-router-dom";
import Button from "./Button";
import toast from "react-hot-toast";
import { setOriginalSettings, updateAddress } from "../slice/settingSlice";
import { useDispatch, useSelector } from "react-redux";
import LoadingIcon from "./LoadingIcon"
import SettingResponse from "./SettingResponse";
import { getDeviceSettings, updateDeviceSettings, postDeviceSettings } from "../services/deviceService";
const Groupings = () => {
    const [settings, setSettings] = useState({});
    const [updatedValues, setUpdatedValues] = useState({});
    const [selectedRows, setSelectedRows] = useState({});
    const [responseLoading, setResponseLoading] = useState(false);
    const [errors, setErrors] = useState({});
    const [selectOption, setSelectOption] = useState("");
    const location = useLocation();
    const rawData = location.state;
    const dispatch = useDispatch();
    const originalSettings = useSelector((state) => state.settings.originalSettings);
    const address = useSelector((state) => state.settings.address)
    const [finalAddress, setFinalAddress] = useState([]);
    const [loading, setLoading] = useState(false);
    const [error, setError] = useState(null);
    const [decimalPointInteger, setdecimalPointInteger] = useState(null);
    const navigate = useNavigate()
    const [responseData, setresponseData] = useState({});
    const [refreshState, setRefreshstate] = useState(false);

    useEffect(() => {
        loadSettingData("FALSE");
    }, []);

    useEffect(() => {
        loadSettingData("FALSE");
    }, [refreshState]);


    useEffect(() => {
        if (Object.keys(errors).length > 0) {
            const timer = setTimeout(() => {
                setErrors({});
            }, 3000);
            return () => clearTimeout(timer);
        }
    }, [errors]);
    const loadSettingData = async (REFRESHSTATE) => {
        setLoading(true);
        try {
            const data = await getDeviceSettings(REFRESHSTATE, rawData, "GET");
            console.log("Loaded settings from API:", data);

            const formattedSettings = {};

            Object.entries(data.PID_SETTING).forEach(([key, value]) => {
                if (key !== "D_P_I" && typeof value === 'object') {
                    formattedSettings[key] = {
                        GROUP_NAME: value.G_N || key,
                        ...Object.entries(value).reduce((acc, [paramKey, paramValue]) => {
                            if (paramKey !== "G_N" && typeof paramValue === 'object') {
                                acc[paramKey] = {
                                    PARAMETER_NAME: paramValue.P_N,
                                    MIN_VALUE: paramValue.MIN_V,
                                    MAX_VALUE: paramValue.MAX_V,
                                    CURRENT_VALUE: paramValue.C_V,
                                    UNIT: paramValue.U,
                                    INPUT_TYPE: paramValue.I_T,
                                    VALUE_TYPE: paramValue.V_T,
                                    OPTIONS: paramValue.OP || [],
                                    // OPTIONS:paraValue.OP((item)=>)
                                    MAPPING_POSITION: paramValue.M_P
                                };
                            }
                            return acc;
                        }, {})
                    };
                }
            });

            setSettings(formattedSettings);
            setdecimalPointInteger(data.PID_SETTING.D_P_I);
            dispatch(setOriginalSettings(data || {}));
        } catch (error) {
            setError("FAILED TO LOAD SETTINGS FROM API");
            console.error("Error loading settings from API:", error);
        } finally {
            setLoading(false);
        }
    };

    const handleRefreshClick = async () => {
        loadSettingData("TRUE");
        window.location.reload();

    }

    // const handleInputChange = (group, key, value, MIN_VALUE, MAX_VALUE, INPUT_TYPE, VALUE_TYPE) => {
    //     if (value === "" ) {
    //         setUpdatedValues((prev) => ({
    //             ...prev,
    //             [group]: {
    //                 ...(prev[group] || {}),
    //                 [key]: "",
    //             },
    //         }));
    //         setErrors((prev) => ({
    //             ...prev,
    //             [group]: { ...(prev[group] || {}), [key]: "" },
    //         }));
    //         return;
    //     }

    //     if (INPUT_TYPE === "OPTION") {
    //         const numericValue = Number(value);
    //         setUpdatedValues((prev) => ({
    //             ...prev,
    //             [group]: {
    //                 ...(prev[group] || {}),
    //                 [key]: numericValue,
    //             },
    //         }));
    //         return;
    //     }

    //     let numericValue = Number(value);
    //     let errorMessage = "";
    //     if (VALUE_TYPE === "INTEGER") {
    //         if (!Number.isInteger(numericValue)) {
    //             errorMessage = "Decimal not allowed";
    //         }
    //     }

    //     else if (VALUE_TYPE === "FLOAT" && decimalPointInteger) {
    //         if (decimalPointInteger === 10) {
    //             // Allow only one decimal place
    //             const decimalRegex = /^\d*\.?\d{0,1}$/;
    //             if (!decimalRegex.test(value)) {
    //                 errorMessage = "Only one decimal place allowed";
    //             } else {
    //                 numericValue = parseFloat(numericValue.toFixed(1));
    //             }
    //         } else if (decimalPointInteger === 1) {
    //             // No decimals allowed (as per previous requirement)
    //             if (!Number.isInteger(numericValue)) {
    //                 errorMessage = "Decimal points not allowed";
    //             }
    //         }
    //     }

    //     if (!errorMessage && !isNaN(numericValue) && numericValue >= MIN_VALUE && numericValue <= MAX_VALUE) {
    //         setUpdatedValues((prev) => ({
    //             ...prev,
    //             [group]: {
    //                 ...(prev[group] || {}),
    //                 [key]: numericValue,
    //             },
    //         }));
    //         setErrors((prev) => ({
    //             ...prev,
    //             [group]: { ...(prev[group] || {}), [key]: "" },
    //         }));
    //     } else {
    //         setErrors((prev) => ({
    //             ...prev,
    //             [group]: { 
    //                 ...(prev[group] || {}), 
    //                 [key]: errorMessage || "Input not in range" 
    //             },
    //         }));
    //     }
    // };

    const handleInputChange = (group, key, value, MIN_VALUE, MAX_VALUE, INPUT_TYPE, VALUE_TYPE) => {
        if (value === "") {
            setUpdatedValues((prev) => {
                const newValues = { ...prev };
                if (newValues[group] && newValues[group][key] !== undefined) {
                    delete newValues[group][key]; // Remove the key if it exists
                    if (Object.keys(newValues[group]).length === 0) {
                        delete newValues[group]; // Clean up empty group
                    }
                }
                return newValues;
            });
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
            if (!Number.isInteger(numericValue)) {
                errorMessage = "Decimal not allowed";
            }
        } else if (VALUE_TYPE === "FLOAT" && decimalPointInteger) {
            if (decimalPointInteger === 10) {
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
                    [key]: errorMessage || "Input not in range",
                },
            }));
        }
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

    //   const handleSubmit = async () => {
    //         const selectedData = {};
    //         setResponseLoading(true)

    //         console.log("hello dishant --- ",finalAddress);

    //         if (selectOption === "SELECTED_PARAMETER") {
    //             const newFinalAddress = Object.values(originalSettings.PID_SETTING).reduce((acc, group) => {
    //                 Object.entries(group).forEach(([key, value]) => {
    //                     if (address.includes(key) && value.MAPPING_POSITION !== undefined) {
    //                         acc.push(value.MAPPING_POSITION);
    //                     }
    //                 });
    //                 return acc;
    //             }, []);

    //             const data = {
    //                 PID_SETTING: {
    //                     MODE: "SELECTED_PARAMETER",
    //                     MAPPING_POSITION: newFinalAddress,
    //                     POSITION_COUNT: newFinalAddress.length
    //                 }
    //             };

    //              try {
    //                 const response = await axios.post(`/POST_SAVED_DEVICE_SETTING_DATA?REFRESH=FALSE&SLAVE_ID=${rawData?.SLAVE_ID}&SLAVE_NAME=${rawData?.SLAVE_NAME}&SLAVE_MAKE=${rawData?.SLAVE_MAKE}&SLAVE_MODEL=${rawData?.SLAVE_MODEL}&SLAVE_NO=${rawData?.SLAVE_NO}&MODE=SELECTED_PARAMETER`,data);
    //                 console.log("selected parameter : ",response);
    //                 toast.success("SELECTED PARAMETER SAVED",{
    //                     duration:1500
    //                 })
    //                 setFinalAddress([])
    //                 setSelectedRows({})
    //                 setSelectOption("")

    //             } catch (error) {
    //                 toast.error("FAILED SAVING SELECTED PARAMETER",{
    //                     duration:1000
    //                 })

    //             } finally {
    //                 setLoading(false)
    //                 dispatch(updateAddress())
    //                 setResponseLoading(false)
    //             }
    //         }
    //         else {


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

    //                         selectedData[paramKey] = {
    //                             PARAMETER_NAME: originalData.PARAMETER_NAME,
    //                             CURRENT_VALUE: originalData.CURRENT_VALUE,
    //                             MAX_VALUE: originalData?.MAX_VALUE || "-",
    //                             MIN_VALUE: originalData?.MIN_VALUE || "-",
    //                             CURRENT_VALUE_POSITION: originalData.CURRENT_VALUE_POSITION,
    //                             UPDATED_VALUE: originalData.INPUT_TYPE === "OPTION"
    //                                 ? (finalUpdatedValue !== undefined 
    //                                     ? finalUpdatedValue 
    //                                     : Number(originalData.CURRENT_VALUE))
    //                                 : (finalUpdatedValue !== undefined 
    //                                     ? (originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
    //                                         ? Number(finalUpdatedValue) * 10
    //                                         : Number(finalUpdatedValue))
    //                                     : (originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
    //                                         ? Number(originalData.CURRENT_VALUE) * 10
    //                                         : Number(originalData.CURRENT_VALUE))
    //                                 ),
    //                         };
    //                     }
    //                 });
    //             });

    //             selectedData["SETTING_MODE"] = selectOption
    //             selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce((sum, group) => {
    //                 const checkedParams = Object.entries(selectedRows[group])
    //                     .filter(([_, isChecked]) => isChecked) // Only keep entries where value is true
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

    //             console.log("finalDataToSent-Groupings : ", finalDataToSent);


    //             try {
    //                 const response = await axios.put(`/UPDATED_DEVICE_SETTING_DATA?SLAVE_ID=${rawData?.SLAVE_ID}&SLAVE_NAME=${rawData?.SLAVE_NAME}&SLAVE_MAKE=${rawData?.SLAVE_MAKE}&SLAVE_MODEL=${rawData?.SLAVE_MODEL}&SLAVE_NO=${rawData?.SLAVE_NO}`,finalDataToSent);
    //                 console.log("updated setting : ", response?.data);
    //                 setresponseData(response?.data)

    //                 toast.success(`${"UPDATED SETTING PARAMETER"}`,{
    //                     duration:1500,
    //                 });
    //                 setSelectedRows({})
    //                 setSelectOption("")

    //             } catch (error) {
    //                 toast.error(`${error?.response?.data || "FAILED UPDATING PARAMETER"}`,{
    //                     duration:1500
    //                 }) 
    //             } finally{
    //                 setResponseLoading(false)

    //             }
    //         }


    //     };




    const handleSubmit = async () => {
        const selectedData = {};
        setResponseLoading(true);

        // Validation for "UPDATED_PAREMETER" mode
        if (selectOption === "UPDATED_PAREMETER") {
            let hasErrors = false;
            const newErrors = {};

            Object.entries(selectedRows).forEach(([group, params]) => {
                Object.entries(params).forEach(([paramKey, isChecked]) => {
                    if (isChecked) {
                        const updatedValue = updatedValues[group]?.[paramKey];
                        const paramData = settings[group][paramKey];

                        // Check if the input is empty or undefined for INPUT_FIELD type
                        if (
                            paramData.INPUT_TYPE === "INPUT_FIELD" &&
                            (updatedValue === undefined || updatedValue === "")
                        ) {
                            hasErrors = true;
                            newErrors[group] = {
                                ...(newErrors[group] || {}),
                                [paramKey]: "VALUE IS REQUIRED",
                            };
                        }
                    }
                });
            });

            if (hasErrors) {
                setErrors(newErrors);
                setResponseLoading(false);
                return; // Prevent submission
            }
        }

        if (selectOption === "SELECTED_PARAMETER") {
            const newFinalAddress = Object.values(originalSettings.PID_SETTING)
                .reduce((acc, group) => {
                    if (typeof group === 'object' && group !== null && !Array.isArray(group)) {
                        Object.entries(group).forEach(([key, value]) => {
                            if (address.includes(key) && value.M_P !== undefined) {
                                acc.push(value.M_P);
                            }
                        });
                    }
                    return acc;
                }, []);

            const data = {
                PID_SETTING: {
                    MODE: "SELECTED_PARAMETER",
                    MAPPING_POSITION: newFinalAddress,
                    POSITION_COUNT: newFinalAddress.length,
                },
            };

            try {
                const responseData = await postDeviceSettings(rawData, data, "SELECTED_PARAMETER");
                console.log("selected parameter : ", responseData);
                toast.success("SELECTED PARAMETER SAVED", {
                    duration: 1500,
                });
                setFinalAddress([]);
                setSelectedRows({});
                setSelectOption("");
            } catch (error) {
                toast.error("FAILED SAVING SELECTED PARAMETER", {
                    duration: 1000,
                });
            } finally {
                setLoading(false);
                dispatch(updateAddress());
                setResponseLoading(false);
            }
        } else {
            Object.entries(selectedRows).forEach(([group, params]) => {
                Object.entries(params).forEach(([paramKey, isChecked]) => {
                    if (isChecked) {
                        const originalData = settings[group][paramKey];
                        const updatedValue = updatedValues[group]?.[paramKey];

                        let finalUpdatedValue = updatedValue;
                        if (originalData.INPUT_TYPE === "OPTION" && updatedValue !== undefined) {
                            const selectedOption = originalData.OPTIONS.find(
                                (opt) => opt.value === updatedValue || opt.key === updatedValue
                            );
                            finalUpdatedValue = selectedOption ? selectedOption.key : updatedValue;
                        }

                        selectedData[paramKey] = {
                            PARAMETER_NAME: originalData.PARAMETER_NAME,
                            CURRENT_VALUE: originalData.CURRENT_VALUE,
                            MAX_VALUE: originalData.MAX_VALUE || "-",
                            MIN_VALUE: originalData.MIN_VALUE || "-",
                            CURRENT_VALUE_POSITION: originalData.MAPPING_POSITION,
                            UPDATED_VALUE: originalData.INPUT_TYPE === "OPTION"
                                ? finalUpdatedValue !== undefined
                                    ? finalUpdatedValue
                                    : Number(originalData.CURRENT_VALUE)
                                : finalUpdatedValue !== undefined && finalUpdatedValue !== ""
                                    ? originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
                                        ? Number(finalUpdatedValue) * 10
                                        : Number(finalUpdatedValue)
                                    : originalData.VALUE_TYPE === "FLOAT" && decimalPointInteger === 10
                                        ? Number(originalData.CURRENT_VALUE) * 10
                                        : Number(originalData.CURRENT_VALUE),
                        };
                    }
                });
            });

            selectedData["SETTING_MODE"] = selectOption;
            selectedData["PARAMETER_COUNT"] = Object.keys(selectedRows).reduce(
                (sum, group) => {
                    const checkedParams = Object.entries(selectedRows[group]).filter(
                        ([_, isChecked]) => isChecked
                    ).length;
                    return sum + checkedParams;
                },
                0
            );
            selectedData["SLAVE_ID"] = rawData?.SLAVE_ID;
            selectedData["SLAVE_NO"] = rawData?.SLAVE_NO;
            selectedData["SLAVE_NAME"] = rawData?.SLAVE_NAME;
            selectedData["SLAVE_MAKE"] = rawData?.SLAVE_MAKE;
            selectedData["SLAVE_MODEL"] = rawData?.SLAVE_MODEL;

            const finalDataToSent = {
                PID_SETTING: selectedData,
            };

            console.log("finalDataToSent-Groupings : ", finalDataToSent);

            try {
                const data = await updateDeviceSettings(rawData, finalDataToSent);
                console.log("updated setting : ", data);
                setresponseData(data)

                toast.success(`${"UPDATED SETTING PARAMETER"}`, {
                    duration: 1500,
                });
                setSelectedRows({})
                setSelectOption("")

            } catch (error) {
                toast.error(`${error || "FAILED UPDATING PARAMETER"}`, {
                    duration: 1500
                })
            } finally {
                setResponseLoading(false)

            }
        }
    };

    // Render component with settings from JSON file
    return (
        <>
            <div className="flex font-bold text-xl justify-center mt-4 text-blue-500">DEVICE SETTINGS</div>
            <div className="p-4">

                <div className="flex justify-between xl:mx-10 2xl:mx-40 items-center gap-4 items-center rounded p-2">
                    <div className="flex flex-row gap-10 border-2 p-2 shadow rounded">
                        <div><span className="xl:text-sm 2xl:text-lg font-bold">SLAVE ID : </span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_ID}</span></div>
                        <div><span className="xl:text-sm 2xl:text-lg font-bold">DEVICE NAME : </span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_NAME}</span></div>
                    </div>
                    <div><span className="xl:text-sm 2xl:text-lg font-bold"></span><span className="xl:text-sm 2xl:text-lg text-orange-500 font-bold">{rawData?.SLAVE_MAKE}({rawData?.SLAVE_MODEL})</span></div>

                    <div className="flex flex-row items-center gap-4">
                        <span className="text-lg font-semibold">MODE</span>
                        <select
                            value={selectOption}
                            className="rounded p-1 font-semibold xl:text-sm 2xl:text-lg"
                            onChange={(e) => {
                                setSelectOption(e.target.value)
                            }}
                        >
                            <option disabled={true} value="">CHOOSE MODE</option>
                            <option value={"UPDATED_PAREMETER"}>UPDATE SETTING </option>
                            <option value={"SELECTED_PARAMETER"}>SELECT PARAMETER</option>
                        </select>
                        <Button label="REFRESH" variant="secondary" onClick={handleRefreshClick} />
                        <Button
                            onClick={handleSubmit}
                            disabled={!selectOption || Object.values(selectedRows).every(params => Object.values(params).every(isChecked => !isChecked))}
                            className="bg-blue-500 text-white rounded"
                            label="SUBMIT"
                        />

                    </div>
                </div>

                <div className="flex xl:mx-10 2xl:mx-40 my-2">
                    <Button variant="secondary" label="BACK" onClick={() => {
                        navigate("/DeviceConfiguration")
                    }} />

                </div>
                {
                    loading ? <div className="flex justify-center items-center mt-10"><LoadingIcon /></div>
                        : error ? <div className="flex justify-center items-center text-red-500 font-bold mt-10">{error}</div> :
                            Object.entries(settings).filter(([groupKey]) => groupKey !== "D_P_I").map(([groupKey, groupData]) => (
                                <div key={groupKey} className="mb-8 p-10 shadow-lg rounded-xl xl:mx-10 2xl:mx-40">
                                    <h2 className="text-xl font-semibold mb-4">{groupData.GROUP_NAME}</h2>
                                    <table className="w-full border-collapse border border-gray-300 text-center">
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
                                            {Object.entries(groupData).filter(([key]) => key !== "GROUP_NAME").map(([paramKey, paramData]) => {
                                                if (typeof paramData !== "object" || !paramData.PARAMETER_NAME) return null;

                                                // Get the appropriate option value for display
                                                const currentDisplayValue = paramData.INPUT_TYPE === "OPTION"
                                                    ? (paramData.OPTIONS.find(option => option.key === paramData.CURRENT_VALUE))?.value || paramData.CURRENT_VALUE
                                                    : paramData.CURRENT_VALUE;

                                                return (
                                                    <tr key={paramKey} className="border border-gray-300">
                                                        <td className="border border-gray-300 p-2">{paramData.PARAMETER_NAME}</td>
                                                        <td className="border border-gray-300 p-2">{paramData.MIN_VALUE || "-"}</td>
                                                        <td className="border border-gray-300 p-2">{paramData.MAX_VALUE || "-"}</td>
                                                        <td className="border border-gray-300 p-2">{currentDisplayValue}</td>
                                                        <td className="border border-gray-300 p-2">{paramData.UNIT}</td>
                                                        <td className="border border-gray-300 p-2 relative">
                                                            {errors[groupKey]?.[paramKey] && (
                                                                <div className="absolute top-[-20px] left-0 text-red-500 text-xs bg-white p-1 rounded shadow font-bold">
                                                                    {errors[groupKey][paramKey]}
                                                                </div>
                                                            )}

                                                            {paramData.INPUT_TYPE === "INPUT_FIELD" ? (
                                                                <input
                                                                    type="number"
                                                                    className={`border p-1 w-full ${errors[groupKey]?.[paramKey] ? "border-red-500" : ""
                                                                        } text-center`}
                                                                    placeholder="ENTER VALUE"
                                                                    value={updatedValues[groupKey]?.[paramKey] === undefined ? "" : updatedValues[groupKey]?.[paramKey]}
                                                                    onChange={(e) => {
                                                                        let inputValue = e.target.value.trim();
                                                                        handleInputChange(
                                                                            groupKey,
                                                                            paramKey,
                                                                            inputValue,
                                                                            paramData.MIN_VALUE,
                                                                            paramData.MAX_VALUE,
                                                                            paramData.INPUT_TYPE,
                                                                            paramData.VALUE_TYPE
                                                                        );
                                                                    }}
                                                                    step={paramData.VALUE_TYPE === "INTEGER" ? "1" :
                                                                        (paramData.VALUE_TYPE === "FLOAT" && (decimalPointInteger === 1 || decimalPointInteger === 10) ? "1" : "0.1")}
                                                                />
                                                            ) : paramData.INPUT_TYPE === "OPTION" ? (
                                                                <select
                                                                    className="border p-1 w-full text-center bg-gray-50"
                                                                    defaultValue={paramData.CURRENT_VALUE}
                                                                    onChange={(e) =>
                                                                        handleInputChange(groupKey, paramKey, e.target.value, 0, 0, paramData.INPUT_TYPE)
                                                                    }
                                                                >
                                                                    {paramData.OPTIONS.map((option) => (
                                                                        <option key={option.k} value={option.v}>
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
            {
                responseData && Object.keys(responseData).length > 0 && (
                    <SettingResponse responseData={responseData} setresponseData={setresponseData} setRefreshstate={setRefreshstate} />
                )
            }
            {
                responseLoading && (
                    <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10">
                        <div className="bg-white shadow-lg w-96 p-2 rounded">
                            <div className="flex flex-row items-center justify-between">
                                <span className="text-3xl font-bold text-blue-500">PROCESSING... </span>
                                <div><LoadingIcon /></div>
                            </div>
                        </div>
                    </div>
                )
            }
        </>
    );
};

export default Groupings;