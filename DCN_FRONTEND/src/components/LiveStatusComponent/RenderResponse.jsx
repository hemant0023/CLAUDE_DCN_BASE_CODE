  
  
  const renderResponseTable = ({responseData}) => {
    if (!responseData?.PID_SETTING_STATUS) {
      return null;
    }
  
    const responseEntries = Object.entries(responseData?.PID_SETTING_STATUS);
  
    return (
      <div className="fixed inset-0 bg-black bg-opacity-50 flex justify-center items-center z-10">
        <div className="relative bg-white shadow-lg rounded-lg p-6 mx-10 mt-8 overflow-x-auto w-[1000px]">
          {/* Close Button */}
          <div className="flex justify-end my-2">
          <Button variant="secondary" label="CLOSE" onClick={handleClose} />

          </div>
  
          <table className="text-center border-collapse border border-gray-400 w-full bg-white">
            <thead className="sticky top-0 bg-blue-300 z-10">
              <tr>
                <th className="border border-blue-300 px-4 py-2">PARAMETER NAME</th>
                {/* <th className="border border-blue-300 px-4 py-2 w-48">UPDATED VALUE</th> */}
                <th className="border border-blue-300 px-4 py-2">STATUS</th>
                <th className="border border-blue-300 px-4 py-2">REASON</th>
              </tr>
            </thead>
            <tbody>
              {responseEntries.map(([key, value], index) => (
                <tr key={index} className="hover:bg-gray-100">
                  <td className="border border-gray-300 px-4 py-2">{value.PARAMETER_NAME}</td>
                  {/* <td className="border border-gray-300 px-4 py-2">{value.UPDATED_VALUE}</td> */}
                  <td
                    className={`border border-gray-300 px-4 py-2 ${
                      value.STATUS === "SUCCESSFUL"
                        ? "text-green-500 font-bold"
                        : "text-red-500 font-bold"
                    }`}
                  >
                    {value.STATUS}
                  </td>
                  <td className="border border-gray-300 px-4 py-2">{value.REASON}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    );
  };