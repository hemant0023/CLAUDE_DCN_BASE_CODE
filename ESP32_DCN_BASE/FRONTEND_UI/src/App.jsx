// What to show first: the first setup, the login or the pages.
import { useCallback, useEffect, useState } from "react";
import axios from "axios";
import { Toaster } from "react-hot-toast";
import { RouterProvider } from "react-router-dom";
import { router } from "./Layout/Layout";
import Login from "./components/Login";
import FirstSetup from "./components/FirstSetup";
import { Btn, Loading, Note } from "./ui";
import { errorText, getSession, setSession } from "./lib/api";
import { loadBranding } from "./lib/branding";

export default function App() {
  const [state, setState] = useState("CHECKING");
  const [error, setError] = useState("");

  const begin = useCallback(async () => {
    setError("");
    try {
      await loadBranding();
      const { data } = await axios.get("/setup", { timeout: 15000 });
      if (data.DATA.NEEDED) return setState("SETUP");
      if (!getSession()) return setState("LOGIN");
      // The rights can have changed since the login, so they are read again.
      const me = await axios.get("/me", { timeout: 15000 });
      setSession({ ...getSession(), user: me.data.DATA });
      return setState("OPEN");
    } catch (e) {
      if (e.response?.status === 401) return setState("LOGIN");
      return setError(errorText(e));
    }
  }, []);

  useEffect(() => {
    const ask = () => setState("LOGIN");
    window.addEventListener("login-needed", ask);
    begin();
    return () => window.removeEventListener("login-needed", ask);
  }, [begin]);

  return (
    <>
      {state === "CHECKING" && !error && <Loading text="Connecting to the device" />}
      {state === "CHECKING" && error && (
        <div className="max-w-md mx-auto p-6">
          <Note kind="error" action={<Btn kind="light" onClick={begin}>TRY AGAIN</Btn>}>{error}</Note>
        </div>
      )}
      {state === "SETUP" && <FirstSetup onDone={() => setState("LOGIN")} />}
      {state === "LOGIN" && <Login onDone={() => setState("OPEN")} />}
      {state === "OPEN" && <RouterProvider router={router} />}
      <Toaster
        position="top-right"
        containerStyle={{ top: 64 }}
        toastOptions={{ style: { background: "var(--bg)", color: "var(--ink)", border: "1px solid var(--line)" } }}
      />
    </>
  );
}
