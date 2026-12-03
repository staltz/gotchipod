import { icon, txt, rr, circ, setTheme, TH as LIVE_TH } from '/src/ui.js';
import { SPECIES, HUD_THEMES } from '/src/data.js';
import { family, out, encodeRGBA, grab, world, ONLY } from './lib.js';

const THEME_IDS = Object.keys(HUD_THEMES);
const THEME_SHORT = THEME_IDS.map((id) => id.replace(/^hud_/, ''));

const ic = (name, s, a, b) => grab(s, (g, x, y) => icon(g, name, x, y, s, a, b));
function poly(c, pts) { c.beginPath(); for (let i = 0; i < pts.length; i += 2) { if (i) c.lineTo(pts[i], pts[i + 1]); else c.moveTo(pts[i], pts[i + 1]); } c.closePath(); }
function starPath(c, x, y, r, n = 5, inner = 0.48, rot = -Math.PI / 2) {
  c.beginPath();
  for (let i = 0; i < n * 2; i++) { const a = rot + (i / (n * 2)) * Math.PI * 2, q = i % 2 ? r * inner : r; c.lineTo(x + Math.cos(a) * q, y + Math.sin(a) * q); }
  c.closePath();
}
function hintGlyph(kind) {
  return grab(44, (c, X, Y) => {
    const x = X - 6; c.save(); c.translate(x, Y);
    const col = '#FFFFFF'; c.strokeStyle = col; c.fillStyle = col; c.lineCap = 'round'; c.lineJoin = 'round';
    if (kind === 'center') { c.lineWidth = 1.6; circ(c, 7, 0, 6); c.stroke(); circ(c, 7, 0, 3); c.fill(); }
    else if (kind === 'wheel') { c.lineWidth = 2.2; c.beginPath(); c.arc(7, 0, 5.2, -2.3, 2.3); c.stroke(); poly(c, [1.2, -7.2, 6.6, -5.4, 2.4, -1.2]); c.fill(); }
    else if (kind === 'menu') { c.lineWidth = 1.5; rr(c, 0.5, -7, 37, 14, 4.5); c.stroke(); txt(c, 'MENU', 19, 0.5, { size: 11, align: 'center', color: col, ls: 0.2 }); }
    else if (kind === 'play') { poly(c, [0.5, -4, 0.5, 4, 6.5, 0]); c.fill(); c.fillRect(9, -4, 2, 8); c.fillRect(12.5, -4, 2, 8); }
    else if (kind === 'prev') { c.fillRect(0.5, -4, 1.6, 8); poly(c, [7.5, -4, 7.5, 4, 2.5, 0]); c.fill(); poly(c, [12.5, -4, 12.5, 4, 7.5, 0]); c.fill(); }
    else if (kind === 'next') { poly(c, [0.5, -4, 0.5, 4, 5.5, 0]); c.fill(); poly(c, [5.5, -4, 5.5, 4, 10.5, 0]); c.fill(); c.fillRect(10.9, -4, 1.6, 8); }
    c.restore();
  });
}

const NEEDC = { hunger: ['bowl', '#FF9F43'], happy: ['smile', '#FF6B9A'], energy: ['bolt', '#F7B801'], clean: ['drop', '#3DB8F5'], health: ['cross', '#4CC97B'], spirit: ['faith', '#A55BE0'] };
const RINGC = [['status', '#F7B801'], ['bowl', '#FF9F43'], ['ball', '#FF6B9A'], ['bubbles', '#3DB8F5'], ['pill', '#4CC97B'], ['faith', '#A55BE0'], ['moon', '#8E7CF0']];
function iconList(TH) {
  const L = [];
  const add = (name, g) => L.push([name, g]);
  add('paw_hud', ic('paw', 12, TH.accentInk));
  add('paw_menu', ic('paw', 16, TH.accentInk));
  add('paw_big', ic('paw', 17, '#FFFFFF'));
  add('paw_splash', ic('paw', 40, '#FFFFFF'));
  add('sun', ic('sun', 15, '#FFB01F', null));
  add('moon_hud', ic('moon', 15, '#8E7CF0', null));
  for (const k in NEEDC) {
    const [n, c] = NEEDC[k];
    add('thought_' + k, ic(n, 16, c, k === 'happy' ? '#FFFFFF' : TH.panel));
    add('gauge_' + k, ic(n, 16, c, TH.panel));
    add('pay_on_' + k, ic(n, 20, '#FFFFFF', c));
    add('pay_off_' + k, ic(n, 20, TH.soft, TH.track));
  }
  RINGC.forEach(([n, c], i) => { add('ring_' + i, ic(n, 19, c, TH.panel)); add('ring_on_' + i, ic(n, 24, '#FFFFFF', c)); });
  add('card_meal', ic('bowl', 34, '#FF9F43', TH.panel)); add('card_meal_on', ic('bowl', 34, '#FFFFFF', '#FF9F43'));
  add('card_snack', ic('donut', 34, '#E9B872', '#FF8FB8'));
  add('card_catch', ic('apple', 34, '#FF5A5F', TH.panel)); add('card_catch_on', ic('apple', 34, '#FFFFFF', '#FF5A5F'));
  add('card_dance', ic('note', 34, '#8E7CF0', TH.panel)); add('card_dance_on', ic('note', 34, '#FFFFFF', '#8E7CF0'));
  add('card_pray', ic('pray', 34, '#A55BE0', TH.panel)); add('card_pray_on', ic('pray', 34, '#FFFFFF', '#A55BE0'));
  add('card_bible', ic('bible', 34, '#8E2D3A', TH.panel)); add('card_bible_on', ic('bible', 34, '#FFFFFF', '#8E2D3A'));
  for (const n of ['tree', 'gear']) { add('menu_' + n, ic(n, 20, TH.accent, TH.panel)); add('menu_on_' + n, ic(n, 20, TH.accentInk, TH.accent)); }
  for (const n of ['speaker', 'clicker', 'bright', 'hourglass', 'clock', 'trash', 'code', 'pencil', 'moon', 'paw', 'globe']) {
    add('set_' + n, ic(n, 16, n === 'trash' ? '#E0566B' : TH.accent, TH.panel)); add('set_on_' + n, ic(n, 16, TH.accentInk, TH.accent));
  }
  const power = (size, col, bg) => grab(size, (c, x, y) => {
    const k = size / 24;
    if (bg) { c.fillStyle = bg; circ(c, x, y, 11 * k); c.fill(); }
    c.strokeStyle = col; c.lineWidth = 2.4 * k; c.lineCap = 'round';
    c.beginPath(); c.arc(x, y + 0.8 * k, 7.6 * k, -Math.PI / 2 + 0.75, Math.PI * 1.5 - 0.75); c.stroke();
    c.beginPath(); c.moveTo(x, y - 9 * k); c.lineTo(x, y - 1 * k); c.stroke();
  });
  add('set_power', power(16, '#E0566B')); add('set_on_power', power(16, TH.accentInk));
  add('dlg_power', power(22, '#FFFFFF'));
  add('p_apple', ic('apple', 22, '#FF5A5F')); add('p_donut', ic('donut', 22, '#E9B872', '#FF8FB8')); add('p_gstar', ic('star', 22, '#FFD23F'));
  add('chevR_w', ic('chevR', 11, TH.accentInk)); add('chevR10_w', ic('chevR', 10, TH.accentInk)); add('chevR11_soft', ic('chevR', 11, TH.soft));
  add('chevL10_w', ic('chevL', 10, TH.accentInk));
  add('check', ic('check', 13, '#2FAE5F')); add('check10_w', ic('check', 10, '#FFFFFF')); add('x10_w', ic('x', 10, '#FFFFFF'));
  add('check11_w', ic('check', 11, '#FFFFFF')); add('check11_deep', ic('check', 11, TH.deep));
  add('check12_ink', ic('check', 12, TH.accentInk)); add('check12_soft', ic('check', 12, TH.soft));
  add('heart_on', ic('heart', 11, '#FF5C8A')); add('heart_off', ic('heart', 11, TH.track));
  add('heart13_on', ic('heart', 13, '#FF5C8A')); add('heart13_off', ic('heart', 13, TH.track));
  add('heart14_on', ic('heart', 14, '#FF5C8A')); add('heart14_off', ic('heart', 14, TH.track));
  add('coin14', ic('coin', 14)); add('coin16', ic('coin', 16)); add('coin28', ic('coin', 28));
  for (const n of ['moon', 'bowl', 'cross', 'coin', 'heart', 'sparkle', 'clock', 'smile', 'drop', 'paw', 'status', 'pill', 'bolt', 'gift', 'check', 'code']) add('toast_' + n, ic(n, 18, TH.accent, '#FFFFFF'));
  add('dlg_trash', ic('trash', 22, '#FFFFFF', '#F2667A')); add('dlg_info', ic('info', 22, '#FFFFFF', TH.accent)); add('dlg_paw', ic('paw', 22, '#FFFFFF', TH.accent));
  add('dlg_tree', ic('tree', 22, '#FFFFFF', TH.accent));
  add('edge_hanger', ic('hanger', 14.5, '#FFFFFF', '#5A4030')); add('edge_shop', ic('shop', 14.5, '#FFFFFF', '#5A4030'));
  for (const n of ['house', 'shirt', 'hat', 'lamp', 'palette']) add('edge_' + n, ic(n, 14.5, '#FFFFFF', '#5A4030'));
  for (const n of ['shirt', 'hat', 'lamp', 'palette']) add('cat_' + n, ic(n, 16, TH.accentInk, TH.accent));
  add('dlg_bag', ic('bag', 22, '#FFFFFF', TH.accent));
  add('coin12', ic('coin', 12));
  for (const [nm, col] of [['light', '#9BDB8A'], ['dark', '#7CC96F']]) {
    add('leaf_a_' + nm, grab(16, (c, x, y) => { c.fillStyle = col; c.beginPath(); c.ellipse(x, y, 7, 3.6, -0.7, 0, 7); c.fill(); }));
    add('leaf_b_' + nm, grab(16, (c, x, y) => { c.fillStyle = col; c.beginPath(); c.ellipse(x, y, 6, 3.2, 0.6, 0, 7); c.fill(); }));
  }
  add('p_heart', ic('heart', 14, '#FFFFFF'));
  add('p_note', ic('note', 13, '#FFFFFF'));
  add('p_faith', ic('faith', 13, '#FFFFFF'));
  add('p_star4', grab(12, (c, x, y) => { c.fillStyle = '#FFFFFF'; starPath(c, x, y, 6, 4, 0.34); c.fill(); }));
  add('p_star5', grab(12, (c, x, y) => { c.fillStyle = '#FFFFFF'; starPath(c, x, y, 6); c.fill(); }));
  add('p_z', grab(12, (c, x, y) => txt(c, 'z', x, y, { size: 12, w: 900, align: 'center', color: '#FFFFFF', stroke: '#6D5BD0', sw: 2.5 })));
  add('p_bubble', grab(12, (c, x, y) => {
    c.strokeStyle = 'rgba(255,255,255,.95)'; c.lineWidth = 1.2; c.fillStyle = 'rgba(190,235,255,.35)';
    circ(c, x, y, 6); c.fill(); c.stroke(); c.fillStyle = '#FFFFFF'; circ(c, x - 2, y - 2, 1.2); c.fill();
  }));
  add('p_vein', grab(16, (c, x, y) => {
    const s = 16; c.translate(x, y); c.strokeStyle = '#E8384F'; c.lineWidth = s * 0.16; c.lineCap = 'round';
    for (let i = 0; i < 4; i++) { c.save(); c.rotate(i * Math.PI / 2); c.beginPath(); c.moveTo(s * 0.12, -s * 0.48); c.quadraticCurveTo(s * 0.14, -s * 0.14, s * 0.48, -s * 0.12); c.stroke(); c.restore(); }
  }));
  add('p_coin', ic('coin', 12));
  for (const k of ['center', 'wheel', 'menu', 'play', 'prev', 'next']) add('g_' + k, hintGlyph(k));
  return L;
}

const sameBytes = (a, b) => { const x = new Uint8Array(a), y = new Uint8Array(b); if (x.length !== y.length) return false; for (let i = 0; i < x.length; i++) if (x[i] !== y[i]) return false; return true; };

family('icons', 20, async () => {
  if (ONLY) return;
  const lists = [];
  for (const id of THEME_IDS) { setTheme(id); lists.push(iconList(LIVE_TH).map(([n, g]) => [n, encodeRGBA(g.img, g.x, g.y)])); }
  setTheme('hud_mochi');
  let themed = 0;
  const fixed = [], varying = [];
  for (let i = 0; i < lists[0].length; i++) {
    const n = lists[0][i][0];
    for (const l of lists) if (l[i][0] !== n) throw new Error('icon list differs between themes at ' + n);
    (lists.every((l) => sameBytes(l[i][1], lists[0][i][1])) ? fixed : varying).push(i);
  }
  for (const i of fixed) await out('i_' + lists[0][i][0], 'common', lists[0][i][1]);
  await out('th_begin', 'common', new ArrayBuffer(4));
  for (const i of varying) {
    const n = lists[0][i][0];
    await out('i_' + n, 'common', lists[0][i][1]);
    for (let t = 1; t < lists.length; t++) await out('i_' + n + '_' + THEME_SHORT[t], 'common', lists[t][i][1]);
    themed++;
  }
  await out('th_end', 'common', new ArrayBuffer(4));
  console.log('themed icons', themed, 'of', lists[0].length);
});

family('portraits', 30, async () => {
  if (ONLY) return;
  for (const sp of Object.keys(SPECIES)) {
    const src = world.portrait({ species: sp, stage: 'adult', coat: SPECIES[sp].coats[0] });
    const g = grab(34, (c, x, y) => { c.save(); circ(c, x, y, 17); c.clip(); c.drawImage(src, x - 17, y - 17, 34, 34); c.restore(); });
    await out('i_portrait_' + sp, 'common', encodeRGBA(g.img, g.x, g.y));
  }
  for (const sp of Object.keys(SPECIES)) for (const coat of SPECIES[sp].coats) {
    const src = world.portrait({ species: sp, stage: 'adult', coat });
    const g = grab(72, (c, x, y) => { c.save(); circ(c, x, y, 36); c.clip(); c.drawImage(src, x - 36, y - 36, 72, 72); c.restore(); });
    await out('i_portrait72_' + sp + '_' + coat, 'common', encodeRGBA(g.img, g.x, g.y));
  }
});
