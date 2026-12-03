import * as THREE from 'three';
import { DEFAULT_EQUIP } from '/src/data.js';
import { world, scene, renderHi, setEnv, S2L, l2s, W, H, SS } from './lib.js';

export const BG_HEX = 0x191730;

export function meshesOf(obj) { const a = []; obj.traverse((o) => { if (o.isMesh) a.push(o); }); return a; }
function visibleInTree(o) { for (let p = o; p; p = p.parent) if (!p.visible) return false; return true; }

export function classify() {
  const all = meshesOf(world.room).filter(visibleInTree);
  const c = { wall: [], floor: [], rug: [], sky: [], statics: [], plant: [], wallLit: [], wallUnlit: [], bulbs: [], hands: [], furnLit: [], furnUnlit: [], glass: [], all };
  const slotOf = (m) => { for (const k of ['plant', 'wall', 'furn']) { for (let p = m; p; p = p.parent) if (p === world.slots[k]) return k; } return null; };
  const bulbMats = new Set(world.bulbs.map((b) => b.m));
  const handMeshes = new Set(); if (world.clockHands) for (const g of world.clockHands) for (const m of meshesOf(g)) handMeshes.add(m);
  for (const m of all) {
    const mat = m.material;
    if (mat === world.wallMat) { c.wall.push(m); continue; }
    if (mat === world.floorMat) { c.floor.push(m); continue; }
    if (mat === world.rugMat) { c.rug.push(m); continue; }
    if (mat.map === world.skyTex) { c.sky.push(m); continue; }
    const sl = slotOf(m);
    if (!sl) { c.statics.push(m); continue; }
    if (sl === 'plant') c.plant.push(m);
    else if (sl === 'wall') {
      if (handMeshes.has(m)) c.hands.push(m);
      else if (bulbMats.has(mat)) c.bulbs.push(m);
      else if (mat.isMeshBasicMaterial) c.wallUnlit.push(m);
      else c.wallLit.push(m);
    } else if (sl === 'furn') {
      if (mat.transparent) c.glass.push(m);
      else if (mat.isMeshBasicMaterial) c.furnUnlit.push(m);
      else c.furnLit.push(m);
    }
  }
  return c;
}

const matCache = new Map();
function idMat(code, side) {
  const k = code + '/' + side;
  if (!matCache.has(k)) {
    const col = new THREE.Color().setRGB((code * 4) / 255, 0, 0, THREE.SRGBColorSpace);
    matCache.set(k, new THREE.MeshBasicMaterial({ color: col, side }));
  }
  return matCache.get(k);
}
export function idPass(codes, hide, w, x0, bg = null) {
  const inRoom = new Set(meshesOf(world.room));
  const meshes = [...inRoom].filter(visibleInTree);
  const saved = [];
  for (const m of meshes) {
    saved.push([m, m.material, m.visible]);
    if (hide && hide.has(m)) { m.visible = false; continue; }
    m.material = idMat(codes.get(m) ?? 63, m.material.side);
  }
  const bgSave = scene.background; scene.background = null;
  const hi = renderHi(w, x0);
  scene.background = bgSave;
  for (const [m, mat, v] of saved) { m.material = mat; m.visible = v; }
  const n = hi.bw * hi.bh, id = new Uint8Array(n);
  for (let i = 0; i < n; i++) id[i] = hi.px[i * 4 + 3] < 128 ? 0 : Math.round(hi.px[i * 4] / 4);
  return { id, bw: hi.bw, bh: hi.bh, w };
}

export function colorPass(hide, w, x0, only) {
  const meshes = meshesOf(world.room).filter((m) => m.visible);
  const saved = [];
  for (const m of meshes) {
    const v = (!hide || !hide.has(m)) && (!only || only.has(m));
    if (!v) { saved.push([m, m.visible]); m.visible = false; }
  }
  const bgSave = scene.background; scene.background = null;
  const hi = renderHi(w, x0);
  scene.background = bgSave;
  for (const [m, v] of saved) m.visible = v;
  return hi;
}

export function down(hi) {
  const { px, bw, w } = hi, n = w * H, o = { w, h: H, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n), lin: new Float32Array(n) };
  const inv = 1 / (SS * SS);
  for (let y = 0; y < H; y++) for (let x = 0; x < w; x++) {
    let r = 0, g = 0, b = 0, a = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
      const i = ((y * SS + sy) * bw + x * SS + sx) * 4, al = px[i + 3] / 255;
      r += S2L[px[i]] * al; g += S2L[px[i + 1]] * al; b += S2L[px[i + 2]] * al; a += al;
    }
    const k = y * w + x;
    o.a[k] = a * inv;
    if (a > 0) { o.r[k] = l2s(r / a); o.g[k] = l2s(g / a); o.b[k] = l2s(b / a); o.lin[k] = (0.2126 * r + 0.7152 * g + 0.0722 * b) / a; }
  }
  return o;
}

export function extractLayer(colorHi, ids, want, plate, full, coverCodes) {
  const { px, bw } = colorHi, w = colorHi.w, n = w * H;
  const o = { w, h: H, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
  const inv = 1 / (SS * SS);
  for (let y = 0; y < H; y++) for (let x = 0; x < w; x++) {
    let r = 0, g = 0, b = 0, cnt = 0, cover = 0;
    for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
      const hi = (y * SS + sy) * bw + x * SS + sx, c = ids.id[hi];
      if (want.has(c)) { const i = hi * 4; r += S2L[px[i]]; g += S2L[px[i + 1]]; b += S2L[px[i + 2]]; cnt++; }
      if (coverCodes && coverCodes.has(c)) cover++;
    }
    const k = y * w + x, a = cnt * inv;
    let sh = 0;
    if (plate && !cover && plate.lin[k] > 1e-4) { sh = 1 - full.lin[k] / plate.lin[k]; sh = sh < 0.035 ? 0 : Math.min(0.85, sh); sh = 1 - Math.pow(1 - sh, 1 / 2.2); }
    if (cnt) { o.r[k] = l2s(r / cnt); o.g[k] = l2s(g / cnt); o.b[k] = l2s(b / cnt); }
    const at = a + sh * (1 - a);
    if (at > 0 && cnt) { const kk = a / at; o.r[k] *= kk; o.g[k] *= kk; o.b[k] *= kk; }
    o.a[k] = at;
  }
  return o;
}

export function cropImg(img, thr = 0.004, pad = 0, box = null) {
  let x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
  if (box) { [x0, y0, x1, y1] = box; }
  else for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) if (img.a[y * img.w + x] > thr) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
  if (x1 < 0) return { img: { w: 1, h: 1, r: new Float32Array(1), g: new Float32Array(1), b: new Float32Array(1), a: new Float32Array(1) }, x: 0, y: 0, empty: true };
  x0 = Math.max(0, x0 - pad); y0 = Math.max(0, y0 - pad); x1 = Math.min(img.w - 1, x1 + pad); y1 = Math.min(img.h - 1, y1 + pad);
  const w = x1 - x0 + 1, h = y1 - y0 + 1, o = { w, h, r: new Float32Array(w * h), g: new Float32Array(w * h), b: new Float32Array(w * h), a: new Float32Array(w * h) };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const s = (y + y0) * img.w + x + x0, d = y * w + x;
    o.r[d] = img.r[s]; o.g[d] = img.g[s]; o.b[d] = img.b[s]; o.a[d] = img.a[s];
  }
  return { img: o, x: x0, y: y0, empty: false };
}

export const DEF = { ...DEFAULT_EQUIP };
export function equipRoom(over) { world.applyRoom({ ...DEF, ...over }); }
export function envAt(h, asleep) { setEnv(h, !asleep, !!asleep); if (world.lampGlow) world.lampGlow.color.set('#FFE9B8'); for (const b of world.bulbs) b.m.color.copy(b.base); }
