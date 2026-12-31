import React, { useState } from 'react';
import Button from '../Button';
import toast from 'react-hot-toast';
import { setSoftAlarm } from '../../services/deviceService';


const SoftAlarm = ({ onResponse, softAlarmThreshold, slaveMake, slaveModel, alarmSlaveId, alarmSlaveNo, setShowSoftAlarm, DCN_Name }) => {
    const [lowThreshold, setLowThreshold] = useState('0');
    const [highThreshold, setHighThreshold] = useState('');
    const [alarmAction, setAlarmAction] = useState('ENABLE');
    const [loading, setLoading] = useState(false);
    const softAlarm = (!lowThreshold || !highThreshold);

    const handleSave = async () => {
        const toastid = toast.loading("Setting Alert")
        setLoading(true)
        const data = {
            PID_SOFT_SETTING: {
                SLAVE_ID: alarmSlaveId,
                SLAVE_NO: alarmSlaveNo,
                SLAVE_MAKE: slaveMake,
                SLAVE_MODEL: slaveModel,
                SOFT_ALARM: {
                    PARAMETER_NAME: "",
                    ALARM_LOW_THRESHOLD: lowThreshold,
                    ALARM_HIGH_THRESHOLD: highThreshold,
                    ALARM_ACTION: alarmAction,
                },
            },
        };

        try {
            const responseData = await setSoftAlarm(data);
            if (onResponse) {
                onResponse({ data: responseData })
            }
            toast.success(`${responseData}`, {
                id: toastid,
                duration: 1500
            })
            setShowSoftAlarm(false)
        } catch (error) {
            setLoading(false)
            toast.error(`${error || "Failed to set alert"}`, {
                id: toastid,
                duration: 2000
            })
            if (onResponse) {
                onResponse({ success: false, error });
            }
            setShowSoftAlarm(false)
        } finally {
            setLoading(false)
        }
    };

    return (
        <div className="space-y-8 py-4">
            <div className="grid grid-cols-1 gap-6">
                {/* Current Status Badge */}
                <div className="flex items-center justify-between p-4 bg-gray-50 rounded-2xl border border-gray-100">
                    <span className="text-[10px] text-gray-500 font-bold tracking-[0.2em] uppercase">Current Threshold</span>
                    <span className="text-gray-900 font-mono font-bold tracking-widest">{softAlarmThreshold || "N/A"}</span>
                </div>

                <div className="space-y-5">
                    {/* Input Field */}
                    <div>
                        <label className="block text-[10px] text-gray-500 font-bold tracking-[0.2em] uppercase mb-2 ml-1">New Threshold</label>
                        <input
                            type="text"
                            className="w-full bg-gray-50 border border-gray-200 rounded-xl p-4 text-gray-900 font-mono text-sm focus:border-orange-500/50 outline-none transition-all placeholder:text-gray-300"
                            placeholder="0.00"
                            value={highThreshold}
                            onChange={(e) => {
                                const value = e.target.value;
                                const regex = /^(\d{1,3}(\.\d{0,1})?)?$/;
                                if (value === '' || regex.test(value)) {
                                    setHighThreshold(value);
                                }
                            }}
                        />
                    </div>

                    {/* Alarm State Toggle */}
                    <div>
                        <label className="block text-[10px] text-gray-500 font-bold tracking-[0.2em] uppercase mb-2 ml-1">Alarm Action</label>
                        <div className="grid grid-cols-2 gap-2 p-1 bg-gray-100 rounded-xl">
                            <button
                                onClick={() => setAlarmAction("ENABLE")}
                                className={`py-3 px-4 rounded-lg text-[10px] font-black tracking-widest transition-all ${
                                    alarmAction === "ENABLE"
                                        ? "bg-orange-500 text-white shadow-lg shadow-orange-500/20"
                                        : "text-gray-400 hover:text-gray-600"
                                }`}
                            >
                                ENABLE
                            </button>
                            <button
                                onClick={() => setAlarmAction("DISABLE")}
                                className={`py-3 px-4 rounded-lg text-[10px] font-black tracking-widest transition-all ${
                                    alarmAction === "DISABLE"
                                        ? "bg-gray-900 text-white shadow-lg shadow-gray-900/30"
                                        : "text-gray-400 hover:text-gray-600"
                                }`}
                            >
                                DISABLE
                            </button>
                        </div>
                    </div>
                </div>
            </div>

            {/* Action Button */}
            <div className="pt-2">
                <button
                    onClick={handleSave}
                    disabled={loading || softAlarm}
                    className="w-full py-4 bg-gradient-to-br from-orange-400 to-orange-600 text-white text-[10px] font-black tracking-[0.4em] rounded-xl shadow-xl shadow-orange-500/20 hover:shadow-orange-500/40 hover:scale-[1.01] active:scale-[0.99] disabled:opacity-50 disabled:grayscale disabled:cursor-not-allowed transition-all uppercase"
                >
                    {loading ? "Saving Records..." : "Save Settings"}
                </button>
            </div>
        </div>
    );
};

export default SoftAlarm;
