import React, { useState } from "react";
import { useNavigate } from "react-router-dom";
import { useAuth } from "../context/AuthContext";
import toast from "react-hot-toast";
import { mainLogin } from "../services/deviceService";
import { Card, Input, Button } from "../components/ui";
import { HiOutlineUser, HiOutlineLockClosed } from "react-icons/hi";

function LoginPage() {
    const [formData, setFormData] = useState({
        deviceId: "",
        password: "",
    });
    const [loading, setLoading] = useState(false);
    const [showPassword, setShowPassword] = useState(false);
    const navigate = useNavigate();
    const { login } = useAuth();

    const handleChange = (e) => {
        const { name, value } = e.target;
        setFormData({ ...formData, [name]: value });
    };

    const handleSubmit = async (e) => {
        e.preventDefault();
        setLoading(true);

        if (!formData.deviceId || !formData.password) {
            toast.error("DeviceId and password are required!");
            setLoading(false);
            return;
        }

        try {
            await mainLogin(formData.deviceId, formData.password);
            login();
            toast.success("SIGN IN SUCCESSFUL");
            navigate("/LIVE");
        } catch (error) {
            toast.error("FAILED TO LOGIN");
        } finally {
            setLoading(false);
        }
    };

    return (
        <div className="min-h-screen w-full bg-industrial-50 flex flex-col items-center justify-center p-6 bg-[radial-gradient(#e5e7eb_1px,transparent_1px)] [background-size:16px_16px]">
            {/* Header / Logo Section */}
            {/* <div className="mb-12 transition-all duration-700 animate-in fade-in slide-in-from-top-4">
                <img
                    src="SENSEWELL_LOGO.jpg"
                    alt="Sensewell Logo"
                    className="h-16 w-auto drop-shadow-sm filter grayscale hover:grayscale-0 transition-all duration-500"
                />
            </div> */}

            {/* Login Card */}
            <Card
                className="w-full max-w-sm border-industrial-200/60 shadow-industrial-lg animate-in fade-in zoom-in-95 duration-500"
                title="System Access"
                subtitle="Enter your device credentials to continue"
            >
                <form className="space-y-6" onSubmit={handleSubmit}>
                    <Input
                        label="User Credentials"
                        name="deviceId"
                        value={formData.deviceId}
                        placeholder="e.g. DCN-001"
                        onChange={handleChange}
                        disabled={loading}
                        icon={HiOutlineUser}
                        required
                    />

                    <div className="relative">
                        <Input
                            label="Security Password"
                            type={showPassword ? "text" : "password"}
                            name="password"
                            value={formData.password}
                            placeholder="••••••••"
                            onChange={handleChange}
                            disabled={loading}
                            icon={HiOutlineLockClosed}
                            required
                        />
                        <button
                            type="button"
                            className="absolute right-3 top-[34px] text-industrial-400 hover:text-industrial-600 transition-colors p-1"
                            onClick={() => setShowPassword(!showPassword)}
                        >
                        </button>
                    </div>

                    <Button
                        variant="primary"
                        loading={loading}
                        disabled={loading}
                        className="w-full py-3 mt-4"
                        label={loading ? "Verifying..." : "Authorize Access"}
                        type="submit"
                    />


                </form>
            </Card>

        </div>
    );
}

export default LoginPage;
