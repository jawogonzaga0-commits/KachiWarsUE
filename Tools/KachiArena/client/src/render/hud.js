import * as THREE from 'three';
import { heroThumb } from '../thumbs.js';
import { assetUrl } from '../asset-url.js';
import { HEROES, AWAKEN_LEVEL, SUPER_LEVEL } from '@kachi/shared/src/heroes.js';
import { CONSOLE_HTML, STAT_KEYS, heroStats, skillIconHtml, abilityInfo, skillTipHtml, statusHtml, fitConsole } from './console.js';
import { XP_TABLE } from '@kachi/shared/src/xp.js';
import { TICK_RATE, MAX_LEVEL, RESPAWN_BASE_S, RESPAWN_PER_LEVEL_S } from '@kachi/shared/src/constants.js';
import { MAP } from './scene.js';
import { minimapCanvas } from './world/ground.js';
import { TELEPORTS } from '@kachi/shared/src/teleports.js';
import { ITEMS, MAX_ITEMS, SECRET_IDS, quote, directBuy, missingLeaves, sellValue } from '@kachi/shared/src/items.js';
import { SHOPS, SHOP_RANGE } from '@kachi/shared/src/shops.js';
import { ShopUI, PIN_COLORS } from './shopui.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { BASES, BASE_RADIUS } from '@kachi/shared/src/constants.js';
import { RUNE_POOL, RUNE_TYPES } from '@kachi/shared/src/runes.js';
// Rune buff chips (3f6): Astra icon /brand/runes/<type>.webp when present, else a coloured glyph; seconds left.
const RUNE_GLYPH = { haste: '>>', overclock: 'OC', double: 'x2', regen: '+', invis: '~', illusion: '||', arcane: '*', shield: 'O' };
const runeChip = (t, left) => `<div class="st rune" title="${RUNE_POOL[t].name} rune" style="--rc:${RUNE_POOL[t].color}"><img src="${assetUrl(`brand/runes/${t}.webp`)}" alt="" onerror="this.remove()"><b>${RUNE_GLYPH[t]}</b><span>${left}s</span></div>`;
const mmss = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;

// Simple PC-part icons (inline SVG, brand colours only)
const ICON = {
  'ddr5-ram': '<rect x="4" y="12" width="32" height="14" fill="#1f3a78"/><rect x="4" y="10" width="32" height="3" fill="#d7262e"/><g fill="#fff">' + [8, 14, 20, 26].map((x) => `<rect x="${x}" y="15" width="4" height="7"/>`).join('') + '</g><rect x="4" y="26" width="32" height="3" fill="#3fd6ff"/>',
  'nvme-ssd': '<rect x="3" y="15" width="34" height="10" rx="1" fill="#0d1b3d" stroke="#3fd6ff"/><rect x="8" y="17" width="10" height="6" fill="#fff"/><rect x="21" y="17" width="8" height="6" fill="#d7262e"/>',
  'rtx-gpu': '<rect x="3" y="11" width="34" height="18" rx="2" fill="#1b1f2b" stroke="#fff"/><circle cx="13" cy="20" r="6" fill="none" stroke="#d7262e" stroke-width="2"/><circle cx="27" cy="20" r="6" fill="none" stroke="#d7262e" stroke-width="2"/>',
  'liquid-cooler': '<rect x="6" y="6" width="28" height="12" fill="#1f3a78"/><circle cx="13" cy="12" r="4" fill="#3fd6ff"/><circle cx="27" cy="12" r="4" fill="#3fd6ff"/><path d="M12 18 V26 M28 18 V26" stroke="#fff" stroke-width="2"/><circle cx="20" cy="30" r="6" fill="#0d1b3d" stroke="#d7262e" stroke-width="2"/>',
  'gold-psu': '<rect x="5" y="9" width="30" height="22" fill="#0d1b3d" stroke="#fff"/><circle cx="20" cy="20" r="8" fill="none" stroke="#d7262e" stroke-width="2"/><path d="M14 20 H26 M20 14 V26" stroke="#d7262e"/>',
  'ryzen-cpu': '<rect x="9" y="9" width="22" height="22" fill="#c9ced8"/><rect x="13" y="13" width="14" height="14" fill="#d7262e"/><g stroke="#fff">' + [12, 17, 22, 27].map((v) => `<path d="M${v} 5 V9 M${v} 31 V35 M5 ${v} H9 M31 ${v} H35"/>`).join('') + '</g>',
};
Object.assign(ICON, {
  'case-fan': '<circle cx="20" cy="20" r="14" fill="#0d1b3d" stroke="#3fd6ff" stroke-width="2"/><g fill="#d7262e"><path d="M20 20 L20 8 Q27 10 20 20"/><path d="M20 20 L32 20 Q30 27 20 20"/><path d="M20 20 L20 32 Q13 30 20 20"/><path d="M20 20 L8 20 Q10 13 20 20"/></g><circle cx="20" cy="20" r="3" fill="#fff"/>',
  'm2-heatsink': '<rect x="4" y="16" width="32" height="10" fill="#1f3a78"/><g fill="#c9ced8">' + [6, 11, 16, 21, 26, 31].map((x) => `<rect x="${x}" y="8" width="3" height="9"/>`).join('') + '</g>',
  'rgb-strip': '<rect x="3" y="17" width="34" height="6" rx="3" fill="#0d1b3d"/><circle cx="8" cy="20" r="2" fill="#d7262e"/><circle cx="16" cy="20" r="2" fill="#3fd6ff"/><circle cx="24" cy="20" r="2" fill="#fff"/><circle cx="32" cy="20" r="2" fill="#d7262e"/>',
  'mech-keyboard': '<rect x="3" y="12" width="34" height="16" rx="2" fill="#1b1f2b" stroke="#fff"/><g fill="#c9ced8">' + [6, 12, 18, 24, 30].map((x) => `<rect x="${x}" y="15" width="4" height="4"/><rect x="${x}" y="21" width="4" height="4"/>`).join('') + '</g><rect x="18" y="21" width="4" height="4" fill="#d7262e"/>',
  'quantum-core': '<circle cx="20" cy="20" r="6" fill="#3fd6ff"/><ellipse cx="20" cy="20" rx="15" ry="5" fill="none" stroke="#fff"/><ellipse cx="20" cy="20" rx="5" ry="15" fill="none" stroke="#d7262e"/>',
  'golden-motherboard': '<rect x="5" y="5" width="30" height="30" fill="#1f3a78" stroke="#e6ecf5" stroke-width="2"/><rect x="12" y="12" width="10" height="10" fill="#e6ecf5"/><path d="M25 10 H31 M25 15 H31 M10 28 H30" stroke="#e6ecf5" stroke-width="2"/>',
});
const ATTR_ART = (c, t) => `<rect x="6" y="6" width="28" height="28" rx="6" fill="#0d1b3d" stroke="${c}" stroke-width="2"/><text x="20" y="25" font-size="11" font-weight="900" fill="${c}" text-anchor="middle">${t}</text>`;
Object.assign(ICON, {
  'steel-chassis': ATTR_ART('#ff3d45', 'STR'), 'tower-frame': ATTR_ART('#ff3d45', 'STR+'), 'pro-mousepad': ATTR_ART('#3fd6ff', 'AGI'), 'speed-switches': ATTR_ART('#3fd6ff', 'AGI+'),
  'cache-chip': ATTR_ART('#9fb4ff', 'INT'), 'neural-chip': ATTR_ART('#9fb4ff', 'INT+'),
  'titan-alloy': '<path d="M20 4 L34 12 V28 L20 36 L6 28 V12 Z" fill="#1f3a78" stroke="#ff3d45" stroke-width="2"/>', 'fiber-core': '<path d="M20 4 L34 12 V28 L20 36 L6 28 V12 Z" fill="#1f3a78" stroke="#3fd6ff" stroke-width="2"/>',
  'quantum-cache': '<path d="M20 4 L34 12 V28 L20 36 L6 28 V12 Z" fill="#1f3a78" stroke="#9fb4ff" stroke-width="2"/>', 'tesla-capacitor': '<rect x="12" y="6" width="16" height="28" rx="3" fill="#1b1f2b" stroke="#3fd6ff"/><path d="M22 10 L16 21 H22 L18 31" stroke="#fff" stroke-width="2" fill="none"/>',
  'quantum-core-blade': '<path d="M30 4 L12 26 L8 22 Z" fill="#fff" stroke="#ff2346"/><path d="M6 28 L14 36 M4 36 L9 31" stroke="#b06bff" stroke-width="4"/>',
  'overclocked-divine-rig': '<rect x="6" y="6" width="28" height="28" rx="4" fill="#1b1f2b" stroke="#ff2346" stroke-width="2"/><circle cx="20" cy="20" r="8" fill="none" stroke="#b06bff" stroke-width="3"/><circle cx="20" cy="20" r="3" fill="#fff"/>',
  scroll: '<path d="M9 8 H29 V30 Q29 34 25 34 H11 Q7 34 7 30 V10 Q7 8 9 8 Z" fill="#e6ecf5"/><path d="M12 15 H25 M12 20 H25 M12 25 H21" stroke="#1f3a78" stroke-width="2"/><circle cx="27" cy="29" r="5" fill="#d7262e"/>',
});
// Crafted builds reuse their first basic part's art inside a tier frame; exclusives get a red frame.
function baseArt(id) { const it = ITEMS[id]; return ICON[id] || (it?.recipeFor ? ICON.scroll : it?.parts ? baseArt(it.parts[0]) : ''); }
const ROMAN = { 2: 'II', 3: 'III', 4: 'IV', L: 'L' };
export const icon = (id) => {
  const it = ITEMS[id] || {};
  const frame = it.legendary ? '#ff2346' : it.heroOnly ? '#d7262e' : it.secret ? '#e6ecf5' : it.tier === 4 ? '#b06bff' : it.tier === 3 ? '#fff' : it.tier === 2 ? '#3fd6ff' : it.rare ? '#9fb4ff' : '';
  const art = baseArt(id) || '<rect x="8" y="8" width="24" height="24" fill="#1f3a78"/>';
  const ring = frame ? `<rect x="1" y="1" width="38" height="38" rx="4" fill="none" stroke="${frame}" stroke-width="2"/>${ROMAN[it.tier] ? `<text x="34" y="37" font-size="9" fill="${frame}" text-anchor="end" font-weight="900">${ROMAN[it.tier]}</text>` : ''}` : '';
  // Astra art (if present) over the drawn icon; tier frame stays on top. The img removes itself if the file is missing.
  const box = 'position:absolute;inset:0;width:100%;height:100%';
  const img = it.recipeFor ? 'recipe-scroll' : id;
  return `<span style="position:relative;display:block;width:100%;height:100%"><svg viewBox="0 0 40 40" style="${box}">${art}</svg><img src="${assetUrl(`brand/items/${img}.webp`)}" alt="" style="${box};object-fit:cover;border-radius:3px" onerror="this.remove()"><svg viewBox="0 0 40 40" style="${box}">${ring}</svg></span>`;
};
const BONUS = { str: 'STR', agi: 'AGI', int: 'INT', hp: 'HP', mp: 'MP', speed: 'Speed', attackDmg: 'Damage', hpRegen: 'HP regen/s', mpRegen: 'MP regen/s', armor: 'Armor', armorPen: 'Armor pen', manaBurnOnHit: 'mana burn on hit', spellShield: 's spell shield cd' };
const PCT = { cdrPct: 'Cooldown', atkSpdPct: 'Attack speed', lifesteal: 'Lifesteal', critChance: 'Crit chance', magicResist: 'Magic resist', spellVamp: 'Spell vamp', tenacity: 'Tenacity', evasion: 'Evasion', magicPen: 'Magic pen', thorns: 'Thorns', slowOnHit: 'Slow on hit', vsCreepPct: 'vs creeps', vsBossPct: 'vs bosses' };
const bonusText = (b) => Object.entries(b).map(([k, v]) => k === 'cdrPct' ? `-${Math.round(v * 100)}% Cooldown`
  : PCT[k] ? `+${Math.round(v * 100)}% ${PCT[k]}` : k === 'critMult' ? `x${v} crit dmg`
  : k === 'bash' ? `Bash ${Math.round(v.chance * 100)}% (${v.stun}s stun, +${v.dmg})` : k === 'maim' ? `Maim ${Math.round(v.chance * 100)}% (-${Math.round(v.slow * 100)}% speed ${v.dur}s)`
  : k === 'chain' ? `Chain lightning ${Math.round(v.chance * 100)}% (${v.dmg} x${v.bounces})` : k === 'cleave' ? `Cleave ${Math.round(v * 100)}% (melee)`
  : k === 'aura' ? `Aura ${v.radius}m: ${Object.entries(v).filter(([q]) => q !== 'radius').map(([q, n]) => `+${n} ${BONUS[q] || q}`).join(' ')}` : `+${v} ${BONUS[k] || k}`).join(', ');
const SLOTS = ['Q', 'W', 'E', 'R', 'D', 'F']; // D = Awakening (lvl 10), F = secret Super Ultimate (lvl 16, shows ??? until then)

// Announcer banners (docs/VOICE-LINES.md "Streak announcer", funny v2): server text -> Astra plate + headline + quip.
const ANNOUNCE = {
  'FIRST BLOOD': { plate: 'firstblood', head: 'FIRST BLOOD!', quip: 'May unang nag-RMA, bossing!' },
  'KILLING SPREE': { plate: 'streak1', head: 'SULIT SPREE!', quip: 'Tatlo na, wala pang warranty claim!' },
  'DOMINATING': { plate: 'streak1', head: 'DOMINATING!', quip: 'Parang 50% OFF, walang kalaban-laban!' },
  'MEGA KILL': { plate: 'streak1', head: 'MEGA SULIT!', quip: 'Lima na! Sale pa more!' },
  'UNSTOPPABLE': { plate: 'streak2', head: 'UNSTOPPABLE!', quip: 'Parang GPU na walang bottleneck!' },
  'WICKED SICK': { plate: 'streak2', head: 'WICKED SALE!', quip: 'Ubos na ang stocks ng kalaban!' },
  'MONSTER KILL': { plate: 'streak2', head: 'MONSTER KILL!', quip: 'Grabe, pang-Kachi Friday ang pagwalis!' },
  'GODLIKE': { plate: 'streak3', head: 'GODLIKE!', quip: 'PINAKAMALAKAS SA BUONG UNIVERSE!' },
  'BEYOND GODLIKE': { plate: 'streak3', head: 'BEYOND GODLIKE!', quip: 'Tama na, bossing, wala nang stock sa respawn!' },
  'SHUT DOWN': { plate: 'shutdown', head: 'SHUT DOWN!', quip: 'Na-OUT OF STOCK ang streak mo!' },
  'DOUBLE KILL': { plate: 'multi', head: 'DOUBLE KILL!', quip: 'Buy one, take one!' },
  'TRIPLE KILL': { plate: 'multi', head: 'TRIPLE KILL!', quip: "Bundle deal 'yan, bossing!" },
  'ULTRA KILL': { plate: 'multi-big', head: 'ULTRA KILL!', quip: 'Ultra sulit, ultra sakit!' },
  'RAMPAGE': { plate: 'multi-big', head: 'RAMPAAAGE!', quip: 'Clearance sale, LAHAT KASAMA!' },
  'LEGENDARY': { plate: 'legend', head: 'LEGENDARY' }, 'LEGENDARY DROPPED': { plate: 'legend', head: 'LEGENDARY DROPPED' },
  'STATUE DESTROYED': { plate: 'legend', head: 'STATUE DESTROYED' }, 'BOSS DROP': { plate: 'info', head: 'BOSS DROP' }, 'BUYBACK': { plate: 'info', head: 'BUYBACK' },
};
export const ANNOUNCE_PLATES = ['firstblood', 'streak1', 'streak2', 'streak3', 'shutdown', 'multi', 'multi-big', 'legend', 'info'];

export class Hud {
  constructor(root) {
    root.innerHTML = `
      <div class="bars"></div>
      <img class="hud-logo" src="${assetUrl('brand/logo_pc_worth_v2.png')}" alt="PC Worth">
      <div id="score" class="panel sport"><span class="red">TEAM RED</span><span class="n red tA">0</span><span>VS</span><span class="n navy tB">0</span><span class="navy">TEAM NAVY</span></div>
      <div id="feed"></div>
      ${CONSOLE_HTML(SLOTS, MAX_ITEMS)}
      <div id="goldPops"></div><div id="buyback" class="hidden"><button class="sport">BUYBACK <b></b></button><span></span></div>
      <div id="itemToast"></div>
      <div id="bossBanner"></div><div id="tpFlash"></div>
      <div id="allyTp" class="panel hidden" title="Root Admin: click an ally to teleport (T = base)"></div>`;
    this.bars = root.querySelector('.bars');
    this.scoreA = root.querySelector('#score .tA');
    this.feed = root.querySelector('#feed');
    this.goldEl = root.querySelector('#gold');
    this.itemSlots = [...root.querySelectorAll('.islot')];
    this.toastEl = root.querySelector('#itemToast');
    this.onBuy = null; this.gold = 0; this.lastItems = '';
    this.iconFn = icon; this.shopUI = new ShopUI(root, this);
    this.bbEl = root.querySelector('#buyback'); this.bbEl.querySelector('button').onclick = () => this.onBuyback?.();
    this.pops = root.querySelector('#goldPops');
    this.alive = new Map();
    this.scoreB = root.querySelector('#score .tB');
    this.hpBar = root.querySelector('.vbar.hp'); this.mpBar = root.querySelector('.vbar.mp');
    this.goldNum = this.goldEl.querySelector('span');
    this.port = root.querySelector('.c-port'); this.lvlEl = root.querySelector('.c-lvl'); this.hn = root.querySelector('.c-name .hn'); this.lvTxt = root.querySelector('.lvtxt'); this.xpBar = root.querySelector('.xpbar'); this.clock = root.querySelector('#topres .clock'); this.teamBar = root.querySelector('#teamBar'); this.statEls = Object.fromEntries(STAT_KEYS.map(([k]) => [k, root.querySelector('.sc[data-k=' + k + ']')])); this.deadAt = new Map();
    this.stsEl = root.querySelector('#sts'); this.tipEl = root.querySelector('#skillTip');
    this.statsBtn = root.querySelector('.stats-btn'); this.statsBtn.onclick = () => this.onLevelSkill?.('STATS');
    this.slots = Object.fromEntries(SLOTS.map((s) => [s, root.querySelector(`.slot[data-s=${s}]`)]));
    for (const s of SLOTS) {
      const sl = this.slots[s];
      sl.querySelector('.lvup').onclick = (ev) => { ev.stopPropagation(); this.onLevelSkill?.(s); };
      sl.onmouseenter = () => { this.tipSlot = s; this.tipKey = ''; };
      sl.onmouseleave = () => { this.tipSlot = null; this.tipEl.classList.add('hidden'); };
    }
    fitConsole(); addEventListener('resize', fitConsole);
    this.mini = root.querySelector('#minimap');
    this.ctx = this.mini.getContext('2d');
    this.barEls = new Map();
    this.maxCd = {};
    this.v = new THREE.Vector3();
    this.names = {};
  }
  update(units, camera, myId, score, tick) {
    if (tick != null) { const t = Math.floor(tick / TICK_RATE); this.clock.textContent = String(Math.floor(t / 60)).padStart(2, "0") + ":" + String(t % 60).padStart(2, "0"); }
    if (this.runes?.next) { // "Rune in 0:42" (next power rune); pulses in the last 10 s
      if (!this.runeEl) { this.runeEl = document.createElement('div'); this.runeEl.className = 'runeTimer'; this.clock.after(this.runeEl); }
      const left = Math.max(0, this.runes.next.power ?? 0), txt = 'Rune in ' + mmss(Math.ceil(left));
      if (this.runeEl.textContent !== txt) this.runeEl.textContent = txt; this.runeEl.classList.toggle('soon', left <= 10);
    }
    // overhead bars
    const seen = new Set();
    const placed = [];
    const order = [...units].sort((a, b) => (b.owner === myId) - (a.owner === myId) || b.z - a.z);
    for (const u of order) {
      seen.add(u.id);
      let el = this.barEls.get(u.id);
      if (!el) {
        el = document.createElement('div');
        el.className = 'ubar';
        el.innerHTML = `<span class="n"></span><div class="hp"><i></i></div><div class="mp"><i></i></div>`;
        this.bars.appendChild(el);
        this.barEls.set(u.id, el);
      }
      this.v.set(u.x, 3.4, u.z).project(camera);
      const vis = u.hp > 0 && this.v.z < 1;
      el.style.display = vis ? '' : 'none';
      if (!vis) continue;
      const sx = ((this.v.x + 1) / 2) * innerWidth;
      let sy = ((1 - this.v.y) / 2) * innerHeight;
      // stack tags that would overlap an already placed one
      let crowded = false;
      for (let guard = 0; guard < 6; guard++) {
        const hit = placed.find((q) => Math.abs(q.x - sx) < 58 && Math.abs(q.y - sy) < 24);
        if (!hit) break;
        sy = hit.y - 24; crowded = true;
      }
      placed.push({ x: sx, y: sy });
      el.style.left = sx + 'px';
      el.style.top = sy + 'px';
      el.style.opacity = crowded && u.owner !== myId ? '0.6' : '1';
      const cd = CREEPS[u.heroId];
      const hDef = HEROES[u.heroId];
      const rawOwner = (this.names[u.owner] || '').trim();
      const heroLabel = hDef?.name || '';
      const combinedHeroName = rawOwner && heroLabel && rawOwner.replace(/\s+/g, '').toLowerCase() !== heroLabel.replace(/\s+/g, '').toLowerCase() && !/^bot\b/i.test(rawOwner)
        ? `${rawOwner} (${heroLabel})`
        : (rawOwner || heroLabel);
      el.querySelector('.n').textContent = cd ? cd.name + (u.stack ? ` ★${u.stack}` : '') : `${u.title ? '[' + u.title + '] ' : ''}${combinedHeroName} ${u.lvl ? 'Lv' + u.lvl : ''}${u.streak ? ` · ${u.streak} STREAK` : ''}`;
      el.classList.toggle('streak', !!u.streak);
      el.classList.toggle('boss', !!cd && (cd.size === 'boss' || !!cd.evolving || !!cd.areaBoss || !!cd.boss));
      const hp = el.querySelector('.hp i');
      hp.style.width = pct(u.hp, u.maxHp);
      const rel = cd && !(u.team === 'A' || u.team === 'B') ? 'neutral' : u.owner === myId ? 'self' : u.team === this.me?.team ? 'ally' : 'enemy'; // colours relative to me, not team A/B
      hp.style.background = { self: '#3fe6ff', ally: '#2ec4b6', enemy: '#e0283c', neutral: '#9a8ab8' }[rel];
      el.querySelector('.n').style.color = rel === 'enemy' ? '#ff5a6a' : '#ffffff';
      el.querySelector('.mp').style.display = u.maxMp ? '' : 'none';
      el.querySelector('.mp i').style.width = pct(u.mp, u.maxMp);
    }
    for (const [id, el] of this.barEls) if (!seen.has(id)) { el.remove(); this.barEls.delete(id); }

    // kill feed: detect alive -> dead transitions
    for (const u of units) {
      const was = this.alive.get(u.id), now = u.hp > 0;
      if (was && !now && u.owner != null) this.pushFeed(u);
      this.alive.set(u.id, now);
    }
    // own hero bars + cooldowns
    const me = units.find((u) => u.owner === myId);
    if (me) {
      if (this.portHero !== me.heroId) { this.portHero = me.heroId; const p = document.getElementById('selfport'); if (p) { p.style.visibility = ''; p.src = heroThumb(me.heroId); } this.iconKey = {}; }
      const st = HEROES[me.heroId]?.stats || {};
      const bar = (el, v, m, rg) => { el.querySelector('i').style.width = pct(v, m); el.querySelector('.v').textContent = `${Math.round(v)} / ${Math.round(m)}`; el.querySelector('.rg').textContent = rg ? '+' + rg.toFixed(1) : ''; };
      void st; const rg = heroStats(me, ITEMS)?._rg || {}; bar(this.hpBar, me.hp, me.maxHp, rg.hp); bar(this.mpBar, me.mp, me.maxMp, rg.mp);
      this.lvlEl.textContent = me.lvl || 1;
      this.updateStats(me);
      this.port.classList.toggle('awk', !!me.awakened);
      this.port.classList.toggle('awk-ready', !me.awakened && (me.lvl || 0) >= AWAKEN_LEVEL && !(me.cds?.D > 0));
      this.port.classList.toggle('dead', me.hp <= 0);
      const stsKey = (me.sts || []).join(',') + JSON.stringify(me.rn || 0); if (stsKey !== this.stsKey) { this.stsKey = stsKey; this.stsEl.innerHTML = statusHtml(me.sts) + Object.entries(me.rn || {}).map(([t, l]) => runeChip(t, l)).join(''); }
      this.gold = Math.floor(me.gold || 0);
      this.goldNum.textContent = this.gold.toLocaleString();
      const items = me.items || [];
      const ch = me.charges || {};
      const key = items.join(',') + JSON.stringify(ch);
      if (key !== this.lastItems) {
        this.lastItems = key;
        this.itemSlots.forEach((el, i) => { const id = items[i]?.id ?? items[i]; el.innerHTML = (id ? icon(id) + (ch[id] ? `<b class="chg">${ch[id]}</b>` : '') : '') + `<kbd class="hk">${i + 1}</kbd>`; el.classList.toggle('empty', !id); el.title = id ? ITEMS[id]?.name || id : ''; });
      }
      void BASES; void BASE_RADIUS;
      this.me = me;
      this.nearShop = SHOPS.filter((s) => (!s.team || s.team === me.team) && Math.hypot(s.x - me.x, s.z - me.z) <= SHOP_RANGE).sort((a, b) => Math.hypot(a.x - me.x, a.z - me.z) - Math.hypot(b.x - me.x, b.z - me.z))[0] || null;
      if (this.pendingShop && me.hp > 0 && Math.hypot(this.pendingShop.x - me.x, this.pendingShop.z - me.z) <= SHOP_RANGE) { this.shopUI.openFor(this.pendingShop); this.pendingShop = null; } // walked up to the clicked NPC
      if (this.shopUI.open && this.shopUI.shop && (me.hp <= 0 || Math.hypot(this.shopUI.shop.x - me.x, this.shopUI.shop.z - me.z) > SHOP_RANGE + 0.5)) { this.shopUI.close(); this.pendingShop = null; } // walked out of range: close; reopens only on a new NPC click
      this.shopUI.update(me);
      this.neededKinds = this.shopUI.pins.length ? this.shopUI.neededKinds(items) : null;
      if (this.shopWorld) this.shopWorld.markNeeded?.(this.neededKinds, me.team);
      // buyback while dead
      const dead = me.hp <= 0 && me.bb != null; this.bbEl.classList.toggle('hidden', !dead);
      this.stashBtn ||= document.getElementById('stashBtn');
      if (this.stashBtn) { const st = me.stash || []; this.stashBtn.querySelector('b').textContent = `${st.length}/6`; this.stashBtn.title = st.length ? 'Stash (moves to your bag at base): ' + st.map((x) => ITEMS[x]?.name || x).join(', ') : 'Stash: items bought with a full bag at base wait here (6 slots)'; }
      if (dead) { this.bbEl.querySelector('b').textContent = me.bb + ' G'; const btn = this.bbEl.querySelector('button'); btn.disabled = !!me.bbCd || this.gold < me.bb; this.bbEl.querySelector('span').textContent = me.bbCd ? `ready in ${me.bbCd}s` : `respawn in ${me.rs ?? '?'}s`; }
      this.statsBtn.classList.toggle('hidden', !me.ranks);
      if (me.ranks) { // '+STATS' attribute bonus (Ctrl+G)
        const n = me.ranks.STATS || 0; this.statsBtn.querySelector('b').textContent = `${n}/10`; this.statsBtn.classList.toggle('can', me.skillPts > 0 && n < 10);
      }
      for (const s of SLOTS) {
        const cd = (me.cds && me.cds[s]) || 0;
        if (cd > (this.maxCd[s] || 0)) this.maxCd[s] = cd;
        if (cd <= 0) this.maxCd[s] = 0;
        const slot = this.slots[s], ab = abilityInfo(me, s);
        const evo = !!me.evolved?.[s], lockF = s === 'F' && (me.lvl || 0) < SUPER_LEVEL, lockD = s === 'D' && (me.lvl || 0) < AWAKEN_LEVEL;
        const ik = me.heroId + evo + lockF;
        if (this.iconKey?.[s] !== ik) { (this.iconKey ||= {})[s] = ik; slot.querySelector('.ic').innerHTML = lockF ? '<span class="q">???</span>' : skillIconHtml(me.heroId, s, ab, evo); }
        slot.querySelector('.mana').textContent = ab?.mp && !lockF ? Math.round(ab.mp) : '';
        slot.classList.toggle('nomana', !!ab?.mp && me.mp < ab.mp);
        let canLearn = false;
        if (me.ranks && s in me.ranks) { // skill points: rank pips, '+' badge, evolved border
          const r = me.ranks[s] || 0, maxR = s === 'R' ? 3 : 4, need = s === 'R' ? [6, 12, 18][r] : 2 * r + 1;
          canLearn = me.skillPts > 0 && r < maxR && (me.lvl || 1) >= need;
          const pk = r + '/' + maxR; const pips = slot.querySelector('.pips');
          if (pips.dataset.k !== pk) { pips.dataset.k = pk; pips.innerHTML = Array.from({ length: maxR }, (_, i) => `<i class="${i < r ? 'on' : ''}"></i>`).join(''); }
          slot.classList.toggle('unlearned', r === 0);
        }
        slot.classList.toggle('learn', canLearn);
        slot.classList.toggle('evolved', evo);
        slot.classList.toggle('locked', lockF || lockD);
        slot.querySelector('.cd').style.setProperty('--p', cd > 0 ? (cd / this.maxCd[s]) * 100 + '%' : '0%');
        slot.classList.toggle('oncd', cd > 0);
        slot.querySelector('.t').textContent = cd > 0 ? (cd > 10 ? Math.ceil(cd) : cd.toFixed(1)) : '';
      }
      if (this.tipSlot) { // skill tooltip (rebuilt only when its content changes)
        const html = skillTipHtml(me, this.tipSlot);
        if (html !== this.tipKey) { this.tipKey = html; this.tipEl.innerHTML = html; }
        const r = this.slots[this.tipSlot].getBoundingClientRect(), tw = this.tipEl.offsetWidth || 280;
        this.tipEl.style.left = Math.max(8, Math.min(innerWidth - tw - 8, r.left + r.width / 2 - tw / 2)) + 'px';
        this.tipEl.style.bottom = (innerHeight - r.top + 14) + 'px';
        this.tipEl.classList.toggle('hidden', !html);
      }
    }
    this.updateAllyTp(units, me);
    this.updateTeamBar(units, me, myId);
    if (score) { this.scoreA.textContent = score.A ?? 0; this.scoreB.textContent = score.B ?? 0; }
    this.ownerOf = (id) => units.find((u) => u.id === id)?.owner;
    this.drawMinimap(units, myId, camera);
  }
  updateStats(me) {
    const lvl = me.lvl || 1, h = HEROES[me.heroId];
    if (this.lastLvl && lvl > this.lastLvl) for (const el of [this.port, this.xpBar]) { el.classList.remove('lvflash'); void el.offsetWidth; el.classList.add('lvflash'); }
    this.lastLvl = lvl;
    const myOwner = (this.names[me.owner] || '').trim();
    const myHeroName = h?.name || '';
    this.hn.textContent = myOwner && myHeroName && myOwner.replace(/\s+/g, '').toLowerCase() !== myHeroName.replace(/\s+/g, '').toLowerCase()
      ? `${myOwner} (${myHeroName})`
      : (myHeroName || myOwner);
    this.lvTxt.textContent = 'LEVEL ' + lvl;
    const lo = XP_TABLE[lvl] || 0, hi = XP_TABLE[lvl + 1], max = lvl >= MAX_LEVEL || hi == null;
    const has = typeof me.xp === 'number', f = max ? 1 : has ? Math.max(0, Math.min(1, (me.xp - lo) / (hi - lo))) : 0;
    this.xpBar.querySelector('i').style.width = f * 100 + '%';
    this.xpBar.querySelector('span').textContent = max ? 'MAX LEVEL' : has ? `XP ${Math.round(me.xp - lo)} / ${hi - lo}` : `XP 0 / ${hi - lo}`;
    this.xpBar.title = max ? 'Max level' : (has ? `Total XP ${Math.round(me.xp)} · ` : '') + `level ${lvl + 1} at ${hi} XP`;
    const st = heroStats(me, ITEMS); if (!st) return;
    const A = st._attr; // STR / AGI / INT: base (white) + bonus (green), primary highlighted
    if (A) for (const a of ['str', 'agi', 'int']) {
      const el = (this.attrEls ||= Object.fromEntries(['str', 'agi', 'int'].map((x) => [x, this.bars.parentElement.querySelector(`.at[data-a=${x}]`)])))[a]; if (!el) continue;
      const bv = Math.round(A.base[a] || 0), bo = Math.round(A.bonus[a] || 0);
      el.querySelector('b').textContent = bv; el.querySelector('i').textContent = bo ? '+' + bo : ''; el.classList.toggle('prim', A.primary === a);
    }
    for (const [k] of STAT_KEYS) { const el = this.statEls[k], [v, tip] = st[k], b = el.lastChild; if (b.textContent !== String(v)) b.textContent = v; el.title = tip; }
  }
  updateTeamBar(units, me, myId) {
    if (!me) return;
    const mates = units.filter((u) => !CREEPS[u.heroId] && u.team === me.team && u.owner != null);
    const now = performance.now();
    for (const u of mates) { if (u.hp > 0) this.deadAt.delete(u.id); else if (!this.deadAt.has(u.id)) this.deadAt.set(u.id, now + (RESPAWN_BASE_S + RESPAWN_PER_LEVEL_S * (u.lvl || 1)) * 1000); }
    const key = mates.map((u) => u.id).join(',');
    if (key !== this.teamKey) { this.teamKey = key; this.teamBar.innerHTML = mates.map((u) => `<div class="tm${u.owner === myId ? ' me' : ''}" data-id="${esc(u.id)}" title="${esc(this.names[u.owner] || 'Bot')}"><img src="${heroThumb(u.heroId)}" alt="" onerror="this.style.visibility='hidden'"><b class="lv"></b><span class="rs"></span><i class="hpb"><i></i></i></div>`).join(''); }
    const els = this.teamBar.children;
    mates.forEach((u, i) => { const el = els[i]; if (!el) return;
      el.querySelector('.lv').textContent = u.lvl || 1; el.querySelector('.hpb i').style.width = pct(u.hp, u.maxHp);
      const dead = u.hp <= 0; el.classList.toggle('dead', dead);
      el.querySelector('.rs').textContent = dead ? Math.max(0, Math.ceil((this.deadAt.get(u.id) - now) / 1000)) : ''; });
  }
  drawMinimap(units, myId, camera) {
    const c = this.ctx, W = this.mini.width, k = W / MAP;
    if (minimapCanvas) c.drawImage(minimapCanvas, 0, 0, W, W); else { c.fillStyle = '#0d1b3d'; c.fillRect(0, 0, W, W); }
    c.fillStyle = '#d7262e66'; c.beginPath(); c.arc(10 * k, 10 * k, 9 * k, 0, 7); c.fill();
    c.fillStyle = '#2f5bd666'; c.beginPath(); c.arc((MAP - 10) * k, (MAP - 10) * k, 9 * k, 0, 7); c.fill();
    for (const u of units) {
      if (u.hp <= 0) continue;
      const myTeam = units.find((x) => x.owner === myId)?.team;
      c.fillStyle = u.owner === myId ? '#dffcff' : CREEPS[u.heroId] && u.team !== 'A' && u.team !== 'B' ? '#9a8ab8' : u.team === myTeam ? '#3fd6ff' : '#ff3d45';
      c.beginPath(); c.arc(u.x * k, u.z * k, u.owner === myId ? 4 : 3, 0, 7); c.fill();
    }
    for (const p of TELEPORTS) if (p.team === this.me?.team) { c.strokeStyle = '#9fefff'; c.lineWidth = 1.5; c.beginPath(); c.arc(p.x * k, p.z * k, 3, 0, 7); c.stroke(); } // own teleport pads
    for (const s of SHOPS) { // shop icons (+ cyan ring = sells something your pinned goal needs)
      const nk = this.neededKinds?.get(s.kind); if (nk && (!s.team || s.team === this.me?.team)) [...nk].forEach((si, n) => { c.strokeStyle = PIN_COLORS[si]; c.lineWidth = 2; c.beginPath(); c.arc(s.x * k, s.z * k, 6 + n * 3, 0, 7); c.stroke(); });
      c.fillStyle = s.team === 'A' ? '#d7262e' : s.team === 'B' ? '#2f5bd6' : '#8a4dff'; c.strokeStyle = '#fff'; c.lineWidth = 1;
      c.fillRect(s.x * k - 3, s.z * k - 3, 6, 6); c.strokeRect(s.x * k - 3, s.z * k - 3, 6, 6);
    }
    if (this.ping && performance.now() < this.ping.until) { const r = 4 + ((performance.now() / 120) % 8); c.strokeStyle = '#ffffff'; c.lineWidth = 2; c.beginPath(); c.arc(this.ping.x * k, this.ping.z * k, r, 0, 7); c.stroke(); }
    const now = performance.now() / 1000;
    for (const it of this.ground || []) { // dropped items; legendary = pulsing beacon
      if (it.legend) { const r = 4 + 3 * (0.5 + 0.5 * Math.sin(now * 6)); c.strokeStyle = '#ff2346'; c.lineWidth = 2; c.beginPath(); c.arc(it.x * k, it.z * k, r, 0, 7); c.stroke(); c.fillStyle = '#b06bff'; c.beginPath(); c.arc(it.x * k, it.z * k, 2.5, 0, 7); c.fill(); }
      else { c.fillStyle = it.rarity === 'epic' ? '#b06bff' : it.rarity === 'legendary' ? '#ff2346' : '#3fd6ff'; const r = it.rarity ? 2.5 : 1.5; c.fillRect(it.x * k - r, it.z * k - r, 2 * r, 2 * r); }
    }
    for (const r of this.runes?.active || []) { // runes: violet "?" / teal bounty diamond
      c.fillStyle = r.type === 'bounty' ? '#3fffb0' : '#b38cff'; c.strokeStyle = '#fff'; c.lineWidth = 1;
      c.beginPath(); c.moveTo(r.x * k, r.z * k - 4); c.lineTo(r.x * k + 4, r.z * k); c.lineTo(r.x * k, r.z * k + 4); c.lineTo(r.x * k - 4, r.z * k); c.closePath(); c.fill(); c.stroke();
    }
    if (this.runePing && performance.now() < this.runePing.until) { const r = 4 + ((performance.now() / 90) % 10); c.strokeStyle = this.runePing.col; c.lineWidth = 2; c.beginPath(); c.arc(this.runePing.x * k, this.runePing.z * k, r, 0, 7); c.stroke(); }
    // camera view marker
    c.strokeStyle = '#ffffff88';
    const t = camera.userData.target;
    if (t) c.strokeRect(t.x * k - 15, t.z * k - 10, 30, 20);
  }
  // Shops open only from an NPC: in range -> open now; else walk there and open on arrival (controls.js sends the move).
  openShop(s) { if (!s) return; const me = this.me; if (me && Math.hypot(s.x - me.x, s.z - me.z) <= SHOP_RANGE) this.shopUI.openFor(s); else { this.pendingShop = s; this.shopUI.showHint(`Walking to ${s.npc}…`); } }
  // B: nearest vendor in range, else a hint + minimap ping on the nearest own/neutral vendor.
  openNearest() {
    if (this.shopUI.open) return this.shopUI.close();
    if (this.nearShop) return this.shopUI.openFor(this.nearShop);
    const me = this.me; if (!me) return;
    const n = SHOPS.filter((s) => !s.team || s.team === me.team).sort((a, b) => Math.hypot(a.x - me.x, a.z - me.z) - Math.hypot(b.x - me.x, b.z - me.z))[0];
    this.ping = { x: n.x, z: n.z, until: performance.now() + 3000 };
    this.shopUI.showHint(`Walk to a vendor — nearest: ${n.npc} (${n.name})`);
  }
  toast(id, title) { const el = document.createElement('div'); el.className = 'itoast'; el.innerHTML = `<i>${icon(id)}</i><div><b>${esc(title)}</b><br>${esc(ITEMS[id]?.name || id)}</div>`; this.toastEl.appendChild(el); setTimeout(() => el.remove(), 3500); }
  // Toasts for my crafts, drops and secret discoveries (called with every snapshot fx).
  onItemFx(f, myId) {
    if (f.kind === 'gold' && f.owner === myId) return this.goldPop(f);
    if (f.owner !== myId || !['craft', 'secret', 'drop', 'sell', 'pickup'].includes(f.kind)) return;
    if (f.kind === 'sell' || f.kind === 'pickup') { const el = document.createElement('div'); el.className = 'itoast'; el.innerHTML = `<i>${icon(f.item)}</i><div><b>${f.kind === 'sell' ? 'SOLD +' + f.gold + ' G' : 'PICKED UP'}</b><br>${esc(ITEMS[f.item]?.name || f.item)}</div>`; this.toastEl.appendChild(el); setTimeout(() => el.remove(), 2500); return; }
    const el = document.createElement('div');
    el.className = 'itoast' + (f.kind === 'secret' ? ' secret' : '');
    el.innerHTML = `<i>${icon(f.item)}</i><div>${f.kind === 'secret' ? '<b>SECRET DISCOVERED!</b>' : f.kind === 'drop' ? '<b>BOSS DROP</b>' : '<b>BUILD COMPLETE</b>'}<br>${esc(f.name)}${f.sold ? ' (bag full: sold)' : ''}</div>`;
    this.toastEl.appendChild(el);
    setTimeout(() => el.remove(), f.kind === 'secret' ? 6000 : 3500);
  }
  // Boss / milestone / teleport banners (called with every snapshot fx).
  onWorldFx(f, me) {
    const root = this.bars.parentElement;
    // Announcement stack (owner 5 Dec): newest card slides in on top, older ones shift down + shrink, max 3, each fades after a few s.
    // Owner 5 Dec v2: one card at a time near the top (never mid-screen); queued cards follow with a smooth fade.
    const stackCard = (el, ms) => {
      const q = (this.cardQ ??= []); if (el.classList.contains('combo-pop')) for (let i = q.length - 1; i >= 0; i--) if (q[i][0].classList.contains('combo-pop')) q.splice(i, 1); // only the newest combo count waits (stale "x9" pops repeated for 10+ s)
      q.push([el, ms]); if (q.length > 6) q.splice(0, q.length - 6);
      const next = () => {
        if (this.cardBusy || !q.length) return; const [c, t] = q.shift(); this.cardBusy = true;
        const box = root.querySelector('#bossBanner'); box.appendChild(c);
        const dur = q.length > 2 ? Math.min(t, 1600) : t; // backlog -> shorter
        setTimeout(() => c.classList.add('out'), Math.max(500, dur - 450));
        setTimeout(() => { c.remove(); this.cardBusy = false; next(); }, dur);
      };
      next();
    };
    const banner = (html, cls, ms = 3500, plate = 'info') => { // Astra plate (fx/astra/banners) behind live text; entrance + exit animation
      const el = document.createElement('div'); el.className = 'bbanner plate ' + cls; el.innerHTML = html;
      el.style.backgroundImage = `url(${assetUrl(`fx/astra/banners/plate-${plate}.webp`)})`;
      stackCard(el, ms);
    };
    const mine = me && f.team === me.team, team = f.team === 'A' ? 'TEAM RED' : 'TEAM NAVY';
    if (f.kind === 'rune-spawn') { this.runePing = { x: f.x, z: f.z, col: f.type === 'bounty' ? '#3fffb0' : '#b38cff', until: performance.now() + 3500 }; return; }
    if (f.kind === 'rune-pick') { // slot-machine flash for my pickup; short toast for others
      const who = me && f.id === me.id, name = f.type === 'bounty' ? `BOUNTY +${f.gold} G` : (RUNE_POOL[f.type]?.name || f.type).toUpperCase();
      if (who && f.type !== 'bounty') {
        const el = document.createElement('div'); el.className = 'bbanner ally runeSlot'; el.innerHTML = '<small>RUNE</small><span>?</span>';
        root.querySelector('#bossBanner').appendChild(el); const sp = el.querySelector('span'); let n = 0;
        const iv = setInterval(() => { const t = RUNE_TYPES[n++ % RUNE_TYPES.length]; sp.textContent = RUNE_POOL[t].name.toUpperCase(); sp.style.color = RUNE_POOL[t].color; if (n > 14) { clearInterval(iv); sp.textContent = name + '!'; sp.style.color = RUNE_POOL[f.type]?.color || '#fff'; el.classList.add('landed'); } }, 60);
        setTimeout(() => { clearInterval(iv); el.remove(); }, 3200);
      } else if (who || mine) { const t = document.createElement('div'); t.className = 'itoast'; t.innerHTML = `<b>${esc(name)}${f.type === 'bounty' ? '' : ' RUNE'}</b>${who ? '' : '&nbsp;picked by an ally'}`; this.toastEl.appendChild(t); setTimeout(() => t.remove(), 2500); }
      return;
    }
    if (f.kind === 'announce' && f.ping) { // Legends of IT spawn: global banner + minimap ping (render/legends.js)
      this.ping = { x: f.x, z: f.z, until: performance.now() + 6000 };
      return banner(`<small>LEGENDS OF IT</small>${esc(f.sub || '')}`, 'evolve legend', 5000, 'legend');
    }
    if (f.kind === 'legend-leave') return banner(`<small>LEGENDS OF IT</small>${esc(f.name)} left the arena`, 'evolve', 3500, 'legend');
    if (f.kind === 'announce') { // announcer banners (Dota 1 streak / multi-kill / first blood / shutdown / legendary). Voice later.
      const who = f.id && this.names[this.ownerOf?.(f.id)] || HEROES[f.by]?.name || team;
      if (f.quiet && !(me && f.id === me.id)) return;
      const a = ANNOUNCE[f.text] || { plate: f.legend ? 'legend' : 'info', head: f.text };
      return banner(`<small>${esc(who)}${f.sub ? ' · ' + esc(f.sub) : ''}</small>${esc(a.head)}${a.quip ? `<i class="quip">${esc(a.quip)}</i>` : ''}`, (mine ? 'ally' : 'enemy') + (f.legend ? ' legend' : '') + ' p-' + a.plate, f.legend ? 5000 : 3400, a.plate);
    }
    if (f.kind === 'skillup' && f.evolved && me && f.id === me.id) banner(`<small>SKILL EVOLVED</small>${esc(f.name)}`, 'ally', 4500);
    else if (f.kind === 'combo' && me && (f.by === me.id || f.id === me.id)) { // combo name pop + counter
      const el = document.createElement('div'); el.className = 'bbanner combo-pop'; el.textContent = `${f.name || "COMBO"}!${f.step > 1 ? ' x' + f.step : ''}`;
      stackCard(el, 1800);
    }
    else if (f.kind === 'super-unlock') banner(`<small>${me && f.id === me.id ? 'SECRET SUPER ULTIMATE UNLOCKED · press F' : team + ' · MAX LEVEL'}</small>${esc(f.name || '???')}`, mine ? 'ally' : 'enemy', 6000);
    else     if (f.kind === 'boss-evolve') banner(`<small>NEW BOSS</small>${esc(f.name)}${f.stack ? ` <em>★${f.stack}</em>` : ''}`, 'evolve', 4000);
    else if (f.kind === 'boss-kill') {
      banner(`<small>${team}</small>slew the ${esc(f.name)}!`, mine ? 'ally' : 'enemy');
      const gold = Object.values(CREEPS).find((c) => c.name === f.name)?.teamReward?.gold;
      if (mine && f.legend) { const t = document.createElement('div'); t.className = 'itoast gold'; t.innerHTML = `<b>+${f.gold} G · +${f.xp} XP</b>&nbsp;legend bounty · component dropped`; this.toastEl.appendChild(t); setTimeout(() => t.remove(), 4500); }
      if (mine && gold) { const t = document.createElement('div'); t.className = 'itoast gold'; t.innerHTML = `<b>+${gold} G</b>&nbsp;team bounty · +damage buff`; this.toastEl.appendChild(t); setTimeout(() => t.remove(), 4000); }
    } else if (f.kind === 'milestone') banner(`<small>${team} · 8 BOSSES</small>${esc(f.title || 'ROOT ADMIN')} unlocked${mine ? '<br><i>T = teleport to base · click an ally portrait</i>' : ''}`, mine ? 'ally' : 'enemy', 5500);
    else if (f.kind === 'teleport' && me && f.id === me.id) { const fl = root.querySelector('#tpFlash'); fl.classList.remove('on'); void fl.offsetWidth; fl.classList.add('on'); }
  }
  // Ally portraits for Root Admin teleport.
  updateAllyTp(units, me) {
    const box = this.bars.parentElement.querySelector('#allyTp');
    const on = !!me?.title;
    box.classList.toggle('hidden', !on);
    if (!on) return;
    const allies = units.filter((u) => !CREEPS[u.heroId] && u.team === me.team && u.id !== me.id);
    const key = allies.map((a) => a.id + (a.hp > 0 ? '' : 'x')).join(',');
    if (key === this.allyKey) return;
    this.allyKey = key;
    box.innerHTML = '<b>TP</b>' + allies.map((a) => `<button data-tp="${esc(a.id)}" class="${a.hp > 0 ? '' : 'dead'}" title="Teleport to ${esc(this.names[a.owner] || a.heroId)}"><img src="${heroThumb(a.heroId)}" alt="" onerror="this.style.visibility='hidden'"></button>`).join('');
    box.onclick = (e) => { const id = e.target.closest('[data-tp]')?.dataset.tp; if (id && this.onTeleport) this.onTeleport('ally', isNaN(+id) ? id : +id); };
  }
  // "+gold" popup over my hero (cyan; red for losses). No yellow/gold colours (brand rule).
  goldPop(f) {
    const el = document.createElement('div'); el.className = 'gpop' + (f.amt < 0 ? ' loss' : '');
    el.textContent = `${f.amt > 0 ? '+' : ''}${f.amt} G${f.why && f.why !== 'creep' ? ' ' + f.why : ''}`;
    this.pops.appendChild(el); setTimeout(() => el.remove(), 1400);
    while (this.pops.children.length > 6) this.pops.firstChild.remove();
  }
  toggleShop(force) { if (force === false || this.shopUI.open) this.shopUI.close(); else this.openNearest(); }
  pushFeed(u) {
    const team = u.team === 'A' ? 'TEAM NAVY' : 'TEAM RED', allyKill = this.me && u.team !== this.me.team; // victim is an enemy -> our kill (cyan)
    const el = document.createElement('div'); el.className = allyKill ? 'fk-ally' : 'fk-enemy';
    el.innerHTML = `<span class="sport" style="color:${allyKill ? '#3fd6ff' : '#ff3d45'}">${allyKill ? 'ALLIES' : 'ENEMIES'} · ${team}</span> took down <img class="fthumb" src="${heroThumb(u.heroId)}" alt="" onerror="this.remove()"><b>${esc(this.names[u.owner] || 'a hero')}</b>`;
    this.feed.prepend(el);
    while (this.feed.children.length > 5) this.feed.lastChild.remove();
    setTimeout(() => el.remove(), 6000);
  }
  clear() { this.feed.innerHTML = ''; this.alive.clear(); this.bars.innerHTML = ''; this.barEls.clear(); }
}

const pct = (a, b) => (b ? Math.max(0, Math.min(100, (a / b) * 100)) : 0) + '%';

const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
