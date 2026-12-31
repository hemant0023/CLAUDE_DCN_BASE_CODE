import React, { createContext, useState, useEffect } from "react";


export const DeviceContext = createContext();


export const DeviceProvider = ({ children }) => {
  const [devices, setDevices] = useState({});
  const [loading, setLoading] = useState(true);
  const [currentDeviceKey, setCurrentDeviceKey] = useState(null);
  const [error, setError] = useState(null);
  
  

  const fetchDevices = async () => {
    try {
      const response = await fetch("http://localhost:3000/api/devices"); //.29.65  .0.228
      if (!response.ok) {
        throw new Error(`Error: ${response.status}`);
      }
      const data = await response.json();
      setDevices(data);
    } catch (err) {
      setError(err.message);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {    
    fetchDevices();
  }, []);


  return (
    <DeviceContext.Provider value={{ devices, setDevices, currentDeviceKey, setCurrentDeviceKey }}>
      {children}
    </DeviceContext.Provider>
  );
};


export const useDeviceContext = () => React.useContext(DeviceContext);