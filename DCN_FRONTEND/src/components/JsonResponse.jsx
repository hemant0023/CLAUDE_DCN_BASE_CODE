// import React from "react";
// import { useLiveStatusContext } from "../context/LiveStatusContext";
// import Button from "./Button";

// const JsonResponse = ({ responseData }) => {
//     const { setsvResponse } = useLiveStatusContext();

//     if (!responseData) {
//         return null;
//     }

//     const tableData = Object.values(responseData);

//     return (
//         <div className="p-4 rounded-lg shadow-md bg-gray-100 h-full z-10 w-full">
//             <div className="flex justify-between items-center mb-2">
//                 <div></div>
//                 <h2 className="text-md text-orange-500 flex justify-center font-bold ml-10">PARAMETER STATUS</h2>
//                 <Button label="CLOSE" className="text-sm" variant="secondary" onClick={()=> setsvResponse(false)}/>
//             </div>
//             <table className="w-full border border-gray-300"> 
//                 <thead>
//                     <tr className="bg-orange-200 text-center">
//                         <th className="border px-6 py-1">PARAMETER NAME</th>
//                         <th className="border px-6 py-1">STATUS</th>
//                         <th className="border px-6 py-1">REASON</th>
//                     </tr>
//                 </thead>
//                 <tbody>
//                     {tableData.map((item, index) => (
//                         <tr key={index} className="border-b text-center font-semibold text-sm">
//                             <td className="border px-6 py-3">{item.PARAMETER_NAME}</td>
//                             <td className={`${item.STATUS==='SUCCESSFUL'? "text-green-500" : "text-red-400"} border px-6 py-3`}>{item.STATUS}</td>
//                             <td className="border px-6 py-3">{item.REASON}</td>
//                         </tr>
//                     ))}
//                 </tbody>
//             </table>
//         </div>
//     );
// };

// export default JsonResponse;



import React, { useState } from "react";
import { useLiveStatusContext } from "../context/LiveStatusContext";
import { X, ChevronDown, ChevronUp, Cpu, Server } from "lucide-react";

const JsonResponse = ({ responseData }) => {
    const { setsvResponse } = useLiveStatusContext();
    const [openDevices, setOpenDevices] = useState({});

    if (!responseData || typeof responseData !== 'object') {
        return null;
    }

    const dcnName = Object.keys(responseData)[0];
    const devicesData = responseData[dcnName] || {};
    const deviceNames = Object.keys(devicesData);

    const toggleDevice = (deviceName) => {
        setOpenDevices(prev => ({
            ...prev,
            [deviceName]: !prev[deviceName]
        }));
    };

    // Helper to extract status objects from a device
    const getDeviceParameters = (deviceObj) => {
        return Object.entries(deviceObj).map(([key, value]) => {
            if (value && typeof value === 'object' && value.PARAMETER_NAME) {
                return value;
            }
            return null;
        }).filter(Boolean);
    };

    return (
        <div className="bg-white border-2 border-industrial-200 rounded-2xl shadow-2xl w-full max-w-4xl overflow-hidden animate-in fade-in zoom-in duration-300">
            {/* Header */}
            <div className="bg-industrial-900 px-6 py-5 flex justify-between items-center">
                <div className="flex flex-col">
                    <div className="flex items-center gap-2 mb-1">
                        <Server className="text-orange-500" size={16} />
                        <h2 className="text-[10px] font-black text-industrial-300 tracking-[0.2em] uppercase">
                            NETWORK DCN CONFIGURATION
                        </h2>
                    </div>
                    <h3 className="text-lg font-black text-white tracking-tight uppercase">
                        {dcnName}
                    </h3>
                </div>
                <button
                    onClick={() => setsvResponse(false)}
                    className="p-2 bg-industrial-800 hover:bg-industrial-700 rounded-xl transition-all text-industrial-400 hover:text-white"
                >
                    <X size={20} />
                </button>
            </div>

            {/* Body - Accordion List */}
            <div className="p-6 max-h-[70vh] overflow-y-auto custom-scrollbar bg-industrial-50/30">
                <div className="space-y-4">
                    {deviceNames.length > 0 ? (
                        deviceNames.map((deviceName, index) => {
                            const isOpen = openDevices[deviceName] !== false; // Default to open
                            const parameters = getDeviceParameters(devicesData[deviceName]);
                            
                            return (
                                <div key={index} className="border-2 border-industrial-200 rounded-2xl bg-white overflow-hidden shadow-sm transition-all duration-300">
                                    {/* Accordion Trigger */}
                                    <button 
                                        onClick={() => toggleDevice(deviceName)}
                                        className={`w-full px-6 py-4 flex justify-between items-center transition-colors ${
                                            isOpen ? "bg-industrial-100" : "hover:bg-industrial-50"
                                        }`}
                                    >
                                        <div className="flex items-center gap-4">
                                            <div className={`p-2 rounded-lg ${isOpen ? "bg-orange-500 text-white" : "bg-industrial-200 text-industrial-500"}`}>
                                                <Cpu size={18} />
                                            </div>
                                            <div className="text-left">
                                                <span className="block text-[9px] font-black text-industrial-400 uppercase tracking-widest leading-none mb-1">DEVICE IDENTIFIER</span>
                                                <span className="block text-sm font-black text-industrial-900 tracking-tight uppercase">{deviceName}</span>
                                            </div>
                                        </div>
                                        <div className="flex items-center gap-4">
                                            <span className="text-[10px] font-bold text-industrial-400 uppercase tracking-widest bg-white border border-industrial-200 px-2 py-1 rounded-md">
                                                {parameters.length} PARAMETERS
                                            </span>
                                            {isOpen ? <ChevronUp size={20} className="text-industrial-400" /> : <ChevronDown size={20} className="text-industrial-400" />}
                                        </div>
                                    </button>

                                    {/* Accordion Content with Smooth Transition */}
                                    <div className={`grid transition-all duration-300 ease-in-out ${
                                        isOpen ? "grid-rows-[1fr] opacity-100" : "grid-rows-[0fr] opacity-0"
                                    }`}>
                                        <div className="overflow-hidden">
                                            <div className="p-6 border-t border-industrial-100">
                                                <div className="overflow-x-auto rounded-xl border border-industrial-100">
                                                    <table className="w-full border-collapse">
                                                        <thead className="bg-industrial-50 border-b border-industrial-100">
                                                            <tr>
                                                                <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-left">PARAMETER</th>
                                                                <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">VALUE</th>
                                                                <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center w-32">STATUS</th>
                                                                <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-left">REASON</th>
                                                            </tr>
                                                        </thead>
                                                        <tbody className="divide-y divide-industrial-50">
                                                            {parameters.map((param, pIdx) => (
                                                                <tr key={pIdx} className="hover:bg-industrial-50/50 transition-colors">
                                                                    <td className="px-4 py-3 text-xs font-bold text-industrial-700 uppercase">
                                                                        {param.PARAMETER_NAME}
                                                                    </td>
                                                                    <td className="px-4 py-3 text-xs font-mono font-bold text-industrial-900 text-center">
                                                                        {param.UPDATED_VALUE === "N/A" ? <span className="text-industrial-300">--</span> : param.UPDATED_VALUE}
                                                                    </td>
                                                                    <td className="px-4 py-3 text-center">
                                                                        <span className={`px-2 py-1 rounded-md text-[10px] font-black uppercase ${
                                                                            param.STATUS === 'SUCCESSFUL'
                                                                                ? "bg-green-100 text-green-700"
                                                                                : param.STATUS === 'N/A' 
                                                                                    ? "bg-gray-100 text-gray-500"
                                                                                    : "bg-red-100 text-red-700"
                                                                        }`}>
                                                                            {param.STATUS}
                                                                        </span>
                                                                    </td>
                                                                    <td className="px-4 py-3 text-xs font-medium text-industrial-500 italic">
                                                                        {param.REASON === "N/A" ? <span className="text-industrial-300 italic">No details</span> : param.REASON}
                                                                    </td>
                                                                </tr>
                                                            ))}
                                                        </tbody>
                                                    </table>
                                                </div>
                                            </div>
                                        </div>
                                    </div>
                                </div>
                            );
                        })
                    ) : (
                        <div className="bg-white border-2 border-dashed border-industrial-200 rounded-2xl p-12 text-center">
                            <span className="text-xs font-bold text-industrial-400 uppercase tracking-widest">
                                {typeof responseData === 'string' ? responseData : "NO STATUS DETAILS RETURNED"}
                            </span>
                        </div>
                    )}
                </div>
            </div>

            {/* Footer */}
            <div className="bg-industrial-50 px-6 py-4 border-t border-industrial-100 flex justify-between items-center">
                <span className="text-[10px] font-bold text-industrial-400 uppercase tracking-widest">
                    SYSTEM STATUS REPORT GENERATED
                </span>
                <button
                    onClick={() => setsvResponse(false)}
                    className="px-6 py-2 bg-industrial-900 text-white text-[10px] font-black tracking-widest rounded-lg hover:bg-black transition-all shadow-lg shadow-industrial-900/10 uppercase"
                >
                    CLOSE WINDOW
                </button>
            </div>
        </div>
    );
};

export default JsonResponse;

