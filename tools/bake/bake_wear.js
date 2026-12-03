import * as THREE from 'three';
import { Animal } from '/src/animal.js';
import { ITEMS, SPECIES } from '/src/data.js';
import { family, out, meta, log, scene, render, isolate, previewPNG, setEnv, ONLY } from './lib.js';
import * as BP from './bake_pets.js';
import * as PV from './bake_pet_views.js';

const ARGS = new URLSearchParams(location.search);
const K = +(ARGS.get('wk') || 20);
const QSTEP = +(ARGS.get('wa') || 8);
const QMIN = +(ARGS.get('wm') ?? 16);
const ONLY_ITEM = ARGS.get('wi');
const EXP = ARGS.get('wexp');
const SLOTS = ['outfit', 'neck', 'hat', 'face'];
export const WEARABLES = ITEMS.filter((i) => SLOTS.includes(i.slot))
  .sort((a, b) => SLOTS.indexOf(a.slot) - SLOTS.indexOf(b.slot));
const STAGES = ['baby', 'young', 'adult'];

const depthMat = new THREE.MeshBasicMaterial({ colorWrite: false });

export function occlude(a) {
  const mine = new Set();
  for (const o of a.wear) o.traverse((n) => mine.add(n));
  const saved = [];
  a.group.traverse((n) => {
    if (n.isMesh && !mine.has(n)) { saved.push([n, n.material]); n.material = depthMat; }
  });
  return () => { for (const [n, m] of saved) n.material = m; };
}

const q565 = (r, g, b) => (Math.round(r / 255 * 31) << 11) | (Math.round(g / 255 * 63) << 5) | Math.round(b / 255 * 31);
const un565 = (c) => [Math.round((c >> 11) * 255 / 31), Math.round(((c >> 5) & 63) * 255 / 63), Math.round((c & 31) * 255 / 31)];

function palette(hist, k) {
  const cols = [...hist.entries()].map(([c, w]) => ({ c, w, v: un565(c) }));
  if (cols.length <= k) return cols.map((x) => x.c);
  let boxes = [cols];
  while (boxes.length < k) {
    let bi = -1, bs = -1, bc = 0;
    boxes.forEach((b, i) => {
      if (b.length < 2) return;
      for (let ch = 0; ch < 3; ch++) {
        let lo = 255, hi = 0, w = 0;
        for (const x of b) { lo = Math.min(lo, x.v[ch]); hi = Math.max(hi, x.v[ch]); w += x.w; }
        const s = (hi - lo) * Math.sqrt(w);
        if (s > bs) { bs = s; bi = i; bc = ch; }
      }
    });
    if (bi < 0) break;
    const b = boxes[bi].sort((p, q) => p.v[bc] - q.v[bc] || p.c - q.c);
    let tot = 0; for (const x of b) tot += x.w;
    let acc = 0, cut = 1;
    for (let i = 0; i < b.length - 1; i++) { acc += b[i].w; cut = i + 1; if (acc >= tot / 2) break; }
    boxes.splice(bi, 1, b.slice(0, cut), b.slice(cut));
  }
  let cent = boxes.map((b) => { let w = 0, s = [0, 0, 0]; for (const x of b) { w += x.w; for (let i = 0; i < 3; i++) s[i] += x.v[i] * x.w; } return s.map((v) => v / w); });
  for (let it = 0; it < 10; it++) {
    const sum = cent.map(() => [0, 0, 0, 0]);
    for (const x of cols) {
      let bi = 0, bd = 1e9;
      cent.forEach((c, i) => { const d = (c[0] - x.v[0]) ** 2 + (c[1] - x.v[1]) ** 2 + (c[2] - x.v[2]) ** 2; if (d < bd) { bd = d; bi = i; } });
      for (let i = 0; i < 3; i++) sum[bi][i] += x.v[i] * x.w;
      sum[bi][3] += x.w;
    }
    cent = cent.map((c, i) => (sum[i][3] ? [sum[i][0] / sum[i][3], sum[i][1] / sum[i][3], sum[i][2] / sum[i][3]] : c));
  }
  const set = [];
  for (const c of cent) { let v = q565(c[0], c[1], c[2]) || 1; if (!set.includes(v)) set.push(v); }
  return set;
}

function toLevels(r) {
  const n = r.w * r.h, q = new Uint8Array(n);
  const q33 = new Uint8Array(n);
  for (let i = 0; i < n; i++) q33[i] = Math.min(32, Math.round(Math.round(r.a[i] * 255) / 8));
  for (let y = 0; y < r.h; y++) for (let x = 0; x < r.w; x++) {
    const i = y * r.w + x, v = q33[i];
    const flat = v > 0 && v < QMIN && x > 0 && y > 0 && x < r.w - 1 && y < r.h - 1
      && [i - 1, i + 1, i - r.w, i + r.w].every((j) => Math.abs(q33[j] - v) <= 2);
    if (flat) { q[i] = v; continue; }
    const c = Math.min(32, Math.round(v / QSTEP) * QSTEP);
    q[i] = c < QMIN ? 0 : c;
  }
  let x0 = r.w, y0 = r.h, x1 = -1, y1 = -1;
  for (let y = 0; y < r.h; y++) for (let x = 0; x < r.w; x++) if (q[y * r.w + x]) {
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
  }
  if (x1 < 0) return null;
  const w = x1 - x0 + 1, h = y1 - y0 + 1;
  const o = { x: x0, y: y0, w, h, q: new Uint8Array(w * h), c: new Uint16Array(w * h) };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const s = (y + y0) * r.w + x + x0, d = y * w + x;
    o.q[d] = q[s];
    o.c[d] = q[s] ? (q565(r.r[s], r.g[s], r.b[s]) || 1) : 0;
  }
  return o;
}

function encodeBlob(images, pal, npose) {
  const uniq = [...new Set(images.filter(Boolean))];
  let len = 4 + ((pal.length * 2 + 3) & ~3) + npose * 4;
  const offs = new Map();
  for (const im of uniq) { offs.set(im, len); len += (8 + im.w * im.h + im.q.reduce((n, q) => n + (q > 0 && q < 32 ? 1 : 0), 0) + 3) & ~3; }
  const buf = new ArrayBuffer(len), dv = new DataView(buf), u8 = new Uint8Array(buf);
  dv.setUint16(0, npose, true); dv.setUint16(2, pal.length, true);
  pal.forEach((c, i) => dv.setUint16(4 + i * 2, c, true));
  const po = 4 + ((pal.length * 2 + 3) & ~3);
  images.forEach((im, i) => dv.setUint32(po + i * 4, im ? offs.get(im) : 0, true));
  for (const im of uniq) {
    const o = offs.get(im);
    dv.setInt16(o, im.x, true); dv.setInt16(o + 2, im.y, true); dv.setUint16(o + 4, im.w, true); dv.setUint16(o + 6, im.h, true);
    const n = im.w * im.h;
    let part = o + 8 + n;
    for (let i = 0; i < n; i++) {
      const q = im.q[i];
      if (!q) u8[o + 8 + i] = 0;
      else if (q === 32) u8[o + 8 + i] = 1 + im.idx[i];
      else { u8[o + 8 + i] = 33 + im.idx[i]; u8[part++] = q; }
    }
  }
  return buf;
}

const NB = +(ARGS.get('wn') ?? 0);
function assign(images, pal) {
  const pv = pal.map(un565), memo = new Map();
  const err = (p, v) => Math.max(Math.abs(p[0] - v[0]), Math.abs(p[1] - v[1]), Math.abs(p[2] - v[2]));
  let sum = 0, cnt = 0, max = 0;
  for (const im of images) {
    if (!im || im.idx) continue;
    im.idx = new Uint8Array(im.w * im.h);
    for (let i = 0; i < im.idx.length; i++) {
      if (!im.q[i]) continue;
      const c = im.c[i], v = un565(c);
      let k = memo.get(c);
      if (k === undefined) {
        let bd = 1e9; k = 0;
        pv.forEach((p, j) => { const d = (p[0] - v[0]) ** 2 + (p[1] - v[1]) ** 2 + (p[2] - v[2]) ** 2; if (d < bd) { bd = d; k = j; } });
        memo.set(c, k);
      }
      let e = err(pv[k], v);
      if (NB) {
        const x = i % im.w, y = (i / im.w) | 0;
        for (const j of [x > 0 && im.q[i - 1] ? im.idx[i - 1] : -1, y > 0 && im.q[i - im.w] ? im.idx[i - im.w] : -1]) {
          if (j < 0 || j === k) continue;
          const ej = err(pv[j], v);
          if (ej <= e + NB) { k = j; e = ej; break; }
        }
      }
      const w = im.q[i] / 32; sum += e * w; cnt += w; if (e > max) max = e;
      im.idx[i] = k;
    }
  }
  return { mean: cnt ? sum / cnt : 0, max };
}

const TOL = +(ARGS.get('wt') || 0);
function close(a, b) {
  if (!TOL) return same(a, b);
  const x0 = Math.min(a.x, b.x), y0 = Math.min(a.y, b.y), x1 = Math.max(a.x + a.w, b.x + b.w), y1 = Math.max(a.y + a.h, b.y + b.h);
  let diff = 0, cnt = 0;
  for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
    const ia = (y - a.y) * a.w + x - a.x, ib = (y - b.y) * b.w + x - b.x;
    const ina = x >= a.x && x < a.x + a.w && y >= a.y && y < a.y + a.h, inb = x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
    const qa = ina ? a.q[ia] : 0, qb = inb ? b.q[ib] : 0;
    if (qa || qb) cnt++;
    if (Math.abs(qa - qb) > 8) { diff++; continue; }
    if (qa && qb) { const ca = un565(a.c[ia]), cb = un565(b.c[ib]); if (Math.max(Math.abs(ca[0] - cb[0]), Math.abs(ca[1] - cb[1]), Math.abs(ca[2] - cb[2])) > 40) diff++; }
  }
  return diff <= cnt * TOL;
}
const same = (a, b) => a === b || (a && b && a.x === b.x && a.y === b.y && a.w === b.w && a.h === b.h
  && a.q.every((v, i) => v === b.q[i]) && a.c.every((v, i) => v === b.c[i]));

function overlayNow(a, rd) { return toLevels(overlayRaw(a, rd)); }
export function overlayRaw(a, rd) {
  const glass = [];
  a.wear.forEach((o) => o.traverse((n) => { if (n.isMesh && n.material.transparent) glass.push(n); }));
  if (!glass.length) return rd();
  glass.forEach((n) => { n.visible = false; });
  const main = rd();
  const saved = [];
  a.group.traverse((n) => { if (n.isMesh && n.visible && !glass.includes(n)) saved.push([n, n.material]); });
  for (const [n] of saved) n.material = depthMat;
  const opaque = glass.map((n) => { const m = n.material; n.material = new THREE.MeshBasicMaterial({ color: m.color }); n.visible = true; return [n, m]; });
  const lens = rd();
  for (const [n, m] of opaque) { n.material.dispose(); n.material = m; }
  for (const [n, m] of saved) n.material = m;
  const op = opaque[0][1].opacity, n = main.w * main.h;
  for (let i = 0; i < n; i++) {
    const ga = lens.a[i] * op;
    if (ga <= 0) continue;
    const ma = main.a[i], oa = ga + ma * (1 - ga);
    for (const k of ['r', 'g', 'b']) main[k][i] = (lens[k][i] * ga + main[k][i] * ma * (1 - ga)) / oa;
    main.a[i] = oa;
  }
  return main;
}

const BASE = BP.POSES_BASE || BP.POSES;
const WALK = BP.POSES_WALK || [];
const WX = BP.POSES_WX || [], EXTRA = BP.POSES_EXTRA || [], GAME = BP.POSES_GAME || [];
const ALL = [...BASE, ...WALK, ...WX, ...EXTRA, ...GAME];
const NBASE = BASE.length;
function wearPoseList() {
  const reps = BP.wearPoses ? BP.wearPoses() : ALL.map(([n, sp]) => [n, sp, [n]]);
  return reps.filter(([n, spec]) => ALL.some((p) => p[0] === n) && !spec.ice && !(spec.view && spec.view !== 'home'))
    .map(([n, spec, names]) => ({ name: n, spec, idx: names.map((q) => ALL.findIndex((p) => p[0] === q)).filter((i) => i >= 0) }));
}
const setCam = (sp, st) => (BP.setCamera ? BP.setCamera(sp, st) : null);

const CAM_OFF = []; let CAM_TOTAL = 0;
for (const c of PV.PCAMS) { CAM_OFF.push(CAM_TOTAL); CAM_TOTAL += c.poses.length; }
function camPoseList(cam) {
  const groups = new Map();
  cam.poses.forEach((n, i) => {
    const spec = PV.camSpec(cam, n), g = BP.geomOf(n, spec);
    if (!groups.has(g)) groups.set(g, []);
    groups.get(g).push({ n, i, spec });
  });
  return [...groups.entries()].map(([g, m]) => {
    const rep = m.find((x) => x.n === g) || m[0];
    return { spec: rep.spec, idx: m.map((x) => x.i) };
  });
}

export function bakeWearFor(species, stage, poseName, camera = {}, items = null) {
  const spec = BP.POSES.find((p) => p[0] === poseName);
  if (!spec) throw new Error('no pose ' + poseName);
  const a = new Animal(species, stage, SPECIES[species].coats[0]);
  scene.add(a.group);
  const res = [];
  const restoreCam = camera.setup ? camera.setup() : null;
  for (const it of WEARABLES) {
    if (items && !items.includes(it.id)) continue;
    a.setWear({ [it.slot]: it.id });
    const unocc = occlude(a), unhide = isolate([a.group]);
    BP.pose(a, spec[1]);
    a.group.updateMatrixWorld(true);
    const o = overlayNow(a, camera.render || render);
    unhide(); unocc();
    res.push({ item: it.id, ...(o || { x: 0, y: 0, w: 0, h: 0, q: new Uint8Array(0), c: new Uint16Array(0) }) });
  }
  if (restoreCam) restoreCam();
  scene.remove(a.group);
  return res;
}

const CLUSTER = +(ARGS.get('wc') ?? 0);
function embed(im, b) {
  const w = b[2] - b[0], h = b[3] - b[1];
  const o = { x: b[0], y: b[1], w, h, q: new Uint8Array(w * h), c: new Uint16Array(w * h) };
  for (let y = 0; y < im.h; y++) for (let x = 0; x < im.w; x++) {
    const d = (y + im.y - b[1]) * w + x + im.x - b[0];
    o.q[d] = im.q[y * im.w + x]; o.c[d] = im.c[y * im.w + x];
  }
  return o;
}
function clusterImages(list) {
  const cl = [], area = (q) => (q[2] - q[0]) * (q[3] - q[1]);
  for (const im of list) {
    const b = [im.x, im.y, im.x + im.w, im.y + im.h];
    let best = null, bestR = 1e9;
    for (const c of cl) {
      const u = [Math.min(b[0], c.b[0]), Math.min(b[1], c.b[1]), Math.max(b[2], c.b[2]), Math.max(b[3], c.b[3])];
      const r = area(u) / Math.max(area(c.b), area(b));
      if (r < bestR) { bestR = r; best = c; }
    }
    if (best && bestR <= CLUSTER) { best.b = [Math.min(b[0], best.b[0]), Math.min(b[1], best.b[1]), Math.max(b[2], best.b[2]), Math.max(b[3], best.b[3])]; best.m.push(im); }
    else cl.push({ b, m: [im] });
  }
  const map = new Map();
  for (const c of cl) for (const im of c.m) map.set(im, c.m.length > 1 ? embed(im, c.b) : im);
  return map;
}

const cid = (s) => s.replace(/[^A-Za-z0-9]/g, '_').toUpperCase();
const KIND = (slot) => 'wear_' + slot;

for (const s of ['outfit', 'hat', 'face', 'neck']) meta('slot_WEAR_' + s.toUpperCase(), KIND(s));
meta('wearItems', WEARABLES.map((i) => i.id));
for (const s of ['outfit', 'hat', 'face', 'neck']) meta('external_' + KIND(s), true);

family('wear', 76, async () => {
  const t0 = performance.now();
  const poses = wearPoseList();
  let maxPx = 0, nGroups = 0, errSum = 0, errMax = 0, nImg = 0;
  for (const st of STAGES) {
    setCam('dog', st);
    for (const sp of Object.keys(SPECIES)) {
      if (ONLY && ONLY !== `${sp}:${st}`) continue;
      const a = new Animal(sp, st, SPECIES[sp].coats[0]);
      scene.add(a.group);
      for (const it of WEARABLES) {
        if (ONLY_ITEM && ONLY_ITEM !== it.id) continue;
        a.setWear({ [it.slot]: it.id });
        const unocc = occlude(a), unhide = isolate([a.group]);
        let imgs = new Array(ALL.length + CAM_TOTAL).fill(null);
        for (const p of poses) {
          BP.pose(a, p.spec);
          a.group.updateMatrixWorld(true);
          const o = overlayNow(a, render);
          for (const i of p.idx) imgs[i] = o;
          if (o && p.name === 'idle' && ARGS.get('wprev')) {
            const n = o.w * o.h, img = { w: o.w, h: o.h, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
            for (let i = 0; i < n; i++) { const [r, g, b] = un565(o.c[i]); img.r[i] = r; img.g[i] = g; img.b[i] = b; img.a[i] = o.q[i] / 32; }
            await previewPNG(`wear_${it.id}_${sp}_${st}_idle`, img);
          }
        }
        for (const [ci, cam] of PV.PCAMS.entries()) {
          const sti = STAGES.indexOf(st);
          if (!cam.stages.includes(sti)) continue;
          BP.setCamera('dog', st, cam.shot, cam.focus);
          for (const p of camPoseList(cam)) {
            BP.pose(a, p.spec, PV.camWhere(cam));
            a.group.updateMatrixWorld(true);
            const o = overlayNow(a, render);
            for (const i of p.idx) imgs[ALL.length + CAM_OFF[ci] + i] = o;
          }
        }
        setCam('dog', st);
        unhide(); unocc();
        const uniq = [];
        for (let i = 0; i < imgs.length; i++) {
          if (!imgs[i]) continue;
          const j = uniq.findIndex((u) => close(u, imgs[i]));
          if (j >= 0) imgs[i] = uniq[j]; else uniq.push(imgs[i]);
        }
        if (CLUSTER > 0) { const m = clusterImages(uniq); imgs = imgs.map((im) => (im ? m.get(im) : null)); }
        const hist = new Map();
        for (const im of new Set(imgs.filter(Boolean))) for (let i = 0; i < im.c.length; i++) if (im.q[i]) hist.set(im.c[i], (hist.get(im.c[i]) || 0) + im.q[i]);
        const pal = palette(hist, K);
        const err = assign(imgs, pal);
        errSum += err.mean; errMax = Math.max(errMax, err.max);
        for (const im of imgs) if (im) maxPx = Math.max(maxPx, im.w * im.h);
        nImg += new Set(imgs.filter(Boolean)).size;
        const blob = encodeBlob(imgs, pal, imgs.length);
        const group = `${KIND(it.slot)}:${it.id}:${sp}:${st}`;
        await out(`wear_${it.id}_${sp}_${st}`, group, blob);
        if (EXP) await post_exp(`${it.id}_${sp}_${st}`, blob);
        nGroups++;
      }
      scene.remove(a.group);
      log('wear', sp, st, Math.round(performance.now() - t0));
    }
  }
  if (BP.clearCamera) BP.clearCamera();
  setEnv(12, true, false);
  log('wear done', nGroups, 'groups,', nImg, 'images;', poses.length, 'skeletons of', ALL.length, 'poses; palette error mean', (errSum / Math.max(1, nGroups)).toFixed(2), 'max', errMax, 'maxpx', maxPx);

  const L = [];
  WEARABLES.forEach((it, i) => { if (ITEMS.indexOf(it) !== i) throw new Error('wearables must be the first items of data.js ITEMS (IT_* index)'); });
  L.push(`#define WEAR_ITEMS ${WEARABLES.length}`);
  L.push(`#define WEAR_WALK ${NBASE}`);
  L.push(`#define WEAR_WX ${NBASE + WALK.length}`);
  L.push(`#define WEAR_E ${NBASE + WALK.length + WX.length}`);
  L.push(`#define WEAR_G ${NBASE + WALK.length + WX.length + EXTRA.length}`);
  L.push(`#define WEAR_VIEW ${ALL.length}`);
  L.push('static const unsigned short wear_cam_off[' + PV.PCAMS.length + '] = { ' + CAM_OFF.join(', ') + ' };');
  L.push('static const unsigned short wear_group[WEAR_ITEMS][PET_SPECIES][PET_STAGES] = {');
  for (const it of WEARABLES) {
    const rows = Object.keys(SPECIES).map((sp) => '{ ' + STAGES.map((st) => `G_${cid(`${KIND(it.slot)}:${it.id}:${sp}:${st}`)}`).join(', ') + ' }');
    L.push(`    { ${rows.join(', ')} },`);
  }
  L.push('};');
  L.push(`#define WEAR_MAX_PX ${maxPx}`);
  if (!ONLY && !ONLY_ITEM) meta('cgen_wear', L);
});

async function verify(sp, st) {
  const poses = (ARGS.get('wp') || 'idle,eat_a,laugh_a,sleep').split(',');
  const sets = ARGS.get('wv') ? [ARGS.get('wv').split(',')] : WEARABLES.map((w) => [w.id]);
  const a = new Animal(sp, st, SPECIES[sp].coats[0]);
  scene.add(a.group);
  setCam('dog', st);
  const bg = [128, 128, 128];
  const over = (dst, r, qa) => { for (let i = 0; i < r.n; i++) { const al = qa ? r.q[i] / 32 : r.a[i]; if (al <= 0) continue; for (let k = 0; k < 3; k++) dst[k][i] = r.ch[k][i] * al + dst[k][i] * (1 - al); } };
  const full = (r) => ({ n: r.w * r.h, ch: [r.r, r.g, r.b], a: r.a });
  for (const pn of poses) {
    const spec = BP.POSES.find((p) => p[0] === pn)[1];
    for (const set of sets) {
      const worn = Object.fromEntries(set.map((id) => [ITEMS.find((i) => i.id === id).slot, id]));
      const shot = () => { const u = isolate([a.group]); a.group.updateMatrixWorld(true); const r = render(); u(); return r; };
      a.setWear(worn); BP.pose(a, spec); const T = shot();
      a.setWear({}); BP.pose(a, spec); const B = shot();
      const n = T.w * T.h, comp = [new Float32Array(n).fill(bg[0]), new Float32Array(n).fill(bg[1]), new Float32Array(n).fill(bg[2])];
      over(comp, { ...full(B), q: null }, false);
      for (const slot of SLOTS) {
        const id = worn[slot]; if (!id) continue;
        a.setWear({ [slot]: id }); const unocc = occlude(a);
        BP.pose(a, spec); const unh = isolate([a.group]); a.group.updateMatrixWorld(true); const O = overlayNow(a, render); unh(); unocc();
        const lv = O; if (!lv) continue;
        const ch = [0, 1, 2].map(() => new Float32Array(n)), q = new Uint8Array(n);
        for (let y = 0; y < lv.h; y++) for (let x = 0; x < lv.w; x++) {
          const d = (y + lv.y) * T.w + x + lv.x, c = un565(lv.c[y * lv.w + x]);
          q[d] = lv.q[y * lv.w + x]; ch[0][d] = c[0]; ch[1][d] = c[1]; ch[2][d] = c[2];
        }
        over(comp, { n, ch, q }, true);
      }
      const truth = [new Float32Array(n).fill(bg[0]), new Float32Array(n).fill(bg[1]), new Float32Array(n).fill(bg[2])];
      over(truth, { ...full(T), q: null }, false);
      let sum = 0, mx = 0, cnt = 0, bad = 0;
      for (let i = 0; i < n; i++) {
        const e = Math.max(Math.abs(truth[0][i] - comp[0][i]), Math.abs(truth[1][i] - comp[1][i]), Math.abs(truth[2][i] - comp[2][i]));
        if (T.a[i] > 0 || B.a[i] > 0) { sum += e; cnt++; if (e > 24) bad++; }
        if (e > mx) mx = e;
      }
      log('VERIFY', sp, st, pn, set.join('+'), 'mean', (sum / cnt).toFixed(2), 'max', mx.toFixed(0), 'px>24', bad);
      const x0 = 40, x1 = 280, y0 = 0, y1 = 240, w = x1 - x0, h = y1 - y0, S = 2;
      const img = { w: w * S * 3, h: h * S, r: new Float32Array(w * S * 3 * h * S), g: null, b: null, a: null };
      img.g = new Float32Array(img.r.length); img.b = new Float32Array(img.r.length); img.a = new Float32Array(img.r.length).fill(1);
      for (let y = 0; y < h * S; y++) for (let x = 0; x < w * S; x++) {
        const s = (y0 + (y / S | 0)) * T.w + x0 + (x / S | 0);
        for (let k = 0; k < 3; k++) {
          const arr = [img.r, img.g, img.b][k];
          arr[y * img.w + x] = truth[k][s];
          arr[y * img.w + w * S + x] = comp[k][s];
          arr[y * img.w + 2 * w * S + x] = Math.min(255, Math.abs(truth[k][s] - comp[k][s]) * 4);
        }
      }
      await previewPNG(`verify_${sp}_${st}_${pn}_${set.join('+')}`, img);
    }
  }
  scene.remove(a.group);
  if (BP.clearCamera) BP.clearCamera();
}
if (ARGS.get('wverify')) family('wverify', 77, async () => { const [sp, st] = (ONLY || 'dog:adult').split(':'); await verify(sp, st); });

async function post_exp(name, blob) {
  await fetch('/out/preview/exp_' + name + '.bin', { method: 'POST', body: blob });
}
