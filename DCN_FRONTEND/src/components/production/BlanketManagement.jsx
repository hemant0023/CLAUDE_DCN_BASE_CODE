import { useState } from "react";
import { RiDeleteBinFill } from "react-icons/ri";
import { TbEdit } from "react-icons/tb";
import { Plus, Search, X } from "lucide-react";
import { Button } from "../ui";
import toast from "react-hot-toast";

// ─── Static dummy data ───────────────────────────────────────────────────────
const INITIAL_BLANKETS = [
  { id: 1, blanketSerialNo: "BLK-001", blanketSize: '500mm × 300mm', status: 'AVAILABLE', createdAt: "2024-01-10T08:00:00Z" },
  { id: 2, blanketSerialNo: "BLK-002", blanketSize: '600mm × 400mm', status: 'IN USE',    createdAt: "2024-02-15T09:30:00Z" },
  { id: 3, blanketSerialNo: "BLK-003", blanketSize: '450mm × 250mm', status: 'REPAIR',    createdAt: "2024-03-20T11:00:00Z" },
  { id: 4, blanketSerialNo: "BLK-004", blanketSize: '700mm × 500mm', status: 'AVAILABLE', createdAt: "2024-04-05T14:15:00Z" },
];

const STATUS_CONFIG = {
  'AVAILABLE': { badge: 'bg-green-100 text-green-700 border-green-200', dot: 'bg-green-500', label: 'Available' },
  'IN USE':    { badge: 'bg-blue-100  text-blue-700  border-blue-200',  dot: 'bg-blue-500',  label: 'In Use'    },
  'REPAIR':    { badge: 'bg-amber-100 text-amber-700 border-amber-200', dot: 'bg-amber-500', label: 'Repair'    },
};

const StatusBadge = ({ status }) => {
  const cfg = STATUS_CONFIG[status] || STATUS_CONFIG['AVAILABLE'];
  return (
    <span className={`inline-flex items-center gap-1.5 px-2.5 py-0.5 rounded-full text-[10px] font-black tracking-wider border ${cfg.badge}`}>
      <span className={`w-1.5 h-1.5 rounded-full flex-shrink-0 ${cfg.dot}`} />
      {cfg.label}
    </span>
  );
};

const EMPTY_FORM = { blanketSerialNo: "", blanketSize: "", status: "AVAILABLE" };

const formatDate = (iso) => {
  if (!iso) return "—";
  const d = new Date(iso);
  return d.toLocaleDateString("en-IN", { day: "2-digit", month: "short", year: "numeric" });
};

// ─── Component ────────────────────────────────────────────────────────────────
const BlanketManagement = () => {
  const [blankets, setBlankets]             = useState(INITIAL_BLANKETS);
  const [search, setSearch]                 = useState("");
  const [showCreateModal, setShowCreateModal] = useState(false);
  const [showEditModal, setShowEditModal]   = useState(false);
  const [showDeleteModal, setShowDeleteModal] = useState(false);
  const [selected, setSelected]             = useState(null);
  const [formData, setFormData]             = useState(EMPTY_FORM);
  const [nextId, setNextId]                 = useState(5);

  // ── filtered list ──
  const filtered = blankets.filter(
    (b) =>
      b.blanketSerialNo.toLowerCase().includes(search.toLowerCase()) ||
      b.blanketSize.toLowerCase().includes(search.toLowerCase())
  );

  const handleInputChange = (e) => {
    const { name, value } = e.target;
    setFormData((p) => ({ ...p, [name]: value }));
  };

  // ── CREATE ──
  const openCreate = () => { setFormData(EMPTY_FORM); setShowCreateModal(true); };
  const handleCreate = (e) => {
    e.preventDefault();
    if (!formData.blanketSerialNo || !formData.blanketSize) {
      toast.error("FILL ALL FIELDS");
      return;
    }
    setBlankets((p) => [
      ...p,
      { id: nextId, blanketSerialNo: formData.blanketSerialNo.toUpperCase(), blanketSize: formData.blanketSize, status: formData.status, createdAt: new Date().toISOString() },
    ]);
    setNextId((n) => n + 1);
    setShowCreateModal(false);
    toast.success("BLANKET ADDED");
  };

  // ── EDIT ──
  const openEdit = (b) => {
    setSelected(b);
    setFormData({ blanketSerialNo: b.blanketSerialNo, blanketSize: b.blanketSize, status: b.status });
    setShowEditModal(true);
  };
  const handleEdit = (e) => {
    e.preventDefault();
    setBlankets((prev) =>
      prev.map((b) => (b.id === selected.id ? { ...b, blanketSerialNo: formData.blanketSerialNo.toUpperCase(), blanketSize: formData.blanketSize, status: formData.status } : b))
    );
    setShowEditModal(false);
    toast.success("BLANKET UPDATED");
  };

  // ── DELETE ──
  const openDelete = (b) => { setSelected(b); setShowDeleteModal(true); };
  const handleDelete = () => {
    setBlankets((p) => p.filter((b) => b.id !== selected.id));
    setShowDeleteModal(false);
    toast.success("BLANKET REMOVED");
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

  const BlanketForm = ({ onSubmit, submitLabel }) => (
    <form onSubmit={onSubmit} className="space-y-4">
      <div>
        <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">Blanket Serial No.</label>
        <input
          name="blanketSerialNo"
          value={formData.blanketSerialNo}
          onChange={handleInputChange}
          placeholder="e.g. BLK-005"
          className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium"
        />
      </div>
      <div>
        <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">Blanket Size</label>
        <input
          name="blanketSize"
          value={formData.blanketSize}
          onChange={handleInputChange}
          placeholder="e.g. 500mm × 300mm"
          className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium"
        />
      </div>
      <div>
        <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">Status</label>
        <select
          name="status"
          value={formData.status}
          onChange={handleInputChange}
          className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium"
        >
          <option value="AVAILABLE">Available</option>
          <option value="IN USE">In Use</option>
          <option value="REPAIR">Repair</option>
        </select>
      </div>
      <div className="flex justify-end pt-2">
        <Button variant="primary" label={submitLabel} type="submit" className="px-6" />
      </div>
    </form>
  );

  // ─── UI ─────────────────────────────────────────────────────────────────────
  return (
    <div className="space-y-6">
      <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
        {/* Header */}
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex flex-col sm:flex-row gap-3 justify-between sm:items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">Blanket Management</h2>
          <div className="flex gap-3 items-center">
            <div className="relative">
              <Search size={14} className="absolute left-3 top-1/2 -translate-y-1/2 text-industrial-400" />
              <input
                value={search}
                onChange={(e) => setSearch(e.target.value)}
                placeholder="SEARCH BLANKETS..."
                className="pl-9 pr-4 py-1.5 text-xs font-bold border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white w-52 transition-colors"
              />
            </div>
            <Button variant="primary" label="ADD BLANKET" icon={Plus} onClick={openCreate} className="px-4 py-1.5 text-xs" />
          </div>
        </div>

        {/* Table */}
        <div className="p-6">
          <div className="overflow-x-auto border-2 border-industrial-100 rounded-xl">
            <table className="w-full border-collapse text-left">
              <thead className="bg-industrial-50 border-b-2 border-industrial-100">
                <tr>
                  {["#", "Serial No.", "Size", "Status", "Date of Creation", "Actions"].map((h) => (
                    <th key={h} className="px-5 py-3 text-[10px] font-black text-industrial-500 uppercase tracking-widest text-center">{h}</th>
                  ))}
                </tr>
              </thead>
              <tbody className="divide-y-2 divide-industrial-50">
                {filtered.length === 0 ? (
                  <tr>
                    <td colSpan={5} className="px-4 py-10 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest bg-industrial-50/30">
                      No blankets found.
                    </td>
                  </tr>
                ) : (
                  filtered.map((blanket, i) => (
                    <tr key={blanket.id} className="hover:bg-industrial-50/50 transition-colors">
                      <td className="px-5 py-3 text-xs font-bold text-gray-500 text-center">{i + 1}</td>
                      <td className="px-5 py-3 text-xs font-black text-industrial-900 text-center">{blanket.blanketSerialNo}</td>
                      <td className="px-5 py-3 text-center">
                        <span className="inline-flex items-center px-2.5 py-0.5  text-[10px] font-black tracking-wider  text-blue-700">
                          {blanket.blanketSize}
                        </span>
                      </td>
                      <td className="px-5 py-3 text-center">
                        <StatusBadge status={blanket.status} />
                      </td>
                      <td className="px-5 py-3 text-xs font-bold text-industrial-600 text-center">{formatDate(blanket.createdAt)}</td>
                      <td className="px-5 py-3 text-center">
                        <div className="flex items-center justify-center gap-2">
                          <button onClick={() => openEdit(blanket)} className="p-1.5 bg-green-50 text-green-600 border border-green-200 rounded-lg hover:bg-green-100 transition-colors text-sm" title="Edit">
                            <TbEdit />
                          </button>
                          <button onClick={() => openDelete(blanket)} className="p-1.5 bg-red-50 text-red-600 border border-red-200 rounded-lg hover:bg-red-100 transition-colors text-sm" title="Delete">
                            <RiDeleteBinFill />
                          </button>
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

      {/* Create */}
      {showCreateModal && (
        <Modal title="Add Blanket" onClose={() => setShowCreateModal(false)}>
          <BlanketForm onSubmit={handleCreate} submitLabel="ADD BLANKET" />
        </Modal>
      )}

      {/* Edit */}
      {showEditModal && selected && (
        <Modal title={`Edit Blanket — ${selected.blanketSerialNo}`} onClose={() => setShowEditModal(false)}>
          <BlanketForm onSubmit={handleEdit} submitLabel="SAVE CHANGES" />
        </Modal>
      )}

      {/* Delete */}
      {showDeleteModal && selected && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm">
          <div className="bg-white rounded-2xl shadow-2xl w-full max-w-sm overflow-hidden animate-in zoom-in-95 duration-200">
            <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-100">
              <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">Confirm Deletion</h2>
            </div>
            <div className="p-6">
              <p className="text-sm font-bold text-industrial-700 mb-6">
                Are you sure you want to delete blanket <span className="text-orange-600">{selected.blanketSerialNo}</span>?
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

export default BlanketManagement;
