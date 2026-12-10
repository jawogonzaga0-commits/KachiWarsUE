import * as THREE from 'three';
import { EffectComposer } from 'three/examples/jsm/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/examples/jsm/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/examples/jsm/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/examples/jsm/postprocessing/OutputPass.js';
import { buildCity } from './world/city.js';

export const MAP = 120;
export const TEAM_COLOR = { A: 0xd7262e, B: 0x2f5bd6 };

let world = null, sun = null, cam = null, clock = 0;

export function safePixelRatio(maxPr = 1.5) {
  const ua = (typeof navigator !== 'undefined' && navigator.userAgent) || '';
  const isMac = /Macintosh|Mac OS X/i.test(ua) && !(typeof navigator !== 'undefined' && navigator.maxTouchPoints > 1);
  const dpr = (typeof devicePixelRatio === 'number' && devicePixelRatio > 0) ? devicePixelRatio : 1;
  const w = Math.max(1, innerWidth || 1280);
  const h = Math.max(1, innerHeight || 720);
  let cap = Math.min(maxPr, dpr);
  if (isMac && dpr >= 1.5) cap = Math.min(cap, 1.0);
  // Keep WebGL + bloom backing buffer within a crisp 1920x1200 viewport pixel budget on Retina / 4K / 5K Macs
  const fit = Math.min(1920 / w, 1200 / h, Math.sqrt((1920 * 1200) / (w * h)));
  return Math.max(0.5, Math.min(cap, fit));
}

// Dusk/night modern city arena. World coords 0..MAP on X and Z.
export function createScene(canvasParent) {
  const renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance' });
  renderer.setPixelRatio(safePixelRatio(1.5));
  renderer.setSize(innerWidth, innerHeight);
  // Perf: skip synchronous getProgramInfoLog checks in production (they stalled every first-use shader 50-200 ms).
  renderer.debug.checkShaderErrors = !!import.meta.env.DEV;
  // Perf: VFX/projectile code disposes its materials after each effect; in three.js that releases the shader program
  // when it was the last user, so the next identical effect re-links it (0.2-2.5 s stall on integrated GPUs).
  // Keep programs cached: material.dispose() becomes a no-op (material JS state is garbage-collected normally;
  // the set of distinct programs is small and bounded). Geometries/textures are still disposed as before.
  THREE.Material.prototype.dispose = function () {};
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = THREE.PCFSoftShadowMap;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.05;
  canvasParent.prepend(renderer.domElement);

  const scene = new THREE.Scene();
  scene.background = new THREE.Color(0x0c1326);
  scene.fog = new THREE.FogExp2(0x121a33, 0.0065);

  const camera = cam = new THREE.PerspectiveCamera(45, innerWidth / innerHeight, 0.5, 600);
  scene.add(new THREE.HemisphereLight(0x8fa6e0, 0x2a2230, 1.25));
  sun = new THREE.DirectionalLight(0xffd2b0, 1.6); // low dusk sun / city glow
  sun.castShadow = true;
  sun.shadow.mapSize.set(2048, 2048);
  sun.shadow.bias = -0.0004; sun.shadow.normalBias = 0.04; sun.shadow.radius = 3;
  Object.assign(sun.shadow.camera, { left: -45, right: 45, top: 45, bottom: -45, near: 1, far: 260 });
  scene.add(sun, sun.target);
  const rim = new THREE.DirectionalLight(0x4f78ff, 0.55); rim.position.set(-60, 40, 120); scene.add(rim);

  // Neon city environment for reflections (wet puddles, glass): a few emissive panels baked to PMREM.
  const envScene = new THREE.Scene(); envScene.background = new THREE.Color(0x05070d);
  for (const [c, x, y, z, w, h] of [[0xff2a3a, -8, 2, 4, 6, 3], [0x3fd6ff, 8, 3, -3, 5, 4], [0x2f5bd6, 0, 2, 9, 9, 3], [0xffc896, 0, 9, 0, 14, 1], [0xff2a3a, 6, 1.5, 8, 3, 2], [0x3fd6ff, -7, 1.5, -7, 6, 2]]) {
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ color: new THREE.Color(c).multiplyScalar(3), side: THREE.DoubleSide }));
    m.position.set(x, y, z); m.lookAt(0, 1, 0); envScene.add(m);
  }
  const pm = new THREE.PMREMGenerator(renderer);
  scene.environment = pm.fromScene(envScene, 0.02).texture; pm.dispose();
  scene.environmentIntensity = 0.45;

  world = buildCity(scene);

  const composer = new EffectComposer(renderer);
  composer.addPass(new RenderPass(scene, camera));
  const bloom = new UnrealBloomPass(new THREE.Vector2(innerWidth / 2, innerHeight / 2), 0.55, 0.45, 1.0);
  composer.addPass(bloom);
  composer.addPass(new OutputPass());
  const post = { render: () => composer.render() };

  const syncSize = () => {
    const w = Math.max(1, innerWidth), h = Math.max(1, innerHeight);
    renderer.setPixelRatio(safePixelRatio(1.5));
    renderer.setSize(w, h);
    composer.setSize(w, h);
    bloom.setSize(Math.max(1, Math.round(w / 2)), Math.max(1, Math.round(h / 2)));
    camera.aspect = Math.min(2.25, Math.max(1.25, w / h));
    camera.updateProjectionMatrix();
  };
  addEventListener('resize', syncSize);
  window.visualViewport?.addEventListener('resize', syncSize);
  document.addEventListener('fullscreenchange', () => setTimeout(syncSize, 120));
  document.addEventListener('webkitfullscreenchange', () => setTimeout(syncSize, 120));
  return { renderer, scene, camera, post, composer, bloom, sun };
}

export const spinners = [];
export function animateProps(dt) {
  clock += dt;
  for (const s of spinners) s.rotateY(dt * 8);
  world?.update(dt, clock);
  const t = cam?.userData.target;
  if (sun && t) { // shadow frustum follows the view for crisp shadows
    sun.target.position.set(t.x, 0, t.z);
    sun.position.set(t.x + 45, 70, t.z + 25);
  }
}
// Camera rig: follows own hero, edge/arrow pan, wheel zoom.
export class CameraRig {
  constructor(camera, dom) {
    this.camera = camera;
    this.target = new THREE.Vector3(MAP / 2, 0, MAP / 2);
    this.offset = new THREE.Vector3(0, Math.sin(THREE.MathUtils.degToRad(55)), Math.cos(THREE.MathUtils.degToRad(55))); // classic RTS pitch
    this.dist = 24;
    this.follow = true;
    this.keys = {};
    this.mouse = { x: innerWidth / 2, y: innerHeight / 2 };
    this.mouseIn = true;
    dom.addEventListener('wheel', (e) => {
      if (e.ctrlKey) { if (e.cancelable) e.preventDefault(); return; }
      this.dist = Math.min(66, Math.max(18, this.dist + Math.sign(e.deltaY) * 3));
    }, { passive: false });
    for (const ev of ['gesturestart', 'gesturechange', 'gestureend']) {
      document.addEventListener(ev, (e) => { if (e.cancelable) e.preventDefault(); }, { passive: false });
    }
    addEventListener('mousemove', (e) => { this.mouseIn = true; this.mouse.x = e.clientX; this.mouse.y = e.clientY; });
    document.addEventListener('mouseleave', () => { this.mouseIn = false; });
    addEventListener('blur', () => { this.mouseIn = false; this.keys = {}; });
    addEventListener('keydown', (e) => { this.keys[e.key] = true; if (e.code === 'Space' || e.key === 'F1') { if (e.key === 'F1') e.preventDefault(); this.follow = true; } });
    addEventListener('ka-focus-hero', () => { this.follow = true; });
    addEventListener('keyup', (e) => { this.keys[e.key] = false; });
  }
  update(dt, heroPos) {
    const sp = 40 * dt, m = 12;
    let dx = 0, dz = 0;
    if (this.keys.ArrowLeft || (this.mouseIn && this.mouse.x < m)) dx -= sp;
    if (this.keys.ArrowRight || (this.mouseIn && this.mouse.x > innerWidth - m)) dx += sp;
    if (this.keys.ArrowUp || (this.mouseIn && this.mouse.y < m)) dz -= sp;
    if (this.keys.ArrowDown || (this.mouseIn && this.mouse.y > innerHeight - m)) dz += sp;
    if (dx || dz) { this.follow = false; this.target.x += dx; this.target.z += dz; }
    else if (this.follow && heroPos) this.target.lerp(new THREE.Vector3(heroPos.x, 0, heroPos.z), Math.min(1, dt * 8));
    this.target.x = Math.min(MAP, Math.max(0, this.target.x));
    this.target.z = Math.min(MAP, Math.max(0, this.target.z));
    this.camera.position.copy(this.target).addScaledVector(this.offset, this.dist);
    this.camera.lookAt(this.target);
  }
}
