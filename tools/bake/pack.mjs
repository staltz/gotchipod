import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import zlib from 'node:zlib';
import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { fileURLToPath } from 'node:url';

const run = promisify(execFile);
const HERE = path.dirname(fileURLToPath(import.meta.url));
const cid = (s) => s.replace(/[^A-Za-z0-9]/g, '_').toUpperCase();

const LZMA_TRY = process.env.TAMA_LZMA ? [process.env.TAMA_LZMA.split(',').map(Number)] : [[1, 1, 1], [2, 1, 1], [3, 0, 0]];

const inflight = new Map();
async function lzma(buf, cacheDir) {
  fs.mkdirSync(cacheDir, { recursive: true });
  const key = crypto.createHash('sha1').update(buf).digest('hex');
  const tries = await Promise.all(LZMA_TRY.map(async ([lc, lp, pb]) => {
    const cf = path.join(cacheDir, `${key}.${lc}${lp}${pb}`);
    if (!fs.existsSync(cf)) {
      if (!inflight.has(cf)) inflight.set(cf, (async () => {
        const inf = cf + '.in';
        fs.writeFileSync(inf, buf);
        await run('python3', ['-I', path.join(HERE, 'lzma_enc.py'), inf, cf + '.tmp', lc, lp, pb]);
        fs.renameSync(cf + '.tmp', cf);
        fs.unlinkSync(inf);
      })());
      await inflight.get(cf);
    }
    return { z: fs.readFileSync(cf), lc, lp, pb };
  }));
  return tries.reduce((a, b) => (b.z.length < a.z.length ? b : a));
}

export async function pack(bakeDir, outDir) {
  const meta = JSON.parse(fs.readFileSync(path.join(bakeDir, 'manifest.json'), 'utf8'));
  const { manifest, poses, foods, tints, petMeta, extra, coats } = meta;
  const species = [...new Set(petMeta.map((p) => p.sp))];
  const stages = ['baby', 'young', 'adult'];
  const perPet = poses.length + foods.length;

  const groups = [{ name: 'common', assets: [] }];
  for (const m of manifest) {
    let g = groups.find((q) => q.name === m.group);
    if (!g) groups.push(g = { name: m.group, assets: [] });
    g.assets.push(m);
  }
  const kinds = [];
  for (const g of groups) {
    g.kind = g.name === 'common' ? 'common' : g.name.split(':')[0];
    if (!kinds.includes(g.kind)) kinds.push(g.kind);
    const parts = [];
    let off = 0;
    g.offs = [];
    for (const a of g.assets) {
      const raw = fs.readFileSync(path.join(bakeDir, 'raw', a.name + '.bin'));
      g.offs.push(off);
      const n = (raw.length + 3) & ~3;
      parts.push(raw, Buffer.alloc(n - raw.length));
      off += n;
    }
    g.raw = Buffer.concat(parts);
  }
  const extKinds = new Set(Object.keys(meta).filter((k) => k.startsWith('external_') && k !== 'external_extra_coats' && meta[k]).map((k) => k.slice(9)));
  if (process.env.TAMA_EXTERNAL !== undefined) {
    extKinds.clear();
    for (const k of process.env.TAMA_EXTERNAL.split(',')) if (k && k !== 'none') extKinds.add(k);
  }
  for (const k of extKinds) if (!kinds.includes(k)) throw new Error(`external kind '${k}' has no groups`);
  if (extKinds.has('common') || extKinds.has('pet')) throw new Error("'common' and 'pet' groups must stay in the image");
  const extPrefix = process.env.TAMA_EXTERNAL !== undefined ? [] : [].concat(meta.externalprefix || []);
  const extraCoat = (g) => process.env.TAMA_EXTERNAL === undefined && meta.external_extra_coats && (g.kind === 'pet' || g.kind === 'pwalk') &&
    meta.coats[g.name.split(':')[1]] && g.name.split(':')[2] !== meta.coats[g.name.split(':')[1]][0];
  for (const g of groups) g.external = extKinds.has(g.kind) || extPrefix.some((p) => g.name.startsWith(p)) || extraCoat(g);
  const common = groups[0];
  if (!common.assets.length) throw new Error('no common assets');
  const dupe = new Set();
  for (const g of groups) { const id = cid(g.name); if (dupe.has(id)) throw new Error('group id clash: ' + g.name); dupe.add(id); }

  const cacheDir = path.join(bakeDir, '..', 'lzcache');
  const t0 = Date.now();
  const queue = [...groups];
  await Promise.all(Array.from({ length: 4 }, async () => {
    for (let g; (g = queue.shift());) Object.assign(g, await lzma(g.raw, cacheDir));
  }));

  const crc32 = (b) => zlib.crc32(b) >>> 0;
  for (const g of groups) g.crc = crc32(g.z);
  const h = crypto.createHash('sha1');
  for (const g of groups) h.update(`${g.name}|${g.raw.length}|${g.z.length}|${g.crc}|${g.external ? 1 : 0}\n`);
  h.update(`${groups.reduce((s2, g) => s2 + g.assets.length, 0)}`);
  const buildId = h.digest().readUInt32LE(0);

  const nAssets = groups.reduce((s, g) => s + g.assets.length, 0);
  const headLen = 16 + groups.length * 32 + nAssets * 4;
  const head = Buffer.alloc(headLen);
  head.write('TAM3', 0, 'latin1'); head.writeUInt32LE(groups.length, 4); head.writeUInt32LE(nAssets, 8); head.writeUInt32LE(buildId, 12);
  const ext = groups.filter((g) => g.external);
  const ART_ALIGN = 2048;
  const artAlign = (n) => Math.ceil(n / ART_ALIGN) * ART_ALIGN;
  const artHeadLen = 32 + ext.length * 16;
  let off = headLen, artOff = artAlign(artHeadLen), first = 0, w = 16 + groups.length * 32;
  groups.forEach((g, i) => {
    const o = 16 + i * 32;
    if (g.external) { g.stream = artOff; artOff = artAlign(artOff + g.z.length); } else { g.stream = off; off += g.z.length; }
    [g.stream, g.z.length, g.raw.length, first, g.assets.length, g.lc | (g.lp << 4) | (g.pb << 8), g.external ? 1 : 0, g.crc].forEach((v, k) => head.writeUInt32LE(v, o + k * 4));
    g.first = first;
    first += g.assets.length;
    g.offs.forEach((a) => { head.writeUInt32LE(a, w); w += 4; });
  });
  fs.mkdirSync(outDir, { recursive: true });
  fs.writeFileSync(path.join(outDir, 'assets.bin'), Buffer.concat([head, ...groups.filter((g) => !g.external).map((g) => g.z)]));
  const artFile = path.join(outDir, 'tamaart.bin');
  if (ext.length) {
    const ah = Buffer.alloc(artHeadLen);
    ah.write('TAMART1\0', 0, 'latin1'); ah.writeUInt32LE(1, 8); ah.writeUInt32LE(buildId, 12);
    ah.writeUInt32LE(ext.length, 16); ah.writeUInt32LE(artOff, 20);
    ext.forEach((g, i) => [groups.indexOf(g), g.stream, g.z.length, g.crc].forEach((v, k) => ah.writeUInt32LE(v, 32 + i * 16 + k * 4)));
    ah.writeUInt32LE(crc32(Buffer.concat([ah.subarray(0, 24), ah.subarray(32)])), 24);
    const parts = [ah, Buffer.alloc(artAlign(artHeadLen) - artHeadLen)];
    for (const g of ext) parts.push(g.z, Buffer.alloc(artAlign(g.z.length) - g.z.length));
    fs.writeFileSync(artFile, Buffer.concat(parts));
  } else fs.rmSync(artFile, { force: true });

  const coatList = (sp) => coats[sp];
  const maxCoats = Math.max(...species.map((s) => coatList(s).length));
  const petGroups = groups.filter((g) => g.kind === 'pet');
  if (petGroups.length !== species.reduce((s, sp) => s + coatList(sp).length * stages.length, 0)) throw new Error('pet groups incomplete');
  for (const g of petGroups) if (g.assets.length !== perPet) throw new Error('pet group incomplete: ' + g.name);

  const rawTotal = groups.reduce((s, g) => s + g.raw.length, 0);
  const L = [];
  L.push('#ifndef TAMA_ASSETS_GEN_H', '#define TAMA_ASSETS_GEN_H', '');
  L.push(`#define ASSET_COUNT ${nAssets}`);
  L.push(`#define ASSET_COMMON_COUNT ${common.assets.length}`);
  L.push(`#define ASSET_RAW_TOTAL ${rawTotal}`);
  L.push(`#define ASSET_BUILD_ID 0x${buildId.toString(16).padStart(8, '0')}u`);
  L.push(`#define GROUP_EXTERNAL_COUNT ${ext.length}`, '');
  L.push('enum {');
  common.assets.forEach((m, i) => L.push(`    A_${cid(m.name)} = ${i},`));
  L.push('};', '');
  L.push(`#define GROUP_COUNT ${groups.length}`, 'enum {');
  groups.forEach((g, i) => L.push(`    G_${cid(g.name)} = ${i},`));
  L.push('};', 'enum {');
  kinds.forEach((k, i) => L.push(`    GK_${cid(k)} = ${i},`));
  L.push('    GK_COUNT', '};');
  L.push('static const struct { unsigned char kind; unsigned char external; unsigned short count; unsigned int raw; } group_info[GROUP_COUNT] = {');
  groups.forEach((g) => L.push(`    { GK_${cid(g.kind)}, ${g.external ? 1 : 0}, ${g.assets.length}, ${g.raw.length} },`));
  L.push('};');
  L.push('static const unsigned int group_kind_max_raw[GK_COUNT] = {');
  kinds.forEach((k) => L.push(`    ${Math.max(...groups.filter((g) => g.kind === k).map((g) => g.raw.length))},`));
  L.push('};');
  const slots = Object.keys(meta).filter((k) => k.startsWith('slot_'));
  if (!slots.includes('slot_PET')) slots.unshift('slot_PET');
  L.push('enum {');
  slots.forEach((k, i) => L.push(`    ASLOT_${cid(k.slice(5))} = ${i},`));
  L.push('    ASLOT_COUNT', '};');
  L.push('static const unsigned char slot_kind[ASLOT_COUNT] = {');
  slots.forEach((k) => {
    const kind = meta[k] || 'pet';
    if (!kinds.includes(kind)) throw new Error(`${k}: no group of kind '${kind}'`);
    L.push(`    GK_${cid(kind)},`);
  });
  L.push('};', '');
  L.push(`#define PET_SPECIES ${species.length}`);
  L.push(`#define PET_STAGES 3`);
  L.push(`#define PET_MAX_COATS ${maxCoats}`);
  L.push(`#define PET_FRAMES ${perPet}`);
  L.push('enum {');
  poses.forEach((p, i) => L.push(`    P_${cid(p)} = ${i},`));
  foods.forEach((f, i) => L.push(`    P_${cid(f)} = ${poses.length + i},`));
  L.push('};');
  L.push('enum {');
  species.forEach((s, i) => L.push(`    SP_${cid(s)} = ${i},`));
  L.push('};');
  L.push('enum {');
  for (const s of species) coatList(s).forEach((c, i) => L.push(`    COAT_${cid(s)}_${cid(c)} = ${i},`));
  L.push('};');
  L.push('static const unsigned char pet_coat_count[PET_SPECIES] = { ' + species.map((s) => coatList(s).length).join(', ') + ' };');
  L.push('static const unsigned short pet_group[PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {');
  for (const s of species) {
    const rows = [];
    for (let c = 0; c < maxCoats; c++) {
      const coat = coatList(s)[c] ?? coatList(s)[0];
      rows.push('{ ' + stages.map((st) => 'G_' + cid(`pet:${s}:${coat}:${st}`)).join(', ') + ' }');
    }
    L.push(`    { ${rows.join(', ')} },`);
  }
  L.push('};', '');
  L.push('static const short pet_anchor[PET_SPECIES * PET_STAGES][6] = {');
  for (const s of species) for (const st of stages) {
    const p = petMeta.find((q) => q.sp === s && q.st === st);
    L.push(`    { ${p.head.join(', ')}, ${p.body.join(', ')}, ${p.shead.join(', ')} },`);
  }
  L.push('};', '');
  L.push('enum { PLATE_DAY, PLATE_MORNING, PLATE_DUSK, PLATE_NIGHT, PLATE_SLEEP, PLATE_COUNT };');
  L.push('static const unsigned short plate_tint[PLATE_COUNT][3] = {');
  for (const n of ['day', 'morning', 'dusk', 'night', 'sleep']) L.push(`    { ${tints[n].join(', ')} },`);
  L.push('};', '');
  L.push('static const unsigned int font_extra_cp[] = { ' + extra.map((e) => '0x' + e.codePointAt(0).toString(16)).join(', ') + ' };');
  L.push(`#define FONT_EXTRA_COUNT ${extra.length}`);
  for (const k of Object.keys(meta).filter((q) => q.startsWith('cgen_'))) {
    L.push('', ...[].concat(meta[k]));
  }
  L.push('', '#endif', '');
  fs.writeFileSync(path.join(outDir, 'assets_gen.h'), L.join('\n'));

  fs.writeFileSync(path.join(bakeDir, 'groups.txt'), groups.map((g) => `${g.name}\t${g.raw.length}\t${g.z.length}\t${g.lc}${g.lp}${g.pb}\t${g.external ? 'ext' : 'int'}`).join('\n') + '\n');
  const total = head.length + groups.filter((g) => !g.external).reduce((s, g) => s + g.z.length, 0);
  const pk = petGroups.reduce((s, g) => s + g.z.length, 0);
  console.log(`packed ${nAssets} assets in ${groups.length} groups: ${(rawTotal / 1e6).toFixed(2)} MB raw -> ${(total / 1e6).toFixed(2)} MB `
    + `(common ${(common.z.length / 1e3).toFixed(0)} KB, pets ${(pk / 1e3).toFixed(0)} KB, header ${(head.length / 1e3).toFixed(1)} KB)`
    + (ext.length ? `, plus ${ext.length} external groups in tamaart.bin: ${(artOff / 1e6).toFixed(2)} MB` : '') + ` in ${((Date.now() - t0) / 1e3).toFixed(1)} s`);
}
