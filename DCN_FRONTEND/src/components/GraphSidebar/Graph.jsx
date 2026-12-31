// import { useEffect, useState } from "react";
// import { Line } from "react-chartjs-2";
// import { useSelector } from "react-redux";
// import Button from "../Button";
// import {
//   Chart as ChartJS,
//   LineElement,
//   PointElement,
//   CategoryScale,
//   LinearScale,
//   Tooltip,
//   Legend,
//   TimeScale,
// } from "chart.js";
// import Pagination from "@mui/material/Pagination";
// import Stack from "@mui/material/Stack";

// ChartJS.register(LineElement, PointElement, CategoryScale, LinearScale, Tooltip, Legend, TimeScale);

// const LiveGraph = ({ isPaused, setIsPaused }) => {
//   const { selectedDevices, timeSeriesData, setValues, parameterColors, setValueColors } =
//     useSelector((state) => state.pidLiveData);

//   const [currentPage, setCurrentPage] = useState(1);
//   const graphsPerPage = 1;

//   useEffect(() => {
//     const totalPages = Math.ceil(selectedDevices.length / graphsPerPage);
//     if (currentPage > totalPages) {
//       setCurrentPage(Math.max(1, totalPages)); // Move to the last available page
//     }
//   }, [selectedDevices.length, currentPage]);

//   const handlePageChange = (event, value) => {
//     setCurrentPage(value);
//   };

//   const indexOfLastGraph = currentPage * graphsPerPage;
//   const indexOfFirstGraph = indexOfLastGraph - graphsPerPage;
//   const currentGraphs = selectedDevices.slice(indexOfFirstGraph, indexOfLastGraph);

 
//   return (
//     <div className="w-full mt-10">
//       <div className="flex justify-end mx-10">
//         {selectedDevices.length > 0 && (
//           <Button
//             label={isPaused ? "RESUME" : "PAUSE"}
//             variant="secondary"
//             onClick={() => setIsPaused((prev) => !prev)}
//           />
//         )}
//       </div>
        

// {currentGraphs.map((deviceName) => {
//   const deviceData = timeSeriesData[deviceName] || [];
//   const setValueData = setValues[deviceName] || [];

//   const chartData = {
//     datasets: [
//       {
//         label: `${deviceName} PV`,
//         data: deviceData,
//         borderColor: parameterColors[deviceName] || "#ff0000",
//         fill: false,
//         tension: 0.1,
//       },
//       {
//         label: `${deviceName} SV`,
//         data: setValueData,
//         borderColor: setValueColors[deviceName] || "#0000ff",
//         fill: false,
//         tension: 0,
//       },
//     ],
//   };

//   return (
//     <div key={deviceName} className="mb-8">
//       <h3 className="text-center font-bold text-lg mb-2">{deviceName}</h3>
//       <Line data={chartData} />
//     </div>
//   );
// })}


//       {selectedDevices.length > 0 && (
//         <Stack spacing={2} alignItems="center" mt={4}>
//           <Pagination
//             count={Math.ceil(selectedDevices.length / graphsPerPage)}
//             page={currentPage}
//             onChange={handlePageChange}
//             color="primary"
//           />
//         </Stack>
//       )}
//     </div>
//   );
// };

// export default LiveGraph;


import { useEffect, useState } from "react";
import { Line } from "react-chartjs-2";
import { useSelector } from "react-redux";
import Button from "../Button";
import {
  Chart as ChartJS,
  LineElement,
  PointElement,
  CategoryScale,
  LinearScale,
  Tooltip,
  Legend,
  TimeScale,
} from "chart.js";
import Pagination from "@mui/material/Pagination";
import Stack from "@mui/material/Stack";

ChartJS.register(LineElement, PointElement, CategoryScale, LinearScale, Tooltip, Legend, TimeScale);

const LiveGraph = ({ isPaused, setIsPaused }) => {
  const { selectedDevices, timeSeriesData, setValues, parameterColors, setValueColors, availableDevices } =
    useSelector((state) => state.pidLiveData);

  const [currentPage, setCurrentPage] = useState(1);
  const graphsPerPage = 1;

  useEffect(() => {
    const totalPages = Math.ceil(selectedDevices.length / graphsPerPage);
    if (currentPage > totalPages) {
      setCurrentPage(Math.max(1, totalPages));
    }
  }, [selectedDevices.length, currentPage]);

  const handlePageChange = (event, value) => {
    setCurrentPage(value);
  };

  const indexOfLastGraph = currentPage * graphsPerPage;
  const indexOfFirstGraph = indexOfLastGraph - graphsPerPage;
  const currentGraphs = selectedDevices.slice(indexOfFirstGraph, indexOfLastGraph);

  // Get device info to determine type
  const getDeviceInfo = (deviceName) => {
    return availableDevices.find(d => d.deviceName === deviceName);
  };

  const options = {
    responsive: true,
    maintainAspectRatio: false,
    plugins: {
      legend: {
        position: 'top',
        labels: {
          usePointStyle: true,
          padding: 15,
          font: {
            size: 12
          }
        }
      },
      tooltip: {
        mode: 'index',
        intersect: false,
      }
    },
    scales: {
      x: {
        type: 'category',
        title: {
          display: true,
          text: 'Time'
        }
      },
      y: {
        title: {
          display: true,
          text: 'Value'
        }
      }
    }
  };

  return (
    <div className="w-full mt-10">
      <div className="flex justify-end mx-10">
        {selectedDevices.length > 0 && (
          <Button
            label={isPaused ? "RESUME" : "PAUSE"}
            variant="secondary"
            onClick={() => setIsPaused((prev) => !prev)}
          />
        )}
      </div>

      {currentGraphs.map((deviceName) => {
        const deviceInfo = getDeviceInfo(deviceName);
        const isPID = deviceInfo?.deviceType === 'PID';
        
        // For PID devices, show PV and SV
        if (isPID) {
          const pvData = timeSeriesData[deviceName] || [];
          const svData = setValues[deviceName] || [];

          const chartData = {
            datasets: [
              {
                label: `${deviceName} PV`,
                data: pvData,
                borderColor: parameterColors[deviceName] || "#ff0000",
                backgroundColor: (parameterColors[deviceName] || "#ff0000") + "20",
                fill: false,
                tension: 0.4,
                pointRadius: 3,
              },
              {
                label: `${deviceName} SV`,
                data: svData,
                borderColor: setValueColors[deviceName] || "#0000ff",
                backgroundColor: (setValueColors[deviceName] || "#0000ff") + "20",
                fill: false,
                tension: 0,
                pointRadius: 3,
              },
            ],
          };

          return (
            <div key={deviceName} className="mb-8">
              <div className="bg-white rounded-lg shadow-md p-4">
                <div className="flex justify-between items-center mb-4">
                  <h3 className="text-lg font-bold text-gray-800">{deviceName}</h3>
                  <span className="text-xs px-3 py-1 rounded-full bg-purple-100 text-purple-700 font-semibold">
                    PID Controller
                  </span>
                </div>
                <div style={{ height: '400px' }}>
                  <Line data={chartData} options={options} />
                </div>
              </div>
            </div>
          );
        } 
        // For Sensors and Energy Meters, show all parameters
        else {
          const parameters = deviceInfo?.parameters || [];
          
          const datasets = parameters
            .filter(param => timeSeriesData[param.fullName]?.length > 0)
            .map(param => ({
              label: `${param.name} (${param.unit})`,
              data: timeSeriesData[param.fullName] || [],
              borderColor: parameterColors[param.fullName] || "#888888",
              backgroundColor: (parameterColors[param.fullName] || "#888888") + "20",
              fill: false,
              tension: 0.4,
              pointRadius: 3,
            }));

          if (datasets.length === 0) {
            return null;
          }

          const chartData = { datasets };

          return (
            <div key={deviceName} className="mb-8">
              <div className="bg-white rounded-lg shadow-md p-4">
                <div className="flex justify-between items-center mb-4">
                  <h3 className="text-lg font-bold text-gray-800">{deviceName}</h3>
                  <span className={`text-xs px-3 py-1 rounded-full font-semibold ${
                    deviceInfo?.deviceType === 'SENSORS'
                      ? 'bg-green-100 text-green-700'
                      : deviceInfo?.deviceType === 'ENERGY_METER'
                      ? 'bg-orange-100 text-orange-700'
                      : 'bg-gray-100 text-gray-700'
                  }`}>
                    {deviceInfo?.deviceType?.replace('_', ' ')}
                  </span>
                </div>
                <div style={{ height: '400px' }}>
                  <Line data={chartData} options={options} />
                </div>
              </div>
            </div>
          );
        }
      })}

      {selectedDevices.length > 0 && (
        <Stack spacing={2} alignItems="center" mt={4}>
          <Pagination
            count={Math.ceil(selectedDevices.length / graphsPerPage)}
            page={currentPage}
            onChange={handlePageChange}
            color="primary"
          />
        </Stack>
      )}
    </div>
  );
};

export default LiveGraph;