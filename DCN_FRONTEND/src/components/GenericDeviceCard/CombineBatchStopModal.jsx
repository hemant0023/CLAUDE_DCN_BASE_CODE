import React, { useState } from "react";
import axios from "axios";
import { BASE_URL } from "../../config";
import { Button, Input, Select } from "../ui";
import { useLiveStatusContext } from "../../context/LiveStatusContext";
import { X, AlertTriangle } from "lucide-react";
import Portal from "../ui/Portal";

const CombineBatchStopModal = ({ selectedSlaves, DCN_NAME, onClose }) => {
  const firstState = selectedSlaves[0]?.DEVICE_BATCH_STATE;

  const [password, setPassword] = useState("");
  const [action, setAction] = useState("STOP");
  const [error, setError] = useState("");
  const [isSubmitting, setIsSubmitting] = useState(false);
  const { setsvResponse, setResponseData, setSelectedSlaves } = useLiveStatusContext();

  const getOptions = () => {
    if (firstState === "PAUSE") {
      return [
        { label: "END BATCH", value: "STOP" },
        { label: "RESUME BATCH", value: "RESUME" }
      ];
    }
    return [
      { label: "END BATCH", value: "STOP" },
      { label: "PAUSE BATCH", value: "PAUSE" }
    ];
  };

  const getISTDateTime = () => {
    const now = new Date();
    const istOffset = 5.5 * 60 * 60 * 1000;
    const istTime = new Date(now.getTime() + istOffset);

    const date = `${istTime.getUTCDate()} ${istTime.toLocaleString("en-US", {
      month: "short",
      timeZone: "UTC",
    })} ${istTime.getUTCFullYear()}`;

    const hours = istTime.getUTCHours();
    const minutes = istTime.getUTCMinutes();
    const formattedTime = `${hours % 12 || 12}:${minutes.toString().padStart(2, "0")} ${hours >= 12 ? "PM" : "AM"}`;
    return { date, time: formattedTime };
  };

  const handleSubmit = async () => {
    if (!password) {
      setError("Password is required to stop batch");
      return;
    }

    setIsSubmitting(true);
    const { date, time } = getISTDateTime();
    const authHeader = "Basic " + btoa(`user:${password}`);

    const getPayloadStartTime = () => {
      const now = new Date();
      const tzOffset = now.getTimezoneOffset() * 60000;
      const localISO = new Date(now.getTime() - tzOffset).toISOString();
      const d = localISO.slice(0, 10);
      const t = localISO.slice(11, 19);
      const shortYear = d.split('-').map((v, i) => v).join('-');
      return `${shortYear}T${t}`;
    };
    
    const stopTime = getPayloadStartTime();

    const payloadData = {
      SLAVE_COUNT: selectedSlaves.length,
    };
    
    selectedSlaves.forEach((slave, index) => {
      const slaveKey = `SLAVE_${index + 1}`;
      payloadData[slaveKey] = {
        SLAVE_NO: parseInt(slave?.SLAVE_NO || 1),
        SLAVE_ID: parseInt(slave?.SLAVE_ID || 1),
        SLAVE_MAKE: slave?.SLAVE_MAKE || "NA",
        SLAVE_MODEL: slave?.SLAVE_MODEL || "NA",
        LOCAL_DATE: date,
        LOCAL_TIME: time,
        SLAVE_BATCH_ID: slave?.DEVICE_BATCH_ID || "",
        PRODUCT_NAME: slave?.PRODUCT_NAME || "",
        PRODUCT_CODE: "1234",
        REPORT_SCAN_RATE: parseInt(slave?.REPORT_SCAN_RATE || 15),
        BATCH_START_TIME: slave?.BATCH_START_TIME || stopTime,
        BATCH_STOP_TIME: stopTime,
        BATCH_ACTION: action,
        SV_PASSWORD: authHeader,
      };
    });

    const payload = { [DCN_NAME]: payloadData };
    console.log("Combine Stop Batch Payload:", payload);

    try {
      const res = await axios.post(`${BASE_URL}/BATCH_CONFIGURATION`, payload);
      setResponseData(res?.data || `BATCH ${action} SUCCESSFUL`);
      setsvResponse(true);
      setSelectedSlaves([]);
      onClose();
    } catch (err) {
      console.error("Error in CombineBatchStopModal handleSubmit:", err);
      setResponseData(err?.response?.data?.RESPOND_STATUS || `FAILED TO ${action} BATCH`);
      setsvResponse(true);
      setSelectedSlaves([]);
      onClose();
    } finally {
      setIsSubmitting(false);
    }
  };

  return (
    <Portal>
      <div className="fixed inset-0 flex justify-center items-center bg-black/60 backdrop-blur-sm z-[9999] p-4 text-industrial-900">
        <div className="bg-white rounded-2xl shadow-2xl w-full max-w-sm border border-industrial-100 overflow-hidden animate-in fade-in zoom-in duration-200">
          {/* Header */}
          <div className={`${action === 'STOP' ? 'bg-red-50 border-red-100' : 'bg-orange-50 border-orange-100'} px-6 py-4 border-b flex justify-between items-center transition-colors duration-300`}>
            <div className="flex items-center gap-2">
              {/* <AlertTriangle className={action === 'STOP' ? 'text-red-500' : 'text-orange-500'} size={20} /> */}
              <h2 className={`text-lg font-bold ${action === 'STOP' ? 'text-red-900' : 'text-orange-900'} tracking-tight uppercase`}>
                {/* {action === 'STOP' ? 'END' : action} ALL BATCHES */}
                CONFIGURE BATCHES
              </h2>
            </div>
            <button
              onClick={onClose}
              className={`p-1.5 rounded-lg transition-colors ${action === 'STOP' ? 'hover:bg-red-100/50 text-red-400 hover:text-red-900' : 'hover:bg-orange-100/50 text-orange-400 hover:text-orange-900'}`}
            >
              <X size={20} />
            </button>
          </div>

          <div className="p-6 space-y-4">
            {/* Current Batch Info */}
            <div className="bg-industrial-50 rounded-xl p-4 border border-industrial-100 space-y-3">
              <div className="flex justify-between items-center">
                <span className="text-[10px] text-industrial-500 font-bold uppercase tracking-widest">Selected Devices</span>
                <span className="text-xs font-black text-industrial-900">{selectedSlaves.length} Device(s)</span>
              </div>
              <div className="h-px bg-industrial-200" />
              <p className="text-[10px] text-center text-industrial-400 font-medium italic">
                {action === 'STOP' ? 'Execution will be terminated and logged for all specified devices.' : 'Execution will be temporarily suspended for all specified devices.'}
              </p>
            </div>

            <Select
              label="Batch Control Action"
              options={getOptions()}
              value={action}
              onChange={(e) => setAction(e.target.value)}
            />

            <Input
              label="Authorization Password"
              type="password"
              placeholder="Enter password"
              value={password}
              onChange={(e) => {
                setPassword(e.target.value);
                setError("");
              }}
              error={error}
            />
          </div>

          <div className="p-6 bg-industrial-50/50 border-t border-industrial-100 flex gap-3">
            <Button
              label="CANCEL"
              variant="secondary"
              className="flex-1 !py-2.5"
              onClick={onClose}
            />
            <Button
              label={isSubmitting ? `${action === 'STOP' ? 'END' : action}ING...` : `${action === 'STOP' ? 'END' : action} BATCHES`}
              className={`flex-1 !py-2.5 text-white shadow-lg transition-all duration-300 ${
                action === 'STOP' 
                ? 'bg-red-600 hover:bg-red-700 shadow-red-500/20' 
                : 'bg-orange-500 hover:bg-orange-600 shadow-orange-500/20'
              }`}
              onClick={handleSubmit}
              disabled={isSubmitting}
            />
          </div>
        </div>
      </div>
    </Portal>
  );
};

export default CombineBatchStopModal;
