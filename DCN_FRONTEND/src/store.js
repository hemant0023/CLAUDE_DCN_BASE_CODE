import { configureStore } from '@reduxjs/toolkit';
import tableReducer from './slice/tableSlice';
import formReducer from './slice/setSVSlice';
import devicesReducer from "./features/devices/devicesSlice";
import folderReducer from './slice/folderSlice';
import graphReducer from  "./slice/graphSlice"
import settingReducer from "./slice/settingSlice"
import liveDataReducer from "./features/devices/liveDataSlice";
import usersReducer from "./features/users/usersSlice";
import profilesReducer from "./features/profiles/profilesSlice";

const store = configureStore({
  reducer: {
    table: tableReducer,
    form: formReducer,
    devices:devicesReducer,
    folder:folderReducer,
    pidLiveData: graphReducer,
    settings:settingReducer,
    liveData: liveDataReducer,
    users: usersReducer,
    profiles: profilesReducer
  },
});

export default store;
