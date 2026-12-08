// NPC shops (docs/SPEC-ATTRIBUTES-SHOPS.md s3). Buying/selling only within SHOP_RANGE of an NPC (server-validated).
import { BASES, MAP_SIZE } from './constants.js';
import { ITEMS, PART_IDS, CONSUMABLE_IDS, EXCLUSIVE_IDS, SCROLL_IDS, RARE_IDS, LEGENDARY_IDS } from './items.js';

export const SHOP_RANGE = 6;
export const SHOP_KINDS = {
  consumables: { name: 'Snack Bar', npc: 'Vendor Mika', color: '#3fd6ff' },
  parts: { name: 'Parts Counter', npc: 'Tech Jun', color: '#ffffff' },
  recipes: { name: 'Build Guide Desk', npc: 'Builder Ate', color: '#5f86ff' },
  tier3: { name: 'Pro Builds', npc: 'Pro Builder Rico', color: '#d7262e' },
  tier4: { name: 'Flagship Builds', npc: 'Master Builder Lola', color: '#ff3d45' },
  outside: { name: 'Back-Alley Bazaar', npc: 'Smuggler Paco', color: '#b06bff' },
};
const builds = (t) => Object.values(ITEMS).filter((i) => i.tier === t && i.parts).map((i) => i.id);
const STOCK = {};
export const stockOf = (kind) => (STOCK[kind] ??= stockList(kind));
function stockList(kind) {
  switch (kind) {
    case 'consumables': return CONSUMABLE_IDS;
    case 'parts': return PART_IDS;
    case 'recipes': return [...builds(2), ...SCROLL_IDS];
    case 'tier3': return [...builds(3), ...EXCLUSIVE_IDS];
    case 'tier4': return builds(4);
    case 'outside': return [...RARE_IDS, ...LEGENDARY_IDS, 'ward-cam', 'thermal-paste-tube'];
    default: return [];
  }
}
// Base plaza: five NPCs on an arc 5.5 m from the fountain, on the corner side (team B mirrored).
const ARC = [['tier3', 153], ['consumables', 189], ['parts', 225], ['recipes', 261], ['tier4', 297]];
export const SHOPS = [];
for (const [kind, deg] of ARC) {
  const a = deg * Math.PI / 180, x = BASES.A.x + 5.5 * Math.cos(a), z = BASES.A.z + 5.5 * Math.sin(a);
  const r = (v) => Math.round(v * 100) / 100;
  SHOPS.push({ id: 'A-' + kind, kind, team: 'A', x: r(x), z: r(z) }, { id: 'B-' + kind, kind, team: 'B', x: r(MAP_SIZE - x), z: r(MAP_SIZE - z) });
}
// Neutral outside shop on the anti-diagonal (equally far from both bases), clear of camps.
SHOPS.push({ id: 'N-outside', kind: 'outside', team: null, x: 34, z: 86 }); // Kernel Vault mouth (12 o'clock side)
for (const s of SHOPS) Object.assign(s, SHOP_KINDS[s.kind]);

export const shopById = (id) => SHOPS.find((s) => s.id === id) || null;
export const canUse = (s, u) => (!s.team || s.team === u.team) && Math.hypot(s.x - u.x, s.z - u.z) <= SHOP_RANGE;
// Nearest usable shop that stocks `itemId` (or any usable shop when itemId is null).
export function shopFor(u, itemId, shopId) {
  const list = shopId ? [shopById(shopId)].filter(Boolean) : SHOPS;
  let best = null, bd = Infinity;
  for (const s of list) {
    if (!canUse(s, u) || (itemId && !stockOf(s.kind).includes(itemId))) continue;
    const d = Math.hypot(s.x - u.x, s.z - u.z); if (d < bd) { bd = d; best = s; }
  }
  return best;
}
// Which shop kind sells an item (bots / build-tree hints).
export const kindFor = (itemId) => Object.keys(SHOP_KINDS).find((k) => stockOf(k).includes(itemId)) || null;
