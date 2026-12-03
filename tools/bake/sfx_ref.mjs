#!/usr/bin/env node
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const PROTO = path.join(ROOT, 'prototype');
const outDir = process.argv[2];
if (!outDir) { console.error('usage: sfx_ref.mjs OUTDIR'); process.exit(2); }
fs.mkdirSync(outDir, { recursive: true });
const TYPES = { '.js': 'text/javascript', '.mjs': 'text/javascript', '.html': 'text/html' };

function findChrome() {
  if (process.env.CHROME) return process.env.CHROME;
  const cache = path.join(os.homedir(), 'Library/Caches/ms-playwright');
  const dirs = fs.existsSync(cache) ? fs.readdirSync(cache).filter((d) => /^chromium-\d+$/.test(d)).sort().reverse() : [];
  for (const d of dirs) {
    for (const rel of ['chrome-mac-arm64/Google Chrome for Testing.app/Contents/MacOS/Google Chrome for Testing',
      'chrome-mac/Chromium.app/Contents/MacOS/Chromium', 'chrome-linux/chrome']) {
      const p = path.join(cache, d, rel);
      if (fs.existsSync(p)) return p;
    }
  }
  throw new Error('No Chromium found; set CHROME=/path/to/chrome');
}

const server = http.createServer((req, res) => {
  const url = decodeURIComponent(req.url.split('?')[0]);
  const file = url === '/' ? null : url.startsWith('/bake/') ? path.join(HERE, url.slice(6)) : path.join(PROTO, url);
  if (!file || (!file.startsWith(HERE) && !file.startsWith(PROTO))) {
    if (url === '/') { res.writeHead(200, { 'Content-Type': 'text/html' }); res.end('<!doctype html><title>sfx</title>'); return; }
    res.writeHead(404); res.end(); return;
  }
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); res.end(); return; }
    res.writeHead(200, { 'Content-Type': TYPES[path.extname(file)] || 'application/octet-stream', 'Cache-Control': 'no-store' });
    res.end(data);
  });
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const port = server.address().port;

const { chromium } = await import('playwright-core');
const browser = await chromium.launch({ executablePath: findChrome() });
const page = await browser.newPage();
page.on('console', (m) => { if (process.env.VERBOSE) console.log('  [page]', m.text()); });
page.on('pageerror', (e) => console.error('  [pageerror]', e.message));
await page.goto(`http://127.0.0.1:${port}/`);

const render = async ({ name, variant, seconds, note }) => {
  const common = await import('/bake/sfx_common.mjs');
  const mod = await import(`/src/audio.js?i=${Math.random()}`);
  let ctx = null;
  const Real = window.OfflineAudioContext;
  window.AudioContext = function () {
    ctx = new Real(1, Math.ceil(seconds * 44100), 44100);
    ctx.resume = async () => {};
    return ctx;
  };
  if (!Real.prototype.createOscillator.pinned) {
    const createOsc = Real.prototype.createOscillator;
    Real.prototype.createOscillator = function () {
      const o = createOsc.call(this);
      const set = o.frequency.setValueAtTime.bind(o.frequency);
      o.frequency.setValueAtTime = (v, t) => { set(v, 0); return set(v, t); };
      return o;
    };
    Real.prototype.createOscillator.pinned = true;
  }
  const realRandom = Math.random;
  Math.random = common.noiseSource();
  mod.unlock();
  Math.random = variant >= 0 ? common.variantRandom(variant) : realRandom;
  if (note) mod.note(note.freq, note.dur); else mod.sfx(name);
  Math.random = realRandom;
  const buf = await ctx.startRendering();
  const d = buf.getChannelData(0);
  let s = '';
  const u8 = new Uint8Array(d.buffer.slice(d.byteOffset, d.byteOffset + d.byteLength));
  for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000));
  return btoa(s);
};

const hdr = fs.readFileSync(path.join(ROOT, 'payload/os/sfx_gen.h'), 'utf8');
const names = [...hdr.matchAll(/^\s+"(\w+)",$/gm)].map((m) => m[1]);
const tones = [...hdr.match(/sfx_tones\[\] = \{([\s\S]*?)\};/)[1].matchAll(/\{\s*(\d+),\s*\d+u,\s*\d+u,\s*\d+,\s*(\d+),/g)].map((m) => (+m[1] + +m[2]) / SR);
const noises = [...hdr.match(/sfx_noises\[\] = \{([\s\S]*?)\};/)[1].matchAll(/\{\s*(\d+),\s*(\d+),/g)].map((m) => (+m[1] + +m[2]) / SR);
const defs = [...hdr.matchAll(/^\s+\{ (\d+), (\d+), (\d+), (\d+), (\d+), \{ 0, 0, 0 \} \},$/gm)];
const index = {};
for (let i = 0; i < defs.length; i++) {
  const d = defs[i], name = names[i], t0 = +d[1], nt = +d[2], n0 = +d[3], nn = +d[4], nvar = +d[5];
  const end = Math.max(
    ...tones.slice(t0, t0 + nt * nvar),
    ...noises.slice(n0, n0 + nn * nvar),
  );
  const seconds = end + 0.12;
  const list = nvar > 1 ? [...Array(nvar).keys()] : [-1];
  for (const v of list) {
    const b64 = await page.evaluate(render, { name, variant: v, seconds, note: null });
    const file = v < 0 ? `${name}.f32` : `${name}.v${v}.f32`;
    fs.writeFileSync(path.join(outDir, file), Buffer.from(b64, 'base64'));
  }
  index[name] = { variants: nvar, end };
}
for (const f of [523, 659, 784, 1046, 1319]) {
  const b64 = await page.evaluate(render, { name: null, variant: -1, seconds: 0.4, note: { freq: f, dur: 0.22 } });
  fs.writeFileSync(path.join(outDir, `note${f}.f32`), Buffer.from(b64, 'base64'));
}
fs.writeFileSync(path.join(outDir, 'index.json'), JSON.stringify(index, null, 1));
console.log(`rendered ${Object.keys(index).length} effects into ${outDir}`);
await browser.close();
server.close();
