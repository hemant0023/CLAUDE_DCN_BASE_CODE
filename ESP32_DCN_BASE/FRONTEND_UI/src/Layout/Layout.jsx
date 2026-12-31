// The frame around every page: top bar, side menu, bottom bar. The pages come from lib/pages.js.
import { useEffect, useMemo } from "react";
import { createHashRouter, Navigate, Outlet, useLocation } from "react-router-dom";
import ErrorBoundary from "../ErrorBoundary";
import Sidebar from "../components/Sidebar/Sidebar";
import TopBar from "../components/TopBar/TopBar";
import BottomBar from "../components/BottomBar";
import RestartBar from "../components/RestartBar";
import { Note } from "../ui";
import { useAbout } from "../lib/device";
import { may, useSession } from "../lib/api";
import { PAGES } from "../lib/pages";
import { PagesContext } from "../lib/pagesContext";
import { closeDrawer, useSideMenu } from "../lib/sideMenu";

const mayOpen = (page) => may(page.need, page.right);
/** The first page that the role may see. */
const First = () => <Navigate to={PAGES.find((p) => p.group === "MAIN" && mayOpen(p))?.to || "/about"} replace />;
/** A page of one kind of device is in the menu when such a device is set up. Its address works always. */
const inUse = (page, operations) => !page.operation || !operations || operations.includes(page.operation);

function Layout() {
  const { pathname } = useLocation();
  const { drawer, closed } = useSideMenu();
  const session = useSession(); // the menu follows the rights

  // The braces matter: scrollTo answers a promise in new browsers, and an effect may only return a clean-up function.
  useEffect(() => {
    window.scrollTo(0, 0);
  }, [pathname]);
  useEffect(() => {
    const key = (e) => e.key === "Escape" && closeDrawer();
    window.addEventListener("keydown", key);
    return () => window.removeEventListener("keydown", key);
  }, []);

  const operations = useAbout().data?.OPERATIONS;
  const here = PAGES.find((p) => p.to === pathname) || null;
  // eslint-disable-next-line react-hooks/exhaustive-deps -- the rights are read from the session
  const context = useMemo(() => ({ pages: PAGES.filter(mayOpen).map((p) => ({ ...p, unused: !inUse(p, operations) })), here }), [here, session, operations]);
  const allowed = !here || mayOpen(here);
  return (
    <PagesContext.Provider value={context}>
      <div className="min-h-screen">
        <TopBar />
        {drawer && <div className="menu:hidden fixed inset-0 top-14 z-30 bg-black/50" onClick={closeDrawer} />}
        <div className="menu:flex">
          <aside
            className={`print:hidden fixed menu:sticky top-14 left-0 z-30 menu:z-auto h-[calc(100vh-5.75rem)] w-[248px] ${closed ? "menu:hidden" : "menu:w-[232px]"} shrink-0 transition-transform duration-200 menu:visible menu:translate-x-0 ${drawer ? "translate-x-0" : "-translate-x-full invisible"}`}
          >
            <Sidebar onChoose={closeDrawer} />
          </aside>
          <main className="flex-1 min-w-0 p-3 sm:p-5 menu:p-6 pb-16 sm:pb-16 menu:pb-16">
            <RestartBar />
            <ErrorBoundary key={pathname}>
              {allowed ? <Outlet /> : <Note kind="warn">Your role may not see this page. Ask a master admin.</Note>}
            </ErrorBoundary>
          </main>
        </div>
        <BottomBar />
      </div>
    </PagesContext.Provider>
  );
}

export const router = createHashRouter([
  {
    path: "/",
    element: <Layout />,
    children: [
      { index: true, element: <First /> },
      ...PAGES.map(({ to, View }) => ({ path: to.slice(1), element: <View /> })),
      { path: "*", element: <First /> },
    ],
  },
]);
