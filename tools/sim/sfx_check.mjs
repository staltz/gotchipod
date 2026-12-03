#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const SIM = path.join(ROOT, 'build/tama_sim');
const refDir = process.argv[2];
if (!refDir) { console.error('usage: sfx_check.mjs REFDIR'); process.exit(2); }
const index = JSON.parse(fs.readFileSync(path.join(refDir, 'index.json'), 'utf8'));
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'sfxcheck-'));

function readRef(file) {
  const b = fs.readFileSync(path.join(refDir, file));
  return new Float32Array(b.buffer, b.byteOffset, b.byteLength / 4);
}
function readWav(file) {
  const b = fs.readFileSync(file);
  const n = (b.length - 44) / 4;
  const out = new Float32Array(n);
  for (let i = 0; i < n; i++) out[i] = b.readInt16LE(44 + i * 4) / 32768;
  return out;
}
function run(script, name) {
  const sp = path.join(tmp, name + '.txt'), wp = path.join(tmp, name + '.wav');
  fs.writeFileSync(sp, script);
  execFileSync(SIM, [sp], { cwd: ROOT, env: { ...process.env, TAMA_WAV: wp, TAMA_ASSETS: path.join(ROOT, 'payload/os/assets.bin') }, stdio: ['ignore', 'ignore', 'inherit'] });
  return readWav(wp);
}
function stats(c, r, off = 0) {
  let se = 0, sr = 0, sc = 0, sx = 0, pk = 0;
  const n = r.length;
  for (let i = 0; i < n; i++) {
    const a = c[off + i] || 0, b = r[i];
    se += (a - b) * (a - b); sr += b * b; sc += a * a; sx += a * b;
    pk = Math.max(pk, Math.abs(a - b));
  }
  let tail = 0;
  for (let i = off + n; i < Math.min(c.length, off + n + 22050); i++) tail = Math.max(tail, Math.abs(c[i]));
  const rmsR = Math.sqrt(sr / n), rmsC = Math.sqrt(sc / n);
  return {
    err: 10 * Math.log10((se / n + 1e-18) / (sr / n + 1e-18)), peak: pk * 100,
    corr: sx / Math.sqrt(sr * sc + 1e-30), ratio: rmsC / (rmsR + 1e-18), tail, rmsR,
  };
}
const fmt = (n, w, d = 1) => n.toFixed(d).padStart(w);
console.log('effect       secs   ref rms  err dB  peak%  corr    ratio  tail');
const rows = [];
for (const [name, info] of Object.entries(index)) {
  let st;
  if (info.variants > 1) {
    const script = 'sound on\n' + Array.from({ length: 8 }, () => `sfx ${name}\nwait 300\n`).join('');
    const c = run(script, name);
    const step = Math.floor(330 * 44.1);
    let worst = null; const picks = [];
    for (let k = 0; k < 8; k++) {
      let best = null, bj = 0;
      for (let j = 0; j < info.variants; j++) {
        const r = readRef(`${name}.v${j}.f32`);
        const s = stats(c, r, k * step);
        if (!best || s.err < best.err) { best = s; bj = j; }
      }
      picks.push(bj);
      if (!worst || best.err > worst.err) worst = best;
    }
    st = worst; st.tail = 0; st.note = 'variants ' + picks.join('');
  } else {
    const c = run(`sound on\nsfx ${name}\nwait 2600\n`, name);
    st = stats(c, readRef(`${name}.f32`));
  }
  rows.push({ name, ...st });
  console.log(`${name.padEnd(12)} ${fmt(info.end, 5, 2)}  ${fmt(st.rmsR, 8, 4)} ${fmt(st.err, 7)}  ${fmt(st.peak, 5)}  ${fmt(st.corr, 6, 4)}  ${fmt(st.ratio, 6, 3)}  ${fmt(st.tail, 6, 5)} ${st.note || ''}`);
}
for (const f of [523, 659, 784, 1046, 1319]) {
  const c = run(`sound on\nnote ${f}\nwait 600\n`, 'note' + f);
  const st = stats(c, readRef(`note${f}.f32`));
  rows.push({ name: 'note' + f, ...st });
  console.log(`${('note' + f).padEnd(12)} ${fmt(0.4, 5, 2)}  ${fmt(st.rmsR, 8, 4)} ${fmt(st.err, 7)}  ${fmt(st.peak, 5)}  ${fmt(st.corr, 6, 4)}  ${fmt(st.ratio, 6, 3)}  ${fmt(st.tail, 6, 5)}`);
}
const worst = rows.reduce((a, b) => (b.err > a.err ? b : a));
const mean = rows.reduce((s, r) => s + r.err, 0) / rows.length;
console.log(`\n${rows.length} effects, mean err ${mean.toFixed(1)} dB, worst ${worst.name} ${worst.err.toFixed(1)} dB, min corr ${Math.min(...rows.map((r) => r.corr)).toFixed(4)}`);
fs.rmSync(tmp, { recursive: true, force: true });
