import * as THREE from 'three';
import { World } from '/src/world.js';
import { DEFAULT_EQUIP, HUD_THEMES } from '/src/data.js';

export const TH = HUD_THEMES.hud_mochi;
export const W = 320, H = 240, SS = 4;
export const PLATE_W = 400;
const ARGS = new URLSearchParams(location.search);
export const ONLY = ARGS.get('only');
export const FAM = ARGS.get('fam');
export const arg = (k) => ARGS.get(k);

export const log = (...a) => { console.log(...a); };
export async function post(name, data) {
  const r = await fetch('/out/' + name, { method: 'POST', body: data });
  if (!r.ok) throw new Error('post failed ' + name);
}

export const S2L = new Float32Array(256);
for (let i = 0; i < 256; i++) { const c = i / 255; S2L[i] = c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4); }
export const l2s = (v) => { v = Math.max(0, Math.min(1, v)); return 255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * Math.pow(v, 1 / 2.4) - 0.055); };
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5].map((v) => (v + 0.5) / 16 - 0.5);
export function to565(r, g, b, x, y) {
  const d = BAYER[(y & 3) * 4 + (x & 3)];
  const R = Math.max(0, Math.min(31, Math.round(r / 255 * 31 + d)));
  const G = Math.max(0, Math.min(63, Math.round(g / 255 * 63 + d)));
  const B = Math.max(0, Math.min(31, Math.round(b / 255 * 31 + d)));
  return (R << 11) | (G << 5) | B;
}

export function encodeRGBA(img, x0, y0) {
  const n = img.w * img.h, pad = (4 - (n % 4)) % 4;
  const buf = new ArrayBuffer(12 + n * 2 + n + pad);
  const dv = new DataView(buf);
  dv.setUint16(0, 1, true); dv.setUint16(2, img.w, true); dv.setUint16(4, img.h, true);
  dv.setInt16(6, x0, true); dv.setInt16(8, y0, true); dv.setUint16(10, 0, true);
  const col = new Uint16Array(buf, 12, n), al = new Uint8Array(buf, 12 + n * 2, n);
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) {
    const i = y * img.w + x, a = Math.round(img.a[i] * 255);
    al[i] = a;
    col[i] = !a || img.r[i] < 0 ? 0 : (to565(img.r[i], img.g[i], img.b[i], x + x0, y + y0) || 1);
  }
  return buf;
}
export function encodeBG(img) {
  const n = img.w * img.h;
  const buf = new ArrayBuffer(12 + n * 2);
  const dv = new DataView(buf);
  dv.setUint16(0, 2, true); dv.setUint16(2, img.w, true); dv.setUint16(4, img.h, true);
  const col = new Uint16Array(buf, 12, n);
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) { const i = y * img.w + x; col[i] = to565(img.r[i], img.g[i], img.b[i], x, y); }
  return buf;
}
export function crop(img, pad = 0) {
  let x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) if (img.a[y * img.w + x] > 0.004) {
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
  }
  if (x1 < 0) return { img: { w: 1, h: 1, r: [0], g: [0], b: [0], a: [0] }, x: 0, y: 0 };
  x0 = Math.max(0, x0 - pad); y0 = Math.max(0, y0 - pad); x1 = Math.min(img.w - 1, x1 + pad); y1 = Math.min(img.h - 1, y1 + pad);
  const w = x1 - x0 + 1, h = y1 - y0 + 1;
  const out = { w, h, r: new Float32Array(w * h), g: new Float32Array(w * h), b: new Float32Array(w * h), a: new Float32Array(w * h) };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const s = (y + y0) * img.w + x + x0, d = y * w + x;
    out.r[d] = img.r[s]; out.g[d] = img.g[s]; out.b[d] = img.b[s]; out.a[d] = img.a[s];
  }
  return { img: out, x: x0, y: y0 };
}
export async function previewPNG(name, img) {
  const c = document.createElement('canvas'); c.width = img.w; c.height = img.h;
  const g = c.getContext('2d'), id = g.createImageData(img.w, img.h);
  for (let i = 0; i < img.w * img.h; i++) { id.data[i * 4] = img.r[i]; id.data[i * 4 + 1] = img.g[i]; id.data[i * 4 + 2] = img.b[i]; id.data[i * 4 + 3] = (img.a ? img.a[i] : 1) * 255; }
  g.putImageData(id, 0, 0);
  const blob = await new Promise((r) => c.toBlob(r, 'image/png'));
  await post('preview/' + name + '.png', blob);
}

const glCanvas = document.createElement('canvas');
const R = new THREE.WebGLRenderer({ canvas: glCanvas, antialias: false, alpha: true, preserveDrawingBuffer: true, premultipliedAlpha: false });
R.setPixelRatio(1);
R.shadowMap.enabled = true;
R.shadowMap.type = THREE.PCFSoftShadowMap;
R.setClearColor(0x000000, 0);
export const renderer = R;
const gl = R.getContext();
log('GL', gl.getParameter(gl.VERSION), (gl.getExtension('WEBGL_debug_renderer_info') && gl.getParameter(gl.getExtension('WEBGL_debug_renderer_info').UNMASKED_RENDERER_WEBGL)) || '');

export const world = new World(document.createElement('canvas'));
world.resize(W, H);
world.setMode('room');
world.applyRoom(DEFAULT_EQUIP);
export const scene = world.scene, cam = world.cam;
const BG = scene.background;

export function render(w = W) {
  R.setSize(w * SS, H * SS, false);
  cam.setViewOffset(W, H, 0, 0, w, H);
  cam.updateProjectionMatrix();
  R.render(scene, cam);
  const bw = w * SS, bh = H * SS, px = new Uint8Array(bw * bh * 4);
  gl.readPixels(0, 0, bw, bh, gl.RGBA, gl.UNSIGNED_BYTE, px);
  const n = w * H, out = { w, h: H, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n), lin: new Float32Array(n) };
  const inv = 1 / (SS * SS);
  for (let y = 0; y < H; y++) for (let x = 0; x < w; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < SS; sy++) {
      const row = (bh - 1 - (y * SS + sy)) * bw;
      for (let sx = 0; sx < SS; sx++) {
        const i = (row + x * SS + sx) * 4, al = px[i + 3] / 255;
        r += S2L[px[i]] * al; g += S2L[px[i + 1]] * al; b += S2L[px[i + 2]] * al; a += al;
      }
    }
    const o = y * w + x;
    out.a[o] = a * inv;
    if (a > 0) { out.r[o] = l2s(r / a); out.g[o] = l2s(g / a); out.b[o] = l2s(b / a); out.lin[o] = (0.2126 * r + 0.7152 * g + 0.0722 * b) / a; }
  }
  return out;
}

export function renderScene(sc, cm, size) {
  R.setSize(size * SS, size * SS, false);
  R.render(sc, cm);
  const bw = size * SS, px = new Uint8Array(bw * bw * 4);
  gl.readPixels(0, 0, bw, bw, gl.RGBA, gl.UNSIGNED_BYTE, px);
  const n = size * size, out = { w: size, h: size, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
  const inv = 1 / (SS * SS);
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < SS; sy++) {
      const row = (bw - 1 - (y * SS + sy)) * bw;
      for (let sx = 0; sx < SS; sx++) {
        const i = (row + x * SS + sx) * 4, al = px[i + 3] / 255;
        r += S2L[px[i]] * al; g += S2L[px[i + 1]] * al; b += S2L[px[i + 2]] * al; a += al;
      }
    }
    const o = y * size + x;
    out.a[o] = a * inv;
    if (a > 0) { out.r[o] = l2s(r / a); out.g[o] = l2s(g / a); out.b[o] = l2s(b / a); }
  }
  return out;
}

export function setEnv(hour, lightsOn, glow) {
  world.hour = -1;
  world.setEnv(hour, lightsOn, glow);
  world.lights = world.lightsT; world.sleepGlow = world.glowT;
  world.update(5);
}

const shotTarget0 = world.shotTarget;
world.shotTarget = function () {
  if (this.pet || !this.bakeH) return shotTarget0.call(this);
  this.pet = { height: this.bakeH };
  try { return shotTarget0.call(this); } finally { this.pet = null; }
};
export function setView(shot, h = 0, focus = [0, 0, 0], station = null) {
  world.shotName = shot;
  world.bakeH = h;
  world.pet = null;
  world.focusT.set(focus[0], focus[1], focus[2]); world.focus.copy(world.focusT);
  world.station = station;
  world.snapCam = true;
  world.update(5);
  return world.camOff * W;
}
export function renderHi(w = W, x0 = 0) {
  R.setSize(w * SS, H * SS, false);
  cam.setViewOffset(W, H, x0, 0, w, H);
  cam.updateProjectionMatrix();
  R.render(scene, cam);
  const bw = w * SS, bh = H * SS, px = new Uint8Array(bw * bh * 4), px2 = new Uint8Array(bw * bh * 4);
  gl.readPixels(0, 0, bw, bh, gl.RGBA, gl.UNSIGNED_BYTE, px);
  for (let y = 0; y < bh; y++) px2.set(px.subarray((bh - 1 - y) * bw * 4, (bh - y) * bw * 4), y * bw * 4);
  return { px: px2, bw, bh, w };
}
export const setBackground = (on) => { scene.background = on ? BG : null; };

export function isolate(keep) {
  const saved = [];
  for (const o of scene.children) {
    saved.push([o, o.visible]);
    if (!o.isLight && !keep.includes(o)) o.visible = false;
  }
  scene.background = null;
  return () => { for (const [o, v] of saved) o.visible = v; scene.background = BG; };
}

export function spriteOf(objs, plate) {
  const restore = isolate(objs);
  const only = render();
  restore();
  const full = render();
  const n = W * H;
  for (let i = 0; i < n; i++) {
    const pa = only.a[i];
    let sh = 0;
    if (pa < 0.01 && plate.lin[i] > 1e-4) {
      sh = 1 - full.lin[i] / plate.lin[i];
      sh = sh < 0.035 ? 0 : Math.min(0.85, sh);
    }
    const a = pa + sh * (1 - pa);
    if (a > 0) { const k = pa / a; only.r[i] *= k; only.g[i] *= k; only.b[i] *= k; }
    if (pa < 0.01 && sh > 0) only.r[i] = -1;
    only.a[i] = a;
  }
  return crop(only);
}

export function grab(size, draw) {
  const S = Math.ceil(size * 1.3) + 8, c = document.createElement('canvas'); c.width = c.height = S;
  const g = c.getContext('2d', { willReadFrequently: true });
  const cx = Math.floor(S / 2);
  draw(g, cx, cx);
  const id = g.getImageData(0, 0, S, S).data, n = S * S;
  const img = { w: S, h: S, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
  for (let i = 0; i < n; i++) { img.r[i] = id[i * 4]; img.g[i] = id[i * 4 + 1]; img.b[i] = id[i * 4 + 2]; img.a[i] = id[i * 4 + 3] / 255; }
  const cr = crop(img);
  return { img: cr.img, x: cr.x - cx, y: cr.y - cx };
}

const families = [];
export const state = {};
const manifest = [];
const metaOut = { manifest };
export const meta = (key, value) => { metaOut[key] = value; };
export function family(name, order, fn) { families.push({ name, order, fn }); }
export async function out(name, group, buf) { await post('raw/' + name + '.bin', buf); manifest.push({ name, group }); }

const META_ORDER = ['manifest', 'poses', 'foods', 'fonts', 'tints', 'petMeta', 'extra'];
export async function run() {
  await document.fonts.load(`900 12px "M PLUS Rounded 1c"`);
  await document.fonts.load(`800 12px "M PLUS Rounded 1c"`);
  await document.fonts.load(`700 12px "M PLUS Rounded 1c"`);
  const t0 = performance.now();
  for (const f of [...families].sort((a, b) => a.order - b.order)) {
    if (FAM && !FAM.split(',').includes(f.name)) continue;
    await f.fn();
    log('family', f.name, Math.round(performance.now() - t0));
  }
  const keys = [...META_ORDER.filter((k) => k in metaOut), ...Object.keys(metaOut).filter((k) => !META_ORDER.includes(k))];
  await post('manifest.json', JSON.stringify(Object.fromEntries(keys.map((k) => [k, metaOut[k]])), null, 1));
  log('BAKE DONE', Math.round(performance.now() - t0));
}
