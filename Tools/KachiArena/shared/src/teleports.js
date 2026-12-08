// Teleport pads / waygates (owner 5 Dec, FoC-like layout; docs/GAME-DESIGN.md "Map").
// Each base has one pad per major zone (base side of the fountain, toward the map). Stand on it for CHANNEL_S without moving
// or taking damage -> you appear at that zone's return pad. Standing on your team's return pad sends you home.
// Team-only: base pads and return pads work only for their team. Per-player cooldown. Symmetric: team B's pads are the point
// mirror (120-x,120-z) of team A's, except the two neutral corners, where B's return pad is A's reflected across x+z=120 so
// both teams land in the same corner at the same distance.
import { BASES, MAP_SIZE } from './constants.js';

export const TP = { channelS: 2.5, cdS: 40, padR: 1.2 };
const M = MAP_SIZE;
// destination (return-pad) spots for team A
const DEST_A = {
  exp:    { name: 'Debug Wastes (EXP)', x: 22, z: 52 },
  gold:   { name: 'Server Vault (Gold)', x: 52, z: 28 },
  centre: { name: 'Core Spring', x: 50, z: 48 },
  vault:  { name: 'Kernel Vault (final boss)', x: 30, z: 82 },
  arena:  { name: 'Boss Arena (evolving bosses)', x: 82, z: 30 },
};
const refl = (p) => ({ x: M - p.z, z: M - p.x }); // across the anti-diagonal
const pmir = (p) => ({ x: M - p.x, z: M - p.z }); // point mirror
const KEYS = Object.keys(DEST_A);
// Owner 5 Dec: pads switched OFF for now. Flip TP_ENABLED to bring them back (tests call enableTeleports()).
export const TP_ENABLED = false;
const ALL = [];
export const TELEPORTS = [];
export function enableTeleports() { if (!TELEPORTS.length) TELEPORTS.push(...ALL); }
KEYS.forEach((k, i) => {
  const a = (i / (KEYS.length - 1)) * Math.PI / 2, d = DEST_A[k];
  const base = { x: +(BASES.A.x + 7.5 * Math.cos(a)).toFixed(2), z: +(BASES.A.z + 7.5 * Math.sin(a)).toFixed(2) };
  const dB = k === 'vault' ? refl(d) : k === 'arena' ? refl(d) : pmir(d);
  ALL.push(
    { id: 'A-' + k, team: 'A', kind: 'base', dest: k, name: d.name, ...base, to: { x: d.x, z: d.z } },
    { id: 'A-' + k + '-ret', team: 'A', kind: 'return', dest: k, name: 'Home (base A)', x: d.x, z: d.z, to: { x: base.x, z: base.z } },
    { id: 'B-' + k, team: 'B', kind: 'base', dest: k, name: d.name, ...pmir(base), to: dB },
    { id: 'B-' + k + '-ret', team: 'B', kind: 'return', dest: k, name: 'Home (base B)', ...dB, to: pmir(base) },
  );
});
if (TP_ENABLED) enableTeleports();
export const padAt = (u) => TELEPORTS.find((p) => p.team === u.team && Math.hypot(p.x - u.x, p.z - u.z) <= TP.padR) || null;
