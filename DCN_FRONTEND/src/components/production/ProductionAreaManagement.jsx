import { useState } from "react";
import { Layers, Plus, Search, Trash2, Edit3, Eye, X, ArrowLeft, MoreVertical } from "lucide-react";
import { Button } from "../ui";
import toast from "react-hot-toast";

// ─── Static dummy data ───────────────────────────────────────────────────────
const INITIAL_AREAS = [
  {
    id: 1,
    name: "Curing Zone A",
    areaCode: "CZ-A",
    description: "Primary curing area for high-temperature processing.",
    bays: [
      { bayNumber: 1, name: "Bay 1", code: "CZ-A-BAY1", positions: [{ positionNumber: 1, localPosition: 1 }, { positionNumber: 2, localPosition: 2 }, { positionNumber: 3, localPosition: 3 }] },
      { bayNumber: 2, name: "Bay 2", code: "CZ-A-BAY2", positions: [{ positionNumber: 4, localPosition: 1 }, { positionNumber: 5, localPosition: 2 }, { positionNumber: 6, localPosition: 3 }] },
    ],
  },
  {
    id: 2,
    name: "Moulding Section B",
    areaCode: "MS-B",
    description: "Secondary moulding and pressing operations.",
    bays: [
      { bayNumber: 1, name: "Bay 1", code: "MS-B-BAY1", positions: [{ positionNumber: 1, localPosition: 1 }, { positionNumber: 2, localPosition: 2 }, { positionNumber: 3, localPosition: 3 }] },
    ],
  },
  {
    id: 3,
    name: "Finishing Floor C",
    areaCode: "FF-C",
    description: "Final finishing, inspection and dispatch preparation.",
    bays: [],
  },
];

const MAX_BAYS = 4;
const EMPTY_FORM = { name: "", areaCode: "", description: "" };

// ─── Component ────────────────────────────────────────────────────────────────
const ProductionAreaManagement = () => {
  const [areas, setAreas]                 = useState(INITIAL_AREAS);
  const [search, setSearch]               = useState("");
  const [filterValue, setFilterValue]     = useState("all");
  const [view, setView]                   = useState("list"); // "list" | "create" | "edit" | "detail"
  const [selectedArea, setSelectedArea]   = useState(null);
  const [showDropdown, setShowDropdown]   = useState(null);
  const [showDeleteModal, setShowDeleteModal] = useState(null);
  const [nextId, setNextId]               = useState(4);

  // ── form state (create/edit) ──
  const [formName, setFormName]           = useState("");
  const [formCode, setFormCode]           = useState("");
  const [formDesc, setFormDesc]           = useState("");
  const [formBays, setFormBays]           = useState([]);

  // ─── helpers ────────────────────────────────────────────────────────────────
  const filtered = areas.filter((a) => {
    const matchSearch =
      a.name.toLowerCase().includes(search.toLowerCase()) ||
      a.areaCode.toLowerCase().includes(search.toLowerCase());
    if (filterValue === "withBays") return matchSearch && a.bays.length > 0;
    if (filterValue === "empty")    return matchSearch && a.bays.length === 0;
    return matchSearch;
  });

  const openCreate = () => {
    setFormName(""); setFormCode(""); setFormDesc(""); setFormBays([]);
    setView("create");
  };

  const openEdit = (area) => {
    setSelectedArea(area);
    setFormName(area.name);
    setFormCode(area.areaCode);
    setFormDesc(area.description);
    setFormBays(area.bays.map((b) => ({ ...b, positions: [...b.positions] })));
    setView("edit");
  };

  const openDetail = (area) => { setSelectedArea(area); setView("detail"); };

  // ── bay management (shared create/edit) ──
  const addBay = () => {
    if (formBays.length >= MAX_BAYS) { toast.error("MAX 4 BAYS ALLOWED"); return; }
    const bayNumber = formBays.length + 1;
    const posBase   = (bayNumber - 1) * 3;
    setFormBays((p) => [
      ...p,
      {
        bayNumber,
        name: `Bay ${bayNumber}`,
        code: `${(formCode || "AREA").toUpperCase()}-BAY${bayNumber}`,
        positions: [
          { positionNumber: posBase + 1, localPosition: 1 },
          { positionNumber: posBase + 2, localPosition: 2 },
          { positionNumber: posBase + 3, localPosition: 3 },
        ],
      },
    ]);
  };

  const removeBay = (idx) => {
    const updated = formBays.filter((_, i) => i !== idx);
    let posCounter = 1;
    const final = updated.map((b, i) => ({
      ...b,
      bayNumber: i + 1,
      code: `${(formCode || "AREA").toUpperCase()}-BAY${i + 1}`,
      positions: [
        { positionNumber: posCounter++, localPosition: 1 },
        { positionNumber: posCounter++, localPosition: 2 },
        { positionNumber: posCounter++, localPosition: 3 },
      ],
    }));
    setFormBays(final);
  };

  // ── submit ──
  const handleSubmit = () => {
    if (!formName || !formCode || !formDesc) { toast.error("FILL ALL REQUIRED FIELDS"); return; }
    if (formBays.length === 0) { toast.error("ADD AT LEAST ONE BAY"); return; }

    if (view === "create") {
      setAreas((p) => [...p, { id: nextId, name: formName, areaCode: formCode.toUpperCase(), description: formDesc, bays: formBays }]);
      setNextId((n) => n + 1);
      toast.success("PRODUCTION AREA CREATED");
    } else {
      setAreas((p) => p.map((a) => a.id === selectedArea.id
        ? { ...a, name: formName, areaCode: formCode.toUpperCase(), description: formDesc, bays: formBays }
        : a
      ));
      toast.success("PRODUCTION AREA UPDATED");
    }
    setView("list");
  };

  const handleDelete = (id) => {
    setAreas((p) => p.filter((a) => a.id !== id));
    setShowDeleteModal(null);
    toast.success("PRODUCTION AREA DELETED");
  };

  // ─── FORM VIEW (create / edit) ───────────────────────────────────────────
  if (view === "create" || view === "edit") {
    return (
      <div className="space-y-6">
        <div className="bg-white border-2 border-industrial-200 rounded-xl shadow-sm overflow-hidden">
          {/* header */}
          <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex items-center gap-4">
            <button onClick={() => setView("list")} className="p-1.5 hover:bg-industrial-200 rounded-lg transition-colors">
              <ArrowLeft size={16} className="text-industrial-600" />
            </button>
            <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">
              {view === "create" ? "Create Production Area" : `Edit — ${selectedArea?.name}`}
            </h2>
          </div>

          <div className="p-6 space-y-6">
            {/* fields */}
            <div className="grid grid-cols-1 md:grid-cols-2 gap-5">
              {[
                { label: "Area Name", val: formName, set: setFormName, placeholder: "e.g. Curing Zone A" },
                { label: "Area Code", val: formCode, set: setFormCode, placeholder: "e.g. CZ-A" },
              ].map(({ label, val, set, placeholder }) => (
                <div key={label}>
                  <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">{label}</label>
                  <input value={val} onChange={(e) => set(e.target.value)} placeholder={placeholder}
                    className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium" />
                </div>
              ))}
              <div className="md:col-span-2">
                <label className="block text-xs font-black text-industrial-600 uppercase tracking-widest mb-1">Description</label>
                <textarea value={formDesc} onChange={(e) => setFormDesc(e.target.value)} rows={3} placeholder="Describe this production area..."
                  className="w-full px-3 py-2 text-sm border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 transition-colors bg-industrial-50/40 font-medium resize-none" />
              </div>
            </div>

            {/* bays section */}
            <div>
              <div className="flex items-center justify-between mb-4">
                <h3 className="text-xs font-black text-industrial-700 uppercase tracking-widest">
                  Bays ({formBays.length}/{MAX_BAYS})
                </h3>
                <Button variant="secondary" label="ADD BAY" icon={Plus} onClick={addBay}
                  disabled={formBays.length >= MAX_BAYS} className="px-4 py-1.5 text-xs" />
              </div>

              {formBays.length === 0 ? (
                <div className="border-2 border-dashed border-industrial-200 rounded-xl p-8 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest">
                  No bays added yet. Click "ADD BAY" to begin.
                </div>
              ) : (
                <div className="space-y-4">
                  {formBays.map((bay, idx) => (
                    <div key={idx} className="border-2 border-industrial-100 rounded-xl p-5 bg-industrial-50/30">
                      <div className="flex items-center justify-between mb-4">
                        <div className="flex items-center gap-2">
                          <Layers size={16} className="text-industrial-500" />
                          <span className="text-xs font-black text-industrial-800 uppercase tracking-wider">Bay {bay.bayNumber}</span>
                        </div>
                        <button onClick={() => removeBay(idx)} className="p-1.5 bg-red-50 text-red-500 border border-red-200 rounded-lg hover:bg-red-100 transition-colors">
                          <Trash2 size={14} />
                        </button>
                      </div>
                      <div className="grid grid-cols-1 md:grid-cols-2 gap-4 mb-4">
                        <div>
                          <label className="block text-[10px] font-black text-industrial-500 uppercase tracking-widest mb-1">Bay Name</label>
                          <input value={bay.name}
                            onChange={(e) => { const u = [...formBays]; u[idx].name = e.target.value; setFormBays(u); }}
                            className="w-full px-3 py-2 text-xs border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white font-medium" />
                        </div>
                        <div>
                          <label className="block text-[10px] font-black text-industrial-500 uppercase tracking-widest mb-1">Bay Code</label>
                          <input value={bay.code}
                            onChange={(e) => { const u = [...formBays]; u[idx].code = e.target.value; setFormBays(u); }}
                            className="w-full px-3 py-2 text-xs border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white font-medium" />
                        </div>
                      </div>
                      <p className="text-[10px] font-black text-industrial-500 uppercase tracking-widest mb-2">Positions</p>
                      <div className="grid grid-cols-3 gap-3">
                        {bay.positions.map((pos) => (
                          <div key={pos.positionNumber} className="bg-white border-2 border-industrial-100 rounded-lg p-3 text-center">
                            <p className="text-[10px] font-black text-industrial-700 uppercase">Position #{pos.positionNumber}</p>
                            <p className="text-[10px] text-industrial-400 mt-1">Local: {pos.localPosition}</p>
                          </div>
                        ))}
                      </div>
                    </div>
                  ))}
                </div>
              )}
            </div>

            {/* submit */}
            <div className="flex justify-end pt-2">
              <Button variant="primary" label={view === "create" ? "CREATE AREA" : "UPDATE AREA"} onClick={handleSubmit} className="px-8" />
            </div>
          </div>
        </div>
      </div>
    );
  }

  // ─── DETAIL VIEW ─────────────────────────────────────────────────────────
  if (view === "detail" && selectedArea) {
    return (
      <div className="space-y-6">
        <div className="bg-white border-2 border-industrial-200 rounded-xl shadow-sm overflow-hidden">
          <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex items-center gap-4">
            <button onClick={() => setView("list")} className="p-1.5 hover:bg-industrial-200 rounded-lg transition-colors">
              <ArrowLeft size={16} className="text-industrial-600" />
            </button>
            <div>
              <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">{selectedArea.name}</h2>
              <span className="text-[10px] font-bold text-industrial-500">{selectedArea.areaCode}</span>
            </div>
          </div>

          <div className="p-6 space-y-5">
            <p className="text-sm font-medium text-industrial-600">{selectedArea.description}</p>
            <div className="flex gap-3">
              <span className="text-[10px] font-black text-industrial-500 uppercase tracking-widest bg-industrial-50 border border-industrial-200 px-3 py-1 rounded-full">
                {selectedArea.bays.length} Bay{selectedArea.bays.length !== 1 ? "s" : ""}
              </span>
              <span className="text-[10px] font-black text-industrial-500 uppercase tracking-widest bg-industrial-50 border border-industrial-200 px-3 py-1 rounded-full">
                {selectedArea.bays.reduce((sum, b) => sum + b.positions.length, 0)} Positions
              </span>
            </div>

            <div className="space-y-4">
              {selectedArea.bays.length === 0 ? (
                <div className="border-2 border-dashed border-industrial-200 rounded-xl p-8 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest">
                  No bays configured for this area.
                </div>
              ) : (
                selectedArea.bays.map((bay) => (
                  <div key={bay.bayNumber} className="border-2 border-industrial-100 rounded-xl p-5 bg-industrial-50/30">
                    <div className="flex items-center gap-2 mb-4">
                      <Layers size={16} className="text-industrial-500" />
                      <span className="text-xs font-black text-industrial-800 uppercase tracking-wider">{bay.name}</span>
                      <span className="text-[10px] text-industrial-400 font-bold ml-1">({bay.code})</span>
                    </div>
                    <div className="grid grid-cols-3 gap-3">
                      {bay.positions.map((pos) => (
                        <div key={pos.positionNumber} className="bg-white border-2 border-industrial-100 rounded-lg p-3 text-center">
                          <p className="text-[10px] font-black text-industrial-700 uppercase">Position #{pos.positionNumber}</p>
                          <p className="text-[10px] text-industrial-400 mt-1">Local: {pos.localPosition}</p>
                        </div>
                      ))}
                    </div>
                  </div>
                ))
              )}
            </div>
          </div>
        </div>
      </div>
    );
  }

  // ─── LIST VIEW ────────────────────────────────────────────────────────────
  return (
    <div className="space-y-6">
      {/* Delete Confirm */}
      {showDeleteModal && (
        <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/60 backdrop-blur-sm">
          <div className="bg-white rounded-2xl shadow-2xl w-full max-w-sm overflow-hidden animate-in zoom-in-95 duration-200">
            <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-100">
              <h2 className="text-sm font-black text-industrial-900 uppercase tracking-widest">Confirm Deletion</h2>
            </div>
            <div className="p-6">
              <p className="text-sm font-bold text-industrial-700 mb-6">
                Are you sure you want to delete this production area?
              </p>
              <div className="flex gap-3">
                <Button variant="secondary" label="CANCEL" onClick={() => setShowDeleteModal(null)} className="flex-1" />
                <Button variant="danger" label="DELETE" onClick={() => handleDelete(showDeleteModal)} className="flex-1 !bg-red-600 !text-white hover:!bg-red-700" />
              </div>
            </div>
          </div>
        </div>
      )}

      <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm">
        {/* Header */}
        <div className="bg-industrial-100 px-6 py-4 border-b-2 border-industrial-200 flex flex-col sm:flex-row gap-3 justify-between sm:items-center">
          <h2 className="text-sm font-black text-industrial-900 tracking-wider uppercase">Production Area Management</h2>
          <div className="flex gap-3 items-center flex-wrap">
            {/* Search */}
            <div className="relative">
              <Search size={14} className="absolute left-3 top-1/2 -translate-y-1/2 text-industrial-400" />
              <input value={search} onChange={(e) => setSearch(e.target.value)} placeholder="SEARCH AREAS..."
                className="pl-9 pr-4 py-1.5 text-xs font-bold border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white w-44 transition-colors" />
            </div>
            {/* Filter */}
            <select value={filterValue} onChange={(e) => setFilterValue(e.target.value)}
              className="px-3 py-1.5 text-xs font-bold border-2 border-industrial-200 rounded-lg focus:outline-none focus:border-orange-400 bg-white transition-colors">
              <option value="all">ALL AREAS</option>
              <option value="withBays">WITH BAYS</option>
              <option value="empty">NO BAYS</option>
            </select>
            <Button variant="primary" label="CREATE AREA" icon={Plus} onClick={openCreate} className="px-4 py-1.5 text-xs" />
          </div>
        </div>

        {/* Area Cards */}
        <div className="p-6 space-y-4">
          {filtered.length === 0 ? (
            <div className="border-2 border-dashed border-industrial-200 rounded-xl p-10 text-center text-xs font-bold text-industrial-400 uppercase tracking-widest">
              No production areas found.
            </div>
          ) : (
            filtered.map((area) => (
              <div key={area.id} className="border-2 border-industrial-100 rounded-xl p-5 hover:shadow-md hover:border-industrial-200 transition-all bg-white">
                <div className="flex items-start justify-between gap-4">
                  {/* Icon */}
                  <div className="p-2.5 bg-industrial-100 rounded-xl flex-shrink-0">
                    <Layers size={20} className="text-industrial-600" />
                  </div>

                  {/* Info */}
                  <div className="flex-1 min-w-0">
                    <div className="flex items-center gap-2 flex-wrap">
                      <h3 className="text-sm font-black text-industrial-900 uppercase tracking-tight">{area.name}</h3>
                      <span className="text-[10px] px-2 py-0.5 bg-blue-100 text-blue-700 rounded-full font-black tracking-wider border border-blue-200">
                        {area.areaCode}
                      </span>
                    </div>
                    <p className="text-xs font-medium text-industrial-500 mt-1 line-clamp-1">{area.description}</p>
                    <div className="mt-2 flex items-center gap-4">
                      <span className="text-[10px] font-black text-industrial-500 uppercase tracking-wider">
                        {area.bays.length} Bay{area.bays.length !== 1 ? "s" : ""}
                      </span>
                      <span className="text-[10px] font-black text-industrial-400">•</span>
                      <span className="text-[10px] font-black text-industrial-500 uppercase tracking-wider">
                        {area.bays.reduce((s, b) => s + b.positions.length, 0)} Positions
                      </span>
                    </div>
                  </div>

                  {/* Actions dropdown */}
                  <div className="relative flex-shrink-0">
                    <button
                      onClick={() => setShowDropdown(showDropdown === area.id ? null : area.id)}
                      className="p-2 hover:bg-industrial-100 rounded-lg transition-colors">
                      <MoreVertical size={16} className="text-industrial-500" />
                    </button>
                    {showDropdown === area.id && (
                      <div className="absolute right-0 top-full mt-1 bg-white border-2 border-industrial-100 rounded-xl shadow-xl w-40 z-10 overflow-hidden">
                        <button onClick={() => { openDetail(area); setShowDropdown(null); }}
                          className="w-full text-left px-4 py-2.5 hover:bg-industrial-50 flex items-center gap-2 text-xs font-bold text-industrial-700 transition-colors">
                          <Eye size={14} className="text-industrial-400" /> View
                        </button>
                        <button onClick={() => { openEdit(area); setShowDropdown(null); }}
                          className="w-full text-left px-4 py-2.5 hover:bg-industrial-50 flex items-center gap-2 text-xs font-bold text-industrial-700 transition-colors">
                          <Edit3 size={14} className="text-industrial-400" /> Edit
                        </button>
                        <button onClick={() => { setShowDeleteModal(area.id); setShowDropdown(null); }}
                          className="w-full text-left px-4 py-2.5 hover:bg-red-50 flex items-center gap-2 text-xs font-bold text-red-600 transition-colors">
                          <Trash2 size={14} /> Delete
                        </button>
                      </div>
                    )}
                  </div>
                </div>
              </div>
            ))
          )}
        </div>
      </div>
    </div>
  );
};

export default ProductionAreaManagement;
