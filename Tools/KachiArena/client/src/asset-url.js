// Subpath-safe asset URL helper: resolves public/ files relative to Vite's BASE_URL ('./' in build, '/' in dev).
const BASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './').replace(/\/?$/, '/');
export const assetUrl = (p) => BASE + String(p || '').replace(/^\/+/, '');
