import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';
import { fileURLToPath } from 'node:url';

const uiRoot = fileURLToPath(new URL('.', import.meta.url));

// Cross-origin isolation is required by the web build (SPEC §15.2); the same headers are sent by
// `vite` and `vite preview` so SharedArrayBuffer and the WASM AudioWorklet work in both.
const isolationHeaders = {
  'Cross-Origin-Opener-Policy': 'same-origin',
  'Cross-Origin-Embedder-Policy': 'require-corp',
};

export default defineConfig({
  root: uiRoot,
  // Relative asset paths: the same bundle is served by JUCE's resource provider (desktop) and Vite (web).
  base: './',
  plugins: [svelte()],
  publicDir: 'public',
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    target: 'es2022',
    // Fonts stay files; nothing raster exists to inline (AC-SC3).
    assetsInlineLimit: 0,
    modulePreload: { polyfill: false },
    rollupOptions: {
      input: fileURLToPath(new URL('./index.html', import.meta.url)),
    },
  },
  server: {
    port: 5173,
    strictPort: true,
    headers: isolationHeaders,
  },
  preview: {
    port: 5173,
    strictPort: true,
    headers: isolationHeaders,
  },
});
