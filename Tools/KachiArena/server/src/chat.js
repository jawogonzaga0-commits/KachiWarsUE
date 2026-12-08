import { RESPAWN_BASE_S, RESPAWN_PER_LEVEL_S } from './shared.js';
// Chat box: plain text -> all/team chat; '-x' commands -> settings toggles or info lines.
const TOGGLES = { // host, lobby only
  '-r': (s) => ({ pick: s.pick === 'random' ? 'normal' : 'random' }),
  '-s': (s) => ({ pick: s.pick === 'select' ? 'normal' : 'select' }),
  '-nc': (s) => ({ noCd: !s.noCd }),
  '-rpg': (s) => ({ rpg: !s.rpg }),
};
const LABEL = { random: 'Random pick (-r)', select: 'Select-only (-s)', normal: 'Normal pick' };

export function chatCommand(room, p, m) {
  const text = String(m.text).trim().slice(0, 140);
  if (!text) return null;
  const cmd = text.toLowerCase();
  if (TOGGLES[cmd]) {
    const e = room.setSettings(p, TOGGLES[cmd](room.settings));
    if (e) return e;
    const s = room.settings;
    room.sysAll(cmd === '-nc' ? `No cooldown ${s.noCd ? 'ON' : 'OFF'}` : cmd === '-rpg' ? `High level cap (100) ${s.rpg ? 'ON' : 'OFF'}` : LABEL[s.pick] + ' ON');
    return null;
  }
  const g = room.game, u = g && p.unitId && g.units.get(p.unitId);
  if (cmd === '-1') {
    if (!u) return 'stats are shown in a match';
    room.sys(p, `Lv ${u.lvl} | K ${u.kills} / D ${u.deaths} | ${Math.floor(u.gold)} G | items ${u.items.length} | ATK ${Math.round(u.st.attackDmg)} | ARM ${u.st.armor ?? 0} | SPD ${u.st.speed}`);
    return null;
  }
  if (cmd === '-2') {
    if (!u) return 'respawn timer is shown in a match';
    room.sys(p, u.state === 'dead' ? `Respawn in ${Math.ceil(u.respawn)} s` : `Alive. Respawn time if you die now: ${Math.ceil(RESPAWN_BASE_S + RESPAWN_PER_LEVEL_S * u.lvl)} s`);
    return null;
  }
  if (cmd === '-d') return null; // client-side performance mode
  if (cmd.startsWith('-')) return 'unknown command (-r -s -nc -rpg -1 -2 -d)';
  room.chat(p, text, !!m.team && room.state === 'game');
  return null;
}
