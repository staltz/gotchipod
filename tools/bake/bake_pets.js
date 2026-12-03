import * as THREE from 'three';
import { Animal } from '/src/animal.js';
import { SPECIES } from '/src/data.js';
import { family, out, meta, state, log, encodeRGBA, previewPNG, spriteOf, render, setEnv, isolate, crop, world, scene, cam, W, H, ONLY } from './lib.js';

export const STAGES = ['baby', 'young', 'adult'];

export const POSES_BASE = [
  ['idle', { act: 'still', o: { expr: 'neutral' } }],
  ['blink', { act: 'still', o: { expr: 'neutral' }, blink: true }],
  ['smile', { act: 'still', o: { expr: 'smile' } }],
  ['smile_blink', { act: 'still', o: { expr: 'smile' }, blink: true }],
  ['sad', { act: 'idle', mood: 'sad', t: 5.79 }],
  ['sad_blink', { act: 'idle', mood: 'sad', t: 5.79, blink: true }],
  ['tired', { act: 'idle', mood: 'tired', t: 5.79 }],
  ['yawn', { act: 'idle', mood: 'tired', t: 7.3 }],
  ['sick', { act: 'idle', mood: 'sick', t: 5.79, sick: true }],
  ['happy', { act: 'still', o: { expr: 'happy' } }],
  ['joy', { act: 'joy', o: { dur: 9 }, at: 0.43 }],
  ['stroke_a', { act: 'stroke', o: { hold: 9 }, at: 0.22 }],
  ['stroke_b', { act: 'stroke', o: { hold: 9 }, at: 0.67 }],
  ['eat_a', { act: 'eat', o: { dur: 9 }, at: 0.83 }],
  ['eat_b', { act: 'eat', o: { dur: 9 }, at: 1.16 }],
  ['bath_a', { act: 'bath', o: { dur: 9 }, at: 0.6 }],
  ['bath_b', { act: 'bath', o: { dur: 9 }, at: 0.81 }],
  ['gulp', { act: 'gulp', at: 0.45 }],
  ['wow', { act: 'still', o: { expr: 'wow' } }],
  ['refuse_a', { act: 'refuse', at: 0.12 }],
  ['refuse_b', { act: 'refuse', at: 0.36 }],
  ['shock_air', { act: 'startle', at: 0.3 }],
  ['shock', { act: 'startle', at: 0.95 }],
  ['cower', { act: 'cower', at: 0.7 }],
  ['peek', { act: 'cower', at: 1.6 }],
  ['laugh_a', { act: 'laugh', o: { dur: 9 }, at: 0.52 }],
  ['laugh_b', { act: 'laugh', o: { dur: 9 }, at: 0.67 }],
  ['rofl_a', { act: 'laugh', o: { dur: 9, big: true }, at: 1.0 }],
  ['rofl_b', { act: 'laugh', o: { dur: 9, big: true }, at: 1.57 }],
  ['huff', { act: 'huff', o: { dur: 9 }, at: 1.0 }],
  ['sleep', { act: 'sleep', bed: true, o: { face: -0.35 }, at: 1.5 }],
  ['stir', { act: 'sleep', bed: true, o: { face: -0.35, stir: 1.0 }, at: 1.5 }],
];
export const FOODS = [['meal_0', 'meal', 0], ['meal_1', 'meal', 0.5], ['meal_2', 'meal', 0.85], ['snack_0', 'snack', 0], ['snack_1', 'snack', 0.5]];

const D = Math.PI / 180;
export const WALK_YAWS = [['f', 0], ['r45', 45 * D], ['r90', 90 * D], ['r135', 135 * D], ['bk', 180 * D], ['l135', -135 * D], ['l90', -90 * D], ['l45', -45 * D]];
export const WALK_PHASES = [['c', 0], ['a1', 0.7071], ['a', 1], ['b1', -0.7071], ['b', -1]];
export const WALK_EXPRS = [['', 'neutral'], ['_smile', 'smile'], ['_sad', 'sad'], ['_tired', 'tired']];
const FACE_YAWS = new Set(['f', 'r45', 'l45', 'r90', 'l90']);

const CFG = {
  yaws: ['r90', 'l90'],
  phases: ['c', 'a1', 'a', 'b1', 'b'],
  exprs: [''],
  exprYaws: ['r90', 'l90'],
};
const urlCfg = new URLSearchParams(location.search).get('petcfg');
if (urlCfg) Object.assign(CFG, JSON.parse(urlCfg));

function walkPoses() {
  const L = [];
  for (const [yn, yaw] of WALK_YAWS) {
    if (!CFG.yaws.includes(yn)) continue;
    for (const [en, expr] of WALK_EXPRS) {
      if (!CFG.exprs.includes(en)) continue;
      if (en && (!FACE_YAWS.has(yn) || !CFG.exprYaws.includes(yn))) continue;
      for (const [pn, s] of WALK_PHASES) {
        if (!CFG.phases.includes(pn)) continue;
        L.push([`walk_${yn}_${pn}${en}`, {
          act: 'still', o: { expr, face: yaw }, geom: `walk_${yn}_${pn}`,
          P: { legL: s * 0.7, legR: -s * 0.7, armSw: s * 0.5, leanX: 0.08, tail: 0, squash: 1 },
        }]);
      }
    }
  }
  return L;
}
export const POSES_WALK = walkPoses();

const baseSpec = (n) => POSES_BASE.find((p) => p[0] === n)[1];
const SICK_OF = ['gulp', 'stroke_a', 'stroke_b', 'eat_a', 'eat_b', 'bath_a', 'bath_b', 'refuse_a', 'refuse_b', 'shock', 'shock_air', 'wow'];
POSES_BASE.push(
  ['tired_blink', { act: 'idle', mood: 'tired', t: 5.79, blink: true }],
  ['sick_blink', { act: 'idle', mood: 'sick', t: 5.79, sick: true, blink: true }],
  ['hop_arms', { act: 'still', o: { expr: 'happy' }, P: { armL: 0.9, armR: 0.9 } }],
  ['idle_look_r', { act: 'still', o: { expr: 'neutral' }, P: { headY: 0.16 } }],
  ['idle_look_l', { act: 'still', o: { expr: 'neutral' }, P: { headY: -0.16 } }],
  ['smile_look_r', { act: 'still', o: { expr: 'smile' }, P: { headY: 0.16 } }],
  ['smile_look_l', { act: 'still', o: { expr: 'smile' }, P: { headY: -0.16 } }],
  ['idle_ear', { act: 'still', o: { expr: 'neutral' }, P: { ear: 0.3 } }],
  ['smile_ear', { act: 'still', o: { expr: 'smile' }, P: { ear: 0.3 } }],
  ['wave_a', { act: 'wave', o: { dur: 99, expr: 'happy' }, at: 1.646 }],
  ['wave_b', { act: 'wave', o: { dur: 99, expr: 'happy' }, at: 1.82 }],
  ['wave_c', { act: 'wave', o: { dur: 99, expr: 'happy' }, at: 1.995 }],
  ['huff_r', { act: 'huff', o: { dur: 99, face: 0.85 }, at: 1.6 }],
  ['huff_l', { act: 'huff', o: { dur: 99, face: -0.85 }, at: 1.6 }],
  ...SICK_OF.map((n) => ['ice_' + n, { ...baseSpec(n), mood: 'sick', ice: true }]),
);
export const POSES_BED = [
  ['sick_sleep', { ...baseSpec('sleep'), mood: 'sick', sick: true, view: 'bed' }],
  ['sick_stir', { ...baseSpec('stir'), mood: 'sick', sick: true, view: 'bed' }],
];
export const WX_EXPRS = [['', 'neutral'], ['_smile', 'smile'], ['_sad', 'sad'], ['_tired', 'tired'], ['_sick', 'sick']];
const CFGX = {
  yaws: ['f', 'r45', 'l45', 'r135', 'l135', 'bk'],
  phases: ['c', 'a1', 'a', 'b1', 'b'],
  blink: true,
  tails: true, turn: true, run: true, dance: true,
};
if (urlCfg) Object.assign(CFGX, JSON.parse(urlCfg).x || {});
const walkSpec = (yn, yaw, pn, s, expr) => ({
  act: 'still', o: { expr, face: yaw }, geom: `walk_${yn}_${pn}`,
  P: { legL: s * 0.7, legR: -s * 0.7, armSw: s * 0.5, leanX: 0.08, tail: 0, squash: 1 },
});
function wxPoses() {
  const L = [];
  const phases = WALK_PHASES.filter(([pn]) => CFGX.phases.includes(pn));
  for (const [yn, yaw] of WALK_YAWS) {
    const base = yn === 'r90' || yn === 'l90', novel = CFGX.yaws.includes(yn);
    if (!base && !novel) continue;
    const faced = FACE_YAWS.has(yn), chunk = yn;
    const add = (n, spec) => L.push([n, { ...spec, chunk }]);
    for (const [pn, s] of phases) if (!base) add(`walk_${yn}_${pn}`, walkSpec(yn, yaw, pn, s, 'neutral'));
    for (const [pn, s] of phases) {
      const neutral = walkSpec(yn, yaw, pn, s, 'neutral');
      if (faced) for (const [en, expr] of WX_EXPRS) {
        const spec = walkSpec(yn, yaw, pn, s, expr);
        if (en) add(`walk_${yn}_${pn}${en}`, { ...spec, ovl: 'diff', vs: neutral });
        if (CFGX.blink) add(`blink_${yn}_${pn}${en}`, { ...spec, blink: true, ovl: 'diff', vs: neutral });
      }
      add(`ice_walk_${yn}_${pn}`, { ...neutral, ice: true, ovl: 'ice' });
    }
  }
  const order = [];
  for (const [, sp] of L) if (!order.includes(sp.chunk)) order.push(sp.chunk);
  return { list: L, chunks: order };
}
const WX = wxPoses();
export const POSES_WX = WX.list;
export const WX_CHUNKS = WX.chunks;

const TURN_N = { act: 'still', o: { expr: 'neutral' } };
const TURN_FR = [['sad', { act: 'idle', mood: 'sad', t: 5.79 }], ['tired', { act: 'idle', mood: 'tired', t: 5.79 }], ['sick', { act: 'idle', mood: 'sick', t: 5.79, sick: true }]];
const TAIL_OF = [['idle', 'idle', 0.22, [-1, 0]], ['smile', 'smile', 0.5, [-1, 0, 1]], ['sad', 'sad', 0.22, [-1, 0]], ['tired', 'tired', 0.22, [-1, 0]]];
const TAIL_SUFFIX = { '-1': 'm', 0: 'z', 1: 'p' };
function extraPoses() {
  const L = [];
  if (CFGX.turn) for (const [side, face] of [['r', 0.85], ['l', -0.85]]) {
    const fc = (spec) => ({ ...spec, o: { ...(spec.o || {}), face } });
    const n = fc(TURN_N), g = (e) => `turn_${side}_${e === 'smile' ? 'n' : e}`;
    L.push([`turn_${side}_n`, { ...n, geom: g('n') }]);
    L.push([`turn_${side}_smile`, { ...fc({ act: 'still', o: { expr: 'smile' } }), geom: g('smile'), ovl: 'diff', vs: n }]);
    for (const [e, spec] of TURN_FR) L.push([`turn_${side}_${e}`, { ...fc(spec), geom: g(e) }]);
    L.push([`blink_turn_${side}_n`, { ...n, blink: true, ovl: 'diff', vs: n, geom: g('n') }]);
    L.push([`blink_turn_${side}_smile`, { ...fc({ act: 'still', o: { expr: 'smile' } }), blink: true, ovl: 'diff', vs: n, geom: g('n') }]);
    for (const [e, spec] of TURN_FR) if (e !== 'sick') L.push([`blink_turn_${side}_${e}`, { ...fc(spec), blink: true, ovl: 'diff', vs: fc(spec), geom: g(e) }]);
  }
  if (CFGX.tails) for (const [n, b, amp, ks] of TAIL_OF) for (const k of ks) {
    const spec = baseSpec(b);
    L.push([`${n}_tail_${TAIL_SUFFIX[k]}`, { ...spec, P: { ...(spec.P || {}), tail: k * amp }, geom: n === 'smile' ? 'idle' : n }]);
  }
  L.push(['ice_joy', { ...baseSpec('joy'), mood: 'sick', ice: true, ovl: 'ice' }]);
  L.push(['pray', { act: 'pray', o: { dur: 99 }, at: 1.5, t: 3 }]);
  L.push(['read_c', { act: 'read', o: { dur: 99 }, at: 1.5, t: 3 }]);
  return L.map(([n, s]) => [n, { ...s, chunk: 'extra' }]);
}
export const POSES_EXTRA = extraPoses();
const SPIRIT_POSE = /^(pray|read_)/;

export const RUN_LEANS = [['l', 0.45], ['c', 0], ['r', -0.45]];
export const DANCE_ROLL = [['m', -0.12], ['z', 0], ['p', 0.12]];
export const DANCE_TAIL = [['m', -0.6], ['z', 0], ['p', 0.6]];
function gamePoses() {
  const L = [];
  if (CFGX.run) for (const [ln, lean] of RUN_LEANS) for (const [pn, s] of WALK_PHASES) {
    const spec = { act: 'still', o: { expr: 'smile', face: 0 }, geom: `run_${ln}_${pn}`, chunk: 'run',
      P: { legL: s * 0.7, legR: -s * 0.7, armL: 2.1, armR: 2.1, leanZ: lean, tail: 0, squash: 1 } };
    L.push([`run_${ln}_${pn}`, spec]);
    L.push([`run_${ln}_${pn}_eat`, { ...spec, o: { expr: 'eat', face: 0 }, ovl: 'diff', vs: spec }]);
  }
  if (CFGX.dance) for (const [st, arms, expr] of [['up', 2.0, 'happy'], ['dh', 0, 'happy'], ['dn', 0, 'smile']]) {
    for (const [rn, roll] of DANCE_ROLL) for (const [tn, tail] of DANCE_TAIL) {
      const mk = (e) => ({ act: 'still', o: { expr: e, face: 0 }, geom: `dance_${st === 'up' ? 'up' : 'dn'}_${rn}`, chunk: 'dance',
        P: { armL: arms, armR: arms, headZ: roll, tail, squash: 1 } });
      L.push([`dance_${st}_${rn}${tn}`, st === 'dn' ? { ...mk('smile'), ovl: 'diff', vs: mk('happy') } : mk(expr)]);
    }
  }
  return L;
}
export const POSES_GAME = gamePoses();

export const POSES = [...POSES_BASE, ...POSES_WALK, ...POSES_WX, ...POSES_EXTRA, ...POSES_GAME, ...POSES_BED];

const SAME_BODY = { blink: 'idle', smile: 'idle', smile_blink: 'idle', happy: 'idle', wow: 'idle', sad_blink: 'sad', tired_blink: 'tired', sick_blink: 'sick',
  smile_look_r: 'idle_look_r', smile_look_l: 'idle_look_l', smile_ear: 'idle_ear' };
export function geomOf(name, spec) {
  if (spec && spec.geom) return spec.geom;
  return SAME_BODY[name] || name;
}
export function wearPoses() {
  const seen = new Map();
  for (const [n, spec] of POSES) {
    if (spec.ice || spec.ovl) continue;
    const g = geomOf(n, spec);
    if (!seen.has(g)) seen.set(g, []);
    seen.get(g).push(n);
  }
  return [...seen.entries()].map(([g, names]) => {
    const rep = POSES.find((p) => p[0] === g) || POSES.find((p) => p[0] === names[0]);
    return [rep[0], rep[1], names];
  });
}

export function pose(a, spec, where) {
  const at = spec.at ?? 1.5;
  a.mood = spec.mood || 'neutral';
  a.setSick(!!spec.sick);
  if (spec.bed) { const b = world.bedPos; a.pos.set(b.x, 0, b.z); a.baseY = b.y; } else if (where) { a.pos.set(where.x, 0, where.z); a.baseY = where.y || 0; } else { a.pos.set(0, 0, 0.15); a.baseY = 0; }
  a.face = spec.o && spec.o.face != null ? spec.o.face : 0;
  a.play('still', { expr: 'neutral', face: a.face });
  a.blinkT = 1e9; a.blink = 0;
  for (let i = 0; i < 60; i++) a.update(1 / 60);
  a.play(spec.act, { ...(spec.o || {}) });
  a.t = (spec.t ?? 3) - at;
  const steps = Math.round(at * 60);
  for (let i = 0; i < steps; i++) a.update(1 / 60);
  if (spec.P) Object.assign(a.P, spec.P);
  if (spec.blink) { a.blink = 1; }
  a.update(1e-6);
  a.group.position.y = a.baseY + a.pos.y;
  a.group.updateMatrixWorld(true);
}

const heights = {};
export function stageHeight(st) {
  if (!(st in heights)) {
    const hs = Object.keys(SPECIES).map((sp) => new Animal(sp, st, SPECIES[sp].coats[0]).height);
    heights[st] = hs.reduce((s, v) => s + v, 0) / hs.length;
  }
  return heights[st];
}
function stub(st) { return { height: stageHeight(st), pos: new THREE.Vector3(), d: { S: 1 }, update() {} }; }

export function homeCamera(species, stage, view = 'home', focus = null) {
  const sp = world.pet, sn = world.shotName, f = world.focus.clone();
  world.pet = stub(stage); world.shotName = view;
  if (focus) world.focus.set(focus.x, focus.y, focus.z); else world.focus.set(0, 0, 0);
  const [p, l, off] = world.shotTarget();
  world.pet = sp; world.shotName = sn; world.focus.copy(f);
  return { species, stage, view, h: stageHeight(stage), pos: p.toArray(), look: l.toArray(), off, fov: cam.fov, focus: focus ? [focus.x, focus.y, focus.z] : [0, 0, 0] };
}
export function setCamera(species, stage, view = 'home', focus = null) {
  world.pet = stub(stage);
  if (focus) { world.focus.set(focus.x, focus.y, focus.z); world.focusT.set(focus.x, focus.y, focus.z); } else { world.focus.set(0, 0, 0); world.focusT.set(0, 0, 0); }
  world.shot(view, true);
  world.update(5);
  cam.setViewOffset(W, H, 0, 0, W, H); cam.updateProjectionMatrix(); cam.updateMatrixWorld();
  return homeCamera(species, stage, view, focus);
}
export function clearCamera() {
  world.pet = null; world.focus.set(0, 0, 0); world.focusT.set(0, 0, 0); world.shot('home', true);
}
export function project(v) {
  cam.setViewOffset(W, H, 0, 0, W, H); cam.updateProjectionMatrix(); cam.updateMatrixWorld();
  const p = world.project(v);
  return [p.x, p.y];
}
const V3 = (x, y, z) => new THREE.Vector3(x, y, z);

function embed(s, bx0, by0, bx1, by1) {
  const w = bx1 - bx0, h = by1 - by0, n = w * h;
  const o = { w, h, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
  const ox = s.x - bx0, oy = s.y - by0;
  for (let y = 0; y < s.img.h; y++) for (let x = 0; x < s.img.w; x++) {
    const i = y * s.img.w + x, d = (y + oy) * w + x + ox;
    o.r[d] = s.img.r[i]; o.g[d] = s.img.g[i]; o.b[d] = s.img.b[i]; o.a[d] = s.img.a[i];
  }
  return { img: o, x: bx0, y: by0 };
}
export function cluster(frames, ratio = CLUSTER_RATIO) {
  const cl = [];
  for (const f of frames) {
    if (f.keep) continue;
    const b = [f.s.x, f.s.y, f.s.x + f.s.img.w, f.s.y + f.s.img.h];
    const area = (q) => (q[2] - q[0]) * (q[3] - q[1]);
    let best = null, bestR = 1e9;
    for (const c of cl) {
      const u = [Math.min(b[0], c.b[0]), Math.min(b[1], c.b[1]), Math.max(b[2], c.b[2]), Math.max(b[3], c.b[3])];
      const r = area(u) / Math.max(area(c.b), area(b));
      if (r < bestR) { bestR = r; best = c; }
    }
    if (best && bestR <= ratio) {
      best.b = [Math.min(b[0], best.b[0]), Math.min(b[1], best.b[1]), Math.max(b[2], best.b[2]), Math.max(b[3], best.b[3])];
      best.m.push(f);
    } else cl.push({ b, m: [f] });
  }
  for (const c of cl) for (const f of c.m) f.s = embed(f.s, ...c.b);
  return frames;
}
function bodyOnly(objs) { const restore = isolate(objs); const only = render(); restore(); return crop(only); }
function diffOverlay(on, off) {
  const x0 = Math.min(on.x, off.x), y0 = Math.min(on.y, off.y);
  const x1 = Math.max(on.x + on.img.w, off.x + off.img.w), y1 = Math.max(on.y + on.img.h, off.y + off.img.h);
  const A = embed(on, x0, y0, x1, y1).img, B = embed(off, x0, y0, x1, y1).img, n = A.w * A.h;
  for (let i = 0; i < n; i++) {
    const d = Math.abs(A.r[i] - B.r[i]) + Math.abs(A.g[i] - B.g[i]) + Math.abs(A.b[i] - B.b[i]);
    const same = Math.abs(A.a[i] - B.a[i]) < 0.01 && (d < 6 || A.a[i] < 0.01);
    if (same) A.a[i] = 0;
  }
  const c = crop(A);
  return { img: c.img, x: c.x + x0, y: c.y + y0 };
}
const CLUSTER_RATIO = CFG.ratio ?? 1.3;

function over(dst, W2, X0, Y0, s) {
  const im = s.img;
  for (let y = 0; y < im.h; y++) for (let x = 0; x < im.w; x++) {
    const i = y * im.w + x, a = im.a[i];
    if (a <= 0) continue;
    const dx = x + s.x - X0, dy = y + s.y - Y0;
    if (dx < 0 || dy < 0 || dx >= W2 || dy >= dst.h) continue;
    const d = dy * W2 + dx, shadow = im.r[i] < 0;
    const r = shadow ? 0 : im.r[i], g = shadow ? 0 : im.g[i], b = shadow ? 0 : im.b[i], al = shadow ? a * 0.35 : a;
    dst.r[d] = r * al + dst.r[d] * (1 - al); dst.g[d] = g * al + dst.g[d] * (1 - al); dst.b[d] = b * al + dst.b[d] * (1 - al);
  }
}
async function strips(base, bag) {
  const bb = [1e9, 1e9, -1e9, -1e9];
  for (const n of Object.keys(bag)) {
    if (!/^(walk_|run_|dance_|turn_|idle|joy)/.test(n) || /_(smile|sad|tired|sick|eat)$/.test(n) && !/^(turn|idle)/.test(n)) continue;
    const q = bag[n]; if (q.img.w > 300) continue;
    bb[0] = Math.min(bb[0], q.x); bb[1] = Math.min(bb[1], q.y); bb[2] = Math.max(bb[2], q.x + q.img.w); bb[3] = Math.max(bb[3], q.y + q.img.h);
  }
  const X0 = bb[0] - 4, Y0 = bb[1] - 4, BW = bb[2] - bb[0] + 8, BH = bb[3] - bb[1] + 8;
  async function sheet(name, rows) {
    const cols = Math.max(...rows.map((r) => r.length)), W2 = BW * cols, n = W2 * BH * rows.length;
    const dst = { w: W2, h: BH * rows.length, r: new Float32Array(n).fill(214), g: new Float32Array(n).fill(222), b: new Float32Array(n).fill(204), a: new Float32Array(n).fill(1) };
    rows.forEach((row, ri) => row.forEach((cell, cj) => {
      if (!cell) return;
      for (const nm of cell) { const q = bag[nm]; if (q) over(dst, W2, X0 - cj * BW, Y0 - ri * BH, q); else console.log('strip: missing', nm); }
    }));
    await previewPNG(`strip_${base}_${name}`, dst);
  }
  const yaws = WALK_YAWS.map(([yn]) => yn);
  const PH = WALK_PHASES.map(([pn]) => pn);
  await sheet('yaws', yaws.map((yn) => PH.map((pn) => [`walk_${yn}_${pn}`])));
  for (const yn of yaws) {
    if (!FACE_YAWS.has(yn)) continue;
    const rows = [];
    for (const [en] of WX_EXPRS) for (const blink of [0, 1]) {
      rows.push(PH.map((pn) => [`walk_${yn}_${pn}`, ...(blink ? [`blink_${yn}_${pn}${en}`] : en ? [`walk_${yn}_${pn}${en}`] : [])]));
    }
    rows.push(PH.map((pn) => [`walk_${yn}_${pn}`, `walk_${yn}_${pn}_sick`, `ice_walk_${yn}_${pn}`]));
    await sheet(`walk_${yn}`, rows);
  }
  await sheet('walk_back', ['r135', 'bk', 'l135'].map((yn) => PH.map((pn) => [`walk_${yn}_${pn}`, `ice_walk_${yn}_${pn}`])));
  await sheet('run', [...RUN_LEANS.map(([ln]) => PH.map((pn) => [`run_${ln}_${pn}`])), ...RUN_LEANS.map(([ln]) => PH.map((pn) => [`run_${ln}_${pn}`, `run_${ln}_${pn}_eat`]))]);
  const dance = [];
  for (const st of ['up', 'dh', 'dn']) for (const [rn] of DANCE_ROLL) dance.push(DANCE_TAIL.map(([tn]) => (st === 'dn' ? [`dance_dh_${rn}${tn}`, `dance_dn_${rn}${tn}`] : [`dance_${st}_${rn}${tn}`])));
  await sheet('dance', dance);
  const moods = ['n', 'smile', 'sad', 'tired', 'sick'];
  const turn = [];
  for (const side of ['r', 'l']) for (const bl of [0, 1]) turn.push(moods.map((e) => {
    const b = `turn_${side}_${e === 'smile' ? 'n' : e}`;
    return bl ? [b, `blink_turn_${side}_${e}`] : e === 'smile' ? [b, `turn_${side}_smile`] : [b];
  }));
  await sheet('turn', turn);
  const tl = ['idle', 'smile', 'sad', 'tired'];
  await sheet('tails', [tl.map((n) => [n]), tl.map((n) => [`${n}_tail_z`]), tl.map((n) => [`${n}_tail_m`]), [[`smile_tail_p`]]]);
  await sheet('ice_joy', [[['joy'], ['joy', 'ice_joy']]]);
}

const HEAD = new THREE.Vector3();
const rd = (p) => [Math.round(p[0]), Math.round(p[1])];

family('pets', 70, async () => {
  const t0 = performance.now();
  const petMeta = [], camMeta = {}, headBase = [], headX = [], headYaw = [], headExtra = [], foodMeta = [];
  const foodSprites = [];
  const homePoses = POSES_WALK;
  const xNames = homePoses.map((p) => p[0]);
  const ART2 = [['pwalkx', WX_CHUNKS, POSES_WX], ['pextra', ['', 's'], POSES_EXTRA.map(([n, sp]) => [n, { ...sp, chunk: SPIRIT_POSE.test(n) ? 's' : '' }])], ['pgame', ['run', 'dance'], POSES_GAME]];
  const PREV = /walk_f_a$|walk_r45_a_sad|walk_bk_a$|walk_r135_a$|walk_r90_a_sick|ice_walk_f_a$|blink_f_a$|turn_r_n|turn_l_sad|idle_tail_p|run_r_a_eat|run_l_b$|dance_up_pm|ice_joy|^pray$|^read_/;
  meta('coats', Object.fromEntries(Object.keys(SPECIES).map((sp) => [sp, SPECIES[sp].coats])));
  meta('external_extra_coats', true);
  meta('poses', POSES_BASE.map((p) => p[0]));
  meta('foods', FOODS.map((f) => f[0]));
  meta('xposes', xNames);

  for (const st of STAGES) {
    const hc = setCamera('dog', st);
    setEnv(12, true, false);
    const dayPlate = render();
    const ground = [-0.2, 0.15, 0.5, 0.8].map((z) => {
      const a = project(V3(0, 0, z)), b = project(V3(1, 0, z));
      return [z, Math.round(a[1] * 16) / 16, Math.round((b[0] - a[0]) * 256) / 256];
    });
    const pts = {
      rug: project(V3(0, 0, 0.15)),
      bounds: [[-1.15, -0.2], [1.15, -0.2], [-1.15, 0.8], [1.15, 0.8]].map(([x, z]) => project(V3(x, 0, z))),
      bedWalk: project(V3(1.55, 0, -0.38)),
      bed: project(V3(1.65, 0.36, -1.33)),
      messFloor: world.messes.map((m) => { const w = m.getWorldPosition(new THREE.Vector3()); return project(w); }),
      messStink: world.messes.map((m) => { const w = m.getWorldPosition(new THREE.Vector3()); return project(V3(w.x, 0.42, w.z)); }),
    };
    camMeta[st] = { camera: hc, ground, pts };

    for (const sp of Object.keys(SPECIES)) {
      if (ONLY && ONLY !== `${sp}:${st}`) continue;
      const coats = SPECIES[sp].coats;
      for (const [ci, coat] of coats.entries()) {
        const a = new Animal(sp, st, coat);
        scene.add(a.group);
        const group = `pet:${sp}:${coat}:${st}`, groupX = `pwalk:${sp}:${coat}:${st}`, base = `pet_${sp}_${coat}_${st}`;
        const memo = new Map();
        const plainOf = (vs) => { let r = memo.get(vs); if (!r) { pose(a, vs); r = bodyOnly([a.group]); memo.set(vs, r); } return r; };
        const render1 = (specs) => specs.map(([pn, spec]) => {
          if (spec.ice) {
            const get = spec.ovl ? () => bodyOnly([a.group]) : () => spriteOf([a.group], dayPlate);
            pose(a, { ...spec, sick: false }); const plain = get();
            pose(a, { ...spec, sick: true }); const sick = get();
            return { name: pn, s: diffOverlay(sick, plain), keep: true };
          }
          if (spec.ovl === 'diff') {
            const off = plainOf(spec.vs);
            pose(a, spec); const on = bodyOnly([a.group]);
            return { name: pn, s: diffOverlay(on, off), keep: true };
          }
          pose(a, spec); return { name: pn, s: spriteOf([a.group], dayPlate) };
        });
        const fb = cluster(render1(POSES_BASE));
        const fx = cluster(render1(homePoses));
        const bag = {};
        for (const f of [...fb, ...fx]) bag[f.name] = f.s;
        for (const f of fb) {
          await out(`${base}_${f.name}`, group, encodeRGBA(f.s.img, f.s.x, f.s.y));
          if ((ci === 0 && (f.name === 'idle' || f.name === 'sleep' || ONLY)) || (ci > 0 && f.name === 'idle')) await previewPNG(`${base}_${f.name}`, f.s.img);
        }
        for (const f of fx) {
          await out(`${base}_x_${f.name}`, groupX, encodeRGBA(f.s.img, f.s.x, f.s.y));
          if (ci === 0 && ONLY && /walk_r90_a$|walk_f_c$|wave_b|sick_gulp|huff_r|idle_look_r|hop_arms/.test(f.name)) await previewPNG(`${base}_x_${f.name}`, f.s.img);
        }
        for (const [kind, chunks, list] of ART2) {
          for (const ch of chunks) {
            const specs = list.filter((p) => (p[1].chunk || '') === ch);
            if (!specs.length) continue;
            const gk = kind === 'pextra' ? 'pxtra:e' : kind === 'pgame' ? 'pxtra:g' : kind;
            const g = kind === 'pextra' && ch === 's' ? `pwalkx:s:${sp}:${coat}:${st}` : ch ? `${gk}:${sp}:${coat}:${st}:${ch}` : `${gk}:${sp}:${coat}:${st}`;
            const fr = cluster(render1(specs));
            for (const f of fr) {
              bag[f.name] = f.s;
              await out(`${base}_${kind}_${f.name}`, g, encodeRGBA(f.s.img, f.s.x, f.s.y));
              if (ci === 0 && ONLY && PREV.test(f.name)) await previewPNG(`${base}_${kind}_${f.name}`, f.s.img);
            }
          }
        }
        if (ci === 0 && ONLY) await strips(base, bag);
        if (ci === 0) {
          pose(a, POSES_BASE[0][1]);
          const head = project(a.headTop(HEAD.clone())), body = project(a.center(HEAD.clone()));
          pose(a, POSES_BASE.find((p) => p[0] === 'sleep')[1]);
          const shead = project(a.headTop(HEAD.clone()));
          petMeta.push({ sp, st, head: rd(head), body: rd(body), shead: rd(shead) });
          headBase.push(POSES_BASE.map(([, spec]) => { pose(a, spec); return rd(project(a.headTop(HEAD.clone()))); }));
          headX.push(homePoses.map(([, spec]) => { pose(a, spec); return rd(project(a.headTop(HEAD.clone()))); }));
          headYaw.push(WALK_YAWS.map(([yn, yaw]) => WALK_PHASES.map(([pn, sg]) => { pose(a, walkSpec(yn, yaw, pn, sg, 'neutral')); return rd(project(a.headTop(HEAD.clone()))); })));
          headExtra.push(POSES_EXTRA.map(([, spec]) => { pose(a, spec); return rd(project(a.headTop(HEAD.clone()))); }));
        }
        scene.remove(a.group);
        const f = world.food; f.visible = true;
        f.position.set(0, 0, 0.15 + 0.62 * a.d.S + 0.25);
        for (const [fn, kind, k] of FOODS) {
          world.foodBowl.visible = kind === 'meal'; world.foodDonut.visible = kind === 'snack';
          world.mound.scale.set(0.22, 0.12, 0.22); world.foodDonut.scale.setScalar(1);
          world.eatProgress(k);
          const s = spriteOf([f], dayPlate);
          await out(`${base}_${fn}`, group, encodeRGBA(s.img, s.x, s.y));
        }
        if (ci === 0) {
          const fp = f.position;
          world.foodBowl.visible = true; world.foodDonut.visible = false;
          world.mound.scale.set(0.22, 0.12, 0.22); world.foodDonut.scale.setScalar(1);
          world.mound.visible = false;
          const sBowl = spriteOf([f], dayPlate);
          world.mound.visible = true;
          const bowlMesh = world.foodBowl.children[0];
          bowlMesh.material.colorWrite = false;
          const r = isolate([f]); const mr = render(); r();
          bowlMesh.material.colorWrite = true;
          const sMound = crop(mr);
          world.foodBowl.visible = false; world.foodDonut.visible = true; world.mound.visible = true;
          const sDonut = spriteOf([f], dayPlate);
          world.foodBowl.visible = true;
          foodSprites.push({ sp, st, layers: [sBowl, sMound, sDonut] });
          const mc = world.mound.getWorldPosition(new THREE.Vector3()), dc = world.foodDonut.getWorldPosition(new THREE.Vector3());
          foodMeta.push({ sp, st, floor: [Math.round(project(V3(fp.x, 0, fp.z))[0]), sBowl.y + sBowl.img.h - 4], mound: rd(project(mc)), donut: rd(project(dc)) });
        }
        f.visible = false;
        log('pet', group, Math.round(performance.now() - t0));
      }
    }
  }
  clearCamera();
  setEnv(12, true, false);
  meta('petMeta', petMeta);
  state.petFood = foodSprites;
  if (ONLY) return;

  {
    const foodOrder = Object.keys(SPECIES).flatMap((sp) => STAGES.map((st) => foodSprites.find((q) => q.sp === sp && q.st === st)));
    for (const fs of foodOrder) for (const [li, ln] of ['bowl', 'mound', 'donut'].entries()) {
      await out(`food_${fs.sp}_${fs.st}_${ln}`, 'food:all', encodeRGBA(fs.layers[li].img, fs.layers[li].x, fs.layers[li].y));
    }
  }

  const species = Object.keys(SPECIES);
  const cid = (s) => s.replace(/[^A-Za-z0-9]/g, '_').toUpperCase();
  const C = [];
  C.push(`#define PWALK_FRAMES ${xNames.length}`, 'enum {');
  xNames.forEach((n, i) => C.push(`    PW_${cid(n)} = ${i},`));
  C.push('};');
  C.push('static const unsigned short pwalk_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {');
  for (const s of species) {
    const rows = [];
    for (let c = 0; c < Math.max(...species.map((q) => SPECIES[q].coats.length)); c++) {
      const coat = SPECIES[s].coats[c] ?? SPECIES[s].coats[0];
      rows.push('{ ' + STAGES.map((st) => 'G_' + cid(`pwalk:${s}:${coat}:${st}`)).join(', ') + ' }');
    }
    C.push(`    { ${rows.join(', ')} },`);
  }
  C.push('};');
  C.push('#if TAMA_DBG');
  C.push('static const char *const pet_frame_name[] = { ' + [...POSES_BASE.map((p) => p[0]), ...FOODS.map((f) => f[0])].map((n) => JSON.stringify(n)).join(', ') + ' };');
  C.push('static const char *const pwalk_frame_name[] = { ' + xNames.map((n) => JSON.stringify(n)).join(', ') + ' };');
  C.push('#endif');
  C.push(`static const short pet_head_base[PET_SPECIES * PET_STAGES][${POSES_BASE.length}][2] = {`);
  headBase.forEach((h, i) => C.push(`    { ${h.map((p) => `{${p[0]},${p[1]}}`).join(',')} },`));
  C.push('};');
  C.push(`static const short pet_head_walk[PET_SPECIES * PET_STAGES][PWALK_FRAMES][2] = {`);
  headX.forEach((h, i) => C.push(`    { ${h.map((p) => `{${p[0]},${p[1]}}`).join(',')} },`));
  C.push('};');
  {
    const yaws = WALK_YAWS.filter(([n]) => CFG.yaws.includes(n)), phs = WALK_PHASES.filter(([n]) => CFG.phases.includes(n));
    C.push(`#define PW_YAW_COUNT ${yaws.length}`, `#define PW_PHASE_COUNT ${phs.length}`);
    C.push('static const short pw_yaw_deg[PW_YAW_COUNT] = { ' + yaws.map(([, v]) => Math.round(v / D)).join(', ') + ' };');
    C.push('static const unsigned char pw_walk[PW_YAW_COUNT][PW_PHASE_COUNT][4] = {');
    for (const [yn] of yaws) {
      C.push('    { ' + phs.map(([pn]) => '{ ' + WALK_EXPRS.map(([en]) => { const nm = `walk_${yn}_${pn}${en}`; const i = xNames.indexOf(nm); return i >= 0 ? i : xNames.indexOf(`walk_${yn}_${pn}`); }).join(', ') + ' }').join(', ') + ' },');
    }
    C.push('};');
  }
  C.push('enum { FOOD_BOWL, FOOD_MOUND, FOOD_DONUT };');
  C.push('static const short pet_food_pt[PET_SPECIES * PET_STAGES][3][2] = {');
  for (const sp of species) for (const st of STAGES) { const m = foodMeta.find((q) => q.sp === sp && q.st === st); C.push(`    { {${m.floor}}, {${m.mound}}, {${m.donut}} },`); }
  C.push('};');
  C.push('static const struct { short z_q8; int floor_y_q4; int pxu_q8; } home_ground[3][4] = {');
  for (const st of STAGES) C.push('    { ' + camMeta[st].ground.map(([z, y, u]) => `{ ${Math.round(z * 256)}, ${Math.round(y * 16)}, ${Math.round(u * 256)} }`).join(', ') + ' },');
  C.push('};');
  C.push('enum { HP_RUG, HP_BOUND_LT, HP_BOUND_RT, HP_BOUND_LB, HP_BOUND_RB, HP_BED_WALK, HP_BED, HP_MESS0, HP_MESS1, HP_MESS2, HP_STINK0, HP_STINK1, HP_STINK2, HP_COUNT };');
  C.push('static const short home_pt[3][HP_COUNT][2] = {');
  for (const st of STAGES) {
    const p = camMeta[st].pts;
    const all = [p.rug, ...p.bounds, p.bedWalk, p.bed, ...p.messFloor, ...p.messStink].map(rd);
    C.push('    { ' + all.map((q) => `{${q[0]},${q[1]}}`).join(', ') + ' },');
  }
  C.push('};');
  {
    const C2 = [];
    const NY = WALK_YAWS.length, NP = WALK_PHASES.length, NE = WX_EXPRS.length;
    const gi = (name) => POSES_WX.findIndex((p) => p[0] === name);
    const val = (i) => (i >= 0 ? String(i) : 'PX_NONE');
    const coatRows = (fn) => species.map((s) => {
      const rows = [];
      for (let c = 0; c < Math.max(...species.map((q) => SPECIES[q].coats.length)); c++) {
        const coat = SPECIES[s].coats[c] ?? SPECIES[s].coats[0];
        rows.push(fn(s, coat));
      }
      return `    { ${rows.join(', ')} },`;
    });
    C2.push(`#define PX_YAWS ${NY}`, `#define PX_PHASES ${NP}`, `#define PX_EXPRS ${NE}`, `#define PX_NFRAMES ${POSES_WX.length}`, '#define PX_NONE 0xFFFF');
    C2.push('static const short px_yaw_deg[PX_YAWS] = { ' + WALK_YAWS.map(([, v]) => Math.round(v / D)).join(', ') + ' };');
    C2.push('static const unsigned short px_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES][PX_YAWS] = {');
    C2.push(...coatRows((s, coat) => '{ ' + STAGES.map((st) => '{ ' + WALK_YAWS.map(([yn]) => (WX_CHUNKS.includes(yn) ? 'G_' + cid(`pwalkx:${s}:${coat}:${st}:${yn}`) : '0xFFFF')).join(', ') + ' }').join(', ') + ' }'));
    C2.push('};');
    const cnt = {}; const idxIn = POSES_WX.map(([, sp]) => (cnt[sp.chunk] = (cnt[sp.chunk] ?? -1) + 1));
    C2.push('static const unsigned char px_frame_idx[PX_NFRAMES] = { ' + idxIn.join(', ') + ' };');
    C2.push('static const unsigned char px_frame_full[PX_NFRAMES] = { ' + POSES_WX.map(([, sp]) => (sp.ovl ? 0 : 1)).join(', ') + ' };');
    const t2 = (fn) => '{ ' + WALK_YAWS.map(([yn]) => '{ ' + WALK_PHASES.map(([pn]) => fn(yn, pn)).join(', ') + ' }').join(', ') + ' }';
    {
      const fy = POSES_WX.map(([n]) => { const m = /^(?:walk|blink|ice_walk)_(f|r45|r90|r135|bk|l135|l90|l45)_(c|a1|a|b1|b)/.exec(n); return m ? [WALK_YAWS.findIndex(([yn]) => yn === m[1]), WALK_PHASES.findIndex(([pn]) => pn === m[2])] : [0, 0]; });
      C2.push('static const unsigned char px_frame_yaw[PX_NFRAMES] = { ' + fy.map((q) => q[0]).join(', ') + ' };');
      C2.push('static const unsigned char px_frame_phase[PX_NFRAMES] = { ' + fy.map((q) => q[1]).join(', ') + ' };');
    }
    C2.push(`static const unsigned short px_walk[PX_YAWS][PX_PHASES] = ${t2((yn, pn) => val(gi(`walk_${yn}_${pn}`)))};`);
    C2.push('static const unsigned short px_face[PX_YAWS][PX_PHASES][PX_EXPRS][2] = ' + t2((yn, pn) => '{ ' + WX_EXPRS.map(([en]) => `{ ${en ? val(gi(`walk_${yn}_${pn}${en}`)) : 'PX_NONE'}, ${val(gi(`blink_${yn}_${pn}${en}`))} }`).join(', ') + ' }') + ';');
    C2.push(`static const unsigned short px_ice[PX_YAWS][PX_PHASES] = ${t2((yn, pn) => val(gi(`ice_walk_${yn}_${pn}`)))};`);
    C2.push(`static const short pet_head_yaw[PET_SPECIES * PET_STAGES][PX_YAWS][PX_PHASES][2] = {`);
    headYaw.forEach((h, i) => C2.push(`    { ${h.map((r) => '{ ' + r.map((p) => `{${p[0]},${p[1]}}`).join(',') + ' }').join(', ')} },`));
    C2.push('};');

    const pe = (n) => POSES_EXTRA.findIndex((p) => p[0] === n);
    const pv = (i) => (i >= 0 ? String(i) : '255');
    C2.push(`#define PE_FRAMES ${POSES_EXTRA.length}`, 'enum {');
    POSES_EXTRA.forEach(([n], i) => C2.push(`    PE_${cid(n)} = ${i},`));
    C2.push('};');
    C2.push('static const unsigned char pe_frame_full[PE_FRAMES] = { ' + POSES_EXTRA.map(([, sp]) => (sp.ovl ? 0 : 1)).join(', ') + ' };');
    const turnRow = (side, e, bl) => {
      const base = e === 'smile' ? pe(`turn_${side}_n`) : pe(`turn_${side}_${e}`);
      const ov = bl ? pe(`blink_turn_${side}_${e}`) : (e === 'smile' ? pe(`turn_${side}_smile`) : -1);
      return `{${pv(base)},${pv(ov)}}`;
    };
    C2.push('static const unsigned char pe_turn[2][5][2][2] = { ' + ['r', 'l'].map((side) => '{ ' + ['n', 'smile', 'sad', 'tired', 'sick'].map((e) => `{ ${turnRow(side, e, 0)}, ${turnRow(side, e, 1)} }`).join(', ') + ' }').join(', ') + ' };');
    C2.push('static const unsigned char pe_tail[4][3] = { ' + ['idle', 'smile', 'sad', 'tired'].map((n) => `{ ${pv(pe(`${n}_tail_m`))}, ${pv(pe(`${n}_tail_z`))}, ${pv(pe(`${n}_tail_p`))} }`).join(', ') + ' };');
    C2.push('static const short pe_tail_amp_q12[4] = { 901, 2048, 901, 901 };');
    C2.push('static const short pe_tail_base_q12[4] = { 715, 715, 799, 799 };');
    C2.push('static const unsigned short pextra_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {');
    C2.push(...coatRows((s, coat) => '{ ' + STAGES.map((st) => 'G_' + cid(`pxtra:e:${s}:${coat}:${st}`)).join(', ') + ' }'));
    C2.push('};');
    const nSpirit = POSES_EXTRA.filter((p) => SPIRIT_POSE.test(p[0])).length;
    if (!POSES_EXTRA.slice(-nSpirit).every((p) => SPIRIT_POSE.test(p[0]))) throw new Error('the Spirit poses must be the last of POSES_EXTRA');
    C2.push(`#define PE_SPIRIT_BASE ${POSES_EXTRA.length - nSpirit}`);
    C2.push('static const unsigned short spirit_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {');
    C2.push(...coatRows((s, coat) => '{ ' + STAGES.map((st) => 'G_' + cid(`pwalkx:s:${s}:${coat}:${st}`)).join(', ') + ' }'));
    C2.push('};');
    C2.push(`static const short pet_head_extra[PET_SPECIES * PET_STAGES][PE_FRAMES][2] = {`);
    headExtra.forEach((h, i) => C2.push(`    { ${h.map((p) => `{${p[0]},${p[1]}}`).join(',')} },`));
    C2.push('};');

    const nRun = POSES_GAME.filter((p) => p[1].chunk === 'run').length;
    C2.push(`#define PG_FRAMES ${POSES_GAME.length}`, '#define PG_RUN_BASE 0', `#define PG_DANCE_BASE ${nRun}`);
    C2.push(`#define PG_RUN(lean, phase, eat) (((lean) * ${NP} + (phase)) * 2 + (eat))`);
    C2.push('#define PG_DANCE(state, roll, tail) (PG_DANCE_BASE + ((state) * 3 + (roll)) * 3 + (tail))');
    C2.push('static const unsigned short pgame_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES][2] = {');
    C2.push(...coatRows((s, coat) => '{ ' + STAGES.map((st) => `{ G_${cid(`pxtra:g:${s}:${coat}:${st}:run`)}, G_${cid(`pxtra:g:${s}:${coat}:${st}:dance`)} }`).join(', ') + ' }'));
    C2.push('};');
    meta('cgen_pet2', C2);
    for (const k of ['pwalkx', 'pxtra']) meta('external_' + k, true);
    meta('slot_PWX0', 'pwalkx'); meta('slot_PWX1', 'pwalkx'); meta('slot_PXTRA', 'pxtra');
  }
  meta('cgen_pwalk', C);
  meta('slot_PWALK', 'pwalk');
  meta('slot_FOOD', 'food');
  meta('homeCameras', camMeta);
});
