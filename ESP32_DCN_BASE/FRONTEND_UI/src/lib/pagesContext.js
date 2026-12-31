// The list of all pages and the open one, handed down by the Layout. A page never has to import another page.
import { createContext, useContext } from "react";

export const PagesContext = createContext({ pages: [], here: null });
export const usePages = () => useContext(PagesContext);

/** The groups of the side menu, in this order. `to` is the page with the overview of the group. */
export const GROUPS = [
  { id: "MAIN" },
  { id: "CONFIGURATION", label: "Configuration", to: "/configuration" },
  { id: "SETTINGS", label: "Settings", to: "/settings" },
  { id: "HELP", label: "Help" },
];
