/** @type {import('tailwindcss').Config} */
// Every colour is a name with a light and a dark value in src/index.css. Pages use only these names,
// so dark mode needs no extra classes: bg, panel, ink, mute, line, accent, tint, good, warn, bad, info.
const v = (name) => `var(--${name})`;
const status = (name) => ({ DEFAULT: v(name), soft: v(`${name}-soft`), ink: v(`${name}-ink`) });

export default {
  content: ["./index.html", "./src/**/*.{js,jsx}"],
  theme: {
    extend: {
      colors: {
        bg: v("bg"), panel: v("panel"), ink: v("ink"), mute: v("mute"), line: v("line"),
        accent: v("accent"), onaccent: v("on-accent"), tint: v("tint"),
        header: v("header"), onheader: v("on-header"), water: v("water"),
        good: status("good"), warn: status("warn"), bad: status("bad"), info: status("info"),
      },
      borderRadius: { card: "10px", box: "7px" },
      screens: { menu: "940px" },
    },
  },
  plugins: [],
};
