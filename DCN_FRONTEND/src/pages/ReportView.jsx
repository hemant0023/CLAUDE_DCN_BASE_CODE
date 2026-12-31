// import React, { useEffect, useState } from "react";
// import { useLocation } from "react-router-dom";
// import axios from "axios";
// import ReportHeader from "../components/ReportComponents/ReportHeader";
// import ReportTable from "../components/ReportComponents/ReportTable";
// import LoadingIcon from "../components/LoadingIcon";

// const ReportView = () => {
//   const [loading, setLoading] = useState(false);
//   const [error, setError] = useState('')
//   const location = useLocation();
//   const state = location.state || {};

//   const [reportData, setReportData] = useState(null); 



//   useEffect(() => {
//     console.log("useEffect called");

//     if (state.PATH) {
//       fetchReportData(state.PATH);
//     }

//     fetchReportData()
//   }, []);



//   // const fetchReportData = async (path) => {
//   const fetchReportData = async (path) => {
//     console.log("function called");
//     setLoading(true)


//     try {
//         const response = await axios.get("/REPORT_LOGS", {

//         params: {
//           FILE_PATH: path,
//           LOG_START: 0,
//           LOG_END: 10,
//         },
//       });

//       console.log("Hello ",response);

//       setReportData(response.data);
//     } catch (error) {
//       setLoading(false);
//       setError("Failed to Load Report Try Again...")
//       console.error("Error fetching report data:", error);
//     } finally{
//       setLoading(false);
//       setError('')
//     }
//   };


//     if (loading) {
//         return <div className="flex justify-center mt-10"><LoadingIcon/></div>
//     }

//     if (error) {
//       return <div className="flex justify-center mt-10">{error}</div>
//     }

//       return (
//     <>
//         <div className="h-screen p-4 bg-gray-100">
//           <div className="grid grid-cols-[auto_1fr] gap-4 h-full">
//             <div className="min-w-[300px] ">
//               <ReportHeader reportMetaData={reportData?.SD_LOG_RECORD?.DCN_SLAVE_DETAILS} />
//             </div>

//             <div className="bg-white shadow-lg rounded-lg p-4 w-full px-10">
//               <ReportTable data={reportData} />
//             </div>
//           </div>
//         </div>

//     </>
//   );
// };

// export default ReportView;
import React, { useEffect, useState } from "react";
import { useLocation } from "react-router-dom";
import { getReportLogs } from "../services/deviceService";
import ReportHeader from "../components/ReportComponents/ReportHeader";
import ReportTable from "../components/ReportComponents/ReportTable";
import LoadingIcon from "../components/LoadingIcon";

const ReportView = () => {
  const location = useLocation();
  const { path, total_Logs } = location.state;
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");
  const [reportData, setReportData] = useState(null);
  const [page, setPage] = useState(1);
  const [rowsPerPage, setRowsPerPage] = useState(20);

  useEffect(() => {
    if (path) {
      fetchReportData(path, page, rowsPerPage);
    }
  }, [path, page, rowsPerPage]);

  const fetchReportData = async (path, page, rowsPerPage) => {
    setLoading(true);
    setError("");
    const LOG_START = (page - 1) * rowsPerPage + 1;
    const LOG_END = LOG_START + rowsPerPage - 1;

    try {
      const data = await getReportLogs({ 
        FILE_PATH: path, 
        LOG_START, 
        LOG_END, 
        PAGE_NO: page, 
        MAX_LOG_COUNT: total_Logs 
      });
      setReportData(data);
    } catch (error) {
      setError(error || "FAILED TO LOAD REPORT. TRY AGAIN...");
    } finally {
      setLoading(false);
    }
  };

  return (
    <div className="min-h-screen p-4 bg-gray-100">
      <div className="grid grid-cols-1 md:grid-cols-[auto_1fr] gap-4">
        <div className="w-full md:min-w-[250px] xl:min-w-[300px]">
          <ReportHeader reportMetaData={reportData?.SD_LOG_RECORD?.DCN_SLAVE_DETAILS} />
        </div>
        <div className="bg-white shadow-lg rounded-lg p-4 w-full overflow-x-auto">
          <ReportTable
            error={error}
            loading={loading}
            totalLogs={total_Logs}
            data={reportData}
            page={page}
            rowsPerPage={rowsPerPage}
            setPage={setPage}
            setRowsPerPage={setRowsPerPage}
          />
        </div>
      </div>
    </div>
  );
};

export default ReportView;