import React, { useState } from "react";
import { useDispatch } from "react-redux";
import { addProfile } from "../features/profiles/profilesSlice";
import { Button } from "./ui";

const AddProfileForm = ({ onSuccess }) => {
  const dispatch = useDispatch();
  const [error, setError] = useState("");
  const [profileName, setProfileName] = useState("");
  const [steps, setSteps] = useState([{ SV: "", H: "", M: "", S: "" }]);

  const isFormValid = profileName && steps.every(s => s.SV && (s.H || s.M || s.S));

  const addStep = (e) => {
    e.preventDefault();
    if (steps.length < 16) {
      setSteps([...steps, { SV: "", H: "", M: "", S: "" }]);
    }
  };

  const removeStep = (e) => {
    e.preventDefault();
    if (steps.length > 1) {
      setSteps(steps.slice(0, -1));
    }
  };

  const handleStepChange = (index, field, value) => {
    const newSteps = [...steps];
    newSteps[index][field] = value;
    setSteps(newSteps);
  };

  const handleSubmit = (e) => {
    e.preventDefault();
    if (!isFormValid) return;
    
    dispatch(addProfile({
      profileName,
      profileType: "CUSTOM PROFILE",
      steps: steps.map(s => {
        const nt = (parseInt(s.H || 0) * 3600) + (parseInt(s.M || 0) * 60) + parseInt(s.S || 0);
        return { SV: s.SV.toString(), DELAY: nt.toString() };
      })
    }));
    
    setProfileName("");
    setSteps([{ SV: "", H: "", M: "", S: "" }]);
    if (onSuccess) onSuccess();
  };

  return (
    <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
      <div className="bg-industrial-100 px-6 py-3 border-b-2 border-industrial-200">
        <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">ADD PROFILE</h2>
      </div>

      <form onSubmit={handleSubmit} className="p-6 space-y-6">
        {error && <p className="text-red-500 text-xs font-bold uppercase">{error}</p>}

        <div className="space-y-1.5">
          <label className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest px-1">
            PROFILE NAME
          </label>
          <input
            type="text"
            value={profileName}
            onChange={(e) => setProfileName(e.target.value.toUpperCase())}
            className="w-full bg-industrial-50 border-2 border-industrial-200 rounded-lg px-4 py-2.5 text-sm font-bold text-industrial-900 focus:border-industrial-900 outline-none transition-all placeholder:text-industrial-300"
            placeholder="e.g. HIGH TEMP GRADIENT"
          />
        </div>

        <div className="space-y-4">
          <label className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest px-1">
            PROFILE STEPS
          </label>
          <div className="overflow-hidden border border-gray-200 rounded-xl">
            <table className="w-full relative">
              <thead className="bg-gray-50">
                <tr>
                  <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-center w-16">Step</th>
                  <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-center">Target SV</th>
                  <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-center">Delay (H:M:S)</th>
                  <th className="p-3 text-[9px] text-gray-500 font-black tracking-widest uppercase text-center w-24">+/-</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-gray-100">
                {steps.map((step, index) => (
                  <tr key={index} className="bg-white hover:bg-gray-50/50 transition-colors">
                    <td className="p-3 text-[10px] font-bold text-gray-400 italic text-center align-middle">#{index + 1}</td>
                    <td className="p-2 text-center align-middle">
                       <input
                        type="number"
                        value={step.SV}
                        onChange={(e) => handleStepChange(index, "SV", e.target.value)}
                        className="w-full max-w-[140px] mx-auto bg-gray-50 border border-gray-200 rounded-lg p-2 text-center text-gray-900 font-mono text-xs focus:border-orange-500/30 outline-none"
                      />
                    </td>
                    <td className="p-2 text-center align-middle">
                      <div className="flex justify-center gap-1 mx-auto max-w-[140px]">
                        <input type="number" value={step.H} onChange={(e) => handleStepChange(index, "H", e.target.value)} placeholder="H" className="w-12 bg-gray-50 border border-gray-200 rounded-lg p-2 text-center text-gray-900 font-mono text-xs focus:border-orange-500/30 outline-none" />
                        <input type="number" value={step.M} onChange={(e) => handleStepChange(index, "M", e.target.value)} placeholder="M" className="w-12 bg-gray-50 border border-gray-200 rounded-lg p-2 text-center text-gray-900 font-mono text-xs focus:border-orange-500/30 outline-none" />
                        <input type="number" value={step.S} onChange={(e) => handleStepChange(index, "S", e.target.value)} placeholder="S" className="w-12 bg-gray-50 border border-gray-200 rounded-lg p-2 text-center text-gray-900 font-mono text-xs focus:border-orange-500/30 outline-none" />
                      </div>
                    </td>
                    <td className="p-2 text-center align-middle">
                       {index === steps.length - 1 && (
                         <div className="flex justify-center gap-1">
                           {steps.length < 16 && (
                             <button onClick={addStep} disabled={!step.SV || !(step.H || step.M || step.S)} className="w-6 h-6 flex items-center justify-center bg-orange-50 text-orange-600 rounded-md hover:bg-orange-100 transition-all font-black shrink-0">+</button>
                           )}
                           {steps.length > 1 && (
                             <button onClick={removeStep} className="w-6 h-6 flex items-center justify-center bg-gray-100 text-gray-900 rounded-md hover:bg-gray-200 transition-all font-black shrink-0">-</button>
                           )}
                         </div>
                       )}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>

        <div className="pt-4">
          <Button
            variant="primary"
            label="ADD PROFILE"
            onClick={handleSubmit}
            disabled={!isFormValid}
            className="w-full py-3"
          />
        </div>
      </form>
    </div>
  );
};

export default AddProfileForm;
