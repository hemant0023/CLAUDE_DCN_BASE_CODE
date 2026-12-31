import React, { useState, useEffect } from "react";
import axios from "axios";
import { BASE_URL } from "../../config";
import { Button, Input, Select } from "../ui";
import { useLiveStatusContext } from "../../context/LiveStatusContext";
import { X, ChevronRight, ChevronLeft, Eye, EyeOff } from "lucide-react";
import Portal from "../ui/Portal";

const CombineBatchConfigure = ({ selectedSlaves, DCN_NAME, onClose }) => {
  const { setsvResponse, setResponseData, setSelectedSlaves } = useLiveStatusContext();
  const [step, setStep] = useState(1);
  const [isSubmitting, setIsSubmitting] = useState(false);
  const [showPassword, setShowPassword] = useState(false);
  const [errors, setErrors] = useState({});

  // Determine device types present
  const hasEM = selectedSlaves.some(s => s.DEVICE_TYPE === 'ENERGY_METER');
  const hasPID = selectedSlaves.some(s => s.DEVICE_TYPE === 'PID');

  // Initial State from first relevant slave
  const firstEM = selectedSlaves.find(s => s.DEVICE_TYPE === 'ENERGY_METER');
  const firstPID = selectedSlaves.find(s => s.DEVICE_TYPE === 'PID');
  const decimalPointInteger = firstPID?.DECIMAL_POINT_INTEGER || 10;
  
  // Extract SV ranges from the first PID slave
  // Note: These are typically in SLIDE_1.PARA_1 for Autonics PID
  const lowRange = parseFloat(firstPID?.SLIDE_1?.PARA_1?.SET_VALUE_LOW || 0);
  const highRange = parseFloat(firstPID?.SLIDE_1?.PARA_1?.SET_VALUE_HIGH || 2000);

  const [formData, setFormData] = useState({
    // Step 1: Common
    batchId: firstEM?.DEVICE_BATCH_ID || firstPID?.DEVICE_BATCH_ID || "",
    productName: firstEM?.PRODUCT_NAME || firstPID?.PRODUCT_NAME || "",
    scanHours: Math.floor((parseInt(firstEM?.REPORT_SCAN_RATE || firstPID?.REPORT_SCAN_RATE) || 15) / 3600),
    scanMinutes: Math.floor(((parseInt(firstEM?.REPORT_SCAN_RATE || firstPID?.REPORT_SCAN_RATE) || 15) % 3600) / 60),
    scanSeconds: (parseInt(firstEM?.REPORT_SCAN_RATE || firstPID?.REPORT_SCAN_RATE) || 15) % 60,
    startTime: new Date(new Date().getTime() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 16),
    password: "",

    // Step 2: PID Specific
    setValue: firstPID?.SLIDE_1?.PARA_1?.SET_VALUE || "",
    alarmDelayHours: "",
    alarmDelayMinutes: "5",
    alarmDelaySeconds: "",
    profileTimeUpHours: "",
    profileTimeUpMinutes: "1",
    profileTimeUpSeconds: "",
    profile: "no-profile",
    steps: [{ SV: "", delayH: "", delayM: "", delayS: "" }]
  });

  const productOptions = [
    { label: "CHAIR", value: "CHAIR" },
    { label: "TABLE", value: "TABLE" },
    { label: "TARPAULIN", value: "TARPAULIN" },
    { label: "STOOL", value: "STOOL" },
    { label: "AIR-BUBBLE FILMS", value: "AIR-BUBBLE FILMS" },
  ];

  const getISTDateTime = () => {
    const now = new Date();
    const istOffset = 5.5 * 60 * 60 * 1000;
    const istTime = new Date(now.getTime() + istOffset);
    const date = `${istTime.getUTCDate()} ${istTime.toLocaleString("en-US", { month: "short", timeZone: "UTC" })} ${istTime.getUTCFullYear()}`;
    const hours = istTime.getUTCHours();
    const minutes = istTime.getUTCMinutes();
    const formattedTime = `${hours % 12 || 12}:${minutes.toString().padStart(2, "0")} ${hours >= 12 ? "PM" : "AM"}`;
    return { date, time: formattedTime };
  };

  const convertToSeconds = (h, m, s) => {
    return (parseInt(h || 0) * 3600) + (parseInt(m || 0) * 60) + parseInt(s || 0);
  };

  const handlePositiveIntChange = (value, field, index = null, subField = null) => {
    const val = value.replace(/\D/g, "");
    if (index !== null && subField) {
      const steps = [...formData.steps];
      steps[index][subField] = val;
      setFormData({ ...formData, steps });
    } else {
      setFormData({ ...formData, [field]: val });
    }
  };

  const handleSVChange = (value, field, index = null) => {
    if (value === "") {
      setErrors((prev) => ({ ...prev, svInput: null, steps: null }));
      if (index !== null) {
        const steps = [...formData.steps];
        steps[index].SV = value;
        setFormData({ ...formData, steps });
      } else {
        setFormData({ ...formData, [field]: value });
      }
      return;
    }

    value = value.replace(/[^\d.]/g, "");
    if (value.split('.').length > 2) return;

    if (value.startsWith('.')) {
      value = '0' + value;
    }

    const maxDecimals = decimalPointInteger === 100 ? 2 : decimalPointInteger === 10 ? 1 : 0;
    const regex = new RegExp(`^\\d{0,3}(\\.\\d{0,${maxDecimals}})?$`);

    if (regex.test(value)) {
      const numValue = parseFloat(value);
      if (!isNaN(numValue) && (numValue < lowRange || numValue > highRange)) {
        const errMsg = `Value must be between ${lowRange} and ${highRange}`;
        setErrors((prev) => ({ ...prev, [index !== null ? 'steps' : 'svInput']: errMsg }));
      } else {
        setErrors((prev) => ({ ...prev, svInput: null, steps: null }));
      }
      
      if (index !== null) {
        const steps = [...formData.steps];
        steps[index].SV = value;
        setFormData({ ...formData, steps });
      } else {
        setFormData({ ...formData, [field]: value });
      }
    } else {
      const parts = value.split('.');
      if (parts.length > 1 && parts[1].length > maxDecimals) {
        const errMsg = `Max ${maxDecimals} decimal place(s) allowed`;
        setErrors((prev) => ({ ...prev, [index !== null ? 'steps' : 'svInput']: errMsg }));
      } else if (parts[0].length > 3) {
        const errMsg = `Max 3 digits before decimal allowed`;
        setErrors((prev) => ({ ...prev, [index !== null ? 'steps' : 'svInput']: errMsg }));
      }
    }
  };

  const handleAddStep = () => {
    const hasIncompleteStep = formData.steps.some(step => {
      if (step.SV === "" || step.SV === null || step.SV === undefined) return true;
      const totalDelay = convertToSeconds(step.delayH, step.delayM, step.delayS);
      if (totalDelay <= 0 || isNaN(totalDelay)) return true;
      return false;
    });

    if (hasIncompleteStep) {
      setErrors((prev) => ({ ...prev, steps: "Please fill out all current steps before adding a new one." }));
      return;
    }

    setErrors((prev) => ({ ...prev, steps: null }));
    const steps = [...formData.steps, { SV: "", delayH: "", delayM: "", delayS: "" }];
    setFormData({ ...formData, steps });
  };

  const validateStep = (currentStep) => {
    const newErrors = {};
    if (currentStep === 1) {
      if (!formData.batchId.trim()) newErrors.batchId = "Batch ID is required";
      if (!formData.password) newErrors.password = "Password is required";
      const totalScan = convertToSeconds(formData.scanHours, formData.scanMinutes, formData.scanSeconds);
      if (totalScan < 15) newErrors.scanRate = "Scan rate must be at least 15 seconds";
    }
    if (currentStep === 2) {
      if (formData.profile === "no-profile") {
        if (!formData.setValue) {
          newErrors.svInput = "Target Value (SV) is required";
        } else {
          const numValue = parseFloat(formData.setValue);
          if (numValue < lowRange || numValue > highRange) {
            newErrors.svInput = `SV must be between ${lowRange} and ${highRange}`;
          }
        }
      }
      if (formData.profile === "custom") {
        const hasInvalidStep = formData.steps.some(step => {
          if (step.SV === "" || step.SV === null || step.SV === undefined) return true;
          const numValue = parseFloat(step.SV);
          if (numValue < lowRange || numValue > highRange) return true;
          const totalDelay = convertToSeconds(step.delayH, step.delayM, step.delayS);
          if (totalDelay <= 0 || isNaN(totalDelay)) return true;
          return false;
        });
        if (hasInvalidStep) {
          newErrors.steps = `All steps must have SV between ${lowRange}-${highRange} and Delay > 0`;
        }
      }
    }
    setErrors(newErrors);
    return Object.keys(newErrors).length === 0;
  };

  const handleNext = () => {
    if (!validateStep(step)) return;

    if (step === 1) {
      if (hasPID) setStep(2);
      else handleSubmit();
    } else if (step === 2) {
      handleSubmit();
    }
  };

  const handleBack = () => {
    if (step === 2) {
      setStep(1);
    }
  };

  const handleSubmit = async () => {
    if (!validateStep(step)) return;
    setIsSubmitting(true);

    const { date, time } = getISTDateTime();
    const authHeader = "Basic " + btoa(`user:${formData.password}`);
    const scanRate = convertToSeconds(formData.scanHours, formData.scanMinutes, formData.scanSeconds);

    const payloadData = {
      SLAVE_COUNT: selectedSlaves.length,
    };

    selectedSlaves.forEach((slave, index) => {
      const slaveKey = `SLAVE_${index + 1}`;
      const isEM = slave.DEVICE_TYPE === 'ENERGY_METER';
      const isPID = slave.DEVICE_TYPE === 'PID';

      const baseSlaveData = {
        SLAVE_NO: parseInt(slave?.SLAVE_NO || 1),
        SLAVE_ID: parseInt(slave?.SLAVE_ID || 1),
        SLAVE_MAKE: slave?.SLAVE_MAKE || "NA",
        SLAVE_MODEL: slave?.SLAVE_MODEL || "NA",
        LOCAL_DATE: date,
        LOCAL_TIME: time,
        SLAVE_BATCH_ID: formData.batchId,
        PRODUCT_NAME: formData.productName,
        PRODUCT_CODE: "1234",
        REPORT_SCAN_RATE: scanRate,
        BATCH_START_TIME: formData.startTime + ":00",
        SV_PASSWORD: authHeader,
        BATCH_ACTION: "START",
      };

      if (isEM) {
        payloadData[slaveKey] = baseSlaveData;
      } else if (isPID) {
        const alarmDelay = convertToSeconds(formData.alarmDelayHours, formData.alarmDelayMinutes, formData.alarmDelaySeconds);
        const profileTimeUp = convertToSeconds(formData.profileTimeUpHours, formData.profileTimeUpMinutes, formData.profileTimeUpSeconds);
        payloadData[slaveKey] = {
          ...baseSlaveData,
          SET_VALUE: parseFloat(formData.setValue) || 0,
          END_PROCESS_DELAY: alarmDelay,
          PROFILE_TIME_UP: profileTimeUp,
          PROFILE_STATUS: formData.profile !== "no-profile",
          PROFILE: formData.profile === "custom" ? { 
            STEPS: formData.steps.map(step => ({
              SV: parseFloat(step.SV) || 0,
              DELAY: convertToSeconds(step.delayH, step.delayM, step.delayS)
            })), 
            STEP_COUNT: formData.steps.length 
          } : null,
          PARAMETER_COUNT: formData.profile === "custom" ? 6 : 4
        };
      } else {
        payloadData[slaveKey] = baseSlaveData;
      }
    });

    const payload = { [DCN_NAME]: payloadData };
    console.log("Combined Payload: ", payload);

    try {
      const res = await axios.post(`${BASE_URL}/BATCH_CONFIGURATION`, payload);
      setResponseData(res?.data || "BATCH CONFIGURED SUCCESSFUL");
      setsvResponse(true);
      setSelectedSlaves([]);
      onClose();
    } catch (error) {
      console.error("Batch submission error:", error);
      setResponseData(error?.response?.data?.RESPOND_STATUS || "FAILED TO CONFIGURE");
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
        <div className="bg-white rounded-2xl shadow-2xl w-full max-w-2xl border border-industrial-100 overflow-hidden animate-in fade-in zoom-in duration-200">

          {/* Header */}
          <div className="bg-industrial-50 px-6 py-4 border-b border-industrial-200 flex justify-between items-center">
            <div>
              <h2 className="text-lg font-black text-industrial-900 tracking-tight uppercase">BATCH CONFIGURE</h2>
              <div className="flex gap-3 mt-1">
                <span className="text-[10px] text-industrial-500 font-bold uppercase tracking-widest">
                  DCN: <span className="text-orange-500">{DCN_NAME}</span>
                </span>
                <span className="text-[10px] text-industrial-500 font-bold uppercase tracking-widest border-l border-gray-300 pl-3">
                  Devices: <span className="text-orange-500">{selectedSlaves.length}</span>
                </span>
              </div>
            </div>
            <button onClick={onClose} className="p-2 hover:bg-industrial-200/50 rounded-xl transition-colors text-industrial-400">
              <X size={20} />
            </button>
          </div>

          {/* Stepper Indicator */}
          <div className="px-8 pt-6 pb-2 flex justify-between items-center relative">
            <div className="absolute top-1/2 left-8 right-8 h-0.5 bg-gray-100 -translate-y-1/2 z-0"></div>
            {[1, 2].map(s => {
              const isActive = step === s;
              const isPast = step > s;
              const isAvailable = (s === 1) || (s === 2 && hasPID);

              if (!isAvailable && s !== 1) return null;

              return (
                <div key={s} className="relative z-10 flex flex-col items-center">
                  <div className={`w-8 h-8 rounded-full flex items-center justify-center text-xs font-black transition-all border-2 
                    ${isActive ? "bg-orange-500 border-orange-500 text-white shadow-lg shadow-orange-500/30 scale-110" :
                      isPast ? "bg-green-500 border-green-500 text-white" : "bg-white border-gray-200 text-gray-300"}`}>
                    {s}
                  </div>
                  <span className={`text-[9px] mt-2 font-bold uppercase tracking-widest ${isActive ? "text-orange-500" : "text-gray-400"}`}>
                    {s === 1 ? "step 1" : "step 2"}
                  </span>
                </div>
              );
            })}
          </div>

          {/* Content Area */}
          <div className="p-8 space-y-6 max-h-[60vh] overflow-y-auto custom-scrollbar">

            {step === 1 && (
              <div className="space-y-4 animate-in slide-in-from-right-4 duration-300">
                <Input
                  label="Batch ID"
                  placeholder="Enter Batch ID"
                  value={formData.batchId}
                  maxLength={15}
                  onChange={(e) => {
                    // Remove any character that is not a letter or a number
                    const val = e.target.value.replace(/[^a-zA-Z0-9]/g, "");
                    if (val.length <= 15) {
                      setFormData({ ...formData, batchId: val });
                    }
                  }}
                  error={errors.batchId}
                />

                <div className="flex flex-col gap-1.5 p-3 bg-industrial-50 border border-industrial-100 rounded-xl">
                  <span className="text-[10px] text-industrial-400 font-bold uppercase tracking-widest leading-none">OPERATOR</span>
                  <span className="text-sm text-industrial-900 font-black tracking-tight uppercase">EMERTECH</span>
                </div>

                <div className="grid grid-cols-2 gap-4">
                  <Select
                    label="Product Name"
                    placeholder="Select Product (Optional)"
                    options={productOptions}
                    value={formData.productName}
                    onChange={(e) => setFormData({ ...formData, productName: e.target.value })}
                  />
                  <Input
                    label="Batch Start Time"
                    type="datetime-local"
                    value={formData.startTime}
                    onChange={(e) => setFormData({ ...formData, startTime: e.target.value })}
                  />
                </div>

                <div className="space-y-1.5">
                  <label className="block text-xs font-bold text-industrial-500 uppercase tracking-wider">Report Scan Rate</label>
                  <div className="grid grid-cols-3 gap-3">
                    <Input type="text" inputMode="numeric" placeholder="Hr" value={formData.scanHours} onChange={(e) => handlePositiveIntChange(e.target.value, "scanHours")} />
                    <Input type="text" inputMode="numeric" placeholder="Min" value={formData.scanMinutes} onChange={(e) => handlePositiveIntChange(e.target.value, "scanMinutes")} />
                    <Input type="text" inputMode="numeric" placeholder="Sec" value={formData.scanSeconds} onChange={(e) => handlePositiveIntChange(e.target.value, "scanSeconds")} />
                  </div>
                  {errors.scanRate && <p className="text-red-500 text-[10px] font-bold uppercase">{errors.scanRate}</p>}
                </div>

                <div className="relative group">
                  <Input
                    label="Security Password"
                    type={showPassword ? "text" : "password"}
                    placeholder="Authorize configuration"
                    value={formData.password}
                    onChange={(e) => setFormData({ ...formData, password: e.target.value })}
                    error={errors.password}
                  />
                  <button
                    type="button"
                    className="absolute right-3 top-[34px] text-gray-400 hover:text-orange-500 transition-colors"
                    onClick={() => setShowPassword(!showPassword)}
                  >
                  </button>
                </div>
              </div>
            )}

            {step === 2 && (
              <div className="space-y-6 animate-in slide-in-from-right-4 duration-300">
                <div className="p-4 bg-orange-50 rounded-xl border border-orange-100">
                  <p className="text-[10px] text-orange-800 font-bold uppercase tracking-widest text-center">
                    Settings for {selectedSlaves.filter(s => s.DEVICE_TYPE === 'PID').length} Autonics PID(s)
                  </p>
                </div>

                <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
                  <Input
                    label="Target Value (SV)"
                    type="text"
                    inputMode="decimal"
                    placeholder="0.0"
                    value={formData.setValue}
                    onChange={(e) => handleSVChange(e.target.value, "setValue")}
                    disabled={formData.profile === "custom"}
                    error={errors.svInput}
                  />
                  <div>
                    <label className="block text-[10px] text-gray-500 font-black tracking-widest uppercase mb-1">Process End Delay</label>
                    <div className="flex gap-2">
                      <Input type="text" inputMode="numeric" placeholder="H" value={formData.alarmDelayHours} onChange={(e) => handlePositiveIntChange(e.target.value, "alarmDelayHours")} />
                      <Input type="text" inputMode="numeric" placeholder="M" value={formData.alarmDelayMinutes} onChange={(e) => handlePositiveIntChange(e.target.value, "alarmDelayMinutes")} />
                      <Input type="text" inputMode="numeric" placeholder="S" value={formData.alarmDelaySeconds} onChange={(e) => handlePositiveIntChange(e.target.value, "alarmDelaySeconds")} />
                    </div>
                  </div>
                </div>

                <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
                  <div>
                    <label className="block text-[10px] text-gray-500 font-black tracking-widest uppercase mb-1">Profile Time Up</label>
                    <div className="flex gap-2">
                      <Input type="text" inputMode="numeric" placeholder="H" value={formData.profileTimeUpHours} onChange={(e) => handlePositiveIntChange(e.target.value, "profileTimeUpHours")} />
                      <Input type="text" inputMode="numeric" placeholder="M" value={formData.profileTimeUpMinutes} onChange={(e) => handlePositiveIntChange(e.target.value, "profileTimeUpMinutes")} />
                      <Input type="text" inputMode="numeric" placeholder="S" value={formData.profileTimeUpSeconds} onChange={(e) => handlePositiveIntChange(e.target.value, "profileTimeUpSeconds")} />
                    </div>
                  </div>
                </div>

                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-widest uppercase mb-1">Profile Selection</label>
                  <select
                    value={formData.profile}
                    onChange={(e) => setFormData({ ...formData, profile: e.target.value })}
                    className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none focus:border-orange-500/50"
                  >
                    <option value="no-profile">ONLY SET POINT</option>
                    <option value="custom">CUSTOM PROFILE</option>
                  </select>
                </div>

                {formData.profile === "custom" && (
                  <div className="space-y-2">
                    <div className="border border-gray-100 rounded-xl overflow-hidden">
                      <table className="w-full text-xs">
                        <thead className="bg-gray-50">
                          <tr>
                            <th className="p-2 text-left uppercase tracking-tighter opacity-50">Step</th>
                            <th className="p-2 text-center uppercase tracking-tighter opacity-50">SV</th>
                            <th className="p-2 text-center uppercase tracking-tighter opacity-50">Delay (H:M:S)</th>
                            <th className="p-2 text-center uppercase tracking-tighter opacity-50">+ / -</th>
                          </tr>
                        </thead>
                        <tbody className="divide-y divide-gray-50">
                          {formData.steps.map((s, idx) => (
                            <tr key={idx}>
                              <td className="p-2 font-black text-gray-300">#{idx + 1}</td>
                              <td className="p-2">
                                <input type="text" inputMode="decimal" className="w-full bg-gray-50 border border-gray-100 rounded p-1 text-center font-mono" value={s.SV} onChange={e => handleSVChange(e.target.value, "SV", idx)} placeholder="SV" />
                              </td>
                              <td className="p-2">
                                <div className="flex gap-1 justify-center">
                                  <input type="text" inputMode="numeric" className="w-10 bg-gray-50 border border-gray-100 rounded p-1 text-center font-mono" value={s.delayH} onChange={e => handlePositiveIntChange(e.target.value, null, idx, "delayH")} placeholder="HH" />
                                  <span className="text-gray-400 font-bold self-center">:</span>
                                  <input type="text" inputMode="numeric" className="w-10 bg-gray-50 border border-gray-100 rounded p-1 text-center font-mono" value={s.delayM} onChange={e => handlePositiveIntChange(e.target.value, null, idx, "delayM")} placeholder="MM" />
                                  <span className="text-gray-400 font-bold self-center">:</span>
                                  <input type="text" inputMode="numeric" className="w-10 bg-gray-50 border border-gray-100 rounded p-1 text-center font-mono" value={s.delayS} onChange={e => handlePositiveIntChange(e.target.value, null, idx, "delayS")} placeholder="SS" />
                                </div>
                              </td>
                              <td className="p-2 text-center flex justify-center gap-1">
                                {formData.steps.length < 8 && (
                                  <button className="w-6 h-6 bg-orange-100 text-orange-600 rounded flex items-center justify-center font-bold" onClick={handleAddStep}>+</button>
                                )}
                                {formData.steps.length > 1 && (
                                  <button className="w-6 h-6 bg-gray-100 text-gray-400 rounded flex items-center justify-center font-bold" onClick={() => {
                                    const steps = formData.steps.filter((_, i) => i !== idx);
                                    setFormData({ ...formData, steps });
                                  }}>-</button>
                                )}
                              </td>
                            </tr>
                          ))}
                        </tbody>
                      </table>
                    </div>
                    {errors.steps && <p className="text-red-500 text-[10px] font-bold uppercase">{errors.steps}</p>}
                  </div>
                )}
              </div>
            )}
          </div>

          {/* Footer Actions */}
          <div className="p-6 bg-industrial-50/50 border-t border-industrial-100 flex gap-3">
            {step > 1 && (
              <Button
                label="BACK"
                variant="secondary"
                icon={ChevronLeft}
                className="!py-2.5 px-6"
                onClick={handleBack}
              />
            )}
            <div className="flex-grow"></div>
            <Button
              label={isSubmitting ? "CONFIGURING..." : (step === 2 || !hasPID) ? "APPLY TO ALL" : "NEXT STEP"}
              variant="primary"
              icon={isSubmitting ? null : (step === 2 || !hasPID) ? null : ChevronRight}
              className="px-8 !py-2.5 shadow-lg shadow-orange-500/20"
              onClick={handleNext}
              disabled={isSubmitting}
            />
          </div>
        </div>
      </div>
    </Portal>
  );
};

export default CombineBatchConfigure;
