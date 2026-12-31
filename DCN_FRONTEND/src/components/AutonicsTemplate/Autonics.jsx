import React, { useState, useEffect } from "react";
import LoadingIcon from "../LoadingIcon";
import SetSV from "../SetSV";
import Button from "../Button";
import AlertModal from "../AlertModal";
import toast from "react-hot-toast";
import axios from "axios";
import { BASE_URL } from "../../config";
import ProgressBar from "../progressBar/ProgressBar";
import BatchStopModal from "../GenericDeviceCard/BatchStopModal";

const Autonics = ({ slave, DCN_NAME, selectedParams = [], isSelected = false }) => {
  const [showSetSV, setShowSetSV] = useState(false);
  const [showAlertModal, setShowAlertModal] = useState(false);
  const [showStopModal, setShowStopModal] = useState(false);
  const [loadingAction, setLoadingAction] = useState(null);
  const [machineStarted, setMachineStarted] = useState(slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE === 0);
  const [loading, setLoading] = useState(false);
  const [currentSlide, setCurrentSlide] = useState(1);

  // Helper to check if a parameter is selected
  const isParamSelected = (slideIndex, paraKey) => {
    // If device is not selected in sidebar, show everything by default
    if (!isSelected) return true;
    
    // If device is selected, follow specific parameter filters if they exist
    if (!Array.isArray(selectedParams) || selectedParams.length === 0) {
      return true;
    }
    const key = `SLIDE_${slideIndex + 1}_${paraKey}`;
    return selectedParams.includes(key);
  };

  useEffect(() => {
    setMachineStarted(slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE === 0);
  }, [slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE]);

  const slides = Object.keys(slave)
    .filter(key => key.startsWith("SLIDE_"))
    .sort((a, b) => parseInt(a.split("_")[1]) - parseInt(b.split("_")[1]))
    .map(key => slave[key])
    .filter(Boolean);

  const nextSlide = () => setCurrentSlide((prev) => (prev < slides.length ? prev + 1 : 1));
  const prevSlide = () => setCurrentSlide((prev) => (prev > 1 ? prev - 1 : slides.length));

  const handleStartStopClick = async () => {
    setLoading(true);
    setLoadingAction(machineStarted ? "stopping" : "starting");
    const DEVICE_STATE = {
      RUN_STOP_STATUS: machineStarted ? 1 : 0, SLAVE_NO: slave?.SLAVE_NO, SLAVE_ID: slave?.SLAVE_ID
    }

    try {
      const res = await axios.post(
        `${BASE_URL}/LIVE_DATA_DEVICE_STATE`,
        { DEVICE_STATE },
        { headers: { "Content-Type": "application/json" } }
      );

      toast.success(res?.data?.message || "CONTROL OUTPUT SUCCESSFUL");
      setMachineStarted(!machineStarted);
    } catch (error) {
      toast.error(error.response?.data || "CONTROL OUTPUT FAILED");
    } finally {
      setLoading(false);
      setLoadingAction(null);
    }
  };

  const getStyle = (indicator, slideIndex, paraKey) => {
    if (!isParamSelected(slideIndex, paraKey)) return "hidden";
    return indicator === 1 ? "text-white font-bold drop-shadow-[0_0_8px_rgba(255,255,255,0.8)]" : "text-gray-600 font-bold";
  };


  const alertState = slave?.SOFT_ALARM_ALERT || 
                    slave?.SLIDE_1?.SOFT_ALARM_ALERT || 
                    slave?.SLIDE_1?.PARA_1?.SOFT_ALARM_ALERT ||
                    "ALERT_NORMAL";

  return (
    <>
      <div className="h-[410px] w-72 px-5 py-4 bg-gray-900 shadow-xl border border-gray-800 relative flex flex-col justify-between rounded-xl lg:scale-75 xl:scale-75 2xl:scale-100 text-white font-sans">
        <div
          className={`absolute inset-0 rounded-2xl pointer-events-none transition-all duration-500 ${
            alertState === "ALERT_NORMAL"
              ? "animate-pulse shadow-[0_0_40px_rgba(0,255,0,1)]"
              : alertState === "ALERT_LOW"
                ? "animate-pulse shadow-[0_0_40px_rgba(255,255,0,0.8)]"
                : alertState === "ALERT_HIGH"
                  ? "animate-pulse shadow-[0_0_40px_rgba(255,1,1,1)]"
                  : ""
          }`}
        ></div>
        <div className="flex flex-row justify-between items-center text-orange-500 font-bold ">
          <div className="flex items-center gap-2">
            <span className="text-[10px] uppercase tracking-widest">{slave?.SLAVE_MAKE || "AUTONICS"}</span>
            <span className="text-[10px] uppercase tracking-widest">{slave?.SLAVE_MODEL || "TM4"}</span>
          </div>
          <div className="flex flex-row gap-1 justify-between items-center text-orange-500">
            <span className="text-[10px] uppercase tracking-widest">{slave?.DEVICE_NAME}</span> 
            <span className="text-gray-400 text-xs">[{slave?.SLAVE_ID}]</span>
          </div>
        </div>
        
        <div className="relative p-2 flex flex-col items-center">
          <div className="flex items-center gap-2">
            <p className="text-lg font-bold text-white tracking-widest uppercase truncate max-w-[200px] drop-shadow-sm">
              {slave?.DEVICE_BATCH_ID && slave.DEVICE_BATCH_ID.trim() !== "" ? slave.DEVICE_BATCH_ID : "NO BATCH"}
            </p>
          </div>
          <div className="h-0.5 w-12 bg-orange-500/30 mt-1.5 rounded-full"></div>
        </div>

        {!slides.length ? (
          <div className="flex items-center justify-center flex-grow">
            <LoadingIcon color="orange" />
          </div>
        ) : slides[currentSlide - 1]?.SLIDE_HEADER === "DEFAULT" ? (
            <div className="flex flex-col justify-between py-2 rounded h-[240px] w-full">
              {/* PV Section with vertical indicators */}
              <div className="flex flex-row items-start justify-between mb-2 h-20">
                {/* Vertical indicators on the left */}
                <div className="flex flex-col justify-center text-white font-bold text-xs gap-3">
                  <span className={getStyle(slave?.SLIDE_1?.PARA_1?.INDICATOR_OUT_1, 0, 'PARA_1')}>OUT1</span>
                  <span className={getStyle(slave?.SLIDE_1?.PARA_1?.INDICATOR_OUT_2, 0, 'PARA_1')}>OUT2</span>
                  <span className={getStyle(slave?.SLIDE_1?.PARA_1?.INDICATOR_AL1, 0, 'PARA_1')}>AL1</span>
                  <span className={getStyle(slave?.SLIDE_1?.PARA_1?.INDICATOR_AL2, 0, 'PARA_1')}>AL2</span>
                </div>

                {/* PV Value and label */}
                <div className="flex flex-col items-center">
                  {isParamSelected(0, 'PARA_1') && (
                    <div className="flex flex-row gap-4 items-center">
                      <span className="text-orange-500 text-5xl font-mono tracking-tight text-center drop-shadow-[0_0_12px_rgba(249,115,22,0.3)]">
                        {slave?.SLIDE_1?.PARA_1?.PARAMETER_VALUE || "0.0"}
                      </span>
                      <div className="flex flex-col items-center gap-2">
                        <span className="text-gray-400 font-bold mt-2 ml-2 tracking-widest text-[10px]">PV</span>
                        <span className="text-orange-500 font-semibold">
                          {slave?.SLIDE_1?.PARA_1?.INDICATOR_UNIT === 0 ? "°C" : ""}
                        </span>
                      </div>
                    </div>
                  )}
                  <div className="font-bold w-full">
                    <div className="flex justify-center flex-row items-center gap-1 mt-2">
                      {isParamSelected(0, 'PARA_1') && (
                        <div className="text-orange-500/80 font-mono text-3xl text-center flex-grow mr-4">
                          {slave?.SLIDE_1?.PARA_1?.SET_VALUE || "00"}/
                          {slave?.SLIDE_2?.PARA_5?.[1] ?? "00"}
                        </div>
                      )}
                    </div>
                  </div>
                </div>
              </div>

              <div className="flex flex-row justify-center items-center h-8 my-2 mt-8 gap-4">
                {(() => {
                  const isReset = slave?.DEVICE_BATCH_STATE === "CONFIG_DISABLE";
                  const isConditionDisabled = slave?.SLIDE_1?.PARA_1?.RUN_STOP_STATE_CONDITION === "DISABLE";
                  
                  return (
                    <Button
                      variant={(isReset || isConditionDisabled) ? "gray" : machineStarted ? "red" : "green"}
                      className={`text-[10px] tracking-widest font-bold w-24 rounded py-2 shadow-none border transition-all duration-200
                        ${isReset
                        ? "!text-white !border-gray-500 hover:!shadow-gray-500/50 drop-shadow-[0_0_8px_rgba(107,114,128,0.4)]"
                        : isConditionDisabled
                          ? "cursor-not-allowed !border-gray-700 shadow-none"
                          : "!text-white border-transparent shadow-lg"
                      }`}
                      disabled={loadingAction || (isConditionDisabled && !isReset)}
                      onClick={() => isReset ? setShowStopModal(true) : handleStartStopClick()}
                      label={isReset
                        ? "RESET"
                        : isConditionDisabled
                          ? "DISABLED"
                          : loading
                            ? loadingAction === "starting"
                              ? "STARTING..."
                              : "STOPPING..."
                            : machineStarted
                              ? "STOP"
                              : "START"}
                    />
                  );
                })()}
              </div>

              <div className="my-2">
                <ProgressBar
                  stepsData={slave?.SLIDE_2?.PARA_3?.[1] ?? null}
                  currentStepTime={slave?.SLIDE_2?.PARA_4?.[1] ?? 0}
                  totalProfileTime={slave?.SLIDE_2?.PARA_6?.[1] ?? 0}
                />
              </div>
            </div>
          ) : (
          <div className="flex-grow flex flex-col mt-2 bg-gray-800/50 backdrop-blur-sm text-gray-300 h-[240px] w-full rounded-xl border border-gray-800 p-3 overflow-hidden mb-2">
            <span className="flex justify-center text-orange-500/80 uppercase tracking-[0.3em] text-[10px] font-black mb-3 border-b border-gray-700/50 pb-2">
              {slides[currentSlide - 1]?.SLIDE_HEADER}
            </span>
            {Object.entries(slides[currentSlide - 1] || {})
              .filter(([key]) => key.startsWith("PARA_"))
              .map(([key, param], index) => {
                if (!isParamSelected(currentSlide - 1, key)) return null;
                
                return Array.isArray(param) && param.length === 3 ? (
                  <div key={index} className="flex flex-row justify-between items-center py-1.5 rounded-lg">
                    <span className="text-[10px] text-gray-300 font-black tracking-widest uppercase">{param[0]?.replace(" :", "")}</span>
                    <div className="flex items-baseline gap-1.5">
                      <span className="text-orange-400 font-mono text-xs font-bold">{param[1]}</span>
                      <span className="text-gray-300 text-[8px] font-black uppercase tracking-tighter">{param[2]}</span>
                    </div>
                  </div>
                ) : null;
              })}
          </div>
        )}

        <div className="flex justify-between mt-4 pt-2 border-t border-gray-800 gap-2">
          <Button 
            label="<" 
            className="w-12 h-9 flex items-center justify-center font-bold !bg-gray-800/80 hover:!bg-gray-700 !bg-none text-white rounded-xl border !border-gray-700/50 shadow-none transition-all active:scale-90" 
            onClick={prevSlide} 
            variant="secondary" 
          />
          <Button 
                  label="ALARM" 
                  className="flex-grow py-2.5 bg-gradient-to-br from-orange-400 to-orange-600 text-white text-[10px] font-black tracking-[0.2em] rounded-xl border border-gray-700/50 transition-all uppercase shadow-inner"
                  onClick={() => setShowAlertModal(true)} 
                />
          <Button 
            label=">" 
            className="w-12 h-9 flex items-center justify-center font-bold !bg-gray-800/80 hover:!bg-gray-700 !bg-none text-white rounded-xl border !border-gray-700/50 shadow-none transition-all active:scale-90" 
            onClick={nextSlide} 
            variant="secondary" 
          />
        </div>
      </div>

      {showAlertModal && (
        <AlertModal
          slave={slave}
          onClose={() => setShowAlertModal(false)}
        />
      )}
      {showSetSV && (
        <SetSV
          selectedSlaveId={slave?.SLAVE_ID}
          selectedSlaveNo={slave?.SLAVE_NO}
          deviceName={slave?.DEVICE_NAME}
          slaveMake={slave?.SLAVE_MAKE}
          slaveModel={slave?.SLAVE_MODEL}
          decimalPointInteger={slave?.DECIMAL_POINT_INTEGER}
          setShowSetSV={setShowSetSV}
          DCN_Name={DCN_NAME}
          setValueHigh={slave?.SET_VALUE_HIGH || 1000}
          setValueLow={slave?.SET_VALUE_LOW || 0}
          batchId={slave?.DEVICE_BATCH_ID}
        />
      )}
      {showStopModal && (
        <BatchStopModal
          slave={slave}
          DCN_NAME={DCN_NAME}
          onClose={() => setShowStopModal(false)}
          initialAction="RESET"
        />
      )}
    </>
  );
};

export default Autonics;
