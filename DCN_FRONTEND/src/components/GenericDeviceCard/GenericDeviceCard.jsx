import { useState, useEffect } from "react";
import Button from "../Button";
import WriteConfigtable from "../WriteConfigtable"; // Make sure this path is correct for your project structure
import AlertModal from "../AlertModal";
import { Megaphone, Bolt, Settings } from "lucide-react"; // Ensure you have this icon installed
import BatchConfigureModal from "./BatchConfigureModal";
import BatchStopModal from "./BatchStopModal";
import axios from "axios";
import toast from "react-hot-toast";
import { BASE_URL } from "../../config";

const GenericDeviceCard = ({ slave, DCN_NAME, selectedParams = [], isSelected = false }) => {
  const [showAlertModal, setShowAlertModal] = useState(false);
  const [showBatchModal, setShowBatchModal] = useState(false);
  const [showStopModal, setShowStopModal] = useState(false);
  const [isCalibration, setIsCalibration] = useState(false);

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

  console.log("slave data GenericDeviceCard : ", slave)
  const slides = slave.SLIDES || Object.keys(slave)
    .filter((key) => key.startsWith("SLIDE_"))
    .map((key) => slave[key]);

  // Robust alert state extraction
  const alertState = slave?.SOFT_ALARM_ALERT || 
                    slave?.SLIDE_1?.SOFT_ALARM_ALERT || 
                    slave?.SLIDE_1?.PARA_1?.SOFT_ALARM_ALERT ||
                    slave?.SLIDES?.[0]?.SOFT_ALARM_ALERT || 
                    "ALERT_NORMAL";

  const [currentIndex, setCurrentIndex] = useState(0);
  const [showWriteConfig, setShowWriteConfig] = useState(false);
  const [configData, setConfigData] = useState([]);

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

  const handlePrev = () => {
    setCurrentIndex((prevIndex) => (prevIndex === 0 ? slides.length - 1 : prevIndex - 1));
  };

  const handleNext = () => {
    setCurrentIndex((prevIndex) => (prevIndex === slides.length - 1 ? 0 : prevIndex + 1));
  };

  const handleConfigSubmit = (newConfigData) => {
    setConfigData(newConfigData);
    console.log("Config submitted:", newConfigData);
  };

  const currentSlide = slides[currentIndex];
  const isDefaultSlide = currentSlide?.SLIDE_HEADER === "DEFAULT";

  console.log("alert state : ", alertState)

  return (
    <>
      <div className="h-[410px] w-72 px-5 py-4 bg-gray-900 shadow-2xl border border-gray-800 relative flex flex-col justify-between rounded-2xl lg:scale-75 xl:scale-75 2xl:scale-100 text-white font-sans">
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
        {/* Header - Industrial Style */}
        <div className="flex flex-row justify-between items-center text-orange-500 font-bold mb-2">
          <span className="text-[10px] uppercase tracking-[0.2em] opacity-80">{slave?.SLAVE_MAKE || "SELEC"}</span>
          <div className="flex items-center gap-1">
            <span className="text-[10px] uppercase tracking-wider">{slave?.SLAVE_MODEL || "EM2M"}</span>
            <span className="text-gray-500 text-[10px] bg-gray-800 px-1 rounded">[{slave?.SLAVE_ID || "6"}]</span>
          </div>
        </div>

        {/* Top Center - Batch ID and Controller Pin */}
        <div className="flex flex-col items-center">
          <div className="flex items-center gap-2">
            <span className="text-lg font-bold text-white tracking-widest uppercase truncate max-w-[200px] drop-shadow-sm">
              {slave?.DEVICE_BATCH_ID && slave.DEVICE_BATCH_ID.trim() !== "" ? slave.DEVICE_BATCH_ID : "NO BATCH"}
            </span>
          </div>
          <div className="h-0.5 w-12 bg-orange-500/30 mt-1.5 rounded-full"></div>
        </div>

        {/* Main Content Area */}
        <div className="flex-grow flex flex-col py-1 overflow-hidden">
          {/* Top Section - Product info and State button (Only on first slide) */}
          {currentIndex === 0 && (
            <div className="flex flex-col items-center gap-2 mt-1 mb-2">
              <div className="flex flex-row items-center gap-6">
                <div className="flex flex-col items-start">
                  <span className="text-[10px] text-gray-500 font-bold uppercase tracking-widest">Product</span>
                  <span className="text-[10px] text-white font-bold tracking-widest uppercase truncate whitespace-nowrap">
                    {slave?.PRODUCT_NAME || "N/A"}
                  </span>
                </div>
                <div className="flex flex-col items-start text-industrial-900">
                  <span className="text-[10px] text-gray-500 font-bold uppercase tracking-widest leading-none mb-1">Code</span>
                  <span className="text-[10px] text-white font-bold tracking-widest uppercase">
                    {slave?.PRODUCT_CODE || "N/A"}
                  </span>
                </div>
                {(() => {
                  const state = slave?.DEVICE_BATCH_STATE || "AVAILABLE";
                  const batchId = slave?.DEVICE_BATCH_ID;
                  const isReset = batchId === "CONFIG DISABLE " || state === "CONFIG_DISABLE";
                  const isAvailable = state === "AVAILABLE";
                  const isConditionDisabled = slave?.RUN_STOP_STATE_CONDITION === "DISABLE";
                  
                  let btnLabel = "AVAILABLE";
                  let btnVariant = "orange";
                  let btnDisabled = false;
                  let btnOnClick = () => {};

                  if (isReset) {
                    btnLabel = "RESET";
                    btnVariant = "gray";
                    btnOnClick = () => setShowStopModal(true);
                  } else if (isConditionDisabled) {
                    btnLabel = "DISABLED";
                    btnVariant = "gray";
                    btnDisabled = true;
                  } else if (isAvailable) {
                    btnLabel = "AVAILABLE";
                    btnVariant = "orange";
                    btnDisabled = true; // User preference: show state, but no action on AVAILABLE
                  } else {
                    if (loading) {
                      btnLabel = loadingAction === "starting" ? "STARTING..." : "STOPPING...";
                      btnDisabled = true;
                    } else if (machineStarted) {
                      btnLabel = "STOP";
                      btnVariant = "red";
                      btnOnClick = handleStartStopClick;
                    } else {
                      btnLabel = "START";
                      btnVariant = "green";
                      btnOnClick = handleStartStopClick;
                    }
                  }

                  return (
                    <Button
                      onClick={btnOnClick}
                      disabled={btnDisabled}
                      variant={btnVariant}
                      className={`!px-3 !py-1 !text-[9px] !font-black !tracking-widest !rounded transition-all !uppercase ml-2 select-none 
                        ${isReset ? "!border-gray-500 hover:!shadow-gray-500/50" : ""}
                        ${(btnDisabled && !isAvailable) ? "cursor-not-allowed !border-gray-700 shadow-none" : ""}
                      `}
                      label={btnLabel}
                    />
                  );
                })()}
              </div>
            </div>
          )}

          {isDefaultSlide ? (
            <div className="flex-grow flex flex-col justify-between">
              {/* Display for Primary Readout (PARA_1 or first Parameter) */}
              {(() => {
                const p1Data = currentSlide.PARA_1;
                if (!p1Data || !isParamSelected(currentIndex, 'PARA_1')) return null;
                
                const p1 = Array.isArray(p1Data) 
                  ? { name: p1Data[0], value: p1Data[1], unit: p1Data[2] } 
                  : p1Data;

                return (
                  <div className="flex flex-row items-baseline justify-center gap-2 mt-2">
                    <span className="text-5xl font-mono font-medium text-orange-500 tracking-tighter drop-shadow-[0_0_15px_rgba(249,115,22,0.2)]">
                      {p1?.value || "0.00"}
                    </span>
                    <div className="flex flex-col ml-1 min-w-[60px] h-full justify-center">
                      <span className="text-[10px] font-black text-orange-500 tracking-widest leading-none mb-1">
                        {p1?.unit || ""}
                      </span>
                      <span className="text-[8px] font-black text-gray-500 tracking-widest uppercase leading-none opacity-80">
                        {p1?.name?.replace(/[:_]/g, " ") || "VOLTAGE"}
                      </span>
                    </div>
                  </div>
                );
              })()}

              {/* Secondary Parameters (PARA_1, PARA_2, PARA_3, PARA_4) in list format */}
              <div className="grid grid-cols-1 gap-1.5 border-t border-b border-gray-800/50 py-3 my-2">
                {(currentSlide.PARAMETERS || [currentSlide.PARA_1, currentSlide.PARA_2, currentSlide.PARA_3, currentSlide.PARA_4, currentSlide.PARA_5])
                  .map((p, idx) => {
                    const param = Array.isArray(p) ? { name: p[0], value: p[1], unit: p[2], key: `PARA_${idx + 1}` } : p;
                    const paraKey = param?.key || `PARA_${idx + 1}`;
                    
                    // Skip if not selected
                    if (!isParamSelected(currentIndex, paraKey)) return null;
                    
                    // Skip PARA_1 in DEFAULT slide list since it's the primary readout
                    if (isDefaultSlide && (paraKey === 'PARA_1' || idx === 0)) return null;
                    
                    return param ? (
                      <div key={idx} className="flex justify-between items-center px-2">
                        <span className="text-[12px] font-bold text-gray-500 tracking-widest uppercase truncate max-w-[120px]">
                          {param.name?.replace(/[:_]/g, " ")}
                        </span>
                        <div className="flex items-baseline gap-1.5">
                          <span className="text-orange-400/90 font-mono text-xs font-bold leading-none">{param.value}</span>
                          <span className="text-gray-500 text-[8px] font-bold uppercase tracking-tighter">{param.unit}</span>
                        </div>
                      </div>
                    ) : null;
                  })}
              </div>
            </div>
          ) : (
            /* List view for other slides */
            <div className={`flex-grow flex flex-col gap-1 bg-gray-800/50 backdrop-blur-sm text-gray-300 w-full rounded-xl border border-gray-800 p-3 overflow-y-auto mb-2 custom-scrollbar ${currentIndex === 0 ? "h-[180px]" : "h-[220px]"}`}>
              <span className="flex justify-center text-orange-500/80 uppercase tracking-[0.3em] text-[10px] font-black mb-3 border-b border-gray-700/50 pb-2">
                {currentSlide?.SLIDE_HEADER}
              </span>
              {(currentSlide?.PARAMETERS || Object.entries(currentSlide || {})
                .filter(([key]) => key.startsWith("PARA_"))
                .map(([key, p]) => {
                  const param = Array.isArray(p) ? { name: p[0], value: p[1], unit: p[2] } : p;
                  return { ...param, key };
                }))
                .map((param, index) => {
                  if (!param || !isParamSelected(currentIndex, param.key)) return null;
                  
                  return (
                    <div key={index} className="flex flex-row justify-between items-center py-1.5 rounded-lg">
                      <span className="text-[10px] text-gray-500 font-black tracking-widest uppercase">{param.name?.replace(" :", "")}</span>
                      <div className="flex items-baseline gap-1.5">
                        <span className="text-orange-400 font-mono text-sm font-bold">{param.value}</span>
                        <span className="text-gray-600 text-[9px] font-black uppercase tracking-tighter">{param.unit}</span>
                      </div>
                    </div>
                  );
                })}
            </div>
          )}
        </div>

        {/* Footer Navigation & Actions */}
        <div className="flex flex-row justify-between items-center gap-3 mt-4 pt-2 border-t border-gray-800">
          <button
            className="w-12 h-9 flex items-center justify-center bg-gray-800/80 hover:bg-gray-700 text-white rounded-xl border border-gray-700/50 transition-all active:scale-90"
            onClick={handlePrev}
          >
            <span className="font-black text-xs opacity-60">{"<"}</span>
          </button>

          <button
            className="flex-grow py-2.5 bg-gradient-to-br from-orange-400 to-orange-600 text-white text-[10px] font-black tracking-[0.2em] rounded-xl border border-gray-700/50 transition-all uppercase shadow-inner"
            onClick={() => {
              setIsCalibration(false);
              setShowAlertModal(true);
            }}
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

      {showWriteConfig && (
        <WriteConfigtable
          selectedDevice={slave}
          onConfigSubmit={handleConfigSubmit}
          onClose={() => setShowWriteConfig(false)}
          initialConfig={configData}
          isEditing={configData.length > 0}
        />
      )}
      {showAlertModal && (
        <AlertModal
          slave={slave}
          isCalibration={isCalibration}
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

export default GenericDeviceCard;