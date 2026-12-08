// Android Kachi awakening (slot D): reveal (invulnerable) -> android form (shared buffs + Core Pulse + per-hero twist) -> exhaust.
// Data: shared/src/heroes.js ANDROID + hero.awaken.twist. Docs: docs/HEROES.md "Awakening".
import { ANDROID, androidDuration, getHero, AWAKEN_LEVEL } from '../shared.js';
import { addStatus } from './items.js';
import { startDash } from './abilities.js';
import { cc } from './status.js';
import { dist, segDist } from './vec.js';

const PULSE_AB = { slot: 'D', dmgType: 'magic', name: 'Core Pulse' };
const twistOf = (u) => getHero(u.heroId)?.awaken?.twist || {};
const r3 = (u) => (u.ranks?.R || 0) >= 3;

export function awaken(g, u) {
  const aw = getHero(u.heroId)?.awaken;
  if (!aw) return 'no awakening';
  if (u.lvl < AWAKEN_LEVEL) return 'awakening locked until level ' + AWAKEN_LEVEL;
  if (u.awakened) return 'already awakened';
  if (u.cds.D > 0) return 'on cooldown';
  const mp = aw.mp ?? ANDROID.mp;
  if (u.mp < mp) return 'not enough mana';
  u.mp -= mp;
  const dur = androidDuration(u.ranks?.R || 0);
  Object.assign(u, { awakened: true, awakenAt: g.time, awakenUntil: g.time + ANDROID.reveal + dur, revealUntil: g.time + ANDROID.reveal,
    pulseAt: g.time + ANDROID.reveal, awHits: 0, exhaustUntil: 0, moveTo: null, swing: null, state: 'cast', castTime: ANDROID.reveal, castSlot: 'D', castPhase: 'windup', castStart: g.time });
  u.cds.D = g.settings?.noCd ? 0 : aw.cd ?? ANDROID.cd;
  addStatus(g, u, 'invuln', ANDROID.reveal);
  g.recalc(u);
  g.fx.push({ kind: 'awaken', x: u.x, z: u.z, id: u.id, heroId: u.heroId, reveal: ANDROID.reveal, dur, scale: ANDROID.scale, voice: 'D' });
  return null;
}

export function endAwaken(g, u, died = false) {
  if (!u.awakened) return;
  u.awakened = false; u.revealUntil = 0;
  if (!died) { u.exhaustUntil = g.time + ANDROID.exhaust.dur; u.slowPct = Math.max(u.slowPct || 0, ANDROID.exhaust.slow); u.slowT = Math.max(u.slowT || 0, ANDROID.exhaust.dur); }
  g.recalc(u);
  g.fx.push({ kind: 'aw-end', id: u.id, x: u.x, z: u.z, heroId: u.heroId, ...(died ? { died: 1 } : { exhaust: ANDROID.exhaust.dur, voice: 'D-end' }) });
}

// Stat layer (called from recalc after items/attributes).
export function androidStats(u, st) {
  if (!u.awakened) return;
  for (const [k, m] of Object.entries(getHero(u.heroId)?.awaken?.stats || {})) st[k] = (st[k] || 0) * m;
  st.hp *= ANDROID.hpMul; st.armor = (st.armor || 0) * ANDROID.armorMul;
  st.ias = (st.ias || 0) + ANDROID.ias;
  st.tenacity = 1 - (1 - (st.tenacity || 0)) * (1 - ANDROID.tenacity);
  const tw = twistOf(u);
  if (tw.range) st.attackRange += tw.range;
}

export const pulseDmg = (u) => { const P = ANDROID.pulse; return (P.dmg + P.perLvl * u.lvl + P.intK * (u.st?.int || 0)) * ((u.ranks?.R || 0) >= 2 ? P.rank2Mul : 1); };

// Per-tick: reveal end (shockwave), Core Pulse every second, Shadow fade, expiry.
export function stepAndroid(g, u) {
  if (!u.awakened) return;
  if (u.revealUntil && g.time >= u.revealUntil) {
    u.revealUntil = 0;
    const K = ANDROID.knock;
    for (const e of g.enemies(u, true)) {
      const d = dist(u, e); if (d > K.radius || e.guardian || e.def?.boss) continue;
      const k = (d || 1);
      startDash(g, e, { x: e.x + (e.x - u.x) / k * K.dist, z: e.z + (e.z - u.z) / k * K.dist }, { style: 'knock', forced: true, speed: 18 });
    }
    g.fx.push({ kind: 'aw-reveal', id: u.id, x: u.x, z: u.z, r: K.radius, heroId: u.heroId });
  }
  if (!u.revealUntil && g.time >= u.pulseAt) {
    const P = ANDROID.pulse; u.pulseAt += P.every;
    const dmg = pulseDmg(u); let n = 0;
    for (const e of g.enemies(u, true)) {
      if (dist(u, e) > P.radius) continue;
      g.damage(u, e, dmg, PULSE_AB); n++;
      if (e.state !== 'dead') { e.slowPct = Math.max(e.slowPct || 0, P.slow); e.slowT = Math.max(e.slowT || 0, P.slowDur); }
    }
    g.fx.push({ kind: 'aw-pulse', id: u.id, x: u.x, z: u.z, r: P.radius, n, heroId: u.heroId });
  }
  const tw = twistOf(u);
  if (tw.fade && g.time - Math.max(u.lastAtkT || 0, u.lastHitT || 0, u.awakenAt + ANDROID.reveal) >= tw.fade) u.invisUntil = Math.max(u.invisUntil || 0, g.time + 0.15); // phase blades: unseen while not attacking
  if (g.time >= u.awakenUntil) endAwaken(g, u);
}

// Basic-attack twist (called after the basic hit lands).
export function androidOnBasic(g, u, t) {
  if (!u.awakened || u.revealUntil) return;
  const tw = twistOf(u), base = u.st.attackDmg, sp = (pct, type = 'physical') => ({ amt: base * pct, type });
  const hitSplash = (e, { amt, type }) => g.damageRaw(u, e, amt, type);
  u.lastHitT = g.time;
  if (tw.cleave) { // Feudal: arc cleave in front
    const R = r3(u) ? tw.r3.cleaveRadius : tw.cleave.radius;
    for (const e of g.enemies(u, true)) {
      if (e === t || dist(u, e) > R) continue;
      const a = Math.abs(angDiff(Math.atan2(e.x - u.x, e.z - u.z), u.rot));
      if (a <= tw.cleave.arc / 2) hitSplash(e, sp(tw.cleave.pct));
    }
    g.fx.push({ kind: 'aw-cleave', id: u.id, x: u.x, z: u.z, rot: u.rot, r: R });
  }
  if (tw.chain) { // Mage: chain to n more targets
    const n = r3(u) ? tw.r3.chainN : tw.chain.n; let from = t; const seen = new Set([t]);
    for (let i = 0; i < n; i++) {
      const nx = g.enemies(u).filter(e => !seen.has(e) && dist(e, from) <= tw.chain.radius).sort((a, b) => dist(a, from) - dist(b, from))[0];
      if (!nx) break; seen.add(nx);
      g.fx.push({ kind: 'aw-chain', id: u.id, x: from.x, z: from.z, x2: nx.x, z2: nx.z });
      g.damageRaw(u, nx, base * tw.chain.pct, 'magic'); from = nx;
    }
  }
  if (tw.rockets) { // Engineer: splash
    const R = r3(u) ? tw.r3.rocketRadius : tw.rockets.radius;
    for (const e of g.enemies(u, true)) if (e !== t && dist(e, t) <= R) hitSplash(e, sp(tw.rockets.pct, 'magic'));
    g.fx.push({ kind: 'aw-rocket', id: u.id, x: t.x, z: t.z, r: R });
  }
  if (tw.pierce) { // Ranger: line behind the target
    const d = dist(u, t) || 1, end = { x: t.x + (t.x - u.x) / d * tw.pierce.len, z: t.z + (t.z - u.z) / d * tw.pierce.len };
    const pct = r3(u) ? tw.r3.piercePct : tw.pierce.pct;
    for (const e of g.enemies(u, true)) if (e !== t && segDist(e, t, end) <= tw.pierce.width) hitSplash(e, sp(pct));
    g.fx.push({ kind: 'aw-pierce', id: u.id, x: t.x, z: t.z, x2: end.x, z2: end.z });
  }
  if (tw.slam && ++u.awHits % tw.slam.every === 0) { // Brawler: ground slam
    const R = r3(u) ? tw.r3.slamRadius : tw.slam.radius;
    for (const e of g.enemies(u, true)) if (dist(e, t) <= R) { if (e !== t) hitSplash(e, sp(tw.slam.pct)); cc(g, e, 'stun', tw.slam.stun); }
    g.fx.push({ kind: 'aw-slam', id: u.id, x: t.x, z: t.z, r: R });
  }
}

// Shadow: backstab crit multiplier for the basic hit itself (pre-damage).
export function androidBasicMul(g, u, t) {
  if (!u.awakened || u.revealUntil) return 1;
  const tw = twistOf(u); if (!tw.backstab) return 1;
  const behind = Math.abs(angDiff(Math.atan2(u.x - t.x, u.z - t.z), (t.rot || 0) + Math.PI)) <= tw.backstab.arc / 2;
  if (!behind) return 1;
  g.fx.push({ kind: 'aw-backstab', id: u.id, x: t.x, z: t.z });
  return r3(u) ? tw.r3.backstabMult : tw.backstab.mult;
}

function angDiff(a, b) { let d = a - b; while (d > Math.PI) d -= 2 * Math.PI; while (d < -Math.PI) d += 2 * Math.PI; return d; }
