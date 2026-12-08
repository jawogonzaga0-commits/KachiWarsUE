// Bottom HUD console: markup, skill icons (Astra art with vector-glyph fallback), skill tooltip, status chips.
import { HEROES, RANKS, AWAKEN_LEVEL, SUPER_LEVEL, MAX_MAGIC_RESIST, STATS_PICK, MAX_APS, statsAtLevel, rankAbility, attrDerived, ATTR_RULES } from '@kachi/shared/src/heroes.js';
import { heroThumb } from '../thumbs.js';
import { assetUrl } from '../asset-url.js';

const G = { // 48x48 white glyphs per ability kind
  dash: '<path d="M8 30 L22 24 L8 18 M20 32 L38 24 L20 16" fill="none" stroke="#fff" stroke-width="4" stroke-linejoin="round" stroke-linecap="round"/>',
  skillshot: '<path d="M27 6 L13 27 H23 L19 42 L35 19 H25 Z" fill="#fff"/>',
  stance: '<path d="M24 6 L38 11 V23 C38 32 32 38 24 42 C16 38 10 32 10 23 V11 Z" fill="none" stroke="#fff" stroke-width="4"/><path d="M18 24 H30" stroke="#fff" stroke-width="4" stroke-linecap="round"/>',
  self: '<path d="M24 6 L38 11 V23 C38 32 32 38 24 42 C16 38 10 32 10 23 V11 Z" fill="#fff"/>',
  ally: '<path d="M24 6 L38 11 V23 C38 32 32 38 24 42 C16 38 10 32 10 23 V11 Z" fill="none" stroke="#fff" stroke-width="3.5"/><path d="M24 16 V32 M16 24 H32" stroke="#fff" stroke-width="4.5" stroke-linecap="round"/>',
  blink: '<path d="M24 6 L29 19 L42 24 L29 29 L24 42 L19 29 L6 24 L19 19 Z" fill="#fff"/>',
  aoe: '<circle cx="24" cy="24" r="6" fill="#fff"/><circle cx="24" cy="24" r="12" fill="none" stroke="#fff" stroke-width="3"/><circle cx="24" cy="24" r="18" fill="none" stroke="#fff" stroke-width="2" stroke-dasharray="4 4"/>',
  pull: '<path d="M30 8 V26 A8 8 0 0 1 14 26 V22" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round"/><path d="M8 24 L14 16 L20 24" fill="none" stroke="#fff" stroke-width="4" stroke-linejoin="round"/>',
  backstab: '<path d="M36 8 L18 30 L14 26 Z" fill="#fff"/><path d="M12 28 L20 36 M10 38 L15 33" stroke="#fff" stroke-width="4" stroke-linecap="round"/>',
  orbital: '<circle cx="24" cy="24" r="5" fill="#fff"/><ellipse cx="24" cy="24" rx="18" ry="7" fill="none" stroke="#fff" stroke-width="3" transform="rotate(-25 24 24)"/><path d="M24 4 V14" stroke="#fff" stroke-width="3"/>',
  fortress: '<path d="M8 40 V16 H14 V22 H20 V16 H28 V22 H34 V16 H40 V40 Z" fill="#fff"/>',
  blackout: '<circle cx="24" cy="24" r="16" fill="#fff"/><circle cx="31" cy="19" r="14" fill="#0b1530"/>',
  requiem: '<path d="M14 36 V12 L36 8 V32" fill="none" stroke="#fff" stroke-width="4"/><circle cx="11" cy="36" r="5" fill="#fff"/><circle cx="33" cy="32" r="5" fill="#fff"/>',
  awaken: '<path d="M24 4 C30 14 38 18 34 30 C32 38 16 40 14 30 C12 22 20 20 18 12 C22 14 24 18 24 22 C28 16 26 10 24 4 Z" fill="#fff"/>',
  super: '<path d="M24 4 L29 18 L44 18 L32 27 L36 42 L24 33 L12 42 L16 27 L4 18 L19 18 Z" fill="#fff"/>',
};
const STS = { stun: ['Stunned', 'aoe', 1], slow: ['Slowed', 'pull', 1], shield: ['Shield', 'self', 0], counter: ['Counter', 'stance', 0], awaken: ['Awakened', 'awaken', 0], banner: ['Boss buff', 'super', 0], dmgUp: ['Overclock', 'skillshot', 0], auraDmg: ['Damage aura', 'dash', 0], auraArmor: ['Armor aura', 'fortress', 0], auraRegen: ['Regen aura', 'ally', 0], dmgAmp: ['Dmg amp', 'skillshot', 0], armorBreak: ['Armor break', 'backstab', 1], reflect: ['Reflect', 'stance', 0], lsBurst: ['Lifesteal', 'ally', 0], root: ['Rooted', 'pull', 1], immune: ['Immune', 'self', 0], invis: ['Invisible', 'blackout', 0], hot: ['Healing', 'ally', 0], atkSpd: ['Attack speed', 'dash', 0], recall: ['Recall', 'blink', 0], spellShield: ['Spell shield', 'self', 0] };

export function glyphSvg(kind, color = '#1f3a78', uid = '') {
  const id = 'kg' + uid + Math.random().toString(36).slice(2, 7);
  return `<svg viewBox="0 0 48 48" class="kglyph"><defs><radialGradient id="${id}" cx="35%" cy="30%" r="80%"><stop offset="0" stop-color="${color}"/><stop offset=".75" stop-color="#0b1530"/></radialGradient></defs>
    <rect width="48" height="48" fill="url(#${id})"/><path d="M0 40 L48 30 V48 H0 Z" fill="#d7262e" opacity=".22"/><g opacity=".95">${G[kind] || G.aoe}</g></svg>`;
}
const slotKind = (s, ab) => s === 'D' ? 'awaken' : s === 'F' ? 'super' : ab?.kind || 'aoe';
export const skillArt = (heroId, s, evo) => assetUrl(`brand/skills/${heroId}/${s}${evo ? '_evo' : ''}.webp`);
// <img> over glyph; img hides itself if the Astra file is missing.
export function skillIconHtml(heroId, s, ab, evo) {
  return `${glyphSvg(slotKind(s, ab), HEROES[heroId]?.color)}<img class="kart" src="${skillArt(heroId, s, evo)}" alt="" onerror="this.remove()">`;
}

export function abilityInfo(me, s) {
  const h = HEROES[me.heroId]; if (!h) return null;
  if (s === 'D') return h.awaken ? { name: h.awaken.name, kind: 'awaken', mp: h.awaken.mp ?? 150, cd: h.awaken.cd, desc: `Android Kachi for ${h.awaken.duration}s (+2s per R rank): 0.8s invulnerable reveal, 1.3x size, +20% HP/armor, +25% attack speed, -40% CC, Core Pulse every 1s. ${h.awaken.desc} Unlocks at level ${AWAKEN_LEVEL}.` } : null;
  if (s === 'F') return (me.lvl || 0) >= SUPER_LEVEL ? h.super : { name: '???', kind: 'super', desc: `Secret Super Ultimate. Unlocks at level ${SUPER_LEVEL}.` };
  let ab = h.abilities?.[s]; if (!ab) return null;
  const r = me.ranks?.[s] || 0;
  if (r > 0) ab = rankAbility(ab, s, r);
  if (me.awakened && h.awaken?.skills?.[s]) ab = { ...ab, ...h.awaken.skills[s] };
  return ab;
}

export const CONSOLE_HTML = (slots, maxItems) => `
  <div id="console">
    <div class="c-map"><canvas id="minimap" width="180" height="180"></canvas></div>
    <div class="c-hero">
      <div class="c-port" onclick="dispatchEvent(new Event('ka-focus-hero'))" style="cursor:pointer" title="Focus your hero (F1 / Space)"><img id="selfport" alt="" onerror="this.style.visibility='hidden'"><b class="c-lvl">1</b><i class="c-awk" title="Awaken ready (D)"></i></div>
      <div class="vbar hp"><i></i><span class="v"></span><em class="rg"></em></div>
      <div class="vbar mp"><i></i><span class="v"></span><em class="rg"></em></div>
    </div>
    <div class="c-stats">
      <div id="sts"></div>
      <div class="c-name"><b class="hn"></b><span class="lvtxt">LEVEL 1</span></div>
      <div class="xpbar" title=""><i></i><span></span></div>
      <div class="attrs" title="Attributes (Dota 1): STR +19 HP +0.03 regen · AGI +1 armor per 7, +1% attack speed · INT +13 MP +0.04 regen · primary +1 damage. Green = bonus from items / +STATS.">${['str', 'agi', 'int'].map((a) => `<div class="at" data-a="${a}"><span>${a.toUpperCase()}</span><b>-</b><i></i></div>`).join('')}</div>
      <div class="sgrid">${STAT_KEYS.map(([k, l]) => `<div class="sc" data-k="${k}"><span>${l}</span><b>-</b></div>`).join('')}</div>
    </div>
    <div class="c-inv"><div id="items">${Array.from({ length: maxItems }, (_, i) => `<div class="islot empty"><kbd class="hk">${i + 1}</kbd></div>`).join('')}</div></div>
    <div class="c-cmd"><div id="abil">${slots.map((s) => `<div class="slot" data-s="${s}"><div class="ic"></div><div class="cd"></div><span class="t"></span><kbd>${s}</kbd><em class="mana"></em><div class="pips"></div><b class="lvup" title="Learn (Ctrl+${s})">+</b></div>`).join('')}
      <button class="stats-btn" title="+STATS: +2 STR, +2 AGI, +2 INT (Ctrl+G)"><span>+STATS</span><b>0/10</b></button><button id="stashBtn" title="Stash"><span>STASH</span><b>0/6</b></button></div></div>
  </div>
  <div id="topres"><div id="gold" class="sport"><svg viewBox="0 0 16 16"><circle cx="8" cy="8" r="6.5" fill="none" stroke="currentColor" stroke-width="2"/><path d="M8 4.5 V11.5 M5.5 8 H10.5" stroke="currentColor" stroke-width="2"/></svg><span>0</span></div><div class="clock">00:00</div></div>
  <div id="teamBar"></div>
  <div id="skillTip" class="hidden"></div>`;
export const STAT_KEYS = [['atk', 'ATK'], ['arm', 'ARM'], ['mr', 'MR'], ['spd', 'SPD'], ['as', 'AS'], ['crit', 'CRIT'], ['ls', 'LS'], ['ten', 'TEN']];
// Client-side stat estimate: base + growth + items + STATS picks (+ awaken multipliers). Hover shows the formula.
export function heroStats(me, ITEMS) {
  const base = statsAtLevel(me.heroId, me.lvl || 1); if (!base) return null;
  const add = {}, put = (k, v) => { add[k] = (add[k] || 0) + v; };
  for (const x of me.items || []) { const b = ITEMS[x?.id ?? x]?.bonus || {}; for (const [k, v] of Object.entries(b)) if (typeof v === 'number') put(k, v); }
  const n = me.ranks?.STATS || 0;
  const ab = me.atB ? { str: me.atB[0], agi: me.atB[1], int: me.atB[2] } : { str: (add.str || 0) + STATS_PICK.bonus.str * n, agi: (add.agi || 0) + STATS_PICK.bonus.agi * n, int: (add.int || 0) + STATS_PICK.bonus.int * n };
  const hd = HEROES[me.heroId]; for (const [k, v] of Object.entries(attrDerived(ab, hd?.primary))) if (k !== 'ias') put(k, v); else put('atkSpdPct', v);
  const aw = me.awakened ? HEROES[me.heroId]?.awaken?.stats || {} : {};
  const m = (k) => aw[k] || 1, f1 = (v) => (+v).toFixed(1).replace(/\.0$/, ''), pc = (v) => Math.round(v * 100) + '%';
  const atk = (base.attackDmg + (add.attackDmg || 0)) * m('attackDmg'), arm = (base.armor + (add.armor || 0)) * m('armor');
  const mr = Math.min(MAX_MAGIC_RESIST, (base.magicResist || 0) + (add.magicResist || 0)), spd = (base.speed + (add.speed || 0)) * m('speed');
  const ias = (base.ias || 0) + (add.atkSpdPct || 0), as = me.aps ?? Math.min(MAX_APS, (1 + ias) / (base.attackCd * m('attackCd')));
  void ATTR_RULES;
  return {
    _rg: { hp: (base.hpRegen || 0) + (add.hpRegen || 0), mp: (base.mpRegen || 0) + (add.mpRegen || 0) },
    _attr: { base: { str: base.str, agi: base.agi, int: base.int }, bonus: ab, primary: hd?.primary },
    atk: [Math.round(atk), `Attack damage = base ${f1(base.attackDmg)} (incl. level growth) + items/STATS ${f1(add.attackDmg || 0)}${aw.attackDmg ? ` × awaken ${aw.attackDmg}` : ''}`],
    arm: [f1(arm), `Armor = base ${f1(base.armor)} + bonus ${f1(add.armor || 0)}${aw.armor ? ` × awaken ${aw.armor}` : ''}. Reduces physical damage.`],
    mr: [pc(mr), `Magic resist = base ${pc(base.magicResist || 0)} + items ${pc(add.magicResist || 0)} (cap ${pc(MAX_MAGIC_RESIST)}). Reduces magic damage by this %.`],
    spd: [f1(spd), `Move speed = base ${f1(base.speed)} + items ${f1(add.speed || 0)}${aw.speed ? ` × awaken ${aw.speed}` : ''}`],
    as: [as.toFixed(2), `Attacks/s = (1 + IAS ${pc(me.ias ?? ias)}) / BAT ${f1(base.attackCd)}s${aw.attackCd ? ` (× ${aw.attackCd} awaken)` : ''}, cap ${MAX_APS}. IAS from level growth, items and buffs.`],
    crit: [pc(add.critChance || 0), `Crit chance from items. Crits deal ×${add.critMult || 2} damage.`],
    ls: [pc(add.lifesteal || 0), 'Lifesteal: % of attack damage healed.'],
    ten: [pc(add.tenacity || 0), 'Tenacity: shortens stuns, slows and roots by this %.'],
  };
}

export function skillTipHtml(me, s) {
  const ab = abilityInfo(me, s); if (!ab) return '';
  const r = me.ranks?.[s] || 0, max = s === 'R' ? RANKS.ultMax : s === 'D' || s === 'F' ? 0 : RANKS.basicMax;
  const combo = ab.combo ? (ab.combo.after ? `Combo: +${Math.round(ab.combo.bonus * 100)}% on a target hit by your ${ab.combo.after} within ${ab.combo.window}s`
    : ab.combo.afterSelf ? `Combo: bonus right after you cast ${ab.combo.afterSelf}` : ab.combo.vsSlowed ? 'Combo: bonus vs slowed targets' : ab.combo.needShield ? 'Combo: cast while shielded for Overclock' : '') : '';
  return `<div class="tt-head"><b>${esc(ab.name)}</b><kbd>${s}</kbd></div>
    <div class="tt-meta">${max ? `Rank ${r}/${max}` : s === 'D' ? 'Awakening' : 'Super Ultimate'}${ab.mp ? ` · <span class="mpc">${Math.round(ab.mp)} MP</span>` : ''}${ab.cd ? ` · ${(+ab.cd).toFixed(ab.cd % 1 ? 1 : 0)}s cd` : ''}${ab.evolved ? ' · <span class="evo">EVOLVED</span>' : ''}</div>
    <p>${esc(ab.evoDesc || ab.desc || '')}</p>${combo ? `<p class="combo">${esc(combo)}</p>` : ''}
    ${max && r < max ? `<small>Ctrl+${s} to learn${me.skillPts > 0 ? ` · ${me.skillPts} point${me.skillPts > 1 ? 's' : ''} available` : ''}</small>` : ''}`;
}

export function statusHtml(sts) {
  return (sts || []).filter((k) => STS[k]).map((k) => { const [n, g, bad] = STS[k];
    return `<div class="st${bad ? ' bad' : ''}" title="${n}"><svg viewBox="0 0 48 48">${G[g]}</svg><span>${n}</span></div>`; }).join('');
}

export function fitConsole() {
  const el = document.getElementById('console'); if (!el) return;
  const s = Math.max(0.6, Math.min(1.9, innerWidth / 1200, innerHeight / 790));
  document.documentElement.style.setProperty('--hs', s.toFixed(3));
}
export { heroThumb };
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
