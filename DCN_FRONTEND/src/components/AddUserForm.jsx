import React, { useState } from "react";
import { useDispatch } from "react-redux";
import { addUser } from "../features/users/usersSlice";
import { Button } from "./ui";

const AddUserForm = () => {
  const dispatch = useDispatch();
  const [error, setError] = useState("");
  const [formData, setFormData] = useState({
    name: "",
    empId: "",
    password: "",
  });

  const isFormValid = formData.name && formData.empId && formData.password;

  const handleInputChange = (e) => {
    const { name, value } = e.target;

    if (name === "empId") {
      if (value.length <= 10) {
        setFormData((prev) => ({ ...prev, empId: value.toUpperCase() }));
        setError("");
      } else {
        setError("EmpId max 10 characters allowed");
      }
    } else if (name === "name") {
      if (value.length <= 20) {
        setFormData((prev) => ({ ...prev, name: value }));
        setError("");
      } else {
        setError("Max 20 characters Allowed");
      }
    } else if (name === "password") {
       setFormData(prev => ({...prev, password: value }));
    }
  };

  const handleSubmit = (e) => {
    e.preventDefault();
    dispatch(addUser(formData));
    setFormData({
      name: "",
      empId: "",
      password: ""
    });
  };

  return (
    <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
      <div className="bg-industrial-100 px-6 py-3 border-b-2 border-industrial-200">
        <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">ADD USER</h2>
      </div>

      <form onSubmit={handleSubmit} className="p-6 space-y-6">
        {error && <p className="text-red-500 text-xs font-bold uppercase">{error}</p>}

        <div className="grid grid-cols-1 gap-6">
          <div className="space-y-1.5">
            <label className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest px-1">
              EMPLOYEE ID
            </label>
            <input
              type="text"
              name="empId"
              value={formData.empId}
              onChange={handleInputChange}
              className="w-full bg-industrial-50 border-2 border-industrial-200 rounded-lg px-4 py-2.5 text-sm font-bold text-industrial-900 focus:border-industrial-900 outline-none transition-all placeholder:text-industrial-300"
              placeholder="e.g. 101"
            />
          </div>

          <div className="space-y-1.5">
            <label className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest px-1">
              NAME
            </label>
            <input
              type="text"
              name="name"
              value={formData.name}
              onChange={handleInputChange}
              className="w-full bg-industrial-50 border-2 border-industrial-200 rounded-lg px-4 py-2.5 text-sm font-bold text-industrial-900 focus:border-industrial-900 outline-none transition-all placeholder:text-industrial-300"
              placeholder="e.g. John Doe"
            />
          </div>

          <div className="space-y-1.5">
            <label className="text-[10px] font-bold text-industrial-500 uppercase tracking-widest px-1">
              PASSWORD
            </label>
            <input
              type="password"
              name="password"
              value={formData.password}
              onChange={handleInputChange}
              className="w-full bg-industrial-50 border-2 border-industrial-200 rounded-lg px-4 py-2.5 text-sm font-bold text-industrial-900 focus:border-industrial-900 outline-none transition-all placeholder:text-industrial-300"
              placeholder="Enter Password"
            />
          </div>
        </div>

        <div className="pt-4">
          <Button
            variant="primary"
            label="ADD USER"
            onClick={handleSubmit}
            disabled={!isFormValid}
            className="w-full py-3"
          />
        </div>
      </form>
    </div>
  );
};

export default AddUserForm;
