// Finds the pages by themselves: every file in src/pages that exports `page` and a default component is a page.
// A new page is one new file, and a page is taken away by deleting its file. No other file has to be changed.
//   export const page = { to: "/wifi", label: "WiFi", note: "...", Icon: FiWifi, need: "WIFI", group: "SETTINGS", order: 10 };
//   need: the module whose VIEW right shows the page. right: "CONFIGURE": only for persons who may change it.
//   operation: "PID_CONTROLLER": in the menu only while such a device is set up.
//   section: "Network": pages of one group with the same section stand below one heading. Give them orders that follow each other.
//   group: MAIN, CONFIGURATION, SETTINGS or HELP, see pagesContext.js. hidden: true: not in the menu.
const files = import.meta.glob("../pages/*.jsx", { eager: true });

export const PAGES = Object.values(files)
  .filter((file) => file.page && file.default)
  .map((file) => ({ ...file.page, View: file.default }))
  .sort((a, b) => a.order - b.order);
