import * as THREE from 'three';
import { icon, txt, setTheme } from '/src/ui.js';
import { SPECIES, HUD_THEMES } from '/src/data.js';
import { G } from '/src/state.js';
import { t as T } from '/src/i18n.js';
import { Animal } from '/src/animal.js';
import { family, out, meta, encodeRGBA, encodeBG, previewPNG, crop, grab, render, setEnv, isolate, world, W, H, ONLY } from './lib.js';

const V = (x, y, z) => new THREE.Vector3(x, y, z);
const THEME_IDS = Object.keys(HUD_THEMES);
const THEME_SHORT = THEME_IDS.map((id) => id.replace(/^hud_/, ''));
const ic = (name, s, a, b) => grab(s, (g, x, y) => icon(g, name, x, y, s, a, b));

function grabBig(w, h, draw) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  const g = c.getContext('2d', { willReadFrequently: true });
  const cx = Math.floor(w / 2), cy = Math.floor(h / 2);
  draw(g, cx, cy);
  const id = g.getImageData(0, 0, w, h).data, n = w * h;
  const img = { w, h, r: new Float32Array(n), g: new Float32Array(n), b: new Float32Array(n), a: new Float32Array(n) };
  for (let i = 0; i < n; i++) { img.r[i] = id[i * 4]; img.g[i] = id[i * 4 + 1]; img.b[i] = id[i * 4 + 2]; img.a[i] = id[i * 4 + 3] / 255; }
  const cr = crop(img);
  return { img: cr.img, x: cr.x - cx, y: cr.y - cy };
}

const put = async (name, g, preview) => { await out(name, 'common', encodeRGBA(g.img, g.x, g.y)); if (preview) await previewPNG(name, g.img); };

family('games', 80, async () => {
  if (ONLY) return;
  const cgen = [];
  const px = (v) => Math.round(v * 16);

  render();
  const b0 = world.project(V(0, 0, 0.15)), b1 = world.project(V(1, 0, 0.15));
  const bakeGround = [px(b0.x), px(b0.y), px(b1.x - b0.x)];
  cgen.push(`static const int game_bake[3] = { ${bakeGround.join(', ')} };`);

  setEnv(12, true, false);
  world.setMode('stage');
  world.shot('game', true);
  world.update(5); world.update(5);
  const plate = render();
  await out('bg_stage', 'common', encodeBG(plate));
  await previewPNG('bg_stage', plate);

  const NY = 25;
  const col = (fn) => Array.from({ length: NY }, (_, i) => fn(i * 0.25));
  const gp = (x, y, z) => world.project(V(x, y, z));
  const pxu = (z) => px(gp(1, 0, z).x - gp(0, 0, z).x);
  const zs = [0.1, -1.0];
  cgen.push(`static const int game_pxu[3] = { ${[0.1, 0, -1].map(pxu).join(', ')} };`,
    `static const int game_gy[3] = { ${[0.1, 0, -1].map((z) => px(gp(0, 0, z).y)).join(', ')} };`,
    'static const short game_ytab[2][25] = {',
    ...zs.map((z) => `    { ${col((y) => px(gp(0, y, z).y)).join(', ')} },`), '};');
  const L = V(3.4, -6.5, -5);
  const sh = col((h) => { const k = h / 6.5, dx = L.x * k, dz = L.z * k, z = 0.1 + dz; const p = gp(0, 0, z); return { x: px(p.x - 160 + 0), y: px(p.y), u: pxu(z), dx }; });
  cgen.push('static const short game_shadow[25][3] = {',
    ...sh.map((s, i) => `    { ${s.y}, ${s.u}, ${px(s.dx * s.u / 16)} },`), '};');

  const heights = [];
  for (const sp of Object.keys(SPECIES)) for (const st of ['baby', 'young', 'adult']) {
    const a = new Animal(sp, st, SPECIES[sp].coats[0]);
    heights.push(Math.round(a.height * 1000));
  }
  cgen.push(`static const short game_pet_h[${heights.length}] = { ${heights.join(', ')} };`);

  const where = V(0, 1.5, 0.1);
  const c0 = gp(0, 1.5, 0.1);
  const kinds = ['apple', 'donut', 'star'];
  for (const kind of kinds) {
    const d = world.drops.find((o) => o.userData.kind === kind);
    d.visible = true; d.position.copy(where); d.rotation.set(0, 0, 0);
    d.updateMatrixWorld(true);
    const restore = isolate([d]);
    const r = render();
    restore();
    d.visible = false;
    const cr = crop(r);
    await put('g_' + kind, { img: cr.img, x: cr.x - Math.round(c0.x), y: cr.y - Math.round(c0.y) }, true);
  }

  world.setMode('room');
  world.shot('home', true);
  setEnv(12, true, false);

  const word = (s, color) => grabBig(260, 100, (g, x, y) => txt(g, s, x, y, { size: 44, w: 900, align: 'center', color, stroke: '#5B3A1E', sw: 7 }));
  await put('g_w_3', word('3', '#FFFFFF'), true);
  await put('g_w_2', word('2', '#FFFFFF'));
  await put('g_w_1', word('1', '#FFFFFF'));
  await put('g_w_go', word(T('GO!'), '#FFE08A'), true);
  await put('g_w_fin', word(T('Finish!'), '#FFE08A'));
  G.s = { settings: { lang: 'fi' } };
  await put('g_w_go_fi', word(T('GO!'), '#FFE08A'), true);
  await put('g_w_fin_fi', word(T('Finish!'), '#FFE08A'));
  G.s = null;

  await put('g_apple14', ic('apple', 18, '#FF5A5F'));
  await put('g_note14', ic('note', 18, '#8E7CF0'));
  await put('g_note11', ic('note', 11, '#FFFFFF'));
  await put('g_heart12', ic('heart', 16, '#FFFFFF'));
  await put('g_star44', ic('star', 46, '#FFFFFF'));
  await put('g_star37', ic('star', 39, '#FFFFFF'));
  for (let t = 0; t < THEME_IDS.length; t++) {
    setTheme(THEME_IDS[t]);
    const th = HUD_THEMES[THEME_IDS[t]];
    await put(t ? 'g_clock_' + THEME_SHORT[t] : 'g_clock', ic('clock', 14, th.accent, th.panel));
  }
  setTheme('hud_mochi');

  meta('cgen_games', cgen);
});
