import { createSlice, createAsyncThunk } from "@reduxjs/toolkit";
import toast from "react-hot-toast";

export const fetchProfiles = createAsyncThunk(
  "profiles/fetchProfiles",
  async () => {
    return { 
      profiles: [
        {
           profileName: "TEST PROFILE",
           profileType: "CUSTOM PROFILE",
           steps: [
             { SV: "50", DELAY: "3600" },
             { SV: "100", DELAY: "7200" }
           ]
        }
      ] 
    };
  }
);

export const saveProfiles = createAsyncThunk(
  "profiles/saveProfiles",
  async ({ profiles }) => {
    console.log("Mock saving static profiles:", profiles);
    await new Promise((resolve) => setTimeout(resolve, 500));
    return { success: true };
  }
);

const profilesSlice = createSlice({
  name: "profiles",
  initialState: {
    profiles: [],
    loading: false,
    error: null,
  },
  reducers: {
    addProfile: (state, action) => {
      const newProfile = action.payload;
      const isDuplicate = state.profiles.some(
        (profile) => profile.profileName === newProfile.profileName
      );
      if (isDuplicate) {
        toast.error("PROFILE ALREADY EXISTS");
        return;
      }
      state.profiles.push(newProfile);
      toast.success("PROFILE ADDED");
    },
    deleteProfile: (state, action) => {
      const index = action.payload;
      state.profiles.splice(index, 1);
      toast.success("PROFILE REMOVED");
    },
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchProfiles.pending, (state) => {
        state.loading = true;
        state.error = null;
      })
      .addCase(fetchProfiles.fulfilled, (state, action) => {
        state.loading = false;
        state.profiles = action.payload.profiles;
      })
      .addCase(fetchProfiles.rejected, (state, action) => {
        state.loading = false;
        state.error = action.error.message;
        toast.error("FAILED TO FETCH PROFILES");
      })
      .addCase(saveProfiles.pending, (state) => {
        state.loading = true;
      })
      .addCase(saveProfiles.fulfilled, (state) => {
        state.loading = false;
        toast.success("PROFILES SAVED EFFECTIVELY");
      });
  },
});

export const { addProfile, deleteProfile } = profilesSlice.actions;
export default profilesSlice.reducer;
