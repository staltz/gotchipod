import * as THREE from 'three';
import { Animal } from '/src/animal.js';
import { family, out, meta, state, encodeRGBA, to565, previewPNG, render, setEnv, isolate, world, scene, renderer, S2L, l2s, W, H, ONLY, FAM, arg, log, setView, renderHi, post } from './lib.js';
import { classify, idPass, colorPass, down, extractLayer, cropImg, equipRoom, envAt, meshesOf, DEF } from './room_lib.js';
import { POSES, pose } from './bake_pets.js';

export const KF = [
  ['night_a', 3, 0], ['day', 12, 0], ['twi_a', 20.2, 0],
  ['night_s', 3, 1], ['dusk_s', 18.6, 1], ['twi_s', 20.2, 1],
];
const SEGS = [
  [[5.2, 8.5, 'night_a', 'day'], [16.5, 20.2, 'day', 'twi_a'], [20.2, 21.5, 'twi_a', 'night_a']],
  [[5.2, 8.5, 'night_s', 'day'], [16.5, 18.6, 'day', 'dusk_s'], [18.6, 20.2, 'dusk_s', 'twi_s'], [20.2, 21.5, 'twi_s', 'night_s']],
];
const KFH = Object.fromEntries(KF.map((k) => [k[0], k[1]]));

const HB = 1.064, HY = 1.462, HA = 1.909;
const AWAKE = ['night_a', 'day', 'twi_a'];
const stageViews = (id, o) => [['a', HA], ['y', HY], ['b', HB]].map(([s, h]) => ({ id: `${id}_${s}`, h, ...o }));
const indepViews = (id, o, h0 = HA) => [{ id: `${id}_a`, h: h0, indep: true, ...o }, { id: `${id}_y`, h: HY, alias: `${id}_a`, indep: true, ...o }, { id: `${id}_b`, h: HB, alias: `${id}_a`, indep: true, ...o }];
const X = (o) => ({ ext: true, ...o });
export const VIEWS = [
  { id: 'home_a', shot: 'home', h: HA },
  { id: 'home_y', shot: 'home', h: HY },
  { id: 'home_b', shot: 'home', h: HB },
  { id: 'bed_a', shot: 'home', h: HA, focus: [1.65, 0.25, -1.33] },
  { id: 'bed_y', shot: 'home', h: HY, focus: [1.65, 0.25, -1.33] },
  { id: 'bed_b', shot: 'home', h: HB, focus: [1.65, 0.25, -1.33] },
  { id: 'side_a', shot: 'side', h: HA },
  { id: 'side_y', shot: 'side', h: HY },
  { id: 'side_b', shot: 'side', h: HB },
  ...indepViews('x_wroom', X({ shot: 'wardrobe:room', station: 'wardrobe', fp: [-0.5, 0.15] })),
  ...stageViews('x_wclothes', X({ shot: 'wardrobe:clothes', station: 'wardrobe', fp: [-4.05, -0.55] })),
  ...stageViews('x_wacc', X({ shot: 'wardrobe:acc', station: 'wardrobe', fp: [-6.15, -0.45] })),
  ...indepViews('x_whud', X({ shot: 'wardrobe:hud', station: 'wardrobe', fp: [-9.08, -0.5] })),
  ...indepViews('x_sroom', X({ shot: 'shop:room', station: 'shop', fp: [0.5, 0.15] })),
  ...stageViews('x_sclothes', X({ shot: 'shop:clothes', station: 'shop', fp: [4.45, -0.55] })),
  ...stageViews('x_sacc', X({ shot: 'shop:acc', station: 'shop', fp: [6.55, -0.5] })),
  ...indepViews('x_shud', X({ shot: 'shop:hud', station: 'shop', fp: [8.8, -0.5] })),
  ...indepViews('x_wplant', X({ shot: 'plant', station: 'wardrobe', fp: [2.85, -2.0] })),
  ...indepViews('x_wwall', X({ shot: 'wall', station: 'wardrobe', fp: [1.3, -2.56] })),
  ...indepViews('x_wfurn', X({ shot: 'furn', station: 'wardrobe', fp: [-2.75, -1.95] })),
  ...indepViews('x_splant', X({ shot: 'plant', station: 'shop', fp: [2.85, -2.0] })),
  ...indepViews('x_swall', X({ shot: 'wall', station: 'shop', fp: [1.3, -2.56] })),
  ...indepViews('x_sfurn', X({ shot: 'furn', station: 'shop', fp: [-2.75, -1.95] })),
  ...indepViews('x_intro', X({ shot: 'intro', fp: [0, 0.2], kf: AWAKE, basket: true })),
  ...stageViews('x_close', X({ shot: 'close', fp: [0, 0.15], kf: AWAKE })),
  ...indepViews('x_name', X({ shot: 'name', fp: [0, 0.15], kf: AWAKE }), HB),
];
export const VIEW_NAMES = ['HOME', 'BED', 'SIDE', 'WROOM', 'WCLOTHES', 'WACC', 'WHUD', 'SROOM', 'SCLOTHES', 'SACC', 'SHUD', 'WPLANT', 'WWALL', 'WFURN', 'SPLANT', 'SWALL', 'SFURN', 'INTRO', 'CLOSE', 'NAME'];
meta('externalprefix', ['rfix:x_', 'rlit:x_']);

const ITEMS_PLANT = ['pl_fern', 'pl_monstera', 'pl_cactus', 'pl_sunflower'];
const ITEMS_WALL = ['wall_clock', 'wall_lights', 'wall_poster'];
const ITEMS_FURN = ['furn_lamp', 'furn_shelf', 'furn_toys'];
const WALLPAPERS = ['wp_peach', 'wp_mint', 'wp_sky', 'wp_night'];
const FLOORS = ['fl_oak', 'fl_tatami', 'fl_check'];
const RUGS = ['rug_cream', 'rug_flower', 'rug_star'];
const NONE = { plant: null, wall: null, furn: null };

const RUG_EXPOSURE = 0.7;
const GRID = 16;
const GW = W / GRID + 1, GH = H / GRID + 1;

function hdr(type, w, h, x, y) { const b = new ArrayBuffer(12); const dv = new DataView(b); dv.setUint16(0, type, true); dv.setUint16(2, w, true); dv.setUint16(4, h, true); dv.setInt16(6, x, true); dv.setInt16(8, y, true); return dv; }
const FMT = arg('fmt') || 'u565';
const EMPTY = () => encodeRGBA({ w: 1, h: 1, r: [0], g: [0], b: [0], a: [0] }, 0, 0);
const q8 = (v) => Math.max(0, Math.min(255, Math.round(v)));
function encPlanar(img, x0, y0, alpha) {
  const n = img.w * img.h, planes = alpha ? 4 : 3, len = 12 + n * planes, buf = new ArrayBuffer(len + ((4 - (len % 4)) % 4)), u = new Uint8Array(buf);
  u.set(new Uint8Array(hdr(alpha ? 5 : 6, img.w, img.h, x0, y0).buffer), 0);
  for (let i = 0; i < n; i++) { u[12 + i] = q8(img.r[i]); u[12 + n + i] = q8(img.g[i]); u[12 + 2 * n + i] = q8(img.b[i]); if (alpha) u[12 + 3 * n + i] = q8(img.a[i] * 255); }
  return buf;
}
function encRGBA(c) {
  if (c.empty) return EMPTY();
  if (FMT === 'p888') return encPlanar(c.img, c.x, c.y, true);
  if (FMT === 'u565') { const m = { ...c.img }; const nn = m.w * m.h; const f = (v, k) => Math.round(v / 255 * k) / k * 255; m.r = m.r.map((v) => f(v, 31)); m.g = m.g.map((v) => f(v, 63)); m.b = m.b.map((v) => f(v, 31)); return encodeRGBA(m, c.x, c.y); }
  return encodeRGBA(c.img, c.x, c.y);
}
function encPlane(img, x0, y0) {
  if (FMT === 'p888') return encPlanar(img, x0, y0, false);
  const n = img.w * img.h, buf = new ArrayBuffer(12 + n * 2 + ((4 - ((n * 2) % 4)) % 4)), dv = hdr(2, img.w, img.h, x0, y0);
  new Uint8Array(buf).set(new Uint8Array(dv.buffer), 0);
  const col = new Uint16Array(buf, 12, n);
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) { const i = y * img.w + x; col[i] = FMT === 'u565' ? ((Math.round(img.r[i] / 255 * 31) << 11) | (Math.round(img.g[i] / 255 * 63) << 5) | Math.round(img.b[i] / 255 * 31)) : to565(img.r[i], img.g[i], img.b[i], x + x0, y + y0); }
  return buf;
}
function encGain(g) {
  const n = GW * GH * 3, buf = new ArrayBuffer(12 + n + ((4 - (n % 4)) % 4)), u = new Uint8Array(buf);
  u.set(new Uint8Array(hdr(3, GW, GH, 0, 0).buffer), 0);
  for (let i = 0; i < n; i++) u[12 + i] = Math.max(0, Math.min(255, Math.round(g[i] * 128)));
  return buf;
}
function encMask(c) { if (c.empty) return EMPTY(); const m = { ...c.img, r: c.img.r.fill(0), g: c.img.g.fill(0), b: c.img.b.fill(0) }; return encodeRGBA(m, c.x, c.y); }

function gainField(lit, day, uniform) {
  const g = new Float32Array(GW * GH * 3), have = new Uint8Array(GW * GH);
  const w = lit.w;
  let tot = [0, 0, 0], totd = [0, 0, 0];
  for (let j = 0; j < GH; j++) for (let i = 0; i < GW; i++) {
    const s = [0, 0, 0], d = [0, 0, 0]; let n = 0;
    for (let y = Math.max(0, j * GRID - GRID / 2); y < Math.min(H, j * GRID + GRID / 2); y++) for (let x = Math.max(0, i * GRID - GRID / 2); x < Math.min(w, i * GRID + GRID / 2); x++) {
      const k = y * w + x; if (day.a[k] < 0.99 || lit.a[k] < 0.99) continue;
      s[0] += lit.r[k]; s[1] += lit.g[k]; s[2] += lit.b[k]; d[0] += day.r[k]; d[1] += day.g[k]; d[2] += day.b[k]; n++;
    }
    for (let c = 0; c < 3; c++) { tot[c] += s[c]; totd[c] += d[c]; }
    if (n >= 8) { have[j * GW + i] = 1; for (let c = 0; c < 3; c++) g[(j * GW + i) * 3 + c] = s[c] / Math.max(1, d[c]); }
  }
  const mean = [0, 1, 2].map((c) => (totd[c] ? tot[c] / totd[c] : 1));
  for (let j = 0; j < GH; j++) for (let i = 0; i < GW; i++) {
    const k = j * GW + i;
    if (uniform) { for (let c = 0; c < 3; c++) g[k * 3 + c] = mean[c]; continue; }
    if (have[k]) continue;
    let best = -1, bd = 1e9;
    for (let jj = 0; jj < GH; jj++) for (let ii = 0; ii < GW; ii++) if (have[jj * GW + ii]) { const d = (ii - i) ** 2 + (jj - j) ** 2; if (d < bd) { bd = d; best = jj * GW + ii; } }
    for (let c = 0; c < 3; c++) g[k * 3 + c] = best >= 0 ? g[best * 3 + c] : mean[c];
  }
  return { g, mean };
}

function probe(mat, fn) {
  const m = mat.map, c = mat.color.clone();
  mat.map = null; mat.color.set('#808080'); mat.needsUpdate = true;
  try { return fn(); } finally { mat.map = m; mat.color.copy(c); mat.needsUpdate = true; }
}

const hideNow = () => { const c = classify(); return new Set([...c.hands, ...c.glass]); };

const results = {};
function groundH(fp) {
  const pts = [];
  for (const ox of [-1.2, 0, 1.2]) for (const oz of [-0.7, 0, 0.7]) {
    const x = fp[0] + ox, z = fp[1] + oz, p = world.project(new THREE.Vector3(x, 0, z));
    pts.push([x, z, p.x, p.y]);
  }
  const A = Array.from({ length: 8 }, () => new Array(9).fill(0));
  for (const [x, z, sx, sy] of pts) {
    for (const r of [[x, z, 1, 0, 0, 0, -x * sx, -z * sx, sx], [0, 0, 0, x, z, 1, -x * sy, -z * sy, sy]]) {
      for (let i = 0; i < 8; i++) { for (let j = 0; j < 8; j++) A[i][j] += r[i] * r[j]; A[i][8] += r[i] * r[8]; }
    }
  }
  for (let i = 0; i < 8; i++) {
    let m = i; for (let k = i + 1; k < 8; k++) if (Math.abs(A[k][i]) > Math.abs(A[m][i])) m = k;
    [A[i], A[m]] = [A[m], A[i]];
    for (let k = i + 1; k < 8; k++) { const f = A[k][i] / A[i][i]; for (let j = i; j < 9; j++) A[k][j] -= f * A[i][j]; }
  }
  const c = new Array(8);
  for (let i = 7; i >= 0; i--) { let v = A[i][8]; for (let j = i + 1; j < 8; j++) v -= A[i][j] * c[j]; c[i] = v / A[i][i]; }
  let err = 0;
  for (const [x, z, sx, sy] of pts) { const w = c[6] * x + c[7] * z + 1; err = Math.max(err, Math.abs((c[0] * x + c[1] * z + c[2]) / w - sx), Math.abs((c[3] * x + c[4] * z + c[5]) / w - sy)); }
  return { c, err };
}
function anchorsOf(V) {
  const fp = V.fp || [0, 0.15];
  const pp = (x, y, z) => { const p = world.project(new THREE.Vector3(x, y, z)); return [Math.round(p.x), Math.round(p.y)]; };
  const bp = world.bedPos, bf = pp(bp.x, bp.y, bp.z), b1 = pp(bp.x + 1, bp.y, bp.z), f0 = pp(fp[0], 0, fp[1]), f1 = pp(fp[0] + 1, 0, fp[1]);
  const g = groundH(fp);
  return { petFeet: f0, bedFeet: bf, floorPx: f1[0] - f0[0], bedPx: b1[0] - bf[0], ground: g.c, groundErr: g.err, fp };
}
function basketLayers(x0) {
  const B = world.basket, cz = B.position.z;
  const mats = []; B.traverse((o) => { if (o.isMesh) mats.push(o.material); });
  renderer.localClippingEnabled = true;
  const clip = (plane) => { for (const m of mats) { m.clippingPlanes = plane ? [plane] : null; m.needsUpdate = true; } };
  const back = new THREE.Plane(new THREE.Vector3(0, 0, -1), cz), front = new THREE.Plane(new THREE.Vector3(0, 0, 1), -cz);
  const bg = scene.background; scene.background = null;
  const roomVis = world.room.visible;
  const bodyVis = (v) => { B.children.forEach((c) => { if (c !== world.blanket) c.visible = v; }); };
  const grab1 = () => renderHi(320, x0);
  B.visible = false; const plate = down(grab1());
  B.visible = true; bodyVis(true); world.blanket.visible = true; clip(null); const full = down(grab1());
  world.room.visible = false;
  const hit = (hi) => { const n = hi.bw * hi.bh, id = new Uint8Array(n); for (let i = 0; i < n; i++) id[i] = hi.px[i * 4 + 3] >= 128 ? 1 : 0; return id; };
  world.blanket.visible = false; clip(back); const hB = grab1();
  clip(front); const hF = grab1();
  bodyVis(false); world.blanket.visible = true; clip(null); const hL = grab1();
  const iB = hit(hB), iF = hit(hF), iL = hit(hL);
  const cover = new Uint8Array(iB.length);
  const mk = (self, other) => { const id = new Uint8Array(self.length); for (let i = 0; i < id.length; i++) id[i] = self[i] ? 40 : other[i] ? 41 : 0; return { id, bw: hB.bw }; };
  const any = new Uint8Array(iB.length); for (let i = 0; i < any.length; i++) any[i] = iB[i] | iF[i] | iL[i];
  const idB = mk(iB, any), idF = mk(iF, any), idL = mk(iL, any);
  const W2 = new Set([40, 41]);
  const out3 = {
    back: cropImg(extractLayer(hB, idB, new Set([40]), plate, full, W2), 0.004, 0),
    blanket: cropImg(extractLayer(hL, idL, new Set([40])), 0.004, 0),
    front: cropImg(extractLayer(hF, idF, new Set([40])), 0.004, 0),
  };
  world.room.visible = roomVis; clip(null); B.visible = false; bodyVis(true); world.blanket.visible = true; scene.background = bg;
  return out3;
}

async function bakeView(V, done) {
  if (V.alias) {
    const off = Math.round(setView(V.shot, V.h || 0, V.focus || [0, 0, 0], V.station || null));
    log('room view', V.id, '(alias of', V.alias + ')', 'cam', world.camPos.x.toFixed(3), world.camPos.y.toFixed(3), world.camPos.z.toFixed(3));
    return { ...done[V.alias], off, ...anchorsOf(V) };
  }
  const t0 = performance.now();
  const off = Math.round(setView(V.shot, V.h || 0, V.focus || [0, 0, 0], V.station || null));
  const x0 = off + (V.dx || 0);
  const R = { off, x0 };
  if (arg('vprev')) {
    equipRoom({}); envAt(12, 0);
    if (V.basket) world.basket.visible = true;
    const im = down(colorPass(null, 320, x0)); for (let i = 0; i < im.a.length; i++) im.a[i] = 1;
    await previewPNG('view_' + V.id, im);
    if (V.basket) world.basket.visible = false;
  }
  const kfNames = KF.map((k) => k[0]);
  log('room view', V.id, 'offset', off, 'cam', world.camPos.x.toFixed(3), world.camPos.y.toFixed(3), world.camPos.z.toFixed(3));

  const items = [{ slot: null, id: null }];
  for (const [slot, list] of [['plant', ITEMS_PLANT], ['wall', ITEMS_WALL], ['furn', ITEMS_FURN]]) for (const id of list) items.push({ slot, id });
  for (const it of items) {
    equipRoom(it.slot ? { ...NONE, [it.slot]: it.id } : NONE);
    envAt(12, 0);
    const c = it.c = classify();
    const codes = new Map(), hide = new Set();
    for (const m of c.wall) codes.set(m, 1); for (const m of c.floor) codes.set(m, 2); for (const m of c.rug) codes.set(m, 3);
    for (const m of c.sky) codes.set(m, 4); for (const m of c.statics) codes.set(m, 5);
    for (const m of c.plant) codes.set(m, 6); for (const m of c.wallLit) codes.set(m, 7); for (const m of c.wallUnlit) codes.set(m, 8);
    c.bulbs.forEach((m) => codes.set(m, 20 + world.bulbs.findIndex((b) => b.m === m.material)));
    for (const m of c.furnLit) codes.set(m, 9); for (const m of c.furnUnlit) codes.set(m, 10);
    for (const m of c.hands) hide.add(m); for (const m of c.glass) hide.add(m);
    it.ids = idPass(codes, hide, 320, x0);
    it.hideSet = new Set([...c.hands, ...c.glass]);
    if (c.glass.length) { const g = new Map(c.glass.map((m) => [m, 12])); for (const m of c.all) if (!g.has(m)) codes.set(m, 63); it.gids = idPass(new Map([...codes, ...g]), new Set(c.hands), 320, x0); }
    it.bulbIds = c.bulbs.map((m) => 20 + world.bulbs.findIndex((b) => b.m === m.material));
  }
  const base = items[0];

  equipRoom(NONE); envAt(12, 0);
  const planeSet = (c) => new Set([...c.wall, ...c.floor, ...c.rug]);
  const dayPlanes = {};
  const planeRender = (which) => { const c = classify(); const set = new Set(which === 'all' ? [...c.wall, ...c.floor, ...c.rug] : c[which]); return down(colorPass(null, 320, x0, set)); };
  const fixAssets = [];
  const wallImgs = [], floorImgs = [], rugImgs = [];
  let yb = -1;
  for (const id of WALLPAPERS) { equipRoom({ ...NONE, wallpaper: id }); envAt(12, 0); wallImgs.push(planeRender('wall')); }
  for (const id of FLOORS) { equipRoom({ ...NONE, floor: id }); envAt(12, 0); floorImgs.push(planeRender('floor')); }
  for (const id of RUGS) { equipRoom({ ...NONE, rug: id }); envAt(12, 0); world.rugMat.color.setScalar(RUG_EXPOSURE); rugImgs.push(planeRender('rug')); world.rugMat.color.setScalar(1); }
  equipRoom(NONE); envAt(12, 0);
  const wallBox = (() => { let y1 = -1; const a = wallImgs[0]; for (let y = 0; y < H; y++) for (let x = 0; x < 320; x++) if (a.a[y * 320 + x] > 0) y1 = Math.max(y1, y); return y1; })();
  const floorBox = (() => { let y0 = H; const a = floorImgs[0]; for (let y = 0; y < H; y++) for (let x = 0; x < 320; x++) if (a.a[y * 320 + x] > 0) y0 = Math.min(y0, y); return y0; })();
  R.wallRows = [0, wallBox]; R.floorRows = [floorBox, H - 1];
  const opaque = (img, box) => ({ ...cropImg({ ...img, a: img.a.map((v) => (v > 0 ? 1 : 0)) }, 0.5, 0, box), });
  const wallBoxFull = [0, 0, 319, wallBox], floorBoxFull = [0, floorBox, 319, H - 1];
  for (const im of wallImgs) fixAssets.push(['wall', encPlane(...(() => { const c = cropImg(im, 0.001, 0, wallBoxFull); return [c.img, c.x, c.y]; })())]);
  for (const im of floorImgs) fixAssets.push(['floor', encPlane(...(() => { const c = cropImg(im, 0.001, 0, floorBoxFull); return [c.img, c.x, c.y]; })())]);
  for (const im of rugImgs) { const c = cropImg(im, 0.004, 1); fixAssets.push(['rug', encRGBA(c)]); }
  const dayWall = wallImgs[0], dayFloor = floorImgs[0];
  equipRoom(NONE); envAt(12, 0);
  const rugDim = () => { world.rugMat.color.setScalar(RUG_EXPOSURE); try { return planeRender('rug'); } finally { world.rugMat.color.setScalar(1); } };
  const dayRugProbe = rugDim();

  {
    const sky = new Float32Array(320 * H);
    const ids = base.ids;
    const m = { w: 320, h: H, r: new Float32Array(320 * H), g: new Float32Array(320 * H), b: new Float32Array(320 * H), a: new Float32Array(320 * H) };
    for (let y = 0; y < H; y++) for (let x = 0; x < 320; x++) { let n = 0; for (let sy = 0; sy < 4; sy++) for (let sx = 0; sx < 4; sx++) if (ids.id[(y * 4 + sy) * ids.bw + x * 4 + sx] === 4) n++; m.a[y * 320 + x] = n / 16; }
    const c = cropImg(m, 0.004, 1);
    fixAssets.push(['sky', encMask(c)]);
    const P = (u, v) => { const p = world.project(new THREE.Vector3(-0.95 - 0.67 + (u / 128) * 1.34, 1.95 + 0.67 - (v / 128) * 1.34, -2.588)); return [p.x - (V.dx || 0), p.y]; };
    const p00 = P(0, 0), p10 = P(128, 0), p01 = P(0, 128);
    R.sky = { x: p00[0], y: p00[1], ux: (p10[0] - p00[0]) / 128, uy: (p10[1] - p00[1]) / 128, vx: (p01[0] - p00[0]) / 128, vy: (p01[1] - p00[1]) / 128 };
  }

  const unlit = {};
  {
    const day = (it, ids, codes) => { equipRoom(it.slot ? { ...NONE, [it.slot]: it.id } : NONE); envAt(12, 0); const hi = colorPass(hideNow(), 320, x0); return extractLayer(hi, ids, new Set(codes)); };
    const byId = Object.fromEntries(items.slice(1).map((it) => [it.id, it]));
    unlit.poster = cropImg(day(byId.wall_poster, byId.wall_poster.ids, [8]));
    unlit.clock = cropImg(day(byId.wall_clock, byId.wall_clock.ids, [8]));
    unlit.lamp = cropImg(day(byId.furn_lamp, byId.furn_lamp.ids, [10]));
    equipRoom({ ...NONE, wall: 'wall_lights' }); envAt(12, 0);
    const it = byId.wall_lights, hi = colorPass(hideNow(), 320, x0);
    unlit.bulbs = it.bulbIds.map((code) => cropImg(extractLayer(hi, it.ids, new Set([code])), 0.004, 0));
    unlit.cord = cropImg(day(byId.wall_lights, byId.wall_lights.ids, [8]));
    equipRoom({ ...NONE, wall: 'wall_clock' }); envAt(12, 0);
    const pr = (x, y) => { const p = world.project(new THREE.Vector3(1.3 + x, 2.25 + y, -2.56 + 0.05)); return [p.x - (V.dx || 0), p.y]; };
    const c0 = pr(0, 0), cx = pr(1, 0), cy = pr(0, 1);
    R.clock = { x: c0[0], y: c0[1], ax: cx[0] - c0[0], ay: cx[1] - c0[1], bx: cy[0] - c0[0], by: cy[1] - c0[1] };
    R.bulbPhase = world.bulbs.length ? [] : [];
    equipRoom({ ...NONE, wall: 'wall_lights' }); envAt(12, 0);
    R.bulbPhase = world.bulbs.map((b) => b.base.r * 9);
  }
  fixAssets.push(['poster', encRGBA(unlit.poster)], ['lamp', encRGBA(unlit.lamp)], ['clock', encRGBA(unlit.clock)], ['cord', encRGBA(unlit.cord)]);
  for (const b of unlit.bulbs) fixAssets.push(['bulb', encRGBA(b)]);
  R.nBulbs = unlit.bulbs.length;
  R.nMess = world.messes.length;
  R.bulbRects = unlit.bulbs.map((b) => [b.x, b.y, b.img.w, b.img.h]);
  R.lampRect = [unlit.lamp.x, unlit.lamp.y, unlit.lamp.img.w, unlit.lamp.img.h];

  {
    equipRoom(NONE); envAt(12, 0);
    world.messes.forEach((m) => { m.visible = false; });
    const planeLo = down(colorPass(null, 320, x0));
    R.mess = [];
    for (let i = 0; i < world.messes.length; i++) {
      const m = world.messes[i];
      m.visible = true;
      const meshes = meshesOf(m), codes = new Map(), c = classify();
      for (const q of c.all) codes.set(q, 63); for (const q of meshes) codes.set(q, 30);
      const ids = idPass(codes, null, 320, x0);
      const hi = colorPass(null, 320, x0);
      const lo = down(hi);
      m.visible = false;
      const plate = down(colorPass(null, 320, x0));
      m.visible = true;
      const lay = cropImg(extractLayer(hi, ids, new Set([30]), plate, lo, new Set([30])), 0.004, 0);
      m.visible = false;
      fixAssets.push(['mess' + i, encRGBA(lay)]);
      const p = world.project(new THREE.Vector3(m.position.x, 0.42, m.position.z)), pf = world.project(new THREE.Vector3(m.position.x, 0, m.position.z));
      R.mess.push([Math.round(p.x), Math.round(p.y), Math.round(pf.x), Math.round(pf.y)]);
    }
  }

  Object.assign(R, anchorsOf(V));

  const fixGroup = `rfix:${V.id}`;
  for (let i = 0; i < fixAssets.length; i++) await out(`rfix_${V.id}_${String(i).padStart(2, '0')}_${fixAssets[i][0]}`, fixGroup, fixAssets[i][1]);

  const gains = {};
  const per = {};
  const gainAssets = {};
  for (const [kid, hour, asleep] of KF) {
    if (!V.kf.includes(kid)) continue;
    equipRoom(NONE); envAt(hour, asleep);
    const baseHi = colorPass(base.hideSet, 320, x0), baseLo = down(baseHi);
    const planesLo = down(colorPass(null, 320, x0, planeSet(base.c)));
    const put = (name, img, thr = 0.004) => { (per[name] ||= {})[kid] = cropImg(img, thr, 0); };
    put('statics', extractLayer(baseHi, base.ids, new Set([5]), planesLo, baseLo, new Set([4, 5])));
    for (const it of items.slice(1)) {
      equipRoom({ ...NONE, [it.slot]: it.id }); envAt(hour, asleep);
      const cc = classify(), hi = colorPass(new Set([...cc.hands, ...cc.glass]), 320, x0), lo = down(hi);
      const codes = it.slot === 'plant' ? [6] : it.slot === 'wall' ? [7] : [9];
      const cover = new Set([4, ...codes, ...(it.slot === 'wall' ? [8, ...it.bulbIds] : it.slot === 'furn' ? [10] : [])]);
      put(it.id, extractLayer(hi, it.ids, new Set(codes), baseLo, lo, cover));
      if (it.id === 'furn_lamp') {
        const gl = cc.glass, saved = gl.map((m) => [m.material.transparent, m.material.opacity]);
        gl.forEach((m) => { m.material.transparent = false; m.material.opacity = 1; });
        const ghi = colorPass(null, 320, x0, new Set(gl));
        gl.forEach((m, i) => { m.material.transparent = saved[i][0]; m.material.opacity = saved[i][1]; });
        const gl2 = extractLayer(ghi, it.gids, new Set([12]));
        for (let i = 0; i < gl2.a.length; i++) gl2.a[i] *= saved[0][1];
        put('glass', gl2);
      }
    }
    if (V.basket) {
      equipRoom(NONE); envAt(hour, asleep);
      const bl = basketLayers(x0);
      (per.basket_back ||= {})[kid] = bl.back; (per.basket_blanket ||= {})[kid] = bl.blanket; (per.basket_front ||= {})[kid] = bl.front;
    }
    equipRoom(NONE); envAt(hour, asleep);
    const wallLit = planeRender('wall'), floorLit = planeRender('floor');
    const gw = gainField(wallLit, dayWall, !asleep), gf = gainField(floorLit, dayFloor, !asleep);
    const rugLit = rugDim(), gr = gainField(rugLit, dayRugProbe, !asleep);
    gainAssets[kid] = [encGain(gw.g), encGain(gf.g), encGain(gr.g)];
    gains[kid] = { wall: gw, floor: gf };
  }
  const unionBox = (name) => {
    let b = null;
    for (const c of Object.values(per[name])) { if (c.empty) continue; const r = [c.x, c.y, c.x + c.img.w - 1, c.y + c.img.h - 1]; b = b ? [Math.min(b[0], r[0]), Math.min(b[1], r[1]), Math.max(b[2], r[2]), Math.max(b[3], r[3])] : r; }
    return b;
  };
  const padTo = (c, box) => {
    if (!box) return c;
    const w = box[2] - box[0] + 1, h = box[3] - box[1] + 1, o = { w, h, r: new Float32Array(w * h), g: new Float32Array(w * h), b: new Float32Array(w * h), a: new Float32Array(w * h) };
    if (!c.empty) for (let y = 0; y < c.img.h; y++) for (let x = 0; x < c.img.w; x++) { const d = (y + c.y - box[1]) * w + x + c.x - box[0], q = y * c.img.w + x; o.r[d] = c.img.r[q]; o.g[d] = c.img.g[q]; o.b[d] = c.img.b[q]; o.a[d] = c.img.a[q]; }
    return { img: o, x: box[0], y: box[1], empty: false };
  };
  const ORDER = ['statics', ...ITEMS_PLANT, ...ITEMS_WALL, ...ITEMS_FURN, 'glass'];
  const boxes = Object.fromEntries([...ORDER, ...(V.basket ? ['basket_back', 'basket_blanket', 'basket_front'] : [])].map((n) => [n, unionBox(n)]));
  R.boxes = boxes;
  for (const kid of V.kf) {
    const group = `rlit:${V.id}:${kid}`;
    for (const n of ORDER) await out(`rlit_${V.id}_${kid}_${n}`, group, encRGBA(padTo(per[n][kid], boxes[n])));
    await out(`rlit_${V.id}_${kid}_gain_wall`, group, gainAssets[kid][0]);
    await out(`rlit_${V.id}_${kid}_gain_floor`, group, gainAssets[kid][1]);
    await out(`rlit_${V.id}_${kid}_gain_rug`, group, gainAssets[kid][2]);
    if (V.basket) for (const n of ['basket_back', 'basket_blanket', 'basket_front']) await out(`rlit_${V.id}_${kid}_${n}`, group, encRGBA(padTo(per[n][kid], boxes[n])));
    if (V.id === 'home_a' && (kid === 'day' || kid === 'night_s')) await previewPNG(`room_${V.id}_${kid}_statics`, padTo(per.statics[kid], boxes.statics).img);
  }
  log('room view', V.id, 'done', Math.round(performance.now() - t0), 'ms');
  return R;
}

async function fitWeights(V) {
  const off = Math.round(setView(V.shot, V.h || 0, V.focus || [0, 0, 0]));
  equipRoom(NONE); envAt(12, 0);
  const c = classify();
  const codes = new Map(); for (const m of c.all) codes.set(m, 63); for (const m of c.statics) codes.set(m, 5); for (const m of c.sky) codes.set(m, 4);
  const ids = idPass(codes, null, 320, off);
  const mask = new Uint8Array(320 * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < 320; x++) { let n = 0; for (let sy = 0; sy < 4; sy++) for (let sx = 0; sx < 4; sx++) if (ids.id[(y * 4 + sy) * ids.bw + x * 4 + sx] === 5) n++; mask[y * 320 + x] = n === 16 ? 1 : 0; }
  const cache = {};
  const get = (h, s) => { const k = h + '/' + s; if (!cache[k]) { equipRoom(NONE); envAt(h, s); cache[k] = down(colorPass(new Set(c.sky), 320, off)); } return cache[k]; };
  let npx = 0; for (let i = 0; i < mask.length; i++) npx += mask[i];
  const fit = (A, B, Tt, t) => ['r', 'g', 'b'].map((ch) => { let n = 0, d = 0; for (let i = 0; i < mask.length; i++) { if (!mask[i]) continue; const u = B[ch][i] - A[ch][i]; n += (Tt[ch][i] - A[ch][i]) * u; d += u * u; } const lam = npx * 2; return (n + lam * t) / (d + lam); });
  const resid = (A, B, Tt, w) => { let sum = 0, n = 0; for (let i = 0; i < mask.length; i++) { if (!mask[i]) continue; for (let k = 0; k < 3; k++) { const ch = 'rgb'[k]; sum += Math.abs(Tt[ch][i] - Math.max(0, Math.min(255, A[ch][i] + (B[ch][i] - A[ch][i]) * w[k]))); } n += 3; } return sum / n; };
  const pr = (which, dim) => { if (dim) world.rugMat.color.setScalar(RUG_EXPOSURE); try { return down(colorPass(null, 320, off, new Set(c[which]))); } finally { world.rugMat.color.setScalar(1); } };
  equipRoom(NONE); envAt(12, 0);
  const day = { wall: pr('wall'), floor: pr('floor'), rug: pr('rug', 1) };
  const gcache = {};
  const gget = (h, s) => {
    const k = h + '/' + s;
    if (!gcache[k]) { equipRoom(NONE); envAt(h, s); gcache[k] = ['wall', 'floor', 'rug'].map((p) => gainField(pr(p, p === 'rug'), day[p], !s).g); }
    return gcache[k];
  };
  const fitG = (GA, GB, GT, t) => GA.flatMap((ga, p) => [0, 1, 2].map((ch) => {
    let n = 0, d = 0;
    for (let i = ch; i < ga.length; i += 3) { const u = GB[p][i] - ga[i]; n += (GT[p][i] - ga[i]) * u; d += u * u; }
    return (n + 1e-4 * t) / (d + 1e-4);
  }));
  const table = []; let worst = 0;
  for (const s of [0, 1]) {
    const segs = [];
    for (const [h0, h1, a, b] of SEGS[s]) {
      const n = Math.round((h1 - h0) / 0.25) + 1, A = get(KFH[a], s), B = get(KFH[b], s), GA = gget(KFH[a], s), GB = gget(KFH[b], s), w = [Array(12).fill(0)];
      for (let k = 1; k < n - 1; k++) {
        const h = h0 + (h1 - h0) * k / (n - 1), t = k / (n - 1), Tt = get(h, s);
        const wk = [...fit(A, B, Tt, t), ...fitG(GA, GB, gget(h, s), t)].map((v) => Math.max(-3.9, Math.min(3.9, Math.round(v * 32) / 32)));
        w.push(wk); worst = Math.max(worst, resid(A, B, Tt, wk.slice(0, 3)));
        if (arg('dbg')) { const GT = gget(h, s); const e = [0, 1, 2].map((p) => { let m = 0; for (let i = 0; i < GT[p].length; i++) m = Math.max(m, Math.abs(GA[p][i] + (GB[p][i] - GA[p][i]) * wk[3 + p * 3 + i % 3] - GT[p][i])); return m.toFixed(3); }); log('GFIT', s, a, b, h.toFixed(2), 'w', wk.slice(3).join(','), 'maxerr wall/floor/rug', e.join(' '), 'gA0', GA[0].slice(0, 3).map((v) => v.toFixed(2)).join(','), 'gT0', GT[0].slice(0, 3).map((v) => v.toFixed(2)).join(',')); }
      }
      w.push(Array(12).fill(1));
      segs.push({ h0, h1, a, b, w });
    }
    table.push(segs);
  }
  log('ROOM blend residual (worst mean abs error over the fitted hours, of 255):', worst.toFixed(2));
  return table;
}

function measureTints() {
  const tints = {};
  const a = new Animal('dog', 'adult', 'red'); scene.add(a.group); pose(a, POSES[0][1]);
  const restore = isolate([a.group]);
  const mean = () => { const r = render(); let s = [0, 0, 0], n = 0; for (let i = 0; i < r.a.length; i++) if (r.a[i] > 0.99) { s[0] += S2L[Math.round(r.r[i])]; s[1] += S2L[Math.round(r.g[i])]; s[2] += S2L[Math.round(r.b[i])]; n++; } return s.map((v) => v / n); };
  setEnv(12, true, false); const d = mean();
  for (const [kid, hour, asleep] of KF) { setEnv(hour, !asleep, !!asleep); const m = mean(); tints[kid] = m.map((v, i) => Math.round(Math.min(2.4, l2s(v) / l2s(d[i])) * 256)); }
  restore(); scene.remove(a.group);
  return tints;
}

const cid = (str) => str.replace(/[^A-Za-z0-9]/g, '_').toUpperCase();
function cgenRoom(table, tints, results, viewList) {
  const L = [];
  L.push(`enum { ${KF.map((k) => 'RKF_' + cid(k[0])).join(', ')}, RKF_COUNT };`);
  L.push(`enum { ${viewList.map((v) => 'RV_' + cid(v.id)).join(', ')}, RV_COUNT };`);
  L.push('static const short room_lit_group[RV_COUNT][RKF_COUNT] = {');
  for (const v of viewList) L.push('    { ' + KF.map((k) => (!v.alias && v.kf.includes(k[0]) ? 'G_' + cid(`rlit:${v.id}:${k[0]}`) : '-1')).join(', ') + ' },');
  L.push('};');
  L.push('static const short room_fix_group[RV_COUNT] = { ' + viewList.map((v) => (v.alias ? '-1' : 'G_' + cid('rfix:' + v.id))).join(', ') + ' };');
  L.push('static const unsigned char room_art[RV_COUNT] = { ' + viewList.map((v) => 'RV_' + cid(v.alias || v.id)).join(', ') + ' };');
  if (!arg('view')) {
    const rows = viewList.filter((v, i) => i % 3 === 0);
    if (rows.length !== VIEW_NAMES.length) throw new Error('VIEW_NAMES does not match VIEWS');
    L.push('enum { RVF_INDEP = 1, RVF_AWAKE = 2, RVF_EXT = 4 };');
    L.push(`#define ROOM_VIEW_COUNT ${rows.length}`);
    L.push('static const unsigned char room_view_flags[ROOM_VIEW_COUNT] = { ' + rows.map((v) => (v.indep ? 1 : 0) | (v.kf.length < KF.length ? 2 : 0) | (v.ext ? 4 : 0)).join(', ') + ' };');
    L.push('static const char *const room_view_name[ROOM_VIEW_COUNT] = { ' + VIEW_NAMES.map((n) => JSON.stringify(n.toLowerCase())).join(', ') + ' };');
  }
  L.push('typedef struct { unsigned short m0, m1; unsigned char a, b, n, asleep; unsigned short first; } room_seg_t;');
  const segs = [], ws = [];
  table.forEach((row, s) => row.forEach((g) => { segs.push(`    { ${Math.round(g.h0 * 60)}, ${Math.round(g.h1 * 60)}, RKF_${cid(g.a)}, RKF_${cid(g.b)}, ${g.w.length}, ${s}, ${ws.length} },`); g.w.forEach((w) => ws.push(w.map((v) => Math.round(v * 32)).join(', '))); }));
  L.push(`static const room_seg_t room_seg[${segs.length}] = {`, ...segs, '};');
  L.push(`#define ROOM_SEG_COUNT ${segs.length}`);
  L.push('static const signed char room_segw[][12] = {', ...ws.map((w) => '    { ' + w + ' },'), '};');
  L.push('static const unsigned short room_tint[RKF_COUNT][3] = {', ...KF.map((k) => `    { ${tints[k[0]].join(', ')} },`), '};');
  const fields = ['off', 'sky_x', 'sky_y', 'sky_iux', 'sky_iuy', 'sky_ivx', 'sky_ivy', 'clock_x', 'clock_y', 'clock_ax', 'clock_ay', 'clock_bx', 'clock_by', 'wall_y1', 'floor_y0',
    'feet_x', 'feet_y', 'bed_x', 'bed_y', 'px_unit', 'mess0_x', 'mess0_y', 'mess0_fx', 'mess0_fy', 'mess1_x', 'mess1_y', 'mess1_fx', 'mess1_fy', 'mess2_x', 'mess2_y', 'mess2_fx', 'mess2_fy',
    'lamp_x', 'lamp_y', 'lamp_w', 'lamp_h', 'bed_unit', 'g_a', 'g_b', 'g_c', 'g_d', 'g_e', 'g_f', 'g_g', 'g_h', 'fp_x', 'fp_z'];
  L.push(`enum { ${fields.map((f) => 'RI_' + f.toUpperCase()).join(', ')}, RI_COUNT };`);
  L.push('static const int room_vinfo[RV_COUNT][RI_COUNT] = {');
  for (const v of viewList) {
    const R = results[v.id], q = (x) => Math.round(x * 16), a = (x) => Math.round(x * 4096);
    const det = R.sky.ux * R.sky.vy - R.sky.uy * R.sky.vx;
    const row = [R.off, q(R.sky.x), q(R.sky.y), a(R.sky.vy / det), a(-R.sky.vx / det), a(-R.sky.uy / det), a(R.sky.ux / det), q(R.clock.x), q(R.clock.y), a(R.clock.ax), a(R.clock.ay), a(R.clock.bx), a(R.clock.by),
      R.wallRows[1], R.floorRows[0], R.petFeet[0], R.petFeet[1], R.bedFeet[0], R.bedFeet[1], Math.round(R.floorPx * 16), ...R.mess.flat(), ...R.lampRect, Math.round(R.bedPx * 16), ...R.ground.map((c) => Math.round(c * 65536)), Math.round(R.fp[0] * 256), Math.round(R.fp[1] * 256)];
    L.push('    { ' + row.join(', ') + ' },');
  }
  L.push('};');
  const R0 = results[viewList[0].id];
  L.push(`enum { RF_WALL = 0, RF_FLOOR = 4, RF_RUG = 7, RF_SKY = 10, RF_POSTER = 11, RF_LAMP = 12, RF_CLOCK = 13, RF_CORD = 14, RF_BULB = 15, RF_MESS = ${15 + R0.nBulbs}, RF_COUNT = ${15 + R0.nBulbs + R0.nMess} };`);
  L.push(`enum { RL_STATICS = 0, RL_PLANT = 1, RL_WALLIT = 5, RL_FURN = 8, RL_GLASS = 11, RL_GAIN_WALL = 12, RL_GAIN_FLOOR = 13, RL_GAIN_RUG = 14, RL_COUNT = 15, RL_BASKET_BACK = 15, RL_BASKET_BLANKET = 16, RL_BASKET_FRONT = 17 };\n#define ROOM_RUG_UP ${Math.round(256 / Math.pow(RUG_EXPOSURE, 1 / 2.2))}`);
  const sky = [];
  for (let q = 0; q <= 96; q++) { setEnv(q / 4, true, false); const e = world.env; const hx = (c) => c.getHexString().match(/../g).map((v) => parseInt(v, 16)); sky.push([...hx(e.top), ...hx(e.bot), Math.round(e.day * 255)]); }
  L.push('static const unsigned char room_sky[97][7] = {', ...sky.map((r) => '    { ' + r.join(', ') + ' },'), '};');
  const ph = results[viewList[0].id].bulbPhase;
  L.push(`#define ROOM_BULBS ${ph.length}`);
  L.push('static const short room_bulb_phase[ROOM_BULBS] = { ' + ph.map((p) => Math.round(p * 256)).join(', ') + ' };');
  return L;
}

family('plates', 40, async () => {
  setEnv(12, true, false);
  state.dayPlate = render();
});

family('room', 41, async () => {
  const only = arg('view');
  const viewList = VIEWS.filter((v) => !only || only.split(',').includes(v.id)).map((v) => ({ kf: KF.map((k) => k[0]), ...v }));
  const results = {};
  for (const V of viewList) if (!V.alias) results[V.id] = await bakeView(V, results);
  for (const V of viewList) if (V.alias) results[V.id] = await bakeView(V, results);
  const table = await fitWeights(VIEWS[0]);
  const tints = measureTints();
  log('ROOM tints', JSON.stringify(tints));
  equipRoom({}); setView('home', 0); setEnv(12, true, false);
  for (let i = 0; i < 3; i++) meta('slot_RFIX' + i, 'rfix');
  for (let i = 0; i < 5; i++) meta('slot_RLIT' + i, 'rlit');
  meta('cgen_room', cgenRoom(table, tints, results, viewList));
  meta('tints', { day: tints.day, morning: tints.day, dusk: tints.twi_a, night: tints.night_a, sleep: tints.night_s });
});
