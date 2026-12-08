// Grand layer (docs/SPEC-ATTRIBUTES-SHOPS.md section 4, docs/VFX-MAP.md "Grand layer"): anticipation -> release ->
// impact -> aftermath for every skill, textured basic-attack swings/projectiles/impacts, and level-scaled hero auras.
// All textures are from the owner's libraries (MonsterOrchard vfx + CC0 Brackeys bundle, see docs/ASSETS.md).
// Level tiers: 1-5 basic, 6-11 enhanced, 12-17 strong, 18 max.
import * as THREE from 'three';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { PAL, follow, boneOf, glyphOf } from './recipes.js';
import { getTex } from './system.js';

export const tierOf = (lvl) => (lvl >= 18 ? 3 : lvl >= 12 ? 2 : lvl >= 6 ? 1 : 0);

// Colour language + texture signature per hero (brand palette only, no yellow/gold).
// c: main, c2: accent, arc: melee swing mask, hit: impact flipbook, burst: skill impact flipbook, wake: projectile wake,
// aura: rising aura particle, up: aura particle stays upright (flat sprites like glyphs/wisps)
export const SIG = {
  'kachi-feudal':   { c: PAL.crimson, c2: PAL.white, arc: 'bSlashCres', hit: 'bHit', burst: 'bStarx', wake: 'petal', aura: 'petal', proj: 'bTrace' },
  'kachi-mage':     { c: PAL.cyan, c2: PAL.blue, arc: 'bTwirl', hit: 'bElec', burst: 'bElec', wake: 'glyph', aura: 'glyph', up: true, proj: 'bMagic' },
  'kachi-engineer': { c: PAL.cyan, c2: PAL.ice, arc: 'bSlashWide', hit: 'bZap', burst: 'bStarx', wake: 'ember', aura: 'star4', proj: 'bGlint' },
  'kachi-ranger':   { c: PAL.cyan, c2: PAL.ice, arc: 'bSlashArc', hit: 'bHit', burst: 'bStarx', wake: 'star4', aura: 'feather', proj: 'bTrace2' },
  'kachi-brawler':  { c: PAL.red, c2: PAL.cyan, arc: 'bSlashWide', hit: 'bImpact', burst: 'bElec', wake: 'ember', aura: 'ember', proj: 'bZap' },
  'kachi-shadow':   { c: PAL.violet, c2: PAL.royal, arc: 'bTwirl2', hit: 'bVortex', burst: 'bVortex', wake: 'wisp', aura: 'wisp', up: true, proj: 'bGlint6' },
};
const DEF = { c: PAL.crimson, c2: PAL.white, arc: 'bSlashWide', hit: 'bHit', burst: 'bStarx', wake: 'ember', aura: 'ember', proj: 'bGlint' };
const sigOf = (kind) => SIG[kind] || DEF;
const PLANE = new THREE.PlaneGeometry(1, 1);
const ASTRA = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './') + 'fx/astra/'; // Astra radial-rays mask
const BASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './') + 'vfx/';
const _w = new THREE.Vector3(), _s = new THREE.Sphere(new THREE.Vector3(), 3);

export class Grand {
  constructor(V, ctx, scene) {
    this.V = V; this.ctx = ctx; this.scene = scene; this.t = 0;
    // one pooled flash light, always in the scene (intensity 0 when idle) so the light count never changes
    this.lamp = new THREE.PointLight(0xffffff, 0, 16, 1.6); this.lamp.position.set(0, -50, 0); scene.add(this.lamp); this.lampFx = null;
    // screen-space speed lines for ultimates: the Astra radial-rays mask tinted with the hero colour
    const d = this.lines = document.createElement('div');
    Object.assign(d.style, { position: 'fixed', left: '-30vw', top: '-30vh', width: '160vw', height: '160vh', pointerEvents: 'none', zIndex: 5, opacity: 0,
      WebkitMaskImage: `url(${ASTRA}rays.webp)`, maskImage: `url(${ASTRA}rays.webp)`, WebkitMaskSize: '100% 100%', maskSize: '100% 100%', mixBlendMode: 'screen' });
    document.body.appendChild(d); this.linesT = 0; this.linesLife = 0;
  }
  warmObjs() { // swing-arc material variant (map + additive + double side), compiled at load
    return [new THREE.Mesh(PLANE, new THREE.MeshBasicMaterial({ map: getTex('bSlashArc'), transparent: true, depthWrite: false, side: THREE.DoubleSide, blending: THREE.AdditiveBlending }))];
  }
  view(id) { return this.ctx.units?.views.get(id); }
  tier(id) { return tierOf(this.view(id)?.lvl || 1); }

  // ---------- shared building blocks ----------
  light(p, color, peak, life = 0.35) { this.lamp.position.set(p.x, (p.y ?? 0) + 2.2, p.z); this.lamp.color.setHex(color); this.lampFx = { t: 0, life, peak }; }
  speedLines(color, life = 0.7) { this.lines.style.background = `radial-gradient(circle, rgba(255,255,255,0) 18%, #${new THREE.Color(color).getHexString()} 60%, #ffffff 100%)`; this.linesT = 0; this.linesLife = life; }
  flash(p, size, color = PAL.white, life = 0.12) { this.V.burst(p, { tex: 'bCore', n: 1, life, size: [size * 0.7, size * 1.3], color, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0 }); }
  glint(p, size, color, life = 0.2) { this.V.burst(p, { tex: 'bGlint6', n: 1, life, size: [size, size * 0.3], color, fadeIn: 0.01, fadeOut: 0.9, rotSpeed: 2 }); }
  flip(p, tex, size, color, life = 0.4, extra = {}) { this.V.burst(p, { tex, n: 1, life, size: [size * 0.8, size * 1.1], color, fadeIn: 0.01, fadeOut: 0.25, rotSpeed: 0, ...extra }); }
  sparks(p, color, n, sp = 8) { this.V.burst(p, { tex: 'ember', n: Math.round(n), life: [0.25, 0.55], size: [0.5, 0.05], speed: [sp * 0.4, sp], up: 0.5, acc: [0, -16, 0], drag: 1, color, fadeOut: 0.5 }); }
  ring(p, r, color, life = 0.45, tex = 'bRing', alpha = 1) { this.V.decal({ x: p.x, y: 0, z: p.z }, { tex, size: [r * 0.25, r * 2], life, color, ease: 'out', fadeIn: 0.02, fadeOut: 0.7, alpha }); }
  dust(p, r, n = 5) { this.V.burst({ x: p.x, y: 0.4, z: p.z }, { tex: 'bSmoke8', additive: false, n, radius: r * 0.4, life: [0.7, 1.1], size: [r * 0.6, r * 1.3], speed: [1, 2.4], up: 0.25, drag: 2, color: 0xb8c0d8, alpha: 0.5, fadeOut: 0.6, rotSpeed: 0.4 }); }

  // ---------- skills ----------
  // wind-up (charge-up): vortex flipbook gathering in the hand, sparks converging; R/F/D add a ground sigil + rising flares
  anticipation(f, rec) {
    const s = sigOf(f.heroId), V = this.V, t = Math.max(0.12, (f.ms || 250) / 1000), tier = this.tier(f.id);
    const big = f.slot === 'R' || f.slot === 'F' || f.slot === 'D', S = (1 + 0.15 * tier) * (f.slot === 'F' ? 1.5 : big ? 1.2 : 1);
    const hand = follow(this.ctx, f.id, 'hand'), feet = follow(this.ctx, f.id, 'feet');
    V.burst(hand, { tex: 'bVortex', n: 1, life: t + 0.08, size: [0.5 * S, 2.0 * S], color: s.c, fadeIn: 0.3, fadeOut: 0.25, rotSpeed: 0 });
    V.burst(hand, { tex: 'bCore', n: 1, life: t + 0.08, size: [0.4 * S, 1.4 * S], color: PAL.white, fadeIn: 0.5, fadeOut: 0.2, rotSpeed: 0 });
    V.emit(hand, { tex: 'star4', rate: 40 + 20 * tier, duration: t, radius: 1.6 * S, life: 0.22, size: [0.4, 0.05], speed: -6, up: 0, color: s.c2 });
    if (!big) return;
    V.decal(feet, { tex: 'bMagic', size: [1.2, 4.2 * S], life: t + 0.35, color: s.c, spin: 2.5, ease: 'out', alpha: 0.9, fadeIn: 0.1 });
    V.decal(feet, { tex: glyphOf(f.heroId), size: [1.5, 5.2 * S], life: t + 0.35, color: s.c2, spin: -1.2, ease: 'out', alpha: 0.6, fadeIn: 0.15 });
    V.emit(feet, { tex: 'bMuzzle', rate: 10, duration: t, radius: 1.8 * S, shape: 'ring', life: 0.3, size: [1.6 * S, 0.6], speed: 0, up: 1, y: 0.8, color: s.c, upright: true, rotSpeed: 0 });
    const p = feet(); if (p) this.light(p, s.c, 3 + 3 * S, t + 0.3);
  }
  // release + impact + aftermath at the impact moment (Actions.impact). at = impact point {x,z,x0,z0}
  release(f, rec, ab, at) {
    const s = sigOf(f.heroId), V = this.V, tier = this.tier(f.id), kind = ab?.kind || '';
    const big = f.slot === 'R' || f.slot === 'F' || f.slot === 'D', S = (1 + 0.15 * tier) * (f.slot === 'F' ? 1.6 : big ? 1.25 : 1) * (f.evo ? 1.2 : 1);
    const h = follow(this.ctx, f.id, 'hand')() || { x: f.x, y: 1.4, z: f.z }, hand = { x: h.x, y: h.y, z: h.z };
    // release flash in the hand (every cast)
    this.flash(hand, 2.2 * S); this.glint(hand, 2.6 * S, s.c, 0.22);
    V.burst(hand, { tex: 'bMuzzle', n: 2, life: 0.18, size: [1.4 * S, 2.4 * S], color: s.c, fadeIn: 0.01, fadeOut: 0.7, rotSpeed: 0, rot: Math.random() * 6 });
    const projectileKind = /skillshot|pull/.test(kind) && f.slot !== 'F'; // impact bloom comes on the projectile's hit
    if (!projectileKind) {
      const self = /self|ally/.test(ab?.targetType || '') || kind === 'stance';
      const p = self ? (follow(this.ctx, f.id, 'feet')() || { x: f.x, y: 0, z: f.z }) : { x: at.x, y: 0, z: at.z };
      const r = Math.max(1.6, Math.min(12, ab?.radius > 0.5 ? ab.radius : 2.5));
      this.impact({ x: p.x, y: 0, z: p.z }, s, S, r, big);
      if (kind === 'dash' || kind === 'backstab' || kind === 'blink') { // both ends
        const a = { x: at.x0 ?? f.x, y: 0, z: at.z0 ?? f.z }; this.ring(a, 2 * S, s.c, 0.35, 'bRingThin'); this.flash({ ...a, y: 1.1 }, 2.4 * S, s.c);
        V.burst({ ...a, y: 1 }, { tex: s.wake, n: 10 + 6 * tier, life: [0.4, 0.8], size: [0.5, 0.1], speed: [2, 5], up: 0.4, color: s.c, upright: !!s.up });
      }
    }
    if (big) { // ultimate: screen speed lines, lamp, aftermath ring + lingering embers
      this.speedLines(s.c, f.slot === 'F' ? 1.1 : 0.75);
      const p = projectileKind ? hand : { x: at.x, y: 0, z: at.z };
      this.light(p, s.c, 9 * S, 0.5);
      V.later(0.22, () => {
        this.ring(p, (ab?.radius || 4) * 1.1 * S, s.c2, 0.6, 'bRingThin', 0.8);
        V.burst({ x: p.x, y: 0.3, z: p.z }, { tex: 'bSmokeRing', n: 1, life: 0.8, size: [2 * S, 6 * S], color: s.c, alpha: 0.5, fadeOut: 0.7, rotSpeed: 0.3 });
        V.burst({ x: p.x, y: 0.4, z: p.z }, { tex: s.wake, n: 18 + 8 * tier, radius: (ab?.radius || 3) * 0.7, life: [0.9, 1.5], size: [0.5, 0.1], speed: [0.6, 1.6], up: 1, color: s.c, upright: !!s.up, alpha: 0.9 });
      });
    }
  }
  // layered ground impact: white core + hero flipbook + rays + double shockwave + sparks + dust + light
  impact(p, s, S, r, big) {
    const V = this.V, up = { x: p.x, y: (p.y || 0) + 1, z: p.z };
    this.flash(up, 1.8 * S, PAL.white, 0.12); // was 3.2: stacked skill impacts blew heroes out to white
    this.flip(up, s.burst, (big ? 4.8 : 3) * S, s.c, 0.4, { alpha: 0.75 });
    V.burst(up, { tex: 'bRays', n: 1, life: 0.22, size: [3 * S, 5 * S], color: s.c, alpha: 0.5, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0 });
    this.ring(p, r * 1.05, s.c, 0.45); V.later(0.07, () => this.ring(p, r * 0.75, PAL.white, 0.35, 'bRingThin'));
    this.sparks(up, s.c2, 10 * S, 9); this.sparks(up, s.c, 6 * S, 6);
    this.dust(p, Math.min(4, r * 0.7), big ? 7 : 4);
    if (big) this.flip(up, 'bElec', 5.5 * S, s.c2, 0.5);
    this.light(p, s.c, (big ? 7 : 3.5) * S, 0.3);
  }

  // ---------- basic attacks ----------
  // melee swing arc (textured mask on a plane in front of the hero, sweeping), bigger/brighter per level tier
  swing(id, step, delay) {
    this.V.later(Math.max(0, delay - 0.05), () => {
      const v = this.view(id); if (!v || v.dead || !v.root) return;
      const s = sigOf(v.kind), tier = tierOf(v.lvl || 1), S = (1 + 0.22 * tier) * (step?.fin ? 1.35 : 1);
      const spin = step?.m === 'spin';
      this.arc(v, spin ? 'bTwirl' : s.arc, s.c, 2.8 * S, 0.22 + 0.03 * tier, (Math.random() - 0.5) * 1.4, spin ? 9 : 4);
      if (tier >= 1) this.arc(v, spin ? 'bTwirl2' : s.arc, PAL.white, 2.1 * S, 0.16, (Math.random() - 0.5) * 1.0, spin ? 10 : 5);
      // weapon trail: the hero's signature inscription flashes off the blade (tier 1+), plus wake particles (tier 2+)
      if (tier >= 1) this.V.burst(follow(this.ctx, id, 'hand'), { tex: glyphOf(v.kind), n: 1, life: 0.3, size: [0.5, 1.1 + 0.25 * tier], color: s.c, fadeIn: 0.01, fadeOut: 0.6, rotSpeed: 4, alpha: 0.9 });
      if (tier >= 2) this.V.burst(follow(this.ctx, id, 'hand'), { tex: s.wake, n: 4 + 3 * tier, life: [0.25, 0.45], size: [0.4, 0.05], speed: [2, 4], up: 0.3, color: s.c, upright: !!s.up });
    });
  }
  arc(v, tex, color, size, life, tilt, sweep) {
    const mat = new THREE.MeshBasicMaterial({ map: getTex(tex), color, transparent: true, depthWrite: false, side: THREE.DoubleSide, blending: THREE.AdditiveBlending });
    const m = new THREE.Mesh(PLANE, mat), pivot = new THREE.Group(), g = new THREE.Group();
    m.rotation.x = -Math.PI / 2; m.renderOrder = 12; pivot.add(m); g.add(pivot);
    g.material = mat; // VfxSystem.custom disposes obj.material
    const r = v.root.rotation.y, p = v.root.position;
    g.position.set(p.x, 1.15, p.z); g.rotation.y = r + Math.PI; pivot.rotation.z = tilt; m.position.z = -0.55 * size * 0.5;
    const z0 = Math.random() * 0.6 - 0.3;
    this.V.custom(g, { life, fadeIn: 0.02, fadeOut: 0.6, place: (fx, env) => { const k = fx.t / fx.life; m.rotation.z = z0 + sweep * k * 0.18; g.scale.setScalar(size * (0.75 + 0.4 * (1 - (1 - k) ** 3))); mat.opacity = env; } });
  }
  // basic hit landed: melee or ranged impact, scaled by the attacker's level tier; crit at 18 = screen impact
  basicImpact(attackerId, p, fin, crit) {
    const v = this.view(attackerId); if (!v || v.creep) return false;
    const s = sigOf(v.kind), tier = tierOf(v.lvl || 1), S = (1 + 0.25 * tier) * (fin ? 1.4 : 1) * (crit ? 1.3 : 1), V = this.V;
    const up = { x: p.x, y: 1.2, z: p.z };
    this.flip(up, s.hit, 2.4 * S, s.c, 0.32);
    this.flash(up, 1.0 * S, PAL.white, 0.1); this.glint(up, 1.8 * S, s.c2, 0.16);
    this.sparks(up, s.c, 5 + 4 * tier + (fin ? 6 : 0), 6 + tier);
    if (tier >= 1 || fin) this.ring(p, 1.2 * S, s.c, 0.3, 'bRingThin', 0.85);
    if (tier >= 2) V.burst(up, { tex: 'bRays', n: 1, life: 0.16, size: [1.5 * S, 3.5 * S], color: s.c, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0 });
    if (tier >= 3 || fin) this.light(p, s.c, 2.5 * S, 0.2);
    if (crit) { this.flip(up, 'bStarx', 3.4 * S, PAL.crimson, 0.4); if (tier >= 3) this.speedLines(s.c, 0.35); }
    return tier;
  }
  // ranged basic/skill projectile head that follows getPos while alive(): white core, hero glint, wake sparkles;
  // tier >= 2 adds a spinning twirl, tier 3 a second sparkle stream
  projHead(kind, getPos, alive, tier, big) {
    const s = sigOf(kind), V = this.V, S = (1 + 0.2 * tier) * (big ? 1.6 : 1), dur = 4;
    V.emit(getPos, { local: true, alive, tex: 'bCore', rate: 35, duration: dur, life: 0.07, size: [0.8 * S, 0.6 * S], color: PAL.white, alpha: 0.7, fadeIn: 0, fadeOut: 0.5, rotSpeed: 0 });
    V.emit(getPos, { local: true, alive, tex: s.proj, rate: 40, duration: dur, life: 0.1, size: [1.9 * S, 1.4 * S], color: s.c, fadeIn: 0, rotSpeed: 5 });
    V.emit(getPos, { alive, tex: s.wake, rate: 45 + 25 * tier, duration: dur, life: [0.25, 0.5], size: [0.45 * S, 0.05], speed: 0.9, drag: 2, color: s.c2, upright: !!s.up, fadeOut: 0.7 });
    if (tier >= 1 && SIG[kind]) V.emit(getPos, { local: true, alive, tex: glyphOf(kind), rate: 16, duration: dur, life: 0.12, size: [1.3 * S, 1.6 * S], color: s.c, rotSpeed: 6, alpha: 0.85 }); // signature inscription on the shot
    if (tier >= 2) V.emit(getPos, { local: true, alive, tex: 'bTwirl', rate: 14, duration: dur, life: 0.14, size: [2.2 * S, 2.6 * S], color: s.c, rotSpeed: 14 });
    if (tier >= 3) V.emit(getPos, { alive, tex: 'star4', rate: 40, duration: dur, radius: 0.4, life: [0.2, 0.4], size: [0.6, 0.05], speed: 2, color: PAL.white });
  }
  projImpact(kind, p, tier, big) {
    const s = sigOf(kind), S = (1 + 0.2 * tier) * (big ? 1.7 : 1), up = { x: p.x, y: p.y ?? 1.2, z: p.z };
    this.flip(up, big ? s.burst : s.hit, 2.6 * S, s.c, 0.35);
    this.flash(up, 2 * S); this.glint(up, 2.2 * S, s.c2);
    this.sparks(up, s.c, 6 + 4 * tier, 7);
    if (big || tier >= 1) this.ring({ x: p.x, z: p.z }, 1.4 * S, s.c, 0.35, 'bRingThin');
    if (big) this.light(p, s.c, 5 * S, 0.3);
  }

  // ---------- level aura (every frame) ----------
  aura(dt) {
    const V = this.V, fr = globalThis.__kaFrustum;
    for (const [id, v] of this.ctx.units?.views || []) {
      if (v.creep || !v.model || v.dead || v.disposed || v.root.visible === false) continue; // hidden (invisible enemy): no aura giveaway
      const tier = tierOf(v.lvl || 1); if (!tier) continue;
      const p = v.root.position;
      if (fr) { _s.center.set(p.x, 1, p.z); if (!fr.intersectsSphere(_s)) continue; }
      const s = sigOf(v.kind), a = (v.gAura ??= { feet: 0, hand: 0, step: 0, flame: 0, flare: Math.random() * 2 });
      a.feet += dt * (4 + 3 * tier);
      for (; a.feet >= 1; a.feet--) V.burst({ x: p.x, y: 0.15, z: p.z }, { tex: s.aura, n: 1, radius: 0.75, shape: 'ring', life: [0.8, 1.2], size: [0.35 + 0.08 * tier, 0.08], speed: 1 + 0.3 * tier, up: 1, color: s.c, alpha: 0.85, upright: !!s.up });
      if (tier >= 2) {
        const b = boneOf(v, v.vfxHand || 'hand');
        if (b) { b.getWorldPosition(_w); a.hand += dt * 22;
          for (; a.hand >= 1; a.hand--) V.burst({ x: _w.x, y: _w.y, z: _w.z }, { tex: 'bCore', n: 1, life: 0.14, size: [0.7 + 0.2 * tier, 0.3], color: s.c, alpha: 0.9, fadeIn: 0.01, rotSpeed: 0 }); }
        if ((v.spd || 0) > 2) { a.step += dt * 10;
          for (; a.step >= 1; a.step--) V.burst({ x: p.x, y: 0.1, z: p.z }, { tex: 'ember', n: 2, radius: 0.35, life: [0.2, 0.4], size: [0.35, 0.04], speed: [1.5, 3], up: 0.6, acc: [0, -12, 0], color: s.c2 }); }
      }
      if (tier >= 3) {
        a.flame += dt * 14;
        for (; a.flame >= 1; a.flame--) V.burst({ x: p.x, y: 0.1, z: p.z }, { tex: 'flame', n: 1, radius: 0.85, shape: 'ring', life: [0.5, 0.8], size: [1.0, 0.3], speed: 1.5, up: 1, color: s.c, upright: true, fps: 24, alpha: 0.75 });
        if (!v.gHalo) {
          const alive = () => { const ok = !v.disposed && !v.dead && (v.lvl || 1) >= 18 && v.root.visible !== false; if (!ok) v.gHalo = null; return ok; };
          v.gHalo = V.decal(() => v.root.position, { tex: glyphOf(v.kind), size: [3, 3], life: 1e6, color: s.c, spin: 0.6, alpha: 0.5, fadeIn: 0.4, pulse: 0.5, alive });
        }
        a.flare -= dt;
        if (a.flare <= 0) { a.flare = 2.2; const c = { x: p.x, y: 1.5, z: p.z }; this.glint(c, 3, s.c, 0.35); this.ring(p, 2.2, s.c2, 0.5, 'bRingThin', 0.7); }
      }
    }
  }

  update(dt) {
    this.t += dt;
    const L = this.lampFx;
    if (L) { L.t += dt; const k = L.t / L.life; if (k >= 1) { this.lamp.intensity = 0; this.lampFx = null; } else this.lamp.intensity = L.peak * (k < 0.15 ? k / 0.15 : (1 - k) ** 2); }
    if (this.linesLife > 0) {
      this.linesT += dt; const k = this.linesT / this.linesLife;
      if (k >= 1) { this.linesLife = 0; this.lines.style.opacity = 0; }
      else { this.lines.style.opacity = (k < 0.12 ? k / 0.12 : 1 - (k - 0.12) / 0.88) * 0.85; this.lines.style.transform = `scale(${1.12 - 0.12 * k}) rotate(${(Math.random() - 0.5) * 3}deg)`; }
    }
    this.aura(dt);
  }
  dispose() { this.lines.remove(); this.scene.remove(this.lamp); }
}
