import React from 'react';
import { Button } from './ui';

const SettingResponse = ({ responseData, setresponseData, setRefreshstate }) => {
  if (!responseData?.PID_SETTING_STATUS) {
    return null;
  }

  const responseEntries = Object.entries(responseData?.PID_SETTING_STATUS);

  const handleCloseClick = () => {
    setRefreshstate(prev => prev + 1);
    setresponseData(null);
  };

  return (
    <div className="fixed inset-0 z-[70] flex items-center justify-center p-4 bg-industrial-900/40 backdrop-blur-sm">
      <div className="bg-white border-2 border-industrial-200 rounded-2xl shadow-2xl w-full max-w-4xl overflow-hidden animate-in fade-in zoom-in duration-200">
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex justify-between items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">
            CONFIGURATION SETTING STATUS
          </h2>
          <button
            onClick={handleCloseClick}
            className="w-8 h-8 flex items-center justify-center rounded-full hover:bg-industrial-200 text-industrial-400 hover:text-industrial-900 transition-all"
          >
            <svg xmlns="http://www.w3.org/2000/svg" className="h-5 w-5" fill="none" viewBox="0 0 24 24" stroke="currentColor">
              <path strokeLinecap="round" strokeLinejoin="round" strokeWidth={3} d="M6 18L18 6M6 6l12 12" />
            </svg>
          </button>
        </div>

        <div className="p-6">
          <div className="border-2 border-industrial-100 rounded-xl overflow-hidden">
            <div className="overflow-x-auto max-h-[400px]">
              <table className="w-full border-collapse">
                <thead className="bg-industrial-50 sticky top-0 z-10 border-b-2 border-industrial-100">
                  <tr>
                    <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">PARAMETER NAME</th>
                    <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center w-40">VALUE</th>
                    <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center w-32">STATUS</th>
                    <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">REASON</th>
                  </tr>
                </thead>
                <tbody className="divide-y-2 divide-industrial-50">
                  {responseEntries.map(([key, value], index) => (
                    <tr key={index} className="hover:bg-industrial-50/50 transition-colors">
                      <td className="px-4 py-3 text-xs font-bold text-industrial-700 uppercase tracking-tight">
                        {value.PARAMETER_NAME}
                      </td>
                      <td className="px-4 py-3 text-xs font-bold text-industrial-900 text-center">
                        {value.UPDATED_VALUE}
                      </td>
                      <td className={`px-4 py-3 text-[10px] font-black text-center uppercase`}>
                        <span className={`px-2 py-1 rounded-md ${value.STATUS === "SUCCESSFUL"
                            ? "bg-green-100 text-green-700"
                            : "bg-red-100 text-red-700"
                          }`}>
                          {value.STATUS}
                        </span>
                      </td>
                      <td className="px-4 py-3 text-xs font-medium text-industrial-500 italic">
                        {value.REASON || "No details provided"}
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </div>
        </div>

        {/* <div className="p-4 bg-industrial-50 border-t-2 border-industrial-100 flex justify-end">
          <Button
            onClick={handleCloseClick}
            variant="secondary"
            label="CLOSE WINDOW"
            className="px-8 py-2 bg-industrial-900 text-white hover:bg-black border-none"
          />
        </div> */}
      </div>
    </div>
  );
};

export default SettingResponse;