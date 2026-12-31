import React, { useState, useEffect } from "react";
import Button from "./Button";

const DeviceTable = ({ rowCount = 5, devices = [] }) => {
  const [tableData, setTableData] = useState([]);
  const [loading, setLoading] = useState(false);


  useEffect(() => {
    setTableData(
      devices.map((device) => ({
        slaveId: device.slaveId || "",
        name: device.deviceName || "",
        make: device.make || "",
        model: device.model || "",
      }))
    );
  }, [devices]);

  const handleInputChange = (index, field, value) => {
    const updatedData = [...tableData];
    updatedData[index][field] = value;
    setTableData(updatedData);
  };

  const makeOptions = ["AUTONICS", "NIPPON", "SELEC", "HONEYWELL", "TRINITY", "UNITECH", "OTHER"];
  const modelOptions = ["TK4S", "TK4N", "TK4SP", "XPERT LITE", "UT-1403"];

  const handleSaveDevices = async () => {
    setLoading(true); // Optional: To indicate loading state
  
    try {
      const formattedData = {
        DEVICE_CONFIGURATION: {
          DEVICE_COUNT: tableData.length,
          SLAVE_DEVICES: tableData.reduce((acc, device, index) => {
            acc[`SLAVE_${index + 1}`] = {
              SLAVE_NAME: device.name,
              SLAVE_ID: parseInt(device.slaveId, 10) || "", // Ensure it's a number
              MAKE: device.make,
              MODEL: device.model,
              PROTOCOL: "",
              STORAGE_COUNT: "",
              STORAGE_RATE: "",
              CHANNEL_COUNT: 0,
              CHANNELS: "",
            };
            return acc;
          }, {}),
        },
      };
  
  
      const response = await fetch("http://192.168.29.65:3000/NEW_DEVICES", {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
        },
        body: JSON.stringify(formattedData),
      });
  
      if (!response.ok) {
        throw new Error("Failed to save device configuration");
      }
  
      const result = await response.json();
  
      alert("Devices saved successfully!");
    } catch (error) {
      console.error("Error saving devices:", error);
      alert("Error saving devices. Please try again.");
    } finally {
      setLoading(false);
    }
  };
  

  return (
    <div>
      <div className="bg-white rounded-lg shadow-lg w-full p-6 ">
        <div className="flex flex-row justify-between my-2">
          <div></div>
          <h2 className="text-lg font-bold mb-4 text-center text-orange-600">
            DEVICES
          </h2>
          <div>
            <Button variant="secondary" label="SAVE DEVICES" onClick={handleSaveDevices}/>
          </div>
        </div>

        <div className="overflow-x-auto max-h-96">
          <table className="w-full border-collapse border border-gray-300">
            <thead className="bg-orange-100">
              <tr>
                <th className="border border-gray-300 px-4 py-2">SLAVE ID</th>
                <th className="border border-gray-300 px-4 py-2">NAME</th>
                <th className="border border-gray-300 px-4 py-2">MAKE</th>
                <th className="border border-gray-300 px-4 py-2">MODEL</th>
                <th className="border border-gray-300 px-4 py-2">CONFIGURE</th>
              </tr>
            </thead>
            <tbody className="text-center">
              {tableData.length === 0 ? (
                <tr>
                  <td
                    colSpan="5"
                    className="border border-gray-300 px-4 py-2 text-center text-gray-500"
                  >
                    ADD DEVICE SO SEE LIST
                  </td>
                </tr>
              ) : (
                tableData.map((row, index) => (
                  <tr key={index}>
                    {/* Slave ID */}
                    <td className="border border-gray-300 px-4 py-2">
                      <input
                        type="text"
                        value={row.slaveId}
                        onChange={(e) =>
                          handleInputChange(index, "slaveId", e.target.value)
                        }
                        className="w-full px-2 py-1 border border-gray-300 rounded text-center"
                        placeholder="Enter Slave ID"
                      />
                    </td>

                    {/* Name */}
                    <td className="border border-gray-300 px-4 py-2">
                      <input
                        type="text"
                        value={row.name}
                        onChange={(e) =>
                          handleInputChange(index, "name", e.target.value)
                        }
                        className="w-full px-2 py-1 border border-gray-300 rounded"
                        placeholder="Enter Name"
                      />
                    </td>

                    {/* Make */}
                    <td className="border border-gray-300 px-4 py-2">
                      <select
                        value={row.make}
                        onChange={(e) =>
                          handleInputChange(index, "make", e.target.value)
                        }
                        className="w-full px-2 py-1 border border-gray-300 rounded"
                      >
                        <option value="" disabled>
                          SELECT MAKE
                        </option>
                        {makeOptions.map((make, idx) => (
                          <option key={idx} value={make}>
                            {make}
                          </option>
                        ))}
                      </select>
                    </td>

                    {/* Model */}
                    <td className="border border-gray-300 px-4 py-2">
                      <select
                        value={row.model}
                        onChange={(e) =>
                          handleInputChange(index, "model", e.target.value)
                        }
                        className="w-full px-2 py-1 border border-gray-300 rounded"
                      >
                        <option value="" disabled>
                          SELECT MODEL
                        </option>
                        {modelOptions.map((model, idx) => (
                          <option key={idx} value={model}>
                            {model}
                          </option>
                        ))}
                      </select>
                    </td>

                    {/* Configure Button */}
                    <td className="border border-gray-300 px-4 py-2">
                      <Button label="CONFIGURE" />
                    </td>
                  </tr>
                ))
              )}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
};

export default DeviceTable;
