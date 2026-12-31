import React, { createContext, useContext, useState } from 'react';

// Create a Context for table data
const TableDataContext = createContext();

// Create a provider component
export const TableDataProvider = ({ children }) => {
  const [table, setTable] = useState([]);


  
  return (
    <TableDataContext.Provider value={{ table, setTable}}>
      {children}
    </TableDataContext.Provider>
  );
};

// Custom hook to use the TableDataContext
export const useTableData = () => useContext(TableDataContext);
