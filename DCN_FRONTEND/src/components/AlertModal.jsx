import React, { useState } from "react";
import axios from "axios";
import { BASE_URL } from "../config";
import { X } from "lucide-react";
import toast from "react-hot-toast";
import { Button, Input, Select } from "./ui";
import Portal from "./ui/Portal";

const AlertModal = ({ slave, onClose, isCalibration = false }) => {
  // Support both SLIDE_X objects and SLIDES array
  const slides = slave?.SLIDES || Object.keys(slave || {})
    .filter((key) => key.startsWith("SLIDE_"))
    .map((key) => slave[key]);

  // Aggregate parameters from all slides
  const paraOptions = [];
  slides.forEach(slide => {
    if (!slide) return;
    
    // Support both PARAMETERS array and PARA_X keys
    const params = slide.PARAMETERS || Object.entries(slide)
      .filter(([key]) => key.startsWith("PARA_") || key.startsWith("PARAMETER_"))
      .map(([key, p]) => ({ key, p }));
      
    params.forEach(item => {
      // Handle both cases: items mapped above as {key, p} or straight from PARAMETERS array
      const key = item.key || 'UNKNOWN';
      const p = item.p || item;
      
      if (!p) return;
      
      let name = Array.isArray(p) ? p[0] : (p.name || p.NAME || p.PARAMETER_NAME || key);
      
      // Avoid adding duplicates or empty names, and don't add the literal key if we can't find a name
      if (name && !paraOptions.some(opt => opt.value === name)) {
        paraOptions.push({
          label: name.replace(/[:_]/g, " ").trim(),
          value: name
        });
      }
    });
  });
  
  // Debug output so we can see if options are generating properly
  console.log("AlertModal Extract Parameters:", paraOptions, "from raw slave:", slave);

  const [formData, setFormData] = useState({
    lowThreshold: slave?.ALARM_LOW_THRESHOLD || "",
    parameterName: (slave?.ALARM_PARAMETER_NAME && slave?.ALARM_PARAMETER_NAME !== "---") 
      ? slave.ALARM_PARAMETER_NAME 
      : (paraOptions[0]?.value || ""),
    highThreshold: slave?.ALARM_HIGH_THRESHOLD || "",
    alarmAction: slave?.ALARM_ACTION || "ENABLE",
    threshold: "",
    hysThresholdCheck: slave?.ALARM_HYS_THRESHOLD_CHECK === true || slave?.ALARM_HYS_THRESHOLD_CHECK === "true",
    hysParameterName: (slave?.ALARM_HYS_THRESHOLD_PAR_NAME && slave?.ALARM_HYS_THRESHOLD_PAR_NAME !== "---")
      ? slave.ALARM_HYS_THRESHOLD_PAR_NAME
      : (paraOptions[0]?.value || ""),
    hysThreshold: slave?.ALARM_HYS_THRESHOLD || "",
    alarmMode: slave?.ALARM_ACTION === "DISABLE" 
      ? "DISABLE" 
      : (slave?.ALARM_HYS_THRESHOLD_CHECK === true || slave?.ALARM_HYS_THRESHOLD_CHECK === "true") 
        ? "HYSTERESIS" 
        : "STANDARD",
  });

  const [calibrationFormData, setCalibrationFormData] = useState({
    SLAVE_NO: slave?.SLAVE_NO || "",
    CALIBRATION_THRESHOLD: "",
  });

  const [errors, setErrors] = useState({});
  const [isSubmitting, setIsSubmitting] = useState(false);

  // Helper to handle strictly numeric input
  const handleNumericChange = (field, value) => {
    // Remove any character that isn't a digit or a decimal point
    let sanitized = value.replace(/[^0-9.]/g, "");

    // Ensure only one decimal point is allowed
    const parts = sanitized.split(".");
    if (parts.length > 2) {
      sanitized = `${parts[0]}.${parts.slice(1).join("")}`;
    }

    setFormData((prev) => ({
      ...prev,
      [field]: sanitized,
    }));
  };


  const validate = () => {
    const newErrors = {};
    if (isCalibration) {
      if (!calibrationFormData.CALIBRATION_THRESHOLD) {
        newErrors.CALIBRATION_THRESHOLD = "Threshold is required";
      }
    } else {
      if (!formData.parameterName) newErrors.parameterName = "Parameter is required";
      
      if (formData.alarmMode === "STANDARD") {
        if (!formData.lowThreshold) newErrors.lowThreshold = "Low limit is required";
        if (!formData.highThreshold) newErrors.highThreshold = "High limit is required";
        
        // Add comparison check for standard mode
        if (formData.lowThreshold && formData.highThreshold) {
          if (parseFloat(formData.highThreshold) < parseFloat(formData.lowThreshold)) {
            newErrors.highThreshold = "High limit must be greater than low limit";
          }
        }
      } else if (formData.alarmMode === "HYSTERESIS") {
        if (!formData.hysParameterName) newErrors.hysParameterName = "Hysteresis Parameter is required";
        if (!formData.hysThreshold) newErrors.hysThreshold = "Hysteresis Threshold is required";
      }
    }
    setErrors(newErrors);
    return Object.keys(newErrors).length === 0;
  };

  const handleSubmit = async () => {
    if (!validate()) return;

    setIsSubmitting(true);
    if (!isCalibration) {
      const isStandard = formData.alarmMode === "STANDARD";
      const isHys = formData.alarmMode === "HYSTERESIS";

      const payload = {
        PID_SOFT_SETTING: {
          SLAVE_ID: slave?.SLAVE_ID,
          SLAVE_NO: slave?.SLAVE_NO,
          SLAVE_MAKE: slave?.SLAVE_MAKE,
          SLAVE_MODEL: slave?.SLAVE_MODEL,
          SOFT_ALARM: {
            ALARM_OUTPUT: "AL1",
            ALARM_PARAMETER_NAME: formData.parameterName,
            ALARM_LOW_THRESHOLD: isStandard ? formData.lowThreshold : "0",
            ALARM_HIGH_THRESHOLD: isStandard ? formData.highThreshold : "0",
            ALARM_ACTION: (isStandard || isHys) ? "ENABLE" : "DISABLE",
            ALARM_HYS_THRESHOLD_CHECK: isHys ? "true" : "false",
            ALARM_HYS_THRESHOLD_PAR_NAME: formData.hysParameterName || "",
            ALARM_HYS_THRESHOLD: isHys ? formData.hysThreshold : "0",
          },
        },
      };

      console.log("Alert Configuration Payload:", payload);

      try {
        const response = await axios.post(`${BASE_URL}/SOFT_SETTING`, payload);
        toast.success("ALERT CONFIGURED", {
          duration: 1500,
        });
        onClose();
      } catch (error) {
        toast.error(`Error: ${error.message}`, {
          duration: 2000,
        });
      } finally {
        setIsSubmitting(false);
      }
    } else {
      const payload = {
        PID_CALIBRATION_SETTING: {
          SLAVE_NO: slave?.SLAVE_NO,
          CALIBRATION_THRESHOLD: calibrationFormData.CALIBRATION_THRESHOLD || "",
        },
      };
      try {
        const response = await axios.post(`${BASE_URL}/SENSOR_CALIBRATION`, payload);
        toast.success("CALIBRATION CONFIGURED", {
          duration: 1500,
        });
        onClose();
      } catch (error) {
        toast.error("Failed to Configure Calibration", {
          duration: 1500,
        });
      } finally {
        setIsSubmitting(false);
      }
    }
  };

  return (
    <Portal>
      <div className="fixed inset-0 flex justify-center items-center bg-black/60 backdrop-blur-sm z-[9999] p-4 text-industrial-900">
        <div className="bg-white rounded-2xl shadow-2xl w-full max-w-md border border-industrial-100 overflow-hidden animate-in fade-in zoom-in duration-200">
          {/* Header */}
          <div className="bg-industrial-50 px-6 py-4 border-b border-industrial-200 flex justify-between items-center text-industrial-900">
            <div>
              <h2 className="text-lg font-bold text-industrial-900 tracking-tight uppercase">
                {isCalibration ? "Calibration Configuration" : "Alert Configuration"}
              </h2>
              <p className="text-[10px] text-industrial-500 font-semibold tracking-widest uppercase mt-0.5">
                SLAVE: <span className="text-orange-500">{slave?.SLAVE_NO}</span> | DEVICE: <span className="text-orange-500">{slave?.DEVICE_NAME || slave?.SLAVE_MAKE}</span>
                {slave?.CONTROLLER_PIN && (
                  <> | PIN: <span className="text-orange-500">{slave.CONTROLLER_PIN}</span></>
                )}
              </p>
            </div>
            <button
              onClick={onClose}
              className="p-1.5 hover:bg-industrial-200/50 rounded-lg transition-colors text-industrial-400 hover:text-industrial-900"
            >
              <X size={20} />
            </button>
          </div>

          {/* Body */}
          <div className="p-6 space-y-5">
            {isCalibration ? (
              <Input
                label="Calibration Threshold"
                type="number"
                placeholder="0.00"
                value={calibrationFormData.CALIBRATION_THRESHOLD}
                onChange={(e) => setCalibrationFormData({ ...calibrationFormData, CALIBRATION_THRESHOLD: e.target.value })}
                error={errors.CALIBRATION_THRESHOLD}
              />
            ) : (
              <>
                <Select
                  label="Select Parameter"
                  placeholder="-- Choose Parameter --"
                  options={paraOptions}
                  value={formData.parameterName}
                  onChange={(e) => setFormData({ ...formData, parameterName: e.target.value })}
                  error={errors.parameterName}
                />

                <div>
                  <label className="block text-xs font-bold text-industrial-500 uppercase tracking-wider mb-2">
                    Alarm Mode
                  </label>
                  <div className="flex bg-industrial-100 p-1 rounded-xl gap-1">
                    {[
                      { id: 'STANDARD', label: 'Standard' },
                      { id: 'HYSTERESIS', label: 'Hysteresis' },
                      { id: 'DISABLE', label: 'Disable' }
                    ].map((mode) => (
                      <button
                        key={mode.id}
                        onClick={() => setFormData({ ...formData, alarmMode: mode.id })}
                        className={`flex-1 py-2 rounded-lg text-[9px] font-bold tracking-widest transition-all uppercase ${formData.alarmMode === mode.id
                          ? 'bg-industrial-900 text-white shadow-md'
                          : 'text-industrial-400 hover:text-industrial-600'
                          }`}
                      >
                        {mode.label}
                      </button>
                    ))}
                  </div>
                </div>

                {formData.alarmMode === 'STANDARD' && (
                  <div className="grid grid-cols-2 gap-4 animate-in fade-in slide-in-from-top-1 duration-200">
                    <Input
                      label="Low Limit"
                      type="text"
                      placeholder="0.0"
                      value={formData.lowThreshold}
                      onChange={(e) => handleNumericChange("lowThreshold", e.target.value)}
                      error={errors.lowThreshold}
                    />
                    <Input
                      label="High Limit"
                      type="text"
                      placeholder="0.0"
                      value={formData.highThreshold}
                      onChange={(e) => handleNumericChange("highThreshold", e.target.value)}
                      error={errors.highThreshold}
                    />
                  </div>
                )}

                {formData.alarmMode === 'HYSTERESIS' && (
                  <div className="grid grid-cols-2 gap-4 animate-in fade-in slide-in-from-top-1 duration-200">
                    <Select
                      label="Hys Parameter"
                      placeholder="-- Select --"
                      options={paraOptions}
                      value={formData.hysParameterName}
                      onChange={(e) => setFormData({ ...formData, hysParameterName: e.target.value })}
                      error={errors.hysParameterName}
                    />
                    <Input
                      label="Hys Threshold"
                      type="text"
                      placeholder="0.0"
                      value={formData.hysThreshold}
                      onChange={(e) => handleNumericChange("hysThreshold", e.target.value)}
                      error={errors.hysThreshold}
                    />
                  </div>
                )}
              </>
            )}
          </div>

          {/* Footer */}
          <div className="p-6 bg-industrial-50/50 border-t border-industrial-100 flex gap-3">
            <Button
              label="CANCEL"
              variant="secondary"
              className="flex-1 !py-2.5"
              onClick={onClose}
            />
            <Button
              label={isSubmitting ? "UPDATING..." : "UPDATE SETTINGS"}
              variant="primary"
              className="flex-1 !py-2.5 shadow-lg shadow-orange-500/20"
              onClick={handleSubmit}
              disabled={isSubmitting}
            />
          </div>
        </div>
      </div>
    </Portal>
  );
};

export default AlertModal;
