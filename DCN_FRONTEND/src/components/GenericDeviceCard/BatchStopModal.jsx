import React, { useState } from "react";
import axios from "axios";
import { BASE_URL } from "../../config";
import { Button, Input, Select } from "../ui";
import { useLiveStatusContext } from "../../context/LiveStatusContext";
import { X, AlertTriangle } from "lucide-react";
import Portal from "../ui/Portal";

const BatchStopModal = ({ slave, DCN_NAME, onClose, initialAction }) => {
  const [password, setPassword] = useState("");
  const isAutonicsReset = slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE_CONDITION === "DISABLE";
  const isGenericReset = slave?.DEVICE_BATCH_ID === "CONFIG DISABLE " || slave?.DEVICE_BATCH_STATE === "CONFIG_DISABLE";
  const [action, setAction] = useState(initialAction || (isAutonicsReset || isGenericReset ? "RESET" : "STOP"));
  const [error, setError] = useState("");
  const [isSubmitting, setIsSubmitting] = useState(false);
  const { setsvResponse, setResponseData } = useLiveStatusContext();

  const getOptions = () => {
    // If the modal was opened specifically for a RESET action, only show RESET
    if (initialAction === "RESET") {
      return [{ label: "RESET", value: "RESET" }];
    }

    const options = [];
    const state = slave?.DEVICE_BATCH_STATE;
    const batchId = slave?.DEVICE_BATCH_ID;
    const isAutonicsReset = slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE_CONDITION === "DISABLE";

    if (batchId === "CONFIG DISABLE " || isAutonicsReset) {
      options.push({ label: "RESET", value: "RESET" });
    }

    if (state === "RUNNING") {
      options.push({ label: "END BATCH", value: "STOP" });
      options.push({ label: "PAUSE BATCH", value: "PAUSE" });
    } else if (state === "PAUSE") {
      options.push({ label: "END BATCH", value: "STOP" });
      options.push({ label: "RESUME BATCH", value: "RESUME" });
    } else if (batchId !== "CONFIG DISABLE " && !isAutonicsReset) {
      options.push({ label: "END BATCH", value: "STOP" });
    }

    return options;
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
    const formattedTime = `${hours % 12 || 12}:${minutes
      .toString()
      .padStart(2, "0")} ${hours >= 12 ? "PM" : "AM"}`;
    return { date, time: formattedTime };
  };

  const handleSubmit = async () => {
    if (!password) {
      setError(`Password is required to ${action.toLowerCase()} batch`);
      return;
    }

    setIsSubmitting(true);
    const { date, time } = getISTDateTime();
    const authHeader = "Basic " + btoa(`user:${password}`);

    // Format current time for payload (consistent with BatchConfigureModal)
    const getPayloadStartTime = () => {
      const now = new Date();
      const tzOffset = now.getTimezoneOffset() * 60000;
      const localISO = new Date(now.getTime() - tzOffset).toISOString();
      const d = localISO.slice(0, 10);
      const t = localISO.slice(11, 19);
      const shortYear = d.split('-').map((v, i) => v).join('-');
      return `${shortYear}T${t}`;
    };

    const payloadData = {
      SLAVE_COUNT: 1,
      SLAVE_1: {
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
        BATCH_START_TIME: slave?.BATCH_START_TIME || getPayloadStartTime(),
        BATCH_ACTION: action,
        SV_PASSWORD: authHeader,
      },
    };

    const payload = { [DCN_NAME]: payloadData };

    console.log(`${action} Batch Payload:`, payload);
    try {
      const res = await axios.post(`${BASE_URL}/BATCH_CONFIGURATION`, payload);
      setResponseData(res?.data || `BATCH ${action} SUCCESSFUL`);
      setsvResponse(true);
      onClose();
    } catch (err) {
      console.error(`Error in BatchStopModal handleSubmit during ${action}:`, err);
      setResponseData(err?.response?.data?.RESPOND_STATUS || `FAILED TO ${action} BATCH`);
      setsvResponse(true);
      onClose();
    } finally {
      setIsSubmitting(false);
    }
  };

  const getHeaderStyles = () => {
    if (action === 'STOP') return 'bg-red-50 border-red-100 text-red-900';
    if (action === 'RESET') return 'bg-gray-50 border-gray-100 text-gray-900';
    return 'bg-orange-50 border-orange-100 text-orange-900';
  };

  const getIconColor = () => {
    if (action === 'STOP') return 'text-red-500';
    if (action === 'RESET') return 'text-gray-500';
    return 'text-orange-500';
  };

  const getButtonStyles = () => {
    if (action === 'STOP') return 'bg-red-600 hover:bg-red-700 shadow-red-500/20';
    if (action === 'RESET') return 'bg-gray-600 hover:bg-gray-700 shadow-gray-500/20';
    return 'bg-orange-500 hover:bg-orange-600 shadow-orange-500/20';
  };

  return (
    <Portal>
      <div className="fixed inset-0 flex justify-center items-center bg-black/60 backdrop-blur-sm z-[9999] p-4 text-industrial-900">
        <div className="bg-white rounded-2xl shadow-2xl w-full max-w-sm border border-industrial-100 overflow-hidden animate-in fade-in zoom-in duration-200">
          {/* Header */}
          <div className={`${getHeaderStyles()} px-6 py-4 border-b flex justify-between items-center transition-colors duration-300`}>
            <div className="flex items-center gap-2">
              <AlertTriangle className={getIconColor()} size={20} />
              <h2 className="text-lg font-bold tracking-tight uppercase">
                {action === 'STOP' ? 'END' : action} BATCH
              </h2>
            </div>
            <button
              onClick={onClose}
              className={`p-1.5 rounded-lg transition-colors ${action === 'STOP' ? 'hover:bg-red-100/50 text-red-400 hover:text-red-900' : action === 'RESET' ? 'hover:bg-gray-100/50 text-gray-400 hover:text-gray-900' : 'hover:bg-orange-100/50 text-orange-400 hover:text-orange-900'}`}
            >
              <X size={20} />
            </button>
          </div>

          <div className="p-6 space-y-4">
            {/* Current Batch Info */}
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
              label={isSubmitting ? `${action === 'STOP' ? 'END' : action}ING...` : `${action === 'STOP' ? 'END' : action} BATCH`}
              className={`flex-1 !py-2.5 text-white shadow-lg transition-all duration-300 ${getButtonStyles()}`}
              onClick={handleSubmit}
              disabled={isSubmitting}
            />
          </div>

        </div>
      </div>
    </Portal>
  );
};

export default BatchStopModal;
