import React, { useState } from "react";
import Button from "../Button";

const FileEditModal = ({ isOpen, onClose, fileName, onSave }) => {
  const [newFileName, setNewFileName] = useState(fileName);

  if (!isOpen) return null; 

  return (
    <div className="fixed inset-0 flex items-center justify-center bg-black bg-opacity-50">
      <div className="bg-white p-6 rounded-lg shadow-lg w-96">
        <h3 className="text-lg text-orange-500 font-bold mb-4 flex justify-center">EDIT FILE NAME</h3>
        <input
          type="text"
          className="w-full p-2 border rounded-md"
          value={newFileName}
          onChange={(e) => setNewFileName(e.target.value)}
        />
        <div className="flex justify-end mt-4 space-x-2">
          <Button onClick={onClose} label="CANCEL" className="text-sm"/>
          <Button onClick={()=>onSave(newFileName)} variant="secondary" label="SAVE" className="text-sm"/>
        </div>
      </div>
    </div>
  );
};

export default FileEditModal;
