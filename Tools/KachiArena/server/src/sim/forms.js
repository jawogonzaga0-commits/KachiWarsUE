// Generic dual-form system (owner idea B: Kachi <-> Kitsune Kachi). Any hero opts in with `forms` in shared hero data:
//   forms: { swapSlot: 'R', swapCd: 5, firstHit: { bonus: 0.5, window: 3 }, slots: ['Q','W','E'],
//            alt: { name, stats?: { mult }, abilities: { Q: {...}, W: {...}, E: {...} } } }
// - Casting swapSlot toggles u.form between 'base' and 'alt' (swap cooldown swapCd, no invulnerability, fx 'form-swap').
// - Each form keeps its OWN cooldowns per slot; both sets keep ticking while the other form is active (swap-weaving).
// - The first damaging hit (basic or skill) within firstHit.window after a swap deals +bonus (fx 'form-empowered').
// - formAbility(u, slot, base) returns the ability of the current form (alt overrides merged on the base slot).
// API is documented in docs/HEROES.md "Form-swap system".
import { getHero } from '../shared.js';

export const formsOf = (u) => getHero(u.heroId)?.forms || null;

export function initForms(u) {
  const F = formsOf(u); if (!F) return;
  u.form = 'base'; u.formCds = { base: {}, alt: {} };
  for (const s of F.slots || ['Q', 'W', 'E']) { u.formCds.base[s] = 0; u.formCds.alt[s] = 0; }
}

export function formAbility(u, slot) {
  const F = formsOf(u);
  return F && u.form === 'alt' ? F.alt.abilities?.[slot] || null : null;
}

// Returns null on success, an error string otherwise.
export function swapForm(g, u) {
  const F = formsOf(u); if (!F) return 'no forms';
  if ((u.swapReadyAt || 0) > g.time) return 'on cooldown';
  const slots = F.slots || ['Q', 'W', 'E'], cur = u.form || 'base', next = cur === 'alt' ? 'base' : 'alt';
  for (const s of slots) { u.formCds[cur][s] = u.cds[s]; u.cds[s] = u.formCds[next][s]; }
  u.form = next; u.swapReadyAt = g.time + (g.settings?.noCd ? 0 : F.swapCd ?? 5); u.cds[F.swapSlot] = g.settings?.noCd ? 0 : F.swapCd ?? 5;
  u.formEmpowerUntil = g.time + (F.firstHit?.window ?? 3);
  g.recalc(u);
  g.fx.push({ kind: 'form-swap', id: u.id, x: u.x, z: u.z, form: next, name: next === 'alt' ? F.alt.name : getHero(u.heroId).name, voice: 'swap' });
  return null;
}

// Per-tick: the inactive form's cooldowns keep running.
export function stepForms(u, dt) {
  if (!u.formCds) return;
  const other = u.form === 'alt' ? 'base' : 'alt';
  for (const s in u.formCds[other]) u.formCds[other][s] = Math.max(0, u.formCds[other][s] - dt);
}

export function formStats(u, st) {
  const F = formsOf(u);
  if (F && u.form === 'alt') for (const [k, m] of Object.entries(F.alt.stats || {})) st[k] = (st[k] || 0) * m;
}

// Damage multiplier for the empowered first hit after a swap (consumes it).
export function formHitMul(g, src) {
  if (!src || !(src.formEmpowerUntil > g.time)) return 1;
  src.formEmpowerUntil = 0;
  g.fx.push({ kind: 'form-empowered', id: src.id, x: src.x, z: src.z });
  return 1 + (formsOf(src)?.firstHit?.bonus ?? 0.5);
}
