import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

// It lives in a folder of quake2.cl (deploy/nginx/web.conf), next to the page of the other games
export default defineConfig({
  base: "/kings-of-normandy/",
  plugins: [react()],
  server: { port: 5174, strictPort: true, proxy: { "/api": "http://localhost:8788" } },
});
