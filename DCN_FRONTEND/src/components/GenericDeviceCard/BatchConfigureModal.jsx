import React, { useState } from "react";
import { batchConfiguration } from "../../services/deviceService";
import { Button, Input, Select } from "../ui";
import { useLiveStatusContext } from "../../context/LiveStatusContext";
import { X } from "lucide-react";
import Portal from "../ui/Portal";

const BatchConfigureModal = ({ slave, DCN_NAME, onClose }) => {
  const [formData, setFormData] = useState({
    batchId: slave?.DEVICE_BATCH_ID || "",
    product: slave?.PRODUCT_NAME || "",
    scanHours: Math.floor((parseInt(slave?.REPORT_SCAN_RATE) || 15) / 3600),
    scanMinutes: Math.floor(((parseInt(slave?.REPORT_SCAN_RATE) || 15) % 3600) / 60),
    scanSeconds: (parseInt(slave?.REPORT_SCAN_RATE) || 15) % 60,
    batchStartTime: new Date(new Date().getTime() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 16),
    batchAction: slave?.DEVICE_BATCH_STATE === "RUNNING" ? "STOP" : "START",
    password: "",
  });
  const [errors, setErrors] = useState({});
  const [isSubmitting, setIsSubmitting] = useState(false);
  const { setsvResponse, setResponseData } = useLiveStatusContext();

  const productOptions = [
    { label: "CHAIR", value: "CHAIR" },
    { label: "TABLE", value: "TABLE" },
    { label: "TARPAULIN", value: "TARPAULIN" },
    { label: "STOOL", value: "STOOL" },
    { label: "AIR-BUBBLE FILMS", value: "AIR-BUBBLE FILMS" },
  ];

  const actionOptions = [
    { label: "START", value: "START" },
    // { label: "STOP", value: "STOP" },
  ];

  const getISTDateTime = () => {
    const now = new Date();
    // Convert to IST (GMT+5:30)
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

  const validate = () => {
    const newErrors = {};
    if (!formData.batchId.trim()) newErrors.batchId = "Batch ID is required";
    if (!formData.product) newErrors.product = "Product selection is required";
    if (!formData.batchStartTime) newErrors.batchStartTime = "Start time is required";

    const totalSeconds = (parseInt(formData.scanHours) * 3600) +
      (parseInt(formData.scanMinutes) * 60) +
      parseInt(formData.scanSeconds);

    if (totalSeconds <= 14) {
      newErrors.reportScanRate = "Total time must be at least 15s";
    }
    if (!formData.password) newErrors.password = "Password is required";
    setErrors(newErrors);
    return Object.keys(newErrors).length === 0;
  };

  const handleSubmit = async () => {
    if (!validate()) return;

    setIsSubmitting(true);
    const { date, time } = getISTDateTime();
    const authHeader = "Basic " + btoa(`user:${formData.password}`);

    const totalSeconds = (parseInt(formData.scanHours) * 3600) +
      (parseInt(formData.scanMinutes) * 60) +
      parseInt(formData.scanSeconds);

    let payload = null;
    try {
      console.log("Generating payload...");
      const payloadData = {
        SLAVE_COUNT: 1,
        SLAVE_1: {
          SLAVE_NO: parseInt(slave?.SLAVE_NO || 1),
          SLAVE_ID: parseInt(slave?.SLAVE_ID || 1),
          SLAVE_MAKE: slave?.SLAVE_MAKE || "NA",
          SLAVE_MODEL: slave?.SLAVE_MODEL || "NA",
          LOCAL_DATE: date,
          LOCAL_TIME: time,
          SLAVE_BATCH_ID: formData.batchId,
          PRODUCT_NAME: formData.product,
          PRODUCT_CODE: "1234",
          REPORT_SCAN_RATE: totalSeconds,
          BATCH_START_TIME: (() => {
            if (!formData.batchStartTime) return "";
            const parts = formData.batchStartTime.split('T');
            if (parts.length < 2) return formData.batchStartTime;
            const [d, t] = parts;
            const shortYear = d.split('-').map((v, i) => v).join('-');
            const timeWithSec = t.split(':').length === 2 ? `${t}:00` : t;
            return `${shortYear}T${timeWithSec}`;
          })(),
          BATCH_ACTION: formData.batchAction,
          SV_PASSWORD: authHeader,
        },
      };

      payload = { [DCN_NAME]: payloadData };
      console.log("payload DISHANT: ", payload);
    } catch (err) {
      console.error("CRITICAL ERROR during payload generation:", err);
      setIsSubmitting(false);
      return;
    }

    try {
      const data = await batchConfiguration(payload);
      setResponseData(data || "BATCH CONFIGURED SUCCESSFUL");
      setsvResponse(true);
      onClose();
    } catch (error) {
      console.error("Error in BatchConfigureModal handleSubmit:", error);
      setResponseData(error || "FAILED TO CONFIGURE");
      setsvResponse(true);
      onClose();
    } finally {
      setIsSubmitting(false);
    }
  };

  return (
    <Portal>
      <div className="fixed inset-0 flex justify-center items-center bg-black/60 backdrop-blur-sm z-[9999] p-4 text-industrial-900">
        <div className="bg-white rounded-2xl shadow-2xl w-full max-w-md border border-industrial-100 overflow-hidden animate-in fade-in zoom-in duration-200">
          <div className="bg-industrial-50 px-6 py-4 border-b border-industrial-200 flex justify-between items-center text-industrial-900">
            <div>
              <h2 className="text-lg font-bold text-industrial-900 tracking-tight">BATCH CONFIGURATION</h2>
              <p className="text-[10px] text-industrial-500 font-semibold tracking-widest uppercase mt-0.5">
                DCN: <span className="text-orange-500">{DCN_NAME}</span> | DEVICE: <span className="text-orange-500">{slave?.DEVICE_NAME}</span>
              </p>
            </div>
            <button
              onClick={onClose}
              className="p-1.5 hover:bg-industrial-200/50 rounded-lg transition-colors text-industrial-400 hover:text-industrial-900"
            >
              <X size={20} />
            </button>
          </div>

          <div className="p-6 space-y-4 max-h-[60vh] overflow-y-auto custom-scrollbar text-industrial-900">
            <Input
              label="Batch ID"
              placeholder="Enter Batch ID"
              value={formData.batchId}
              onChange={(e) => setFormData({ ...formData, batchId: e.target.value })}
              error={errors.batchId}
              disabled={formData.batchAction === "STOP"}
            />

            <div className="grid grid-cols-2 gap-4">
              <Select
                label="Product"
                placeholder="Select Product"
                options={productOptions}
                value={formData.product}
                onChange={(e) => setFormData({ ...formData, product: e.target.value })}
                error={errors.product}
                disabled={formData.batchAction === "STOP"}
              />
              <Select
                label="Batch Action"
                options={actionOptions}
                value={formData.batchAction}
                onChange={(e) => setFormData({ ...formData, batchAction: e.target.value })}
              />
            </div>

            <Input
              label="Batch Start Time"
              type="datetime-local"
              value={formData.batchStartTime}
              onChange={(e) => setFormData({ ...formData, batchStartTime: e.target.value })}
              error={errors.batchStartTime}
              disabled={formData.batchAction === "STOP"}
            />

            <div className="space-y-1.5">
              <label className="block text-xs font-bold text-industrial-500 uppercase tracking-wider">
                Report Scan Rate
              </label>
              <div className="grid grid-cols-3 gap-2">
                <div className="flex flex-col items-center gap-1">
                  <Input
                    type="number"
                    placeholder="Hr"
                    value={formData.scanHours}
                    onChange={(e) => setFormData({ ...formData, scanHours: e.target.value })}
                    min="0"
                  />
                  <span className="text-[9px] font-bold text-industrial-400 uppercase tracking-widest">Hrs</span>
                </div>
                <div className="flex flex-col items-center gap-1">
                  <Input
                    type="number"
                    placeholder="Min"
                    value={formData.scanMinutes}
                    onChange={(e) => setFormData({ ...formData, scanMinutes: e.target.value })}
                    min="0"
                    max="59"
                  />
                  <span className="text-[9px] font-bold text-industrial-400 uppercase tracking-widest">Mins</span>
                </div>
                <div className="flex flex-col items-center gap-1">
                  <Input
                    type="number"
                    placeholder="Sec"
                    value={formData.scanSeconds}
                    onChange={(e) => setFormData({ ...formData, scanSeconds: e.target.value })}
                    min="0"
                    max="59"
                  />
                  <span className="text-[9px] font-bold text-industrial-400 uppercase tracking-widest">Secs</span>
                </div>
              </div>
              {errors.reportScanRate && (
                <p className="text-red-500 text-[10px] font-bold uppercase mt-1">{errors.reportScanRate}</p>
              )}
            </div>

            <Input
              label="Password"
              type="password"
              placeholder="Enter Password"
              value={formData.password}
              onChange={(e) => setFormData({ ...formData, password: e.target.value })}
              error={errors.password}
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
              label={isSubmitting ? "CONFIGURING..." : `${formData.batchAction} BATCH`}
              variant={formData.batchAction === "STOP" ? "danger" : "primary"}
              className={`flex-1 !py-2.5 shadow-lg ${formData.batchAction === "STOP" ? "bg-red-600 hover:bg-red-700 shadow-red-500/20" : "shadow-orange-500/20"}`}
              onClick={handleSubmit}
              disabled={isSubmitting}
            />
          </div>
        </div>
      </div>
    </Portal>
  );
};

export default BatchConfigureModal;
