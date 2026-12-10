const CREEP_MIN_LVL = { 1: 1, 2: 3, 3: 6, 4: 9, 5: 10 };
// Bot brain: farm camps early, group up later, focus low-HP heroes, cast sensibly,
// go home to heal/shop. Thinks every 5 ticks; plain sim commands only.
import { dist } from './vec.js';
import { BASE_RADIUS, ITEMS, MAX_ITEMS, ULT_LEVELS, AWAKEN_LEVEL, SUPER_LEVEL } from '../shared.js';
import { heroAbility } from './hero-data.js';
import { getHero } from '../shared.js';
import { missingLeaves } from '@kachi/shared/src/items.js';
import { SHOPS, kindFor, SHOP_RANGE } from '@kachi/shared/src/shops.js';
import { buybackCost } from './economy.js';
import { useItem } from './actives.js';
import { isEndgame } from '@kachi/shared/src/guardians.js';
import { RUNE_SPOTS, RUNE_WARN_S } from '@kachi/shared/src/runes.js';
// Nearest live rune within 35 m where u is its team's closest hero; else, 10 s before a power drop, the nearest power spot if within 25 m.
import { TELEPORTS } from '@kachi/shared/src/teleports.js';
function runeTarget(g, u) {
  const R = g.runes; if (!R) return null;
  const mates = g.allies(u).filter((a) => !a.creep);
  const mine = (p) => mates.every((a) => a === u || dist(a, p) >= dist(u, p));
  const live = R.active.filter((r) => dist(u, r) < 35 && mine(r)).sort((a, b) => dist(u, a) - dist(u, b))[0];
  if (live) return live;
  if (R.next.power - g.time <= RUNE_WARN_S) { const s = RUNE_SPOTS.power.filter((p) => dist(u, p) < 25 && mine(p)).sort((a, b) => dist(u, a) - dist(u, b))[0]; if (s) return s; }
  return null;
}

// Build path per primary attribute (items v3). Bots walk to the NPC that sells the next missing leaf (part / scroll / rare).
const PATH = {
  str: ['siphon-psu', 'surge-hammer', 'ddos-hammer', 'datacenter-bulwark'],
  agi: ['overclocked-rig', 'lag-switch', 'kachi-battlestation', 'ray-traced-reaper'],
  int: ['render-station', 'mana-leech-drive', 'quantum-workstation', 'neural-supercomputer'],
};
const GROUP_TIME = 240; // s: after this, bots roam together
const owns = (u, id) => u.items.includes(id) || (u.stash || []).includes(id);
function contains(top, id) { const it = ITEMS[top]; return top === id || (it?.parts || []).some((p) => contains(p, id)); }

// Returns true while walking to a vendor.
function shop(g, u, atBase) {
  const b = u.brain;
  const path = PATH[getHero(u.heroId)?.primary] || PATH.str;
  const target = path.find((t) => !u.items.some((x) => contains(x, t)));
  const leaf = target && missingLeaves(target, u.items)[0], save = b.shopping && leaf ? ITEMS[leaf].cost : 0; // don't let a snack purchase undercut a part we are already walking to (shop <-> farm flip-flop)
  for (const c of ['thermal-paste-tube', 'recall-ticket']) if (atBase && !owns(u, c) && u.items.length < MAX_ITEMS - 1 && u.gold >= ITEMS[c].cost + 200 + save) g.cmdBuy(u.owner, c);
  if (!target || !leaf || b.noBuyUntil > g.time) { if (b.noBuyUntil > g.time) b.shopping = null; return false; }
  if (u.gold < ITEMS[leaf].cost) return false; // save up
  const kind = kindFor(leaf), npc = SHOPS.find((s) => s.kind === kind && (!s.team || s.team === u.team));
  if (!npc || (!npc.team && !atBase && dist(u, npc) > 40 && b.shopping !== npc.id)) { b.shopping = null; return false; } // outside shop: only on a trip from base (a started trip continues)
  if (dist(u, npc) > SHOP_RANGE - 1) { b.shopping = npc.id; go(g, u, npc); return true; }
  b.shopping = null; if (g.cmdBuy(u.owner, leaf, npc.id)) b.noBuyUntil = g.time + 15; // buy refused (inventory full, ...): stop walking NPC <-> prey every think
  return false;
}
// Consumables, legendary pickups, buyback.
function useStuff(g, u) {
  const use = (id, cond) => { const i = u.items.indexOf(id); if (i >= 0 && cond) useItem(g, u.owner, i, u.x, u.z); };
  use('thermal-paste-tube', u.hp < u.maxHp * 0.5 && !(u.ist?.hot > g.time));
  use('energy-drink', u.mp < u.maxMp * 0.3);
  use('recall-ticket', u.brain.home && dist(u, g.bases[u.team]) > 35 && !g.enemies(u).some((e) => !e.creep && dist(e, u) < 12));
  for (const it of g.ground || []) {
    if (!(it.legend || it.rarity) || dist(u, it) > 20 || u.items.length >= MAX_ITEMS) continue;
    if (it.pteam && it.pteam !== u.team && it.freeAt > g.time) continue; // enemy team priority window
    if (g.enemies(u).some((e) => !e.creep && dist(e, it) < 8 && e.hp > u.hp)) continue;
    if (u.order?.kind !== 'pickup') g.cmdPickup(u.owner, it.gid);
    return true;
  }
  return u.order?.kind === 'pickup';
}

// Cast order per hero so bots naturally play one combo (setup first, then cash-in).
const ORDER = { 'kachi-feudal': ['F', 'E', 'Q', 'R', 'W'], 'kachi-mage': ['F', 'W', 'R', 'Q', 'E'], 'kachi-engineer': ['F', 'W', 'Q', 'R', 'E'], 'kachi-ranger': ['F', 'R', 'Q', 'W', 'E'], 'kachi-brawler': ['F', 'Q', 'E', 'R', 'W'], 'kachi-shadow': ['F', 'E', 'Q', 'R', 'W'] };
function tryCast(g, u, t) {
  const d = dist(u, t);
  { const T = g.time; // new-hero recasts (newheroes.js)
    if (u.nhSave?.until > T && u.hp < u.nhSave.hp * 0.7 && g.cmdCast(u.owner, 'W', u.x, u.z) === null) return true;
    if (u.nhGamble?.until > T && (u.hp < u.maxHp * 0.35 || u.nhGamble.taken > 200) && d < 4 && g.cmdCast(u.owner, 'F', u.x, u.z) === null) return true;
    if (u.nhCopy?.until > T && d < 9 && g.cmdCast(u.owner, 'F', t.x, t.z, t.id) === null) return true;
    if (u.nhPhase?.until > T && u.nhPhase.lock == null && u.nhPhase.cur === 0 && d < 4 && g.cmdCast(u.owner, 'F', u.x, u.z) === null) return true; }
  if (!t.creep && !u.awakened && u.lvl >= AWAKEN_LEVEL && u.cds.D <= 0 && d < 10 && g.cmdCast(u.owner, 'D', u.x, u.z) === null) return true; // awaken for fights
  for (const s of ORDER[u.heroId] || ['F', 'R', 'Q', 'E', 'W']) {
    if (s !== 'F' && !(u.ranks?.[s] > 0)) continue;
    const ab = heroAbility(u.heroId, s, u.awakened, s === 'F' ? 0 : u.ranks[s]);
    if (!ab || u.cds[s] > 0 || u.mp < (ab.mp || 0) || (s === 'R' && u.lvl < ULT_LEVELS[0]) || (s === 'F' && u.lvl < SUPER_LEVEL)) continue;
    let ok;
    switch (ab.kind) {
      case 'blink': ok = u.hp < u.maxHp * 0.4 && d < 6; break; // escape handled by caller
      case 'shield': ok = d < 10 && u.hp < u.maxHp * 0.8; break;
      case 'counter': ok = d < 4; break;
      case 'aoe': case 'zone': ok = ab.range ? d < ab.range + ab.radius * 0.5 : d < ab.radius * 0.8; break;
      default: ok = d < (ab.range || 8) * 0.9; // dash, projectile, pull
    }
    if (['requiem', 'blackout', 'orbital', 'fortress', 'bluescreen', 'cloudsync', 'gamble', 'firewall', 'rewind', 'botnet', 'defrag', 'clones', 'rgbphase'].includes(ab.kind)) ok = d < 10;
    if (ab.kind === 'copyult') ok = d < 14;
    if (ab.kind === 'blink' && String(ab.targetType).startsWith('unit')) ok = d < (ab.range || 8) && !t.creep;
    const tt = ab.targetType, allyT = ab.kind === 'shield' || tt === 'unit-ally' || tt === 'ally-or-self';
    let tid = t.id;
    if (allyT) { const al = g.allies(u).filter(a => !a.creep && a.state !== 'dead' && dist(a, u) <= (ab.range || 8) + 1 && (tt !== 'unit-ally' || ab.kind === 'shield' || a !== u)).sort((a, b) => a.hp / a.maxHp - b.hp / b.maxHp)[0]; if (!al) ok = false; else { tid = al.id; if (ab.kind !== 'dash') ok = ok && al.hp < al.maxHp * 0.85; } }
    if ((s === 'R' || s === 'F') && t.creep) ok = false; // save ult for heroes
    if (!ok) continue;
    if (ab.kind === 'blink' && !String(tt).startsWith('unit')) { // blink away from target
      const k = 9 / (d || 1);
      g.cmdCast(u.owner, s, u.x + (u.x - t.x) * k, u.z + (u.z - t.z) * k);
    } else { const tu = g.units.get(tid) || t; if (g.cmdCast(u.owner, s, tu.x, tu.z, tid) !== null) continue; }
    return true;
  }
  return false;
}

function attack(u, t) { u.attackTarget = t.id; u.moveTo = null; u.state = 'attack'; }
function go(g, u, p) { g.cmdMove(u.owner, p.x, p.z); }
// Teleport pads: from base, walk onto the own-team pad whose destination saves >25 m of walking to t (null = just walk).
// Standing on the pad (a repeated move to its centre) channels; the pad sends the bot on.
function tpPadFor(g, u, t) {
  if ((u.tpCdUntil || 0) > g.time || dist(u, t) < 40) return null;
  let best = null, bd = dist(u, t) - 25;
  for (const p of TELEPORTS) if (p.team === u.team && p.kind === 'base' && dist(u, p) < 14) { const d = dist(u, p) + Math.hypot(p.to.x - t.x, p.to.z - t.z); if (d < bd) { bd = d; best = p; } }
  return best && { x: best.x, z: best.z };
}

export function botThink(g, u) {
  while (u.skillPts > 0 && ['R', 'Q', 'E', 'W', 'STATS'].some(s => g.cmdLevelSkill(u.owner, s) === null)); // auto-level: R > Q > E > W, else stats
  if (u.state === 'dead') { // buy back when it is cheap relative to our gold and the wait is long
    if (g.tick % 20 === 0 && u.respawn > 12 && !(u.bbReadyAt > g.time) && u.gold >= buybackCost(u, g.time) * 2 + 500) g.cmdBuyback(u.owner);
    return;
  }
  if (g.tick % 5 !== 0) return;
  const base = g.bases[u.team], atBase = dist(u, base) <= BASE_RADIUS;
  const b = u.brain ??= { home: false, camp: null };
  if (useStuff(g, u)) return;

  // Heal + shop at base (walk to the right NPC).
  if ((atBase || b.shopping) && !b.home && shop(g, u, atBase)) return; // healing first: shopping trips while 'home' flip-flopped base <-> far NPC
  if (u.hp < u.maxHp * 0.3) b.home = true;
  if (b.home) {
    if (atBase && u.hp >= u.maxHp * 0.95 && u.mp >= u.maxMp * 0.6) b.home = false;
    else {
      const chaser = g.enemies(u).find(e => !e.creep && dist(e, u) < 6);
      if (chaser) tryCast(g, u, chaser); // blink / shield to escape
      if (chaser && dist(u, base) <= BASE_RADIUS + 8) { attack(u, chaser); return; } // cornered at home: fight under the statue instead of turning back and forth at the base edge
      if (!atBase) go(g, u, base); else if (u.state !== 'attack') g.cmdStop(u.owner);
      return;
    }
  }

  // Stay out of enemy Guardian Statue range unless siege-capable: 2+ end-game items, or pushing with 2+ allies who are.
  const gd = [...g.units.values()].find(o => o.guardian && o.team !== u.team && o.state !== 'dead' && dist(o, u) <= 15);
  const eg = (h) => (h.items || []).filter(i => isEndgame(ITEMS[i?.id ?? i])).length;
  if (gd && eg(u) < 2 && g.allies(u).filter(a => !a.creep && a !== u && dist(a, u) <= 10 && eg(a) >= 1).length < 2) { go(g, u, base); return; }
  // Fight heroes nearby & assist allies (shared focus-fire for kills, prioritizing active human teammates).
  const heroes = g.enemies(u).filter(e => !e.creep);
  const mateHeroes = g.allies(u).filter(a => !a.creep && a !== u && a.state !== 'dead');
  let t = null, tAssist = false, score = Infinity;
  for (const e of heroes) {
    const d = dist(u, e);
    let alliesFocusing = 0, helpingHuman = false, urgentPeel = false;
    for (const a of mateHeroes) {
      const da = dist(a, e);
      const targeting = a.attackTarget === e.id;
      const engaged = da < 9 && (dist(a, base) > BASE_RADIUS + 4 || da < 6);
      if (targeting || engaged) {
        alliesFocusing++;
        if (!a.bot) helpingHuman = true;
        if (a.hp < a.maxHp * 0.65 && da < 8) urgentPeel = true;
      }
    }
    const maxR = (helpingHuman || urgentPeel) ? 34 : (alliesFocusing > 0 ? 26 : 16);
    if (d > maxR) continue;
    const s = (e.hp + e.shield) + d * 14
      - (helpingHuman ? 450 : 0)
      - (urgentPeel ? 300 : 0)
      - Math.min(alliesFocusing, 3) * 220
      - (e.hp < e.maxHp * 0.32 ? 280 : 0);
    if (s < score) { score = s; t = e; tAssist = helpingHuman || alliesFocusing > 0; }
  }
  if (t) {
    // Count team strength AT THE FIGHT (including allies already fighting t + converging bots, plus self).
    const alliesAtFight = 1 + mateHeroes.filter(a => dist(a, t) < 16 || (dist(a, t) < 24 && !a.brain?.home)).length;
    const foesAtFight = Math.max(1, heroes.filter(e => dist(e, t) < 13).length);
    const winning = t.hp < u.hp * 1.35 || alliesAtFight >= foesAtFight || t.hp < t.maxHp * 0.35 || (tAssist && alliesAtFight + 1 >= foesAtFight && u.hp > u.maxHp * 0.4);
    if (winning || dist(u, t) < 4) { tryCast(g, u, t); if (dist(u, t) > u.st.attackRange + 5) go(g, u, t); else attack(u, t); return; } // out of auto-attack chase range: close in first
    b.home = u.hp < u.maxHp * 0.6; b.retreatUntil = g.time + 4; go(g, u, base); return; // retreat lock: no flip-flop at the fight radius
  }

  if (b.retreatUntil > g.time) { go(g, u, base); return; } // finish the retreat before pushing / chasing prey again (was: run out, turn back, every 0.25 s)
  // Runes: the closest ally goes for a live rune (or waits at a spot in the last 10 s); contested ones are fought over above.
  const rt = runeTarget(g, u); if (rt) { if (dist(u, rt) > 0.5) go(g, u, rt); return; }
  // Legends of IT: with 2+ allies at level 10+, the team goes for the live legend (legends.js).
  const lg = g.legends?.cur?.main;
  if (lg && lg.state !== 'dead' && u.lvl >= 10 && g.allies(u).filter(a => !a.creep && a.lvl >= 10).length >= 2) {
    if (dist(u, lg) > u.st.attackRange + 2) return go(g, u, lg);
    attack(u, lg); tryCast(g, u, lg); return;
  }
  // Mid/late game: group with allies (including active non-base human teammates) and push toward enemies.
  if (g.time > GROUP_TIME && u.lvl >= 4) {
    const activeHuman = mateHeroes.find(a => !a.bot && dist(a, base) > BASE_RADIUS + 10 && dist(a, u) < 48);
    if (activeHuman) {
      if (dist(u, activeHuman) > (b.regroup ? 6 : 11)) { b.regroup = true; return go(g, u, activeHuman); }
      b.regroup = false;
    } else {
      // Lead = lowest-numbered BOT ally (never an idle human standing at base).
      const num = (x) => +String(x.id).replace(/\D/g, '') || 0;
      const mates = mateHeroes.filter(a => a.bot);
      const lead = mates.reduce((m, a) => (!m || num(a) < num(m) ? a : m), null);
      if (lead && num(lead) < num(u) && dist(u, lead) > (b.regroup ? 6 : 10)) { b.regroup = true; return go(g, u, lead); } // hysteresis 10 -> 6 m
      b.regroup = false;
    }
    const prey = heroes.reduce((m, e) => (!m || e.hp < m.hp ? e : m), null);
    if (prey) return go(g, u, prey);
  }

  // Farm: nearest camp with live creeps (prefer ones closer to own base early).
  if (u.state === 'attack' && u.attackTarget) {
    const ct = g.units.get(u.attackTarget);
    if (ct?.creep && !ct.guardian && ct.state !== 'dead') { tryCast(g, u, ct); return; }
  }
  let camp = null, cs = Infinity;
  for (const c of g.units.values()) {
    if (!c.creep || c.guardian || c.state === 'dead' || c.leashing) continue; // never farm a Guardian Statue (own one is untouchable, enemy one is a siege)
    if (CREEP_MIN_LVL[c.tier] > u.lvl) continue; // don't farm zones above our level
    const boss = c.def?.areaBoss || c.def?.miniBoss || c.def?.evolving || c.def?.boss;
    const s = (dist(u, c) + dist(c, base) * 0.5) * (c.legend ? 0.3 : boss && u.lvl >= 8 ? 0.6 : 1); // contest bosses for components; legends of IT draw the team
    if (s < cs) { cs = s; camp = c; }
  }
  if (!camp) return go(g, u, { x: g.size / 2, z: g.size / 2 });
  if (dist(u, camp) > u.st.attackRange + (camp.def?.radius || 0.8)) go(g, u, tpPadFor(g, u, camp) || camp); // creeps are passive: walk into reach, then start the fight
  else { attack(u, camp); tryCast(g, u, camp); }
}
