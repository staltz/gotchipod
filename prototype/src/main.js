import { W, H, NEEDS, NEED_INFO, SPECIES, SPECIES_IDS, STAGE_LABEL } from './data.js';
import { G, load, save, now, simulate, resetAll, lifespan, HOUR, DAY } from './state.js';
import { World } from './world.js';
import { ui, hints, edgeHints, vis, battery, fillRR, txt, tw, TYPE } from './ui.js';
import { X, Home, Splash, syncWorld, tickTimers, fmtTime } from './screens.js';
import { setupInput } from './input.js';
import { unlock } from './audio.js';

const $ = (id) => document.getElementById(id);

async function boot() {
  try {
    await Promise.race([
      Promise.all([700, 800, 900].map((w) => document.fonts.load(`${w} 12px "M PLUS Rounded 1c"`))),
      new Promise((r) => setTimeout(r, 1500)),
    ]);
  } catch (e) {}

  load();
  const glC = $('gl'), uiC = $('ui'), ctx = uiC.getContext('2d');
  const world = new World(glC);
  X.world = world;
  world.setMode('room');
  window.tama = {
    G, world, ui, X,
    press: (b = 'center') => ui.input({ type: 'btn', b }),
    turn: (n = 1) => { for (let i = 0; i < Math.abs(n); i++) ui.input({ type: 'wheel', d: Math.sign(n) }); },
  };

  const bq = new URLSearchParams(location.search).get('battery');
  if (bq) battery.test = { level: parseFloat(bq) / 100, charging: /c$/.test(bq) };
  if (navigator.getBattery) {
    navigator.getBattery().then((b) => {
      const read = () => { battery.level = b.level; battery.charging = b.charging; battery.known = true; };
      read();
      for (const ev of ['levelchange', 'chargingchange']) b.addEventListener(ev, read);
    }).catch(() => {});
  }

  let mode = new URLSearchParams(location.search).get('display') || localStorage.getItem('tama-display') || 'hd';
  let bw = W, bh = H, lastW = 0;
  const only = new URLSearchParams(location.search).has('screen');
  if (only) { document.body.classList.add('only-screen'); document.body.appendChild($('screen')); }
  function layout() {
    const st = $('stage');
    if (!only) {
      const u = Math.max(3.5, Math.min((st.clientHeight - 64) / 69.8, (st.clientWidth - 40) / 52.3, 15));
      document.documentElement.style.setProperty('--u', u + 'px');
    }
    const dpr = window.devicePixelRatio || 1;
    lastW = $('screen').clientWidth;
    const scale = mode === 'device' ? 1 : Math.min(5, Math.max(1, ($('screen').clientWidth * dpr) / W));
    bw = Math.round(W * scale); bh = Math.round(H * scale);
    uiC.width = bw; uiC.height = bh;
    world.resize(bw, bh);
    world.portraits.clear();
    $('screen').classList.toggle('device', mode === 'device');
    for (const b of $('display').children) b.classList.toggle('on', b.dataset.mode === mode);
  }
  window.addEventListener('resize', layout);
  if (window.ResizeObserver) new ResizeObserver(() => { if (Math.abs($('screen').clientWidth - lastW) > 1) layout(); }).observe($('screen'));
  layout();

  setupInput((e) => { unlock(); ui.input(e); });
  ui.push(Home);
  ui.push(Splash());
  syncWorld();
  world.shot('home', true);
  X.live = true;

  let last = performance.now(), saveT = 0, panelT = 0;
  function frame(t) {
    const dt = Math.min(0.05, Math.max(0, (t - last) / 1000)); last = t;
    tick(dt);
    requestAnimationFrame(frame);
  }
  let fpsN = 0, fpsT = 0, workSum = 0;
  function tick(dt) {
    const t0 = performance.now();
    if (G.warp !== 1) G.s.warpOffset += dt * 1000 * (G.warp - 1);
    simulate(now());
    tickTimers(dt);
    syncWorld();
    ui.update(dt);
    world.update(dt);
    world.render();

    ctx.setTransform(bw / W, 0, 0, bh / H, 0, 0);
    ctx.clearRect(0, 0, W, H);
    ui.draw(ctx);
    const top = ui.top();
    if (top) {
      const h = typeof top.hints === 'function' ? top.hints() : top.hints;
      const ha = top.hintA ? top.hintA() : vis(top);
      hints(ctx, h, ha);
      edgeHints(ctx, typeof top.edges === 'function' ? top.edges() : top.edges, ha);
    }
    if (G.s.settings.fps) {
      const w = tw(ctx, '000 fps', TYPE.small) + 10, h = 29, x = 3, y = H - 3 - h;
      fillRR(ctx, x, y, w, h, 7, 'rgba(0,0,0,.68)');
      txt(ctx, X.perf.fps ? `${Math.round(X.perf.fps)} fps` : '-- fps', x + 5, y + 8.5, { size: TYPE.small, color: '#FFFFFF' });
      txt(ctx, X.perf.fps ? `${X.perf.ms.toFixed(1)} ms` : '-- ms', x + 5, y + 21, { size: TYPE.small, color: '#BFC3D0' });
    }
    const b = G.s.settings.brightness;
    if (b < 5) { ctx.fillStyle = `rgba(0,0,0,${(5 - b) * 0.15})`; ctx.fillRect(0, 0, W, H); }

    fpsN++; fpsT += dt; workSum += performance.now() - t0;
    if (fpsT >= 0.5) { X.perf.fps = fpsN / fpsT; X.perf.ms = workSum / fpsN; fpsN = fpsT = workSum = 0; }
    saveT += dt; if (saveT > 5) { saveT = 0; save(); }
    panelT += dt; if (panelT > 0.25) { panelT = 0; refreshPanel(); }
  }
  window.tama.step = async (sec = 1, dt = 1 / 30) => { for (let i = 0; i < Math.round(sec / dt); i++) { tick(dt); await null; await null; await null; } };
  requestAnimationFrame(frame);
  window.addEventListener('beforeunload', save);
  document.addEventListener('visibilitychange', () => { if (document.hidden) save(); });

  const shells = [['silver', '#d9dde1'], ['blue', '#8fc3e2'], ['green', '#bfe0a2'], ['pink', '#f4a9c8'], ['red', '#c81e38'], ['black', '#2f3134']];
  const setShell = (name) => {
    $('ipod').className = 'c-' + name; localStorage.setItem('tama-shell', name);
    for (const d of $('shells').children) d.classList.toggle('on', d.dataset.c === name);
  };
  for (const [name, col] of shells) {
    const b = document.createElement('button');
    b.className = 'dot'; b.dataset.c = name; b.style.background = col; b.title = name;
    b.onclick = () => setShell(name);
    $('shells').appendChild(b);
  }
  setShell(localStorage.getItem('tama-shell') || 'silver');

  $('display').onclick = (e) => { const m = e.target.dataset.mode; if (m) { mode = m; localStorage.setItem('tama-display', m); layout(); } };
  $('speeds').onclick = (e) => {
    const v = +e.target.dataset.w; if (!v) return;
    G.warp = v;
    for (const b of $('speeds').children) b.classList.toggle('on', +b.dataset.w === v);
  };
  $('skips').onclick = (e) => {
    const d = e.target.dataset;
    if (d.h) G.s.warpOffset += +d.h * HOUR;
    else if (d.to) {
      const cur = new Date(now()), tgt = new Date(cur);
      const h = Math.floor(+d.to), m = Math.round((+d.to - h) * 60);
      tgt.setHours(h, m, 0, 0);
      if (tgt <= cur) tgt.setDate(tgt.getDate() + 1);
      G.s.warpOffset += tgt - cur;
    }
  };
  const pet = () => G.s.pet;
  $('fill').onclick = () => { const p = pet(); if (!p) return; for (const k of NEEDS) p.needs[k] = 100; p.sick = false; p.messes = 0; };
  $('drain').onclick = () => { const p = pet(); if (!p) return; for (const k of NEEDS) p.needs[k] = 32; p.messes = 3; };
  $('sick').onclick = () => { const p = pet(); if (!p) return; p.sick = true; p.needs.health = 40; };
  $('coins').onclick = () => { G.s.coins += 500; };
  const setStage = (st) => {
    const p = pet(); if (!p) return;
    const life = lifespan().days * DAY;
    p.bornAt = now() - [0, (2 / 21) * life + 60000, (7 / 21) * life + 60000][st];
    if (st > p.stage) p.grew = true;
    p.stage = st; p.retireReady = false;
  };
  $('grow').onclick = () => { const p = pet(); if (p && p.stage < 2) setStage(p.stage + 1); };
  $('finish').onclick = () => { const p = pet(); if (!p) return; p.stage = 2; p.grew = false; p.retireReady = true; };
  for (const id of SPECIES_IDS) { const o = document.createElement('option'); o.value = id; o.textContent = SPECIES[id].name; $('species').appendChild(o); }
  $('species').onchange = (e) => { const p = pet(); if (!p) return; p.species = e.target.value; p.coat = SPECIES[p.species].coats[Math.floor(Math.random() * SPECIES[p.species].coats.length)]; world.portraits.clear(); e.target.blur(); };
  $('stageSel').onchange = (e) => { const p = pet(); if (!p) return; p.grew = false; setStage(+e.target.value); p.grew = false; e.target.blur(); };
  $('battery').onclick = (e) => {
    const v = e.target.dataset.b; if (v == null) return;
    battery.test = v === 'auto' ? null : { level: parseFloat(v) / 100, charging: v.endsWith('c') };
    for (const btn of $('battery').children) btn.classList.toggle('on', btn === e.target);
  };
  $('reset').onclick = () => { if (confirm('Erase the save and start again?')) { resetAll(); location.reload(); } };

  const meters = $('meters');
  const rows = {};
  for (const k of NEEDS) {
    const l = document.createElement('span'); l.textContent = NEED_INFO[k].label;
    const bar = document.createElement('div'); bar.className = 'bar'; const i = document.createElement('i'); i.style.background = NEED_INFO[k].color; bar.appendChild(i);
    const v = document.createElement('span'); v.className = 'v';
    meters.append(l, bar, v); rows[k] = [i, v];
  }
  const info = document.createElement('span'); info.style.cssText = 'grid-column:1/-1;color:var(--soft)'; meters.appendChild(info);
  function refreshPanel() {
    const d = new Date(now()), p = pet();
    $('clockLine').firstChild.textContent = `${d.toLocaleDateString(undefined, { weekday: 'short', day: 'numeric', month: 'short' })}  ${fmtTime(d.getTime())} `;
    $('clockLine').querySelector('span').textContent = G.warp !== 1 ? `running ×${G.warp}` : '';
    for (const k of NEEDS) { const val = p ? p.needs[k] : 0; rows[k][0].style.width = val + '%'; rows[k][1].textContent = p ? Math.round(val) : '-'; }
    info.textContent = p
      ? `${SPECIES[p.species].name} · ${STAGE_LABEL[p.stage]} · bond ${Math.round(p.bond)} · ${p.asleep ? 'asleep' : 'awake'}${p.sick ? ' · sick' : ''}${p.messes ? ` · ${p.messes} mess` : ''} · ${G.s.coins} coins`
      : 'No pet yet';
    if (p && document.activeElement !== $('species')) { $('species').value = p.species; $('stageSel').value = p.stage; }
  }
}

if (new URLSearchParams(location.search).has('dev')) import('./lookdev.js');
else boot();
