import { defineConfig } from 'vite';
import { fileURLToPath } from 'node:url';
export default defineConfig({
  base: './',
  resolve: { alias: { '@kachi/shared': fileURLToPath(new URL('../shared', import.meta.url)) } },
  server: { port: 5180, fs: { allow: ['..'] } },
  build: { chunkSizeWarningLimit: 1200 },
});
