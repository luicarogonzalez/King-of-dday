/** @type {import('tailwindcss').Config} */
export default {
  content: ["./index.html", "./src/**/*.{ts,tsx}"],
  theme: {
    extend: {
      colors: {
        bg: "#0f100a",
        card: "#1b1c13",
        line: "#3b3c29",
        text: "#d9d4c7",
        soft: "#c9c5b0",
        muted: "#9b987f",
        gold: { DEFAULT: "#cbbf86", light: "#ded39c", title: "#d8cc94", ink: "#17180d" },
        con: { DEFAULT: "#30e830", text: "#9fe89f", dim: "#5f8d5f", line: "#1e2a1e" },
      },
      fontFamily: {
        sans: ["Inter", "system-ui", "sans-serif"],
        stencil: ["Stardos Stencil", "serif"],
        mono: ["JetBrains Mono", "Consolas", "monospace"],
      },
    },
  },
  plugins: [],
};
