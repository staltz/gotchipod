import { writeFileSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const D = await import(join(root, 'prototype/src/data.js'));
const OUT = join(root, 'payload/os/items_gen.h');

const up = (s) => s.toUpperCase().replace(/[^A-Z0-9]/g, '_');
const hex = (c) => (c == null ? '-1' : '0x' + c.slice(1).toUpperCase());
const str = (s) => JSON.stringify(s);
const alphaPm = (rgba) => Math.round(parseFloat(rgba.match(/,\s*([\d.]+)\)$/)[1]) * 1000);
const rgbOf = (rgba) => { const m = rgba.match(/rgba\((\d+),\s*(\d+),\s*(\d+)/); return '0x' + [1, 2, 3].map((i) => (+m[i]).toString(16).padStart(2, '0')).join('').toUpperCase(); };

const slots = Object.keys(D.SLOT_LABEL);
const cats = D.CATS.map((c) => c.id);
const pats = ['none', ...new Set([...D.ITEMS.map((i) => i.pat).filter(Boolean)])];
const hudPats = [...new Set(Object.values(D.HUD_THEMES).map((t) => t.pat))];
const hudIds = D.ITEMS.filter((i) => i.slot === 'hud').map((i) => i.id);
if (JSON.stringify(hudIds) !== JSON.stringify(Object.keys(D.HUD_THEMES))) throw new Error('HUD theme order differs from hud items');
const itemIdx = (id) => (id == null ? -1 : D.ITEMS.findIndex((i) => i.id === id));
const spIds = D.SPECIES_IDS;

let o = '#ifndef TAMA_ITEMS_GEN_H\n#define TAMA_ITEMS_GEN_H\n\n';
const en = (list, extra) => { o += `enum {\n${list.map((n, i) => `    ${n}${i === 0 ? ' = 0' : ''},`).join('\n')}\n    ${extra}\n};\n`; };
en(cats.map((c) => 'CAT_' + up(c)), 'CAT_COUNT');
en(slots.map((s) => 'SLOT_' + up(s)), 'SLOT_COUNT');
en(D.ITEMS.map((i) => 'IT_' + up(i.id)), 'IT_COUNT');
en(pats.map((p) => 'PAT_' + up(p)), 'PAT_COUNT');
en(hudPats.map((p) => 'HUDPAT_' + up(p)), 'HUDPAT_COUNT');
o += `#define SP_COUNT ${spIds.length}\n`;
o += `\n#define DATA_GOOD ${D.GOOD}\n#define DATA_PAYOUT ${D.PAYOUT}\n#define DATA_BED_HOUR ${D.BED_HOUR}\n#define DATA_WAKE_HOUR ${D.WAKE_HOUR}\n#define DATA_TUCK_HOUR ${D.TUCK_HOUR}\n`;
o += `#define HUD_FIRST IT_${up(hudIds[0])}\n#define HUD_COUNT ${hudIds.length}\n`;
o += `#define MAX_COATS ${Math.max(...spIds.map((s) => D.SPECIES[s].coats.length))}\n#define MAX_NAMES ${Math.max(...spIds.map((s) => D.SPECIES[s].names.length))}\n`;
o += `#define OPTIONAL_SLOT_MASK (${D.OPTIONAL_SLOTS.map((s) => `(1u << SLOT_${up(s)})`).join(' | ')})\n`;

o += '\n#endif\n\n#ifdef ITEMS_TABLES\n';
o += `const char *const CAT_ID[CAT_COUNT] = { ${cats.map(str).join(', ')} };\n`;
o += `const char *const CAT_LABEL[CAT_COUNT] = { ${D.CATS.map((c) => str(c.label)).join(', ')} };\n`;
o += `const char *const CAT_ICON[CAT_COUNT] = { ${D.CATS.map((c) => str(c.icon)).join(', ')} };\n`;
o += `const char *const SLOT_ID[SLOT_COUNT] = { ${slots.map(str).join(', ')} };\n`;
o += `const char *const SLOT_LABEL[SLOT_COUNT] = { ${slots.map((s) => str(D.SLOT_LABEL[s])).join(', ')} };\n`;
o += 'const item_t ITEMS[IT_COUNT] = {\n';
for (const i of D.ITEMS) o += `    { ${str(i.id)}, ${str(i.name)}, CAT_${up(i.cat)}, SLOT_${up(i.slot)}, ${i.price}, ${hex(i.sw)}, ${hex(i.c)}, ${hex(i.c2)}, PAT_${up(i.pat || 'none')} },\n`;
o += '};\n';
o += `const s8 DEFAULT_EQUIP[SLOT_COUNT] = { ${slots.map((s) => itemIdx(D.DEFAULT_EQUIP[s])).join(', ')} };\n`;
o += `const u8 DEFAULT_OWNED[] = { ${D.DEFAULT_OWNED.map(itemIdx).join(', ')} };\n`;
o += 'const hud_theme_t HUD_THEMES[HUD_COUNT] = {\n';
for (const id of hudIds) {
  const t = D.HUD_THEMES[id];
  o += `    { ${['panel', 'edge', 'ink', 'soft', 'accent', 'accentInk', 'accent2', 'track', 'patA', 'patB'].map((k) => hex(t[k])).join(', ')}, HUDPAT_${up(t.pat)}, ${rgbOf(t.shade)}, ${alphaPm(t.shade)} },\n`;
}
o += '};\n';
o += 'const species_t SPECIES[SP_COUNT] = {\n';
for (const id of spIds) {
  const s = D.SPECIES[id], pad = (a, n) => [...a, ...Array(n - a.length).fill('')];
  o += `    { ${str(id)}, ${str(s.name)}, ${str(s.baby)}, ${hex(s.bg)}, ${s.coats.length}, { ${pad(s.coats, 3).map(str).join(', ')} }, ${s.names.length}, { ${pad(s.names, 5).map(str).join(', ')} } },\n`;
}
o += '};\n';
o += `const char *const SPECIES_NAME[SP_COUNT] = { ${spIds.map((id) => str(D.SPECIES[id].name)).join(', ')} };\nconst char *const SPECIES_BABY[SP_COUNT] = { ${spIds.map((id) => str(D.SPECIES[id].baby)).join(', ')} };\n`;
o += `const char *const NEED_LABEL[${D.NEEDS.length}] = { ${D.NEEDS.map((k) => str(D.NEED_INFO[k].label)).join(', ')} };\n`;
o += `const char *const NEED_ICON[${D.NEEDS.length}] = { ${D.NEEDS.map((k) => str(D.NEED_INFO[k].icon)).join(', ')} };\n`;
o += `const u32 NEED_COLOR[${D.NEEDS.length}] = { ${D.NEEDS.map((k) => hex(D.NEED_INFO[k].color)).join(', ')} };\n`;
o += `const char *const STAGE_LABEL[3] = { ${D.STAGE_LABEL.map(str).join(', ')} };\n`;
o += `const lifespan_t LIFESPANS[4] = { ${D.LIFESPANS.map((l) => `{ ${str(l.label)}, ${l.days}, ${l.manual ? 1 : 0}, ${str(l.id)} }`).join(', ')} };\n`;
o += '#endif\n';

if (process.argv.includes('--check')) {
  let cur = '';
  try { cur = readFileSync(OUT, 'utf8'); } catch (e) {}
  if (cur !== o) { console.error('items_gen.h is out of date: run node tools/gen_items.mjs'); process.exit(1); }
  console.log('items_gen.h matches data.js');
} else { writeFileSync(OUT, o); console.log('wrote ' + OUT); }
