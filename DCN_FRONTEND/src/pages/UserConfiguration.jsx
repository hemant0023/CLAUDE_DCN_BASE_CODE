import React, { useState } from "react";
import AddUserForm from "../components/AddUserForm";
import ShowUsers from "../components/ShowUsers";
import { Plus, X } from "lucide-react";
import { Button as UIButton } from "../components/ui";

const UserConfiguration = ({ isEmbedded = false }) => {
  const [isFormOpen, setIsFormOpen] = useState(false);

  return (
    <div className={isEmbedded ? "" : "min-h-screen bg-industrial-50 p-4 sm:p-6 lg:p-10 bg-[radial-gradient(#e5e7eb_1px,transparent_1px)] [background-size:24px_24px]"}>
      <div className={isEmbedded ? "" : "max-w-[1400px] mx-auto"}>
        {!isEmbedded && (
          <header className="mb-8 flex flex-col sm:flex-row sm:items-center justify-between gap-4">
            <div>
              <h1 className="text-2xl font-black text-industrial-900 tracking-tight uppercase">
                USERS CONFIGURATION
              </h1>
              <p className="text-industrial-500 text-sm mt-1">Manage system personnel</p>
            </div>
            
            <div className="lg:hidden">
              <UIButton
                variant={isFormOpen ? "secondary" : "primary"}
                onClick={() => setIsFormOpen(!isFormOpen)}
                className="w-full sm:w-auto shadow-lg shadow-orange-500/10"
                icon={isFormOpen ? X : Plus}
                label={isFormOpen ? "CLOSE" : "ADD NEW USER"}
              />
            </div>
          </header>
        )}

        <div className="grid grid-cols-1 lg:grid-cols-12 gap-8 items-start relative">
          <div className="hidden lg:block lg:col-span-4 xl:col-span-3">
            <AddUserForm />
          </div>
          
          {isFormOpen && (
            <div className="lg:hidden fixed inset-0 z-[100] flex items-center justify-center p-4 animate-in fade-in duration-200">
              <div 
                className="absolute inset-0 bg-black/60 backdrop-blur-sm" 
                onClick={() => setIsFormOpen(false)}
              />
              <div className="relative w-full max-w-md animate-in zoom-in-95 duration-200">
                <div className="absolute -top-12 right-0">
                  <button 
                    onClick={() => setIsFormOpen(false)}
                    className="p-2 bg-white/10 hover:bg-white/20 text-white rounded-full transition-colors backdrop-blur-md border border-white/20"
                  >
                    <X size={20} />
                  </button>
                </div>
                <AddUserForm />
              </div>
            </div>
          )}
          
          <div className="lg:col-span-8 xl:col-span-9">
            <ShowUsers />
          </div>
        </div>
      </div>
    </div>
  );
};

export default UserConfiguration;
