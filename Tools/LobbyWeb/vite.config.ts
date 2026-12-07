import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

export default defineConfig({
  base: './',
  plugins: [react()],
  build: {
    outDir: 'dist',
    assetsDir: 'assets',
    emptyOutDir: true,
    sourcemap: false,
    target: 'es2022',
  },
  server: {
    port: 5173,
    headers: {
      'Cross-Origin-Opener-Policy': 'same-origin',
      'Cross-Origin-Embedder-Policy': 'require-corp',
      'Cross-Origin-Resource-Policy': 'cross-origin',
    },
    proxy: {
      '/kachiwar/api': 'http://127.0.0.1:8090',
      '/api': 'http://127.0.0.1:8090',
      '/kachiwar/engine': 'http://127.0.0.1:8090',
      '/kachiwar/ws-lobby': {
        target: 'ws://127.0.0.1:8090',
        ws: true,
      },
      '/ws-lobby': {
        target: 'ws://127.0.0.1:8090',
        ws: true,
      },
    },
  },
});
