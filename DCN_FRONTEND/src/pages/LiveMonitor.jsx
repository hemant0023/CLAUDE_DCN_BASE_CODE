import { useState } from "react";
import { useSelector } from "react-redux";
import { useLiveStatusContext } from "../context/LiveStatusContext";
import DeviceSidebar from "../components/GraphSidebar/DeviceSidebar";
import LiveGraph from "../components/GraphSidebar/Graph";
import LoadingIcon from "../components/LoadingIcon"


const LiveMonitor = () => {
  const { rawData: data, loading, error } = useSelector((state) => state.liveData);
  const { selectedSlaves } = useLiveStatusContext();
  const [isPaused, setIsPaused] = useState(false);

  // Note: Global polling is now handled in Main.jsx



  if (!data || Object.keys(data).length === 0) return <div className="flex justify-center items-center text-red-400 mt-10 font-bold"><LoadingIcon /></div>
  if (error) {
    return <div className="flex justify-center items-center text-red-400 mt-10 font-bold">FAILED TO GET GRAPH DATA</div>
  }


  return (
    <div className="flex flex-row h-full">
      <DeviceSidebar className=" h-full bg-gray-200 p-4" />

      <div className="w-full  p-4 flex justify-center items-center ">

        {selectedSlaves?.length === 0 ? <span className="text-orange-500 font-bold text-xl">SELECT DEVICES TO VIEW GRAPH</span> : <LiveGraph isPaused={isPaused} setIsPaused={setIsPaused} />}



      </div>
    </div>
  );
};

export default LiveMonitor;

