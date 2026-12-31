import React, { useState, useEffect } from "react";
import axios from "axios";
import { BASE_URL } from "../../config";
import toast from "react-hot-toast";



function Configure({ disabled, onClick, data }) {
  const [response, setResponse] = useState(null);
  const [loading, setLoading] = useState(false);
  const [loadingAction, setLoadingAction] = useState(null);
  const [machineStarted, setMachineStarted] = useState(false); // Manage button state


  useEffect(() => {
    if (data?.RUN_STOP_STATE === 1) {
      setMachineStarted(false); // Machine is running
    } else if (data?.RUN_STOP_STATE === 0) {
      setMachineStarted(true); // Machine is stopped
    }
  }, [data?.RUN_STOP_STATE]);

  const DEVICE_STATE = {
    SLAVE_ID: parseInt(data?.SLAVE_ID),
    SLAVE_NO: parseInt(data?.SLAVE_NO),
    RUN_STOP_STATUS: !machineStarted ? 0 : 1, // Toggle state
  };

  const handleStartStopClick = async () => {

    setLoading(true);
    setResponse(null);
    setLoadingAction(machineStarted ? "stopping" : "starting");


    try {
      const res = await axios.post(
        `${BASE_URL}/LIVE_DATA_DEVICE_STATE`,
        { DEVICE_STATE },
        {
          headers: {
            "Content-Type": "application/json",
          },
        }
      );

      toast.success(`${res?.data || "CONTROL OUTPUT SUCCESSFUL"}`)


    } catch (error) {
      if (error.response.status === 400) {
        setLoading(false);
        setLoadingAction(null);
      }
      toast.error(`${error.response?.data || 'CONTROL OUTPUT FAILED'}`)
    }

    setLoading(false);
    setLoadingAction(null);
  };

  return (
    <div className="flex flex-row justify-between items-center h-8 mt-2 gap-4">
      <button
        className={`w-28 p-1 rounded font-bold transform transition duration-150 text-center ml-6 ${disabled || loading
            ? "bg-gray-500 cursor-not-allowed"
            : machineStarted
              ? "bg-red-600 active:scale-95 active:bg-red-600 hover:bg-red-600"
              : "bg-green-600 active:scale-95 active:bg-green-600 hover:bg-green-600"
          } text-white`}
        disabled={disabled || loading}
        onClick={handleStartStopClick}
      >
        {loading
          ? loadingAction === "starting"
            ? "STARTING..."
            : "STOPPING..."
          : machineStarted
            ? "STOP"
            : "START"}
      </button>

      <button
        className={`w-28 p-1 rounded font-bold transform transition duration-150 text-center mr-6 ${disabled
            ? "bg-gray-500 cursor-not-allowed"
            : "bg-gray-700 active:scale-95 active:bg-gray-600 hover:bg-gray-800"
          } text-white`}
        disabled={disabled}
        onClick={onClick}
      >
        ALARM
      </button>




    </div>

  );
}

export default Configure;
