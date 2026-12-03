#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import http from 'node:http';
import zlib from 'node:zlib';
import { execFileSync } from 'node:child_process';
import { fileURLToPath, pathToFileURL } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const PROTO = path.join(ROOT, 'prototype');
const SIM = path.join(ROOT, 'build/tama_sim');
const [scnPath, outDir] = process.argv.slice(2);
if (!scnPath || !outDir) { console.error('usage: cmp.mjs SCENARIO OUTDIR'); process.exit(2); }
fs.mkdirSync(outDir, { recursive: true });

const NEEDK = ['hunger', 'happy', 'energy', 'clean', 'health'];
const SPECIES = ['fox', 'bunny', 'penguin', 'moonbear', 'whitetiger', 'cat'];
const COATS = { fox: ['red'], bunny: ['snow', 'cocoa', 'ash'], penguin: ['emperor'], moonbear: ['moon'], whitetiger: ['white'], cat: ['ginger', 'grey', 'tuxedo'] };
const THEMES = ['hud_mochi', 'hud_mint', 'hud_sakura', 'hud_night', 'hud_candy'];

const lines = fs.readFileSync(scnPath, 'utf8').split('\n').map((l) => l.replace(/\s+#.*$/, '').replace(/^#.*$/, '').trim()).filter(Boolean);
const setup = { species: 0, stage: 2, coat: 0, name: 'Mochi', clock: '12:00', age: 3, theme: 0, lang: 'en', coins: 120, needs: {}, battery: 80 };
let i = 0;
for (; i < lines.length && lines[i] !== 'go'; i++) {
  const [k, a, b] = lines[i].split(/\s+/);
  if (k === 'need') setup.needs[a] = +b;
  else if (k === 'name' || k === 'clock' || k === 'lang') setup[k] = a;
  else setup[k] = +a;
}
const steps = lines.slice(i + 1);

function runSim() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'tamacmp-'));
  const L = ['wander off', 'wait 600', 'press center', 'wait 800', 'press center', 'wait 5200', 'press center', 'wait 1500'];
  L.push(`name ${setup.name}`, `clock ${setup.clock}`, `pet ${setup.species} ${setup.stage} ${setup.coat}`, `age ${setup.age - 1}`);
  L.push(`theme ${setup.theme}`, `lang ${setup.lang === 'fi' ? 1 : 0}`, `coins ${setup.coins}`, `battery ${setup.battery} 0`, 'sound off', 'bond 50', 'perfect 2');
  const needs = { hunger: 80, happy: 80, energy: 80, clean: 80, health: 100, ...setup.needs };
  NEEDK.forEach((k, j) => L.push(`need ${j} ${needs[k]}`));
  L.push('wait 4000', 'hints');
  for (const s of steps) {
    if (s.startsWith('proto:')) continue;
    if (s.startsWith('sim:')) { L.push(s.slice(4).trim()); continue; }
    const [k, a] = s.split(/\s+/);
    if (k === 'shot') L.push(`shot ${path.join(dir, a + '.ppm')}`);
    else L.push(s);
  }
  const scr = path.join(dir, 'script.txt');
  fs.writeFileSync(scr, L.join('\n') + '\n');
  execFileSync(SIM, [scr], { cwd: ROOT, stdio: ['ignore', 'ignore', 'inherit'], env: { ...process.env, TAMA_SAVE: path.join(dir, 'save.bin') } });
  return dir;
}
function readPPM(f) {
  const b = fs.readFileSync(f);
  let p = 0; const tok = () => { while (/\s/.test(String.fromCharCode(b[p]))) p++; let s = ''; while (!/\s/.test(String.fromCharCode(b[p]))) s += String.fromCharCode(b[p++]); return s; };
  tok(); const w = +tok(), h = +tok(); tok(); p++;
  return { w, h, rgb: b.subarray(p, p + w * h * 3) };
}

function findChrome() {
  if (process.env.CHROME) return process.env.CHROME;
  const cache = path.join(os.homedir(), 'Library/Caches/ms-playwright');
  const dirs = fs.readdirSync(cache).filter((d) => /^chromium-\d+$/.test(d)).sort().reverse();
  for (const d of dirs) for (const rel of ['chrome-mac-arm64/Google Chrome for Testing.app/Contents/MacOS/Google Chrome for Testing', 'chrome-mac/Chromium.app/Contents/MacOS/Chromium']) {
    const p = path.join(cache, d, rel); if (fs.existsSync(p)) return p;
  }
  throw new Error('no Chromium');
}
async function runProto() {
  const TYPES = { '.js': 'text/javascript', '.html': 'text/html', '.css': 'text/css', '.json': 'application/json', '.png': 'image/png', '.woff2': 'font/woff2', '.ttf': 'font/ttf' };
  const server = http.createServer((req, res) => {
    const url = decodeURIComponent(req.url.split('?')[0]);
    const file = path.join(PROTO, url === '/' ? 'index.html' : url);
    fs.readFile(file, (err, data) => {
      if (err) { res.writeHead(404); res.end(); return; }
      res.writeHead(200, { 'Content-Type': TYPES[path.extname(file)] || 'application/octet-stream' }); res.end(data);
    });
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  const { chromium } = await import(pathToFileURL(path.join(ROOT, 'tools/bake/node_modules/playwright-core/index.mjs')).href);
  const browser = await chromium.launch({ executablePath: findChrome(), args: ['--use-angle=metal', '--ignore-gpu-blocklist', '--enable-gpu'] });
  const page = await browser.newPage({ viewport: { width: 640, height: 480 } });
  page.on('pageerror', (e) => console.error('[page error]', e.message));
  page.on('console', (m) => { if (m.type() === 'error') console.error('[page]', m.text()); });
  const [hh, mm] = setup.clock.split(':').map(Number);
  const base = new Date(2027, 0, 10, hh, mm, 0).getTime();
  const DAY = 86400000;
  const needs = { hunger: 80, happy: 80, energy: 80, clean: 80, health: 100, ...setup.needs };
  const sp = SPECIES[setup.species];
  await page.addInitScript(({ base, st }) => {
    const realNow = Date.now; window.__vt = 0; Date.now = () => base + Math.round(window.__vt);
    let s = 0x2545F491; Math.random = () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s / 4294967296; };
    localStorage.setItem('gotchipod-v1-cmp', JSON.stringify(st));
    void realNow;
    window.requestAnimationFrame = () => 0;
  }, {
    base,
    st: {
      v: 1, settings: { sound: false, clockOffset: 0, lifespan: '3w', brightness: 5, lang: setup.lang },
      coins: setup.coins, owned: null, equip: {}, lineage: [], gen: 1, lastSim: base, warpOffset: 0, pending: null,
      pet: {
        id: 'cmp', species: sp, coat: COATS[sp][setup.coat], name: setup.name, bornAt: base - (setup.age - 1) * DAY - 3600000,
        stage: setup.stage, needs, bond: 50, sick: false, messes: 0, nextMess: base + 10 * 3600000, asleep: false, sleepKind: null,
        napUntil: 0, wokenUntil: 0, lastCheckKey: null, perfectDays: 2, strokeWin: { start: base, got: 0 }, grew: false, retireReady: false, gen: 1,
      },
    },
  });
  await page.goto(`http://127.0.0.1:${server.address().port}/?screen=1&display=device&slot=cmp&battery=${setup.battery}`);
  await page.waitForFunction(() => window.tama && window.tama.step);
  await page.evaluate(() => {
    const one = tama.step;
    tama.step = async (sec = 1, dt = 1 / 30) => { for (let i = 0; i < Math.round(sec / dt); i++) { window.__vt += dt * 1000; await one(dt, dt); } };
  });
  await page.evaluate(async ({ theme }) => {
    const d = await import('/src/data.js');
    if (!tama.G.s.owned) tama.G.s.owned = Object.fromEntries(d.DEFAULT_OWNED.map((id) => [id, true]));
    tama.G.s.owned[theme] = true; tama.G.s.equip.hud = theme;
    tama.ui.stack[0].wanderT = 1e9;
    tama.ui.stack[0].hintT = 6 + 4.6;
  }, { theme: THEMES[setup.theme] });
  await page.evaluate(() => tama.step(4.6));
  const KEYS = { center: 'center', menu: 'menu', play: 'play', prev: 'prev', next: 'next', c: 'center', m: 'menu' };
  const shots = {};
  for (const s of steps) {
    if (s.startsWith('sim:')) continue;
    if (s.startsWith('proto:')) { await page.evaluate(`(async () => { const G = tama.G; ${s.slice(6)} })()`); continue; }
    const [k, a] = s.split(/\s+/);
    if (k === 'wait') await page.evaluate((ms) => tama.step(ms / 1000), +a);
    else if (k === 'press') await page.evaluate((b) => tama.press(b), KEYS[a.toLowerCase()] || a);
    else if (k === 'wheel') await page.evaluate((n) => tama.turn(n), +a);
    else if (k === 'shot') {
      shots[a] = await page.evaluate(async () => {
        await tama.step(1 / 30);
        const c = document.createElement('canvas'); c.width = 320; c.height = 240;
        const g = c.getContext('2d');
        g.drawImage(document.getElementById('gl'), 0, 0, 320, 240);
        g.drawImage(document.getElementById('ui'), 0, 0, 320, 240);
        return Array.from(g.getImageData(0, 0, 320, 240).data);
      });
    } else console.error('proto: unknown step', s);
  }
  await browser.close(); server.close();
  return shots;
}

function crc32(buf) { let c, crc = 0xffffffff; for (let n = 0; n < buf.length; n++) { c = (crc ^ buf[n]) & 0xff; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crc = (crc >>> 8) ^ c; } return (crc ^ 0xffffffff) >>> 0; }
function png(w, h, rgb) {
  const raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w * 3 + 1)] = 0; rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3); }
  const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc32(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}

const simDir = runSim();
const proto = await runProto();
const S = 2, GAP = 8, OW = 320 * S * 2 + GAP, OH = 240 * S;
for (const name of Object.keys(proto)) {
  const out = Buffer.alloc(OW * OH * 3, 0x30);
  const pr = proto[name];
  const f = path.join(simDir, name + '.ppm');
  const sm = fs.existsSync(f) ? readPPM(f).rgb : null;
  for (let y = 0; y < OH; y++) for (let x = 0; x < 320 * S; x++) {
    const sx = (x / S) | 0, sy = (y / S) | 0, si = sy * 320 + sx;
    const o1 = (y * OW + x) * 3;
    out[o1] = pr[si * 4]; out[o1 + 1] = pr[si * 4 + 1]; out[o1 + 2] = pr[si * 4 + 2];
    if (sm) { const o2 = (y * OW + x + 320 * S + GAP) * 3; out[o2] = sm[si * 3]; out[o2 + 1] = sm[si * 3 + 1]; out[o2 + 2] = sm[si * 3 + 2]; }
  }
  fs.writeFileSync(path.join(outDir, name + '.png'), png(OW, OH, out));
  const p1 = Buffer.alloc(320 * 240 * 3); for (let j = 0; j < 320 * 240; j++) { p1[j * 3] = pr[j * 4]; p1[j * 3 + 1] = pr[j * 4 + 1]; p1[j * 3 + 2] = pr[j * 4 + 2]; }
  fs.writeFileSync(path.join(outDir, name + '.proto.png'), png(320, 240, p1));
  if (sm) fs.writeFileSync(path.join(outDir, name + '.sim.png'), png(320, 240, Buffer.from(sm)));
}
console.log(`${Object.keys(proto).length} shots in ${outDir} (sim frames in ${simDir})`);
