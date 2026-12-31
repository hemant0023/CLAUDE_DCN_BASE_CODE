import React from "react";

const ReportHeader = ({ reportMetaData }) => {
  return (
    <div className="bg-white shadow-lg rounded-lg p-4 border border-2 border-gray-900">
      <h2 className="text-lg font-bold mb-4 text-center text-gray-600">DCN DETAILS</h2>
      <div className="flex flex-col space-y-3 xl:text-xs 2xl:text-md">
        {[
          ["DCN NAME", reportMetaData?.DCN_NAME],
          ["MAC ADDRESS", reportMetaData?.DCN_MAC],
          ["MAKE", reportMetaData?.COMPANY_MAKE],
          ["MODEL", reportMetaData?.MAKE_MODEL],
          ["DEVICE ID", reportMetaData?.DEVICE_ID],
          ["DEVICE NAME", reportMetaData?.DEVICE_NAME],
          ["BATCH ID", reportMetaData?.BATCH_ID],
        ].map(([label, value]) => (
          <div key={label} className="flex flex-col shadow p-2 pb-1">
            <span className="font-bold">{label}</span>
            <span>{value}</span>
          </div>
        ))}
      </div>
    </div>
  );
};

export default ReportHeader;
