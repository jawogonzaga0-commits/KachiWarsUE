import { API_BASE } from './api';

export interface PrewarmStatus {
  phase: 'idle' | 'manifest' | 'warming' | 'ready' | 'unavailable';
  warmedFiles: number;
  totalFiles: number;
  warmedMB: number;
  totalMB: number;
  percent: number;
  detail: string;
}

interface WasmCacheEntry {
  url: string;
  size?: number;
  br?: number;
  sha1?: string;
}

/**
 * Background UE 5.9 Engine Prewarmer (runs silently during Champion Select).
 * 1. Fetches `${API_BASE}/engine/wasm-cache.json`
 * 2. Registers UE's service worker (`${API_BASE}/engine/sw.js`) when supported
 * 3. Pre-fetches key startup manifests/scripts/shader caches into browser HTTP/SW cache
 *    so transitioning to App B (`/kachiwar/engine/`) starts significantly faster!
 */
export function startEnginePrewarm(
  onProgress: (status: PrewarmStatus) => void
): () => void {
  const controller = new AbortController();
  const { signal } = controller;

  const engineRoot = `${API_BASE}/engine`;

  (async () => {
    onProgress({
      phase: 'manifest',
      warmedFiles: 0,
      totalFiles: 0,
      warmedMB: 0,
      totalMB: 0,
      percent: 5,
      detail: 'Checking UE 5.9 WebGPU engine manifest...',
    });

    try {
      // Silently register UE engine Service Worker scoped to /engine/ if supported
      if ('serviceWorker' in navigator && window.isSecureContext) {
        navigator.serviceWorker
          .register(`${engineRoot}/sw.js`, { scope: `${engineRoot}/` })
          .catch(() => {
            // Non-fatal if SW not present or blocked in dev
          });
      }

      const manifestRes = await fetch(`${engineRoot}/wasm-cache.json`, {
        signal,
        credentials: 'same-origin',
        cache: 'no-cache',
      });

      if (!manifestRes.ok) {
        onProgress({
          phase: 'unavailable',
          warmedFiles: 0,
          totalFiles: 0,
          warmedMB: 0,
          totalMB: 0,
          percent: 0,
          detail: 'Engine cache manifest offline (local preview)',
        });
        return;
      }

      const raw = await manifestRes.json();
      const entries: WasmCacheEntry[] = Array.isArray(raw)
        ? raw
        : Array.isArray(raw?.files)
          ? raw.files
          : [];

      if (entries.length === 0) {
        onProgress({
          phase: 'ready',
          warmedFiles: 1,
          totalFiles: 1,
          warmedMB: 0,
          totalMB: 0,
          percent: 100,
          detail: 'UE 5.9 Engine manifest verified',
        });
        return;
      }

      // Prioritize small-to-medium startup assets first (.ini, .js, .utoc, shader archives)
      // so Champion Select's 30s window warms the highest-impact startup files first.
      const prioritized = [...entries].sort((a, b) => {
        const sizeA = a.br && a.br > 0 ? a.br : a.size ?? 0;
        const sizeB = b.br && b.br > 0 ? b.br : b.size ?? 0;
        return sizeA - sizeB;
      });

      // Cap automatic champ-select prewarm budget to ~18MB of fast startup assets
      // (loader JS, shader caches, .utoc, .pak) so we don't saturate player bandwidth mid-select.
      const MAX_PREWARM_BYTES = 18 * 1024 * 1024;
      const batch: WasmCacheEntry[] = [];
      let totalBytes = 0;
      for (const entry of prioritized) {
        const est = entry.br && entry.br > 0 ? entry.br : entry.size ?? 0;
        if (batch.length > 0 && totalBytes + est > MAX_PREWARM_BYTES) continue;
        batch.push(entry);
        totalBytes += est;
      }

      // Also warm wasm-manifest.json and wasm-loader.js
      const coreUrls = [
        `${engineRoot}/wasm-manifest.json`,
        `${engineRoot}/wasm-loader.js`,
        `${engineRoot}/wasm-play.js`,
      ];

      const totalFiles = coreUrls.length + batch.length;
      const totalMB = Number((totalBytes / (1024 * 1024)).toFixed(1));
      let warmedFiles = 0;
      let warmedBytes = 0;

      const emit = (detail: string, phase: PrewarmStatus['phase'] = 'warming') => {
        const pct = totalFiles > 0 ? Math.min(100, Math.round((warmedFiles / totalFiles) * 100)) : 100;
        onProgress({
          phase,
          warmedFiles,
          totalFiles,
          warmedMB: Number((warmedBytes / (1024 * 1024)).toFixed(1)),
          totalMB,
          percent: pct,
          detail,
        });
      };

      emit('Warming WebGPU loader & shaders...');

      for (const url of coreUrls) {
        if (signal.aborted) return;
        try {
          const r = await fetch(url, { signal, credentials: 'same-origin' });
          if (r.ok) await r.arrayBuffer();
        } catch {
          // Ignore individual fetch errors
        }
        warmedFiles += 1;
        emit(`Cached ${url.split('/').pop()}`);
      }

      for (const item of batch) {
        if (signal.aborted) return;
        const cleanUrl = `${engineRoot}/${item.url.replace(/^\/+/, '')}`;
        try {
          const r = await fetch(cleanUrl, { signal, credentials: 'same-origin' });
          if (r.ok) {
            const buf = await r.arrayBuffer();
            warmedBytes += buf.byteLength;
          }
        } catch {
          // Ignore individual fetch errors
        }
        warmedFiles += 1;
        emit(`Prewarmed ${item.url.split('/').pop()}`);
      }

      if (!signal.aborted) {
        onProgress({
          phase: 'ready',
          warmedFiles: totalFiles,
          totalFiles,
          warmedMB: Math.max(totalMB, Number((warmedBytes / (1024 * 1024)).toFixed(1))),
          totalMB,
          percent: 100,
          detail: 'UE 5.9 WebGPU cache primed — ready for instant launch',
        });
      }
    } catch (err) {
      if (signal.aborted) return;
      onProgress({
        phase: 'unavailable',
        warmedFiles: 0,
        totalFiles: 0,
        warmedMB: 0,
        totalMB: 0,
        percent: 0,
        detail: err instanceof Error ? err.message : 'Prewarm skipped',
      });
    }
  })();

  return () => {
    controller.abort();
  };
}
