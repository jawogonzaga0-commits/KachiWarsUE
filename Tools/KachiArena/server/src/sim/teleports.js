// Teleport pads (shared/src/teleports.js): stand still on your team's pad for TP.channelS -> jump to its target.
// Moving off the pad, taking damage, being stunned or dying cancels. Per-player cooldown TP.cdS. After arriving the
// hero must step off the arrival pad before it can channel again (no ping-pong).
import { TELEPORTS, TP, padAt } from '@kachi/shared/src/teleports.js';

export function stepTeleport(g, u) {
  if (u.creep || u.illusion || u.guardian) return;
  if (u.state === 'dead' || u.stun > 0) { u.tp = null; return; }
  const pad = padAt(u);
  if (u.tpLock && pad?.id !== u.tpLock) u.tpLock = null;
  if (!pad || pad.id === u.tpLock || (u.tpCdUntil || 0) > g.time) { u.tp = null; return; }
  if (!u.tp || u.tp.pad !== pad.id) { u.tp = { pad: pad.id, start: g.time, hp: u.hp }; g.fx.push({ kind: 'tp-start', id: u.id, pad: pad.id, x: pad.x, z: pad.z }); return; }
  if (u.hp < u.tp.hp - 0.5) { u.tp = null; u.tpLock = pad.id; g.fx.push({ kind: 'tp-cancel', id: u.id }); return; } // hit: step off and back on to retry
  if (u.state === 'move' || u.dash) { u.tp.start = g.time; return; } // walking on the pad: channel restarts once you stand still
  u.tp.hp = Math.max(u.tp.hp, u.hp);
  if (g.time - u.tp.start < TP.channelS) return;
  const dest = TELEPORTS.find((p) => p.team === u.team && Math.hypot(p.x - pad.to.x, p.z - pad.to.z) < 0.01);
  g.fx.push({ kind: 'tp-out', id: u.id, x: u.x, z: u.z });
  Object.assign(u, { x: pad.to.x, z: pad.to.z, moveTo: null, attackTarget: null, order: null, state: 'idle' });
  u.tp = null; u.tpLock = dest?.id ?? null; u.tpCdUntil = g.time + TP.cdS;
  g.fx.push({ kind: 'tp-in', id: u.id, x: u.x, z: u.z, name: pad.name });
}
// snapshot extras for the hero (channel progress + cooldown left)
export const tpSnap = (g, u) => {
  const o = {};
  if (u.tp) o.tpCh = Math.round(Math.min(1, (g.time - u.tp.start) / TP.channelS) * 100) / 100;
  if ((u.tpCdUntil || 0) > g.time) o.tpCd = Math.ceil(u.tpCdUntil - g.time);
  return o;
};
