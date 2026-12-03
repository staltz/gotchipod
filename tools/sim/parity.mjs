import { readFileSync, readdirSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

process.env.TZ = 'UTC';
const root = join(dirname(fileURLToPath(import.meta.url)), '../..');

let curMs = 0;
Date.now = () => curMs;
let rs = 0;
const xs = () => { rs = (rs ^ (rs << 13)) >>> 0; rs = (rs ^ (rs >>> 17)) >>> 0; rs = (rs ^ (rs << 5)) >>> 0; return rs; };
const seedRnd = (s) => { rs = s >>> 0 || 0x2545F491; for (let i = 0; i < 8; i++) xs(); };
Math.random = () => xs() / 4294967296;

const S = await import(join(root, 'prototype/src/state.js'));
const { G, act, simulate, newPet, resetAll, takePending, now, HOUR } = S;
const { NEEDS, LIFESPANS, ITEM } = await import(join(root, 'prototype/src/data.js'));
const NN = NEEDS.length;

const EPOCH = Date.UTC(2000, 0, 1) / 1000;
const toSecs = (date, time) => Date.parse(`${date}T${time}Z`) / 1000 - EPOCH;

function preprocess(text) {
  return text.split('\n').map((l) => {
    const m = l.match(/^time\s+(\S+)\s+(\S+)\s*$/);
    return m ? `time ${toSecs(m[1], m[2])}` : l;
  }).join('\n');
}

function runJs(text, opts) {
  const lines = text.split('\n');
  const out = [];
  let nowS = 0, tickS = 1, every = 600;
  const setNow = (s) => { nowS = s; curMs = (nowS + EPOCH) * 1000 - G.s.settings.clockOffset - G.s.warpOffset; };
  const sampleLine = (tag) => {
    const s = G.s, p = s.pet, pd = s.pending;
    let l = `S ${tag} ${nowS}`;
    if (p) {
      l += ' ' + NEEDS.map((k) => p.needs[k].toFixed(6)).join(' ');
      l += ` ${p.bond.toFixed(4)} ${+p.sick} ${p.messes} ${+p.asleep} ${p.sleepKind === 'night' ? 1 : p.sleepKind === 'nap' ? 2 : 0} ${p.stage} ${+p.grew} ${+p.retireReady} ${p.perfectDays} ${s.coins}`;
    } else l += ' nopet';
    l += ` ${+!!pd} ${pd ? pd.owed : 0} ${pd ? +pd.ok : 0} ${pd ? pd.lows.reduce((m, k) => m | (1 << NEEDS.indexOf(k)), 0) : 0}`;
    out.push(l);
  };
  const advance = (secs, step, tag) => {
    const t0 = nowS;
    if (opts.jsChunk) {
      setNow(t0 + secs); simulate(now());
      sampleLine(tag);
      return;
    }
    for (let el = 0; el < secs;) {
      const d = Math.min(step, secs - el);
      el += d; setNow(t0 + el);
      simulate(now());
      if (every && el % every === 0) sampleLine(tag);
    }
  };
  const exec = (i, to) => {
    for (; i < to; i++) {
      const w = lines[i].trim().split(/\s+/);
      const c = w[0];
      if (!c || c[0] === '#') continue;
      if (c === 'seed') seedRnd(+w[1]);
      else if (c === 'time') { curMs = (+w[1] + EPOCH) * 1000; G.s = { settings: { clockOffset: 0 }, warpOffset: 0 }; resetAll(); setNow(+w[1]); G.s.lastSim = now(); }
      else if (c === 'lifespan') G.s.settings.lifespan = w[1];
      else if (c === 'newpet') { newPet(w[1] === 'random' ? undefined : w[1]); }
      else if (c === 'tick') tickS = +w[1];
      else if (c === 'sample') every = +w[1];
      else if (c === 'run') advance(+w[1], opts.forceTick || tickS, 'run');
      else if (c === 'jump') { setNow(nowS + +w[1]); simulate(now()); sampleLine('jump'); }
      else if (c === 'act') {
        const p = G.s.pet; if (!p) continue;
        const a = w[1];
        if (a === 'played') act.played(+w[2]);
        else if (a === 'boo') act.boo(!!+w[2]);
        else if (a === 'wake') act.wakeUp();
        else act[a]();
      } else if (c === 'set') {
        const p = G.s.pet;
        if (w[1] === 'need') p.needs[w[2]] = +w[3];
        else if (w[1] === 'sick') p.sick = !!+w[2];
        else if (w[1] === 'messes') p.messes = +w[2];
        else if (w[1] === 'bond') p.bond = +w[2];
        else if (w[1] === 'coins') G.s.coins = +w[2];
      } else if (c === 'shift') {
        const delta = +w[1] * 1000, s = G.s, p = s.pet;
        s.settings.clockOffset += delta; s.lastSim += delta;
        if (p) { for (const k of ['bornAt', 'nextMess', 'napUntil', 'wokenUntil']) p[k] += delta; p.strokeWin.start += delta; if (p.booWin) p.booWin.start += delta; }
        if (s.pending) s.pending.payAt += delta;
        for (const e of s.lineage) { e.bornAt += delta; e.retiredAt += delta; }
        nowS += +w[1];
        curMs = (nowS + EPOCH) * 1000 - s.settings.clockOffset - s.warpOffset;
        sampleLine('shift');
      } else if (c === 'take') {
        const pd = takePending();
        out.push(`T take got=${+!!pd} owed=${pd ? pd.owed : 0} coins=${G.s.coins}`);
      } else if (c === 'name') { if (G.s.pet) G.s.pet.name = w[1]; }
      else if (c === 'sample1') sampleLine(w[1]);
      else if (c === 'buy') {
        const it = ITEM[w[1]], s = G.s;
        if (!s.owned[it.id] && s.coins >= it.price) { s.coins -= it.price; s.owned[it.id] = true; s.equip[it.slot] = it.id; }
      }
      else if (c === 'retire') { S.retirePet(); }
      else if (c === 'repeat') {
        const count = +w[1], start = i + 1;
        let depth = 1, end = start;
        while (end < to && depth) { const f = lines[end].trim().split(/\s+/)[0]; if (f === 'repeat') depth++; if (f === 'end') depth--; end++; }
        for (let r = 0; r < count; r++) exec(start, end - 1);
        i = end - 1;
      }
    }
  };
  exec(0, lines.length);
  return out;
}

function parse(l) {
  const w = l.split(' ');
  if (w[0] !== 'S') return null;
  if (w[3] === 'nopet') return { tag: w[1], t: +w[2], nopet: true, pend: w.slice(4).join(' ') };
  const n = w.slice(3).map(Number);
  return { tag: w[1], t: +w[2], needs: n.slice(0, NN), bond: n[NN], disc: n.slice(NN + 1, NN + 9).join(' '), pend: n.slice(NN + 9).join(' ') };
}

const args = process.argv.slice(2);
const opts = { forceTick: 0, jsChunk: false };
const files = [];
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--force-tick') opts.forceTick = +args[++i];
  else if (args[i] === '--js-chunk') opts.jsChunk = true;
  else files.push(args[i]);
}
const dir = join(root, 'tools/sim/parity');
const scenarios = files.length ? files : readdirSync(dir).filter((f) => f.endsWith('.txt')).sort().map((f) => join(dir, f));
const bin = join(root, 'build/parity');
let worst = 0, failed = 0;
console.log(`mode: tick ${opts.forceTick || 'per scenario'}${opts.jsChunk ? ', JS in one 5-min-chunk simulate per run' : ''}`);
console.log('scenario'.padEnd(18), 'samples', 'max need dev', 'max bond dev', 'discrete mismatches', 'notes');
for (const f of scenarios) {
  const text = preprocess(readFileSync(f, 'utf8'));
  const tmp = join(root, 'build/parity_scn.txt');
  (await import('node:fs')).writeFileSync(tmp, text);
  const cOut = execFileSync(bin, [tmp, String(opts.forceTick || 0), ...(opts.jsChunk ? ['endonly'] : [])], { encoding: 'utf8', maxBuffer: 1 << 28 }).split('\n').filter(Boolean);
  const jOut = runJs(text, opts);
  const cS = cOut.filter((l) => l[0] === 'S'), jS = jOut.filter((l) => l[0] === 'S');
  const notes = [];
  for (const l of cOut.filter((x) => x[0] === 'R')) notes.push(l.slice(2));
  const cT = cOut.filter((l) => l[0] === 'T'), jT = jOut.filter((l) => l[0] === 'T');
  let devN = 0, devB = 0, mism = 0, firstMism = '', devAt = '';
  if (cS.length !== jS.length) { notes.push(`sample count C ${cS.length} JS ${jS.length}`); mism++; }
  for (let i = 0; i < Math.min(cS.length, jS.length); i++) {
    const a = parse(cS[i]), b = parse(jS[i]);
    if (a.t !== b.t) { mism++; continue; }
    if (a.nopet || b.nopet) { if (!!a.nopet !== !!b.nopet) mism++; continue; }
    for (let k = 0; k < NN; k++) { const d = Math.abs(a.needs[k] - b.needs[k]); if (process.env.PARITY_DUMP && d > +process.env.PARITY_DUMP) console.log('  dev', NEEDS[k], 't=' + a.t, 'hour', (a.t % 86400) / 3600, 'C', a.needs.join(' '), 'JS', b.needs.join(' ')); if (d > devN) { devN = d; devAt = `${NEEDS[k]} at t=${a.t} C ${a.needs[k]} JS ${b.needs[k]}`; } }
    devB = Math.max(devB, Math.abs(a.bond - b.bond));
    if (a.disc !== b.disc || a.pend !== b.pend) { mism++; if (!firstMism) firstMism = `at t=${a.t} (${a.tag}) C[${a.disc} | ${a.pend}] JS[${b.disc} | ${b.pend}]`; }
  }
  for (let i = 0; i < Math.max(cT.length, jT.length); i++) if (cT[i] !== jT[i]) { mism++; notes.push(`take: C "${cT[i]}" JS "${jT[i]}"`); }
  if (firstMism) notes.push('first mismatch ' + firstMism);
  if (process.env.PARITY_DETAIL) notes.push('max dev: ' + devAt);
  worst = Math.max(worst, devN);
  if (mism) failed++;
  console.log(f.split('/').pop().replace('.txt', '').padEnd(18), String(cS.length).padStart(7), devN.toFixed(6).padStart(12), devB.toFixed(6).padStart(12), String(mism).padStart(19), notes.join('; '));
}
console.log(`worst need deviation over all scenarios: ${worst.toFixed(6)} units (0..100 scale); scenarios with discrete mismatches: ${failed}`);
process.exit(failed ? 1 : 0);
