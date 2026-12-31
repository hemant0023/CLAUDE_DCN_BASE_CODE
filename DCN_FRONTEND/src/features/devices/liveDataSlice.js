import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import { fetchLiveStatus } from '../../services/deviceService';

const MAX_HISTORY = 25;

/**
 * Transforms raw ESP32 data into a format suitable for graphs and UI.
 * This logic is extracted from the old useLiveDeviceData hook.
 */
const transformSlaveData = (slaveData, timestamp) => {
  if (!slaveData || typeof slaveData !== 'object') return null;

  const result = { 
    time: timestamp,
    SLAVE_NO: slaveData.SLAVE_NO,
    SLAVE_ID: slaveData.SLAVE_ID,
    SLAVE_MAKE: slaveData.SLAVE_MAKE,
    SLAVE_MODEL: slaveData.SLAVE_MODEL,
    DEVICE_NAME: slaveData.DEVICE_NAME,
    DEVICE_BATCH_ID: slaveData.DEVICE_BATCH_ID,
    REPORT_SCAN_RATE: slaveData.REPORT_SCAN_RATE,
    BATCH_START_TIME: slaveData.BATCH_START_TIME,
    DEVICE_BATCH_STATE: slaveData.DEVICE_BATCH_STATE || 'AVAILABLE'
  };
  
  Object.keys(slaveData).forEach(slideKey => {
    if (slideKey.startsWith('SLIDE_')) {
      const slide = slaveData[slideKey];
      Object.keys(slide).forEach(paraKey => {
        if (paraKey.startsWith('PARA_')) {
          const paraValue = slide[paraKey];
          const key = `${slideKey}_${paraKey}`;
          
          if (Array.isArray(paraValue)) {
            const [label, value] = paraValue;
            result[key] = parseFloat(value);
            result[`${key}_label`] = label;
          } else if (paraValue && typeof paraValue === 'object') {
            result[key] = parseFloat(paraValue.PARAMETER_VALUE);
            result[`${key}_label`] = paraValue.label || paraKey;
          }
        }
      });
    }
  });

  return result;
};

export const fetchLiveData = createAsyncThunk(
  'liveData/fetch',
  async (_, { rejectWithValue }) => {
    try {
      const data = await fetchLiveStatus();
      return data;
    } catch (error) {
      return rejectWithValue(error);
    }
  }
);

const liveDataSlice = createSlice({
  name: 'liveData',
  initialState: {
    rawData: null,
    currentData: {}, // { SLAVE_1: {...} }
    dataHistory: {}, // { SLAVE_1: [...] }
    availableSlaves: [],
    loading: true,
    error: null,
    lastUpdated: null,
    isPaused: false,
    isConnected: true, // New state for WS status
  },
  reducers: {
    clearError: (state) => {
      state.error = null;
    },
    setPaused: (state, action) => {
      state.isPaused = action.payload;
    },
    togglePaused: (state) => {
      state.isPaused = !state.isPaused;
    },
    resetLiveData: (state) => {
      state.rawData = null;
      state.currentData = {};
      state.dataHistory = {};
      state.availableSlaves = [];
      state.loading = true;
      state.error = null;
      state.lastUpdated = null;
      state.isConnected = true; // Reset connection state
    },
    setConnected: (state, action) => {
      state.isConnected = action.payload;
    },
    updateLiveData: (state, action) => {
      const data = action.payload;
      const timestamp = new Date().toLocaleTimeString();
      
      state.rawData = data;
      state.loading = false;
      state.error = null;
      state.lastUpdated = Date.now();

      const slaveKeys = Object.keys(data).filter(key => /^SLAVE_\d+$/.test(key));
      state.availableSlaves = slaveKeys;

      slaveKeys.forEach(slaveKey => {
        const transformed = transformSlaveData(data[slaveKey], timestamp);
        if (transformed) {
          state.currentData[slaveKey] = transformed;
          
          if (!state.dataHistory[slaveKey]) {
            state.dataHistory[slaveKey] = [];
          }
          
          state.dataHistory[slaveKey].push(transformed);
          if (state.dataHistory[slaveKey].length > MAX_HISTORY) {
            state.dataHistory[slaveKey].shift();
          }
        }
      });
    }
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchLiveData.pending, (state) => {
        if (!state.rawData) state.loading = true;
      })
      .addCase(fetchLiveData.fulfilled, (state, action) => {
        const data = action.payload;
        const timestamp = new Date().toLocaleTimeString();
        
        state.rawData = data;
        state.loading = false;
        state.error = null;
        state.lastUpdated = Date.now();

        const slaveKeys = Object.keys(data).filter(key => /^SLAVE_\d+$/.test(key));
        state.availableSlaves = slaveKeys;

        slaveKeys.forEach(slaveKey => {
          const transformed = transformSlaveData(data[slaveKey], timestamp);
          if (transformed) {
            state.currentData[slaveKey] = transformed;
            
            if (!state.dataHistory[slaveKey]) {
              state.dataHistory[slaveKey] = [];
            }
            
            state.dataHistory[slaveKey].push(transformed);
            if (state.dataHistory[slaveKey].length > MAX_HISTORY) {
              state.dataHistory[slaveKey].shift();
            }
          }
        });
      })
      .addCase(fetchLiveData.rejected, (state, action) => {
        state.loading = false;
        state.error = action.payload || 'Failed to fetch live data';
      });
  }
});

export const { clearError, setPaused, togglePaused, updateLiveData, resetLiveData, setConnected } = liveDataSlice.actions;
export default liveDataSlice.reducer;
