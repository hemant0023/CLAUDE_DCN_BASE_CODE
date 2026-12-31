import { BrowserRouter as Router, Routes, Route, useLocation } from "react-router-dom";
import { LiveStatusProvider } from "../context/LiveStatusContext";
import NewDataLogger from "../pages/NewDataLogger";
import Navbar from "./Navbar";
import DeviceConfiguration from "../pages/DeviceConfiguration";
import Live from "../pages/Live";
import LiveMonitor from "../pages/LiveMonitor";
import ReportView from "../pages/ReportView";
import Groupings from "./Groupings";
import SelectedSettings from "./SelectedSetting";
import SettingLogin from "../pages/SettingLogin";
import SettingProtected from "./SettingProtected";
import TestGraph from "../pages/TestGraph";
import Report from "../pages/Report";
import ErrorBoundary from "./ErrorBoundary";
import LiveGraphPage from "../pages/LiveGraph";
import SettingsPage from "../pages/Settings";
import ProductionSection from "./production/ProductionSection";
import CryptoChartTest from "../pages/CryptoChartTest";
import { useLiveWebSocket } from "../hooks/useLiveWebSocket";
import { useEffect } from "react";
import { useDispatch, useSelector } from "react-redux";
import { fetchLiveData, updateLiveData, setConnected } from "../features/devices/liveDataSlice";
import { BASE_URL } from "../config";

function Main() {
    const { isPaused } = useSelector((state) => state.liveData);
    const dispatch = useDispatch();
    const location = useLocation();

    const activeLivePaths = ['/LIVE', '/live-graph', '/GRAPH'];
    useLiveWebSocket(activeLivePaths);


    return (
        <LiveStatusProvider>
            <Navbar />
            <Routes>
                <Route path="/LIVE" element={<Live />} />
                <Route path="/settings" element={<SettingsPage />} />
                <Route path="/production" element={<div className="p-8"><ProductionSection /></div>} />
                <Route path="/Datalogger" element={<NewDataLogger />} />
                <Route path="/DeviceConfiguration" element={<DeviceConfiguration />} />
                {/* <Route path="/deviceSettings" element={<SettingProtected><Groupings/></SettingProtected>}/> */}
                <Route path="/deviceSettings" element={<Groupings />} />
                <Route path="/selectedSettings" element={<SelectedSettings />} />
                <Route path="/report" element={<Report />} />
                {/* <Route path="/Graph" element={<ErrorBoundary><LiveMonitor/></ErrorBoundary>}/> */}
                <Route path="/ReportView" element={<ReportView />} />
                <Route path="/settingLogin" element={<SettingLogin />} />
                <Route path="/live-graph" element={<LiveGraphPage />} />
                <Route path="testGraph" element={<TestGraph />} />
                <Route path="/GRAPH" element={<CryptoChartTest />} />
            </Routes>
        </LiveStatusProvider>
    );
}

export default Main;
