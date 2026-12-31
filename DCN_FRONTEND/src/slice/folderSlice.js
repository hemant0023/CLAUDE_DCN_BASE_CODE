
import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import axios from 'axios';
import { BASE_URL } from '../config';

const initialState = {
  fileRecords: {},
  selectedFile: null,
  selectedSubFolder: null,
  selectedFileContent: null,
  status: 'idle',
  error: null,
};

export const fetchFolderData = createAsyncThunk(
  "folder/fetchFolderData",
  async (_, { rejectWithValue }) => {
    try {
      const response = await axios.get(`${BASE_URL}/REPORT_FILE_NAME_GET?REFRESH=TRUE`);

      // const response = await axios.get("http://localhost:3000/fileFolder")
      console.log(response);

      return response.data.SD_CARD_FOLDER_RECORD;
    } catch (error) {
      console.error("Error fetching folder data:", error);
      return rejectWithValue(error?.response?.data);
    }
  }
);


const folderSlice = createSlice({
  name: 'folder',
  initialState,
  reducers: {
    goBack: (state) => {
      if (state.selectedFileContent) {
        state.selectedFileContent = null;
      } else if (state.selectedSubFolder) {
        state.selectedSubFolder = null;
      } else if (state.selectedFile) {
        state.selectedFile = null;
      }
    },
    selectFile: (state, action) => {
      state.selectedFile = action.payload;
      state.selectedSubFolder = null;
      state.selectedFileContent = null;
    },
    selectSubFolder: (state, action) => {
      state.selectedSubFolder = action.payload;
      state.selectedFileContent = null;
    },
    selectFileContent: (state, action) => {
      state.selectedFileContent = action.payload;
    },
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchFolderData.pending, (state) => {
        state.status = 'loading';
      })
      .addCase(fetchFolderData.fulfilled, (state, action) => {
        state.status = 'succeeded';
        state.fileRecords = action.payload;
      })
      .addCase(fetchFolderData.rejected, (state, action) => {
        state.status = 'failed';
        state.error = action.payload;
      })
  },
});

export const { selectFile, selectSubFolder, selectFileContent, goBack } = folderSlice.actions;

export default folderSlice.reducer;