import { Navigate } from "react-router-dom";
import { useAuth } from "../context/AccessContext";

const SettingProtected = ({ children }) => {
  const { isAuthenticated } = useAuth();
  return isAuthenticated ? children : <Navigate to="/settingLogin" />;
};

export default SettingProtected;
