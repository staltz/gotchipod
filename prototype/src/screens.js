import {
  W, H, NEEDS, NEED_INFO, STAGES, STAGE_LABEL, SPECIES, ITEMS, ITEM, CATS, SLOT_LABEL,
  OPTIONAL_SLOTS, LIFESPANS, PAYOUT, GOOD,
} from './data.js';
import {
  G, on, now, hourOf, canTuck, isNight, newPet, retirePet, act, takePending, goodNeeds,
  ageDays, lifespan, save, resetAll, simulate, HOUR, DAY,
} from './state.js';
import {
  ui, vis, TH, setTheme, fx, toast, banner, ease, prog, clamp, lerp,
  rr, fillRR, circ, panel, chip, txt, tw, wrap, ribbon, patternBG, icon, hearts, coinTag, batteryTag, TYPE, darken,
} from './ui.js';
import { sfx, audio, setVolume } from './audio.js';
import { t as T, tn, LANGS, lang } from './i18n.js';
import { CatchGame, RhythmGame } from './games.js';
import * as THREE from 'three';

export const X = { perf: { fps: 0, ms: 0 }, world: null, preview: null, eat: null, caption: null, press: null, shake: 0, instant: true, bedMsg: null, live: false };
const A = () => X.world.pet;
const pick = (arr) => arr[Math.floor(Math.random() * arr.length)];
const v3 = new THREE.Vector3();

const timers = [];
export function wait(s) { return new Promise((r) => timers.push({ t: s, r })); }
export function tickTimers(dt) {
  for (const t of timers) t.t -= dt;
  for (let i = timers.length - 1; i >= 0; i--) if (timers[i].t <= 0) timers.splice(i, 1)[0].r();
}
const walk = (a, x, z) => new Promise((r) => a.walkTo(x, z, r));
const pressCenter = () => new Promise((r) => { X.press = r; });

function headXY() { const a = A(); return a ? X.world.project(a.headTop(v3)) : { x: 160, y: 90 }; }
function bodyXY() { const a = A(); return a ? X.world.project(a.center(v3)) : { x: 160, y: 130 }; }
export function fmtTime(t) { const d = new Date(t); return `${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`; }
const eq = () => (X.preview ? { ...G.s.equip, ...X.preview } : G.s.equip);
const petName = () => (G.s.pet && G.s.pet.name) || T('Your pet');
const cap = (s) => s.charAt(0).toUpperCase() + s.slice(1);

function moodOf(p) {
  if (p.sick) return 'sick';
  const n = p.needs;
  if (n.energy < 35) return 'tired';
  if (n.hunger < 40) return 'hungry';
  if (n.happy < 40) return 'sad';
  return (n.hunger + n.happy + n.energy + n.clean) / 4 >= 72 ? 'happy' : 'neutral';
}

on((type, data) => {
  if (!X.live) return;
  if (type === 'bedcheck') X.bedMsg = data;
  if (type === 'mess') sfx('pop');
});

export function syncWorld() {
  const w = X.world, s = G.s, p = s.pet, e = eq();
  setTheme(e.hud);
  setVolume(s.settings.volume);
  w.applyRoom(e);
  const t = now();
  w.setEnv(hourOf(t), !(p && p.asleep), !!(p && p.asleep));
  if (!p) { w.setMesses(0); return; }
  const stage = STAGES[p.grew ? Math.max(0, p.stage - 1) : p.stage];
  let a = w.pet;
  if (!a || a.species !== p.species || a.stage !== stage || a.coat !== p.coat) {
    const old = a;
    a = w.setPet({ species: p.species, stage, coat: p.coat });
    if (old) { a.pos.copy(old.pos); a.face = old.face; } else a.pos.set(0, 0, 0.15);
    X.instant = true;
  }
  a.setWear({ outfit: e.outfit, hat: e.hat, face: e.face, neck: e.neck });
  a.setSick(p.sick);
  a.mood = moodOf(p);
  w.setMesses(p.messes);

  const bed = w.bedPos;
  if (p.asleep && a.action !== 'sleep' && !Home.busy) {
    if (X.instant) placeOnBed(a); else goToBed();
  } else if (!p.asleep && a.action === 'sleep' && !Home.busy) {
    if (X.instant) { a.baseY = 0; a.pos.set(0, 0, 0.15); a.play('idle'); } else wakeSeq();
  }
  w.focusT.set(p.asleep && a.action === 'sleep' ? bed.x : 0, p.asleep && a.action === 'sleep' ? 0.25 : 0, p.asleep && a.action === 'sleep' ? bed.z : 0);
  X.instant = false;
}

function placeOnBed(a) {
  const bed = X.world.bedPos;
  a.pos.set(bed.x, 0, bed.z); a.baseY = bed.y;
  a.play('sleep', { face: -0.35 });
}
async function goToBed() {
  const a = A(), bed = X.world.bedPos;
  Home.busy = true;
  await walk(a, bed.x - 0.1, bed.z + 0.95);
  placeOnBed(a);
  sfx('sleep');
  await wait(1.4);
  if (X.bedMsg) {
    const m = X.bedMsg; X.bedMsg = null;
    if (m.ok) { toast(T('Perfect day! Coins in the morning'), 'coin', 3.2); sfx('sparkle'); }
    else toast(tn(m.lows.length, '{n} need was low at bedtime', '{n} needs were low at bedtime'), 'moon', 3.2);
  }
  Home.busy = false;
}
async function wakeSeq() {
  const a = A(), bed = X.world.bedPos;
  Home.busy = true;
  a.baseY = 0; a.pos.set(bed.x - 0.1, 0, bed.z + 0.95);
  a.play('joy', { dur: 0.7 });
  sfx('wake');
  await wait(0.8);
  await walk(a, 0, 0.15);
  Home.busy = false;
}

async function feed(kind) {
  const p = G.s.pet, a = A(), w = X.world;
  if (p.needs.hunger >= 96) { a.play('refuse'); sfx('deny'); toast(T('{name} is full', { name: petName() }), 'bowl'); return; }
  Home.busy = true;
  await walk(a, 0, 0.15);
  w.showFood(kind); sfx('pop');
  const f = w.project(w.food.position); fx.ring(f.x, f.y - 6, '#FFFFFF', 14);
  await wait(0.35);
  a.play('eat', { dur: 2.7 });
  X.eat = { t: 0, dur: 2.6 };
  for (let i = 0; i < 3; i++) {
    sfx('eat');
    const h = bodyXY();
    for (let j = 0; j < 3; j++) fx.add({ type: 'dot', x: h.x + (Math.random() - 0.5) * 16, y: h.y - 6, vx: (Math.random() - 0.5) * 50, vy: -30 - Math.random() * 30, g: 220, size: 2.6, max: 0.5, color: kind === 'meal' ? '#C98B5E' : '#FF8FB8' });
    await wait(0.87);
  }
  w.showFood(null); X.eat = null;
  if (kind === 'meal') act.meal(); else act.snack();
  a.play('joy', { dur: 1.1 }); sfx('happy');
  const h = headXY(); fx.hearts(h.x, h.y, 4);
  fx.text(h.x, h.y - 14, T(kind === 'meal' ? 'Yum!' : 'Sweet!'), '#FFFFFF', TYPE.head, '#C8553D');
  await wait(1.2);
  Home.busy = false; save();
}

async function cleanUp() {
  const p = G.s.pet, a = A(), w = X.world;
  Home.busy = true;
  await walk(a, 0, 0.15);
  w.bath(true); a.play('bath', { dur: 2.9 });
  for (let i = 0; i < 24; i++) {
    const b = bodyXY();
    fx.add({ type: 'bubble', x: b.x + (Math.random() - 0.5) * 60, y: b.y + (Math.random() - 0.3) * 40, vx: (Math.random() - 0.5) * 16, vy: -22 - Math.random() * 26, size: 5 + Math.random() * 9, max: 0.9 + Math.random() * 0.6 });
    if (i % 3 === 0) sfx('bubble');
    await wait(0.12);
  }
  w.bath(false);
  w.messes.forEach((m) => { if (m.visible) { const s = w.project(m.position); fx.sparks(s.x, s.y - 6, 7, '#BDEBFF'); } });
  act.clean();
  a.play('joy', { dur: 1.1 }); sfx('sparkle');
  const b = bodyXY(); fx.sparks(b.x, b.y - 10, 14, '#DFF6FF');
  toast(T('Squeaky clean!'), 'sparkle');
  await wait(1.2);
  Home.busy = false; save();
}

async function medicine() {
  const p = G.s.pet, a = A();
  if (!p.sick) { a.play('refuse'); sfx('deny'); toast(T('{name} feels fine', { name: petName() }), 'cross'); return; }
  Home.busy = true;
  const h0 = headXY(); fx.ring(h0.x, h0.y + 10, '#7BE495', 18);
  a.play('gulp'); sfx('gulp');
  await wait(1.35);
  act.medicine();
  a.play('joy', { dur: 1.2 }); sfx('heal');
  const h = headXY(); fx.sparks(h.x, h.y + 12, 16, '#9BF0B4'); fx.hearts(h.x, h.y, 3);
  toast(T('All better!'), 'cross');
  await wait(1.3);
  Home.busy = false; save();
}

async function spiritCare(kind) {
  const a = A();
  Home.busy = true;
  await walk(a, 0, 0.15);
  const pray = kind === 'pray', dur = pray ? 3.4 : 4.2;
  a.play(pray ? 'pray' : 'read', { dur });
  sfx(pray ? 'pray' : 'page');
  const n = pray ? 14 : 4;
  for (let i = 0; i < n; i++) {
    const b = bodyXY(), h = headXY();
    if (pray) {
      fx.add({ type: 'star', x: b.x + (Math.random() - 0.5) * 64, y: b.y + 8 + Math.random() * 16, vx: (Math.random() - 0.5) * 8, vy: -20 - Math.random() * 16, size: 4 + Math.random() * 4, max: 1.4, color: i % 3 ? '#FFE9A8' : '#E2C8FF', vr: 1.5 });
      await wait(dur / n);
    } else {
      await wait(dur / n * 0.6);
      sfx('page');
      fx.add({ type: 'faith', x: h.x + (i % 2 ? 24 : -24), y: h.y + 10, vx: i % 2 ? 8 : -8, vy: -18, size: 13, max: 1.4, grow: true });
      fx.sparks(b.x, b.y + 2, 5, '#FFF4DC');
      await wait(dur / n * 0.4);
    }
  }
  if (pray) act.pray(); else act.bible();
  a.play('joy', { dur: 1.1 }); sfx('heal');
  const h = headXY(); fx.sparks(h.x, h.y + 8, 14, '#E2C8FF'); fx.hearts(h.x, h.y, 3);
  fx.text(h.x, h.y - 14, T(pray ? 'Amen!' : 'Blessed!'), '#FFFFFF', TYPE.head, '#7A3FB8');
  await wait(1.2);
  Home.busy = false; save();
}

function sleepToggle() {
  const p = G.s.pet;
  if (p.asleep) {
    act.wakeUp();
    if (isNight(now())) toast(T('{name} is up, but still sleepy', { name: petName() }), 'moon', 2.6);
  } else {
    const kind = act.sleep();
    toast(kind === 'night' ? T('Good night, {name}', { name: petName() }) : T('Nap time'), 'moon');
  }
  save();
}

function startGame(kind) {
  const p = G.s.pet, a = A();
  if (p.needs.energy < 26) { a.play('refuse', { expr: 'tired' }); sfx('deny'); toast(T('{name} is too tired to play', { name: petName() }), 'bolt'); return; }
  Home.busy = true;
  const done = async (score) => {
    const quit = score == null;
    if (!quit) act.played(score);
    const w = X.world;
    w.setMode('room'); w.shot('home', true);
    for (const d of w.drops) d.visible = false;
    a.pos.set(0, 0, 0.15); a.vx = 0;
    if (quit) { a.play('idle'); Home.busy = false; return; }
    a.play('joy', { dur: 1.2 });
    sfx('happy');
    await wait(0.3);
    const h = headXY(); fx.hearts(h.x, h.y, 5);
    await wait(0.9);
    Home.busy = false; save();
  };
  ui.push(kind === 'catch' ? CatchGame(X, done) : RhythmGame(X, done));
}

async function arrival() {
  const w = X.world, s = G.s;
  Home.busy = true;
  w.setPet(null);
  w.basket.visible = true; w.blanket.visible = true; w.basket.rotation.set(0, 0, 0);
  w.focusT.set(0, 0, 0); w.shot('intro', true);
  ui.letterT = 1;
  X.caption = T(s.lineage.length ? 'A new basket has arrived…' : 'Someone left a basket at your door…');
  await wait(0.6);
  await pressCenter();
  X.caption = null;
  X.shake = 1.3; sfx('pop');
  await wait(0.5); sfx('pop');
  await wait(0.8);
  newPet();
  syncWorld();
  const a = A();
  a.pos.set(0, 0, 0.2); a.baseY = 0.12; a.play('pop');
  w.blanket.visible = false;
  ui.flash = 0.7; fx.confetti(70); sfx('fanfare');
  const baby = T(SPECIES[s.pet.species].baby);
  banner(T('A {baby} arrived!', { baby, Baby: cap(baby) }), T('Generation {n}', { n: s.pet.gen }), 3.4);
  await wait(1.5);
  w.shot('close');
  a.play('wave', { dur: 1.6, expr: 'happy' });
  await wait(1.9);
  const b = w.project(w.basket.position); fx.sparks(b.x, b.y - 8, 12, '#FFE9A8');
  w.basket.visible = false; a.baseY = 0;
  ui.letterT = 0;
  Home.busy = false; save();
}

async function growSeq() {
  const p = G.s.pet, w = X.world;
  let a = A();
  Home.busy = true;
  await walk(a, 0, 0.15);
  w.shot('close'); ui.letterT = 1;
  a.play('still', { expr: 'wow' }); sfx('grow');
  for (let i = 0; i < 12; i++) {
    const b = bodyXY(), ang = i * 0.9;
    fx.add({ type: 'star', x: b.x + Math.cos(ang) * 44, y: b.y + Math.sin(ang) * 30, vx: -Math.cos(ang) * 60, vy: -Math.sin(ang) * 40, size: 9, max: 0.7, color: '#FFE08A', vr: 6 });
    await wait(0.08);
  }
  ui.flash = 1;
  p.grew = false;
  syncWorld();
  a = A(); a.pos.set(0, 0, 0.15); a.play('pop');
  fx.confetti(50); sfx('fanfare');
  banner(T('{name} grew up!', { name: petName() }), T(p.stage === 2 ? 'Now an adult {species}' : 'Now a young {species}', { species: T(SPECIES[p.species].name).toLowerCase() }), 3.2);
  await wait(2.8);
  ui.letterT = 0; w.shot('home');
  Home.busy = false; save();
}

async function farewell() {
  const p = G.s.pet, w = X.world, a = A();
  Home.busy = true;
  await new Promise((r) => ui.push(Confirm({
    title: T('Time to say goodbye'), single: true, yes: T('Goodbye'), ic: 'tree',
    msg: T('{name} has grown up happy and is ready to join the Family Tree.', { name: petName() }), onYes: r, onNo: r,
  })));
  await walk(a, 0, 0.15);
  w.shot('close'); ui.letterT = 1;
  a.play('wave', { dur: 3.2, expr: 'happy' }); sfx('bye');
  for (let i = 0; i < 6; i++) { const h = headXY(); fx.hearts(h.x, h.y, 2); await wait(0.5); }
  const b = bodyXY(); fx.sparks(b.x, b.y, 22, '#FFE9A8'); ui.flash = 0.9; sfx('sparkle');
  const entry = retirePet();
  w.setPet(null);
  await wait(0.5);
  ui.letterT = 0; w.shot('home');
  await new Promise((r) => ui.push(FarewellCard(entry, r)));
  Home.busy = false;
}

function greet() {
  const a = A(); if (!a || a.action !== 'idle') return;
  a.play('joy', { dur: 1.3 }); sfx('happy');
  const h = headXY(); fx.hearts(h.x, h.y, 5);
  toast(T('{name} missed you!', { name: petName() }), 'heart', 2.6);
}

const booLog = [];
function boo() {
  const a = A(), p = G.s.pet;
  if (!a || !p) return;
  const h = headXY();
  if (p.asleep) {
    if (a.action !== 'sleep') return;
    a.opts.stir = a.at; sfx('mumble');
    for (let i = 0; i < 3; i++) fx.add({ type: 'z', x: h.x + 6 + i * 5, y: h.y - i * 4, vx: 14 + i * 6, vy: -24 - i * 8, size: 11 + i * 2, max: 1.2, grow: true });
    return;
  }
  const free = ['idle', 'walk', 'stroke'].includes(a.action);
  const reacting = ['startle', 'cower', 'laugh'].includes(a.action);
  if (!free && !reacting) return;
  const t = ui.t;
  while (booLog.length && t - booLog[0] > 12) booLog.shift();
  booLog.push(t);
  if (!free && booLog.length <= 4) return;
  const bang = (dy = 0) => {
    fx.add({ type: 'text', text: '!', x: h.x + 28, y: h.y - 16 + dy, vy: -12, size: 24, max: 0.9, grow: true, color: '#FFE08A', stroke: '#5B3A1E', rot: 0.2 });
    fx.ring(h.x, h.y + 10, '#FFFFFF', 26);
  };
  const ha = (n, big) => {
    for (let i = 0; i < n; i++) {
      const s = i % 2 ? 1 : -1;
      wait(i * 0.19).then(() => {
        const q = headXY();
        fx.add({ type: 'text', text: big && i % 3 === 2 ? 'HA!' : 'ha', x: q.x + s * (14 + Math.random() * 10), y: q.y + 4, vx: s * 14, vy: -26, size: big ? TYPE.head : TYPE.body, max: 1, grow: true, color: '#FFFFFF', stroke: '#FF6B9A', rot: s * 0.2 });
      });
    }
  };
  if (p.sick) {
    sfx('eek'); a.play('startle', { big: 0.25, dur: 0.9 }, () => a.play('idle'));
    return;
  }
  if (booLog.length > 4) {
    act.boo(true); booLog.length = 0;
    sfx('huff'); a.play('huff', { face: Math.random() < 0.5 ? 0.85 : -0.85 });
    fx.add({ type: 'vein', x: h.x + 16, y: h.y + 2, size: 13, max: 1.6, grow: true, rot: 0.2 });
    for (let i = 0; i < 3; i++) fx.add({ type: 'puff', x: h.x - 12 - i * 4, y: h.y + 20, vx: -30 - i * 10, vy: -6, size: 10 + i * 3, max: 0.7, drag: 2 });
    return;
  }
  sfx('boo');
  act.boo(false);
  const r = Math.random();
  if (r < 0.22) {
    sfx('eek'); a.play('cower', {}, () => { sfx('giggle'); ha(3); a.play('laugh', { dur: 1.6 }); });
    fx.add({ type: 'text', text: '!!', x: h.x + 28, y: h.y - 14, vy: -10, size: 20, max: 0.8, grow: true, color: '#BFE3F2', stroke: '#2B4C7E' });
  } else if (r < 0.45) {
    bang(); a.play('startle', { dur: 0.9 }, () => { sfx('bigLaugh'); ha(6, true); a.play('laugh', { big: true, dur: 2.4 }); });
  } else {
    bang(); a.play('startle', {}, () => { sfx('giggle'); ha(3); a.play('laugh', { dur: 1.7 }); });
  }
}

export const Home = {
  busy: false, hintT: 6, zT: 0, greeted: false, wanderT: 4, hudA: 1, strokeN: 0,
  hints() {
    if (this.busy) return X.press ? [['center', 'Open']] : null;
    const p = G.s.pet; if (!p) return null;
    return p.asleep ? [['center', 'Care'], ['menu', 'Menu']] : [['wheel', 'Pet'], ['center', 'Care'], ['play', 'Boo!'], ['menu', 'Menu']];
  },
  edges() { const p = G.s.pet; return p && p.name && !this.busy ? { left: 'hanger', right: 'shop' } : null; },
  hintA() { return X.press ? 1 : clamp(this.hintT); },
  resume() { this.hintT = 6; },
  input(e) {
    this.hintT = 6;
    if (X.press && e.type === 'btn' && e.b === 'center') { const r = X.press; X.press = null; sfx('select'); r(); return; }
    const p = G.s.pet;
    if (!p || this.busy) return;
    if (e.type === 'wheel') {
      const a = A(); if (!a) return;
      this.strokeN++;
      const h = headXY();
      if (p.asleep) { if (this.strokeN % 4 === 0) { fx.hearts(h.x, h.y, 1); sfx('heart'); } return; }
      if (a.action !== 'idle' && a.action !== 'stroke' && a.action !== 'walk') return;
      act.stroke();
      if (a.action === 'stroke') a.opts.hold = a.at + 0.9; else a.play('stroke', { hold: 0.9 });
      if (this.strokeN % 3 === 0) { fx.hearts(h.x, h.y + 4, 1); sfx('heart'); }
    } else if (e.b === 'center') { sfx('open'); ui.push(Ring()); }
    else if (e.b === 'menu') { sfx('open'); ui.push(MenuList()); }
    else if (e.b === 'play') boo();
    else if (e.b === 'prev') { sfx('swoosh'); ui.push(Catalog('wardrobe')); }
    else if (e.b === 'next') { sfx('swoosh'); ui.push(Catalog('shop')); }
  },
  update(dt, top) {
    const w = X.world, p = G.s.pet;
    this.hintT -= dt;
    this.hudA += ((top && !X.caption && ui.letterT < 0.5 ? 1 : 0) - this.hudA) * (1 - Math.exp(-dt * 9));
    if (X.eat) { X.eat.t += dt; w.eatProgress(X.eat.t / X.eat.dur); }
    if (X.shake > 0) { X.shake -= dt; w.basket.rotation.z = Math.sin(X.shake * 34) * 0.09 * Math.min(1, X.shake * 2); w.basket.position.y = Math.abs(Math.sin(X.shake * 17)) * 0.05; }
    if (!top || this.busy || w.mode !== 'room') return;
    if (!p) { arrival(); return; }
    if (!p.name) { ui.push(NameEntry({ first: true })); return; }
    const a = A();
    if (!p.asleep) {
      const pd = takePending();
      if (pd) { ui.push(Payout(pd)); return; }
      if (p.grew) { growSeq(); return; }
      if (p.retireReady) { farewell(); return; }
      if (!this.greeted) { this.greeted = true; if (G.away > 4 * HOUR) { greet(); return; } }
      if (a && a.action === 'idle' && !p.sick) {
        this.wanderT -= dt;
        if (this.wanderT < 0) {
          this.wanderT = 5 + Math.random() * 7;
          a.walkTo((Math.random() - 0.5) * 2.3, -0.2 + Math.random() * 1.0);
        }
      }
    } else if (a && a.action === 'sleep') {
      this.zT -= dt;
      if (this.zT < 0) {
        this.zT = 1.15;
        const h = headXY();
        fx.add({ type: 'z', x: h.x + 10, y: h.y + 2, vx: 9, vy: -15, size: 12, max: 1.8, grow: true });
      }
    }
  },
  draw(c) {
    const p = G.s.pet, w = X.world, a = A();
    const top = ui.top() === this;
    if (p && w.mode === 'room' && this.hudA > 0.3) {
      c.save(); c.strokeStyle = 'rgba(122,92,58,.75)'; c.lineWidth = 1.4; c.lineCap = 'round';
      for (const m of w.messes) {
        if (!m.visible) continue;
        v3.copy(m.position); v3.y = 0.42; const s = w.project(v3);
        for (const dx of [-5, 0, 5]) {
          c.beginPath();
          for (let i = 0; i <= 6; i++) { const yy = s.y - i * 2.2 - ((ui.t * 6 + dx) % 4); const xx = s.x + dx + Math.sin(i * 1.3 + ui.t * 4 + dx) * 1.6; if (i) c.lineTo(xx, yy); else c.moveTo(xx, yy); }
          c.stroke();
        }
      }
      c.restore();
    }
    if (p && a && top && !this.busy && !p.asleep && this.hudA > 0.5) {
      const lows = NEEDS.filter((k) => (k === 'health' ? p.sick : p.needs[k] < 45));
      if (lows.length) {
        const k = lows[Math.floor(ui.t / 2.4) % lows.length], info = NEED_INFO[k];
        const h = headXY();
        const bx = clamp(h.x + 30, 20, W - 20), by = Math.max(46, h.y - 6) + Math.sin(ui.t * 2.4) * 2;
        c.fillStyle = TH.shade; circ(c, bx, by + 2, 15); c.fill();
        c.fillStyle = TH.edge; circ(c, bx, by, 15); c.fill(); circ(c, bx - 15, by + 12, 4.4); c.fill(); circ(c, bx - 21, by + 18, 2.6); c.fill();
        c.fillStyle = TH.panel; circ(c, bx, by, 13.4); c.fill(); circ(c, bx - 15, by + 12, 3.1); c.fill(); circ(c, bx - 21, by + 18, 1.5); c.fill();
        icon(c, info.icon, bx, by, 16 + Math.sin(ui.t * 5) * 1.2, info.color, k === 'happy' ? '#FFFFFF' : TH.panel);
      }
    }
    if (X.caption) {
      const pulse = 0.75 + Math.sin(ui.t * 4) * 0.25;
      const lines = wrap(c, X.caption, 296, TYPE.body);
      lines.forEach((l, i) => txt(c, l, W / 2, 205 - (lines.length - 1 - i) * 18, { align: 'center', color: '#FFFFFF', stroke: 'rgba(40,24,14,.9)', sw: 4 }));
      if (X.press) { c.globalAlpha = pulse; c.globalAlpha = 1; }
    }
    drawHud(c, this.hudA);
  },
};

function drawHud(c, a) {
  const s = G.s, p = s.pet;
  if (!p || !p.name || a < 0.02) return;
  c.save();
  c.globalAlpha = a;
  c.translate(0, (1 - a) * -10);
  const nw = tw(c, p.name, TYPE.body);
  const pw = Math.ceil(nw + 40);
  panel(c, 6, 6, pw, 24, { r: 12 });
  c.fillStyle = TH.accent; circ(c, 19, 18, 8.5); c.fill();
  icon(c, 'paw', 19, 18, 12, TH.accentInk);
  txt(c, p.name, 33, 18.5, { size: TYPE.body });
  const st = T(STAGE_LABEL[p.stage]).toUpperCase();
  const sw = Math.ceil(tw(c, st, TYPE.micro) + 16);
  chip(c, 9, 34, sw, 16, TH.accent2, { shadow: TH.shade });
  txt(c, st, 9 + sw / 2, 42.5, { size: TYPE.micro, align: 'center', on: TH.accent2, ls: 0.3 });
  const bw = batteryTag(c, 314, 6, { right: true });
  const t = now(), night = hourOf(t) >= 19 || hourOf(t) < 6, time = fmtTime(t);
  const tw0 = Math.max(tw(c, time, TYPE.body), ...['00:00', '08:88', '22:22'].map((z) => tw(c, z, TYPE.body)));
  const w = Math.ceil(26 + tw0 + 10);
  const x = Math.round(Math.max(6 + pw + 6, Math.min((W - w) / 2, 314 - bw - 6 - w)));
  panel(c, x, 6, w, 24, { r: 12 });
  icon(c, night ? 'moon' : 'sun', x + 14, 17.5, 15, night ? '#8E7CF0' : '#FFB01F', null);
  txt(c, time, x + 26 + tw0 / 2, 18.5, { size: TYPE.body, align: 'center' });
  c.restore();
}

function Ring() {
  const p = G.s.pet;
  const t = now();
  const items = [
    { id: 'status', ic: 'status', label: T('Status'), sub: T('How is {name}?', { name: petName() }), col: '#F7B801' },
    { id: 'feed', ic: 'bowl', label: T('Feed'), sub: T('Meal or snack'), col: '#FF9F43' },
    { id: 'play', ic: 'ball', label: T('Play'), sub: T('Mini-games'), col: '#FF6B9A' },
    { id: 'clean', ic: 'bubbles', label: T('Clean'), sub: T('Bath and tidy up'), col: '#3DB8F5' },
    { id: 'med', ic: 'pill', label: T('Medicine'), sub: T(p.sick ? 'Feeling unwell' : 'Not needed right now'), col: '#4CC97B' },
    { id: 'spirit', ic: 'faith', label: T('Spirit'), sub: T('Pray or read the Bible'), col: '#A55BE0' },
    { id: 'sleep', ic: 'moon', label: T(p.asleep ? 'Wake up' : canTuck(t) ? 'Bedtime' : 'Nap'), sub: T(p.asleep ? 'Gently wake' : canTuck(t) ? 'Tuck in for the night' : 'A short rest'), col: '#8E7CF0' },
  ];
  const n = items.length;
  return {
    sel: 0, bump: 0, hints: [['wheel', 'Choose'], ['center', 'OK'], ['menu', 'Back']],
    input(e) {
      if (e.type === 'wheel') { this.sel = (this.sel + e.d + n) % n; this.bump = 0; sfx('tick'); return; }
      if (e.b === 'menu') { sfx('back'); ui.pop(); return; }
      if (e.b !== 'center') return;
      const it = items[this.sel];
      if (p.asleep && it.id !== 'sleep' && it.id !== 'status') { sfx('deny'); toast(T('Shh… {name} is sleeping', { name: petName() }), 'moon'); return; }
      sfx('select');
      ui.pop();
      if (it.id === 'feed') ui.push(Choice(T('Feed'), [
        { ic: 'bowl', col: '#FF9F43', label: T('Meal'), sub: T('Fills the tummy'), go: () => feed('meal') },
        { ic: 'donut', col: '#E9B872', col2: '#FF8FB8', label: T('Snack'), sub: T('A happy treat'), go: () => feed('snack') },
      ]));
      else if (it.id === 'play') ui.push(Choice(T('Play'), [
        { ic: 'apple', col: '#FF5A5F', label: T('Catch'), sub: T('Turn to move'), go: () => startGame('catch') },
        { ic: 'note', col: '#8E7CF0', label: T('Rhythm'), sub: T('Tap on the beat'), go: () => startGame('rhythm') },
      ]));
      else if (it.id === 'spirit') ui.push(Choice(T('Spirit'), [
        { ic: 'pray', col: '#A55BE0', label: T('Pray'), sub: T('A quiet prayer'), go: () => spiritCare('pray') },
        { ic: 'bible', col: '#8E2D3A', label: T('Bible'), sub: T('Read a story'), go: () => spiritCare('bible') },
      ]));
      else if (it.id === 'clean') cleanUp();
      else if (it.id === 'med') medicine();
      else if (it.id === 'sleep') sleepToggle();
      else ui.push(Status());
    },
    update(dt) { this.bump += dt; },
    draw(c, v) {
      c.fillStyle = `rgba(32,18,40,${0.3 * v})`; c.fillRect(0, 0, W, H);
      const cx = 160, cy = 88;
      for (let i = 0; i < n; i++) {
        const it = items[i], on = i === this.sel;
        const k = ease.back(prog(this.t, i * 0.035, 0.3)) * (this.out >= 0 ? v : 1);
        const ang = -Math.PI / 2 + (i / n) * Math.PI * 2;
        const x = cx + Math.cos(ang) * 106 * k, y = cy + Math.sin(ang) * 58 * k;
        const pop = on ? 1 + ease.back(prog(this.bump, 0, 0.22)) * 0.28 : 1;
        const r = 16.5 * pop * Math.max(0.01, k);
        c.globalAlpha = clamp(k * 1.4);
        c.fillStyle = TH.shade; circ(c, x, y + 2.5, r); c.fill();
        if (on) {
          c.strokeStyle = 'rgba(255,255,255,.9)'; c.lineWidth = 2; circ(c, x, y, r + 2.5 + Math.sin(ui.t * 6) * 1.2); c.stroke();
          c.fillStyle = it.col; circ(c, x, y, r); c.fill();
          c.fillStyle = 'rgba(255,255,255,.22)'; c.beginPath(); c.ellipse(x, y - r * 0.42, r * 0.72, r * 0.42, 0, 0, 7); c.fill();
          icon(c, it.ic, x, y, r * 1.2, '#FFFFFF', it.col);
        } else {
          c.fillStyle = TH.edge; circ(c, x, y, r); c.fill();
          c.fillStyle = TH.panel; circ(c, x, y - 0.6, r - 1.6); c.fill();
          icon(c, it.ic, x, y, r * 1.15, it.col, TH.panel);
        }
        c.globalAlpha = 1;
      }
      const it = items[this.sel];
      const k = ease.back(prog(this.t, 0.12, 0.3)) * v;
      c.save(); c.translate(160, 193); c.scale(k, k); c.globalAlpha = clamp(k);
      const lw = Math.max(tw(c, it.label, TYPE.head), tw(c, it.sub, TYPE.small)) + 36;
      panel(c, -lw / 2, -20, lw, 40, { r: 14 });
      txt(c, it.label, 0, -7.5, { size: TYPE.head, align: 'center' });
      txt(c, it.sub, 0, 10.5, { size: TYPE.small, align: 'center', color: TH.soft });
      c.restore();
    },
  };
}

function Choice(title, opts) {
  return {
    sel: 0, bump: 0, hints: [['wheel', 'Choose'], ['center', 'OK'], ['menu', 'Back']],
    input(e) {
      if (e.type === 'wheel') { const s = clamp(this.sel + e.d, 0, opts.length - 1); if (s !== this.sel) { this.sel = s; this.bump = 0; sfx('tick'); } return; }
      if (e.b === 'menu') { sfx('back'); ui.pop(); return; }
      if (e.b === 'center') { sfx('select'); ui.pop(); opts[this.sel].go(); }
    },
    update(dt) { this.bump += dt; },
    draw(c, v) {
      c.fillStyle = `rgba(32,18,40,${0.3 * v})`; c.fillRect(0, 0, W, H);
      const k0 = ease.back(prog(this.t, 0, 0.3)) * (this.out >= 0 ? v : 1);
      c.save(); c.translate(160, 26); c.scale(k0, k0); ribbon(c, 0, -12, title, { minW: 110 }); c.restore();
      const cw = 126, gap = 10, total = opts.length * cw + (opts.length - 1) * gap;
      opts.forEach((o, i) => {
        const on = i === this.sel;
        const k = ease.back(prog(this.t, 0.05 + i * 0.06, 0.32)) * (this.out >= 0 ? v : 1);
        const x = 160 - total / 2 + i * (cw + gap) + cw / 2, y = 134 + (1 - k) * 30 - (on ? 5 + ease.back(prog(this.bump, 0, 0.25)) * 3 : 0);
        c.save(); c.translate(x, y); c.globalAlpha = clamp(k * 1.3);
        const s = on ? 1.05 : 0.96; c.scale(s, s);
        panel(c, -cw / 2, -56, cw, 112, { r: 16, edge: on ? TH.accent : TH.edge });
        if (on) { c.strokeStyle = TH.accent; c.lineWidth = 2; rr(c, -cw / 2 + 0.5, -55.5, cw - 1, 109, 15.5); c.stroke(); }
        c.fillStyle = on ? o.col : TH.track; circ(c, 0, -23, 25); c.fill();
        c.fillStyle = 'rgba(255,255,255,.2)'; c.beginPath(); c.ellipse(0, -33, 18, 10, 0, 0, 7); c.fill();
        icon(c, o.ic, 0, -23 + (on ? Math.sin(ui.t * 5) * 1.5 : 0), 34, on ? (o.col2 ? o.col : '#FFFFFF') : o.col, o.col2 || (on ? o.col : TH.panel));
        txt(c, o.label, 0, 18, { size: TYPE.head, align: 'center' });
        txt(c, o.sub, 0, 38, { size: TYPE.small, align: 'center', color: TH.soft });
        c.restore();
      });
    },
  };
}

function MenuList() {
  const items = [
    { ic: 'tree', label: 'Family Tree', go: () => ui.push(FamilyTree()) },
    { ic: 'gear', label: 'Settings', go: () => ui.push(Settings()) },
  ];
  return {
    sel: 0, selY: 0, bump: 0, cov: 0, hints: [['wheel', 'Choose'], ['center', 'Open'], ['menu', 'Back']],
    input(e) {
      if (e.type === 'wheel') { const s = clamp(this.sel + e.d, 0, items.length - 1); if (s !== this.sel) { this.sel = s; this.bump = 0; sfx('tick'); } return; }
      if (e.b === 'menu') { sfx('back'); ui.pop(); return; }
      if (e.b === 'center') { sfx('select'); items[this.sel].go(); }
    },
    update(dt, top) {
      this.bump += dt; this.selY += (this.sel - this.selY) * (1 - Math.exp(-dt * 22));
      this.cov += ((top ? 0 : 1) - this.cov) * (1 - Math.exp(-dt * 16));
    },
    draw(c, v) {
      const k = ease.out(v) * (1 - this.cov);
      c.fillStyle = `rgba(32,18,40,${0.32 * v * (1 - this.cov * 0.6)})`; c.fillRect(0, 0, W, H);
      if (this.cov > 0.98) return;
      const x = -156 * (1 - k);
      const rh = 34, pw = 188;
      panel(c, x - 14, 8, pw, 58 + items.length * rh, { r: 16 });
      c.fillStyle = TH.accent; circ(c, x + 25, 29, 12); c.fill();
      icon(c, 'paw', x + 25, 29, 16, TH.accentInk);
      txt(c, T('MENU'), x + 44, 29.5, { size: TYPE.head, ls: 1.5 });
      fillRR(c, x + 10, 46, pw - 34, 1.5, 1, TH.edge);
      const y0 = 54;
      chip(c, x + 6, y0 + this.selY * rh + 1.5, pw - 26, rh - 3, TH.accent, { r: 12, shadow: TH.shade });
      items.forEach((it, i) => {
        const on = i === this.sel, y = y0 + i * rh + rh / 2;
        const dx = on ? ease.back(prog(this.bump, 0, 0.25)) * 4 : 0;
        icon(c, it.ic, x + 26 + dx, y, 20, on ? TH.accentInk : TH.accent, on ? TH.accent : TH.panel);
        txt(c, T(it.label), x + 46 + dx, y + 0.5, { size: TYPE.body, ...(on ? { on: TH.accent } : null) });
        if (on) icon(c, 'chevR', x + pw - 34 + Math.sin(ui.t * 6) * 1.2, y, 11, TH.accentInk);
      });
      batteryTag(c, 314 + (1 - k) * 80, 6, { right: true });
    },
  };
}

function Status() {
  return {
    hints: [['menu', 'Back']],
    enter() { X.world.shot('side'); },
    exit() { X.world.shot('home'); },
    input(e) { if (e.type === 'btn' && (e.b === 'menu' || e.b === 'center')) { sfx('back'); ui.pop(); } },
    draw(c, v) {
      const p = G.s.pet; if (!p) return;
      const w = 198, k = ease.out(v), x = 116 + (1 - k) * 220;
      panel(c, x, 6, w, 208, { r: 14 });
      txt(c, p.name, x + 12, 22.5, { size: TYPE.head });
      const life = lifespan(), dayS = T(life.manual ? 'Day {n}' : 'Day {n}/{total}', { n: ageDays(), total: life.days });
      const dw = Math.ceil(tw(c, dayS, TYPE.micro) + 14);
      chip(c, x + w - dw - 10, 14, dw, 17, TH.accent2);
      txt(c, dayS, x + w - 10 - dw / 2, 23, { size: TYPE.micro, align: 'center', on: TH.accent2 });
      fillRR(c, x + 10, 37, w - 20, 1.5, 1, TH.edge);
      const good = goodNeeds(p);
      const lw = Math.max(...NEEDS.map((kk) => tw(c, T(NEED_INFO[kk].label), TYPE.body)));
      const bx = x + 32 + Math.ceil(lw) + 8, bw = x + w - 26 - bx;
      NEEDS.forEach((key, i) => {
        const info = NEED_INFO[key], y = 52 + i * 24, val = p.needs[key];
        const a = ease.out(prog(this.t, 0.08 + i * 0.05, 0.4));
        icon(c, info.icon, x + 20, y, 16, info.color, TH.panel);
        txt(c, T(info.label), x + 32, y + 0.5, { size: TYPE.body });
        const by = y - 4.5;
        fillRR(c, bx, by, bw, 9, 4.5, TH.track);
        const col = good[key] ? info.color : val >= 40 ? '#F7A440' : '#F2667A';
        fillRR(c, bx, by, Math.max(9, bw * (val / 100) * a), 9, 4.5, col);
        fillRR(c, bx + 2.5, by + 1.5, Math.max(4, bw * (val / 100) * a - 5), 2.5, 1.2, 'rgba(255,255,255,.35)');
        c.fillStyle = TH.panel; c.fillRect(bx + bw * (GOOD / 100) - 0.75, by, 1.5, 9);
        if (good[key]) icon(c, 'check', x + w - 15, y, 13, '#2FAE5F');
        else { c.fillStyle = TH.track; circ(c, x + w - 15, y, 3.5); c.fill(); }
      });
      fillRR(c, x + 10, 185, w - 20, 1.5, 1, TH.edge);
      txt(c, T('Bond'), x + 12, 200, { size: TYPE.body });
      hearts(c, x + 20 + tw(c, T('Bond'), TYPE.body), 200, Math.round(p.bond / 20), 5, 14);
    },
  };
}

const STOP_ORDER = ['room', 'clothes', 'acc', 'hud'];
const CAT_INFO = Object.fromEntries(CATS.map((c) => [c.id, c]));
const ROWS = 5;

function Catalog(mode) {
  const shop = mode === 'shop';
  const inward = shop ? 'prev' : 'next', outward = shop ? 'next' : 'prev';
  const S = {
    i: 0, sel: 0, scroll: 0, bump: 0, list: [], shake: 0, nudge: 0, swapT: 1, swapDir: 0, mem: {},
    hints: [['wheel', 'Choose'], ['center', 'OK'], ['menu', 'Back']],
    get cat() { return STOP_ORDER[this.i]; },
    get key() { return `${mode}:${this.cat}`; },
    edges() {
      const out = STOP_ORDER[this.i + 1] ? CAT_INFO[STOP_ORDER[this.i + 1]].icon : null;
      const inn = this.i > 0 ? CAT_INFO[STOP_ORDER[this.i - 1]].icon : 'house';
      return shop ? { left: inn, right: out } : { left: out, right: inn };
    },
    build() {
      this.list = ITEMS.filter((i) => i.cat === this.cat && (shop ? i.price > 0 : G.s.owned[i.id]));
      this.sel = clamp(this.sel, 0, Math.max(0, this.list.length - 1));
      this.preview();
    },
    preview() {
      const it = this.list[this.sel];
      X.preview = it ? { [it.slot]: it.id } : null;
      X.world.shot(it && ['plant', 'wall', 'furn'].includes(it.slot) ? it.slot : this.key);
    },
    walkPet() {
      const a = A(), p = G.s.pet;
      if (!a || !p || p.asleep || p.sick) return;
      const spot = X.world.stops[this.key].pet;
      if (spot) a.walkTo(spot.x, spot.z, null, 2.1);
      else if (Math.abs(a.pos.x) > 1.5 || a.action === 'walk') a.walkTo(shop ? 0.5 : -0.5, 0.15, null, 2.1);
    },
    go(d) {
      this.mem[this.i] = this.sel;
      this.i += d; this.sel = this.mem[this.i] || 0; this.scroll = Math.max(0, this.sel - 2);
      this.swapT = 0; this.swapDir = (d > 0) === shop ? 1 : -1;
      this.bump = 0; sfx('swoosh'); this.build(); this.walkPet();
    },
    enter() { X.world.station = mode; this.build(); this.walkPet(); },
    resume() { this.build(); },
    exit() {
      X.preview = null; X.world.station = null; X.world.shot('home');
      const a = A(), p = G.s.pet;
      if (a && p && !p.asleep && (a.action === 'walk' || a.action === 'idle')) a.walkTo((Math.random() - 0.5) * 0.8, 0.15, null, 2.1);
    },
    input(e) {
      const s = G.s;
      if (e.type === 'wheel') {
        const n = clamp(this.sel + e.d, 0, Math.max(0, this.list.length - 1));
        if (n !== this.sel) { this.sel = n; this.bump = 0; sfx('tick'); this.preview(); }
        return;
      }
      if (e.b === 'menu') { sfx('back'); ui.pop(); return; }
      if (e.b === inward) { if (this.i === 0) { sfx('swoosh'); ui.pop(); } else this.go(-1); return; }
      if (e.b === outward) { if (this.i < STOP_ORDER.length - 1) this.go(1); else { sfx('deny'); this.nudge = 0.3; } return; }
      if (e.b !== 'center') return;
      const it = this.list[this.sel]; if (!it) return;
      if (!s.owned[it.id]) {
        if (s.coins < it.price) { sfx('deny'); this.shake = 0.35; toast(T('You need {n} more coins', { n: it.price - s.coins }), 'coin'); return; }
        sfx('select');
        ui.push(Confirm({
          title: T(it.name), ic: 'bag', yes: T('Buy'), no: T('Cancel'), price: it.price,
          msg: T('Buy this for {n} coins?', { n: it.price }),
          onYes: () => {
            s.coins -= it.price; s.owned[it.id] = true; s.equip[it.slot] = it.id; save();
            sfx('coin'); fx.coins(250, 30, 8); fx.sparks(70, 110, 12, '#FFE08A');
            toast(T('{item} is yours!', { item: T(it.name) }), 'gift');
            const a = A(); if (a && a.action === 'idle' && it.cat !== 'room' && it.cat !== 'hud') a.play('joy', { dur: 0.9 });
          },
        }));
        return;
      }
      if (s.equip[it.slot] === it.id) {
        if (OPTIONAL_SLOTS.includes(it.slot)) { s.equip[it.slot] = null; sfx('back'); } else { sfx('deny'); toast(T('Already in use'), 'check'); }
      } else { s.equip[it.slot] = it.id; sfx('select'); const p = bodyXY(); if (it.cat !== 'hud') fx.sparks(it.cat === 'room' ? 70 : p.x, it.cat === 'room' ? 110 : p.y - 10, 8, '#FFE08A'); }
      save();
    },
    update(dt) {
      this.bump += dt; this.shake = Math.max(0, this.shake - dt); this.nudge = Math.max(0, this.nudge - dt); this.swapT += dt;
      const target = clamp(this.sel - 2, 0, Math.max(0, this.list.length - ROWS));
      this.scroll += (target - this.scroll) * (1 - Math.exp(-dt * 16));
    },
    draw(c, v) {
      const s = G.s, k = ease.out(v), w = 204, cat = CAT_INFO[this.cat];
      const side = shop ? 1 : -1;
      const bump = Math.sin(this.nudge * 40) * this.nudge * 7 * side;
      const x = (shop ? W - 24 - w : 24) + side * (1 - k) * 210 + bump;
      const py = 20, ph = 194;
      c.save(); c.translate(0, -(1 - k) * 40);
      if (shop) coinTag(c, 8 - (1 - k) * 60, 6, s.coins);
      c.restore();
      panel(c, x, py, w, ph, { r: 14 });
      ribbon(c, x + w / 2, 2 - (1 - k) * 40, T(shop ? 'SHOP' : 'WARDROBE'), { h: 22, minW: 110 });
      const n = STOP_ORDER.length;
      for (let j = 0; j < n; j++) {
        const idx = shop ? j : n - 1 - j, px = x + w - 14 - (n - 1 - j) * 9;
        if (idx === this.i) fillRR(c, px - 4.5, 37.5, 9, 6, 3, TH.accent); else { c.fillStyle = TH.track; circ(c, px, 40.5, 2.8); c.fill(); }
      }
      const sk = ease.out(clamp(this.swapT / 0.28)), sx0 = this.swapDir * (1 - sk) * 22;
      c.save(); rr(c, x + 3, py + 2, w - 6, ph - 4, 12); c.clip();
      c.globalAlpha *= 0.25 + 0.75 * sk; c.translate(sx0, 0);
      chip(c, x + 10, 28, 24, 24, TH.accent, { r: 12, shadow: TH.shade });
      icon(c, cat.icon, x + 22, 39.5, 16, TH.accentInk, TH.accent);
      txt(c, T(cat.label), x + 40, 40.5, { size: TYPE.head });
      fillRR(c, x + 10, 55.5, w - 20, 1.5, 1, TH.edge);
      const y0 = 59, rh = 26;
      c.save(); rr(c, x + 4, y0 - 1, w - 8, rh * ROWS + 2, 6); c.clip();
      if (!this.list.length) {
        const nl = wrap(c, T('Nothing here yet.'), w - 36, TYPE.body);
        nl.forEach((l, i) => txt(c, l, x + w / 2, y0 + 36 + i * 18, { align: 'center', color: TH.soft }));
        txt(c, T('Visit the Shop!'), x + w / 2, y0 + 44 + nl.length * 18, { align: 'center', color: TH.text });
      }
      this.list.forEach((item, i) => {
        const y = y0 + (i - this.scroll) * rh;
        if (y < y0 - rh || y > y0 + rh * ROWS) return;
        const on = i === this.sel, owned = !!s.owned[item.id], worn = s.equip[item.slot] === item.id;
        const sx = on ? Math.sin(this.shake * 60) * this.shake * 8 : 0;
        if (on) chip(c, x + 6 + sx, y + 1, w - 14, rh - 3, TH.accent, { r: 11, shadow: TH.shade });
        const cy = y + rh / 2 - 0.5;
        c.fillStyle = on ? 'rgba(255,255,255,.95)' : TH.edge; circ(c, x + 18 + sx, cy, 7); c.fill();
        c.fillStyle = item.sw; circ(c, x + 18 + sx, cy, 5.4); c.fill();
        c.fillStyle = 'rgba(255,255,255,.35)'; c.beginPath(); c.ellipse(x + 16.6 + sx, cy - 2.2, 2.4, 1.5, -0.5, 0, 7); c.fill();
        txt(c, T(item.name), x + 29 + sx, cy + 0.5, { ...(on ? { on: TH.accent } : null) });
        const rx = x + w - 13 + sx;
        if (worn) {
          chip(c, rx - 18, cy - 9, 18, 18, on ? '#FFFFFF' : '#2FAE5F', { gloss: false });
          icon(c, 'check', rx - 9, cy, 11, on ? TH.deep : '#FFFFFF');
        } else if (owned) {
          if (shop) icon(c, 'check', rx - 9, cy, 12, on ? TH.accentInk : TH.soft);
        } else {
          const ps = String(item.price), pw = tw(c, ps, TYPE.small);
          const poor = s.coins < item.price;
          txt(c, ps, rx, cy + 0.5, { size: TYPE.small, align: 'right', ...(on ? { on: TH.accent } : { color: poor ? '#C2364D' : TH.ink }) });
          icon(c, 'coin', rx - pw - 8, cy, 12);
        }
      });
      c.restore();
      if (this.list.length > ROWS) {
        const th = (rh * ROWS) * (ROWS / this.list.length), ty = y0 + (rh * ROWS - th) * (this.scroll / (this.list.length - ROWS));
        fillRR(c, x + w - 5.5, y0, 2.5, rh * ROWS, 1.2, TH.track);
        fillRR(c, x + w - 5.5, ty, 2.5, th, 1.2, TH.soft);
      }
      c.restore();
      fillRR(c, x + 10, y0 + rh * ROWS + 2, w - 20, 1.5, 1, TH.edge);
      const it = this.list[this.sel];
      if (it) {
        const owned = !!s.owned[it.id], worn = s.equip[it.slot] === it.id;
        const actS = !owned ? T('Buy for {n}', { n: it.price }) : T(worn ? (OPTIONAL_SLOTS.includes(it.slot) ? 'Take off' : 'In use') : it.cat === 'room' || it.cat === 'hud' ? 'Use this' : 'Put on');
        const fy = y0 + rh * ROWS + 11.5;
        c.strokeStyle = TH.soft; c.lineWidth = 1.5; circ(c, x + 18, fy, 5.5); c.stroke(); c.fillStyle = TH.soft; circ(c, x + 18, fy, 2.4); c.fill();
        txt(c, actS, x + 29, fy + 0.5, { color: TH.ink });
        txt(c, T(SLOT_LABEL[it.slot]), x + w - 12, fy + 0.5, { size: TYPE.small, align: 'right', color: TH.soft });
      }
    },
  };
  return S;
}

function FamilyTree() {
  const s = G.s, p = s.pet;
  const entries = s.lineage.map((e) => ({ ...e, stage: 'adult' }));
  if (p) entries.push({ current: true, name: p.name, species: p.species, coat: p.coat, gen: p.gen, stage: STAGES[p.stage], bond: p.bond, perfectDays: p.perfectDays, bornAt: p.bornAt, wear: { outfit: s.equip.outfit, hat: s.equip.hat, face: s.equip.face, neck: s.equip.neck } });
  const n = entries.length;
  const canRetire = () => p && lifespan().manual && p.stage === 2 && !p.asleep;
  return {
    sel: n - 1, pos: n - 1, bump: 0, opaque: true,
    hints() { const e = entries[this.sel]; return e && e.current && canRetire() ? [['wheel', 'Browse'], ['center', 'Say goodbye'], ['menu', 'Back']] : [['wheel', 'Browse'], ['menu', 'Back']]; },
    input(e) {
      if (e.type === 'wheel') { const k = clamp(this.sel + e.d, 0, n - 1); if (k !== this.sel) { this.sel = k; this.bump = 0; sfx('tick'); } return; }
      if (e.b === 'menu') { sfx('back'); ui.pop(); return; }
      if (e.b === 'center' && entries[this.sel].current && canRetire()) {
        sfx('select');
        ui.push(Confirm({
          title: T('Say goodbye to {name}?', { name: p.name }), ic: 'tree', yes: T('Yes'), no: T('Not yet'), def: 1,
          msg: T('{name} will join the Family Tree and a new animal will arrive.', { name: p.name }),
          onYes: () => { p.retireReady = true; ui.popTo(Home); },
        }));
      }
    },
    update(dt) { this.bump += dt; this.pos += (this.sel - this.pos) * (1 - Math.exp(-dt * 14)); },
    draw(c, v) {
      patternBG(c, ui.t, v);
      c.save(); c.globalAlpha = v;
      const k = ease.back(clamp(v));
      ribbon(c, 160, 6 - (1 - k) * 30, T('Family Tree'), { size: TYPE.title, h: 28, minW: 150 });
      const cy = 98;
      c.strokeStyle = '#B98558'; c.lineWidth = 4; c.lineCap = 'round';
      c.beginPath();
      for (let x = -10; x <= W + 10; x += 6) { const y = cy + 30 + Math.sin((x + this.pos * 78) * 0.045) * 3; if (x === -10) c.moveTo(x, y); else c.lineTo(x, y); }
      c.stroke();
      for (let i = -3; i <= n + 2; i++) {
        const lx = 160 + (i + 0.5 - this.pos) * 78, ly = cy + 30 + Math.sin((lx + this.pos * 78) * 0.045) * 3;
        if (lx < -20 || lx > W + 20) continue;
        c.fillStyle = i % 2 ? '#7CC96F' : '#9BDB8A';
        c.beginPath(); c.ellipse(lx, ly - 6, 7, 3.6, -0.7, 0, 7); c.fill();
        c.beginPath(); c.ellipse(lx + 7, ly + 5, 6, 3.2, 0.6, 0, 7); c.fill();
      }
      const order = entries.map((_, i) => i).sort((a, b) => Math.abs(b - this.pos) - Math.abs(a - this.pos));
      for (const i of order) {
        const e = entries[i], d = i - this.pos, x = 160 + d * 78;
        if (x < -50 || x > W + 50) continue;
        const near = clamp(1 - Math.abs(d));
        const r = lerp(22, 34, near) + (i === this.sel ? ease.back(prog(this.bump, 0, 0.25)) * 2 - 2 : 0);
        const y = cy - near * 6;
        c.fillStyle = TH.shade; circ(c, x, y + 3, r + 3.5); c.fill();
        c.fillStyle = i === this.sel ? TH.accent : TH.edge; circ(c, x, y, r + 3.5); c.fill();
        c.fillStyle = TH.panel; circ(c, x, y, r + 1.4); c.fill();
        const img = X.world.portrait(e);
        c.save(); circ(c, x, y, r); c.clip(); c.drawImage(img, x - r, y - r, r * 2, r * 2); c.restore();
        const g = `${e.gen}`;
        c.fillStyle = TH.accent2; circ(c, x - r * 0.78, y - r * 0.78, 9.5); c.fill();
        c.strokeStyle = TH.panel; c.lineWidth = 1.5; circ(c, x - r * 0.78, y - r * 0.78, 9.5); c.stroke();
        txt(c, g, x - r * 0.78, y - r * 0.78 + 0.5, { size: TYPE.micro, align: 'center', on: TH.accent2 });
        if (e.current) {
          const nw = Math.ceil(tw(c, T('NOW'), TYPE.micro) + 18);
          chip(c, x - nw / 2, y + r - 4, nw, 16, TH.accent, { shadow: TH.shade });
          txt(c, T('NOW'), x, y + r + 4.5, { size: TYPE.micro, align: 'center', on: TH.accent, ls: 0.4 });
        }
      }
      const e = entries[this.sel];
      if (e) {
        const y = 148 + (1 - k) * 60;
        panel(c, 16, y, 288, 66, { r: 14 });
        txt(c, e.name || '???', 30, y + 15, { size: TYPE.head });
        txt(c, T('{species} · Generation {n}', { species: T(SPECIES[e.species].name), n: e.gen }), 30, y + 33, { size: TYPE.small, color: TH.soft });
        const days = e.current ? ageDays(p) : Math.max(1, Math.round((e.retiredAt - e.bornAt) / DAY));
        txt(c, e.current ? T('Day {n} · {stage}', { n: days, stage: T(STAGE_LABEL[p.stage]) }) : tn(days, 'Lived {n} day', 'Lived {n} days'), 30, y + 51, { size: TYPE.small });
        hearts(c, 304 - 14 - 5 * 15 + 2, y + 15, Math.round(e.bond / 20), 5, 13);
        const perf = T('{n} perfect', { n: e.perfectDays }), pw = tw(c, perf, TYPE.small);
        icon(c, 'coin', 290 - pw - 10, y + 50, 14);
        txt(c, perf, 290, y + 51, { size: TYPE.small, align: 'right' });
        if (n === 1) txt(c, T('Your family tree starts here'), 160, y - 10, { size: TYPE.small, align: 'center', color: '#FFFFFF', stroke: 'rgba(60,34,16,.85)', sw: 3.5 });
      }
      c.restore();
    },
  };
}

function FarewellCard(entry, onDone) {
  return {
    hints: [['center', 'Continue']],
    enter() { fx.confetti(40); },
    input(e) { if (e.type === 'btn' && e.b === 'center') { sfx('select'); ui.pop(); onDone(); } },
    draw(c, v) {
      patternBG(c, ui.t, v);
      const k = ease.back(clamp(v));
      c.save(); c.globalAlpha = v; c.translate(160, 118); c.scale(0.7 + 0.3 * k, 0.7 + 0.3 * k);
      panel(c, -112, -96, 224, 192, { r: 16 });
      ribbon(c, 0, -110, T('Family Tree'), { size: TYPE.head, h: 24, minW: 130 });
      const r = 30, py = -54;
      c.fillStyle = TH.accent; circ(c, 0, py, r + 4); c.fill();
      c.fillStyle = TH.panel; circ(c, 0, py, r + 1.5); c.fill();
      const img = X.world.portrait({ ...entry, stage: 'adult' });
      c.save(); circ(c, 0, py, r); c.clip(); c.drawImage(img, -r, py - r, r * 2, r * 2); c.restore();
      txt(c, entry.name, 0, -8, { size: TYPE.title, align: 'center' });
      txt(c, T('{species} · Generation {n}', { species: T(SPECIES[entry.species].name), n: entry.gen }), 0, 12, { size: TYPE.small, align: 'center', color: TH.soft });
      const days = Math.max(1, Math.round((entry.retiredAt - entry.bornAt) / DAY));
      hearts(c, -40, 33, Math.round(entry.bond / 20), 5, 14);
      txt(c, tn(days, '{n} day together', '{n} days together'), 0, 54, { size: TYPE.small, align: 'center' });
      txt(c, T('{n} perfect', { n: entry.perfectDays }), 0, 73, { size: TYPE.small, align: 'center' });
      c.restore();
    },
  };
}

function shiftClock(delta) {
  const s = G.s, p = s.pet;
  s.settings.clockOffset += delta;
  s.lastSim += delta;
  if (p) { for (const k of ['bornAt', 'nextMess', 'napUntil', 'wokenUntil']) p[k] += delta; p.strokeWin.start += delta; if (p.booWin) p.booWin.start += delta; }
  if (s.pending) s.pending.payAt += delta;
  for (const e of s.lineage) { e.bornAt += delta; e.retiredAt += delta; }
}

function Settings() {
  const s = G.s, st = s.settings;
  const all = [
    { ic: 'speaker', label: 'Volume', kind: 'pips', min: 0, get: () => st.volume, adjust: (d) => { st.volume = clamp(st.volume + d, 0, 5); setVolume(st.volume); } },
    { ic: 'bright', label: 'Brightness', kind: 'pips', get: () => st.brightness, adjust: (d) => { st.brightness = clamp(st.brightness + d, 1, 5); } },
    {
      ic: 'globe', label: 'Language', kind: 'value', get: () => LANGS.find((l) => l.id === lang()).label,
      act: () => { const i = LANGS.findIndex((l) => l.id === lang()); st.lang = LANGS[(i + 1) % LANGS.length].id; X.world.relabel(); },
    },
    { ic: 'hourglass', label: 'Lifespan', kind: 'value', get: () => T(lifespan().label), act: () => { const i = LIFESPANS.findIndex((l) => l.id === st.lifespan); st.lifespan = LIFESPANS[(i + 1) % LIFESPANS.length].id; } },
    { ic: 'pencil', label: 'Pet name', kind: 'link', get: () => (s.pet ? s.pet.name : '-'), act: () => { if (s.pet) ui.push(NameEntry({ first: false })); } },
    { ic: 'clock', label: 'Set clock', kind: 'link', get: () => fmtTime(now()), act: () => ui.push(ClockEdit()) },
    {
      ic: 'trash', label: 'Reset lineage', kind: 'link', get: () => '', danger: true,
      act: () => ui.push(Confirm({
        title: T('Reset everything?'), ic: 'trash', yes: T('Erase'), no: T('Keep'), def: 1, danger: true,
        msg: T('This erases your pet, family tree, coins and items. It cannot be undone.'),
        onYes: () => { resetAll(); X.world.setPet(null); X.world.portraits.clear(); Home.greeted = true; ui.popTo(Home); },
      })),
    },
    { ic: 'code', label: 'Developer', kind: 'link', get: () => '', show: () => st.dev, act: () => ui.push(Developer()) },
  ];
  let rows = all.filter((r) => !r.show || r.show());
  return {
    sel: 0, selY: 0, bump: 0, adj: false, opaque: true, nx: 0, nxT: -9,
    hints() { return this.adj ? [['wheel', 'Adjust'], ['center', 'Done']] : [['wheel', 'Choose'], ['center', 'Change'], ['menu', 'Back']]; },
    input(e) {
      const r = rows[this.sel];
      if (this.adj) {
        if (e.type === 'wheel') { r.adjust(e.d); sfx('tick'); } else if (e.b === 'center' || e.b === 'menu') { this.adj = false; sfx('select'); save(); }
        return;
      }
      if (e.type === 'wheel') { const k = clamp(this.sel + e.d, 0, rows.length - 1); if (k !== this.sel) { this.sel = k; this.bump = 0; sfx('tick'); } return; }
      if (e.b === 'next') {
        this.nx = (ui.t - this.nxT < 1.5 ? this.nx : 0) + 1; this.nxT = ui.t;
        if (this.nx >= 3 && !st.dev) {
          st.dev = true; save();
          rows = all.filter((r) => !r.show || r.show());
          this.sel = rows.length - 1; this.bump = 0;
          sfx('sparkle'); toast(T('Developer mode on'), 'code');
        }
        return;
      }
      if (e.b === 'menu') { sfx('back'); save(); ui.pop(); return; }
      if (e.b === 'center') { sfx('select'); this.bump = 0; if (r.adjust) this.adj = true; else r.act(); save(); }
    },
    update(dt) { this.bump += dt; this.selY += (this.sel - this.selY) * (1 - Math.exp(-dt * 22)); },
    draw(c, v) {
      patternBG(c, ui.t, v);
      c.save(); c.globalAlpha = v;
      const k = ease.back(clamp(v));
      const rh = rows.length > 7 ? 22 : 24;
      const x = 20, w = 280, y0 = 35 + (1 - k) * 24;
      panel(c, x, y0 - 9, w, rows.length * rh + 16, { r: 14 });
      ribbon(c, 160, 2 - (1 - k) * 30, T('Settings'), { size: TYPE.title, h: 26, minW: 140 });
      chip(c, x + 6, y0 + this.selY * rh + 0.5, w - 12, rh - 1, TH.accent, { r: 11, shadow: TH.shade });
      rows.forEach((r, i) => {
        const on = i === this.sel, y = y0 + i * rh + rh / 2;
        const ink = on ? TH.accentInk : r.danger ? '#C2364D' : TH.ink;
        const dx = on ? ease.back(prog(this.bump, 0, 0.25)) * 3 : 0;
        icon(c, r.ic, x + 22 + dx, y, 16, on ? TH.accentInk : r.danger ? '#E0566B' : TH.accent, on ? TH.accent : TH.panel);
        txt(c, T(r.label), x + 40 + dx, y + 0.5, on ? { on: TH.accent } : { color: ink });
        const rx = x + w - 14, val = r.get();
        if (r.kind === 'toggle') {
          fillRR(c, rx - 34, y - 9, 34, 18, 9, val ? '#4CC97B' : (on ? 'rgba(0,0,0,.25)' : TH.track));
          c.fillStyle = '#FFFFFF'; circ(c, val ? rx - 9 : rx - 25, y, 6.6); c.fill();
          txt(c, T(val ? 'ON' : 'OFF'), rx - 41, y + 0.5, { align: 'right', ...(on ? { on: TH.accent } : { color: TH.soft }) });
        } else if (r.kind === 'pips') {
          const adj = on && this.adj;
          for (let j = 0; j < 5; j++) fillRR(c, rx - 62 + j * 12 - (adj ? 9 : 0), y - 7 - (j < val ? j * 0.6 : 0), 9, 14 + (j < val ? j * 0.6 : 0), 3.5, j < val ? (on ? '#FFFFFF' : TH.accent) : (on ? 'rgba(0,0,0,.22)' : TH.track));
          if (adj) { icon(c, 'chevL', rx - 80 - Math.sin(ui.t * 7) * 1.2, y, 10, TH.accentInk); icon(c, 'chevR', rx - 1 + Math.sin(ui.t * 7) * 1.2, y, 10, TH.accentInk); }
          else if (val === 0) txt(c, T('OFF'), rx - 69, y + 0.5, { align: 'right', ...(on ? { on: TH.accent } : { color: TH.soft }) });
        } else {
          const link = r.kind === 'link';
          const room = rx - (link ? 14 : 0) - (x + 40 + dx + tw(c, T(r.label), TYPE.body) + 8);
          let vs = String(val);
          while (vs.length > 1 && tw(c, vs, TYPE.body) > room) vs = vs.slice(0, -1);
          if (vs !== val) vs = vs.slice(0, -1) + '…';
          txt(c, vs, rx - (link ? 14 : 0), y + 0.5, { align: 'right', ...(on ? { on: TH.accent } : { color: TH.soft }) });
          if (link) icon(c, 'chevR', rx - 4, y, 11, on ? TH.accentInk : TH.soft);
        }
      });
      c.restore();
    },
  };
}

function devInfo() {
  const s = G.s, st = s.settings, p = s.pet, r = X.world && X.world.renderer;
  const t = new Date(now());
  const pad = (n) => String(n).padStart(2, '0');
  const lines = [
    'GotchiPod 0.1, the HTML prototype.',
    `Frame: ${X.perf.fps.toFixed(0)} fps, work ${X.perf.ms.toFixed(1)} ms.`,
    r ? `Renderer: WebGL ${r.capabilities.isWebGL2 ? '2' : '1'}, three.js r${THREE.REVISION}, pixel ratio ${r.getPixelRatio().toFixed(2)}.` : 'Renderer: none.',
    `Clock: ${t.getFullYear()}-${pad(t.getMonth() + 1)}-${pad(t.getDate())} ${pad(t.getHours())}:${pad(t.getMinutes())}, offset ${Math.round(st.clockOffset / 60000)} min, warp x${G.warp}.`,
    `Save: ${(localStorage.getItem(Object.keys(localStorage).find((k) => k.startsWith('gotchipod-v1')) || '') || '').length} bytes in localStorage, ${s.lineage.length} in the family tree, ${s.coins} coins.`,
    `Settings: volume ${st.volume}/5, brightness ${st.brightness}/5, language ${st.lang}, lifespan ${st.lifespan}.`,
  ];
  if (p) {
    lines.push(`Pet: ${p.species} ${p.coat}, stage ${p.stage}, day ${Math.floor(ageDays(p)) + 1}${p.asleep ? ', asleep' : ''}${p.sick ? ', sick' : ''}.`);
    lines.push('Needs: ' + NEEDS.map((k) => `${k} ${Math.round(p.needs[k])}`).join(', ') + `, bond ${Math.round(p.bond)}.`);
  } else lines.push('Pet: none.');
  lines.push(`Audio: ${audio.on ? 'on' : 'off'}.`);
  lines.push(`Browser: ${navigator.userAgent}.`);
  return lines;
}

function Developer() {
  const st = G.s.settings;
  return {
    top: 0, topY: 0, bump: 0, opaque: true, n: 0, rows: 0,
    hints: [['wheel', 'Scroll'], ['center', 'Change'], ['menu', 'Back']],
    input(e) {
      if (e.type === 'wheel') { const k = clamp(this.top + e.d, 0, Math.max(0, this.n - this.rows)); if (k !== this.top) { this.top = k; sfx('tick'); } return; }
      if (e.b === 'menu') { sfx('back'); save(); ui.pop(); return; }
      if (e.b === 'center') { st.fps = !st.fps; this.bump = 0; sfx('select'); save(); }
    },
    update(dt) { this.bump += dt; this.topY += (this.top - this.topY) * (1 - Math.exp(-dt * 22)); },
    draw(c, v) {
      patternBG(c, ui.t, v);
      c.save(); c.globalAlpha = v;
      const k = ease.back(clamp(v));
      const x = 20, w = 280, y0 = 35 + (1 - k) * 24, rh = 24;
      panel(c, x, y0 - 9, w, 192, { r: 14 });
      ribbon(c, 160, 2 - (1 - k) * 30, T('Developer'), { size: TYPE.title, h: 26, minW: 140 });
      const y = y0 + rh / 2, dx = ease.back(prog(this.bump, 0, 0.25)) * 3;
      chip(c, x + 6, y0 + 0.5, w - 12, rh - 1, TH.accent, { r: 11, shadow: TH.shade });
      icon(c, 'clock', x + 22 + dx, y, 16, TH.accentInk, TH.accent);
      txt(c, T('FPS counter'), x + 40 + dx, y + 0.5, { on: TH.accent });
      const rx = x + w - 14;
      fillRR(c, rx - 34, y - 9, 34, 18, 9, st.fps ? '#4CC97B' : 'rgba(0,0,0,.25)');
      c.fillStyle = '#FFFFFF'; circ(c, st.fps ? rx - 9 : rx - 25, y, 6.6); c.fill();
      txt(c, T(st.fps ? 'ON' : 'OFF'), rx - 41, y + 0.5, { align: 'right', on: TH.accent });
      txt(c, T('Troubleshooting'), x + 14, y0 + rh + 13, { size: TYPE.small, color: TH.soft });
      fillRR(c, x + 10, y0 + rh + 22, w - 20, 1.5, 1, TH.edge);
      const lines = devInfo().flatMap((l) => wrap(c, l, w - 30, TYPE.small, 700));
      const lh = 14, ty = y0 + rh + 28, boxH = 192 - 9 - (rh + 28) - 6;
      this.n = lines.length; this.rows = Math.floor(boxH / lh);
      this.top = Math.min(this.top, Math.max(0, this.n - this.rows));
      c.save(); c.beginPath(); c.rect(x + 4, ty, w - 8, this.rows * lh); c.clip();
      lines.forEach((l, i) => txt(c, l, x + 15, ty + (i - this.topY) * lh + lh / 2, { size: TYPE.small, w: 700, color: TH.ink }));
      c.restore();
      if (this.n > this.rows) {
        const sh = this.rows * lh, bh = sh * this.rows / this.n, by = ty + (sh - bh) * (this.topY / Math.max(1, this.n - this.rows));
        fillRR(c, x + w - 9, ty, 3, sh, 1.5, TH.track); fillRR(c, x + w - 9, by, 3, bh, 1.5, TH.accent);
      }
      c.restore();
    },
  };
}

function ClockEdit() {
  const d = new Date(now());
  return {
    h: d.getHours(), m: d.getMinutes(), field: 0, bump: 0,
    hints() { return [['wheel', 'Change'], ['center', this.field ? 'Set' : 'Next'], ['menu', 'Cancel']]; },
    input(e) {
      if (e.type === 'wheel') { if (this.field) this.m = (this.m + e.d + 60) % 60; else this.h = (this.h + e.d + 24) % 24; this.bump = 0; sfx('tick'); return; }
      if (e.b === 'menu') { sfx('back'); if (this.field) this.field = 0; else ui.pop(); return; }
      if (e.b === 'center') {
        sfx('select');
        if (!this.field) { this.field = 1; this.bump = 0; return; }
        const cur = new Date(now()), tgt = new Date(cur); tgt.setHours(this.h, this.m, 0, 0);
        shiftClock(tgt.getTime() - cur.getTime());
        save(); toast(T('Clock set'), 'clock'); ui.pop();
      }
    },
    update(dt) { this.bump += dt; },
    draw(c, v) {
      c.fillStyle = `rgba(32,18,40,${0.45 * v})`; c.fillRect(0, 0, W, H);
      const k = ease.back(clamp(v));
      c.save(); c.translate(160, 118); c.scale(k, k); c.globalAlpha = v;
      panel(c, -92, -60, 184, 120, { r: 16 });
      ribbon(c, 0, -74, T('Set clock'), { size: TYPE.title, h: 26, minW: 120 });
      const parts = [String(this.h).padStart(2, '0'), String(this.m).padStart(2, '0')];
      parts.forEach((s, i) => {
        const on = this.field === i, x = i ? 36 : -36;
        const b = on ? ease.back(prog(this.bump, 0, 0.2)) * 2 : 0;
        if (on) chip(c, x - 28, -26 - b, 56, 52 + b * 2, TH.accent, { r: 12, shadow: TH.shade });
        else fillRR(c, x - 28, -26, 56, 52, 12, TH.track);
        txt(c, s, x, 1.5, { size: TYPE.huge, align: 'center', ...(on ? { on: TH.accent } : { color: TH.ink }) });
        if (on) {
          const o = Math.sin(ui.t * 7) * 0.8;
          c.fillStyle = TH.accent;
          c.beginPath(); c.moveTo(x - 5.5, -31.5 - o); c.lineTo(x + 5.5, -31.5 - o); c.lineTo(x, -37.5 - o); c.closePath(); c.fill();
          c.beginPath(); c.moveTo(x - 5.5, 34.5 + o); c.lineTo(x + 5.5, 34.5 + o); c.lineTo(x, 40.5 + o); c.closePath(); c.fill();
        }
      });
      c.fillStyle = TH.ink; circ(c, 0, -7, 3); c.fill(); circ(c, 0, 9, 3); c.fill();
      c.restore();
    },
  };
}

function NameEntry({ first }) {
  const p = G.s.pet;
  const chars = ('ABCDEFGHIJKLMNOPQRSTUVWXYZ' + (lang() === 'fi' ? 'ÅÄÖ' : '')).split('').concat(['DEL', 'OK']);
  const n = chars.length;
  return {
    name: p.name || pick(SPECIES[p.species].names), sel: n - 1, pos: n - 1, bump: 0,
    hints() { return [['wheel', 'Letter'], ['center', 'Pick'], ['menu', this.name.length || first ? 'Delete' : 'Cancel']]; },
    enter() { X.world.shot('name'); },
    exit() { X.world.shot('home'); },
    finish() {
      p.name = this.name; save(); sfx('fanfare');
      ui.pop();
      const a = A(); if (a && !p.asleep) a.play('joy', { dur: 1.3 });
      const h = headXY(); fx.hearts(h.x, h.y, 4);
      toast(T(first ? 'Welcome, {name}!' : 'Hello, {name}!', { name: p.name }), 'heart', 2.4);
    },
    input(e) {
      if (e.type === 'wheel') { this.sel = (this.sel + e.d + n) % n; this.bump = 0; sfx('tick'); return; }
      if (e.b === 'menu') {
        if (this.name.length) { this.name = this.name.slice(0, -1); sfx('back'); } else if (!first) { sfx('back'); ui.pop(); } else sfx('deny');
        return;
      }
      if (e.b !== 'center') return;
      const ch = chars[this.sel];
      if (ch === 'OK') { if (this.name.length) this.finish(); else sfx('deny'); }
      else if (ch === 'DEL') { this.name = this.name.slice(0, -1); sfx('back'); }
      else if (this.name.length < 8) { this.name += this.name.length ? ch.toLowerCase() : ch; sfx('select'); this.bump = 0; }
      else sfx('deny');
    },
    update(dt) {
      this.bump += dt;
      let d = this.sel - this.pos; if (d > n / 2) d -= n; else if (d < -n / 2) d += n;
      this.pos = (this.pos + d * (1 - Math.exp(-dt * 16)) + n) % n;
    },
    draw(c, v) {
      const k = ease.out(v), y = 108 + (1 - k) * 130;
      panel(c, 10, y, 300, 106, { r: 16 });
      ribbon(c, 160, y - 13, first ? T('Name your {baby}', { baby: T(SPECIES[p.species].baby) }) : T('Change name'), { size: TYPE.head, h: 24 });
      const sw = 24, x0 = 160 - (8 * sw + 7 * 3) / 2;
      for (let i = 0; i < 8; i++) {
        const x = x0 + i * (sw + 3), has = i < this.name.length, cur = i === this.name.length;
        const b = has && i === this.name.length - 1 ? ease.back(prog(this.bump, 0, 0.2)) : 1;
        fillRR(c, x, y + 17, sw, 28, 8, cur ? TH.accent : TH.track);
        if (cur) fillRR(c, x + 2, y + 19, sw - 4, 24, 6.5, TH.panel);
        if (has) txt(c, this.name[i], x + sw / 2, y + 32 - (1 - b) * 4, { size: TYPE.title, align: 'center' });
        if (cur && Math.sin(ui.t * 6) > 0) fillRR(c, x + sw / 2 - 5, y + 38, 10, 2.5, 1.2, TH.accent);
      }
      const cy = y + 72;
      c.save(); rr(c, 14, y + 50, 292, 50, 12); c.clip();
      fillRR(c, 14, y + 51, 292, 48, 12, TH.track);
      for (let o = -6; o <= 6; o++) {
        const idx = ((Math.round(this.pos) + o) % n + n) % n;
        let d = idx - this.pos; if (d > n / 2) d -= n; else if (d < -n / 2) d += n;
        const x = 160 + d * 38, near = clamp(1 - Math.abs(d));
        const ch = chars[idx], special = ch.length > 1;
        if (near > 0.01) {
          const r = (special ? 19 : 17) * near + (idx === this.sel ? ease.back(prog(this.bump, 0, 0.2)) * 1.5 : 0);
          c.fillStyle = TH.shade; circ(c, x, cy + 2, r); c.fill();
          c.fillStyle = special ? (ch === 'OK' ? '#2FAE5F' : '#E0566B') : TH.accent; circ(c, x, cy, r); c.fill();
        }
        const size = special ? TYPE.body : near > 0.5 ? TYPE.title : TYPE.body;
        const fill = special ? (ch === 'OK' ? '#2FAE5F' : '#E0566B') : TH.accent;
        const col = near > 0.5 ? { on: fill } : { color: special ? (ch === 'OK' ? '#1F7F44' : '#B93A50') : TH.ink };
        c.globalAlpha = clamp(1.25 - Math.abs(d) * 0.2);
        txt(c, ch, x, cy + 1, { size, align: 'center', ...col });
        c.globalAlpha = 1;
      }
      c.restore();
    },
  };
}

function Confirm(o) {
  const btns = o.single ? [o.yes || T('OK')] : [o.yes || T('Yes'), o.no || T('No')];
  return {
    sel: o.def || 0, bump: 0,
    hints: o.single ? [['center', 'OK']] : [['wheel', 'Choose'], ['center', 'OK'], ['menu', 'Back']],
    input(e) {
      if (e.type === 'wheel') { const k = clamp(this.sel + e.d, 0, btns.length - 1); if (k !== this.sel) { this.sel = k; this.bump = 0; sfx('tick'); } return; }
      if (e.b === 'menu') { sfx('back'); ui.pop(); if (o.onNo) o.onNo(); return; }
      if (e.b !== 'center') return;
      ui.pop();
      if (this.sel === 0) { if (!o.onYes || o.single) sfx('select'); if (o.onYes) o.onYes(); } else { sfx('back'); if (o.onNo) o.onNo(); }
    },
    update(dt) { this.bump += dt; },
    draw(c, v) {
      c.fillStyle = `rgba(32,18,40,${0.5 * v})`; c.fillRect(0, 0, W, H);
      const w = 272, lines = wrap(c, o.msg, w - 36, TYPE.body);
      const h = 106 + lines.length * 18;
      const k = ease.back(clamp(v));
      c.save(); c.translate(160, 112); c.scale(0.75 + 0.25 * k, 0.75 + 0.25 * k); c.globalAlpha = v;
      panel(c, -w / 2, -h / 2, w, h, { r: 18 });
      const hc = o.danger ? '#F2667A' : TH.accent;
      c.fillStyle = hc; circ(c, 0, -h / 2, 18); c.fill();
      c.strokeStyle = TH.panel; c.lineWidth = 3; circ(c, 0, -h / 2, 18); c.stroke();
      icon(c, o.ic || 'info', 0, -h / 2, 22, '#FFFFFF', hc);
      txt(c, o.title, 0, -h / 2 + 34, { size: TYPE.head, align: 'center' });
      lines.forEach((l, i) => txt(c, l, 0, -h / 2 + 58 + i * 18, { align: 'center' }));
      const bw = btns.length === 1 ? 130 : 112, gap = 12, total = btns.length * bw + (btns.length - 1) * gap;
      btns.forEach((b, i) => {
        const on = i === this.sel, x = -total / 2 + i * (bw + gap), y = h / 2 - 38;
        const pop = on ? ease.back(prog(this.bump, 0, 0.2)) * 1.5 : 0;
        const fill = i === 0 && o.danger ? '#F2667A' : TH.accent;
        if (on) chip(c, x - pop, y - pop, bw + pop * 2, 28 + pop * 2, fill, { r: 14, shadow: TH.shade });
        else fillRR(c, x, y, bw, 28, 14, TH.track);
        txt(c, b, x + bw / 2, y + 14.5, { align: 'center', ...(on ? { on: fill } : { color: TH.soft }) });
      });
      c.restore();
    },
  };
}

function Payout(pd) {
  return {
    hints: [['center', 'OK']], done: false,
    enter() { sfx(pd.owed > 0 ? 'fanfare' : 'wake'); },
    input(e) { if (e.type === 'btn' && e.b === 'center' && this.t > 1.2) { sfx('select'); ui.pop(); const a = A(); if (a && pd.owed > 0 && a.action === 'idle') a.play('joy', { dur: 1.1 }); } },
    update() {
      if (!this.done && this.t > 1.25 && pd.owed > 0) { this.done = true; sfx('coin'); fx.coins(160, 150, 16); }
    },
    draw(c, v) {
      c.fillStyle = `rgba(32,18,40,${0.5 * v})`; c.fillRect(0, 0, W, H);
      const k = ease.back(clamp(v));
      c.save(); c.translate(160, 114); c.scale(0.75 + 0.25 * k, 0.75 + 0.25 * k); c.globalAlpha = v;
      panel(c, -128, -84, 256, 176, { r: 16 });
      ribbon(c, 0, -98, T('Good morning!'), { size: TYPE.title, h: 26, minW: 150 });
      txt(c, T("Last night's bedtime check"), 0, -50, { size: TYPE.small, align: 'center', color: TH.soft });
      NEEDS.forEach((key, i) => {
        const info = NEED_INFO[key], ok = pd.good ? pd.good[key] : !pd.lows.includes(key);
        const kk = ease.back(prog(this.t, 0.3 + i * 0.14, 0.3));
        const x = (i - (NEEDS.length - 1) / 2) * 40, y = -20;
        c.save(); c.translate(x, y); c.scale(kk, kk);
        c.fillStyle = ok ? info.color : TH.track; circ(c, 0, 0, 18); c.fill();
        c.fillStyle = 'rgba(255,255,255,.2)'; c.beginPath(); c.ellipse(0, -8, 12, 6.5, 0, 0, 7); c.fill();
        icon(c, info.icon, 0, 0, 20, ok ? '#FFFFFF' : TH.soft, ok ? info.color : TH.track);
        const k2 = ease.back(prog(this.t, 0.45 + i * 0.14, 0.25));
        c.fillStyle = ok ? '#2FAE5F' : '#E0566B'; circ(c, 13, 13, 8 * k2); c.fill();
        c.strokeStyle = TH.panel; c.lineWidth = 1.5; circ(c, 13, 13, 8 * k2); c.stroke();
        if (k2 > 0.5) icon(c, ok ? 'check' : 'x', 13, 13, 10, '#FFFFFF');
        c.restore();
      });
      const k3 = ease.back(prog(this.t, 1.15, 0.35));
      c.save(); c.translate(0, 36); c.scale(k3, k3);
      if (pd.owed > 0) {
        const s = `+${Math.round(pd.owed * clamp(prog(this.t, 1.2, 0.6)))}`;
        const w = tw(c, s, TYPE.big);
        icon(c, 'coin', -w / 2 - 8, 0, 28);
        txt(c, s, -w / 2 + 12, 1.5, { size: TYPE.big, color: TH.ink });
        txt(c, T(pd.ok ? 'A perfect day!' : 'From earlier perfect days'), 0, 32, { size: TYPE.body, align: 'center', color: TH.text });
      } else {
        txt(c, T('No coins this time'), 0, -8, { size: TYPE.head, align: 'center' });
        wrap(c, T('Keep all six needs good until bedtime'), 232, TYPE.small).forEach((l, i) => txt(c, l, 0, 14 + i * 16, { size: TYPE.small, align: 'center', color: TH.soft }));
      }
      c.restore();
      c.restore();
    },
  };
}

export function Splash() {
  return {
    opaque: true,
    input(e) { if (e.type === 'btn' && this.t > 0.5) ui.pop(); },
    update() { if (this.t > 2.1 && this.out < 0 && ui.top() === this) ui.pop(); },
    draw(c, v) {
      c.save();
      c.globalAlpha = this.out >= 0 ? v : 1;
      patternBG(c, ui.t, 1);
      const k = ease.back(prog(this.t, 0.15, 0.45));
      c.translate(160, 104);
      c.save(); c.scale(k, k);
      c.fillStyle = TH.shade; circ(c, 0, 4, 34); c.fill();
      c.fillStyle = TH.accent; circ(c, 0, 0, 34); c.fill();
      c.fillStyle = 'rgba(255,255,255,.22)'; c.beginPath(); c.ellipse(0, -15, 24, 13, 0, 0, 7); c.fill();
      icon(c, 'paw', 0, 1, 40, '#FFFFFF');
      c.restore();
      const k2 = ease.out(prog(this.t, 0.45, 0.4));
      c.globalAlpha *= k2;
      const cw = Math.round(tw(c, 'Pod', TYPE.head)) + 10, cx = 5.5 - (cw + 7) / 2;
      txt(c, 'Gotchi', cx, 58 + (1 - k2) * 8, { size: TYPE.big, align: 'center' });
      const tx = cx + tw(c, 'Gotchi', TYPE.big) / 2 + 7;
      chip(c, tx, 46 + (1 - k2) * 8, cw, 24, TH.accent2, { r: 8 });
      txt(c, 'Pod', tx + cw / 2, 58.5 + (1 - k2) * 8, { size: TYPE.head, align: 'center', on: TH.accent2 });
      c.restore();
    },
  };
}

export { Confirm };
