import React, { useState } from "react";
import { Link, useLocation } from "react-router-dom";
import { useAuth } from "../context/AuthContext";
import { Button } from "./ui";
import { X, Menu, User, Factory, WifiOff } from "lucide-react";
import { MdOutlineDataset } from "react-icons/md";
import { GrConfigure } from "react-icons/gr";
import { HiOutlineStatusOnline } from "react-icons/hi";
import { TbReportSearch } from "react-icons/tb";
import { GoGraph } from "react-icons/go";
import { MdOutlineTimeline } from "react-icons/md";
import { AiOutlineLogout } from "react-icons/ai";
import ConfirmationModal from "./ConfirmationModal";
import { useSelector } from "react-redux";

const Navbar = () => {
  const location = useLocation();
  const { logout } = useAuth();
  const [isModalOpen, setIsModalOpen] = useState(false);
  const [isMenuOpen, setIsMenuOpen] = useState(false);
  const { isConnected } = useSelector((state) => state.liveData);

  const navItems = [
    { label: "LIVE STATUS", to: "/LIVE", icon: <HiOutlineStatusOnline /> },
    { label: "GRAPH", to: "/GRAPH", icon: <GoGraph /> },
    { label: "SETTINGS", to: "/settings", icon: <GrConfigure /> },
    { label: "REPORT", to: "/report", icon: <TbReportSearch /> },
    { label: "PRODUCTION", to: "/production", icon: <Factory size={18} /> },
  ];

  const handleLogout = () => {
    setIsModalOpen(true);
  };

  const confirmLogout = () => {
    logout();
    setIsModalOpen(false);
  };

  return (
    <nav className="sticky top-0 z-50 bg-white border-b border-industrial-200 shadow-industrial-sm">
      <div className="max-w-[1600px] mx-auto px-4 sm:px-6 lg:px-8">
        <div className="flex justify-between items-center h-16">
          {/* Logo Section */}
          <div className="flex items-center space-x-8">


            {/* Nav Items - Desktop */}
            <div className="hidden lg:flex items-center space-x-1">
              {navItems.map(({ label, to, icon }) => {
                const isActive = to === "/DataLogger"
                  ? location.pathname.startsWith("/DataLogger")
                  : location.pathname === to;

                return (
                  <Link
                    key={label}
                    to={to}
                    className={`
                      relative group flex items-center gap-2 px-4 py-2 text-sm font-bold transition-all duration-300 rounded-lg border-2
                      ${isActive
                        ? "bg-industrial-900 text-white border-industrial-900 shadow-lg shadow-industrial-900/20"
                        : "text-industrial-500 hover:text-industrial-900 hover:bg-industrial-50 border-transparent hover:border-industrial-200"}
                    `}
                  >
                    <span className={`text-lg ${isActive ? "text-white" : "text-industrial-400 group-hover:text-industrial-600"}`}>
                      {icon}
                    </span>
                    <span>{label}</span>
                  </Link>
                );
              })}
            </div>
          </div>

          {/* Action Icons - Desktop */}
          <div className="hidden lg:flex items-center space-x-4">
            {/* Connection Status Indicator */}
            {!isConnected && (
              <div className="flex items-center gap-2 px-3 py-1.5 bg-red-50 border border-red-200 rounded-lg animate-pulse">
                <WifiOff size={16} className="text-red-500" />
                <span className="text-xs font-black text-red-600 uppercase tracking-widest">Disconnected</span>
              </div>
            )}

            {/* User Badge */}
            <div className="flex items-center gap-2 px-3 py-2 bg-industrial-50 border border-industrial-200 rounded-lg shadow-sm group hover:border-orange-200 transition-all duration-200">
                <User size={18} />

              <div className="flex flex-col">
                <span className="text-xs text-industrial-900 font-black tracking-tight uppercase">EMERTECH</span>
              </div>
            </div>

            <Button
              variant="secondary"
              className="!px-3 !py-1.5 border-red-100 hover:bg-red-50 hover:text-red-600 hover:border-red-200 group transition-all"
              onClick={handleLogout}
              icon={AiOutlineLogout}
              label="Log Out"
            />
          </div>

          {/* Mobile Menu Toggle */}
          <div className="lg:hidden flex items-center">
            <button
              onClick={() => setIsMenuOpen(!isMenuOpen)}
              className="p-2 rounded-lg text-industrial-500 hover:bg-industrial-50 hover:text-industrial-900 transition-colors"
            >
              {isMenuOpen ? <X size={24} /> : <Menu size={24} />}
            </button>
          </div>
        </div>
      </div>

      {/* Mobile Menu Overlay */}
      {isMenuOpen && (
        <div className="lg:hidden animate-in fade-in slide-in-from-top-2 duration-200 border-t border-industrial-100 bg-white shadow-xl absolute w-full left-0">
          <div className="px-4 py-6 space-y-2">
            {navItems.map(({ label, to, icon }) => {
              const isActive = to === "/DataLogger"
                ? location.pathname.startsWith("/DataLogger")
                : location.pathname === to;

              return (
                <Link
                  key={label}
                  to={to}
                  onClick={() => setIsMenuOpen(false)}
                  className={`
                    flex items-center gap-3 px-4 py-3 text-sm font-bold rounded-xl transition-all border-2 mx-2
                    ${isActive
                      ? "bg-industrial-900 text-white border-industrial-900 shadow-lg shadow-industrial-900/20"
                      : "text-industrial-500 hover:bg-industrial-50 hover:text-industrial-900 border-transparent"}
                  `}
                >
                  <span className={`text-xl ${isActive ? "text-white" : "text-industrial-400"}`}>
                    {icon}
                  </span>
                  <span>{label}</span>
                </Link>
              );
            })}

            {/* Mobile User Display */}
            <div className="px-4 py-3 bg-industrial-50 rounded-xl border border-industrial-100 flex items-center gap-3">
              <div className="w-10 h-10 rounded-full bg-white border border-industrial-200 flex items-center justify-center text-orange-500">
                <User size={20} />
              </div>
              <div className="flex flex-col">
                <span className="text-[10px] text-industrial-400 font-bold uppercase tracking-widest leading-none">Logged in as</span>
                <span className="text-sm text-industrial-900 font-black tracking-tight uppercase">EMERTECH</span>
              </div>
            </div>
            
            <div className="pt-4 mt-4 border-t border-industrial-100">
              <button
                onClick={() => {
                  handleLogout();
                  setIsMenuOpen(false);
                }}
                className="w-full flex items-center gap-3 px-4 py-3 text-sm font-semibold text-red-500 hover:bg-red-50 rounded-xl transition-all"
              >
                <AiOutlineLogout size={20} />
                <span>Log Out</span>
              </button>
            </div>
          </div>
        </div>
      )}

      {isModalOpen && (
        <ConfirmationModal
          message="Are you sure you want to exit the secure control interface?"
          onConfirm={confirmLogout}
          onCancel={() => setIsModalOpen(false)}
        />
      )}
    </nav>
  );
};

export default Navbar;
