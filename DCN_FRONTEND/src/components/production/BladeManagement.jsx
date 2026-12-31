import { useState } from "react";
import { RiDeleteBinFill } from "react-icons/ri";
import { TbEdit } from "react-icons/tb";
import { Plus, Search, X } from "lucide-react";
import { Button } from "../ui";
import toast from "react-hot-toast";

// ─── Static dummy data ────────────────────────────────────────────────────────
const INITIAL_BLADES = [
  { id: 1, bladeNo: "BLD-001", bladeSerialNo: "SN-2024-001", processType: "CURING",    bladeStatus: true  },
  { id: 2, bladeNo: "BLD-002", bladeSerialNo: "SN-2024-002", processType: "MOULDING",  bladeStatus: false },
  { id: 3, bladeNo: "BLD-003", bladeSerialNo: "SN-2024-003", processType: "PRESSING",  bladeStatus: true  },
  { id: 4, bladeNo: "BLD-004", bladeSerialNo: "SN-2024-004", processType: "CURING",    bladeStatus: false },
  { id: 5, bladeNo: "BLD-005", bladeSerialNo: "SN-2024-005", processType: "FINISHING",  bladeStatus: true },
];

const EMPTY_FORM = { bladeNo: "", bladeSerialNo: "", processType: "", bladeStatus: "true" };

// ─── Component ────────────────────────────────────────────────────────────────
const BladeManagement = () => {
  const [blades, setBlades]               = useState(INITIAL_BLADES);
  const [search, setSearch]               = useState("");
  const [showCreateModal, setShowCreateModal] = useState(false);
  const [showEditModal, setShowEditModal] = useState(false);
  const [showDeleteModal, setShowDeleteModal] = useState(false);
  const [selectedBlade, setSelectedBlade] = useState(null);
  const [formData, setFormData]           = useState(EMPTY_FORM);
  const [isSubmitting, setIsSubmitting]   = useState(false);
  const [nextId, setNextId]               = useState(6);

  // ── filtered list ──
  const filtered = blades.filter(
    (b) =>
      b.bladeNo.toLowerCase().includes(search.toLowerCase()) ||
      b.bladeSerialNo.toLowerCase().includes(search.toLowerCase()) ||
      b.processType.toLowerCase().includes(search.toLowerCase())
  );

  // ── helpers ──
  const handleInputChange = (e) => {
    const { name, value } = e.target;
    setFormData((p) => ({ ...p, [name]: value }));
  };

  // ── CREATE ──
  const openCreate = () => { setFormData(EMPTY_FORM); setShowCreateModal(true); };
  const handleCreate = (e) => {
    e.preventDefault();
    if (!formData.bladeNo || !formData.bladeSerialNo || !formData.processType) {
      toast.error("FILL ALL FIELDS");
      return;
    }
    const newBlade = {
      id: nextId,
      bladeNo: formData.bladeNo.toUpperCase(),
      bladeSerialNo: formData.bladeSerialNo.toUpperCase(),
      processType: formData.processType.toUpperCase(),
      bladeStatus: formData.bladeStatus === "true",
    };
    setBlades((p) => [...p, newBlade]);
    setNextId((n) => n + 1);
    setShowCreateModal(false);
    toast.success("BLADE CREATED");
  };

  // ── EDIT ──
  const openEdit = (blade) => {
    setSelectedBlade(blade);
    setFormData({
      bladeNo: blade.bladeNo,
      bladeSerialNo: blade.bladeSerialNo,
      processType: blade.processType,
      bladeStatus: String(blade.bladeStatus),
    });
    setShowEditModal(true);
  };
  const handleEdit = (e) => {
    e.preventDefault();
    setBlades((prev) =>
      prev.map((b) =>
        b.id === selectedBlade.id
          ? { ...b, ...formData, bladeStatus: formData.bladeStatus === "true" }
          : b
      )
    );
    setShowEditModal(false);
    toast.success("BLADE UPDATED");
  };

  // ── DELETE ──
  const openDelete = (blade) => { setSelectedBlade(blade); setShowDeleteModal(true); };
  const handleDelete = () => {
    setBlades((p) => p.filter((b) => b.id !== selectedBlade.id));
    setShowDeleteModal(false);
    toast.success("BLADE REMOVED");
  };

  // ─── shared modal wrapper ───────────────────────────────────────────────────
  const Modal = ({ title, onClose, children }) => (
    <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm">
      <div className="bg-white rounded-2xl shadow-2xl w-full max-w-lg overflow-hidden animate-in zoom-in-95 duration-200">
        <div className="flex justify-between items-center px-6 py-4 border-b-2 border-industrial-100 bg-industrial-50">
          <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">{title}</h2>
          <button onClick={onClose} className="p-1 rounded-lg hover:bg-industrial-200 text-industrial-400 hover:text-industrial-900 transition-all">
            <X size={18} />
          </button>
        </div>
        <div className="p-6">{children}</div>
      </div>
    </div>
  );

  // ─── shared form body ───────────────────────────────────────────────────────
  const BladeForm = ({ onSubmit, submitLabel }) => (
    <form onSubmit={onSubmit} className="space-y-4">
      {[
        { label: "Blade No.", name: "bladeNo", placeholder: "e.g. BLD-006" },
        { label: "Blade Serial No.", name: "bladeSerialNo", placeholder: "e.g. SN-2024-006" },
        { label: "Process Type", name: "processType", placeholder: "e.g. CURING" },
      ].map(({ label, name, placeholder }) => (
        <div key={name}>
          <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">{label}</label>
          <input
            name={name}
            value={formData[name]}
            onChange={handleInputChange}
            placeholder={placeholder}
            className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium"
          />
        </div>
      ))}
      <div>
        <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">Status</label>
        <select
          name="bladeStatus"
          value={formData.bladeStatus}
          onChange={handleInputChange}
          className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium"
        >
          <option value="true">UNDER PRODUCTION</option>
          <option value="false">DISPATCH</option>
        </select>
      </div>
      <div className="flex justify-end gap-3 pt-2">
        <Button variant="primary" label={submitLabel} type="submit" disabled={isSubmitting} className="px-6" />
      </div>
    </form>
  );

  // ─── UI ────────────────────────────────────────────────────────────────────
  return (
    <div className="space-y-6">
      {/* Header */}
      <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex flex-col sm:flex-row gap-3 justify-between sm:items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">PRODUCT MANAGEMENT</h2>
          <div className="flex gap-3 items-center">
            {/* Search */}
            <div className="relative">
              <Search size={14} className="absolute left-3 top-1/2 -translate-y-1/2 text-industrial-400" />
              <input
                value={search}
                onChange={(e) => setSearch(e.target.value)}
                placeholder="SEARCH BLADES..."
                className="pl-9 pr-4 py-1.5 text-xs font-bold border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white w-52 transition-colors uppercase placeholder:normal-case"
              />
            </div>
            <Button variant="primary" label="ADD PRODUCT" icon={Plus} onClick={openCreate} className="px-4 py-1.5 text-xs" />
          </div>
        </div>

        {/* Table */}
        <div className="p-6">
          <div className="overflow-x-auto border-2 border-industrial-100 rounded-xl">
            <table className="w-full border-collapse text-left">
              <thead className="bg-industrial-50 border-b-2 border-industrial-100">
                <tr>
                  {["#", "PRODUCT NO", "Serial No", "Status", "Actions"].map((h) => (
                    <th key={h} className="px-5 py-3 text-[10px] font-black text-industrial-500 uppercase tracking-widest text-center">{h}</th>
                  ))}
                </tr>
              </thead>
              <tbody className="divide-y-2 divide-industrial-50">
                {filtered.length === 0 ? (
                  <tr>
                    <td colSpan={6} className="px-4 py-10 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest bg-industrial-50/30">
                      No blades found.
                    </td>
                  </tr>
                ) : (
                  filtered.map((blade, i) => (
                    <tr key={blade.id} className="hover:bg-industrial-50/50 transition-colors">
                      <td className="px-5 py-3 text-xs font-bold text-gray-500 text-center">{i + 1}</td>
                      <td className="px-5 py-3 text-xs font-black text-industrial-900 text-center">{blade.bladeNo}</td>
                      <td className="px-5 py-3 text-xs font-bold text-industrial-700 text-center">{blade.bladeSerialNo}</td>
                      {/* <td className="px-5 py-3 text-xs font-bold text-industrial-700 text-center">{blade.processType}</td> */}
                      <td className="px-5 py-3 text-center">
                        <span className={`inline-flex items-center px-2.5 py-0.5 rounded-full text-[10px] font-black tracking-wider ${
                          blade.bladeStatus
                            ? "bg-green-100 text-green-700 border border-green-200"
                            : "bg-orange-100 text-orange-700 border border-orange-200"
                        }`}>
                          {blade.bladeStatus ? "UNDER PRODUCTION" : "DISPATCH"}
                        </span>
                      </td>
                      <td className="px-5 py-3 text-center">
                        <div className="flex items-center justify-center gap-2">
                          <button
                            onClick={() => openEdit(blade)}
                            className="p-1.5 bg-green-50 text-green-600 border border-green-200 rounded-lg hover:bg-green-100 transition-colors text-sm"
                            title="Edit"
                          ><TbEdit /></button>
                          <button
                            onClick={() => openDelete(blade)}
                            className="p-1.5 bg-red-50 text-red-600 border border-red-200 rounded-lg hover:bg-red-100 transition-colors text-sm"
                            title="Delete"
                          ><RiDeleteBinFill /></button>
                        </div>
                      </td>
                    </tr>
                  ))
                )}
              </tbody>
            </table>
          </div>
        </div>
      </div>

      {/* Create Modal */}
      {showCreateModal && (
        <Modal title="Create Blade" onClose={() => setShowCreateModal(false)}>
          <BladeForm onSubmit={handleCreate} submitLabel="CREATE BLADE" />
        </Modal>
      )}

      {/* Edit Modal */}
      {showEditModal && selectedBlade && (
        <Modal title={`Edit Blade — ${selectedBlade.bladeNo}`} onClose={() => setShowEditModal(false)}>
          <BladeForm onSubmit={handleEdit} submitLabel="SAVE CHANGES" />
        </Modal>
      )}

      {/* Delete Modal */}
      {showDeleteModal && selectedBlade && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm">
          <div className="bg-white rounded-2xl shadow-2xl w-full max-w-sm overflow-hidden animate-in zoom-in-95 duration-200">
            <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-100">
              <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">Confirm Deletion</h2>
            </div>
            <div className="p-6">
              <p className="text-sm font-bold text-industrial-700 mb-6">
                Are you sure you want to delete blade <span className="text-orange-600">{selectedBlade.bladeNo}</span>?
              </p>
              <div className="flex gap-3">
                <Button variant="secondary" label="CANCEL" onClick={() => setShowDeleteModal(false)} className="flex-1" />
                <Button variant="danger" label="DELETE" onClick={handleDelete} className="flex-1 !bg-red-600 !text-white hover:!bg-red-700" />
              </div>
            </div>
          </div>
        </div>
      )}
    </div>
  );
};

export default BladeManagement;
