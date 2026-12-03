import fs from 'node:fs'; import os from 'node:os'; import path from 'node:path';
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../../..');
const require = createRequire(path.join(ROOT, 'tools/bake/'));
const { chromium } = require('playwright-core');
const OUT = path.resolve(process.argv[2] || 'gfxout');
const scenes = process.argv.slice(3).length ? process.argv.slice(3) : fs.readdirSync(HERE).filter((f) => f.endsWith('.txt')).map((f) => f.replace('.txt', ''));
fs.mkdirSync(OUT, { recursive: true });

function findChrome() {
  const cache = path.join(os.homedir(), 'Library/Caches/ms-playwright');
  const dirs = fs.readdirSync(cache).filter((d) => /^chromium-\d+$/.test(d)).sort().reverse();
  for (const d of dirs) for (const rel of ['chrome-mac-arm64/Google Chrome for Testing.app/Contents/MacOS/Google Chrome for Testing', 'chrome-mac/Chromium.app/Contents/MacOS/Chromium']) { const p = path.join(cache, d, rel); if (fs.existsSync(p)) return p; }
}

const NAMES = ['heart', 'note', 'star4', 'coin', 'bubble', 'portrait_dog', 'paw_big', 'duo_ring', 'duo_gear'];
let script = NAMES.map((n) => `dumpimg ${n} ${n}.img`).join('\n') + '\n';
for (const s of scenes) { fs.copyFileSync(path.join(HERE, s + '.txt'), path.join(OUT, s + '.txt')); script += `gfxtest ${s}.txt\nshot ${s}_sim.ppm\n`; }
fs.writeFileSync(path.join(OUT, 'run.txt'), script);
execFileSync(path.join(ROOT, 'build/tama_sim'), ['run.txt'], { cwd: OUT, env: { ...process.env, TAMA_ASSETS: path.join(ROOT, 'payload/os/assets.bin') }, stdio: 'inherit' });

const images = {};
for (const n of NAMES) {
  const b = fs.readFileSync(path.join(OUT, n + '.img'));
  const w = b.readUInt16LE(0), h = b.readUInt16LE(2), x = b.readInt16LE(4), y = b.readInt16LE(6), type = b[8], n_ = w * h;
  const im = { w, h, x, y, type };
  if (type === 1) im.rgba = Array.from(b.subarray(10, 10 + n_ * 4));
  else if (type === 4) { im.alpha = Array.from(b.subarray(10, 10 + n_)); im.mix = Array.from(b.subarray(10 + n_, 10 + 2 * n_)); }
  else im.alpha = Array.from(b.subarray(10, 10 + n_));
  images[n] = im;
}

const browser = await chromium.launch({ executablePath: findChrome() });
const page = await browser.newPage({ viewport: { width: 400, height: 300 } });
await page.goto('file://' + path.join(HERE, 'canvas.html'));
const save = (name, dataUrl) => fs.writeFileSync(path.join(OUT, name), Buffer.from(dataUrl.split(',')[1], 'base64'));
for (const s of scenes) {
  const ppm = fs.readFileSync(path.join(OUT, s + '_sim.ppm'));
  const rgb = Array.from(ppm.subarray(ppm.length - 320 * 240 * 3));
  const canvasPng = await page.evaluate(([sc, im]) => window.replay(sc, im), [fs.readFileSync(path.join(HERE, s + '.txt'), 'utf8'), images]);
  const d = await page.evaluate((r) => window.diff(r), rgb);
  save(s + '_canvas.png', canvasPng); save(s + '_sim.png', d.simPng); save(s + '_diff.png', d.diffPng);
  const side = await page.evaluate(([a, b, c]) => new Promise((res) => {
    const load = (u) => new Promise((r) => { const i = new Image(); i.onload = () => r(i); i.src = u; });
    Promise.all([load(a), load(b), load(c)]).then((ims) => {
      const cv = document.createElement('canvas'); cv.width = 320 * 3 * 3 + 20; cv.height = 240 * 3; const g = cv.getContext('2d'); g.imageSmoothingEnabled = false;
      ims.forEach((im, i) => g.drawImage(im, i * (960 + 10), 0, 960, 720)); res(cv.toDataURL('image/png'));
    });
  }), [d.simPng, canvasPng, d.diffPng]);
  save(s + '_side.png', side);
  console.log(`${s}: mean ${d.mean.toFixed(2)}  max ${d.max}  pixels over 40: ${d.big}`);
}
await browser.close();
