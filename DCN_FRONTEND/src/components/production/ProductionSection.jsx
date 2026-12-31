import { useState } from "react";
import { Scissors, LayoutGrid, MapPin, Users, Layers, Menu as MenuIcon } from "lucide-react";
import { Drawer, IconButton, Typography, useMediaQuery, useTheme } from "@mui/material";
import BladeManagement from "./BladeManagement";
import BlanketManagement from "./BlanketManagement";
import ProductionAreaManagement from "./ProductionAreaManagement";
import UserConfiguration from "../../pages/UserConfiguration";
import ProfileConfiguration from "../../pages/ProfileConfiguration";

const SECTIONS = [
  {
    key: "blade",
    label: "WAREHOUSE",
    icon: Scissors,
    description: "Manage warehouse",
  },
  {
    key: "blanket",
    label: "Blanket",
    icon: LayoutGrid,
    description: "Track blanket inventory and sizes",
  },
  {
    key: "area",
    label: "Production Area",
    icon: MapPin,
    description: "Configure areas, bays and positions",
  },
  {
    key: "users",
    label: "Users",
    icon: Users,
    description: "Manage system personnel and access",
  },
  {
    key: "profiles",
    label: "Profiles",
    icon: Layers,
    description: "Manage grading and stepping profiles",
  },
];

const ProductionSection = () => {
  const [active, setActive] = useState("blade");
  const theme = useTheme();
  const isMobile = useMediaQuery(theme.breakpoints.down('lg'));
  const [isDrawerOpen, setIsDrawerOpen] = useState(false);

  const renderContent = () => {
    switch (active) {
      case "blade":    return <BladeManagement />;
      case "blanket":  return <BlanketManagement />;
      case "area":     return <ProductionAreaManagement />;
      case "users":    return <UserConfiguration isEmbedded={true} />;
      case "profiles": return <ProfileConfiguration isEmbedded={true} />;
      default:         return null;
    }
  };

  const sidebarContent = (
    <div className="bg-white border-2 border-industrial-200 rounded-xl overflow-hidden shadow-sm lg:sticky lg:top-4 h-full">
      {/* Sidebar header */}
      <div className="bg-industrial-100 px-4 py-3 border-b-2 border-industrial-200">
        <p className="text-[10px] font-black text-industrial-500 uppercase tracking-widest">Production</p>
      </div>

      <nav className="p-2 space-y-1">
        {SECTIONS.map(({ key, label, icon: Icon, description }) => {
          const isActive = active === key;
          return (
            <button
              key={key}
              onClick={() => {
                setActive(key);
                if (isMobile) setIsDrawerOpen(false);
              }}
              className={`w-full text-left px-3 py-3 rounded-lg transition-all duration-200 group flex items-start gap-3 ${
                isActive
                  ? "bg-industrial-900 text-white shadow-md"
                  : "text-industrial-600 hover:bg-industrial-50 hover:text-industrial-900"
              }`}
            >
              <Icon
                size={16}
                className={`mt-0.5 flex-shrink-0 ${
                  isActive ? "text-orange-400" : "text-industrial-400 group-hover:text-industrial-600"
                }`}
              />
              <div>
                <p className={`text-xs font-black uppercase tracking-wide leading-none ${isActive ? "text-white" : ""}`}>
                  {label}
                </p>
                <p className={`text-[10px] mt-1 leading-tight font-medium ${isActive ? "text-industrial-300" : "text-industrial-400"}`}>
                  {description}
                </p>
              </div>
            </button>
          );
        })}
      </nav>
    </div>
  );

  return (
    <div className="flex flex-col lg:flex-row gap-6 min-h-[600px]">
      {/* Mobile Header with Hamburger */}
      {isMobile && (
        <div className="flex items-center gap-3 bg-white p-3 rounded-xl border-2 border-industrial-200 shadow-sm">
          <IconButton 
            onClick={() => setIsDrawerOpen(true)}
            sx={{ color: '#111827', bgcolor: '#f3f4f6', borderRadius: 2 }}
            size="small"
          >
            <MenuIcon size={20} />
          </IconButton>
          <Typography variant="subtitle2" sx={{ fontWeight: 'black', textTransform: 'uppercase', color: '#111827', mt: 0.5 }}>
            Production Menu
          </Typography>
        </div>
      )}

      {/* Mobile Drawer */}
      <Drawer
        anchor="left"
        open={isDrawerOpen}
        onClose={() => setIsDrawerOpen(false)}
        sx={{
          '& .MuiDrawer-paper': { width: 280, boxSizing: 'border-box', p: 2, bgcolor: '#f9fafb', borderRight: 'none' },
          display: { lg: 'none' }
        }}
      >
        {sidebarContent}
      </Drawer>

      {/* Desktop Sidebar */}
      {!isMobile && (
        <aside className="w-56 flex-shrink-0">
          {sidebarContent}
        </aside>
      )}

      {/* Main Content */}
      <div className="flex-1 min-w-0">
        {renderContent()}
      </div>
    </div>
  );
};

export default ProductionSection;
