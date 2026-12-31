import { createSlice, createAsyncThunk } from "@reduxjs/toolkit";
import { getDeviceSettings } from "../services/deviceService";

// Async thunk for fetching settings data
export const fetchSettingData = createAsyncThunk(
  "settings/fetchSettingData",
  async ({ refreshState, rawData }, { rejectWithValue }) => {
    try {
      const data = await getDeviceSettings(refreshState, rawData, "SELECTED_PARAMETER");
      console.log("setting response : ", data);
      return data;
    } catch (error) {
      return rejectWithValue(error || "Error fetching settings");
    }
  }
);

const initialState = {
  address: [],
  selectedAddress: {},
  originalSettings: {},
  finalSettings: {},
  loading: false,
  error: null,
  status: 'idle',
};

const settingSlice = createSlice({
  name: "settings",
  initialState,
  reducers: {
    setOriginalSettings: (state, action) => {
      state.originalSettings = action.payload;
    },
    setseletedAddress: (state, action) => {
      state.selectedAddress = action.payload;
    },
    setAddress: (state, action) => {
      const newAddresses = Object.values(action.payload).flatMap(Object.keys);
      state.address = [...new Set([...state.address, ...newAddresses])];
    },
    updateAddress: (state) => {
      console.log("Address array cleared:", state.address);
      state.address = [];
    },
    generateFinalSettings: (state) => {
      const finalSettings = {};
      Object.keys(state.selectedAddress).forEach((group) => {
        if (state.originalSettings?.PID_SETTING && state.originalSettings?.PID_SETTING[group]) {
          Object.keys(state.selectedAddress[group]).forEach((key) => {
            if (state.originalSettings?.PID_SETTING[group][key]) {
              finalSettings[key] = {
                ...state.originalSettings?.PID_SETTING[group][key],
              };
            }
          });
        }
      });
      state.finalSettings = finalSettings;
    },
    resetSettings: () => initialState,
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchSettingData.pending, (state) => {
        // state.loading = true;
        state.status = 'loading';
        state.error = null;
      })
      .addCase(fetchSettingData.fulfilled, (state, action) => {
        // state.loading = false;
        state.status = 'success';
        state.originalSettings = action.payload;
        state.error = null;
      })
      .addCase(fetchSettingData.rejected, (state, action) => {
        state.status = 'failed'
        state.loading = false;
        state.error = action.payload;
      });
  },
});

export const {
  setOriginalSettings,
  setAddress,
  updateAddress,
  setseletedAddress,
  generateFinalSettings,
  resetSettings,
} = settingSlice.actions;
export default settingSlice.reducer;