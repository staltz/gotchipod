import { icon } from '/src/ui.js';
import { SPECIES } from '/src/data.js';
import { family, out, meta, log, encodeRGBA, grab, isolate, render, renderScene, crop, setEnv, previewPNG, world, TH, ONLY } from './lib.js';
import { Animal, RIM } from '/src/animal.js';
import { WEARABLES, occlude, overlayRaw } from './bake_wear.js';
import * as THREE from 'three';
import { setCamera, clearCamera, project, STAGES } from './bake_pets.js';

function fixedRandom(fn) { const r = Math.random; Math.random = () => 0.5; try { return fn(); } finally { Math.random = r; } }

family('petextras', 75, async () => {
  if (ONLY) return;
  setCamera('dog', 'adult');
  setEnv(12, true, false);
  world.bubbles.visible = true;
  world.bubbleList.forEach((s, i) => { s.visible = i === 0; });
  const b = world.bubbleList[0];
  b.scale.setScalar(0.24); b.position.set(0, 0.3, 0.15);
  const restore = isolate([world.bubbles]);
  const img = render();
  restore();
  const s = crop(img);
  world.bubbleList.forEach((q) => { q.visible = true; });
  world.bubbles.visible = false;
  const bc = project(new THREE.Vector3(0, 0.3, 0.15));
  await out('i_bubble3d', 'common', encodeRGBA(s.img, Math.round(s.x - bc[0]), Math.round(s.y - bc[1])));
  await previewPNG('i_bubble3d', s.img);
  clearCamera();
  setEnv(12, true, false);

  let n = 0;
  const table = [];
  for (const sp of Object.keys(SPECIES)) {
    const rows = [];
    for (const [ci, coat] of SPECIES[sp].coats.entries()) {
      const cols = [];
      for (const st of STAGES) {
        const src = fixedRandom(() => world.portrait({ species: sp, stage: st, coat }));
        const SZ = 80, R = SZ / 2;
        const c = document.createElement('canvas'); c.width = c.height = SZ;
        const g = c.getContext('2d', { willReadFrequently: true });
        g.imageSmoothingEnabled = true; g.imageSmoothingQuality = 'high';
        g.save(); g.beginPath(); g.arc(R, R, R, 0, Math.PI * 2); g.clip();
        g.drawImage(src, 0, 0, SZ, SZ);
        g.restore();
        const id = g.getImageData(0, 0, SZ, SZ).data, nn = SZ * SZ;
        const im = { w: SZ, h: SZ, r: new Float32Array(nn), g: new Float32Array(nn), b: new Float32Array(nn), a: new Float32Array(nn) };
        for (let i = 0; i < nn; i++) { im.r[i] = id[i * 4]; im.g[i] = id[i * 4 + 1]; im.b[i] = id[i * 4 + 2]; im.a[i] = id[i * 4 + 3] / 255; }
        await out(`portrait_${sp}_${coat}_${st}`, 'portrait:all', encodeRGBA(im, -R, -R));
        if (ci === 0 && st === 'adult') await previewPNG(`portrait_${sp}_${coat}_${st}`, im);
        cols.push(n++);
      }
      rows.push(cols);
    }
    table.push(rows);
  }
  const maxC = Math.max(...Object.values(SPECIES).map((q) => q.coats.length));
  const L = ['static const unsigned char portrait_idx[PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {'];
  for (const [si, sp] of Object.keys(SPECIES).entries()) {
    const rows = [];
    for (let c = 0; c < maxC; c++) rows.push('{ ' + (table[si][c] || table[si][0]).join(', ') + ' }');
    L.push(`    { ${rows.join(', ')} },`);
  }
  L.push('};');
  meta('cgen_portrait', L);
  meta('slot_PORTRAIT', 'portrait');
});

const PTV = new URLSearchParams(location.search).get('ptv');
function portraitSetup(sp, st, coat, wear) {
  const a = fixedRandom(() => new Animal(sp, st, coat));
  if (wear) a.setWear(wear);
  a.play('still', { expr: 'smile', tilt: 0.06 });
  for (let i = 0; i < 20; i++) a.update(0.05);
  world.pScene.add(a.group);
  const hy = (a.d.hipY + a.d.neckY + a.d.headCY) * a.d.S;
  world.pCam.position.set(0.35, hy + 0.2, 4.6);
  world.pCam.lookAt(0, hy - 0.02 + (sp === 'bunny' ? 0.16 : 0.05), 0);
  world.pCam.updateMatrixWorld();
  return a;
}
const SIZE240 = 240;
function chain80(img240) {
  const SZ = 80, R = SZ / 2;
  const c0 = document.createElement('canvas'); c0.width = c0.height = SIZE240;
  const g0 = c0.getContext('2d');
  const id0 = g0.createImageData(SIZE240, SIZE240);
  for (let i = 0; i < SIZE240 * SIZE240; i++) { id0.data[i * 4] = img240.r[i]; id0.data[i * 4 + 1] = img240.g[i]; id0.data[i * 4 + 2] = img240.b[i]; id0.data[i * 4 + 3] = Math.round(img240.a[i] * 255); }
  g0.putImageData(id0, 0, 0);
  const c1 = document.createElement('canvas'); c1.width = c1.height = 128;
  c1.getContext('2d').drawImage(c0, 0, 0, SIZE240, SIZE240, 0, 0, 128, 128);
  const c2 = document.createElement('canvas'); c2.width = c2.height = SZ;
  const g2 = c2.getContext('2d', { willReadFrequently: true });
  g2.imageSmoothingEnabled = true; g2.imageSmoothingQuality = 'high';
  g2.save(); g2.beginPath(); g2.arc(R, R, R, 0, Math.PI * 2); g2.clip(); g2.drawImage(c1, 0, 0, SZ, SZ); g2.restore();
  const d = g2.getImageData(0, 0, SZ, SZ).data, nn = SZ * SZ;
  const o = { w: SZ, h: SZ, r: new Float32Array(nn), g: new Float32Array(nn), b: new Float32Array(nn), a: new Float32Array(nn) };
  for (let i = 0; i < nn; i++) { o.r[i] = d[i * 4]; o.g[i] = d[i * 4 + 1]; o.b[i] = d[i * 4 + 2]; o.a[i] = d[i * 4 + 3] / 255; }
  return o;
}
const portraitOverlay = (a) => chain80(overlayRaw(a, () => renderScene(world.pScene, world.pCam, SIZE240)));
family('portwear', 77, async () => {
  if (ONLY) return;
  const SZ = 80, R = SZ / 2;
  const rim = RIM.rimColor.value.clone(); RIM.rimColor.value.set('#FFF4DE');
  const bg = world.pScene.background; world.pScene.background = null;
  let n = 0;
  for (const sp of Object.keys(SPECIES)) for (const st of STAGES) {
    for (const it of WEARABLES) {
      const a = portraitSetup(sp, st, SPECIES[sp].coats[0], { [it.slot]: it.id });
      const un = occlude(a);
      const img = portraitOverlay(a);
      un(); world.pScene.remove(a.group);
      const c = crop(img);
      await out(`pw_${sp}_${st}_${it.id}`, `pwear:${sp}:${st}`, encodeRGBA(c.img, c.x - R, c.y - R));
      n++;
    }
  }
  world.pScene.background = bg; RIM.rimColor.value.copy(rim);
  const L = [`#define PWEAR_ITEMS ${WEARABLES.length}`,
    'static const unsigned short pwear_group[PET_SPECIES][PET_STAGES] = {'];
  for (const sp of Object.keys(SPECIES)) L.push(`    { ${STAGES.map((st) => 'G_' + `pwear:${sp}:${st}`.replace(/[^A-Za-z0-9]/g, '_').toUpperCase()).join(', ')} },`);
  L.push('};');
  meta('cgen_pwear', L);
  meta('slot_PWEAR', 'pwear');
  meta('external_pwear', true);
  log('portwear', n, 'overlays');
  if (PTV) await portraitVerify();
});

async function portraitVerify() {
  const SZ = 80, R = SZ / 2;
  const to80 = (src) => {
    const c = document.createElement('canvas'); c.width = c.height = SZ;
    const g = c.getContext('2d', { willReadFrequently: true });
    g.imageSmoothingEnabled = true; g.imageSmoothingQuality = 'high';
    g.save(); g.beginPath(); g.arc(R, R, R, 0, Math.PI * 2); g.clip(); g.drawImage(src, 0, 0, SZ, SZ); g.restore();
    const id = g.getImageData(0, 0, SZ, SZ).data, nn = SZ * SZ;
    const im = { w: SZ, h: SZ, r: new Float32Array(nn), g: new Float32Array(nn), b: new Float32Array(nn), a: new Float32Array(nn) };
    for (let i = 0; i < nn; i++) { im.r[i] = id[i * 4]; im.g[i] = id[i * 4 + 1]; im.b[i] = id[i * 4 + 2]; im.a[i] = id[i * 4 + 3] / 255; }
    return im;
  };
  const sets = [['out_sailor', 'neck_scarf', 'hat_beanie', 'face_sun'], ['hat_crown'], ['out_denim', 'neck_bandana', 'hat_flower'], ['neck_bell', 'face_round', 'hat_party']];
  const rim = RIM.rimColor.value.clone();
  for (const [sp, st] of [['dog', 'adult'], ['bunny', 'baby'], ['parrot', 'young'], ['squirrel', 'adult']]) {
    const coat = SPECIES[sp].coats[0];
    for (const ids of sets) {
      const items = ids.map((id) => WEARABLES.find((w) => w.id === id)).filter(Boolean);
      const wear = Object.fromEntries(items.map((w) => [w.slot, w.id]));
      world.portraits.clear();
      const truth = to80(fixedRandom(() => world.portrait({ species: sp, stage: st, coat, wear })));
      const base = to80(fixedRandom(() => world.portrait({ species: sp, stage: st, coat })));
      RIM.rimColor.value.set('#FFF4DE');
      const bgp = world.pScene.background; world.pScene.background = null;
      const comp = { w: SZ, h: SZ, r: Float32Array.from(base.r), g: Float32Array.from(base.g), b: Float32Array.from(base.b), a: Float32Array.from(base.a) };
      for (const slot of ['outfit', 'neck', 'face', 'hat']) {
        const w = items.find((q) => q.slot === slot); if (!w) continue;
        const a = portraitSetup(sp, st, coat, { [slot]: w.id }); const un = occlude(a);
        const ov = portraitOverlay(a); un(); world.pScene.remove(a.group);
        for (let i = 0; i < SZ * SZ; i++) {
          const oa = ov.a[i]; if (oa <= 0) continue;
          const da = comp.a[i], ra = oa + da * (1 - oa);
          for (const k of ['r', 'g', 'b']) comp[k][i] = (ov[k][i] * oa + comp[k][i] * da * (1 - oa)) / ra;
          comp.a[i] = ra;
        }
      }
      world.pScene.background = bgp;
      let sum = 0, cnt = 0, mx = 0;
      for (let i = 0; i < SZ * SZ; i++) {
        if (truth.a[i] < 0.5 && comp.a[i] < 0.5) continue;
        const e = Math.max(Math.abs(truth.r[i] - comp.r[i]), Math.abs(truth.g[i] - comp.g[i]), Math.abs(truth.b[i] - comp.b[i]));
        sum += e; cnt++; if (e > mx) mx = e;
      }
      log('PTV', sp, st, ids.join('+'), 'mean', (sum / cnt).toFixed(2), 'max', mx.toFixed(0));
      const W3 = SZ * 3, o = { w: W3, h: SZ, r: new Float32Array(W3 * SZ), g: new Float32Array(W3 * SZ), b: new Float32Array(W3 * SZ), a: new Float32Array(W3 * SZ).fill(1) };
      for (let y = 0; y < SZ; y++) for (let x = 0; x < SZ; x++) for (const [k, arr] of [['r', o.r], ['g', o.g], ['b', o.b]]) {
        const i = y * SZ + x;
        arr[y * W3 + x] = truth[k][i] * truth.a[i] + 214 * (1 - truth.a[i]);
        arr[y * W3 + SZ + x] = comp[k][i] * comp.a[i] + 214 * (1 - comp.a[i]);
        arr[y * W3 + 2 * SZ + x] = Math.min(255, Math.abs(truth[k][i] * truth.a[i] - comp[k][i] * comp.a[i]) * 4);
      }
      await previewPNG(`ptv_${sp}_${st}_${ids.join('+')}`, o);
    }
  }
  RIM.rimColor.value.copy(rim);
}

family('pverify', 78, async () => {
  const a = new Animal('dog', 'adult', 'red');
  const dt = 0.01, T = a.T;
  const ok = (name, got, want, tol = 0.011) => log('PV', name, got.toFixed(3), 'want', want, Math.abs(got - want) <= tol ? 'OK' : 'MISMATCH');
  a.play('run', { face: 0 }); a.vx = -5; a.walkPh = Math.PI / 2 - dt * 31; a.beatT = 5; a.update(dt);
  ok('run leanZ (vx -5)', T.leanZ, 0.45); ok('run legL (sin = 1)', T.legL, 0.7); ok('run armL', T.armL, 2.1);
  a.vx = -2.5; a.update(dt); ok('run leanZ (vx -2.5)', T.leanZ, 0.225);
  a.vx = 5; a.update(dt); ok('run leanZ (vx +5)', T.leanZ, -0.45);
  a.play('dance', {}); let hz = 0, tl = 0;
  for (let i = 0; i < 800; i++) { a.beat(); for (let k = 0; k < 4; k++) { a.update(0.05); hz = Math.max(hz, Math.abs(T.headZ)); tl = Math.max(tl, Math.abs(T.tail)); } }
  ok('dance headZ amplitude', hz, 0.12, 0.003); ok('dance tail amplitude', tl, 0.6, 0.012);
  a.beat(); a.update(0.1); ok('dance arms (beat 0.1 s)', T.armL, 2.0);
  a.beatT = 0.45; a.update(0.01); ok('dance arms (beat 0.45 s)', T.armL, 0);
  for (const [m, A] of [['idle', 0.22], ['happy', 0.5], ['sad', 0.22], ['tired', 0.22]]) {
    const b = new Animal('dog', 'adult', 'red'); b.setMood && b.setMood(m); b.mood = m; b.play('idle', {});
    let mx = 0; for (let i = 0; i < 1000; i++) { b.update(0.05); mx = Math.max(mx, Math.abs(b.T.tail)); }
    ok(`idle tail amplitude (${m})`, mx, A, 0.005);
  }
  a.play('huff', { face: 0.85 }); for (let i = 0; i < 400; i++) a.update(0.02);
  log('PV huff then idle: action', a.action, 'opts.face', a.opts.face, 'face now', a.face.toFixed(3), a.action === 'idle' && Math.abs(a.face - 0.85) < 0.01 ? 'OK' : 'MISMATCH');
});
