import React from 'react';

const Test = () => {
  const data = {
    "SD_LOG_RECORD": {
      "LOGS_HEADER": ["PV", "SV", "OUT1", "CYCLE_NUMBER", "TOTAL_STEPS", "AL1_LOW", "AL1_HIGH", "AL1_STATUS", "SOFT_AL_LOW", "SOFT_AL_HIGH", "SOFT_AL_STATUS"],
      "REPORT_LOGS": [
        {
          "SR_NO": 1,
          "DATE": "2025-02-11",
          "TIME": "12:30:45",
          "PARAMETER_1": "25.0",
          "PARAMETER_2": "30.0",
          "PARAMETER_3": "ON"
        },
        {
          "SR_NO": 2,
          "DATE": "2025-02-11",
          "TIME": "12:31:00",
          "PARAMETER_1": "26.5",
          "PARAMETER_2": "32.0",
          "PARAMETER_3": "OFF"
        }
      ]
    }
  };

  const { LOGS_HEADER, REPORT_LOGS } = data.SD_LOG_RECORD;
  
  return (
    <div className="overflow-x-auto p-4">
      <table className="w-full border-collapse border border-gray-300">
        <thead className="bg-gray-200">
          <tr>
            <th className="border p-2">SR_NO</th>
            <th className="border p-2">DATE</th>
            <th className="border p-2">TIME</th>
            {LOGS_HEADER.slice(0, REPORT_LOGS[0] ? Object.keys(REPORT_LOGS[0]).filter(key => key.startsWith("PARAMETER_")).length : 0).map((header, index) => (
              <th key={index} className="border p-2">{header}</th>
            ))}
          </tr>
        </thead>
        <tbody>
          {REPORT_LOGS.map((row, rowIndex) => (
            <tr key={rowIndex} className="text-center border-t">
              <td className="border p-2">{row.SR_NO}</td>
              <td className="border p-2">{row.DATE}</td>
              <td className="border p-2">{row.TIME}</td>
              {Object.keys(row)
                .filter(key => key.startsWith("PARAMETER_"))
                .map((paramKey, paramIndex) => (
                  <td key={paramIndex} className="border p-2">{row[paramKey]}</td>
                ))}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
};

export default Test;