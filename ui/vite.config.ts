import { defineConfig } from 'vite';
import { svelte } from '@sveltejs/vite-plugin-svelte';

// SPEC §15.2: the page needs cross-origin isolation (SharedArrayBuffer for the Wasm Audio Worklet).
const isolation = {
  'Cross-Origin-Opener-Policy': 'same-origin',
  'Cross-Origin-Embedder-Policy': 'require-corp',
};

// Test builds (VJP8_TEST=1) expose the analyser tap and the forced audio failure of SPEC §10, §9.4;
// VJP8_NO_ISOLATION=1 serves the page without COOP/COEP (AC-SC2).
const test = process.env.VJP8_TEST === '1';
const headers = process.env.VJP8_NO_ISOLATION === '1' ? {} : isolation;

export default defineConfig({
  plugins: [svelte()],
  base: './',
  define: { __VJP8_TEST__: JSON.stringify(test) },
  server: { port: 5173, strictPort: true, headers },
  preview: { port: 5173, strictPort: true, headers },
  build: { target: 'es2022', assetsInlineLimit: 0, chunkSizeWarningLimit: 2000 },
});
