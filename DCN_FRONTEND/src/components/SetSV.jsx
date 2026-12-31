import React, { useState, useEffect } from 'react';
import { useDispatch, useSelector } from 'react-redux';
import { updateField, setLoading, clearFields, isSetButtonDisabled } from '../slice/setSVSlice';
import { useLiveStatusContext } from '../context/LiveStatusContext';
import Button from './Button';
import axios from 'axios';
import { BASE_URL } from '../config';
import { X, Eye, EyeOff } from 'lucide-react';
import Portal from './ui/Portal';

const SetSV = ({ decimalPointInteger, selectedSlaveId, selectedSlaveNo, deviceName, slaveMake, slaveModel, setShowSetSV, DCN_Name, setValueHigh, setValueLow, batchId }) => {
  const [error, setError] = useState('');
  const [showPassword, setShowPassword] = useState(false);
  const { setsvResponse, setResponseData } = useLiveStatusContext();
  const dispatch = useDispatch();
  const formState = useSelector((state) => state.form);
  const isDisabled = useSelector(isSetButtonDisabled);
  const [batchIdState, setBatchIdState] = useState(batchId || '');
  const [steps, setSteps] = useState([{ SV: formState.value || '', DELAY: '' }]);
  const [profile, setProfile] = useState('no-profile');
  const [editProfile, setEditProfile] = useState(true);
  const [noProfile, setNoProfile] = useState(true);
  const [svErrors, setSvErrors] = useState({});
  const [alarmDelayHMS, setAlarmDelayHMS] = useState({ hours: '', minutes: '5', seconds: '' });
  const alarmDelayHigh = 3600 * 100; // 100 hours in seconds
  const [logRateHMS, setlogRateHMS] = useState({ hour: "", minutes: "", seconds: "15" });
  const [logRateError, setlogRateError] = useState("");


  console.log("dcnName : ", DCN_Name)

  function getISTDateTime() {
    const now = new Date();
    now.setMinutes(now.getMinutes() + 330);
    const date = `${now.getUTCDate()} ${now.toLocaleString('en-US', { month: 'short', timeZone: 'UTC' })} ${now.getUTCFullYear()}`;
    const hours = now.getUTCHours();
    const minutes = now.getUTCMinutes();
    const formattedTime = `${(hours % 12) || 12}:${minutes.toString().padStart(2, '0')} ${hours >= 12 ? 'PM' : 'AM'}`;
    return { date, time: formattedTime };
  }

  const convertToSeconds = (h, m, s) => {
    const hours = parseInt(h || 0);
    const mins = parseInt(m || 0);
    const secs = parseInt(s || 0);
    return (hours * 3600) + (mins * 60) + secs;
  };

  useEffect(() => {
    if (error) {
      const timer = setTimeout(() => {
        setError('');
      }, 3000);
      return () => clearTimeout(timer);
    }
    if (svErrors) {
      const timer = setTimeout(() => {
        setSvErrors({});
      }, 3000);
      return () => clearTimeout(timer);
    }
  }, [error, svErrors]);

  useEffect(() => {
    if (batchId) {
      dispatch(updateField({ field: 'batchid', value: batchId }));
      setBatchIdState(batchId);
    }
  }, [batchId, dispatch]);

  const handleProfileSelect = (value) => {
    setProfile(value);
    setSvErrors({});
    if (value === 'custom') {
      setNoProfile(false);
      setEditProfile(true);
      setSteps([{ SV: '', DELAY: '' }]);
      setAlarmDelayHMS({ hours: '', minutes: '5', seconds: '' });
    } else if (value === 'no-profile') {
      setEditProfile(true);
      setNoProfile(true);
      setSteps([{ SV: formState.value || '', DELAY: '' }]);
      setAlarmDelayHMS({ hours: '', minutes: '5', seconds: '' });
    }
    handleSubmitState();
  };

  const addStep = () => {
    if (steps.length < 8) {
      setSteps([...steps, { SV: '', DELAY: '' }]);
    }
  };

  const removeStep = () => {
    if (steps.length > 1) {
      setSteps(steps.slice(0, -1));
    }
  };

  const validateSVInput = (value, index) => {
    let isFormatValid = false;
    let numericValue = 0;
    let errorMessage = '';
    if (decimalPointInteger === 1) {
      isFormatValid = /^\d*$/.test(value);
      numericValue = parseInt(value);
      if (!isFormatValid && value !== '') {
        errorMessage = 'Decimals not allowed';
      }
    } else if (decimalPointInteger === 10) {
      isFormatValid = /^\d*\.?\d{0,1}$/.test(value);
      numericValue = parseFloat(value);
      if (!isFormatValid && value !== '') {
        errorMessage = 'Only one decimal place allowed';
      }
    }
    setSvErrors(prev => {
      const newErrors = { ...prev };
      const error = errorMessage || (value !== '' && isFormatValid && (numericValue < setValueLow || numericValue > setValueHigh)
        ? `Value must be between ${setValueLow} and ${setValueHigh}` : '');
      if (error) {
        newErrors[index] = error;
      } else {
        delete newErrors[index];
      }
      return newErrors;
    });
    if ((!isFormatValid || (numericValue < setValueLow || numericValue > setValueHigh)) && value !== '') {
      return steps[index].SV;
    }
    return value;
  };

  const handleStepChange = (index, field, value) => {
    const newSteps = [...steps];
    if (field === 'SV') {
      const validatedValue = validateSVInput(value, index);
      newSteps[index][field] = validatedValue;
      if (index === 0 && noProfile) {
        dispatch(updateField({ field: 'value', value: validatedValue }));
      }
    } else {
      newSteps[index][field] = value;
    }
    setSteps(newSteps);
    handleSubmitState();
  };

  const checkSteps = () => {
    if (noProfile) {
      const step = steps[0];
      return step.SV !== '' && !isNaN(step.SV) && !svErrors[0];
    } else {
      return steps.every((step, index) =>
        step.SV !== '' &&
        !isNaN(step.SV) &&
        step.DELAY !== '' &&
        !isNaN(step.DELAY) &&
        !svErrors[index]
      );
    }
  };

  const handleSubmitState = () => {
    const isPasswordFilled = formState.password.trim() !== '';
    const isAnyFieldFilled = batchIdState.trim() !== '' || convertToSeconds(alarmDelayHMS.hours, alarmDelayHMS.minutes, alarmDelayHMS.seconds) > 0;
    const stepsValid = checkSteps();
    dispatch(updateField({ field: 'submitDisabled', value: !(isPasswordFilled && isAnyFieldFilled && stepsValid && Object.keys(svErrors).length === 0) }));
  };

  const handleSubmit = async () => {
    console.log("submit clicked");
    const password = 'Basic ' + btoa(`user:${formState.password}`);
    try {
      dispatch(setLoading(true));
      const payloadData = {
        SLAVE_COUNT: 1,
        SLAVE_1: {
          SLAVE_NO: parseInt(selectedSlaveNo),
          SLAVE_ID: parseInt(selectedSlaveId),
          SLAVE_MAKE: slaveMake,
          SLAVE_MODEL: slaveModel,
          LOCAL_DATE: getISTDateTime().date,
          LOCAL_TIME: getISTDateTime().time
        }
      };
      console.log("payloadData : ", payloadData);
      let parameterCount = 0;
      if (noProfile && steps[0].SV) {
        const inputValue = parseFloat(steps[0].SV);
        const adjustedValue = decimalPointInteger === 10 ? inputValue * 1 : inputValue;
        payloadData.SLAVE_1.SET_VALUE = adjustedValue;
        parameterCount++;
      } else if (!noProfile) {
        const processedSteps = steps.map(step => ({
          SV: decimalPointInteger === 10 ? String(Number(step.SV) * 1) : String(step.SV),
          DELAY: String(step.DELAY)
        }));
        payloadData.SLAVE_1.PROFILE = { STEPS: processedSteps, STEP_COUNT: steps.length };
        payloadData.SLAVE_1.PROFILE_STATUS = !noProfile;
        payloadData.SLAVE_1.REPORT_SCAN_RATE = convertToSeconds(logRateHMS.hour, logRateHMS.minutes, logRateHMS.seconds);
        payloadData.SLAVE_1.PROFILE_NAME = noProfile ? "HIGH TEMP GRADIENT" : "CUSTOM PROFILE";
        if (processedSteps[0].SV) {
          payloadData.SLAVE_1.SET_VALUE = processedSteps[0].SV;
          parameterCount++;
        }
      }
      if (batchIdState) {
        payloadData.SLAVE_1.SLAVE_BATCH_ID = batchIdState;
        parameterCount++;
      }
      const alarmDelaySeconds = convertToSeconds(alarmDelayHMS.hours, alarmDelayHMS.minutes, alarmDelayHMS.seconds);
      if (alarmDelaySeconds > 0) {
        payloadData.SLAVE_1.ALARM_DELAY = alarmDelaySeconds;
        parameterCount++;
      }
      if (formState.password) {
        payloadData.SLAVE_1.SV_PASSWORD = password;
      }
      payloadData.SLAVE_1.PARAMETER_COUNT = parameterCount;

      const payload = { [DCN_Name]: payloadData };
      console.log('sv payload : ', payload);
      const res = await axios.post(`${BASE_URL}/LIVE_DATA_SET_VALUE`, payload);
      console.log('sv response : ', res);

      setResponseData(res?.data || "FAILED TO SET SV");
      setsvResponse(true);
      setShowSetSV(false);
      dispatch(clearFields());
    } catch (error) {
      console.error('Error in handleSubmit:', error); // Add this to log the error
      setResponseData(error?.response?.data?.RESPOND_STATUS);
      setsvResponse(true);
      setShowSetSV(false);
      dispatch(clearFields());
    } finally {
      dispatch(setLoading(false));
    }
  };

  const handleChange = (field, value) => {
    if (field === 'batchid') {
      setBatchIdState(value);
      dispatch(updateField({ field, value }));
      handleSubmitState();
    } else if (field === 'password') {
      dispatch(updateField({ field, value }));
      handleSubmitState();
    }
  };

  return (
    <Portal>
      <div className="fixed inset-0 flex justify-center items-center bg-black/50 backdrop-blur-sm z-50 p-4">
        <div className="flex flex-col w-full max-w-2xl bg-white border border-gray-200 rounded-2xl shadow-2xl relative overflow-hidden animate-in fade-in zoom-in duration-200">
          <div className="absolute top-0 left-0 w-full h-1 bg-gradient-to-r from-orange-500/0 via-orange-500/50 to-orange-500/0"></div>
          
          <div className="p-8">
            {/* Header */}
            <div className="flex justify-between items-start mb-8">
              <div>
                <h2 className="text-2xl font-black text-orange-500 tracking-[0.2em] uppercase">SET SV</h2>
                <div className="flex gap-4 mt-2">
                  <span className="text-[10px] text-gray-500 font-bold tracking-[0.2em] uppercase">DCN: <span className="text-orange-500/80">{DCN_Name}</span></span>
                  <span className="text-[10px] text-gray-500 font-bold tracking-[0.2em] uppercase">DEVICE: <span className="text-orange-500/80">{deviceName}</span></span>
                </div>
              </div>
              <button 
                onClick={() => setShowSetSV(false)}
                className="p-2 hover:bg-gray-100 rounded-xl transition-colors text-gray-400 hover:text-orange-500"
              >
                <X size={24} />
              </button>
            </div>

            <div className="space-y-6 max-h-[70vh] overflow-y-auto pr-2 custom-scrollbar">
              {error && (
                <div className="p-4 bg-red-50 border border-red-200 rounded-xl text-red-500 text-xs font-bold tracking-wider animate-pulse uppercase">
                  {error}
                </div>
              )}

              {/* Batch ID and Profile Selection */}
              <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Batch ID</label>
                  <input
                    type="text"
                    value={batchIdState}
                    onChange={(e) => handleChange('batchid', e.target.value)}
                    placeholder="ENTER BATCH ID"
                    className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm focus:border-orange-500/50 outline-none transition-all placeholder:text-gray-300"
                  />
                </div>
                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Profile Select</label>
                  <select
                    value={profile}
                    onChange={(e) => handleProfileSelect(e.target.value)}
                    className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm focus:border-orange-500/50 outline-none transition-all appearance-none cursor-pointer"
                  >
                    <option value="no-profile">ONLY SET POINT</option>
                    <option value="custom">CUSTOM PROFILE</option>
                  </select>
                </div>
              </div>

              {/* Range Hint */}
              <div className="p-3 bg-gray-50 rounded-xl border border-gray-100 text-[10px] text-center font-bold tracking-widest text-gray-500">
                {setValueLow === setValueHigh ? (
                  <span className="text-red-500">PID IS INITIALIZING...</span>
                ) : (
                  <span className="uppercase italic">Acceptable SV Range: {setValueLow} to {setValueHigh}</span>
                )}
              </div>

              {/* Steps Section */}
              {!noProfile ? (
                <div className="space-y-4">
                  <div className="overflow-hidden border border-gray-200 rounded-xl">
                    <table className="w-full">
                      <thead className="bg-gray-50">
                        <tr>
                          <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-left">Step</th>
                          <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase">SV</th>
                          <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase">Delay (H:M:S)</th>
                          <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-center">Actions</th>
                        </tr>
                      </thead>
                      <tbody className="divide-y divide-gray-100">
                        {steps.map((step, index) => {
                          const totalSeconds = parseInt(step.DELAY) || 0;
                          const h = Math.floor(totalSeconds / 3600) || '';
                          const m = Math.floor((totalSeconds % 3600) / 60) || '';
                          const s = totalSeconds % 60 || '';
                          const updateDelayLocal = (nh, nm, ns) => {
                            const nt = (parseInt(nh || 0) * 3600) + (parseInt(nm || 0) * 60) + parseInt(ns || 0);
                            if (nt > alarmDelayHigh) { setError('MAX 100 HOURS ALLOWED'); return; }
                            setError('');
                            handleStepChange(index, 'DELAY', nt === 0 ? '' : nt.toString());
                          };
                          return (
                            <tr key={index} className="bg-white">
                              <td className="p-3 text-[10px] font-bold text-gray-400 italic">#{index + 1}</td>
                              <td className="p-2">
                                <input
                                  type="text"
                                  value={step.SV}
                                  onChange={(e) => handleStepChange(index, 'SV', e.target.value)}
                                  className="w-20 bg-gray-50 border border-gray-200 rounded-lg p-2 text-center text-gray-900 font-mono text-xs focus:border-orange-500/30 outline-none"
                                />
                              </td>
                              <td className="p-1">
                                <div className="flex gap-1 justify-center">
                                  <input type="number" value={h} onChange={(e) => updateDelayLocal(e.target.value, m, s)} placeholder="H" className="w-10 bg-gray-50 border border-gray-200 rounded-lg p-1.5 text-center text-gray-900 font-mono text-xs outline-none" />
                                  <input type="number" value={m} onChange={(e) => updateDelayLocal(h, e.target.value, s)} placeholder="M" className="w-10 bg-gray-50 border border-gray-200 rounded-lg p-1.5 text-center text-gray-900 font-mono text-xs outline-none" />
                                  <input type="number" value={s} onChange={(e) => updateDelayLocal(h, m, e.target.value)} placeholder="S" className="w-10 bg-gray-50 border border-gray-200 rounded-lg p-1.5 text-center text-gray-900 font-mono text-xs outline-none" />
                                </div>
                              </td>
                              <td className="p-2 text-center">
                                {index === steps.length - 1 && editProfile && (
                                  <div className="flex justify-center gap-2">
                                    {steps.length < 8 && (
                                      <button onClick={addStep} disabled={!steps[index].SV || !steps[index].DELAY} className="w-6 h-6 flex items-center justify-center bg-orange-50 text-white rounded-lg hover:bg-orange-600 transition-all shadow-lg shadow-orange-500/20">+</button>
                                    )}
                                    {steps.length > 1 && (
                                      <button onClick={removeStep} className="w-6 h-6 flex items-center justify-center bg-gray-900 text-white rounded-lg hover:bg-black transition-all shadow-lg shadow-gray-900/20">-</button>
                                    )}
                                  </div>
                                )}
                              </td>
                            </tr>
                          );
                        })}
                      </tbody>
                    </table>
                  </div>
                </div>
              ) : (
                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Target Value (SV)</label>
                  <input
                    type="text"
                    value={steps[0].SV}
                    onChange={(e) => handleStepChange(0, 'SV', e.target.value)}
                    className="w-full bg-gray-50 border border-gray-200 rounded-xl p-5 text-gray-900 font-mono text-3xl focus:border-orange-500/50 outline-none transition-all placeholder:text-gray-200 text-center"
                    placeholder="0.0"
                  />
                </div>
              )}

              {/* Delays Section */}
              <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Process End Delay</label>
                  <div className="flex gap-2">
                    <input type="number" value={alarmDelayHMS.hours} onChange={(e) => setAlarmDelayHMS({...alarmDelayHMS, hours: e.target.value})} placeholder="Hr" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                    <input type="number" value={alarmDelayHMS.minutes} onChange={(e) => setAlarmDelayHMS({...alarmDelayHMS, minutes: e.target.value})} placeholder="Min" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                    <input type="number" value={alarmDelayHMS.seconds} onChange={(e) => setAlarmDelayHMS({...alarmDelayHMS, seconds: e.target.value})} placeholder="Sec" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                  </div>
                </div>
                <div>
                  <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Scan Rate</label>
                  <div className="flex gap-2">
                    <input type="number" value={logRateHMS.hour} onChange={(e) => setlogRateHMS({...logRateHMS, hour: e.target.value})} placeholder="Hr" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                    <input type="number" value={logRateHMS.minutes} onChange={(e) => setlogRateHMS({...logRateHMS, minutes: e.target.value})} placeholder="Min" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                    <input type="number" value={logRateHMS.seconds} onChange={(e) => setlogRateHMS({...logRateHMS, seconds: e.target.value})} placeholder="Sec" className="w-full bg-gray-50 border border-gray-200 rounded-xl p-3 text-gray-900 font-mono text-sm outline-none" />
                  </div>
                </div>
              </div>

              {/* Security Verification */}
              <div>
                <label className="block text-[10px] text-gray-500 font-black tracking-[0.2em] uppercase mb-2 ml-1">Security Verification</label>
                <div className="relative group">
                  <input
                    type={showPassword ? 'text' : 'password'}
                    value={formState.password}
                    onChange={(e) => handleChange('password', e.target.value)}
                    placeholder="AUTHORIZE WITH PASSWORD"
                    className="w-full bg-gray-50 border border-gray-200 rounded-xl p-4 text-gray-900 font-mono text-sm tracking-[0.3em] focus:border-orange-500/50 outline-none transition-all placeholder:text-[10px] placeholder:tracking-[0.2em] placeholder:text-gray-300"
                  />
                  <button
                    type="button"
                    className="absolute right-4 top-1/2 -translate-y-1/2 text-gray-300 hover:text-orange-500 transition-colors"
                    onClick={() => setShowPassword(!showPassword)}
                  >
                    {showPassword ? <EyeOff size={18} /> : <Eye size={18} />}
                  </button>
                </div>
              </div>
            </div>

            {/* Action Button */}
            <div className="mt-8">
              <button
                onClick={handleSubmit}
                disabled={formState.loading}
                className="w-full py-4 bg-gradient-to-br from-orange-400 to-orange-600 text-white text-[10px] font-black tracking-[0.4em] rounded-xl shadow-xl shadow-orange-500/20 hover:shadow-orange-500/40 hover:scale-[1.01] active:scale-[0.99] disabled:opacity-50 disabled:grayscale transition-all uppercase"
              >
                {formState.loading ? "Synchronizing Device..." : "Apply Settings"}
              </button>
            </div>
          </div>
        </div>
      </div>
    </Portal>
  );
};

export default SetSV;