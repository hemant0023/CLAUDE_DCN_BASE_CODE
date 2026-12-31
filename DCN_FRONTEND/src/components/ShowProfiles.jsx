import { useEffect, useState, useMemo } from "react";
import { useDispatch, useSelector } from "react-redux";
import { fetchProfiles, saveProfiles, deleteProfile } from "../features/profiles/profilesSlice";
import { Button } from "./ui";
import { Line } from "react-chartjs-2";
import {
  Chart as ChartJS,
  LineElement,
  PointElement,
  CategoryScale,
  LinearScale,
  Tooltip,
  Legend,
  Filler,
} from "chart.js";

ChartJS.register(LineElement, PointElement, CategoryScale, LinearScale, Tooltip, Legend, Filler);

/**
 * Convert total seconds to a human-readable string: HHh MMm SSs
 * Omits zero-value parts (e.g. 3600 → "1h 0m 0s")
 */
const formatDelay = (totalSeconds) => {
  const sec = Number(totalSeconds);
  if (isNaN(sec) || sec < 0) return "0s";
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = sec % 60;
  const parts = [];
  if (h > 0) parts.push(`${h}h`);
  if (m > 0 || h > 0) parts.push(`${m}m`);
  parts.push(`${s}s`);
  return parts.join(" ");
};

/**
 * Build chart data for a step-profile graph.
 * X-axis: cumulative time labels, Y-axis: SV target values.
 * Each step is represented as a flat segment spanning its delay duration.
 */
const buildProfileChartData = (steps) => {
  const labels = [];
  const dataPoints = [];
  let cumulativeTime = 0;

  // Start point
  labels.push(formatDelay(0));
  dataPoints.push(Number(steps[0]?.SV) || 0);

  steps.forEach((step) => {
    const sv = Number(step.SV) || 0;
    const delay = Number(step.DELAY) || 0;

    // Start of this step (same cumulative time, new SV)
    labels.push(formatDelay(cumulativeTime));
    dataPoints.push(sv);

    // End of this step (after delay duration, same SV)
    cumulativeTime += delay;
    labels.push(formatDelay(cumulativeTime));
    dataPoints.push(sv);
  });

  return { labels, dataPoints, totalTime: cumulativeTime };
};

const ShowProfiles = ({ onOpenForm }) => {
  const dispatch = useDispatch();
  const { profiles, loading } = useSelector((state) => state.profiles);

  const [isDeleteModalOpen, setIsDeleteModalOpen] = useState(false);
  const [profileIndex, setProfileIndex] = useState(null);
  const [profileName, setProfileName] = useState("");
  
  const [viewDetailsIndex, setViewDetailsIndex] = useState(null);

  useEffect(() => {
    dispatch(fetchProfiles());
  }, [dispatch]);

  const handleRemove = (index, name) => {
    setIsDeleteModalOpen(true);
    setProfileName(name);
    setProfileIndex(index);
  };

  const handleViewDetails = (index) => {
    setViewDetailsIndex(index);
  };

  // Memoize chart data for the currently viewed profile
  const chartData = useMemo(() => {
    if (viewDetailsIndex === null || !profiles[viewDetailsIndex]) return null;
    const steps = profiles[viewDetailsIndex].steps;
    if (!steps || steps.length === 0) return null;
    const { labels, dataPoints, totalTime } = buildProfileChartData(steps);
    return {
      data: {
        labels,
        datasets: [
          {
            label: "SV Target",
            data: dataPoints,
            borderColor: "#f97316",
            backgroundColor: "rgba(249, 115, 22, 0.08)",
            borderWidth: 2,
            pointBackgroundColor: "#f97316",
            pointBorderColor: "#fff",
            pointBorderWidth: 2,
            pointRadius: 4,
            pointHoverRadius: 6,
            fill: true,
            tension: 0,
            stepped: false,
          },
        ],
      },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        plugins: {
          legend: { display: false },
          tooltip: {
            backgroundColor: "#1a1a2e",
            titleFont: { size: 10, weight: "bold" },
            bodyFont: { size: 10 },
            padding: 8,
            cornerRadius: 6,
          },
        },
        scales: {
          x: {
            title: {
              display: true,
              text: "TIME",
              font: { size: 9, weight: "bold" },
              color: "#9ca3af",
            },
            ticks: { font: { size: 8 }, color: "#9ca3af", maxRotation: 45 },
            grid: { color: "rgba(0,0,0,0.04)" },
          },
          y: {
            title: {
              display: true,
              text: "SV TARGET",
              font: { size: 9, weight: "bold" },
              color: "#9ca3af",
            },
            ticks: { font: { size: 9 }, color: "#9ca3af" },
            grid: { color: "rgba(0,0,0,0.04)" },
            beginAtZero: true,
          },
        },
      },
      totalTime,
    };
  }, [viewDetailsIndex, profiles]);

  return (
    <div className="space-y-6">
      {/* Delete Confirmation Modal */}
      {isDeleteModalOpen && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm animate-in fade-in duration-200">
           <div className="bg-white rounded-xl shadow-2xl max-w-sm w-full p-6 animate-in zoom-in-95 duration-200">
             <h3 className="text-lg font-black text-industrial-900 uppercase mb-2">Delete Profile</h3>
             <p className="text-industrial-600 mb-6 font-medium">Are you sure you want to delete "{profileName}"?</p>
             <div className="flex gap-3 mt-8">
               <Button variant="secondary" label="CANCEL" onClick={() => setIsDeleteModalOpen(false)} className="flex-1" />
               <Button variant="danger" label="DELETE" onClick={() => { dispatch(deleteProfile(profileIndex)); setIsDeleteModalOpen(false); }} className="flex-1 bg-red-600 hover:bg-red-700 text-white" />
             </div>
           </div>
        </div>
      )}

      {/* Details Viewer Modal */}
      {viewDetailsIndex !== null && profiles[viewDetailsIndex] && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm animate-in fade-in duration-200">
           <div className="bg-white rounded-xl shadow-2xl max-w-lg w-full p-6 animate-in zoom-in-95 duration-200 relative overflow-hidden">
             <div className="absolute top-0 left-0 w-full h-1 bg-gradient-to-r from-orange-500/0 via-orange-500/50 to-orange-500/0"></div>
             <div className="flex justify-between items-center mb-4">
               <h3 className="text-lg font-black text-industrial-900 uppercase tracking-widest">{profiles[viewDetailsIndex].profileName}</h3>
               <button onClick={() => setViewDetailsIndex(null)} className="text-gray-400 hover:text-orange-500 font-bold p-1 transition-colors">X</button>
             </div>

             {/* Total Duration Badge */}
             {chartData && (
               <div className="mb-4 flex items-center gap-2">
                 <span className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest">Total Duration:</span>
                 <span className="text-xs font-black text-orange-600 bg-orange-50 px-2 py-0.5 rounded-md border border-orange-200">
                   {formatDelay(chartData.totalTime)}
                 </span>
               </div>
             )}
             
             <div className="max-h-[30vh] overflow-y-auto border-2 border-industrial-100 rounded-lg custom-scrollbar">
               <table className="w-full text-center">
                 <thead className="bg-industrial-50 sticky top-0 border-b-2 border-industrial-100">
                   <tr>
                     <th className="p-3 text-[10px] font-black tracking-wider text-industrial-500 uppercase">STEP</th>
                     <th className="p-3 text-[10px] font-black tracking-wider text-industrial-500 uppercase">SV TARGET</th>
                     <th className="p-3 text-[10px] font-black tracking-wider text-industrial-500 uppercase">DELAY</th>
                   </tr>
                 </thead>
                 <tbody className="divide-y-2 divide-industrial-50">
                   {profiles[viewDetailsIndex].steps.map((step, idx) => (
                     <tr key={idx} className="hover:bg-industrial-50/50 transition-colors">
                       <td className="p-3 text-xs font-bold text-gray-500">#{idx + 1}</td>
                       <td className="p-3 text-xs font-black text-industrial-900">{step.SV}</td>
                       <td className="p-3 text-xs font-black text-industrial-900">{formatDelay(step.DELAY)}</td>
                     </tr>
                   ))}
                 </tbody>
               </table>
             </div>

             {/* Profile Step Graph */}
             {chartData && (
               <div className="mt-4">
                 <div className="flex items-center gap-2 mb-2">
                   <div className="w-3 h-0.5 bg-orange-500 rounded-full"></div>
                   <span className="text-[10px] font-black text-industrial-500 uppercase tracking-widest">Profile Graph</span>
                 </div>
                 <div className="border-2 border-industrial-100 rounded-lg p-3 bg-industrial-50/30" style={{ height: "200px" }}>
                   <Line data={chartData.data} options={chartData.options} />
                 </div>
               </div>
             )}
             
             <div className="mt-4">
               {/* <Button variant="primary" label="CLOSE DETAILS" onClick={() => setViewDetailsIndex(null)} className="w-full py-3" /> */}
             </div>
           </div>
        </div>
      )}

      {/* Main Table */}
      <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex flex-col sm:flex-row gap-4 justify-between sm:items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">
            ACTIVE PROFILES
          </h2>
          <div className="flex gap-4">
            <Button
              variant="primary"
              label="ADD PROFILE"
              onClick={onOpenForm}
              className="px-6 py-2 shadow-lg shadow-orange-500/10"
            />
            <Button
              variant="secondary"
              label="SAVE"
              onClick={() => dispatch(saveProfiles({ profiles }))}
              disabled={loading || profiles.length === 0}
              className="px-6 py-2"
            />
          </div>
        </div>

        <div className="p-6">
          <div className="overflow-x-auto max-h-[500px] border-2 border-industrial-100 rounded-xl">
            <table className="w-full border-collapse text-left">
              <thead className="bg-industrial-50 sticky top-0 z-10 border-b-2 border-industrial-100">
                <tr>
                  <th className="px-6 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">INDEX</th>
                  <th className="px-6 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest">PROFILE NAME</th>
                  <th className="px-6 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">TOTAL STEPS</th>
                  <th className="px-6 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">DETAILS</th>
                  <th className="px-6 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">DELETE</th>
                </tr>
              </thead>
              <tbody className="divide-y-2 divide-industrial-50">
                {profiles.length === 0 ? (
                  <tr>
                    <td colSpan="5" className="px-4 py-10 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest bg-industrial-50/30">
                      {loading ? "Loading profiles..." : "NO STATIC PROFILES CONFIGURED. ADD ONE ALONGSIDE."}
                    </td>
                  </tr>
                ) : (
                  profiles.map((row, index) => (
                    <tr key={index} className="hover:bg-industrial-50/50 transition-colors">
                      <td className="px-6 py-3 text-xs font-black text-gray-500 text-center">P{index + 1}</td>
                      <td className="px-6 py-3 text-xs font-bold text-industrial-900 uppercase tracking-tight">{row.profileName}</td>
                      <td className="px-6 py-3 text-center text-xs font-black text-industrial-700 tracking-tight">
                        {row.steps.length} Steps
                      </td>
                      <td className="px-6 py-3 text-center align-middle">
                        <Button
                          variant="primary"
                          label="DETAILS"
                          className="text-[10px] py-1 px-4 max-w-[120px] mx-auto block"
                          onClick={() => handleViewDetails(index)}
                        />
                      </td>
                      <td className="px-6 py-3 text-center align-middle">
                        <Button
                          variant="danger"
                          label="REMOVE"
                          className="text-[10px] py-1 px-4 max-w-[100px] mx-auto block"
                          onClick={() => handleRemove(index, row.profileName)}
                        />
                      </td>
                    </tr>
                  ))
                )}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  );
};
export default ShowProfiles;
