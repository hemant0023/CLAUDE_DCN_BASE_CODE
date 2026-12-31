// import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
// import axios from 'axios';

// export const fetchTableData = createAsyncThunk('table/fetchTableData', async () => {
//   const response = await axios.get('/SAVED_PID_SETTING_DATA', {
//     params: {
//       REFRESH: "FALSE",
//       SLAVE_ID: 1,
//       SLAVE_NAME: "DIV-01",
//       SLAVE_MAKE: "AUTONICS",
//       SLAVE_MODEL: "TK4S",
//       SLAVE_NO: 1,
//     },
//   }); 
//   const data = response.data;


//   return Object.entries(data.PID_SETTING).map(([key, value]) => ({
//     id: key,
//     ...value,
//   }));
// });

// const tableSlice = createSlice({
//   name: 'table',
//   initialState: {
//     data: [],
//     selectedRows: [],
//     status: 'idle',
//     error: null,
//   },
//   reducers: {
//     updateValue: (state, action) => {
//       const { id, value, targetField } = action.payload;
//       state.data = state.data.map((item) =>
//         item.id === id
//           ? {
//               ...item,
//               [targetField]: value, 
//             }
//           : item
//       );
//     },



//     toggleRowSelection: (state, action) => {
//         const { id, isSelected } = action.payload;
//         if (isSelected) {
//           state.selectedRows.push(id);
//         } else {
//           state.selectedRows = state.selectedRows.filter((rowId) => rowId !== id);
//         }
//       },
//   },
//   extraReducers: (builder) => {
//     builder
//       .addCase(fetchTableData.pending, (state) => {
//         state.status = 'loading';
//       })
//       .addCase(fetchTableData.fulfilled, (state, action) => {
//         state.status = 'succeeded';
//         state.data = action.payload;
//       })
//       .addCase(fetchTableData.rejected, (state, action) => {
//         state.status = 'failed';
//         state.error = action.error.message;
//       });
//   },
// });

// export const { updateValue, toggleRowSelection } = tableSlice.actions;

// export default tableSlice.reducer;



import { createSlice, createAsyncThunk } from '@reduxjs/toolkit';
import axios from 'axios';
import { BASE_URL } from '../config';

// Fetch table data
export const fetchTableData = createAsyncThunk('table/fetchTableData', async () => {
  const response = await axios.get(`${BASE_URL}/SAVED_PID_SETTING_DATA`, {
    params: {
      REFRESH: "FALSE",
      SLAVE_ID: 2,
      SLAVE_NAME: "DIV-01",
      SLAVE_MAKE: "AUTONICS",
      SLAVE_MODEL: "TK4S",
      SLAVE_NO: 1,
    },
  });
  const data = response.data;
  return Object.entries(data.PID_SETTING).map(([key, value]) => ({
    id: key,
    ...value,
  }));
});

// Submit table data
export const submitTableData = createAsyncThunk(
  'table/submitTableData',
  async (_, { getState, rejectWithValue }) => {
    const { data, selectedRows } = getState().table;

    if (selectedRows.length === 0) {
      return rejectWithValue('No rows selected.');
    }

    const result = {
      PID_SETTING: {
        PARAMETER_COUNT: selectedRows.length,
        SLAVE_ID: 1,
        SLAVE_NAME: "DIV-01",
        SLAVE_MAKE: "AUTONICS",
        SLAVE_MODEL: "TK4S",
      },
    };

    selectedRows.forEach((rowId) => {
      const param = data.find((item) => item.id === rowId);
      if (param) {
        result.PID_SETTING[`${rowId}`] = {
          PARAMETER_NAME: param.PARAMETER_NAME,
          MIN_VALUE: param.MIN_VALUE || 0,
          MAX_VALUE: param.MAX_VALUE || 4,
          CURRENT_VALUE: parseFloat(param.CURRENT_VALUE),
          UPDATED_VALUE:
            param.DEFAULT_VALUE !== undefined
              ? parseFloat(param.DEFAULT_VALUE)
              : parseFloat(param.CURRENT_VALUE),
        };
      }
    });



    try {
      const response = await axios.post(`${BASE_URL}/PID_SETTING`, result);
      return response.data;
    } catch (error) {
      return rejectWithValue(error.message);
    }
  }
);

const tableSlice = createSlice({
  name: 'table',
  initialState: {
    data: [],
    selectedRows: [],
    status: 'idle',
    error: null,
    submitStatus: 'idle',
    submitError: null,
  },
  reducers: {
    updateValue: (state, action) => {
      const { id, value, targetField } = action.payload;
      state.data = state.data.map((item) =>
        item.id === id
          ? {
            ...item,
            [targetField]: value,
          }
          : item
      );
    },
    toggleRowSelection: (state, action) => {
      const { id, isSelected } = action.payload;
      if (isSelected) {
        state.selectedRows.push(id);
      } else {
        state.selectedRows = state.selectedRows.filter((rowId) => rowId !== id);
      }
    },
  },
  extraReducers: (builder) => {
    builder
      .addCase(fetchTableData.pending, (state) => {
        state.status = 'loading';
      })
      .addCase(fetchTableData.fulfilled, (state, action) => {
        state.status = 'succeeded';
        state.data = action.payload;
      })
      .addCase(fetchTableData.rejected, (state, action) => {
        state.status = 'failed';
        state.error = action.error.message;
      })
      .addCase(submitTableData.pending, (state) => {
        state.submitStatus = 'loading';
        state.submitError = null;
      })
      .addCase(submitTableData.fulfilled, (state) => {
        state.submitStatus = 'succeeded';
        state.submitError = null;
      })
      .addCase(submitTableData.rejected, (state, action) => {
        state.submitStatus = 'failed';
        state.submitError = action.payload;
      });
  },
});

export const { updateValue, toggleRowSelection } = tableSlice.actions;

export default tableSlice.reducer;
