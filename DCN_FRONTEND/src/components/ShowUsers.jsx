import { useEffect, useState } from "react";
import { useDispatch, useSelector } from "react-redux";
import { fetchUsers, saveUsers, deleteUser, updateUser } from "../features/users/usersSlice";
import { Button } from "./ui";

const ShowUsers = () => {
  const dispatch = useDispatch();
  const { users, loading } = useSelector((state) => state.users);

  const [isDeleteModalOpen, setIsDeleteModalOpen] = useState(false);
  const [userIndex, setUserIndex] = useState(null);
  const [userName, setUserName] = useState("");

  useEffect(() => {
    dispatch(fetchUsers());
  }, [dispatch]);

  const handleNameChange = (index, value) => {
      dispatch(updateUser({ index, field: "name", value }));
  };
  
  const handleEmpIdChange = (index, value) => {
      dispatch(updateUser({ index, field: "empId", value }));
  };

  const handleRemove = (index, name) => {
    setIsDeleteModalOpen(true);
    setUserName(name);
    setUserIndex(index);
  };

  return (
    <div className="space-y-6">
      {/* Basic Inline Modal mimicking existing DeleteDeviceConfirmationModal constraints */}
      {isDeleteModalOpen && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm animate-in fade-in duration-200">
           <div className="bg-white rounded-xl shadow-2xl max-w-sm w-full p-6 animate-in zoom-in-95 duration-200">
             <h3 className="text-lg font-black text-industrial-900 uppercase mb-2">Delete User</h3>
             <p className="text-industrial-600 mb-6 font-medium">Are you sure you want to delete user "{userName}"?</p>
             <div className="flex gap-3 mt-8">
               <Button variant="secondary" label="CANCEL" onClick={() => setIsDeleteModalOpen(false)} className="flex-1" />
               <Button variant="danger" label="DELETE" onClick={() => { dispatch(deleteUser(userIndex)); setIsDeleteModalOpen(false); }} className="flex-1 bg-red-600 hover:bg-red-700 text-white" />
             </div>
           </div>
        </div>
      )}

      <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex flex-row justify-between items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">
            AVAILABLE USERS
          </h2>
          <Button
            variant="secondary"
            label="SAVE"
            onClick={() => dispatch(saveUsers({ users }))}
            disabled={loading || users.length === 0}
            className="px-6 py-2"
          />
        </div>

        <div className="p-6">
          <div className="overflow-x-auto max-h-[500px] border-2 border-industrial-100 rounded-xl">
            <table className="w-full border-collapse">
              <thead className="bg-industrial-50 sticky top-0 z-10 border-b-2 border-industrial-100">
                <tr>
                  <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">EMP ID</th>
                  <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">NAME</th>
                  <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">PASSWORD (B64)</th>
                  <th className="px-4 py-3 text-[10px] font-bold text-industrial-500 uppercase tracking-widest text-center">DELETE</th>
                </tr>
              </thead>
              <tbody className="divide-y-2 divide-industrial-50">
                {users.length === 0 ? (
                  <tr>
                    <td colSpan="4" className="px-4 py-10 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest bg-industrial-50/30">
                      {loading ? "Loading users data..." : "NO USERS REGISTERED. ADD A USER TO BEGIN."}
                    </td>
                  </tr>
                ) : (
                  users.map((row, index) => (
                    <tr key={index} className="hover:bg-industrial-50/50 transition-colors">
                      <td className="px-4 py-3 text-center align-middle">
                        <input
                          type="text"
                          value={row.empId || ""}
                          onChange={(e) => handleEmpIdChange(index, e.target.value.toUpperCase())}
                          className="w-full max-w-[120px] mx-auto bg-industrial-50 border-2 border-industrial-100 rounded-lg px-2 py-1.5 text-xs font-bold text-industrial-900 text-center outline-none focus:border-industrial-900"
                        />
                      </td>
                      <td className="px-4 py-3 text-center align-middle">
                         <input
                          type="text"
                          value={row.name || ""}
                          onChange={(e) => handleNameChange(index, e.target.value)}
                          className="w-full max-w-[180px] mx-auto bg-industrial-50 border-2 border-industrial-100 rounded-lg px-2 py-1.5 text-xs font-bold text-industrial-900 text-center outline-none focus:border-industrial-900"
                        />
                      </td>
                      <td className="px-4 py-3 text-center text-xs font-bold text-industrial-700 tracking-tight align-middle">
                        **********
                      </td>
                      <td className="px-4 py-3 text-center align-middle">
                        <Button
                          variant="danger"
                          label="REMOVE"
                          className="text-[10px] py-1 px-3"
                          onClick={() => handleRemove(index, row.name)}
                        />
                      </td>
                    </tr>
                  ))
                )}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  );
};
export default ShowUsers;
