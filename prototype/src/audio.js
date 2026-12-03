let ctx = null, master = null, noiseBuf = null;
export const audio = { on: true, level: 4 };
const GAIN = [0, 0.07, 0.15, 0.28, 0.45, 0.68];
export function setVolume(level) {
  audio.level = level; audio.on = level > 0;
  if (master) master.gain.value = GAIN[level] ?? GAIN[4];
}

export function unlock() {
  if (!ctx) {
    try {
      ctx = new (window.AudioContext || window.webkitAudioContext)();
      master = ctx.createGain(); master.gain.value = GAIN[audio.level] ?? GAIN[4]; master.connect(ctx.destination);
      noiseBuf = ctx.createBuffer(1, ctx.sampleRate * 0.5, ctx.sampleRate);
      const d = noiseBuf.getChannelData(0);
      for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    } catch (e) { ctx = null; }
  }
  if (ctx && ctx.state === 'suspended') ctx.resume();
}

function tone(f, t0, dur, type = 'sine', vol = 0.2, f2 = 0) {
  const t = ctx.currentTime + t0;
  const o = ctx.createOscillator(), g = ctx.createGain();
  o.type = type; o.frequency.setValueAtTime(f, t);
  if (f2) o.frequency.exponentialRampToValueAtTime(f2, t + dur);
  g.gain.setValueAtTime(0.0001, t);
  g.gain.exponentialRampToValueAtTime(vol, t + 0.008);
  g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  o.connect(g); g.connect(master);
  o.start(t); o.stop(t + dur + 0.03);
}
function noise(t0, dur, vol, freq = 3000, q = 1) {
  const t = ctx.currentTime + t0;
  const s = ctx.createBufferSource(); s.buffer = noiseBuf;
  const f = ctx.createBiquadFilter(); f.type = 'bandpass'; f.frequency.value = freq; f.Q.value = q;
  const g = ctx.createGain();
  g.gain.setValueAtTime(vol, t); g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  s.connect(f); f.connect(g); g.connect(master);
  s.start(t); s.stop(t + dur + 0.02);
}
const seq = (notes, step, dur, type, vol) => notes.forEach((n, i) => n && tone(n, i * step, dur, type, vol));

const SFX = {
  tick: () => { noise(0, 0.012, 0.16, 4200, 2); tone(2100, 0, 0.012, 'square', 0.025); },
  select: () => seq([660, 990], 0.055, 0.1, 'triangle', 0.2),
  back: () => seq([560, 392], 0.055, 0.1, 'triangle', 0.16),
  open: () => tone(480, 0, 0.12, 'sine', 0.2, 960),
  swoosh: () => { noise(0, 0.28, 0.12, 900, 0.7); noise(0.05, 0.22, 0.07, 2400, 0.9); tone(330, 0.02, 0.2, 'sine', 0.07, 520); },
  boo: () => { noise(0, 0.12, 0.18, 1800, 0.8); tone(220, 0, 0.16, 'square', 0.06, 660); tone(1320, 0.08, 0.12, 'triangle', 0.14, 1760); },
  giggle: () => { [0, 0.11, 0.21, 0.3, 0.38].forEach((t, i) => tone(1180 - i * 70, t, 0.075, 'triangle', 0.13, 1420 - i * 70)); },
  bigLaugh: () => { for (let i = 0; i < 8; i++) tone(1250 - (i % 4) * 90 - Math.floor(i / 4) * 60, i * 0.12, 0.08, 'triangle', 0.13, 1480 - (i % 4) * 90); },
  eek: () => { tone(1500, 0, 0.18, 'sine', 0.12, 2300); tone(1700, 0.2, 0.12, 'sine', 0.08, 2400); },
  huff: () => { noise(0, 0.22, 0.2, 500, 0.6); tone(260, 0.02, 0.18, 'triangle', 0.1, 170); },
  mumble: () => { tone(330, 0, 0.18, 'sine', 0.08, 280); tone(300, 0.2, 0.22, 'sine', 0.07, 250); },
  deny: () => seq([233, 196], 0.09, 0.13, 'square', 0.07),
  pop: () => tone(300, 0, 0.09, 'sine', 0.25, 700),
  heart: () => tone(1175, 0, 0.09, 'sine', 0.1, 1568),
  happy: () => { tone(880, 0, 0.09, 'triangle', 0.18, 1320); tone(1046, 0.1, 0.12, 'triangle', 0.18, 1568); },
  coin: () => { tone(988, 0, 0.07, 'square', 0.09); tone(1319, 0.07, 0.3, 'square', 0.09); },
  eat: () => { for (let i = 0; i < 3; i++) noise(i * 0.16, 0.07, 0.2, 1400, 1.2); },
  bubble: () => tone(380 + Math.random() * 200, 0, 0.11, 'sine', 0.14, 900 + Math.random() * 400),
  sparkle: () => seq([1319, 1568, 2093, 2637], 0.06, 0.16, 'sine', 0.1),
  fanfare: () => { seq([523, 659, 784, 1046], 0.11, 0.2, 'triangle', 0.2); for (const f of [784, 1046, 1319]) tone(f, 0.5, 0.7, 'triangle', 0.13); },
  grow: () => seq([392, 523, 659, 784, 1046, 1319, 1568], 0.085, 0.22, 'triangle', 0.17),
  sleep: () => seq([784, 659, 523], 0.22, 0.4, 'sine', 0.13),
  wake: () => seq([523, 659, 784], 0.12, 0.2, 'sine', 0.14),
  pray: () => { for (const [f, t] of [[523, 0], [659, 0.16], [784, 0.32], [1046, 0.5]]) { tone(f, t, 1.5 - t, 'sine', 0.09); tone(f * 2, t, 0.9 - t * 0.6, 'sine', 0.025); } },
  page: () => { noise(0, 0.16, 0.12, 2600, 0.8); noise(0.05, 0.1, 0.07, 5200, 1.2); },
  heal: () => seq([523, 659, 784, 1046], 0.07, 0.16, 'sine', 0.16),
  gulp: () => tone(500, 0, 0.14, 'sine', 0.2, 240),
  catch: () => tone(1047, 0, 0.07, 'triangle', 0.18, 1568),
  star: () => seq([1568, 2093, 2637], 0.05, 0.14, 'triangle', 0.15),
  kick: () => tone(150, 0, 0.13, 'sine', 0.5, 50),
  hat: () => noise(0, 0.035, 0.1, 8000, 1),
  good: () => tone(880, 0, 0.1, 'triangle', 0.16),
  bye: () => seq([784, 740, 659, 587, 523, 0, 392, 523], 0.2, 0.5, 'sine', 0.14),
  count: () => tone(660, 0, 0.1, 'square', 0.08),
  go: () => tone(990, 0, 0.3, 'square', 0.08),
};

export function sfx(name) {
  if (!audio.on || !ctx) return;
  const f = SFX[name];
  if (f) { try { f(); } catch (e) {} }
}

export function note(freq, dur = 0.22) {
  if (!audio.on || !ctx) return;
  tone(freq, 0, dur, 'triangle', 0.2);
  tone(freq * 2, 0, dur * 0.6, 'sine', 0.06);
}
