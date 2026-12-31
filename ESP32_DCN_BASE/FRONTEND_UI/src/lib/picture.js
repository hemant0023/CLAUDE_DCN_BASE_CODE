// A picture that needs the login, such as the logo of the reports: a plain address in a page cannot send the login.
import { useEffect, useState } from "react";
import { fetchFile } from "./api";

/** An address for <img>, or "" while there is no picture. */
export const usePicture = (url) => {
  const [shown, setShown] = useState("");
  useEffect(() => {
    if (!url) return setShown("");
    let own = "";
    let gone = false;
    fetchFile(url).then((blob) => {
      if (gone) return;
      own = URL.createObjectURL(blob);
      setShown(own);
    }).catch(() => setShown(""));
    return () => {
      gone = true;
      if (own) URL.revokeObjectURL(own);
    };
  }, [url]);
  return shown;
};
