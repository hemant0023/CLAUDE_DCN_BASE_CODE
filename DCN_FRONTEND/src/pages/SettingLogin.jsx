import React, { useState } from "react";
import Button from "../components/Button";
import { login as apiLogin } from "../services/deviceService";
import { useNavigate } from "react-router-dom";
import { useAuth } from "../context/AccessContext";
import toast from "react-hot-toast";
import { useLocation } from "react-router-dom";

const SettingLogin = () => {
    const location = useLocation()
    const [formData, setFormData] = useState({
        deviceId: "",
        password: "",
    });
    const rawData = location.state;
    const [loading, setLoading] = useState(false);
    const [error, setError] = useState("");
    const [showPassword, setShowPassword] = useState(false);
    const navigate = useNavigate();
    const { login } = useAuth();

    const handleChange = (e) => {
        setFormData({ ...formData, [e.target.name]: e.target.value });
    };

    const handleSubmit = async (e) => {
        e.preventDefault();
        setLoading(true);
        setError("");

        try {
            await apiLogin(formData.deviceId, formData.password);
            login();
            toast.success("Login Successful");
            navigate("/deviceSettings", { state: rawData });
        } catch (error) {
            setError(error || "Login failed. Please check your credentials.");
            toast.error(error || "Login failed. Please check your credentials.");
        }

        setLoading(false);
    };

    return (
        <div className="bg-gradient-to-r from-orange-300 via-white to-blue-300 h-screen w-screen flex flex-col items-center">


            <div className="flex flex-col items-center border-gray-400 border rounded-xl p-6 shadow-md mt-24 h-auto w-80">
                <p className="text-[#E76F00] text-3xl font-bold font-sans mt-5">LOGIN</p>
                <form className="w-full flex flex-col gap-4 mt-12" onSubmit={handleSubmit}>
                    {/* Device ID Input */}
                    <div className="flex items-center relative">
                        <input
                            type="text"
                            name="deviceId"
                            value={formData.deviceId}
                            placeholder="Username"
                            onChange={handleChange}
                            className="border-b border-gray-600 px-2 py-2 w-full bg-transparent focus:outline-none focus:border-blue-500"
                            required
                        />
                    </div>

                    {/* Password Input */}
                    <div className="flex items-center relative">
                        <input
                            type={showPassword ? "text" : "password"}
                            name="password"
                            value={formData.password}
                            placeholder="Password"
                            onChange={handleChange}
                            className="border-b border-gray-600 px-2 py-2 w-full bg-transparent focus:outline-none focus:border-blue-500"
                            required
                        />
                        <button
                            type="button"
                            className="absolute right-3 top-2 text-gray-600"
                            onClick={() => setShowPassword(!showPassword)}
                        >
                            {showPassword ? (
                                <svg
                                    width="16px"
                                    height="16px"
                                    viewBox="0 0 15 15"
                                    fill="none"
                                    stroke="#000000"
                                    strokeLinecap="round"
                                    strokeLinejoin="round"
                                    strokeWidth="1.5"
                                >
                                    <path d="m1.75 8s2-4.25 6.25-4.25 6.25 4.25 6.25 4.25-2 4.25-6.25 4.25-6.25-4.25-6.25-4.25z" />
                                    <circle cx="8" cy="8" r="1.25" fill="#000000" />
                                </svg>
                            ) : (
                                <svg
                                    width="16px"
                                    height="16px"
                                    viewBox="0 0 15 15"
                                    xmlns="http://www.w3.org/2000/svg"
                                    fill="none"
                                    stroke="#000000"
                                    strokeLinecap="round"
                                    strokeLinejoin="round"
                                    strokeWidth="1.5"
                                >
                                    <path d="m8.75 3.75c3.5.5 5.5 4.25 5.5 4.25s-.5 1.25-1.5 2.25m-2.5 1.5c-6 2-8.5-3.75-8.5-3.75s.5-1.75 3-3.25" />
                                    <path d="m8.625 9.08253a1.25 1.25 0 0 1 -1.64894 -.36556 1.25 1.25 0 0 1 .22046 -1.67453l.80348.95756z" fill="#000000" />
                                    <path d="m3.75 1.75 8.5 12.5" />
                                </svg>
                            )}
                        </button>
                    </div>

                    {error && <p className="text-red-500 text-sm text-center">{error}</p>}

                    <Button
                        variant="primary"
                        className="ml-3 mt-6 bg-gradient-to-b from-[#E76F00] to-[#DC5500] text-white font-bold py-2 rounded-full w-60 hover:from-orange-400 hover:via-orange-600 hover:to-orange-900 transition duration-300"
                        label={loading ? "Logging in..." : "Login"}
                        type="submit"
                        disabled={loading}
                    />
                </form>
            </div>
        </div>
    );
};

export default SettingLogin;
