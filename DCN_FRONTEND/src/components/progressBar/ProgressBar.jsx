import { useContext, useState } from "react";

const ProgressBar = ({ stepsData, currentStepTime, totalProfileTime }) => {

  // const [currentTotal ,setCurrentTotal ] = useState()

  const getSteps = () => {
    try {
      if (!stepsData || typeof stepsData !== "string") return [0, 0];

      const parts = stepsData.split("/").map((part) => part.trim());
      const currentStep = Math.max(0, parseInt(parts[0] || "0", 10) || 0);
      const totalSteps = Math.max(0, parseInt(parts[1] || "0", 10) || 0);
      return [currentStep, totalSteps];
    } catch (e) {
      console.error("Error parsing stepsData:", e);
      return [0, 0];
    }
  };

  const [currentStep, totalSteps] = getSteps();

  const timeToSeconds = (timeStr) => {
    try {
      if (!timeStr || typeof timeStr !== "string") return 0;
      const parts = String(timeStr).trim().split(":");
      if (parts.length !== 3) return 0;

      const hours = Math.max(0, parseInt(parts[0], 10) || 0);
      const minutes = Math.max(0, parseInt(parts[1], 10) || 0);
      const seconds = Math.max(0, parseInt(parts[2], 10) || 0);

      return hours * 3600 + minutes * 60 + seconds;
    } catch (e) {
      console.error("Error parsing time:", timeStr, e);
      return 0;
    }
  };

  const getCurrentStepProgress = () => {
    try {
      if (!currentStepTime)
        return { elapsed: "00:00:00", total: "00:00:00", progress: 0 };

      const times = String(currentStepTime).split("/").map((t) => t.trim());
      const elapsed = times[0] || "00:00:00";
      const total = times[1] || "00:00:00";

      const elapsedSec = timeToSeconds(elapsed);
      const totalSec = timeToSeconds(total);
      const progress = totalSec > 0 ? Math.min(100, (elapsedSec / totalSec) * 100) : 0;
      // setCurrentTotal(elapsed);

      return { elapsed, total, progress };
    } catch (e) {
      console.error("Error processing currentStepTime:", e);
      return { elapsed: "00:00:00", total: "00:00:00", progress: 0 };
    }
  };

  const getTotalProgress = () => {
    try {
      if (!totalProfileTime)
        return { elapsed: "00:00:00", total: "00:00:00", progress: 0 };

      const times = String(totalProfileTime).split("/").map((t) => t.trim());
      const elapsed = times[0] || "00:00:00";
      const total = times[1] || "00:00:00";

      const elapsedSec = timeToSeconds(elapsed);
      const totalSec = timeToSeconds(total);
      const progress = totalSec > 0 ? Math.min(100, (elapsedSec / totalSec) * 100) : 0;

      return { elapsed, total, progress };
    } catch (e) {
      console.error("Error processing totalProfileTime:", e);
      return { elapsed: "00:00:00", total: "00:00:00", progress: 0 };
    }
  };

  const { elapsed: currentElapsed, total: currentTotal, progress: currentStepProgress } = getCurrentStepProgress();
  const { elapsed: totalElapsed, total: totalDuration, progress: totalProgress } = getTotalProgress();


  return (
    <div className="w-full max-w-md mx-auto space-y-2">
      <div className="relative h-6 bg-gray-200 rounded-full overflow-hidden">
        <div
          className={`absolute h-full ${
            currentStep === totalSteps && currentElapsed === "END"
              ? "bg-green-500"
              : currentTotal === "00:00:00"
              ? "bg-white"
              : "bg-blue-500"
          } transition-all duration-300`}
          style={{ width: `${currentTotal === "00:00:00" ? 100 : currentStepProgress}%` }}
        />
        <div className="absolute inset-0 flex items-center justify-between px-3 text-xs text-black font-semibold">
          <span>STEPS : {stepsData}</span>
          <span className={stepsData === "RUNNING" ? "hidden" : ""}>
            {currentElapsed} / {currentTotal}
          </span>
          <span
            className={`${stepsData === "RUNNING" || currentElapsed === "END" ? "hidden" : ""}`}
          >
            {Math.round(currentStepProgress)}%
          </span>
          {currentElapsed === "END" && <span></span>}
        </div>
      </div>
      <div className="relative h-6 bg-gray-200 rounded-full overflow-hidden">
        <div
          className={`absolute h-full ${
            totalProgress === 100 ? "bg-green-500" : "bg-blue-500"
          } transition-all duration-300`}
          style={{ width: `${totalProgress}%` }}
        />
        <div className="absolute inset-0 flex items-center justify-between px-3 text-xs text-black font-semibold">
          <span>ELAPSED : </span>
          <span>{totalElapsed} / {totalDuration}</span>
          <span className={stepsData === "RUNNING" ? "hidden" : ""}>
            {Math.round(totalProgress)}%
          </span>
        </div>
      </div>
    </div>
  );
};

export default ProgressBar;