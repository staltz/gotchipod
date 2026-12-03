#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { C_ONLY } from './i18n_extra.mjs';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const SRC = path.join(ROOT, 'prototype/src/i18n.js');
const DST = path.join(ROOT, 'payload/os/i18n_gen.h');

function protoTable() {
  const text = fs.readFileSync(SRC, 'utf8');
  const a = text.indexOf('const FI = {');
  if (a < 0) throw new Error('no FI table in ' + SRC);
  const b = text.indexOf('\n};', a);
  return new Function('return ' + text.slice(a + 'const FI = '.length, b + 2))();
}

const cstr = (s) => '"' + s.replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\n/g, '\\n') + '"';

export function generate() {
  const proto = protoTable();
  const rows = new Map();
  for (const [k, v] of Object.entries(proto)) rows.set(k, { fi: v, from: 'prototype' });
  for (const [k, v] of Object.entries(C_ONLY)) {
    if (rows.has(k)) throw new Error(`i18n_extra.mjs repeats a prototype key: ${k}`);
    rows.set(k, { fi: v, from: 'device only' });
  }
  const keys = [...rows.keys()].sort((a, b) => Buffer.compare(Buffer.from(a), Buffer.from(b)));
  const L = [];
  L.push('#ifndef TAMA_I18N_GEN_H', '#define TAMA_I18N_GEN_H', '');
  L.push(`#define I18N_COUNT ${keys.length}`);
  L.push('static const struct { const char *en, *fi; } i18n_tab[I18N_COUNT] = {');
  for (const k of keys) L.push(`    { ${cstr(k)}, ${cstr(rows.get(k).fi)} },`);
  L.push('};', '', '#endif', '');
  return L.join('\n');
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const out = generate();
  if (process.argv.includes('--check')) {
    const cur = fs.existsSync(DST) ? fs.readFileSync(DST, 'utf8') : '';
    if (cur !== out) { console.error('i18n_gen.h is out of date: run node tools/bake/gen_i18n.mjs'); process.exit(1); }
  } else {
    fs.writeFileSync(DST, out);
    console.log('wrote', path.relative(ROOT, DST));
  }
}
