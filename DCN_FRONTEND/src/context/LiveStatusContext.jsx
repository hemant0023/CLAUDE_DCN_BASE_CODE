import React, { createContext, useState, useEffect, useContext, useRef } from "react";
import { useSelector } from "react-redux";

const LiveStatusContext = createContext();

export const LiveStatusProvider = ({ children }) => {
  const { rawData: data, loading, error: errormessage } = useSelector((state) => state.liveData);
  const [svResponse, setsvResponse] = useState(false);
  const [responseData, setResponseData] = useState({});
  const isInitialLoad = useRef(true);

  // Shared selection state for sidebar (no longer persisted as per user request)
  const [selectedSlaves, setSelectedSlaves] = useState([]);
  const [selectedParams, setSelectedParams] = useState({});

  const [paramColors, setParamColors] = useState(() => {
    const saved = localStorage.getItem('live_graph_param_colors');
    return saved ? JSON.parse(saved) : {};
  });

  // Sync state to localStorage (only colors are persisted now)
  useEffect(() => {
    localStorage.setItem('live_graph_param_colors', JSON.stringify(paramColors));
  }, [paramColors]);

  // Handle initial selection logic based on Redux data
  useEffect(() => {
    if (data && isInitialLoad.current) {
        isInitialLoad.current = false;
    }
  }, [data]);

  return (
    <LiveStatusContext.Provider value={{ 
      data, 
      loading, 
      errormessage, 
      svResponse, 
      setsvResponse, 
      responseData, 
      setResponseData,
      selectedSlaves,
      setSelectedSlaves,
      selectedParams,
      setSelectedParams,
      paramColors,
      setParamColors
    }}>
      {children}
    </LiveStatusContext.Provider>
  );
};

export const useLiveStatusContext = () => useContext(LiveStatusContext);