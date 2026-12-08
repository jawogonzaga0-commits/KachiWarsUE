// NPC shop panel (owner redesign 5 Dec): opens only from a vendor NPC, shows that NPC's stock as readable rows,
// a sectioned detail card (STATS / PASSIVE / ACTIVE / BUILD / SELL), pinned target builds (max 2) with a HUD tracker,
// "needed for goal" highlighting and vendor markers. The same detailHtml() is used for inventory hover cards.
import { ITEMS, quote, directBuy, missingLeaves, sellValue } from '@kachi/shared/src/items.js';
import { SHOPS, SHOP_RANGE, stockOf, kindFor, SHOP_KINDS } from '@kachi/shared/src/shops.js';
import { assetUrl } from '../asset-url.js';

const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const G = (n) => Math.round(n).toLocaleString() + ' G';
const pc = (v) => Math.round(v * 100) + '%';
// tiny stat glyphs (white/cyan/red, no yellow)
const GL = {
  atk: '<path d="M3 13 L11 5 L13 3 L13 5 L11 7 L4 14 Z M3 11 L5 13" stroke="#fff" stroke-width="1.6" fill="none"/>',
  def: '<path d="M8 2 L13 4 V8 C13 11 10.5 13 8 14 C5.5 13 3 11 3 8 V4 Z" fill="none" stroke="#3fd6ff" stroke-width="1.6"/>',
  hp: '<path d="M8 13 L3 8 A2.6 2.6 0 0 1 8 4.5 A2.6 2.6 0 0 1 13 8 Z" fill="#ff3d45"/>',
  mp: '<path d="M8 2 C11 7 12 9 12 10.5 A4 4 0 0 1 4 10.5 C4 9 5 7 8 2 Z" fill="#3f7bff"/>',
  spd: '<path d="M2 8 H11 M8 4 L12 8 L8 12" stroke="#fff" stroke-width="1.8" fill="none"/>',
  as: '<path d="M9 1 L4 9 H8 L7 15 L12 6 H8 Z" fill="#3fd6ff"/>',
  str: '<rect x="2" y="2" width="12" height="12" rx="3" fill="#ff3d45"/><text x="8" y="11.5" font-size="8" font-weight="900" fill="#fff" text-anchor="middle">S</text>',
  agi: '<rect x="2" y="2" width="12" height="12" rx="3" fill="#18a6c9"/><text x="8" y="11.5" font-size="8" font-weight="900" fill="#fff" text-anchor="middle">A</text>',
  int: '<rect x="2" y="2" width="12" height="12" rx="3" fill="#5f6bff"/><text x="8" y="11.5" font-size="8" font-weight="900" fill="#fff" text-anchor="middle">I</text>',
  misc: '<circle cx="8" cy="8" r="5" fill="none" stroke="#fff" stroke-width="1.6"/>',
};
const gl = (k) => `<svg viewBox="0 0 16 16" class="sg">${GL[k] || GL.misc}</svg>`;
const STAT = { // key -> [glyph, label, pct?]
  str: ['str', 'STR'], agi: ['agi', 'AGI'], int: ['int', 'INT'], attackDmg: ['atk', 'Damage'], hp: ['hp', 'HP'], mp: ['mp', 'Mana'],
  hpRegen: ['hp', 'HP regen /s'], mpRegen: ['mp', 'Mana regen /s'], armor: ['def', 'Armor'], speed: ['spd', 'Move Speed'],
  atkSpdPct: ['as', 'Attack Speed', 1], cdrPct: ['as', 'Cooldown reduction', 1], magicResist: ['def', 'Magic Resist', 1], tenacity: ['def', 'Tenacity', 1],
  spellVamp: ['hp', 'Spell Vamp', 1], magicPen: ['int', 'Magic Pen', 1], armorPen: ['atk', 'Armor Pen'], vsCreepPct: ['atk', 'Damage vs creeps', 1], vsBossPct: ['atk', 'Damage vs bosses', 1],
};
const ORDER = ['str', 'agi', 'int', 'attackDmg', 'atkSpdPct', 'hp', 'hpRegen', 'mp', 'mpRegen', 'armor', 'magicResist', 'speed', 'cdrPct', 'tenacity', 'armorPen', 'magicPen', 'spellVamp', 'vsCreepPct', 'vsBossPct'];
export function statLines(b) {
  return ORDER.filter((k) => b[k] != null).map((k) => { const [g, l, p] = STAT[k]; const v = b[k]; return `<div class="sl">${gl(g)}<b>${k === 'cdrPct' ? '-' : '+'}${p ? pc(v) : +(+v).toFixed(1)}</b> ${l}</div>`; }).join('');
}
// Passive effects in plain words.
export function passiveLines(b) {
  const out = [];
  if (b.bash) out.push(['Bash', `${pc(b.bash.chance)} chance on hit (half for ranged) to stun for ${b.bash.stun} s and deal +${b.bash.dmg} magic damage. 2 s cooldown.`]);
  if (b.maim) out.push(['Maim', `${pc(b.maim.chance)} chance on hit to slow the target by ${pc(b.maim.slow)} for ${b.maim.dur} s.`]);
  if (b.cleave) out.push(['Cleave', `Melee attacks also hit enemies within 2.5 m of the target for ${pc(b.cleave)} damage.`]);
  if (b.chain) out.push(['Chain Lightning', `${pc(b.chain.chance)} chance on hit: ${b.chain.dmg} magic damage jumping to ${b.chain.bounces} enemies.`]);
  if (b.critChance) out.push(['Critical Strike', `${pc(b.critChance)} chance to deal x${b.critMult || 1.75} damage.`]);
  if (b.lifesteal) out.push(['Lifesteal', `Heal for ${pc(b.lifesteal)} of your attack damage.`]);
  if (b.slowOnHit) out.push(['Frost Hit', `Attacks slow by ${pc(b.slowOnHit)} for 1 s.`]);
  if (b.manaBurnOnHit) out.push(['Mana Burn', `Each attack burns ${b.manaBurnOnHit} mana and deals half of it as damage.`]);
  if (b.evasion) out.push(['Evasion', `${pc(b.evasion)} chance to dodge basic attacks (stacks with diminishing returns).`]);
  if (b.spellShield) out.push(['Spell Shield', `Blocks one enemy hero skill every ${b.spellShield} s.`]);
  if (b.thorns) out.push(['Thorns', `Returns ${pc(b.thorns)} of attack damage taken.`]);
  if (b.trueStrike) out.push(['True Strike', 'Your attacks cannot miss.']);
  if (b.trueSight) out.push(['True Sight', `Allies see invisible enemies within ${b.trueSight} m of you.`]);
  if (b.aura) out.push(['Aura', `Allies within ${b.aura.radius} m: ${Object.entries(b.aura).filter(([k]) => k !== 'radius').map(([k, v]) => `+${v} ${STAT[k]?.[1] || k}`).join(', ')}.`]);
  return out.map(([n, d]) => `<div class="pl"><b>${n}</b> — ${esc(d)}</div>`).join('');
}
const TT = { 'unit-enemy': 'Click an enemy', 'unit-ally': 'Click an ally', 'aoe-point': 'Click a spot', self: 'Instant (no target)' };
function activeHtml(a) {
  if (!a) return '';
  const how = TT[a.targetType] || (a.target === 'enemy' ? 'Click an enemy' : a.target === 'point' ? 'Click a spot' : 'Instant (no target)');
  return `<div class="sec"><h5>ACTIVE <small>click the item or press its hotkey 1–6</small></h5><div class="pl"><b>${esc(a.name)}</b> — ${esc(a.desc || '')}</div>
    <div class="meta">${how}${a.range ? ` within ${a.range} m` : ''} · Cooldown ${a.cd} s</div></div>`;
}
const sellerOf = (id) => {
  const it = ITEMS[id];
  if (it.component) return `Boss drop: ${it.bossDrop.boss}, ${it.bossDrop.zone}`;
  if (it.tier === 's') return `Secret drop: ${it.drop || 'boss'}`;
  const k = kindFor(id); if (!k) return 'Crafted';
  return k === 'outside' ? `Outside shop: ${SHOP_KINDS[k].npc} (mid map)` : `Sold by ${SHOP_KINDS[k].npc} at base`;
};
export const buildsInto = (id) => Object.values(ITEMS).filter((i) => i.parts?.includes(id) && !i.secret).map((i) => i.id);
const ROLE = { damage: 'Damage', tank: 'Tank', caster: 'Caster', speed: 'Mobility · Attack speed', lifesteal: 'Lifesteal', crit: 'Critical strike', cooldown: 'Cooldowns', aura: 'Team aura', 'anti-magic': 'Anti-magic', bash: 'Bash · Stun', cleave: 'Cleave', maim: 'Maim · Slow', stats: 'All stats', 'mana burn': 'Mana burn', 'chain lightning': 'Chain lightning', detection: 'Detection' };
export const roleLine = (it) => it.legendary ? 'Legendary · drops on death' : it.component ? `Boss component · ${it.rarity}` : it.consumable ? `Consumable · ${it.consumable.charges} charge${it.consumable.charges > 1 ? 's' : ''}` : it.recipeFor ? `Recipe for ${ITEMS[it.recipeFor].name}` : it.heroOnly ? 'Hero exclusive · skill upgrade' : ROLE[it.role] || (it.rare ? 'Rare component' : 'Part');
const TIER = (it) => ({ 1: 'T1', 2: 'T2', 3: 'T3', 4: 'T4', L: 'LEGEND', c: 'USE', r: 'RARE', b: 'BOSS', x: 'EXCL', s: 'SECRET', scroll: 'RECIPE' }[it.tier] || '');
export const tierChip = (it) => `<i class="tchip t-${String(it.tier)}${it.rarity ? ' r-' + it.rarity : ''}">${TIER(it)}</i>`;
const fitTag = (it) => (it.fit && it.fit !== 'ANY' ? `<i class="fit f-${it.fit}">${it.fit}</i>` : '');

// Full detail card. ctx: { owned, gold, shop (open NPC or null), inRange, icon, heroId, secrets, me, slot }
export function detailHtml(id, ctx) {
  const it = ITEMS[id]; if (!it) return '';
  const owned = ctx.owned || [], b = it.bonus || {};
  const stats = statLines(b), pass = passiveLines(b);
  let h = `<div class="dc-head"><div class="dc-ic">${ctx.icon(id)}</div><div><b class="dc-name">${esc(it.name)}</b> ${tierChip(it)} ${fitTag(it)}<div class="dc-role">${esc(roleLine(it))}</div></div></div>`;
  if (stats) h += `<div class="sec"><h5>STATS</h5>${stats}</div>`;
  if (pass) h += `<div class="sec"><h5>PASSIVE</h5>${pass}</div>`;
  if (it.consumable) h += `<div class="sec"><h5>USE</h5><div class="pl"><b>${esc(it.active.name)}</b> — ${esc(it.active.desc)}</div><div class="meta">${it.consumable.charges} charge${it.consumable.charges > 1 ? 's' : ''} per buy (stacks to ${it.consumable.max})</div></div>`;
  else h += activeHtml(it.active);
  if (it.skill) h += `<div class="sec"><h5>SKILL UPGRADE</h5><div class="pl">${esc(it.desc)}</div></div>`;
  if (it.parts) h += buildHtml(id, ctx);
  else if (!ctx.compact) h += `<div class="sec"><h5>WHERE</h5><div class="meta">${esc(sellerOf(id))} · ${G(it.cost)}</div></div>`;
  const into = buildsInto(id);
  if (into.length && !ctx.compact) h += `<div class="sec"><h5>BUILDS INTO</h5><div class="into">${into.map((x) => `<span data-sel="${x}"><div class="bi">${ctx.icon(x)}</div><em>${esc(ITEMS[x].name)}</em></span>`).join('')}</div></div>`;
  const slot = owned.indexOf(id);
  if (slot >= 0) h += `<div class="sec"><h5>SELL</h5><div class="meta">${it.legendary ? 'Legendary: cannot be sold' : `${G(sellValue(id, ctx.me?.charges?.[id], 99))} (full ${G(sellValue(id, ctx.me?.charges?.[id], 0))} within 10 s of buying) · any vendor within ${SHOP_RANGE} m`}</div></div>`;
  return h;
}
function buildHtml(id, ctx) {
  const it = ITEMS[id], owned = [...(ctx.owned || [])];
  const pool = [...owned], take = (x) => { const i = pool.indexOf(x); if (i >= 0) { pool.splice(i, 1); return true; } return false; };
  const part = (p) => {
    const has = take(p), P = ITEMS[p], sells = ctx.shop && stockOf(ctx.shop.kind).includes(p) && directBuy(p, owned);
    const q = !has && sells ? quote(p, owned, ctx.heroId, ctx.secrets) : null;
    const btn = has ? '<span class="ok">✓ owned</span>' : sells ? `<button data-buy="${p}" ${!ctx.inRange || q?.error || ctx.gold < (q?.cost ?? P.cost) ? 'disabled' : ''}>Buy ${G(q?.cost ?? P.cost)}</button>` : `<span class="where">${esc(sellerOf(p))}</span>`;
    return `<div class="bp${has ? ' has' : ''}" data-sel="${p}"><div class="bi">${ctx.icon(p)}</div><div class="bn">${esc(P.name)}<small>${G(P.parts ? P.cost : P.cost)}</small></div>${btn}</div>`;
  };
  let rows = it.parts.map(part).join('');
  if (it.recipeCost > 0 && !it.secret) rows += part('recipe-' + id);
  else rows += `<div class="bp scroll-none"><div class="bn">${it.secret ? `Hidden recipe ${G(it.recipeCost)} (paid on combine)` : 'No recipe needed: parts only'}</div></div>`;
  const miss = missingLeaves(id, owned), left = miss.reduce((s, l) => s + ITEMS[l].cost, 0);
  const total = it.parts.length + (it.recipeCost > 0 && !it.secret ? 1 : 0), have = total - it.parts.concat(it.recipeCost > 0 && !it.secret ? ['recipe-' + id] : []).filter((p) => !owned.includes(p)).length;
  return `<div class="sec"><h5>BUILD <small>${have}/${total} parts · ${left ? G(left) + ' left' : 'ready to combine'}</small></h5>
    <div class="btree"><div class="btop"><div class="bi">${ctx.icon(id)}</div><b>${esc(it.name)}</b></div><div class="bparts">${rows}</div></div>
    <div class="meta">Own every part${it.recipeCost > 0 && !it.secret ? ' + the recipe scroll' : ''} in your bag and it combines automatically.</div></div>`;
}
// For a pinned goal: progress + next step.
export function goalProgress(id, owned) {
  const it = ITEMS[id], miss = missingLeaves(id, owned);
  const leaves = missingLeaves(id, []); const total = leaves.length;
  return { have: total - miss.length, total, left: miss.reduce((s, l) => s + ITEMS[l].cost, 0), next: miss[0] || null, done: owned.includes(id), name: it.name };
}
// Every item id needed (any depth) for a goal that is not yet owned.
export function neededSet(id, owned) {
  const need = new Set(), pool = [...owned];
  const walk = (x, top) => {
    if (!top) { const i = pool.indexOf(x); if (i >= 0) { pool.splice(i, 1); return; } need.add(x); }
    const I = ITEMS[x]; if (!I.parts) return;
    I.parts.forEach((p) => walk(p, false));
    if (I.recipeCost > 0 && !I.secret) { const s = 'recipe-' + x, i = pool.indexOf(s); if (i >= 0) pool.splice(i, 1); else need.add(s); }
  };
  walk(id, true); return need;
}

export const PIN_COLORS = ['#3fd6ff', '#b06bff']; // goal 1 cyan, goal 2 violet
export class ShopUI {
  constructor(root, hud) {
    this.hud = hud; this.shop = null; this.sel = null; this.slots = [null, null]; this.pinAt = [0, 0]; this.key = '';
    root.insertAdjacentHTML('beforeend', `<div id="shop" class="panel hidden"><div class="sh-head"><div class="sh-port"></div><div><b class="sh-npc"></b><span class="sh-kind"></span></div><span class="sh-note"></span><button class="sh-x" data-close="1" title="Close (Esc)">✕</button></div>
      <div class="sh-body"><div class="sh-list"></div><div class="sh-detail"></div></div></div>
      <div id="goalTracker"></div><div id="shopHint" class="hidden"></div>`);
    this.el = root.querySelector('#shop'); this.list = this.el.querySelector('.sh-list'); this.detail = this.el.querySelector('.sh-detail');
    this.tracker = root.querySelector('#goalTracker'); this.hint = root.querySelector('#shopHint');
    this.el.addEventListener('click', (e) => {
      const d = e.target.closest('[data-buy],[data-pin],[data-sel],[data-close],[data-sell]')?.dataset || {};
      if (d.close) return this.close();
      if (d.pin) { e.stopPropagation(); return this.togglePin(d.pin); }
      if (d.buy) return hud.onBuy?.(d.buy, this.shop?.id);
      if (d.sell != null) return hud.onSell?.(+d.sell, hud.nearShop?.id);
      if (d.sel) { this.sel = d.sel; this.key = ''; this.render(); }
    });
    this.tracker.addEventListener('click', (e) => { const p = e.target.closest('[data-unpin]')?.dataset.unpin; if (p) this.togglePin(p); });
    try { const v = JSON.parse(sessionStorage.getItem('ka-pins') || '[]'); this.slots = [0, 1].map((i) => (ITEMS[v[i]] ? v[i] : null)); } catch {}
  }
  get open() { return !this.el.classList.contains('hidden'); }
  openFor(shop) { this.shop = shop; this.sel = null; this.key = ''; this.el.classList.remove('hidden'); document.body.classList.add('shop-open'); this.hint.classList.add('hidden'); this.render(); }
  close() { this.el.classList.add('hidden'); document.body.classList.remove('shop-open'); this.shop = null; }
  showHint(text) { this.hint.textContent = text; this.hint.classList.remove('hidden'); clearTimeout(this.ht); this.ht = setTimeout(() => this.hint.classList.add('hidden'), 2500); }
  get pins() { return this.slots.filter(Boolean); }
  save() { try { sessionStorage.setItem('ka-pins', JSON.stringify(this.slots)); } catch {} }
  // Each pin keeps its colour slot; a 3rd pin replaces the oldest (FIFO) and takes its colour.
  togglePin(id) {
    const at = this.slots.indexOf(id);
    if (at >= 0) this.slots[at] = null;
    else {
      let i = this.slots.indexOf(null);
      if (i < 0) { i = this.pinAt[0] <= this.pinAt[1] ? 0 : 1; this.hud.toast?.(id, `Replaced ${ITEMS[this.slots[i]].name} with ${ITEMS[id].name}`); }
      this.slots[i] = id; this.pinAt[i] = performance.now();
    }
    this.save();
    this.key = ''; this.render(); this.renderTracker(true);
  }
  // Item ids needed by any pinned goal -> goal name.
  // id -> { names: [goal names], slots: Set(colour slot) }
  needed(owned) { const m = new Map(); this.slots.forEach((p, si) => { if (p) for (const x of neededSet(p, owned)) { const e = m.get(x) || { names: [], slots: new Set() }; e.names.push(ITEMS[p].name); e.slots.add(si); m.set(x, e); } }); return m; }
  // NPC kinds that sell something a goal needs (vendor markers, minimap).
  // kind -> Set(colour slot)
  neededKinds(owned) { const s = new Map(); for (const [x, e] of this.needed(owned)) { const k = kindFor(x); if (k && (!ITEMS[x].parts || directBuy(x, owned))) { const v = s.get(k) || new Set(); e.slots.forEach((i) => v.add(i)); s.set(k, v); } } return s; }
  ctx(me) {
    const inRange = !!this.shop && !!me && me.hp > 0 && (!this.shop.team || this.shop.team === me.team) && Math.hypot(this.shop.x - me.x, this.shop.z - me.z) <= SHOP_RANGE;
    return { owned: me?.items || [], gold: Math.floor(me?.gold || 0), shop: this.shop, inRange, icon: this.hud.iconFn, heroId: me?.heroId, secrets: me?.secrets || [], me };
  }
  update(me) {
    if (!me) return;
    this.me = me;
    // completed goals
    this.slots.forEach((p, i) => { if (p && (me.items || []).includes(p)) { this.slots[i] = null; this.hud.toast?.(p, 'BUILD COMPLETE'); this.save(); } });
    this.renderTracker();
    if (!this.open) return;
    if (this.shop && this.shop.team && this.shop.team !== me.team) this.close();
    const k = JSON.stringify([me.items, me.charges, Math.floor((me.gold || 0) / 25), me.hp > 0, this.sel, this.slots, this.ctx(me).inRange, me.stash]);
    if (k !== this.key) { this.key = k; this.render(); }
  }
  renderTracker(force) {
    const me = this.me, owned = me?.items || [];
    const k = JSON.stringify([this.slots, owned, Math.floor((me?.gold || 0) / 50)]);
    if (!force && k === this.tk) return; this.tk = k;
    this.tracker.innerHTML = this.slots.map((p, si) => {
      if (!p) return '';
      const g = goalProgress(p, owned), nx = g.next ? ITEMS[g.next] : null;
      return `<div class="gt" style="--pc:${PIN_COLORS[si]}"><div class="gt-ic">${this.hud.iconFn(p)}</div><div><b>${esc(g.name)}</b><span>${g.have}/${g.total} parts · ${G(g.left)} left</span>${nx ? `<em>Next: ${esc(nx.name)} — ${esc(sellerOf(g.next))}</em>` : ''}</div><button data-unpin="${p}" title="Unpin">★</button></div>`;
    }).join('');
  }
  render() {
    const me = this.me, s = this.shop; if (!s || !me) return;
    const ctx = this.ctx(me), owned = ctx.owned, need = this.needed(owned);
    const npcImg = s.npc.split(' ').pop().toLowerCase(); // Vendor Mika -> mika (Astra portrait; removed if missing)
    this.el.querySelector('.sh-port').innerHTML = `<span style="background:${s.color};position:relative;overflow:hidden">${esc(s.npc.split(' ').map((w) => w[0]).join('').slice(0, 2))}<img src="${assetUrl(`brand/npcs/${npcImg}.webp`)}" alt="" style="position:absolute;inset:0;width:100%;height:100%;object-fit:cover" onerror="this.remove()"></span>`;
    this.el.querySelector('.sh-npc').textContent = s.npc; this.el.querySelector('.sh-kind').textContent = s.name;
    this.el.querySelector('.sh-note').textContent = me.hp <= 0 ? 'You are dead' : ctx.inRange ? `${G(ctx.gold)}` : `Walk within ${SHOP_RANGE} m to buy`;
    let ids = stockOf(s.kind).filter((id) => !ITEMS[id].secret || ctx.secrets.includes(id));
    ids = [...ids].sort((a, b) => (need.has(b) - need.has(a)) || (this.slots.includes(b) - this.slots.includes(a)));
    this.list.innerHTML = ids.map((id) => {
      const it = ITEMS[id], direct = directBuy(id, owned) || it.secret, q = quote(id, owned, ctx.heroId, ctx.secrets);
      const parts = it.parts ? (() => { const g = goalProgress(id, owned); return g.have ? `<i class="pbadge">${g.have}/${g.total} parts</i>` : ''; })() : '';
      const has = owned.includes(id) ? '<i class="pbadge own">owned</i>' : '';
      const ng = need.get(id), pinned = this.slots.indexOf(id), ncls = ng ? (ng.slots.size > 1 ? ' need both' : ` need c${[...ng.slots][0]}`) : '';
      const price = direct ? (q.error ? (it.heroOnly && it.heroOnly !== ctx.heroId ? 'Locked' : G(it.cost)) : G(q.cost)) : `Build · ${G(it.cost)}`;
      const btn = direct ? `<button class="sr-buy" data-buy="${id}" ${!ctx.inRange || q.error || ctx.gold < q.cost ? 'disabled' : ''}>${price}</button>` : `<span class="sr-build">${price}</span>`;
      return `<div class="srow${this.sel === id ? ' sel' : ''}${ncls}" data-sel="${id}"><div class="sr-ic">${ctx.icon(id)}</div>
        <div class="sr-main"><div class="sr-name">${esc(it.name)} ${tierChip(it)} ${fitTag(it)}</div><div class="sr-role">${esc(roleLine(it))} ${parts}${has}${ng ? `<i class="ntag">Needed for ${esc(ng.names.join(' + '))}</i>` : ''}</div></div>
        ${it.parts || it.legendary ? `<button class="pin${pinned >= 0 ? ' on' : ''}" ${pinned >= 0 ? `style="color:${PIN_COLORS[pinned]}"` : ''} data-pin="${id}" title="${pinned >= 0 ? 'Unpin goal' : 'Pin as target build (max 2; a 3rd replaces the oldest)'}">${pinned >= 0 ? '★' : '☆'}</button>` : ''}${btn}</div>`;
    }).join('');
    const sel = this.sel && ITEMS[this.sel] ? this.sel : ids[0];
    this.detail.innerHTML = sel ? detailHtml(sel, ctx) + this.sellHtml(me) : '';
  }
  sellHtml(me) {
    const near = this.hud.nearShop;
    return `<div class="sec sellbox"><h5>YOUR BAG <small>${near ? 'sell here: 50% (100% within 10 s)' : `walk to any vendor to sell`}</small></h5>${(me.items || []).map((id, i) => {
      const it = ITEMS[id]; if (!it) return '';
      return `<div class="bp"><div class="bi">${this.hud.iconFn(id)}</div><div class="bn">${esc(it.name)}</div>${it.legendary ? '<span class="where">unsellable</span>' : `<button data-sell="${i}" ${near && me.hp > 0 ? '' : 'disabled'}>Sell ${G(sellValue(id, me.charges?.[id], 99))}</button>`}</div>`;
    }).join('')}${(me.stash || []).length ? `<div class="meta">Stash (moves to your bag at base): ${me.stash.map((x) => esc(ITEMS[x]?.name || x)).join(', ')}</div>` : ''}</div>`;
  }
}
export { SHOPS };
