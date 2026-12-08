// Live2D-style animated splash: cut-out art on a subdivided plane, deformed in the vertex shader.
// Sway weight = procedural fallback (outer + lower silhouette); geometry moves with its UVs so cut-out edges never tear.
import * as THREE from 'three';
import { assetUrl } from '../asset-url.js';

const tl = new THREE.TextureLoader();
// cache-bust so newly generated splash art is picked up without a reload
const loadTex = (url) => new Promise((res) => tl.load(url + '?v=' + Date.now(), res, undefined, () => res(null)));

const VERT = /* glsl */`
uniform sampler2D uMask; uniform float uHasMask, uTime, uAct, uSlide; uniform vec2 uTilt;
varying vec2 vUv; varying float vSway;
#define TAU 6.2831853
void main(){
  vUv = uv; vec3 p = position;
  // mask: blurred (high mip) so the weight field is smooth; fallback = outer + lower silhouette
  float m = uHasMask > 0.5 ? textureLod(uMask, uv, 4.0).r
          : smoothstep(0.18, 0.42, abs(uv.x - 0.5)) * smoothstep(0.95, 0.55, uv.y) + smoothstep(0.35, 0.0, uv.y) * 0.5;
  float tip = smoothstep(0.85, 0.1, uv.y) * (0.6 + abs(uv.x - 0.5) * 1.6);   // stronger toward tips / outer edge
  float w = clamp(m * tip, 0.0, 1.0);
  float ph = uv.y * 2.2 - uv.x * 0.8;
  float sx = sin(uTime * TAU / 3.2 + ph) * 0.65 + sin(uTime * TAU / 2.0 + ph * 1.7 + 1.3) * 0.35;
  float sy = sin(uTime * TAU / 4.0 + ph * 1.3 + 0.7);
  float gust = 1.0 + 0.8 * pow(max(0.0, sin(uTime * TAU / 7.0)), 6.0);   // periodic wind gust
  p.x += sx * w * 0.035 * gust; p.y += sy * w * 0.012 * gust;
  vSway = w;
  // breathing: tiny vertical scale around the hips, chest lift
  float hip = -0.35; float br = sin(uTime * TAU / 3.6);
  float above = smoothstep(hip - 0.3, hip + 0.6, p.y);
  p.y += (p.y - hip) * above * br * 0.006;
  p.x *= 1.0 + above * smoothstep(0.9, 0.2, uv.y) * br * 0.004;
  // 2.5D parallax: lower body anchored, upper body + loose parts follow the mouse a little more
  p.xy += uTilt * vec2(0.06, 0.03) * (0.4 + uv.y * 0.6 + w);
  p.x -= uSlide * uSlide * (uv.x - 0.5) * -0.6;  // smear toward the trailing side while sliding in
  gl_Position = projectionMatrix * modelViewMatrix * vec4(p, 1.0);
}`;
const FRAG = /* glsl */`
uniform sampler2D uMap; uniform float uTime, uAct, uSlide; uniform vec3 uC1, uC2; uniform vec2 uTexel;
varying vec2 vUv; varying float vSway;
void main(){
  vec4 c = texture2D(uMap, vUv);           // premultiplied
  if (c.a < 0.004) discard;
  // rim = alpha falloff toward the cut-out edge
  float n = min(min(texture2D(uMap, vUv + vec2(uTexel.x * 6.0, 0.0)).a, texture2D(uMap, vUv - vec2(uTexel.x * 6.0, 0.0)).a),
                min(texture2D(uMap, vUv + vec2(0.0, uTexel.y * 6.0)).a, texture2D(uMap, vUv - vec2(0.0, uTexel.y * 6.0)).a));
  float rim = clamp(c.a - n, 0.0, 1.0);
  float d = vUv.x * 0.6 + vUv.y; float sweep = smoothstep(0.18, 0.0, abs(fract(uTime / 5.5) * 2.4 - 0.6 - d));
  vec3 rimCol = mix(uC1, uC2, smoothstep(0.3, 0.7, vUv.x));
  vec3 col = c.rgb + rimCol * rim * c.a * (0.55 + sweep * 1.6) + vec3(1.0) * sweep * 0.07 * c.a;
  col += mix(uC1, vec3(1.0), 0.5) * uAct * 0.5 * c.a;     // action flash
  // motion blur on reveal: average a few samples along x
  if (uSlide > 0.01) { vec4 b = vec4(0.0); for (int i = 1; i <= 6; i++) b += texture2D(uMap, vUv + vec2(float(i) * uSlide * 0.012, 0.0)); col = mix(col, b.rgb / 6.0, 0.6); c.a = mix(c.a, b.a / 6.0, 0.6); }
  gl_FragColor = vec4(col, c.a);
}`;

export async function buildSplash(id, c1, c2) {
  const f = id.replace(/^kachi-/, "");
  const map = await loadTex(assetUrl(`brand/splash/${f}.png`)), mask = null; // sway uses the built-in fallback; the PNG's own alpha is the cut-out
  if (!map) return null;
  map.colorSpace = THREE.SRGBColorSpace; map.premultiplyAlpha = true; map.anisotropy = 4; map.needsUpdate = true;
  const img = map.image, aspect = img.width / img.height;
  const H = 4.6, W = H * aspect;   // oversized: bleeds past the bottom of the card
  const geo = new THREE.PlaneGeometry(W, H, 48, 72); geo.translate(0, H / 2 - 0.95, 0);
  const mat = new THREE.ShaderMaterial({
    vertexShader: VERT, fragmentShader: FRAG, transparent: true, premultipliedAlpha: true, depthWrite: true,
    blending: THREE.CustomBlending, blendSrc: THREE.OneFactor, blendDst: THREE.OneMinusSrcAlphaFactor,
    uniforms: {
      uMap: { value: map }, uMask: { value: mask }, uHasMask: { value: mask ? 1 : 0 }, uTime: { value: 0 }, uAct: { value: 0 }, uSlide: { value: 1 },
      uTilt: { value: new THREE.Vector2() }, uC1: { value: new THREE.Color(c1) }, uC2: { value: new THREE.Color(c2) },
      uTexel: { value: new THREE.Vector2(1 / img.width, 1 / img.height) },
    },
  });
  const mesh = new THREE.Mesh(geo, mat); mesh.renderOrder = -1; mesh.frustumCulled = false;
  return mesh;
}
