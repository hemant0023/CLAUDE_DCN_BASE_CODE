import React, { useEffect, useState } from "react";
import Button from "../components/Button";
import axios from "axios";
import { BASE_URL } from "../config";
import LoadingIcon from "../components/LoadingIcon"
import { useLocation } from "react-router-dom";
import toast from "react-hot-toast";

const ParameterTable = () => {
  const [selectedRows, setSelectedRows] = useState({});
  const [updatedValues, setUpdatedValues] = useState({});
  const [pidData, setData] = useState({})
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");
  const [responseLoading, setResponseLoading] = useState(false);
  const [refreshState, setRefreshState] = useState(false);
  const [responseData, setResponseData] = useState({})
  const [inputError, setInputError] = useState("")

  const location = useLocation();
  const queryParams = new URLSearchParams(location.search);



  const slaveId = queryParams.get("SLAVE_ID");
  const name = queryParams.get("SLAVE_NAME");
  const make = queryParams.get("SLAVE_MAKE");
  const model = queryParams.get("SLAVE_MODEL");
  const slaveno = queryParams.get("SLAVE_NO")

  const handleClose = () => {
    setResponseData(null);
    handleRefresh();
  }


  const renderResponseTable = () => {
    if (!responseData?.PID_SETTING_STATUS) {
      return null;
    }

    const responseEntries = Object.entries(responseData?.PID_SETTING_STATUS);

    return (
      <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10">
        <div className="relative bg-white shadow-lg rounded-lg p-6 mx-10 mt-8 overflow-x-auto w-[1000px]">
          {/* Close Button */}
          <div className="flex justify-end my-2">
            <Button variant="secondary" label="CLOSE" onClick={handleClose} />

          </div>

          <table className="text-center border-collapse border border-gray-400 w-full bg-white">
            <thead className="sticky top-0 bg-blue-300 z-10">
              <tr>
                <th className="border border-blue-300 px-4 py-2">PARAMETER NAME</th>
                {/* <th className="border border-blue-300 px-4 py-2 w-48">UPDATED VALUE</th> */}
                <th className="border border-blue-300 px-4 py-2">STATUS</th>
                <th className="border border-blue-300 px-4 py-2">REASON</th>
              </tr>
            </thead>
            <tbody>
              {responseEntries.map(([key, value], index) => (
                <tr key={index} className="hover:bg-gray-100">
                  <td className="border border-gray-300 px-4 py-2">{value.PARAMETER_NAME}</td>
                  {/* <td className="border border-gray-300 px-4 py-2">{value.UPDATED_VALUE}</td> */}
                  <td
                    className={`border border-gray-300 px-4 py-2 ${value.STATUS === "SUCCESSFUL"
                        ? "text-green-500 font-bold"
                        : "text-red-500 font-bold"
                      }`}
                  >
                    {value.STATUS}
                  </td>
                  <td className="border border-gray-300 px-4 py-2">{value.REASON}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    );
  };



  useEffect(() => {
    const fetchData = async () => {
      setLoading(true);
      setError("");
      try {
        const response = await axios.get(`${BASE_URL}/SAVED_PID_SETTING_DATA`, {
          params: {
            REFRESH: `${refreshState ? "TRUE" : "FALSE"}`,
            SLAVE_ID: parseInt(slaveId),
            SLAVE_NAME: name,
            SLAVE_MAKE: make,
            SLAVE_MODEL: model,
            SLAVE_NO: slaveno,
          },
        });


        console.log("setting response", response.data?.PID_SETTING);


        if (response.data?.PID_SETTING) {
          setData(response.data);
        }
        toast.success("DATA FETCHED SUCCESSFULLY");
        setRefreshState(false)
      } catch (error) {
        toast.error("FAILED TO FETCH DATA TRY AGAIN");
        setRefreshState(false)
        setError("Failed to fetch data. Please try again later.");
        console.error("Error fetching data:", error.message);
      } finally {
        setLoading(false);
        setRefreshState(false)
      }
    };

    fetchData();
  }, [refreshState]);


  const parameters = pidData?.PID_SETTING ? Object.entries(pidData.PID_SETTING) : [];



  const handleCheckboxChange = (key) => {
    setSelectedRows((prev) => ({
      ...prev,
      [key]: !prev[key],
    }));
  };

  const handleInputChange = (key, value, param, index) => {

    let parsedValue = parseFloat(value);

    console.log("value : ", value);


    if (param.VALUE_TYPE === "FLOAT") {
      const isValid = /^[0-9]{1,3}(\.[0-9]?)?$/.test(value);
      if (isValid) {

        parsedValue = value ? parseFloat(value * 10) : 0;
      } else {
        return;
      }
    }

    if (param.VALUE_TYPE === "INTEGER") {
      const isValid = /^[0-9]{1,4}$/.test(value);
      if (isValid) {
        parsedValue = value ? parseInt(value) : 0;
      } else {
        return;
      }
    }


    if (param.INPUT_TYPE === "OPTION") {


      // const ans = param?.OPTIONS[value]?.key;
      const ans = param?.OPTIONS.find((option) => (option.key === value))

      setUpdatedValues((prev) => ({
        ...prev,
        [key]: ans.key,
      }));

      console.log("answer : ", ans.key);

      return



    }
    setUpdatedValues((prev) => ({
      ...prev,
      [key]: parsedValue,
    }));
  };


  const handleRefresh = async () => {
    setRefreshState((prev) => !prev)

    setSelectedRows({})
  };


  useEffect(() => {

  }, [handleRefresh])


  const handleSubmit = async () => {
    setResponseLoading(true);



    const result = {
      PID_SETTING: {
        PARAMETER_COUNT: Object.values(selectedRows).length,
        SLAVE_ID: parseInt(slaveId),
        SLAVE_NO: parseInt(slaveno),
        SLAVE_NAME: name,
        SLAVE_MAKE: make,
        SLAVE_MODEL: model
      },
    };

    Object.keys(selectedRows).forEach((key) => {

      if (selectedRows[key]) {
        const param = pidData.PID_SETTING[key];

        result.PID_SETTING[key] = {

          PARAMETER_NAME: param.PARAMETER_NAME,
          MIN_VALUE: param.MIN_VALUE || 0,
          MAX_VALUE: param.MAX_VALUE || 4,
          CURRENT_VALUE: parseFloat(param.CURRENT_VALUE),
          // UPDATED_VALUE: parseFloat(updatedValues[key]) || parseFloat(param.DEFAULT_VALUE)
          UPDATED_VALUE: updatedValues[key] !== undefined ? parseFloat(updatedValues[key]) : parseFloat(param.DEFAULT_VALUE)

        };
      }
    });


    console.log("result : ", result);


    try {
      const response = await axios.put(`${BASE_URL}/SAVED_PID_SETTING_DATA`, result);
      setResponseData(response?.data)
      setSelectedRows({})
    } catch (error) {
      toast.error("FAILED TO CONFIGURE PARAMETER", {
        // id:toastId,
        duration: 2000
      })
      setResponseLoading(false)
    } finally {
      setResponseLoading(false)
    }

  };

  return (
    <>
      {
        loading ? <div className="flex justify-center mt-10"><LoadingIcon /></div>
          : error ? (
            <div className="text-red-500 text-center mt-10 font-bold">{"FAILED TO GET SETTINGS TRY AGAIN"}</div>
          ) :
            (
              <>
                <div className="flex justify-between mt-4 mx-10">
                  <div className="flex justify-around gap-4 items-center rounded p-2">
                    <div><span className="text-xl font-bold">SLAVE ID : </span><span className="text-lg text-orange-500 font-bold">{slaveId}</span></div>
                    <div><span className="text-xl font-bold">DEVICE NAME : </span><span className="text-lg text-orange-500 font-bold">{name}</span></div>
                  </div>
                  <div>
                    <div className="text-xl text-orange-500 font-bold mr-10">{make} ({model})</div>

                  </div>
                  <div className="flex flex-row gap-4">
                    <div><Button label="REFRESH" variant="secondary" onClick={handleRefresh} /></div>

                    <div>
                      <Button label={responseLoading ? "SUBMITTING..." : "SUBMIT"} variant="primary" onClick={handleSubmit}
                        disabled={Object.keys(selectedRows).length === 0 ? true : false}
                        className={`${"active:shadow-inner transition-all duration-200 ease-in-out transform active:scale-95"} ${Object.keys(selectedRows).length === 0 ? "opacity-50 cursor-not-allowed" : ""}`}
                      />
                    </div>
                  </div>
                </div>
                <div className="overflow-x-auto mx-10 mt-4 max-h-[700px] overflow-y-auto">
                  {inputError && <div className="flex justify-center">{inputError}</div>}
                  <table className="text-center border-collapse border border-gray-400 w-full">
                    {/* <thead >
         */}
                    <thead className=" top-0 bg-orange-200 z-10">
                      <tr>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-60">
                          PARAMETER NAME
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-48">
                          CURRENT VALUE
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-48">
                          SET
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-48">
                          MIN VALUE
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-48">
                          MAX VALUE
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-48">
                          UNIT
                        </th>
                        <th className="border border-orange-200 px-4 py-2 bg-orange-200 w-16">
                          ACTION
                        </th>
                      </tr>
                    </thead>
                    <tbody>
                      {parameters.map(([key, param], index) => (
                        <tr
                          key={index}
                        // className={`hover:bg-gray-100 ${
                        //   selectedRows[key] ? "bg-blue-50" : ""
                        // }`}
                        >
                          <td className="border border-gray-300 px-4 py-2">
                            {param.PARAMETER_NAME}
                          </td>
                          {/* <td className="border border-gray-300 px-4 py-2">
        {param.INPUT_TYPE === "INPUT_FIELD"
          ? param?.CURRENT_VALUE
          : param?.OPTIONS[param?.CURRENT_VALUE]?.value|| "INVALID"} 
      </td> */}
                          <td className="border border-gray-300 px-4 py-2">
                            {param.INPUT_TYPE === "INPUT_FIELD"
                              ? param?.CURRENT_VALUE
                              : param?.INPUT_TYPE === "OPTION" ? param?.OPTIONS.find((option) => option.key === String(param?.CURRENT_VALUE))?.value : ""}
                          </td>

                          <td className="border border-gray-300 px-4 py-2">
                            {param.INPUT_TYPE === "INPUT_FIELD" ? (
                              <input
                                type="text"
                                className="border rounded p-1 w-full text-center"
                                defaultValue={0}
                                onInput={(e) => {
                                  if (param?.VALUE_TYPE === "FLOAT") {
                                    const value = e.target.value;
                                    const isValid = /^[0-9]{1,3}(\.[0-9]?)?$/.test(value);

                                    if (isValid) {
                                      e.target.value = value; // Update value if valid
                                      handleInputChange(key, value, param, index); // Call the handler
                                    } else {
                                      e.target.value = value.slice(0, -1); // Prevent invalid input
                                    }
                                  }

                                  if (param?.VALUE_TYPE === "INTEGER") {
                                    const value = e.target.value;
                                    const isValid = /^[0-9]{1,4}$/.test(value);

                                    if (isValid) {

                                      e.target.value = value;

                                      handleInputChange(key, value, param, index);
                                    } else {
                                      e.target.value = value.slice(0, -1);
                                    }
                                  }

                                }}
                              />
                            ) : param.INPUT_TYPE === "OPTION" ? (

                              <select
                                className="border rounded p-1 w-full text-center bg-white focus:outline-none focus:ring-2 focus:ring-orange-300 focus:border-orange-500"
                                defaultValue={param.DEFAULT_VALUE.toString()}
                                onChange={(e) => handleInputChange(key, e.target.value, param, index)}
                              >

                                {param.OPTIONS.map((option) => (
                                  <option key={option.key} value={option.key}>
                                    {option.value}
                                  </option>
                                ))}
                              </select>
                            ) : (
                              param.DEFAULT_VALUE
                            )}
                          </td>

                          <td className="border border-gray-300 px-4 py-2">
                            {param.MIN_VALUE || "N/A"}
                          </td>
                          <td className="border border-gray-300 px-4 py-2">
                            {param.MAX_VALUE || "N/A"}
                          </td>
                          <td className="border border-gray-300 px-4 py-2">
                            {param.UNIT}
                          </td>
                          <td className="border border-gray-300 px-4 py-2">
                            <input
                              type="checkbox"
                              onChange={() => handleCheckboxChange(key)}
                            />
                          </td>
                        </tr>
                      ))}
                    </tbody>
                  </table>
                </div>
              </>

            )
      }
      {
        responseLoading && (
          <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10 ">
            <div className="bg-white shadow-lg w-96 p-2 rounded">
              <div className=" flex flex-row items-center justify-between"><span className="text-3xl font-bold text-blue-500">PROCESSING... </span> <div><LoadingIcon /></div></div>

            </div>
          </div>
        )
      }
      {
        responseData && (
          <>
            {renderResponseTable()}

          </>
        )
      }
    </>
  );
};

export default ParameterTable;
