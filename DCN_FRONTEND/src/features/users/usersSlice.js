import { createSlice, createAsyncThunk } from "@reduxjs/toolkit";
import toast from "react-hot-toast";

// Mock fetch until endpoint is defined
export const fetchUsers = createAsyncThunk(
  "users/fetchUsers",
  async () => {
    return { 
      users: [
        {
           name: "EMERTECH",
           empId: "ET001",
           password: "EMERTECH@WDL"
        }
      ] 
    };
  }
);

// Formatted payload saving mock as per user instruction to replicate DCN
export const saveUsers = createAsyncThunk(
  "users/saveUsers",
  async ({ users }) => {
    console.log("Saving users payload template:", users);
    // Mimic API delay
    await new Promise((resolve) => setTimeout(resolve, 500));
    return { success: true };
  }
);

const usersSlice = createSlice({
  name: "users",
  initialState: {
    users: [],
    loading: false,
    error: null,
  },
  reducers: {
    addUser: (state, action) => {
      const newUser = action.payload;
      const isDuplicate = state.users.some(
        (user) => user.empId === newUser.empId
      );
      if (isDuplicate) {
        toast.error("USER ALREADY EXISTS (EmpId must be unique)");
        return;
      }
      state.users.push({...newUser, password: Buffer.from(newUser.password).toString('base64')}); // Simple mock encoding
      toast.success("USER ADDED TO LIST");
    },
    deleteUser: (state, action) => {
      const index = action.payload;
      state.users.splice(index, 1);
      toast.success("USER REMOVED");
    },
    updateUser: (state, action) => {
      const { index, field, value } = action.payload;
      state.users[index][field] = value;
    },
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchUsers.pending, (state) => {
        state.loading = true;
        state.error = null;
      })
      .addCase(fetchUsers.fulfilled, (state, action) => {
        state.loading = false;
        state.users = action.payload.users;
      })
      .addCase(fetchUsers.rejected, (state, action) => {
        state.loading = false;
        state.error = action.error.message;
        toast.error("FAILED TO FETCH USERS");
      })
      .addCase(saveUsers.pending, (state) => {
        state.loading = true;
        state.error = null;
      })
      .addCase(saveUsers.fulfilled, (state) => {
        state.loading = false;
        toast.success("USERS CONFIGURED SUCCESSFULLY");
      })
      .addCase(saveUsers.rejected, (state, action) => {
        state.loading = false;
        state.error = action.error.message;
        toast.error("FAILED TO SAVE USERS");
      });
  },
});

export const { addUser, deleteUser, updateUser } = usersSlice.actions;
export default usersSlice.reducer;
