// GPU cleanup helpers (QA 5 Dec). Shared resources (GLB caches, toon/outline material caches) are flagged
// userData.shared and never freed; per-unit geometries/materials are; textures only when flagged userData.own.
export function markShared(root) {
  root?.traverse((o) => { if (o.geometry) o.geometry.userData.shared = true; for (const m of [].concat(o.material || [])) m.userData.shared = true; });
  return root;
}
export function disposeTree(root) {
  root?.traverse((o) => {
    if (o.geometry && !o.geometry.userData.shared) o.geometry.dispose();
    for (const m of [].concat(o.material || [])) if (!m.userData.shared) { for (const k of ['map', 'alphaMap', 'emissiveMap']) if (m[k]?.userData?.own) m[k].dispose(); m.dispose(); }
  });
}
// Remove every short-lived effect still alive in an Effects/Actions `live` list (match start / rematch).
export function flushLive(owner, scene) {
  for (const e of owner?.live || []) { scene.remove(e.obj); disposeTree(e.obj); }
  if (owner?.live) owner.live.length = 0;
}
