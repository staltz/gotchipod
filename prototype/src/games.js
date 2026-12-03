import { W, H } from './data.js';
import { ui, TH, fx, ease, prog, clamp, circ, fillRR, panel, chip, txt, tw, ribbon, icon, TYPE } from './ui.js';
import { sfx, note } from './audio.js';
import { t as T } from './i18n.js';
import * as THREE from 'three';

const v3 = new THREE.Vector3();

function gameHud(c, v, frac, score, ic, col) {
  const k = ease.out(v);
  c.save(); c.translate(0, -(1 - k) * 30);
  panel(c, 8, 6, 200, 24, { r: 12 });
  icon(c, 'clock', 21, 18, 14, TH.accent, TH.panel);
  fillRR(c, 33, 13.5, 166, 9, 4.5, TH.track);
  fillRR(c, 33, 13.5, Math.max(9, 166 * clamp(1 - frac)), 9, 4.5, frac > 0.8 ? '#F2667A' : TH.accent);
  fillRR(c, 35.5, 15, Math.max(4, 166 * clamp(1 - frac) - 5), 2.5, 1.2, 'rgba(255,255,255,.4)');
  const s = String(score), w = Math.max(60, tw(c, s, TYPE.head) + 40);
  panel(c, 312 - w, 6, w, 24, { r: 12 });
  icon(c, ic, 312 - w + 15, 18, 18, col);
  txt(c, s, 312 - w + 29, 18.5, { size: TYPE.head });
  c.restore();
}

function bigWord(c, s, t, col = '#FFFFFF') {
  const k = ease.back(prog(t, 0, 0.25)) * (1 - prog(t, 0.45, 0.15));
  if (k <= 0) return;
  c.save(); c.translate(W / 2, 104); c.scale(k, k);
  txt(c, T(s), 0, 0, { size: TYPE.display, align: 'center', color: col, stroke: '#5B3A1E', sw: 7 });
  c.restore();
}

function drawResult(c, t, score, stars, label) {
  c.fillStyle = `rgba(32,18,40,${0.45 * clamp(t * 4)})`; c.fillRect(0, 0, W, H);
  const k = ease.back(prog(t, 0, 0.35));
  c.save(); c.translate(160, 116); c.scale(0.7 + 0.3 * k, 0.7 + 0.3 * k); c.globalAlpha = clamp(t * 5);
  panel(c, -112, -84, 224, 172, { r: 18 });
  ribbon(c, 0, -98, T(['Nice try!', 'Good!', 'Great!', 'Perfect!'][stars]), { size: TYPE.title, h: 28, minW: 150 });
  for (let i = 0; i < 3; i++) {
    const kk = ease.back(prog(t, 0.35 + i * 0.22, 0.3));
    const on = i < stars;
    c.save(); c.translate(-50 + i * 50, -42 - (i === 1 ? 6 : 0)); c.scale(on ? kk : 1, on ? kk : 1); c.rotate((i - 1) * 0.18);
    icon(c, 'star', 0, 2, 46, TH.shade); icon(c, 'star', 0, 0, 46, on ? '#E99A00' : TH.edge); icon(c, 'star', 0, -1, 39, on ? '#FFD24A' : TH.track);
    c.restore();
  }
  txt(c, `${T(label)}  ${score}`, 0, 8, { size: TYPE.head, align: 'center' });
  const k2 = ease.back(prog(t, 1.0, 0.3));
  c.save(); c.translate(0, 50); c.scale(k2, k2);
  const hs = T('Happiness +{n}', { n: 22 + Math.round(22 * Math.min(1, stars / 3)) });
  const hw = Math.ceil(tw(c, hs, TYPE.body) + 54);
  chip(c, -hw / 2, -14, hw, 28, '#FF6B9A', { r: 14, shadow: TH.shade });
  icon(c, 'heart', -hw / 2 + 18, 0, 16, '#FFFFFF');
  txt(c, hs, -hw / 2 + 32, 1, { size: TYPE.body, on: '#FF6B9A' });
  c.restore();
  c.restore();
}

export function CatchGame(X, done) {
  const w = X.world, a = w.pet;
  const DUR = 30;
  const live = [];
  return {
    phase: 'intro', pt: 0, time: 0, score: 0, tx: 0, x: 0, spawnT: 0.3, cnt: -1, frac: 0, stars: 0,
    hints() { return this.phase === 'result' ? [['center', 'Continue']] : [['wheel', 'Move'], ['menu', 'Quit']]; },
    enter() {
      w.setMode('stage'); w.shot('game', true);
      a.pos.set(0, 0, 0); a.baseY = 0; a.vx = 0; a.play('run', { face: 0 });
      for (const d of w.drops) d.visible = false;
    },
    input(e) {
      if (this.phase === 'result') { if (e.type === 'btn' && (e.b === 'center' || e.b === 'menu') && this.pt > 1.3) { sfx('select'); ui.pop(); done(this.frac); } return; }
      if (e.type === 'btn' && e.b === 'menu') { sfx('back'); ui.pop(); done(null); return; }
      if (e.type === 'wheel') this.tx = clamp(this.tx + e.d * 0.45, -2.7, 2.7);
    },
    update(dt) {
      this.pt += dt;
      const prev = this.x;
      this.x += (this.tx - this.x) * (1 - Math.exp(-dt * 13));
      a.vx = dt > 0 ? (this.x - prev) / dt : 0;
      a.pos.x = this.x;
      if (this.phase === 'intro') {
        const n = Math.floor(this.pt / 0.6);
        if (n !== this.cnt && n < 3) { this.cnt = n; sfx('count'); }
        if (this.pt >= 1.8) { this.phase = 'play'; this.pt = 0; sfx('go'); }
        return;
      }
      if (this.phase === 'play') {
        this.time += dt;
        this.spawnT -= dt;
        if (this.spawnT <= 0) {
          this.spawnT = Math.max(0.42, 0.85 - this.time * 0.014);
          const wantStar = Math.random() < 0.12;
          const d = w.drops.find((o) => !o.visible && (o.userData.kind === 'star') === wantStar) || w.drops.find((o) => !o.visible);
          if (d) {
            d.visible = true; d.position.set((Math.random() * 2 - 1) * 2.5, 5.4, 0.1);
            d.userData.vy = 1.9 + this.time * 0.035 + Math.random() * 0.4;
            d.userData.spin = (Math.random() - 0.5) * 4;
            live.push(d);
          }
        }
        const cy = a.height * 0.95;
        for (let i = live.length - 1; i >= 0; i--) {
          const d = live[i];
          d.position.y -= d.userData.vy * dt;
          d.rotation.z += d.userData.spin * dt; d.rotation.y += dt * 2;
          const dx = Math.abs(d.position.x - this.x), y = d.position.y;
          if (y < cy + 0.3 && y > cy - 0.45 && dx < 0.6) {
            const star = d.userData.kind === 'star';
            this.score += star ? 3 : 1;
            const s = w.project(d.position);
            fx.sparks(s.x, s.y, star ? 12 : 6, star ? '#FFE08A' : '#FFFFFF');
            fx.text(s.x, s.y - 8, star ? '+3' : '+1', '#FFFFFF', star ? TYPE.head : TYPE.body, star ? '#E99A00' : '#E0566B');
            sfx(star ? 'star' : 'catch'); a.beat();
            d.visible = false; live.splice(i, 1);
          } else if (y < 0.15) {
            const s = w.project(d.position); fx.ring(s.x, s.y, 'rgba(255,255,255,.8)', 10);
            d.visible = false; live.splice(i, 1);
          }
        }
        if (this.time >= DUR) {
          this.phase = 'finish'; this.pt = 0; sfx('go');
          for (const d of live) d.visible = false; live.length = 0;
          a.play('joy', { dur: 1.2, face: 0 });
        }
        return;
      }
      if (this.phase === 'finish' && this.pt > 1.2) {
        this.phase = 'result'; this.pt = 0;
        this.stars = this.score >= 30 ? 3 : this.score >= 18 ? 2 : this.score >= 8 ? 1 : 0;
        this.frac = clamp(this.score / 32);
        sfx('fanfare'); if (this.stars) fx.confetti(30 + this.stars * 15);
      }
    },
    draw(c, v) {
      gameHud(c, v, this.time / DUR, this.score, 'apple', '#FF5A5F');
      if (this.phase === 'intro') { const n = Math.floor(this.pt / 0.6); if (n < 3) bigWord(c, String(3 - n), this.pt - n * 0.6); }
      else if (this.phase === 'play' && this.pt < 0.6) bigWord(c, 'GO!', this.pt, '#FFE08A');
      else if (this.phase === 'finish') bigWord(c, 'Finish!', Math.min(this.pt, 0.4), '#FFE08A');
    },
    drawTop(c) { if (this.phase === 'result') drawResult(c, this.pt, this.score, this.stars, 'Caught'); },
  };
}

export function RhythmGame(X, done) {
  const w = X.world, a = w.pet;
  const BEAT = 60 / 104, SPEED = 118, TX = 62, TY = 196;
  const SCALE = [523.25, 587.33, 659.25, 783.99, 880, 1046.5, 1174.66];
  const bars = [[1, 0, 1, 0], [1, 0, 1, 1], [1, 1, 0, 1], [1, 1, 1, 0], [1, 0, 1, 1], [1, 1, 1, 1]];
  const notes = [];
  let deg = 2;
  for (let bar = 0; bar < 12; bar++) {
    const pat = bars[Math.min(bars.length - 1, Math.floor(bar / 2 + Math.random() * 1.5))];
    pat.forEach((on, i) => {
      if (!on) return;
      deg = clamp(deg + Math.floor(Math.random() * 5) - 2, 0, SCALE.length - 1);
      notes.push({ t: (4 + bar * 4 + i) * BEAT, f: SCALE[deg], hit: null, ht: 0 });
      if (bar >= 6 && i === 1 && Math.random() < 0.35) notes.push({ t: (4 + bar * 4 + i + 0.5) * BEAT, f: SCALE[clamp(deg + 1, 0, 6)], hit: null, ht: 0 });
    });
  }
  notes.sort((p, q) => p.t - q.t);
  const END = notes[notes.length - 1].t + BEAT * 2;
  return {
    phase: 'play', pt: 0, time: -0.4, beatI: 0, points: 0, combo: 0, pulse: 1, frac: 0, stars: 0, judge: '', jt: 9,
    hints() { return this.phase === 'result' ? [['center', 'Continue']] : [['center', 'Tap on the beat'], ['menu', 'Quit']]; },
    enter() {
      w.setMode('stage'); w.shot('game', true);
      a.pos.set(0, 0, -1.0); a.baseY = 0; a.play('dance', { face: 0 });
    },
    input(e) {
      if (this.phase === 'result') { if (e.type === 'btn' && (e.b === 'center' || e.b === 'menu') && this.pt > 1.3) { sfx('select'); ui.pop(); done(this.frac); } return; }
      if (e.type === 'btn' && e.b === 'menu') { sfx('back'); ui.pop(); done(null); return; }
      if (e.type !== 'btn' || e.b !== 'center' || this.phase !== 'play') return;
      let best = null, bd = 9;
      for (const n of notes) { if (n.hit) continue; const d = Math.abs(n.t - this.time); if (d < bd) { bd = d; best = n; } }
      if (!best || bd > 0.17) { sfx('hat'); return; }
      const perfect = bd < 0.07;
      best.hit = perfect ? 'perfect' : 'good'; best.ht = 0;
      this.points += perfect ? 3 : 1; this.combo++;
      note(best.f); a.beat();
      this.judge = perfect ? 'Perfect!' : 'Good'; this.jt = 0;
      fx.ring(TX, TY, perfect ? '#FFE08A' : '#FFFFFF', 16);
      if (perfect) fx.sparks(TX, TY, 6, '#FFE08A');
      v3.copy(a.pos); v3.y = a.height * 1.1; const h = w.project(v3);
      fx.add({ type: 'note', x: h.x + (Math.random() - 0.5) * 40, y: h.y, vx: (Math.random() - 0.5) * 30, vy: -40, size: 13, max: 0.9, grow: true, color: ['#FF6B9A', '#8E7CF0', '#3DB8F5', '#FFB01F'][this.combo % 4] });
    },
    update(dt) {
      this.pt += dt; this.jt += dt;
      this.pulse = Math.max(0, this.pulse - dt * 4);
      for (const n of notes) if (n.hit) n.ht += dt;
      if (this.phase === 'play') {
        this.time += dt;
        while (this.time >= this.beatI * BEAT) {
          sfx(this.beatI % 2 ? 'hat' : 'kick'); this.pulse = 1;
          if (this.beatI < 4) sfx('count');
          this.beatI++;
        }
        for (const n of notes) if (!n.hit && this.time - n.t > 0.17) { n.hit = 'miss'; n.ht = 0; this.combo = 0; }
        if (this.time >= END) {
          this.phase = 'result'; this.pt = 0;
          this.frac = clamp(this.points / (notes.length * 3));
          this.stars = this.frac >= 0.8 ? 3 : this.frac >= 0.5 ? 2 : this.frac >= 0.2 ? 1 : 0;
          a.play('joy', { dur: 1.2, face: 0 });
          sfx('fanfare'); if (this.stars) fx.confetti(30 + this.stars * 15);
        }
      }
    },
    draw(c, v) {
      gameHud(c, v, clamp(this.time / END), this.points, 'note', '#8E7CF0');
      if (this.phase !== 'play') return;
      const k = ease.out(v);
      c.save(); c.translate(0, (1 - k) * 60);
      fillRR(c, 14, TY - 17, 292, 34, 17, 'rgba(40,24,14,.55)');
      fillRR(c, 16, TY - 15, 288, 30, 15, 'rgba(255,255,255,.12)');
      for (let b = Math.ceil(this.time / BEAT); b < this.time / BEAT + 3; b++) {
        const x = TX + (b * BEAT - this.time) * SPEED;
        if (x > 20 && x < 298) { c.fillStyle = 'rgba(255,255,255,.22)'; c.fillRect(x - 0.6, TY - 8, 1.2, 16); }
      }
      const pr = 13 + this.pulse * 2.5;
      c.strokeStyle = '#FFFFFF'; c.lineWidth = 2.6; circ(c, TX, TY, pr); c.stroke();
      c.fillStyle = 'rgba(255,255,255,.2)'; circ(c, TX, TY, pr - 2.5); c.fill();
      for (const n of notes) {
        const x = TX + (n.t - this.time) * SPEED;
        if (x > 312 || x < 10) continue;
        if (n.hit === 'perfect' || n.hit === 'good') {
          const kk = prog(n.ht, 0, 0.25); if (kk >= 1) continue;
          c.globalAlpha = 1 - kk; c.fillStyle = n.hit === 'perfect' ? '#FFE08A' : '#FFFFFF'; circ(c, TX, TY, 11 + kk * 12); c.fill(); c.globalAlpha = 1;
          continue;
        }
        c.globalAlpha = n.hit === 'miss' ? Math.max(0, 0.5 - n.ht) : clamp((304 - x) / 20);
        c.fillStyle = 'rgba(0,0,0,.25)'; circ(c, x, TY + 2, 10.5); c.fill();
        c.fillStyle = n.hit === 'miss' ? '#B9B2C9' : TH.accent; circ(c, x, TY, 10.5); c.fill();
        c.fillStyle = 'rgba(255,255,255,.28)'; c.beginPath(); c.ellipse(x, TY - 4.5, 7, 3.6, 0, 0, 7); c.fill();
        icon(c, 'note', x, TY, 11, '#FFFFFF');
        c.globalAlpha = 1;
      }
      if (this.jt < 0.5) {
        const kk = ease.back(prog(this.jt, 0, 0.18));
        c.save(); c.translate(TX + 6, TY - 30 - this.jt * 10); c.scale(kk, kk); c.globalAlpha = 1 - prog(this.jt, 0.35, 0.15);
        txt(c, T(this.judge), 0, 0, { size: TYPE.head, align: 'center', color: this.judge === 'Good' ? '#FFFFFF' : '#FFE08A', stroke: '#5B3A1E', sw: 4 });
        c.restore();
      }
      if (this.combo >= 3) txt(c, T('{n} combo', { n: this.combo }), 298, TY - 27, { size: TYPE.body, align: 'right', color: '#FFFFFF', stroke: '#5B3A1E', sw: 3.5 });
      c.restore();
      if (this.time < 4 * BEAT) {
        const b = Math.floor(this.time / BEAT);
        if (b >= 0) bigWord(c, b < 3 ? String(3 - b) : 'GO!', this.time - b * BEAT, b < 3 ? '#FFFFFF' : '#FFE08A');
      }
    },
    drawTop(c) { if (this.phase === 'result') drawResult(c, this.pt, this.points, this.stars, 'Score'); },
  };
}
