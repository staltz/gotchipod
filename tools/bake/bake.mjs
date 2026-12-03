#!/usr/bin/env node
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { fileURLToPath } from 'node:url';
import { pack } from './pack.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const PROTO = path.join(ROOT, 'prototype');
const OUT = path.join(ROOT, 'build/bake');
const args = process.argv.slice(2);
const only = args.includes('--only') ? args[args.indexOf('--only') + 1] : null;
const fam = args.includes('--fam') ? args[args.indexOf('--fam') + 1] : null;
const extra = args.filter((a) => /^--q:/.test(a)).map((a) => a.slice(4)).join('&');

const TYPES = { '.js': 'text/javascript', '.html': 'text/html', '.json': 'application/json', '.css': 'text/css', '.png': 'image/png' };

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

async function bake() {
  fs.rmSync(OUT, { recursive: true, force: true });
  fs.mkdirSync(path.join(OUT, 'raw'), { recursive: true });
  fs.mkdirSync(path.join(OUT, 'preview'), { recursive: true });

  const server = http.createServer((req, res) => {
    const url = decodeURIComponent(req.url.split('?')[0]);
    if (req.method === 'POST' && url.startsWith('/out/')) {
      const dst = path.join(OUT, url.slice(5));
      if (!dst.startsWith(OUT)) { res.writeHead(400); res.end(); return; }
      const chunks = [];
      req.on('data', (c) => chunks.push(c));
      req.on('end', () => { fs.writeFileSync(dst, Buffer.concat(chunks)); res.writeHead(200); res.end('ok'); });
      return;
    }
    const file = url.startsWith('/bake/') ? path.join(HERE, url.slice(6)) : path.join(PROTO, url);
    if (!file.startsWith(HERE) && !file.startsWith(PROTO)) { res.writeHead(404); res.end(); return; }
    fs.readFile(file, (err, data) => {
      if (err) { res.writeHead(404); res.end(); return; }
      res.writeHead(200, { 'Content-Type': TYPES[path.extname(file)] || 'application/octet-stream', 'Cache-Control': 'no-store' });
      res.end(data);
    });
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  const port = server.address().port;

  const { chromium } = await import('playwright-core');
  const browser = await chromium.launch({ executablePath: findChrome(), args: ['--use-angle=metal', '--ignore-gpu-blocklist', '--enable-gpu'] });
  const page = await browser.newPage();
  let done, fail;
  const finished = new Promise((r, j) => { done = r; fail = j; });
  page.on('console', (m) => {
    const t = m.text();
    console.log('  [page]', t);
    if (t.startsWith('BAKE DONE')) done();
    if (t.startsWith('BAKE ERROR')) fail(new Error(t));
  });
  page.on('pageerror', (e) => fail(e));
  const q = [only ? 'only=' + only : '', fam ? 'fam=' + fam : '', extra, process.env.TAMA_PETCFG ? 'petcfg=' + encodeURIComponent(process.env.TAMA_PETCFG) : '', process.env.BAKE_QUERY || ''].filter(Boolean).join('&');
  await page.goto(`http://127.0.0.1:${port}/bake/bake.html${q ? '?' + q : ''}`);
  await finished;
  await browser.close();
  server.close();
}

if (!args.includes('--pack')) await bake();
if (!only && !fam) await pack(OUT, path.join(ROOT, 'payload/os'));
