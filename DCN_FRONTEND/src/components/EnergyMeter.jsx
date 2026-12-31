import { useState, useEffect } from "react";
import Button from "./Button";
import AlertModal from "./AlertModal";
import BatchConfigureModal from "./GenericDeviceCard/BatchConfigureModal";
import BatchStopModal from "./GenericDeviceCard/BatchStopModal";
import axios from "axios";
import toast from "react-hot-toast";
import { BASE_URL } from "../config";

const EnergyMeter = ({ slave, DCN_NAME, selectedParams = [], isSelected = false }) => {
  const [showAlertModal, setShowAlertModal] = useState(false);
  const [showBatchModal, setShowBatchModal] = useState(false);
  const [showStopModal, setShowStopModal] = useState(false);
  const [currentIndex, setCurrentIndex] = useState(0);
  
  const [loadingAction, setLoadingAction] = useState(null);
  const [machineStarted, setMachineStarted] = useState(slave?.RUN_STOP_STATE === 0);
  const [loading, setLoading] = useState(false);

  // Sync state with incoming props
  useEffect(() => {
    setMachineStarted(slave?.RUN_STOP_STATE === 0);
  }, [slave?.RUN_STOP_STATE]);

  const handleStartStopClick = async () => {
    setLoading(true);
    setLoadingAction(machineStarted ? "stopping" : "starting");
    const DEVICE_STATE = {
      RUN_STOP_STATUS: machineStarted ? 1 : 0, 
      SLAVE_NO: slave?.SLAVE_NO, 
      SLAVE_ID: slave?.SLAVE_ID
    };

    try {
      const res = await axios.post(
        `${BASE_URL}/LIVE_DATA_DEVICE_STATE`,
        { DEVICE_STATE },
        { headers: { "Content-Type": "application/json" } }
      );

      toast.success(res?.data?.message || "CONTROL OUTPUT SUCCESSFUL");
      setMachineStarted(!machineStarted);
    } catch (error) {
      toast.error(error?.response?.data || "CONTROL OUTPUT FAILED");
    } finally {
      setLoading(false);
      setLoadingAction(null);
    }
  };

  console.log(`EnergyMeter Debug [${slave?.SLAVE_ID}] - slave:`, slave);
  console.log(`EnergyMeter Debug [${slave?.SLAVE_ID}] - selectedParams:`, selectedParams);

  // Helper to check if a parameter is selected
  const isParamSelected = (slideKey, paraKey) => {
    // If device is not selected in sidebar, show everything by default
    if (!isSelected) return true;
    
    // If device is selected, follow specific parameter filters if they exist
    if (!Array.isArray(selectedParams) || selectedParams.length === 0) {
      return true;
    }
    const key = `${slideKey}_${paraKey}`;
    return selectedParams.includes(key);
  };

  // Dynamically extract groups (slides) from the slave object
  const dynamicGroups = Object.keys(slave)
    .filter(key => key.startsWith('SLIDE_'))
    .sort((a, b) => {
      const numA = parseInt(a.split('_')[1]);
      const numB = parseInt(b.split('_')[1]);
      return numA - numB;
    })
    .map(key => {
      const slide = slave[key];
      const params = Object.keys(slide)
        .filter(pKey => pKey.startsWith('PARA_'))
        .sort((a, b) => {
          const numA = parseInt(a.split('_')[1]);
          const numB = parseInt(b.split('_')[1]);
          return numA - numB;
        })
        .map(pKey => {
          const [name, value, unit] = slide[pKey];
          return { name, value, unit, key: pKey, slideKey: key };
        })
        .filter(p => isParamSelected(key, p.key));

      return {
        header: slide.SLIDE_HEADER || key.replace('_', ' '),
        params: params,
        slideData: slide
      };
    });

  // Fallback if no slides found
  const groupsToUse = dynamicGroups.length > 0 ? dynamicGroups : [{ header: "NO DATA", params: [] }];

  const handlePrev = () => {
    setCurrentIndex((prev) => (prev === 0 ? groupsToUse.length - 1 : prev - 1));
  };

  const handleNext = () => {
    setCurrentIndex((prev) => (prev === groupsToUse.length - 1 ? 0 : prev + 1));
  };

  const currentGroup = groupsToUse[currentIndex];

  // Logic to find a primary readout (typically PARA_1) for the first slide
  const getPrimaryReadout = () => {
    if (currentIndex !== 0) return null;
    
    // Specifically return PARA_1 for the first slide as requested
    const firstSlideParams = groupsToUse[0].params;
    const p1 = firstSlideParams.find(p => p.key === 'PARA_1');
    
    // Note: p1 will be null if PARA_1 is filtered out
    return p1;
  };

  const primaryReadout = getPrimaryReadout();

  // Extract alert state robustly
  const alertState = slave.SOFT_ALARM_ALERT || 
                     (groupsToUse[0]?.slideData?.SOFT_ALARM_ALERT) || 
                     "ALERT_NORMAL";

  return (
    <>
      <div className="h-[410px] w-72 px-5 py-4 bg-gray-900 shadow-2xl border border-gray-800 relative flex flex-col justify-between rounded-2xl lg:scale-75 xl:scale-75 2xl:scale-100 text-white font-sans">
        <div
          className={`absolute inset-0 rounded-2xl transition-all duration-500 pointer-events-none ${
            alertState === "ALERT_NORMAL"
              ? "animate-pulse shadow-[0_0_40px_rgba(0,255,0,1)] ring-2 ring-green-500/20"
              : alertState === "ALERT_LOW"
                ? "animate-pulse shadow-[0_0_40px_rgba(255,255,0,0.8)] ring-2 ring-yellow-500/20"
                : alertState === "ALERT_HIGH"
                  ? "animate-pulse shadow-[0_0_40px_rgba(255,1,1,1)] ring-2 ring-red-500/20"
                  : ""
          }`}
        ></div>
        {/* Header */}
        <div className="flex flex-row justify-between items-center text-orange-500 font-bold mb-2">
          <div className="flex items-center gap-2">
            <div className={`w-1.5 h-1.5 rounded-full ${
              alertState === "ALERT_NORMAL" ? "bg-green-500 shadow-[0_0_8px_rgba(34,197,94,0.6)] animate-pulse" :
              alertState === "ALERT_LOW" ? "bg-yellow-500 shadow-[0_0_8px_rgba(234,179,8,0.6)] animate-pulse" :
              alertState === "ALERT_HIGH" ? "bg-red-500 shadow-[0_0_8px_rgba(239,68,68,0.6)] animate-pulse" :
              "bg-gray-600 opacity-30"
            }`}></div>
            <span className="text-[10px] uppercase tracking-[0.2em] opacity-80">{slave?.SLAVE_MAKE || "ENERGY METER"}</span>
          </div>
          <div className="flex items-center gap-1">
            <span className="text-[10px] uppercase tracking-wider">{slave?.DEVICE_NAME || "GENERIC"}</span>
            <span className="text-gray-500 text-[10px] bg-gray-800 px-1 rounded">[{slave?.SLAVE_ID || "0"}]</span>
          </div>
        </div>

        {/* Batch ID and Controller Pin */}
        <div className="flex flex-col items-center">
          <div className="flex items-center gap-2">
            <span className="text-lg font-bold text-white tracking-widest uppercase truncate max-w-[200px] drop-shadow-sm">
              {slave?.DEVICE_BATCH_ID && slave.DEVICE_BATCH_ID.trim() !== "" ? slave.DEVICE_BATCH_ID : "NO BATCH"}
            </span>
          </div>
          <div className="h-0.5 w-12 bg-orange-500/30 mt-1.5 rounded-full"></div>
        </div>

        {/* Content Area */}
        <div className="flex-grow flex flex-col py-1">
          {/* Product Info (Only on first slide) */}
          {currentIndex === 0 && (
            <div className="flex flex-col items-center gap-2 mt-2 mb-4">
              <div className="flex flex-row items-center gap-4">
                <div className="flex flex-col items-start">
                  <span className="text-[10px] text-gray-500 font-bold uppercase tracking-widest leading-none">Product</span>
                  <span className="text-[10px] text-white font-bold tracking-widest uppercase truncate max-w-[80px]">
                    {slave?.PRODUCT_NAME || "N/A"}
                  </span>
                </div>
                <div className="flex flex-col items-start border-l border-gray-800 pl-4">
                  <span className="text-[10px] text-gray-500 font-bold uppercase tracking-widest leading-none">Code</span>
                  <span className="text-[10px] text-white font-bold tracking-widest uppercase">
                    {slave?.PRODUCT_CODE || "N/A"}
                  </span>
                </div>
                {(() => {
                  const state = slave?.DEVICE_BATCH_STATE || "AVAILABLE";
                  const batchId = slave?.DEVICE_BATCH_ID;
                  const isReset = batchId === "CONFIG DISABLE " || state === "CONFIG_DISABLE";
                  const isConditionDisabled = slave?.RUN_STOP_STATE_CONDITION === "DISABLE";
                  
                  return (
                    <Button
                      onClick={() => isReset ? setShowStopModal(true) : handleStartStopClick()}
                      disabled={loadingAction || (isConditionDisabled && !isReset)}
                      variant={(isReset || isConditionDisabled) ? "gray" : machineStarted ? "red" : "green"}
                      className={`!px-3 !py-1 !text-[9px] !font-black !tracking-widest !rounded transition-all !uppercase ml-2 select-none 
                        ${isReset ? "!border-gray-500 hover:!shadow-gray-500/50" : ""}
                        ${(isConditionDisabled && !isReset) ? "cursor-not-allowed !border-gray-700 shadow-none" : ""}
                      `}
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
            </div>
          )}

          {/* Primary Readout (Voltage) */}
          {primaryReadout && (
            <div className="flex flex-row items-center justify-center gap-2 mb-4">
              <span className="text-5xl font-mono font-medium text-orange-500 tracking-tighter drop-shadow-[0_0_15px_rgba(249,115,22,0.2)]">
                {primaryReadout.value || "0.00"}
              </span>
              <div className="flex flex-col mb-1 gap-2 items-end">
                <span className="text-[11px] text-orange-500/60 font-black">{primaryReadout.unit}</span>
                <span className="text-[9px] font-bold text-gray-400 tracking-[0.15em] uppercase leading-none mb-1">
                  {primaryReadout.name.replace(/[:_]/g, " ")}
                </span>
              </div>
            </div>
          )}

          {/* Parameter List Section */}
          <div className={`flex flex-col gap-1.5 ${primaryReadout ? 'border-t border-gray-800/50 pt-3' : 'bg-gray-800/30 rounded-xl p-3 h-[240px] overflow-hidden'}`}>
            {!primaryReadout && (
               <span className="flex justify-center text-orange-500/80 uppercase tracking-[0.3em] text-[10px] font-black mb-3 border-b border-gray-700/50 pb-2">
               {currentGroup.header}
             </span>
            )}
            
            {currentGroup.params
              .filter(item => !primaryReadout || item.key !== primaryReadout.key)
              .map((item, idx) => (
                <div key={idx} className="flex justify-between items-center px-1 py-1">
                  <span className="text-[11px] font-bold text-gray-300 tracking-widest uppercase">
                    {item.name.replace(/_/g, " ")}
                  </span>
                  <div className="flex items-baseline gap-1.5">
                    <span className="text-orange-400/90 font-mono text-sm font-bold leading-none">
                      {item.value || "---"}
                    </span>
                    <span className="text-gray-300 text-[8px] font-bold uppercase tracking-tighter w-6">
                      {item.unit || ""}
                    </span>
                  </div>
                </div>
              ))}
          </div>
        </div>

        {/* Footer Navigation */}
        <div className="flex flex-row justify-between items-center gap-3 mt-4 pt-2 border-t border-gray-800">
          <button
            className="w-12 h-9 flex items-center justify-center bg-gray-800/80 hover:bg-gray-700 text-white rounded-xl border border-gray-700/50 transition-all active:scale-90"
            onClick={handlePrev}
          >
            <span className="font-black text-xs opacity-60">{"<"}</span>
          </button>

          <button
            className="flex-grow py-2.5 bg-gradient-to-br from-orange-400 to-orange-600 text-white text-[10px] font-black tracking-[0.2em] rounded-xl border border-gray-700/50 transition-all uppercase shadow-inner"
            onClick={() => setShowAlertModal(true)}
          >
            ALARM
          </button>

          <button
            className="w-12 h-9 flex items-center justify-center bg-gray-800/80 hover:bg-gray-700 text-white rounded-xl border border-gray-700/50 transition-all active:scale-90"
            onClick={handleNext}
          >
            <span className="font-black text-xs opacity-60">{">"}</span>
          </button>
        </div>
      </div>

      {/* Modals */}
      {showAlertModal && (
        <AlertModal
          slave={slave}
          onClose={() => setShowAlertModal(false)}
        />
      )}
      {showBatchModal && (
        <BatchConfigureModal
          slave={slave}
          DCN_NAME={DCN_NAME}
          onClose={() => setShowBatchModal(false)}
        />
      )}
      {showStopModal && (
        <BatchStopModal
          slave={slave}
          DCN_NAME={DCN_NAME}
          onClose={() => setShowStopModal(false)}
          initialAction={(slave?.DEVICE_BATCH_ID === "CONFIG DISABLE " || slave?.DEVICE_BATCH_STATE === "CONFIG_DISABLE") ? "RESET" : "STOP"}
        />
      )}

    </>
  );
};

export default EnergyMeter;
