// import { createSlice } from '@reduxjs/toolkit';

// const formSlice = createSlice({
//   name: 'form',
//   initialState: {
//     value: '',
//     batchid: '',
//     alarmDelay: '',
//     password: '',
//     loading: false, 
//   },
//   reducers: {
//     updateField: (state, action) => {
//       const { field, value } = action.payload;
//       state[field] = value;
//     },
//     setLoading: (state, action) => {
//       state.loading = action.payload; 
//     },
//     clearFields: (state) => {
//       state.value = '';
//       state.batchid = '';
//       state.alarmDelay = '';
//       state.password = '';
//     },
//   },
// });

// export const { updateField, setLoading, clearFields } = formSlice.actions;

// // Selector for determining button state
// export const isSetButtonDisabled = (state) => {
//   const { value, batchid, alarmDelay, password, loading } = state.form;
//   return (
//     loading || // Disable button when loading
//     !password || // Password is mandatory
//     !batchid ||
//     // (!value && !batchid && !alarmDelay) // At least one field (other than password) must have data
//     (!value && !alarmDelay && !batchid)

//   );
// };

// export default formSlice.reducer;


import { createSlice } from '@reduxjs/toolkit';

const formSlice = createSlice({
  name: 'form',
  initialState: {
    value: '',
    batchid: '',
    alarmDelay: '',
    hours: '',
    minutes: '',
    seconds: '',
    password: '',
    loading: false,
  },
  reducers: {
    updateField: (state, action) => {
      const { field, value } = action.payload;
      state[field] = value;
    },
    setLoading: (state, action) => {
      state.loading = action.payload;
    },
    clearFields: (state) => {
      state.value = '';
      state.batchid = '';
      state.alarmDelay = '';
      state.hours = '';
      state.minutes = '';
      state.seconds = '';
      state.password = '';
    },
  },
});

export const { updateField, setLoading, clearFields } = formSlice.actions;

export const isSetButtonDisabled = (state) => {
  const { value, batchid, alarmDelay, password, loading } = state.form;
  return (
    loading ||
    !password ||
    !batchid ||
    (!value && !alarmDelay && !batchid)
  );
};

export default formSlice.reducer;