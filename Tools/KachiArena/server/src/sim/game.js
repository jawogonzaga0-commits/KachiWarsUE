// Authoritative match simulation. One Game per room in 'game' state.
import { TICK_RATE, MAP_SIZE, KILL_TARGET, MATCH_TIME_LIMIT_S, BASES, BASE_RADIUS, BASE_REGEN_PCT,
  RESPAWN_BASE_S, RESPAWN_PER_LEVEL_S, levelForXp, xpForKill, ASSIST_RADIUS, PASSIVE_XP_PER_S, ULT_LEVELS, abilityDmg, MAX_APS, BOSS_MILESTONE, mitigate, AWAKEN_LEVEL, SUPER_LEVEL, getHero, cannotLearn, STATS_PICK } from '../shared.js';
import { heroStats, heroAbility } from './hero-data.js';
import { castAbility, updateEffects, startDash, stepDash } from './abilities.js';
import { dist, clamp } from './vec.js';
import { botThink } from './bots.js';
import { cc, stepStatus, shredArmor, statusList } from './status.js';
import { spawnCreeps, creepStep, creepAggro, onCreepKilled, calmNeutral } from './creeps.js';
import { initLegends, stepLegends, legendHurt, legendLethal, legendInvuln, legendSnap } from './legends.js';
import { spawnGuardians, stepGuardian, stepGuardianProjs, guardianImmune, guardianHit, guardianKilled } from './guardians.js';
import { isBossDef } from '../shared.js';
import { preHit, postHit, mitStats, hiddenFrom, itemStatuses, untargetable, trueStrike, isInvis, INVIS_FADE_S, addStatus, has } from './items.js';
import { buyItem, applyItemStats, autoAttack, stepItems, onCreepKill, skillDmgMul, skillCdMul } from './items.js';
import { withDefaults, initMode, stepMode, modeSnap, onHeroKill, onBossKill, levelFor, levelCap } from './modes.js';
import { stepOrder, activesSnap, hasteMul, precast } from './actives.js';
import { stepTeleport, tpSnap } from './teleports.js';
import { initDuel, stepDuel, duelSnap, duelBlocks, duelKill, inDuel, isWatcher } from './duel.js';

import { awaken as androidAwaken, endAwaken as androidEnd, androidStats, stepAndroid, androidOnBasic, androidBasicMul } from './android.js';
import { isFrozen, bankHit, stepTimestops } from './timestop.js';
import { nhRecast, nhOnCast, nhStats, nhDamageMul, nhOnHit, nhBasicMul, nhOnBasic, nhLinkSplit, nhOnDamaged, nhTick, nhStatuses, nhSnap } from './newheroes.js';
import { initForms, formsOf, formAbility, swapForm, stepForms, formStats, formHitMul } from './forms.js';
import { attrDerived } from '@kachi/shared/src/heroes.js';
import { ECON, heroKillEconomy, deathPenalty, buyback, passiveXpMul, econSnap, giveGold } from './economy.js';
import { initRunes, stepRunes, runesSnap, runeUnitSnap, runeMoveMul, runeAtkCdMul, runeArcane, runeBaseDmg, runeOnDamaged, illusionDmg, stepIllusion, removeIllusion } from './runes.js';
import { dropComponent, shopBuy, sell, dropItem, pickupOrder, stepPickup, onDeathDrops, stepInventory, groundSnap } from './inventory.js';

const START_GOLD = ECON.startGold, GOLD_PER_S = ECON.goldPerS;

const DT = 1 / TICK_RATE;
const BASE = BASES;
const SLOTS = ['Q', 'W', 'E', 'R', 'D', 'F']; // D = Awakening, F = secret Super Ultimate
const evolvedOf = u => Object.fromEntries(['Q', 'W', 'E'].filter(s => u.ranks[s] >= 4).map(s => [s, getHero(u.heroId)?.abilities?.[s]?.evo?.name || true]));
const passiveOf = u => (!u || u.creep) ? null : getHero(u.heroId)?.passive;

export class Game {
  constructor(players, settings) {
    this.settings = withDefaults(settings);
    this.tick = 0;
    this.time = 0;
    this.units = new Map();
    this.effects = []; // projectiles, zones
    this.projSeq = 0; this.hitCtx = null; this.critHit = false;
    this.fx = [];
    this.score = { A: 0, B: 0 };
    this.winner = null;
    this.size = MAP_SIZE; this.bases = BASE;
    this.tickRate = TICK_RATE;
    initMode(this); initDuel(this);
    for (const p of players) this.addUnit(p);
    spawnCreeps(this);
    spawnGuardians(this);
    initRunes(this);
    initLegends(this);
  }

  addUnit(p) {
    const st = heroStats(p.heroId);
    const b = BASE[p.team];
    const n = this.units.size;
    const u = {
      id: 'u' + (n + 1), owner: p.id, heroId: p.heroId, team: p.team, bot: !!p.bot,
      x: b.x + (n % 5) - 2, z: b.z + (n % 3) - 1, rot: 0,
      st, lvl: 1, xp: 0, hp: st.hp, maxHp: st.hp, mp: st.mp, maxMp: st.mp,
      state: 'idle', moveTo: null, attackTarget: null, attackTimer: 0,
      cds: { Q: 0, W: 0, E: 0, R: 0, D: 0, F: 0 }, awakened: false, awakenUntil: 0, lastCast: {}, castN: 0, skillPts: 1, ranks: { Q: 0, W: 0, E: 0, R: 0, STATS: 0 }, autoN: 0, respawn: 0, shield: 0, counter: 0, stun: 0, slowT: 0, slowPct: 0, gold: START_GOLD, items: [], cdr: 0, kills: 0, deaths: 0,
    };
    initForms(u);
    this.units.set(u.id, u);
    return u;
  }

  unitOf(playerId) { for (const u of this.units.values()) if (u.owner === playerId) return u; }

  // ---- player commands ----
  cmdMove(pid, x, z) {
    const u = this.unitOf(pid); if (!u || u.state === 'dead' || isWatcher(this, u) || isFrozen(this, u) || u.tauntUntil > this.time) return;
    u.moveTo = { x: clamp(+x || 0, 0, MAP_SIZE), z: clamp(+z || 0, 0, MAP_SIZE) };
    u.attackTarget = null; u.order = null; u.state = 'move';
  }
  cmdStop(pid) {
    const u = this.unitOf(pid); if (!u || u.state === 'dead') return;
    u.moveTo = null; u.attackTarget = null; u.order = null; u.state = 'idle';
  }
  cmdCast(pid, slot, x, z, targetId) {
    const u = this.unitOf(pid);
    if (!u || u.state === 'dead' || !SLOTS.includes(slot)) return 'bad cast';
    if (u.stun > 0) return 'stunned';
    if (isFrozen(this, u)) return 'frozen in time';
    if (u.revealUntil > this.time) return 'transforming';
    if (u.silenceUntil > this.time && slot !== 'D') return 'silenced';
    if (isWatcher(this, u)) return 'watching the duel';
    const FS = formsOf(u);
    if (FS && slot === FS.swapSlot) { const e = swapForm(this, u); if (!e) u.lastCast[slot] = this.time; return e; } // dual-form heroes (forms.js), Kitsune D
    if (slot === 'D') return this.awaken(u);
    const rc = nhRecast(this, u, slot, x, z, targetId); if (rc !== undefined) return rc; // recast-to-trigger skills (newheroes.js)
    const rank = slot === 'F' ? 0 : (u.ranks?.[slot] ?? 1);
    if (slot !== 'F' && rank < 1) return 'Not learned';
    let ab = heroAbility(u.heroId, slot, u.awakened, rank);
    const fa = formAbility(u, slot); if (fa && ab) ab = { ...ab, ...fa };
    if (!ab) return 'no ability';
    if (slot === 'F' && u.lvl < SUPER_LEVEL) return 'locked';
    if (u.cds[slot] > 0) return 'on cooldown';
    if (u.tauntUntil > this.time && slot !== 'F') return 'taunted';
    const arc = runeArcane(this, u), mpCost = (ab.mp || 0) * (arc ? arc.mpMul : 1); // Arcane rune: -30% mana / cooldowns
    if (u.mp < mpCost) return 'not enough mana';
    const pre = precast(this, u, slot, ab, x, z, targetId); if (pre !== undefined) return pre; // range/target checks, walk-then-cast (actives.js)
    const tgt = { x: Number.isFinite(+x) ? +x : u.x, z: Number.isFinite(+z) ? +z : u.z };
    u.rot = Math.atan2(tgt.x - u.x, tgt.z - u.z);
    u.mp -= mpCost; u.cds[slot] = this.settings.noCd ? 0 : ab.cd * (1 - u.cdr) * skillCdMul(u, slot) * (arc ? arc.cdMul : 1);
    u.lastCast[slot] = this.time; u.castN++;
    if (isInvis(this, u)) { const t = this.time + INVIS_FADE_S; if (u.ist?.invis > t) u.ist.invis = t; if (u.invisUntil > t) u.invisUntil = t; } // casting fades you in
    if (slot === 'F') addStatus(this, u, 'invuln', Math.max(0.5, (ab.castTime || ab.impactMs || 500) / 1000)); // Super wind-up is invulnerable
    const pv = passiveOf(u);
    if (pv?.type === 'nthCast' && u.castN % pv.n === 0) { u.chargedSlot = slot; u.chargedUntil = this.time + (ab.duration || 0) + 1.5; }
    if (pv?.type === 'blinkOpener' && ab.kind === 'blink') u.openerAt = this.time;
    if (ab.combo?.needShield && u.shield > 0) { // e.g. Mage: Rune Shield + Overclock Storm
      u.overclockUntil = this.time + ab.combo.overclock; u.overclockBonus = ab.combo.bonus;
      this.fx.push({ kind: 'combo', name: 'OVERCLOCKED', x: u.x, z: u.z, id: u.id });
    }
    nhOnCast(this, u, slot, ab, mpCost, tgt, targetId);
    const imp = ab.impactMs || 0; // wind-up: damage/movement fires at impact time (docs/SKILL-ACTIONS.md)
    this.fx.push({ kind: 'windup', id: u.id, heroId: u.heroId, slot, x: u.x, z: u.z, tx: tgt.x, tz: tgt.z, ms: imp, cast: ab.castTime || imp, ...(u.awakened ? { awk: 1 } : {}), ...('QWE'.includes(slot) && u.ranks?.[slot] >= 4 ? { evo: 1 } : {}) });
    if (imp > 0) {
      Object.assign(u, { state: 'cast', castTime: Math.max(imp, ab.castTime || 0) / 1000, castPhase: 'windup', castSlot: slot, castStart: this.time, moveTo: null });
      (this.pendingCasts ||= []).push({ u, ab: { ...ab, slot }, tgt, targetId, at: this.time + (this.inStep ? 0 : DT) + imp / 1000 - 1e-6 }); // commands land between ticks: count from the tick whose snapshot carries the windup fx
    } else castAbility(this, u, { ...ab, slot }, tgt, targetId);
    return null;
  }

  // Spend a skill point: Q/W/E/R rank up, or 'STATS' (attribute bonus).
  cmdLevelSkill(pid, slot) {
    const u = this.unitOf(pid);
    if (!u || !u.ranks) return 'no hero';
    const why = cannotLearn(slot, u.ranks, u.lvl, u.skillPts);
    if (why) return why;
    u.skillPts--; u.ranks[slot]++;
    if (slot === 'STATS') this.recalc(u);
    const evo = slot !== 'STATS' && slot !== 'R' && u.ranks[slot] >= 4 ? getHero(u.heroId)?.abilities?.[slot]?.evo : null;
    this.fx.push({ kind: 'skillup', id: u.id, slot, rank: u.ranks[slot], x: u.x, z: u.z, ...(evo ? { evolved: true, name: evo.name } : {}) });
    if (evo) this.fx.push({ kind: 'skill-evolved', id: u.id, slot, name: evo.name, x: u.x, z: u.z });
    return null;
  }

  // Awakening (slot D): temporary transformed form from AWAKEN_LEVEL.
  awaken(u) { return androidAwaken(this, u); } // Android Kachi (android.js)
  endAwaken(u, died) { androidEnd(this, u, died); }

  // Buy from a shop NPC within SHOP_RANGE (shared/src/shops.js); shopId = the NPC panel the player has open.
  cmdBuy(pid, itemId, shopId) {
    const u = this.unitOf(pid);
    if (!u) return 'unknown item';
    if (inDuel(this)) return 'no buying during duels';
    if (u.state === 'dead') return 'dead heroes cannot shop';
    return shopBuy(this, u, itemId, shopId);
  }
  cmdSell(pid, slot, shopId) { const u = this.unitOf(pid); if (!u) return 'no hero'; if (inDuel(this)) return 'no selling during duels'; return sell(this, u, slot, shopId); }
  cmdDrop(pid, slot) { const u = this.unitOf(pid); return u ? dropItem(this, u, slot) : 'no hero'; }
  cmdPickup(pid, gid) { const u = this.unitOf(pid); return u && !isWatcher(this, u) ? pickupOrder(this, u, gid) : 'not ready'; }
  cmdBuyback(pid) { const u = this.unitOf(pid); if (!u) return 'no hero'; if (inDuel(this)) return 'no buyback during duels'; return buyback(this, u); }

  // Stats = level stats + item bonuses; keeps hp/mp percentage.
  recalc(u) {
    const st = { ...heroStats(u.heroId, u.lvl) };
    const cdr = applyItemStats(u, st);
    if (!u.creep && st.str != null) { // bonus attributes: items + '+STATS' picks (+2 all each), Dota 1 rules (heroes.js ATTR_RULES)
      const n = u.ranks?.STATS || 0, b = { str: (u.ix?.str || 0) + STATS_PICK.bonus.str * n, agi: (u.ix?.agi || 0) + STATS_PICK.bonus.agi * n, int: (u.ix?.int || 0) + STATS_PICK.bonus.int * n };
      for (const [k, v] of Object.entries(attrDerived(b, getHero(u.heroId).primary))) st[k] = (st[k] || 0) + v;
      st.str += b.str; st.agi += b.agi; st.int += b.int; u.attrB = b;
    }
    if (!u.creep) { androidStats(u, st); formStats(u, st); nhStats(u, st); }
    if (!u.creep) { st.ias = (st.ias || 0) + (u.ix?.atkSpd || 0); st.attackCd = Math.max(1 / MAX_APS, st.attackCd / (1 + st.ias)); } // WC3: attacks/s = (1 + IAS) / BAT
    const hpPct = u.hp / u.maxHp, mpPct = u.maxMp ? u.mp / u.maxMp : 1;
    u.st = st; u.cdr = cdr;
    u.maxHp = st.hp; u.maxMp = st.mp; u.hp = u.maxHp * hpPct; u.mp = u.maxMp * mpPct;
  }

  // ---- combat helpers used by abilities ----
  // all=true: every living enemy (AoE / splash hits invisible + revealed units); default: targetable only (not hidden, not invulnerable).
  enemies(u, all = false) { return [...this.units.values()].filter(o => o.team !== u.team && o.state !== 'dead' && (all || !untargetable(this, u.team, o))); }
  allies(u) { return [...this.units.values()].filter(o => o.team === u.team && o.state !== 'dead'); }
  abDmg(u, ab) { return abilityDmg(ab, u.lvl) * skillDmgMul(u, ab.slot); }

  // ab = the hero ability dealing this damage (undefined for auto-attacks / creeps).
  damage(src, tgt, amount, ab) {
    if (tgt.state === 'dead' || this.winner) return;
    if (guardianImmune(this, tgt, src)) { this.fx.push({ kind: 'immune', x: tgt.x, z: tgt.z, id: tgt.id }); return; }
    const type = ab?.dmgType || 'physical';
    if (!ab && tgt.evadeUntil > this.time && !trueStrike(this, src) && Math.random() < (tgt.evadePct || 0)) { this.fx.push({ kind: 'miss', x: tgt.x, z: tgt.z, id: tgt.id }); return; } // evasion
    if (src) src.invisUntil = 0; // attacking breaks invisibility
    if (tgt.counter > 0) { // counter stance: block and riposte
      amount *= 1 - (tgt.blockPct ?? 0.8);
      this.damageRaw(tgt, src, tgt.riposte || tgt.st.attackDmg * 1.5, 'physical'); tgt.riposte = 0;
      if (tgt.stunRiposte && src) { cc(this, src, 'stun', tgt.stunRiposte); tgt.stunRiposte = 0; } // evolved counter
      this.fx.push({ kind: 'riposte', x: tgt.x, z: tgt.z, id: tgt.id });
    }
    if (!ab && src && !src.creep && src.blindUntil > this.time && Math.random() < (src.blindMiss || 0)) { this.fx.push({ kind: 'miss', x: tgt.x, z: tgt.z, id: tgt.id }); return; } // Total Blackout
    if (!ab) amount += runeBaseDmg(this, src); // Double Damage rune: +100% base attack damage
    if (!ab && src?.atkMult) amount *= src.atkMult; // chain finisher
    if (!ab && src && src.critUntil > this.time) amount *= src.critMult || 1;
    if (src && src.buffUntil > this.time) amount *= 1 + src.buffDmg; // boss-kill buff
    const pv = passiveOf(src);
    let bonusTrue = 0;
    if (src && !src.creep && ab) {
      // Combo web: every listed combo whose setup state is met cashes in (ab.combos, see heroes.js COMBOS).
      const mk = tgt.marks?.[src.id], T = this.time;
      const okC = c => (!c.after || mk?.[c.after] >= T - c.window) &&
        (!c.afterSelf || (c.afterSelf !== ab.slot && src.lastCast[c.afterSelf] >= T - c.window)) &&
        (!c.vsSlowed || tgt.slowT > 0) && (!c.vsStunned || tgt.stun > 0) && (!c.vsSilenced || tgt.silenceUntil > T) &&
        (!c.marked || (mk && Object.entries(mk).some(([sl, t]) => sl !== ab.slot && t >= T - c.window))) &&
        (!c.team || (!tgt.creep && tgt.stun > 0 && this.allies(src).some(a => a !== src && !a.creep && dist(a, tgt) <= 12)));
      for (const c of ab.combos || (ab.combo && !ab.combo.needShield ? [ab.combo] : [])) {
        if (!okC(c)) continue;
        amount *= 1 + c.bonus;
        if (c.stun) cc(this, tgt, 'stun', c.stun);
        if (c.consume && mk) delete mk[c.after];
        if (c.reset && src.cds[ab.slot] != null) src.cds[ab.slot] = 0;
        // Damage-over-time ticks (puddles, beams) re-hit every frame: announce/count a combo once per target per window, not per tick.
        const ck = src.id + '|' + (c.name || ab.slot), seen = (tgt.comboSeen ??= {});
        if (T - (seen[ck] ?? -99) < Math.max(1, c.window || 2)) continue; seen[ck] = T;
        src.comboStep = T - (src.lastComboT || -9) < 4 ? Math.min(9, (src.comboStep || 0) + 1) : 1; src.lastComboT = T;
        this.fx.push({ kind: 'combo', name: c.name || 'COMBO', step: src.comboStep, x: tgt.x, z: tgt.z, id: tgt.id, by: src.id });
      }
      if (src.overclockUntil > this.time) amount *= 1 + (src.overclockBonus || 0);
      if (pv?.type === 'nthCast' && src.chargedSlot === ab.slot && src.chargedUntil > this.time) amount *= 1 + pv.bonus;
      ((tgt.marks ??= {})[src.id] ??= {})[ab.slot] = this.time;
    } else if (src && !src.creep && pv) { // auto-attack passives
      if (pv.type === 'nthAuto' && ++src.autoN % pv.n === 0) amount *= 1 + pv.bonus;
      if (pv.type === 'markAuto' && tgt.marks?.[src.id] && Object.values(tgt.marks[src.id]).some(t => t >= this.time - pv.window)) bonusTrue += amount * pv.bonus;
    }
    if (pv?.type === 'blinkOpener' && src.openerAt >= this.time - pv.window) { bonusTrue += amount * pv.bonus; src.openerAt = -1; }
    if (src?.formEmpowerUntil > this.time) amount *= formHitMul(this, src); // dual-form: empowered first hit after a swap
    amount = nhDamageMul(this, src, tgt, amount, ab); // new-hero passives / supers (newheroes.js)
    amount = preHit(this, src, tgt, amount, ab); if (amount <= 0) return; // items: spell shield / evasion / amp
    if (ab && src && !src.creep && !tgt.creep && (ab.reveal || (src.heroId === 'kachi-ranger' && ab.slot === 'Q') || src.heroId === 'kachi-engineer')) addStatus(this, tgt, 'revealed', ab.reveal || (src.heroId === 'kachi-ranger' ? 4 : 3)); // Piercing Fibre / drone telemetry
    const hp0 = tgt.hp; this.damageRaw(src, tgt, amount, type); postHit(this, src, tgt, hp0 - Math.max(0, tgt.hp), ab); // items: vamp / thorns
    if (ab && src && !src.creep) { // evolved-form on-hit effects
      if (ab.stunAll) cc(this, tgt, 'knockup', ab.stunAll);
      if (ab.silence) cc(this, tgt, 'silence', ab.silence);
      if (ab.shred) { tgt.shredUntil = this.time + ab.shred.dur; tgt.shredAmt = ab.shred.amt; }
      if (ab.manaBurn && tgt.maxMp) { const burn = Math.min(tgt.mp, ab.manaBurn); tgt.mp -= burn; }
      if (ab.spellVamp && src.state !== 'dead') src.hp = Math.min(src.maxHp, src.hp + amount * ab.spellVamp);
      if (tgt.reflectUntil > this.time && src.state !== 'dead') this.damageRaw(tgt, src, amount * (tgt.reflectPct || 0), 'magic');
      if (ab.resetOnKill && !tgt.creep && tgt.state === 'dead' && src.cds[ab.slot] != null) { src.cds[ab.slot] = 0; this.fx.push({ kind: 'reset', id: src.id, slot: ab.slot, x: src.x, z: src.z }); }
    }
    if (ab && tgt.state !== 'dead') nhOnHit(this, src, tgt, ab);
    if (bonusTrue > 0) this.damageRaw(src, tgt, bonusTrue, 'true');
  }
  castAbilityNow(u, ab, tgt, targetId) { castAbility(this, u, ab, tgt, targetId); }
  damageRaw(src, tgt, amount, type = 'physical') {
    if (tgt.guardian) { const r = guardianHit(this, src, tgt, amount, type); if (!r) return; ({ amount, type } = r); }
    if (tgt.state === 'dead' || duelBlocks(this, src, tgt) || has(this, tgt, 'invuln') || legendInvuln(this, tgt)) return; // invulnerable: no damage at all
    if (nhLinkSplit(this, src, tgt, amount, type)) return; // Cloud Sync: shared damage
    amount = illusionDmg(src, tgt, amount); // illusions deal 35% / take 300%
    if (bankHit(this, src, tgt, amount, type)) return; // time-stop: banked, released when time resumes (timestop.js)
    const absorbed = Math.min(tgt.shield, amount);
    tgt.shield -= absorbed; amount -= absorbed;
    const st = mitStats(this, src, tgt, shredArmor(this, tgt)); // aura, shred, armor/magic pen, armor break (items.js)
    amount = mitigate(amount, type, st); // armor (physical) / magicResist (magic) / none (true)
    tgt.hp -= amount; runeOnDamaged(this, tgt, amount); nhOnDamaged(this, tgt, amount);
    if (tgt.legend && amount > 0) legendHurt(this, tgt, src, amount); // Legends of IT: armour stacks / reflect
    if ((amount >= 0.5 || absorbed >= 0.5) && (!tgt.creep || (src && !src.creep))) // floating number + impact, exactly when damage lands
      this.fx.push({ kind: 'hit', id: src?.id, target: tgt.id, dmg: Math.round(amount), ...(absorbed >= 0.5 ? { abs: Math.round(absorbed) } : {}), type, ...(this.critHit ? { crit: 1 } : {}), ...this.hitCtx, x: tgt.x, z: tgt.z });
    if (tgt.creep) creepAggro(this, tgt, src);
    if (tgt.hp <= 0) this.kill(src, tgt);
  }

  kill(killer, victim) {
    if (victim.illusion) return removeIllusion(this, victim);
    if (killer?.illusion) killer = this.units.get(killer.master) || null; // illusion kills credit the master
    if (duelKill(this, killer, victim)) return;
    if (victim.legend && legendLethal(this, victim, killer)) return; // Turtleneck Visionary: fake death, 'one more thing'
    victim.hp = 0; victim.state = 'dead'; if (victim.awakened) { this.endAwaken(victim, true); victim.hp = 0; } victim.moveTo = null; victim.attackTarget = null; victim.order = null;
    if (victim.guardian) { this.fx.push({ kind: 'death', x: victim.x, z: victim.z, id: victim.id }); return guardianKilled(this, victim, killer); }
    victim.deaths = (victim.deaths || 0) + 1;
    victim.respawn = victim.creep ? victim.def.respawnS : RESPAWN_BASE_S + RESPAWN_PER_LEVEL_S * victim.lvl;
    this.fx.push({ kind: 'death', x: victim.x, z: victim.z, id: victim.id, kid: killer?.id }); // kid: killer (client kill cheer, render/life.js)
    if (!victim.creep) { deathPenalty(this, victim); onDeathDrops(this, victim); }
    if (killer?.creep && !victim.creep && killer.state !== 'dead') this.fx.push({ kind: 'creep-roar', id: killer.id }); // monster victory roar
    if (!killer || killer.creep || killer.team === victim.team) return;
    const near = this.allies(killer).filter(a => a !== killer && dist(a, victim) <= ASSIST_RADIUS);
    if (victim.creep) {
      const r = onCreepKilled(this, killer, victim, near);
      const share = r.xp / (1 + near.length);
      for (const a of [killer, ...near]) this.giveXp(a, share);
      giveGold(this, killer, r.gold, 'creep'); // last hit takes the bounty (Dota 1)
      if (isBossDef(victim.def)) onBossKill(this, killer, victim);
      onCreepKill(this, killer, victim);
      dropComponent(this, killer, victim); // boss components (inventory.js)
      return;
    }
    killer.kills++;
    this.score[killer.team]++;
    heroKillEconomy(this, killer, victim, near.filter(a => !a.creep)); // bounty, assists, streaks, first blood, comeback, XP
    onHeroKill(this, killer, victim);
  }

  // C2S {t:'teleport', mode:'base'|'ally', targetId?}
  cmdTeleport(pid, mode, targetId) {
    const u = this.unitOf(pid); if (!u) return 'not ready';
    if (mode === 'base') return this.teleport(u, BASE[u.team].x, BASE[u.team].z);
    const a = this.units.get(targetId) ?? [...this.units.values()].find(v => String(v.id) === String(targetId));
    if (!a || a.creep || a.team !== u.team || a === u || a.state === 'dead') return 'teleport to base or an ally';
    return this.teleport(u, a.x - 2 * Math.sin(a.rot || 0), a.z - 2 * Math.cos(a.rot || 0));
  }

  // Boss-milestone teleport: jump to own base or next to an allied hero.
  teleport(u, x, z) {
    if (!u.canTeleport || u.state === 'dead' || (u.tpReadyAt || 0) > this.time) return 'not ready';
    const ok = dist({ x, z }, BASE[u.team]) <= BASE_RADIUS || this.allies(u).some(a => !a.creep && a !== u && dist(a, { x, z }) <= 4);
    if (!ok) return 'teleport to base or an ally';
    Object.assign(u, { x, z, dash: null, moveTo: null, attackTarget: null, state: 'idle', tpReadyAt: this.time + BOSS_MILESTONE.teleportCdS });
    this.fx.push({ kind: 'teleport', x, z, id: u.id });
  }

  giveXp(u, amt) {
    u.xp += amt;
    const lvl = levelFor(u.xp, levelCap(this.settings));
    if (lvl === u.lvl) return;
    if (u.ranks && lvl > u.lvl) u.skillPts += lvl - u.lvl;
    u.lvl = lvl; this.recalc(u);
    this.fx.push({ kind: 'levelup', x: u.x, z: u.z, id: u.id });
    if (lvl >= SUPER_LEVEL && !u.superUnlocked && !u.creep) { u.superUnlocked = true; this.fx.push({ kind: 'super-unlock', x: u.x, z: u.z, id: u.id, team: u.team, name: getHero(u.heroId)?.super?.name }); }
  }

  // ---- tick ----
  step() {
    this.tick++; this.time += DT; this.inStep = true;
    for (const u of this.units.values()) {
      if (u.bot) botThink(this, u);
      this.stepUnit(u);
      if (!u.creep) stepTeleport(this, u); // base / return pads (teleports.js)
    }
    if (this.pendingCasts?.length) this.pendingCasts = this.pendingCasts.filter(pc => {
      if (pc.at > this.time) return true;
      if (pc.u.state !== 'dead' && !(pc.u.stun > 0) && this.units.get(pc.u.id) === pc.u) { pc.u.castPhase = 'impact'; castAbility(this, pc.u, pc.ab, pc.tgt, pc.targetId); }
      return false;
    });
    stepTimestops(this, DT);
    const isHeld = e => e.type === 'timestop' || e.frozenUntil > this.time, held = this.effects.filter(isHeld); // time-stop domes + time-stopped projectiles (hang mid-air)
    if (held.length) this.effects = this.effects.filter(e => !isHeld(e));
    updateEffects(this, DT);
    if (held.length) this.effects.push(...held);
    stepGuardianProjs(this, DT);
    stepRunes(this, DT);
    stepItems(this, DT);
    stepInventory(this);
    stepLegends(this);
    stepDuel(this);
    stepMode(this);
    this.inStep = false;
  }

  stepUnit(u) {
    if (u.guardian) return stepGuardian(this, u, DT);
    if (u.illusion && stepIllusion(this, u)) return; // rune illusion: hero step with creep flag
    if (u.creep && !u.illusion) {
      u.attackTimer = Math.max(0, u.attackTimer - DT);
      u.stun = Math.max(0, u.stun - DT); u.slowT = Math.max(0, u.slowT - DT); if (!u.slowT) u.slowPct = 0;
      if (isFrozen(this, u)) return;
      if (stepDash(this, u, DT)) return; // pulled / knocked back over time
      return creepStep(this, u);
    }
    if (u.state !== 'dead' && isFrozen(this, u)) return; // time-stop: nothing ticks (cooldowns, regen, movement)
    for (const s of SLOTS) u.cds[s] = Math.max(0, u.cds[s] - DT);
    stepForms(u, DT);
    if (u.state === 'dead') {
      u.respawn -= DT;
      if (u.respawn <= 0) {
        const b = BASE[u.team];
        Object.assign(u, { x: b.x, z: b.z, hp: u.maxHp, mp: u.maxMp, state: 'idle', shield: 0, counter: 0 });
        this.fx.push({ kind: 'respawn', x: u.x, z: u.z, id: u.id }); addStatus(this, u, 'invuln', 2); // fountain spawn protection
      }
      return;
    }
    stepStatus(this, u, DT);
    const inBase = dist(u, BASE[u.team]) <= BASE_RADIUS ? BASE_REGEN_PCT : 0;
    const pvr = passiveOf(u), regenK = pvr?.type === 'lowHpRegen' && u.hp < u.maxHp * pvr.below ? pvr.mult : 1;
    u.hp = Math.min(u.maxHp, u.hp + (u.st.hpRegen * regenK + inBase * u.maxHp) * DT);
    u.mp = Math.min(u.maxMp, u.mp + (u.st.mpRegen + inBase * u.maxMp) * DT);
    if (!u.illusion) { stepAndroid(this, u); nhTick(this, u, DT); // reveal shockwave, Core Pulse, twist upkeep, expiry; new-hero upkeep
    this.giveXp(u, PASSIVE_XP_PER_S * passiveXpMul(this, u) * DT);
    u.gold += GOLD_PER_S * DT; }
    u.counter = Math.max(0, u.counter - DT);
    u.slowT = Math.max(0, u.slowT - DT); if (!u.slowT) u.slowPct = 0;
    if (isWatcher(this, u)) { u.moveTo = null; u.attackTarget = null; u.state = 'idle'; return; }
    if (u.dash && stepDash(this, u, DT)) { if (u.swing) this.cancelSwing(u); if (u.stun > 0) u.stun = Math.max(0, u.stun - DT); return; } // dash / leap / pull travel over time
    if (u.stun > 0) { u.stun -= DT; if (u.swing) this.cancelSwing(u); return; }
    u.attackTimer = Math.max(0, u.attackTimer - DT);
    if (u.state === 'cast') { if (u.swing) this.cancelSwing(u); u.castTime -= DT; if (u.castTime > 0) return; u.state = 'idle'; u.castSlot = null; }
    if (u.swing && this.stepSwing(u)) return; // wind-up / backswing (WC3 attack point)
    if (stepPickup(this, u)) return; // walk to a ground item (inventory.js)
    if (stepOrder(this, u)) return; // attack target / attack-move / hold (actives.js)

    if (u.state === 'move' && u.moveTo) {
      if (this.moveToward(u, u.moveTo, 0.2)) { u.moveTo = null; u.state = 'idle'; }
      return;
    }
    // idle or attacking: auto-attack nearest enemy within acquire range
    let t = u.attackTarget && this.units.get(u.attackTarget);
    if (!t || t.state === 'dead' || dist(u, t) > u.st.attackRange + 6) {
      t = null; let best = u.st.attackRange + 4;
      for (const e of this.enemies(u)) { if (e.invisUntil > this.time || calmNeutral(e)) continue; if (!u.bot && !u.creep && !e.creep) continue; /* owner 5 Dec: a player's hero never auto-attacks enemy heroes; only on the player's own order */ const d = dist(u, e) + (e.creep ? 3 : 0); if (d <= best) { best = d; t = e; } } // prefer heroes
    }
    if (!t) { u.attackTarget = null; u.state = 'idle'; return; }
    u.attackTarget = t.id; u.state = 'attack';
    const reach = u.st.attackRange + (t.creep ? (t.def.radius || 0.8) : 0); // big creeps are pushed apart by collision
    if (dist(u, t) > reach) { this.moveToward(u, t, reach - 0.2); return; }
    u.rot = Math.atan2(t.x - u.x, t.z - u.z);
    if (u.attackTimer <= 0) this.startAttack(u, t, reach);
  }

  // ---- basic attacks, WC3 model: swing starts -> attack point (damage / projectile release) -> backswing ----
  startAttack(u, t, reach) {
    u.attackTimer = u.st.attackCd * runeAtkCdMul(this, u); // Overclock rune: +80% attack speed
    this.fx.push({ kind: 'attack', x: u.x, z: u.z, x2: t.x, z2: t.z, id: u.id });
    const h = !u.creep && getHero(u.heroId), tm = h?.attackTiming;
    if (!tm) return this.basicAttack(u, t);
    const k = Math.min(1, u.st.attackCd / (h.stats.attackCd || u.st.attackCd)); // attack speed shortens the swing
    const ticks = Math.max(1, Math.round(tm.point * k / 1000 / DT));
    const ch = h.chain, ranged = u.st.attackRange > 4;
    if (u.chainTarget !== t.id || this.time - (u.lastAtkT || 0) > 2) u.comboIdx = 0;
    const idx = u.comboIdx || 0;
    u.chainTarget = t.id; u.lastAtkT = this.time; u.comboIdx = (idx + 1) % (ch?.n || 1);
    u.swing = { t: t.id, phase: 'wind', ticks, back: Math.max(0, Math.round(tm.back * k / 1000 / DT)), idx, ranged, reach };
    this.fx.push({ kind: 'atk', id: u.id, target: t.id, idx, ranged, pointMs: Math.round(ticks * DT * 1000), speed: ch?.projSpeed || 28, x: u.x, z: u.z, x2: t.x, z2: t.z });
  }
  cancelSwing(u) {
    if (u.swing?.phase === 'wind') { u.attackTimer = 0; u.comboIdx = u.swing.idx; this.fx.push({ kind: 'atkCancel', id: u.id }); }
    u.swing = null;
  }
  // Returns true while the swing holds the unit in place.
  stepSwing(u) {
    const sw = u.swing;
    if (u.state === 'move' || (u.order && u.order.kind !== 'attack' && u.order.kind !== 'amove' && u.order.kind !== 'hold') || (u.attackTarget && u.attackTarget !== sw.t)) { this.cancelSwing(u); return false; } // new order cancels wind-up / backswing
    if (sw.phase === 'wind') {
      const t = this.units.get(sw.t);
      if (!t || t.state === 'dead' || dist(u, t) > sw.reach + 1.5 || untargetable(this, u.team, t)) { this.cancelSwing(u); return false; }
      u.rot = Math.atan2(t.x - u.x, t.z - u.z);
      if (--sw.ticks > 0) return true;
      this.releaseAttack(u, t, sw);
      sw.phase = 'back';
      if (sw.back <= 0) u.swing = null;
      return true;
    }
    const bt = this.units.get(sw.t);
    if (u.order?.kind !== 'hold' && (!bt || bt.state === 'dead' || dist(u, bt) > sw.reach + 0.3)) { u.swing = null; return false; } // backswing cancel: target left range -> chase at once
    if (--sw.back <= 0) u.swing = null;
    return true;
  }
  releaseAttack(u, t, sw) {
    const ch = getHero(u.heroId)?.chain || { n: 1, bonus: 0 }, final = sw.idx === ch.n - 1;
    const hit = { mult: final ? 1 + ch.bonus : 1, final, ch };
    if (!sw.ranged) return this.landBasic(u, t, hit);
    const d = dist(u, t) || 1, pid = ++this.projSeq;
    const x = u.x + (t.x - u.x) / d * 0.6, z = u.z + (t.z - u.z) / d * 0.6; // from the hand, a little in front
    this.effects.push({ type: 'aproj', pid, owner: u, target: t, x, z, speed: ch.projSpeed || 28, last: dist({ x, z }, t), hit, idx: sw.idx });
    this.fx.push({ kind: 'proj', pid, id: u.id, target: t.id, idx: sw.idx, x, z, speed: ch.projSpeed || 28 });
  }

  // Basic-attack chain (hero.chain): idx 0..n-1, last hit +bonus with knockback/slow. Ranged heroes fire a projectile.
  basicAttack(u, t) {
    const ch = !u.creep && getHero(u.heroId)?.chain;
    if (!ch) return autoAttack(this, u, t);
    if (u.chainTarget !== t.id || this.time - (u.lastAtkT || 0) > 2) u.comboIdx = 0;
    const idx = u.comboIdx || 0, final = idx === ch.n - 1, ranged = u.st.attackRange > 4;
    u.chainTarget = t.id; u.lastAtkT = this.time; u.comboIdx = (idx + 1) % ch.n;
    this.fx.push({ kind: 'atk', id: u.id, idx, ranged, x: u.x, z: u.z, x2: t.x, z2: t.z });
    const hit = { mult: final ? 1 + ch.bonus : 1, final, ch };
    if (ranged) this.effects.push({ type: 'aproj', owner: u, target: t, x: u.x, z: u.z, speed: ch.projSpeed || 28, last: dist(u, t), hit });
    else this.landBasic(u, t, hit);
  }
  landBasic(u, t, hit, pid) {
    if (t.state === 'dead' || u.state === 'dead') return;
    this.hitCtx = { basic: 1, ...(pid ? { pid } : {}), ...(hit.final ? { fin: 1 } : {}) };
    u.atkMult = hit.mult * androidBasicMul(this, u, t) * nhBasicMul(this, u, t); autoAttack(this, u, t); u.atkMult = 0; this.hitCtx = null;
    androidOnBasic(this, u, t); nhOnBasic(this, u, t); // Android form twist: cleave / chain / rockets / pierce / slam
    if (!hit.final || t.state === 'dead') return;
    if (hit.ch.slow) { t.slowPct = Math.max(t.slowPct || 0, hit.ch.slow); t.slowT = Math.max(t.slowT || 0, 1); }
    if (hit.ch.knock && !(t.creep && isBossDef(t.def))) {
      const d = dist(u, t) || 1;
      startDash(this, t, { x: t.x + (t.x - u.x) / d * hit.ch.knock, z: t.z + (t.z - u.z) / d * hit.ch.knock }, { style: 'knock', forced: true, speed: 26 });
    }
  }

  // Returns true when within `stopAt` of target.
  moveToward(u, p, stopAt) {
    if (u.rootUntil > this.time) return false; // rooted
    const dx = p.x - u.x, dz = p.z - u.z, d = Math.hypot(dx, dz);
    if (d <= stopAt) return true;
    const step = Math.min(u.st.speed * (1 - u.slowPct) * hasteMul(this, u) * runeMoveMul(this, u) * DT, d - stopAt);
    u.x = clamp(u.x + (dx / d) * step, 0, MAP_SIZE);
    u.z = clamp(u.z + (dz / d) * step, 0, MAP_SIZE);
    u.rot = Math.atan2(dx, dz);
    return d - step <= stopAt;
  }

  snapshot() {
    const r = v => Math.round(v * 100) / 100;
    return {
      t: 'snap', tick: this.tick,
      units: [...this.units.values()].map(u => ({
        id: u.id, ...(u.owner != null ? { owner: u.owner } : {}), heroId: u.heroId, team: u.team,
        x: r(u.x), z: r(u.z), rot: r(u.rot), hp: Math.round(u.hp), maxHp: u.maxHp, xp: Math.round(u.xp || 0),
        mp: Math.round(u.mp), maxMp: u.maxMp, state: u.state, ...(u.creep ? {} : { aps: r(1 / u.st.attackCd), ias: r(u.st.ias || 0) }),
        ...(u.creep ? {} : { cds: { Q: r(u.cds.Q), W: r(u.cds.W), E: r(u.cds.E), R: r(u.cds.R), ...(u.cds.D != null ? { D: r(u.cds.D), F: r(u.cds.F) } : {}) } }), lvl: u.lvl, // creeps: no cds (perf: snapshot size)
        ...(u.awakened ? { awakened: true, ...(u.revealUntil > this.time ? { reveal: 1 } : {}), awL: r(u.awakenUntil - this.time) } : {}), ...(u.form ? { form: u.form } : {}), ...(u.comboIdx != null ? { comboIdx: u.comboIdx } : {}), ...(u.ranks ? { skillPts: u.skillPts, ranks: { ...u.ranks }, evolved: evolvedOf(u) } : {}), ...(u.silenceUntil > this.time ? { silenced: true } : {}),
        ...(u.state === 'cast' && u.castSlot ? { cast: { slot: u.castSlot, phase: u.castPhase, castT: r(this.time - u.castStart) } } : {}),
        ...(u.stage != null ? { stage: u.stage, stack: u.stack } : {}),
        ...(u.creep && u.leashing ? { ret: 1 } : {}),
        ...(u.creep && (u.attackTarget || u.leashing) && u.camp?.leashR ? { cp: u.camp.id, cx: u.camp.x, cz: u.camp.z, lr: u.camp.leashR } : {}),
        ...statusSnap(this, u), ...nhSnap(this, u), ...runeUnitSnap(this, u), ...(u.legend && u.state !== 'dead' ? legendSnap(this, u) : {}),
        ...(u.creep ? {} : { ...(u.title ? { title: u.title } : {}), gold: Math.floor(u.gold), items: u.items, ...econSnap(this, u), ...tpSnap(this, u), at: [u.st.str, u.st.agi, u.st.int].map(v => Math.round(v || 0)), atB: u.attrB ? [u.attrB.str, u.attrB.agi, u.attrB.int] : [0, 0, 0], ...(u.stash?.length ? { stash: u.stash } : {}), secrets: u.secrets || [], charges: u.charges || {}, afk: !!u.afk, ...activesSnap(this, u) }),
      })),
      ...(() => { const pr = this.effects.filter(e => e.pid || e.type === 'proj'); return pr.length ? { prj: pr.map(e => e.pid ? { id: e.pid, o: e.owner.id, t: e.target.id, x: r(e.x), z: r(e.z) } : { id: e.sid, o: e.owner.id, x: r(e.x), z: r(e.z), sk: 1 }) } : {}; })(),
      fx: this.fx.splice(0), ...groundSnap(this), ...runesSnap(this), ...(this.wards?.length ? { wards: this.wards.map(w => ({ team: w.team, x: w.x, z: w.z, r: w.r, left: Math.round(w.until - this.time) })) } : {}), score: { ...this.score }, mode: modeSnap(this),
      ...(this.settings.duels ? { duel: duelSnap(this) } : {}),
    };
  }
}

export const MAP_INFO = { size: MAP_SIZE, bases: BASE };

// Active statuses for client status auras (VFX-MAP.md "Status auras"). Omitted when empty.
function statusSnap(g, u) {
  if (u.state === 'dead') return {};
  const s = statusList(g, u);
  if (u.stun > 0) s.push('stun');
  if (u.slowT > 0) s.push('slow');
  if (u.shield > 0) s.push('shield');
  if (u.counter > 0) s.push('counter');
  if (u.awakened) s.push('awaken');
  s.push(...nhStatuses(g, u));
  if (u.frozenUntil > g.time) s.push('frozen');
  if (u.exhaustUntil > g.time) s.push('exhaust');
  if (u.buffUntil > g.time) s.push('banner');
  if (u.overclockUntil > g.time) s.push('dmgUp');
  if (u.aura?.attackDmg) s.push('auraDmg');
  if (u.aura?.armor) s.push('auraArmor');
  if (u.aura?.hpRegen) s.push('auraRegen');
  s.push(...itemStatuses(g, u)); // items.js: dmgAmp, armorBreak, reflect, lsBurst, root, immune, invis, hot, atkSpd, recall, spellShield
  return s.length ? { sts: s } : {};
}
