// NPC shop proximity, selling, stash, dropping / picking up items, legendary drop-on-death (SPEC s3, s3b).
import { ITEMS, MAX_ITEMS, sellValue, directBuy } from '@kachi/shared/src/items.js';
import { shopFor } from '@kachi/shared/src/shops.js';
import { BASES, BASE_RADIUS } from '../shared.js';
import { buyItem, autoCombine } from './items.js';

export const OWNER_BIND_S = 60, LEGEND_GROUND_S = 120, PICKUP_R = 1.5, COMPONENT_PRIORITY_S = 10, COMPONENT_GROUND_S = 180;
const inBase = (u) => Math.hypot(u.x - BASES[u.team].x, u.z - BASES[u.team].z) <= BASE_RADIUS;

// Buy from an NPC within SHOP_RANGE that stocks the item (shopId optional: the panel the player has open).
export function shopBuy(g, u, itemId, shopId) {
  if (!ITEMS[itemId]) return 'unknown item';
  const s = shopFor(u, itemId, shopId);
  if (!s) return shopFor(u, null) ? 'this vendor does not sell that' : 'walk to a shop NPC to buy';
  const it = ITEMS[itemId];
  if (it.secret && !(u.secrets || []).includes(itemId)) return 'unknown item';
  if (!directBuy(itemId, u.items) && !it.secret) return 'build it from parts (see the build tree)';
  u._inBase = inBase(u);
  return buyItem(g, u, itemId);
}

export function sell(g, u, slot, shopId) {
  if (u.state === 'dead') return 'dead';
  if (!shopFor(u, null, shopId)) return 'walk to a shop NPC to sell';
  const id = u.items[slot]; if (!id) return 'empty slot';
  if (ITEMS[id].legendary) return 'legendary items cannot be sold';
  const rec = (u.bought || []).findLast?.((b) => b.id === id) ?? [...(u.bought || [])].reverse().find((b) => b.id === id);
  const v = sellValue(id, u.charges?.[id], rec ? g.time - rec.t : Infinity);
  u.items = u.items.filter((_, i) => i !== slot); if (u.charges?.[id]) delete u.charges[id];
  if (rec) u.bought = u.bought.filter((b) => b !== rec);
  u.gold += v; g.recalc(u);
  g.fx.push({ kind: 'sell', id: u.id, owner: u.owner, item: id, gold: v, x: u.x, z: u.z });
  return null;
}

let gidSeq = 0;
function place(g, item, x, z, owner, charges, legend, opt = {}) {
  const it = { gid: ++gidSeq, item, x, z, owner: owner?.id || null, team: owner?.team || null, at: g.time, charges,
    freeAt: legend ? g.time : g.time + OWNER_BIND_S, until: legend ? g.time + LEGEND_GROUND_S : Infinity, legend: !!legend, ...opt };
  (g.ground ??= []).push(it);
  g.fx.push({ kind: 'item-drop', gid: it.gid, item, x, z, legend: it.legend ? 1 : 0 });
  return it;
}
export function dropItem(g, u, slot) {
  if (u.state === 'dead') return 'dead';
  const id = u.items[slot]; if (!id) return 'empty slot';
  const ch = u.charges?.[id]; if (ch) delete u.charges[id];
  u.items = u.items.filter((_, i) => i !== slot); g.recalc(u);
  place(g, id, u.x, u.z, u, ch, ITEMS[id].legendary);
  return null;
}
export function pickupOrder(g, u, gid) {
  if (u.state === 'dead') return 'dead';
  const it = (g.ground || []).find((x) => x.gid === gid); if (!it) return 'item is gone';
  if (it.owner && it.owner !== u.id && it.freeAt > g.time) return `owner-bound for ${Math.ceil(it.freeAt - g.time)}s`;
  if (it.pteam && it.pteam !== u.team && it.freeAt > g.time) return `enemy team priority for ${Math.ceil(it.freeAt - g.time)}s`;
  u.order = { kind: 'pickup', gid }; u.moveTo = null; u.attackTarget = null; u.state = 'move';
  return null;
}
// Runs in stepUnit before orders. Returns true while walking to the item.
export function stepPickup(g, u) {
  const o = u.order; if (o?.kind !== 'pickup') return false;
  const it = (g.ground || []).find((x) => x.gid === o.gid);
  if (!it) { u.order = null; u.state = 'idle'; return true; }
  if (!g.moveToward(u, it, PICKUP_R)) return true;
  u.order = null; u.state = 'idle';
  if ((it.owner && it.owner !== u.id && it.freeAt > g.time) || (it.pteam && it.pteam !== u.team && it.freeAt > g.time)) return true;
  const stack = ITEMS[it.item].consumable && u.items.includes(it.item);
  if (!stack && u.items.length >= MAX_ITEMS) { g.fx.push({ kind: 'err', owner: u.owner, msg: 'inventory full' }); return true; }
  g.ground = g.ground.filter((x) => x !== it);
  if (!stack) u.items = [...u.items, it.item];
  if (it.charges) (u.charges ??= {})[it.item] = (u.charges[it.item] || 0) + it.charges;
  autoCombine(g, u); g.recalc(u);
  g.fx.push({ kind: 'pickup', gid: it.gid, id: u.id, owner: u.owner, item: it.item, x: u.x, z: u.z });
  if (it.legend) g.fx.push({ kind: 'announce', text: 'LEGENDARY', sub: `${ITEMS[it.item].name} picked up`, team: u.team, id: u.id, item: it.item, legend: 1 });
  return true;
}
// Boss kill: its component drops on the ground (rarity glow); the last-hitter's team has 10 s priority, then anyone.
export function dropComponent(g, killer, victim) {
  const name = victim.def?.name; if (!name || !killer || killer.creep) return null;
  const c = Object.values(ITEMS).find((i) => i.component && i.bossDrop.boss === name);
  if (!c || Math.random() >= c.bossDrop.chance) return null;
  const it = place(g, c.id, victim.x, victim.z, null, 0, false, { pteam: killer.team, freeAt: g.time + COMPONENT_PRIORITY_S, until: g.time + COMPONENT_GROUND_S, rarity: c.rarity });
  g.fx.push({ kind: 'announce', text: 'BOSS DROP', sub: `${c.name} (${c.rarity})`, team: killer.team, id: killer.id, item: c.id, quiet: c.rarity === 'rare' ? 1 : 0 });
  return it;
}
// Holder death: legendary items fall where the hero died.
export function onDeathDrops(g, u) {
  if (u.creep) return;
  for (const id of u.items.filter((x) => ITEMS[x]?.legendary)) {
    u.items = u.items.filter((x) => x !== id);
    place(g, id, u.x, u.z, null, 0, true);
    g.fx.push({ kind: 'announce', text: 'LEGENDARY DROPPED', sub: ITEMS[id].name, team: u.team, id: u.id, item: id, legend: 1 });
  }
}
// Once a tick: stash -> bag at base, legendary timeout back to the pool.
export function stepInventory(g) {
  if (g.ground?.length) g.ground = g.ground.filter((it) => {
    if (it.until > g.time) return true;
    g.fx.push({ kind: 'item-expire', gid: it.gid, item: it.item, x: it.x, z: it.z }); return false;
  });
  if (g.tick % 10) return;
  for (const u of g.units.values()) {
    if (u.creep || !u.stash?.length || u.state === 'dead' || !inBase(u)) continue;
    while (u.stash.length && u.items.length < MAX_ITEMS) u.items = [...u.items, u.stash.shift()];
    autoCombine(g, u); g.recalc(u);
  }
}
export const groundSnap = (g) => (g.ground?.length ? { ground: g.ground.map((i) => ({ gid: i.gid, item: i.item, x: Math.round(i.x * 10) / 10, z: Math.round(i.z * 10) / 10, ...(i.legend ? { legend: 1, left: Math.ceil(i.until - g.time) } : {}), ...(i.rarity ? { rarity: i.rarity, ...(i.freeAt > g.time ? { pteam: i.pteam, free: Math.ceil(i.freeAt - g.time) } : {}) } : {}), ...(i.owner && i.freeAt > g.time ? { owner: i.owner, free: Math.ceil(i.freeAt - g.time) } : {}) })) } : {});
