import {
  NEEDS, GOOD, PAYOUT, BED_HOUR, WAKE_HOUR, TUCK_HOUR, SPECIES, SPECIES_IDS, SPECIES_RENAMED,
  LIFESPANS, DEFAULT_EQUIP, DEFAULT_OWNED,
} from './data.js';

const SLOT = typeof location !== 'undefined' ? new URLSearchParams(location.search).get('slot') : null;
const KEY = 'gotchipod-v1' + (SLOT ? '-' + SLOT : '');
const MIN = 60000, HOUR = 3600000, DAY = 86400000;
const FLOOR = { hunger: 25, happy: 25, energy: 20, clean: 25, health: 30, spirit: 25 };

export const G = {
  s: null,
  warp: 1,
  away: 0,
};

const listeners = [];
export function on(fn) { listeners.push(fn); }
function emit(type, data) { for (const f of listeners) f(type, data); }

function fresh() {
  return {
    v: 1,
    settings: { volume: 4, clockOffset: 0, lifespan: '3w', brightness: 5, lang: 'en', dev: false, fps: false },
    coins: 0,
    owned: Object.fromEntries(DEFAULT_OWNED.map((id) => [id, true])),
    equip: { ...DEFAULT_EQUIP },
    pet: null,
    lineage: [],
    gen: 0,
    lastSim: null,
    warpOffset: 0,
    pending: null,
  };
}

export function load() {
  let s = null;
  try { s = JSON.parse(localStorage.getItem(KEY)); } catch (e) { s = null; }
  if (!s || s.v !== 1) s = fresh();
  s.equip = { ...DEFAULT_EQUIP, ...s.equip };
  for (const p of [s.pet, ...s.lineage]) if (p) migrateSpecies(p);
  if (s.pet && s.pet.needs.spirit == null) s.pet.needs.spirit = 80;
  const st = s.settings;
  if (st.volume == null) st.volume = st.sound === false ? 0 : 4;
  delete st.sound;
  st.dev = !!st.dev; st.fps = !!st.fps;
  G.s = s;
  const t = now();
  if (s.lastSim != null) {
    G.away = Math.max(0, t - s.lastSim);
    simulate(t);
  } else {
    s.lastSim = t;
  }
}

function migrateSpecies(p) {
  if (!SPECIES[p.species]) p.species = SPECIES_RENAMED[p.species] || SPECIES_IDS[0];
  if (!SPECIES[p.species].coats.includes(p.coat)) p.coat = SPECIES[p.species].coats[0];
}

export function save() {
  try { localStorage.setItem(KEY, JSON.stringify(G.s)); } catch (e) {}
}

export function resetAll() {
  G.s = fresh();
  G.s.lastSim = now();
  save();
}

export function now() { return Date.now() + G.s.settings.clockOffset + G.s.warpOffset; }
export function hourOf(t) { const d = new Date(t); return d.getHours() + d.getMinutes() / 60 + d.getSeconds() / 3600; }
export function isNight(t) { const h = hourOf(t); return h >= BED_HOUR || h < WAKE_HOUR; }
export function canTuck(t) { const h = hourOf(t); return h >= TUCK_HOUR || h < WAKE_HOUR; }
function nightKey(t) {
  const d = new Date(t);
  if (d.getHours() < WAKE_HOUR) d.setDate(d.getDate() - 1);
  return `${d.getFullYear()}-${d.getMonth() + 1}-${d.getDate()}`;
}
function nextWake(t) {
  const d = new Date(t);
  if (d.getHours() >= WAKE_HOUR) d.setDate(d.getDate() + 1);
  d.setHours(WAKE_HOUR, 0, 0, 0);
  return d.getTime();
}

export function lifespan() { return LIFESPANS.find((l) => l.id === G.s.settings.lifespan) || LIFESPANS[1]; }
export function ageDays(p = G.s.pet) { return p ? Math.floor((now() - p.bornAt) / DAY) + 1 : 0; }

const rnd = (a, b) => a + Math.random() * (b - a);
const pick = (arr) => arr[Math.floor(Math.random() * arr.length)];
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

export function newPet(forceSpecies) {
  const s = G.s;
  const last = s.lineage.length ? s.lineage[s.lineage.length - 1].species : null;
  const pool = SPECIES_IDS.filter((id) => id !== last);
  const species = forceSpecies || pick(pool);
  const t = now();
  s.gen += 1;
  s.pet = {
    id: `${t}-${Math.floor(Math.random() * 1e6)}`,
    species,
    coat: pick(SPECIES[species].coats),
    name: '',
    bornAt: t,
    stage: 0,
    needs: { hunger: 78, happy: 82, energy: 90, clean: 95, health: 100, spirit: 80 },
    bond: 8,
    sick: false,
    messes: 0,
    nextMess: t + rnd(2.5, 4) * HOUR,
    asleep: false,
    sleepKind: null,
    napUntil: 0,
    wokenUntil: 0,
    lastCheckKey: null,
    perfectDays: 0,
    strokeWin: { start: t, got: 0 },
    grew: false,
    retireReady: false,
    gen: s.gen,
  };
  s.lastSim = t;
  return s.pet;
}

export function retirePet() {
  const s = G.s, p = s.pet;
  if (!p) return null;
  const entry = {
    id: p.id, name: p.name, species: p.species, coat: p.coat, gen: p.gen,
    bornAt: p.bornAt, retiredAt: now(), bond: Math.round(p.bond), perfectDays: p.perfectDays,
    wear: { outfit: s.equip.outfit, hat: s.equip.hat, face: s.equip.face, neck: s.equip.neck },
  };
  s.lineage.push(entry);
  s.pet = null;
  save();
  return entry;
}

export function simulate(to) {
  const s = G.s;
  if (s.lastSim == null || to <= s.lastSim) { s.lastSim = to; return; }
  let t = Math.max(s.lastSim, to - 120 * DAY);
  while (t < to) {
    const dt = Math.min(5 * MIN, to - t);
    if (s.pet) step(s.pet, t, dt);
    t += dt;
  }
  s.lastSim = to;
}

function fallAsleep(p, t, kind) {
  p.asleep = true;
  p.sleepKind = kind;
  if (kind === 'night') bedtimeCheck(p, t);
  emit('sleep', { kind });
}

function wake(p, t, byPlayer) {
  const wasNight = p.sleepKind === 'night';
  p.asleep = false;
  p.sleepKind = null;
  if (byPlayer && isNight(t)) p.wokenUntil = t + 8 * MIN;
  emit('wake', { byPlayer, morning: wasNight && !byPlayer });
}

export function goodNeeds(p = G.s.pet) {
  const out = {};
  for (const k of NEEDS) out[k] = p.needs[k] >= GOOD && !(k === 'health' && p.sick);
  return out;
}

function bedtimeCheck(p, t) {
  const key = nightKey(t);
  if (p.lastCheckKey === key) return;
  p.lastCheckKey = key;
  const good = goodNeeds(p);
  const lows = NEEDS.filter((k) => !good[k]);
  const ok = lows.length === 0;
  if (ok) { p.perfectDays += 1; p.bond = clamp(p.bond + 3, 0, 100); }
  const prev = G.s.pending;
  G.s.pending = {
    key, ok, lows, good, payAt: nextWake(t),
    owed: (prev ? prev.owed : 0) + (ok ? PAYOUT : 0),
  };
  emit('bedcheck', { ok, lows });
}

function step(p, t, dt) {
  const hrs = dt / HOUR;
  const end = t + dt;
  const n = p.needs;

  if (isNight(end)) {
    if (!p.asleep && end >= p.wokenUntil) fallAsleep(p, end, 'night');
    else if (p.asleep && p.sleepKind === 'nap') { p.sleepKind = 'night'; bedtimeCheck(p, end); }
  } else if (p.asleep && p.sleepKind === 'night' && !canTuck(end)) {
    wake(p, end, false);
  }
  if (p.asleep && p.sleepKind === 'nap' && (n.energy >= 97 || end >= p.napUntil)) wake(p, end, false);

  const rate = p.asleep
    ? { hunger: -2, happy: -1, clean: -1, spirit: -1, energy: p.sleepKind === 'nap' ? 45 : 14 }
    : { hunger: -7, happy: -6 - (p.sick ? 3 : 0), clean: -4 - 2 * p.messes, spirit: -3.5, energy: -2.4 };
  for (const k of ['hunger', 'happy', 'clean', 'spirit', 'energy']) {
    const r = rate[k];
    if (r < 0) n[k] = Math.max(Math.min(n[k], FLOOR[k]), n[k] + r * hrs);
    else n[k] = Math.min(100, n[k] + r * hrs);
  }

  const stress = (n.hunger < 35 ? 1 : 0) + (n.clean < 35 ? 1 : 0) + (n.energy < 30 ? 1 : 0);
  if (stress) n.health = Math.max(FLOOR.health, n.health - 3 * stress * hrs);
  else if (!p.sick && n.hunger >= 50 && n.clean >= 50) n.health = Math.min(100, n.health + 2.5 * hrs);
  if (!p.sick && n.health < 50) { p.sick = true; emit('sick'); }

  if (!p.asleep && end >= p.nextMess) {
    if (p.messes < 3) { p.messes += 1; emit('mess'); }
    p.nextMess = end + rnd(3, 5) * HOUR;
  }

  const life = lifespan();
  const frac = (end - p.bornAt) / (life.days * DAY);
  const stage = frac < 2 / 21 ? 0 : frac < 7 / 21 ? 1 : 2;
  if (stage > p.stage) { p.stage = stage; p.grew = true; emit('grew', { stage }); }
  if (!life.manual && frac >= 1) p.retireReady = true;
}

function bond(p, v) { p.bond = clamp(p.bond + v, 0, 100); }

export const act = {
  meal() {
    const p = G.s.pet; if (!p) return;
    p.needs.hunger = Math.min(100, p.needs.hunger + 45);
    p.nextMess = Math.min(p.nextMess, now() + rnd(40, 90) * MIN);
    bond(p, 1.5);
  },
  snack() {
    const p = G.s.pet; if (!p) return;
    p.needs.hunger = Math.min(100, p.needs.hunger + 15);
    p.needs.happy = Math.min(100, p.needs.happy + 12);
    bond(p, 1);
  },
  stroke() {
    const p = G.s.pet; if (!p) return false;
    const t = now();
    if (t - p.strokeWin.start > 30 * MIN) p.strokeWin = { start: t, got: 0 };
    if (p.strokeWin.got < 15) {
      p.strokeWin.got += 0.5;
      p.needs.happy = Math.min(100, p.needs.happy + 0.5);
      bond(p, 0.12);
    }
    return true;
  },
  boo(annoyed) {
    const p = G.s.pet; if (!p) return;
    const t = now();
    if (!p.booWin || t - p.booWin.start > 30 * MIN) p.booWin = { start: t, got: 0 };
    if (annoyed) { p.needs.happy = Math.max(0, p.needs.happy - 2); return; }
    if (p.booWin.got < 8) { p.booWin.got += 2; p.needs.happy = Math.min(100, p.needs.happy + 2); bond(p, 0.25); }
  },
  clean() {
    const p = G.s.pet; if (!p) return;
    p.needs.clean = 100;
    p.messes = 0;
    p.needs.happy = Math.min(100, p.needs.happy + 3);
    bond(p, 1);
  },
  medicine() {
    const p = G.s.pet; if (!p || !p.sick) return false;
    p.sick = false;
    p.needs.health = Math.max(p.needs.health, 85);
    bond(p, 2);
    return true;
  },
  pray() {
    const p = G.s.pet; if (!p) return;
    p.needs.spirit = Math.min(100, p.needs.spirit + 30);
    p.needs.happy = Math.min(100, p.needs.happy + 3);
    bond(p, 1.5);
  },
  bible() {
    const p = G.s.pet; if (!p) return;
    p.needs.spirit = Math.min(100, p.needs.spirit + 45);
    p.needs.happy = Math.min(100, p.needs.happy + 4);
    bond(p, 2);
  },
  played(score) {
    const p = G.s.pet; if (!p) return;
    p.needs.happy = Math.min(100, p.needs.happy + 22 + 22 * clamp(score, 0, 1));
    p.needs.energy = Math.max(FLOOR.energy, p.needs.energy - 4);
    p.needs.hunger = Math.max(FLOOR.hunger, p.needs.hunger - 4);
    bond(p, 2);
  },
  sleep() {
    const p = G.s.pet; if (!p || p.asleep) return null;
    const t = now();
    p.wokenUntil = 0;
    if (canTuck(t)) { fallAsleep(p, t, 'night'); return 'night'; }
    p.napUntil = t + 90 * MIN;
    fallAsleep(p, t, 'nap');
    return 'nap';
  },
  wakeUp() {
    const p = G.s.pet; if (!p || !p.asleep) return;
    wake(p, now(), true);
  },
};

export function takePending() {
  const s = G.s, pd = s.pending;
  if (!pd || now() < pd.payAt) return null;
  s.pending = null;
  s.coins += pd.owed;
  save();
  return pd;
}

export { MIN, HOUR, DAY };
