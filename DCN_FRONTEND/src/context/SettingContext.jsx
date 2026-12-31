import axios from 'axios';
import { BASE_URL } from '../config';
import React, { createContext, useContext, useState, useEffect } from 'react';

const SettingContext = createContext();

export const SettingContextProvider = ({ children }) => {
  const [pidSettingData, setpidSettingData] = useState({});
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");

  useEffect(() => {
    fetchData();
  }, []);

  const fetchData = async () => {
    try {
      setLoading(true);
      const response = await axios.get(`${BASE_URL}/PID_SETTINGS`);
      setpidSettingData(response?.data || {});
    } catch (error) {
      setError('No Data Available');
      console.error('Error fetching data:', error);
    } finally {
      setLoading(false);
    }
  };

  return (
    <SettingContext.Provider value={{ pidSettingData, loading, error }}>
      {children}
    </SettingContext.Provider>
  );
};

export const useSettingContext = () => useContext(SettingContext);
