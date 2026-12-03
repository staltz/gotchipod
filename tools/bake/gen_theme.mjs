#!/usr/bin/env node
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '../..');
const { HUD_THEMES } = await import(pathToFileURL(path.join(ROOT, 'prototype/src/data.js')).href);

const hex = (s) => { if (!/^#[0-9a-fA-F]{6}$/.test(s)) throw new Error('bad colour ' + s); return '0x' + s.slice(1).toUpperCase(); };
const PATS = ['dots', 'stripes', 'checks', 'stars', 'petals'];
const rgbOf = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
const darken = (h, f) => '#' + rgbOf(h).map((v) => Math.round(v * f).toString(16).padStart(2, '0')).join('');
const lum = (h) => { const [r, g, b] = rgbOf(h).map((v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); }); return 0.2126 * r + 0.7152 * g + 0.0722 * b; };
const inkOn = (bg) => (lum(bg) > 0.4 ? { color: darken(bg, 0.28) } : { color: '#FFFFFF', stroke: darken(bg, 0.5) });
const INK_FILLS = ['#4CC97B', '#2FAE5F', '#E0566B', '#F2667A', '#FF6B9A'];
const L = [];
L.push('#ifndef TAMA_THEME_GEN_H', '#define TAMA_THEME_GEN_H', '');
const ids = Object.keys(HUD_THEMES);
L.push(`#define THEME_COUNT ${ids.length}`);
L.push('static const theme_t th_table[THEME_COUNT] = {');
for (const id of ids) {
  const t = HUD_THEMES[id];
  const m = /^rgba\((\d+),\s*(\d+),\s*(\d+),\s*([\d.]+)\)$/.exec(t.shade);
  if (!m) throw new Error('bad shade ' + t.shade);
  const shade = '0x' + [m[1], m[2], m[3]].map((v) => (+v).toString(16).padStart(2, '0')).join('').toUpperCase();
  const alpha = Math.round(parseFloat(m[4]) * 256);
  const pat = PATS.indexOf(t.pat);
  if (pat < 0) throw new Error('unknown pattern ' + t.pat);
  L.push('    {');
  L.push(`        RGB(${hex(t.panel)}), RGB(${hex(t.edge)}), RGB(${hex(t.ink)}), RGB(${hex(t.soft)}),`);
  L.push(`        RGB(${hex(t.accent)}), RGB(${hex(t.accentInk)}), RGB(${hex(t.accent2)}), RGB(${hex(t.track)}),`);
  L.push(`        RGB(${hex(t.patA)}), RGB(${hex(t.patB)}), TP_${t.pat.toUpperCase()}, RGB(${shade}), ${alpha},`);
  const dark = lum(t.panel) < 0.2;
  L.push(`        RGB(${hex(darken(t.accent, 0.5))}), RGB(${hex(darken(t.accent2, 0.5))}), RGB(${hex(dark ? t.accent : darken(t.accent, 0.62))}),`);
  L.push('    },');
}
L.push('};', '');
const fills = [...new Set([...ids.flatMap((id) => [HUD_THEMES[id].accent, HUD_THEMES[id].accent2]), ...INK_FILLS].map((h) => h.toUpperCase()))];
L.push(`#define INK_ON_COUNT ${fills.length}`);
L.push('static const struct { u16 bg, ink, outline, has_outline; } ink_on_tab[INK_ON_COUNT] = {');
for (const f of fills) { const k = inkOn(f); L.push(`    { RGB(${hex(f)}), RGB(${hex(k.color)}), ${k.stroke ? `RGB(${hex(k.stroke)}), 1` : '0, 0'} },`); }
L.push('};', '');
L.push('static const char *const th_names[THEME_COUNT] = { ' + ids.map((i) => `"${i.replace(/^hud_/, '')}"`).join(', ') + ' };', '');
L.push('#endif', '');
const dst = path.join(ROOT, 'payload/os/theme_gen.h');
fs.writeFileSync(dst, L.join('\n'));
console.log('wrote', path.relative(ROOT, dst));
