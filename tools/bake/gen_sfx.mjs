#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { SR, NVARIANTS, variantRandom } from './sfx_common.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const SRC = path.join(ROOT, 'prototype/src/audio.js');
const OUT = process.argv[2] || path.join(ROOT, 'payload/os/sfx_gen.h');
const src = fs.readFileSync(SRC, 'utf8');

function need(re, what) {
  const m = src.match(re);
  if (!m) throw new Error(`audio.js no longer matches what the C synth assumes: ${what}`);
  return m;
}

const MASTER = parseFloat(need(/master\.gain\.value = ([0-9.]+)/, 'master gain')[1]);
const FLOOR = parseFloat(need(/g\.gain\.setValueAtTime\(([0-9.]+), t\);\s*\n\s*g\.gain\.exponentialRampToValueAtTime\(vol, t \+ ([0-9.]+)\);\s*\n\s*g\.gain\.exponentialRampToValueAtTime\(\1, t \+ dur\)/, 'tone envelope')[1]);
const ATTACK = parseFloat(need(/exponentialRampToValueAtTime\(vol, t \+ ([0-9.]+)\)/, 'tone attack')[1]);
need(/f\.type = 'bandpass'/, 'noise band-pass filter');
need(/g\.gain\.setValueAtTime\(vol, t\); g\.gain\.exponentialRampToValueAtTime\(([0-9.]+), t \+ dur\)/, 'noise envelope');
need(/o\.frequency\.exponentialRampToValueAtTime\(f2, t \+ dur\)/, 'frequency glide');
need(/ctx\.sampleRate \* 0\.5/, 'noise buffer');
const WAVES = ['sine', 'triangle', 'square', 'sawtooth'];

let ops = [];
const tone = (f, t0, dur, type = 'sine', vol = 0.2, f2 = 0) => ops.push({ k: 'tone', t0, dur, type, f, f2, vol });
const noise = (t0, dur, vol, freq = 3000, q = 1) => ops.push({ k: 'noise', t0, dur, vol, freq, q });
const seq = (notes, step, dur, type, vol) => notes.forEach((n, i) => n && tone(n, i * step, dur, type, vol));
const tbl = need(/const SFX = (\{[\s\S]*?\n\});/, 'SFX table')[1];
const SFX = eval('(' + tbl + ')');
const noteSrc = need(/export function note\(freq, dur = 0\.22\) \{([\s\S]*?)\n\}/, 'note()')[1];
const noteFn = eval('(function (freq, dur = 0.22) {' + noteSrc.replace(/if \(!audio\.on \|\| !ctx\) return;/, '') + '})');

function record(fn, j) {
  const real = Math.random;
  Math.random = variantRandom(j);
  ops = [];
  try { fn(); } finally { Math.random = real; }
  return ops.map((o) => ({ ...o }));
}

const NYQ = SR / 2;
const NLEVEL = 33;
const F0 = NYQ / 2048;
const LVL_NP = [], LVL_UB16 = [];
for (let i = 0; i < NLEVEL; i++) {
  LVL_NP.push(Math.max(1, Math.floor(2048 / Math.pow(2, i / 3) + 1e-9)));
  LVL_UB16.push(Math.round(F0 * Math.pow(2, i / 3) * 16));
}
function pair(f) {
  const pr = Math.max(0, Math.min(NLEVEL - 1, 1 + 3 * Math.log2(Math.max(f, 1e-3) / F0)));
  const i1 = Math.floor(pr), i2 = Math.min(i1 + 1, NLEVEL - 1);
  return { hi: LVL_NP[i1], lo: LVL_NP[i2], x: pr - i1 };
}
const coef = {
  1: (n) => (n & 1 ? (8 / (Math.PI * Math.PI)) * (((n - 1) / 2) & 1 ? -1 : 1) / (n * n) : 0),
  2: (n) => (n & 1 ? 4 / (Math.PI * n) : 0),
  3: (n) => (2 / (Math.PI * n)) * (n & 1 ? 1 : -1),
};
function peakOf(w, np) {
  const N = 4096;
  let mx = 0;
  const c = []; for (let n = 1; n <= np; n++) c[n] = coef[w](n);
  const lo = w === 3 ? N / 2 - 64 : 0, hi = w === 3 ? N / 2 + 64 : N / 4 + 1;
  for (let j = lo; j < hi; j++) {
    let s = 0;
    for (let n = 1; n <= np; n++) if (c[n]) s += c[n] * Math.sin(2 * Math.PI * ((n * j) % N) / N);
    mx = Math.max(mx, Math.abs(s));
  }
  return mx;
}
const WT_K = [0, 0, 0, 0];
for (const w of [1, 2, 3]) WT_K[w] = Math.round(coef[w](1) / peakOf(w, LVL_NP[0]) * (1 << 24));

const q = (v, bits) => Math.round(v * Math.pow(2, bits));
const u32 = (v) => { if (!(v >= 0 && v <= 4294967295)) throw new Error('u32 overflow ' + v); return v >>> 0; };
const s32 = (v) => { if (!(v >= -2147483648 && v <= 2147483647)) throw new Error('s32 overflow ' + v); return v | 0; };

const startFrame = (t0) => Math.ceil(t0 * SR);
function toneRec(o) {
  const start = startFrame(o.t0);
  const nTot = Math.round(o.dur * SR);
  const nAtt = Math.min(Math.round(ATTACK * SR), nTot - 1);
  const g0 = FLOOR * MASTER, gpk = o.vol * MASTER;
  const w = WAVES.indexOf(o.type);
  if (w < 0) throw new Error('oscillator type ' + o.type);
  const pr = pair(Math.max(o.f, o.f2 || 0));
  return {
    start, inc0: u32(q(o.f / SR, 32)), glide: o.f2 ? u32(q(Math.pow(o.f2 / o.f, 1 / nTot), 30)) : 1 << 30,
    nAtt, nTot, g0: u32(q(g0, 32)), gpk: u32(q(gpk, 32)),
    mAtt: u32(q(Math.pow(gpk / g0, 1 / nAtt), 30)), mDec: u32(q(Math.pow(g0 / gpk, 1 / (nTot - nAtt)), 30)),
    npHi: w ? pr.hi : 0, npLo: w ? pr.lo : 0, x: w ? Math.round(pr.x * 32768) : 0, wave: w,
  };
}
function noiseRec(o) {
  const w0 = 2 * Math.PI * o.freq / SR, alpha = Math.sin(w0) / (2 * o.q), a0 = 1 + alpha;
  const nTot = Math.round(o.dur * SR);
  return {
    start: startFrame(o.t0), nTot, g0: u32(q(o.vol * MASTER, 32)),
    mDec: u32(q(Math.pow(FLOOR / o.vol, 1 / nTot), 30)),
    b0: s32(q(alpha / a0, 28)), a1: s32(q(-2 * Math.cos(w0) / a0, 28)), a2: s32(q((1 - alpha) / a0, 28)),
  };
}

const names = Object.keys(SFX);
const tones = [], noises = [], defs = [], wtUsed = new Set();
for (const name of names) {
  const runs = [];
  for (let j = 0; j < NVARIANTS; j++) runs.push(record(SFX[name], j));
  const same = runs.every((r) => JSON.stringify(r) === JSON.stringify(runs[0]));
  const vars = same ? [runs[0]] : runs;
  const nt = vars[0].filter((o) => o.k === 'tone').length, nn = vars[0].length - nt;
  const def = { name, t0: tones.length, nt, n0: noises.length, nn, nvar: vars.length };
  for (const v of vars) {
    const vt = v.filter((o) => o.k === 'tone'), vn = v.filter((o) => o.k === 'noise');
    if (vt.length !== nt || vn.length !== nn) throw new Error(name + ': variants differ in op count');
    for (const o of vt) { const r = toneRec(o); tones.push(r); if (r.npHi) { wtUsed.add(r.wave + ':' + r.npHi); wtUsed.add(r.wave + ':' + r.npLo); } }
    for (const o of vn) noises.push(noiseRec(o));
  }
  def.end = Math.max(...vars.flatMap((v) => v.map((o) => o.t0 + o.dur)));
  defs.push(def);
}
const nr = (() => { ops = []; noteFn.call(null, 1000, 0.22); return ops.map((o) => ({ ...o })); })();
if (nr.length !== 2 || nr[0].f !== 1000 || nr[1].f !== 2000 || nr[0].t0 || nr[1].t0 || nr[0].f2 || nr[1].f2) throw new Error('note() no longer two tones at f and 2f');
for (let f = 400; f <= 1400; f += 2) { const p = pair(f); wtUsed.add('1:' + p.hi); wtUsed.add('1:' + p.lo); }

const id = (n) => 'SFX_' + n.replace(/([a-z])([A-Z])/g, '$1$2').toUpperCase();
let h = '';
h += '#ifndef TAMA_SFX_IDS\n#define TAMA_SFX_IDS\n';
h += 'enum {\n' + names.map((n) => `    ${id(n)},`).join('\n') + '\n    SFX__COUNT\n};\n#endif\n\n';
h += '#if defined(SFX_GEN_TABLES) && !defined(TAMA_SFX_TABLES)\n#define TAMA_SFX_TABLES\n';
h += `#define SFX_SR ${SR}\n#define SFX_NLEVEL ${NLEVEL}\n#define SFX_NVAR ${NVARIANTS}\n\n`;
const SINE = Array.from({ length: 1025 }, (_, i) => Math.round(32767 * Math.sin(2 * Math.PI * i / 1024)));
h += 'static const s16 SFX_SINE[1025] = {' + SINE.map((v, i) => (i % 16 ? '' : '\n    ') + v + ',').join(' ') + '\n};\n\n';
h += 'typedef struct {\n    u32 start, inc0, glide, n_att, n_tot, g0, gpk, m_att, m_dec;\n    u16 np_hi, np_lo, x;\n    u8 wave, pad;\n} sfx_tone_t;\n';
h += 'typedef struct { u32 start, n_tot, g0, m_dec; s32 b0, a1, a2; } sfx_noise_t;\n';
h += 'typedef struct { u16 t0, nt, n0, nn; u8 nvar, pad[3]; } sfx_def_t;\n\n';
h += `static const u32 SFX_WT_K[4] = { 0, ${WT_K[1]}u, ${WT_K[2]}u, ${WT_K[3]}u };\n`;
h += `static const u16 SFX_LVL_NP[SFX_NLEVEL] = { ${LVL_NP.join(', ')} };\n`;
h += `static const u32 SFX_LVL_UB16[SFX_NLEVEL] = { ${LVL_UB16.join(', ')} };\n\n`;
h += `#define SFX_NWT ${wtUsed.size}\n\n`;
const T = (r) => `{ ${r.start}, ${r.inc0}u, ${r.glide}u, ${r.nAtt}, ${r.nTot}, ${r.g0}u, ${r.gpk}u, ${r.mAtt}u, ${r.mDec}u, ${r.npHi}, ${r.npLo}, ${r.x}, ${r.wave}, 0 }`;
h += 'static const sfx_tone_t sfx_tones[] = {\n' + tones.map((r) => '    ' + T(r) + ',').join('\n') + '\n};\n';
h += 'static const sfx_noise_t sfx_noises[] = {\n' + noises.map((r) => `    { ${r.start}, ${r.nTot}, ${r.g0}u, ${r.mDec}u, ${r.b0}, ${r.a1}, ${r.a2} },`).join('\n') + '\n};\n';
h += 'static const sfx_def_t sfx_defs[SFX__COUNT] = {\n' + defs.map((d) => `    { ${d.t0}, ${d.nt}, ${d.n0}, ${d.nn}, ${d.nvar}, { 0, 0, 0 } },`).join('\n') + '\n};\n\n';
h += 'typedef struct { u32 g0, gpk, m_att, ln_q16; u8 wave, fmul; u16 dur_pm; } sfx_note_t;\n';
const nrec = nr.map((o) => ({
  g0: u32(q(FLOOR * MASTER, 32)), gpk: u32(q(o.vol * MASTER, 32)),
  mAtt: u32(q(Math.pow(o.vol / FLOOR, 1 / Math.round(ATTACK * SR)), 30)),
  wave: WAVES.indexOf(o.type), fmul: Math.round(o.f / 1000), pm: Math.round(o.dur / 0.22 * 1000), ln: Math.log(o.vol / FLOOR),
}));
h += 'static const sfx_note_t sfx_note_ops[2] = {\n' + nrec.map((r) => `    { ${r.g0}u, ${r.gpk}u, ${r.mAtt}u, ${q(r.ln, 16)}u, ${r.wave}, ${r.fmul}, ${r.pm} },`).join('\n') + '\n};\n';
h += '#define SFX_NOTE_DEFAULT_MS 220\n';
h += '\n#if TAMA_DBG\nstatic const char *const sfx_names[SFX__COUNT] = {\n' + names.map((n) => `    "${n}",`).join('\n') + '\n};\n#endif\n';
h += '\n#endif\n';
fs.writeFileSync(OUT, h);
console.log(`wrote ${path.relative(ROOT, OUT)}: ${names.length} effects, ${tones.length} tone ops, ${noises.length} noise ops, ${wtUsed.size} wave tables, ${(h.length / 1024).toFixed(1)} KB`);
