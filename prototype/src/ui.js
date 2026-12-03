import { W, H, HUD_THEMES } from './data.js';
import { t as T } from './i18n.js';

export const FONT = '"M PLUS Rounded 1c","Hiragino Maru Gothic ProN","Arial Rounded MT Bold",system-ui,sans-serif';

export const TYPE = { micro: 11, small: 12, body: 14, head: 16, title: 20, big: 24, huge: 32, display: 44 };

const rgbOf = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
export function darken(h, f) { return '#' + rgbOf(h).map((v) => Math.round(v * f).toString(16).padStart(2, '0')).join(''); }
function lum(h) {
  const [r, g, b] = rgbOf(h).map((v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4); });
  return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}
export function inkOn(bg) {
  return lum(bg) > 0.4 ? { color: darken(bg, 0.28) } : { color: '#FFFFFF', stroke: darken(bg, 0.5) };
}
function derive(t) {
  const dark = lum(t.panel) < 0.2;
  return { ...t, deep: darken(t.accent, 0.5), deep2: darken(t.accent2, 0.5), text: dark ? t.accent : darken(t.accent, 0.62) };
}
export let TH = derive(HUD_THEMES.hud_mochi);
export function setTheme(id) { TH = derive(HUD_THEMES[id] || HUD_THEMES.hud_mochi); }

const P2 = Math.PI * 2;
export const clamp = (v, a = 0, b = 1) => Math.max(a, Math.min(b, v));
export const lerp = (a, b, t) => a + (b - a) * t;
export const ease = {
  out: (t) => 1 - Math.pow(1 - t, 3),
  inOut: (t) => (t < 0.5 ? 4 * t * t * t : 1 - Math.pow(-2 * t + 2, 3) / 2),
  back: (t) => { const c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * Math.pow(t - 1, 3) + c1 * Math.pow(t - 1, 2); },
  elastic: (t) => (t === 0 || t === 1 ? t : Math.pow(2, -10 * t) * Math.sin((t * 10 - 0.75) * (P2 / 3)) + 1),
};
export const prog = (t, start, dur) => clamp((t - start) / dur);

export function rr(c, x, y, w, h, r) {
  c.beginPath();
  c.roundRect(x, y, w, h, Math.max(0, Math.min(r, w / 2, h / 2)));
}
export function fillRR(c, x, y, w, h, r, fill) { c.fillStyle = fill; rr(c, x, y, w, h, r); c.fill(); }
export function circ(c, x, y, r) { c.beginPath(); c.arc(x, y, Math.max(0, r), 0, P2); }
function poly(c, pts) {
  c.beginPath();
  for (let i = 0; i < pts.length; i += 2) { if (i) c.lineTo(pts[i], pts[i + 1]); else c.moveTo(pts[i], pts[i + 1]); }
  c.closePath();
}
function starPath(c, x, y, r, n = 5, inner = 0.48, rot = -Math.PI / 2) {
  c.beginPath();
  for (let i = 0; i < n * 2; i++) {
    const a = rot + (i / (n * 2)) * P2, q = i % 2 ? r * inner : r;
    c.lineTo(x + Math.cos(a) * q, y + Math.sin(a) * q);
  }
  c.closePath();
}

export function panel(c, x, y, w, h, o = {}) {
  const r = o.r ?? 10;
  if (o.shadow !== false) fillRR(c, x, y + 3, w, h, r, TH.shade);
  fillRR(c, x, y, w, h, r, o.edge || TH.edge);
  fillRR(c, x + 1.5, y + 1.5, w - 3, h - 4.5, Math.max(1, r - 1.5), o.fill || TH.panel);
}
export function chip(c, x, y, w, h, fill, o = {}) {
  const r = o.r ?? h / 2;
  if (o.shadow) fillRR(c, x, y + 1.5, w, h, r, o.shadow);
  fillRR(c, x, y, w, h, r, fill);
  if (o.gloss !== false) fillRR(c, x + 2.5, y + 1.5, w - 5, h * 0.36, r, 'rgba(255,255,255,.2)');
}

export function setFont(c, size, w = 900) { c.font = `${w} ${size}px ${FONT}`; }
export function tw(c, s, size, w = 900) { setFont(c, size, w); c.letterSpacing = '0px'; return c.measureText(s).width; }
export function txt(c, s, x, y, o = {}) {
  const size = o.size || TYPE.body;
  setFont(c, size, o.w || 900);
  c.textBaseline = o.base || 'middle';
  c.letterSpacing = (o.ls || 0) + 'px';
  const al = o.align || 'left';
  let color = o.color || TH.ink, stroke = o.stroke;
  if (o.on) { const k = inkOn(o.on); color = k.color; stroke = k.stroke; }
  const m = c.getTransform();
  if (!m.b && !m.c && m.a > 0 && m.d > 0) {
    const w = c.measureText(s).width;
    const lx = al === 'center' ? x - w / 2 : al === 'right' ? x - w : x;
    x = (Math.round(m.a * lx + m.e) - m.e) / m.a;
    y = (Math.round(m.d * y + m.f) - m.f) / m.d;
    c.textAlign = 'left';
  } else c.textAlign = al;
  if (stroke) {
    c.lineJoin = 'round'; c.lineWidth = o.sw || (size >= TYPE.head ? 4 : 3); c.strokeStyle = stroke;
    c.strokeText(s, x, y);
  }
  c.fillStyle = color;
  c.fillText(s, x, y);
  c.letterSpacing = '0px';
}
export function wrap(c, s, maxW, size = TYPE.body, w = 900) {
  setFont(c, size, w);
  const out = [];
  for (const para of String(s).split('\n')) {
    let line = '';
    for (const word of para.split(' ')) {
      const t = line ? line + ' ' + word : word;
      if (c.measureText(t).width > maxW && line) { out.push(line); line = word; } else line = t;
    }
    out.push(line);
  }
  return out;
}

export function ribbon(c, cx, y, s, o = {}) {
  const size = o.size || TYPE.head, h = o.h || 24;
  const w = Math.max(o.minW || 0, tw(c, s, size, 900) + 34);
  const x = cx - w / 2, fill = o.fill || TH.accent;
  c.fillStyle = 'rgba(0,0,0,.18)'; rr(c, x - 7, y + 5, w + 14, h, 3); c.fill();
  c.fillStyle = fill;
  poly(c, [x - 8, y + 4, x + 6, y + 4, x + 6, y + h + 3, x - 8, y + h + 3, x - 3, y + h / 2 + 3.5]); c.fill();
  poly(c, [x + w + 8, y + 4, x + w - 6, y + 4, x + w - 6, y + h + 3, x + w + 8, y + h + 3, x + w + 3, y + h / 2 + 3.5]); c.fill();
  c.fillStyle = 'rgba(0,0,0,.22)';
  poly(c, [x - 8, y + 4, x + 6, y + 4, x + 6, y + h + 3, x - 8, y + h + 3, x - 3, y + h / 2 + 3.5]); c.fill();
  poly(c, [x + w + 8, y + 4, x + w - 6, y + 4, x + w - 6, y + h + 3, x + w + 8, y + h + 3, x + w + 3, y + h / 2 + 3.5]); c.fill();
  chip(c, x, y, w, h, fill, { r: 6 });
  txt(c, s, cx, y + h / 2 + 0.5, { size, align: 'center', ls: o.ls ?? 0.5, ...(o.color ? { color: o.color, stroke: o.stroke } : { on: fill }) });
  return w;
}

export const PAT_PERIOD = 112;
export function patternBG(c, t, a = 1) {
  if (a <= 0) return;
  c.save();
  c.globalAlpha = a;
  c.fillStyle = TH.patA; c.fillRect(0, 0, W, H);
  c.fillStyle = TH.patB;
  const o = (t * 7) % PAT_PERIOD, B = PAT_PERIOD;
  switch (TH.pat) {
    case 'stripes':
      c.translate(W / 2, H / 2); c.rotate(-0.55);
      for (let x = -300 - B + o; x < 300; x += 28) c.fillRect(x, -300, 14, 600);
      break;
    case 'checks':
      for (let y = -28 - B; y < H + 28; y += 28) for (let x = -28 - B; x < W + 28; x += 28) {
        if (((x + y) / 28) % 2 === 0) c.fillRect(x + o, y + o, 28, 28);
      }
      break;
    case 'stars':
      for (let y = -28 - B, r = 0; y < H + 28; y += 28, r++) for (let x = -28 - B + (r % 2) * 14; x < W + 28; x += 28) {
        starPath(c, x + o, y + o, r % 2 ? 3 : 5, 4, 0.36); c.fill();
      }
      break;
    case 'petals':
      for (let y = -28 - B, r = 0; y < H + 28; y += 28, r++) for (let x = -28 - B + (r % 2) * 14; x < W + 28; x += 28) {
        c.beginPath(); c.ellipse(x + o, y + o, 6, 3.4, 0.7 + (r % 4), 0, P2); c.fill();
      }
      break;
    default:
      for (let y = -28 - B, r = 0; y < H + 28; y += 14, r++) for (let x = -28 - B + (r % 2) * 14; x < W + 28; x += 28) {
        circ(c, x + o, y + o * 0.5, 4.5); c.fill();
      }
  }
  c.restore();
}

function heartPath(c) {
  c.beginPath();
  c.moveTo(0, 9.5);
  c.bezierCurveTo(-13, 1, -10.5, -9.5, -4.8, -9.5);
  c.bezierCurveTo(-1.8, -9.5, 0, -7, 0, -5.2);
  c.bezierCurveTo(0, -7, 1.8, -9.5, 4.8, -9.5);
  c.bezierCurveTo(10.5, -9.5, 13, 1, 0, 9.5);
}
function moonPath(c) {
  c.beginPath();
  c.arc(0, 0, 10, 0.3, 4.66, false);
  c.arc(4.5, -3.5, 8.2, 4.052, 0.907, true);
  c.closePath();
}

const ICONS = {
  bowl(c, a, b) {
    c.fillStyle = b; c.strokeStyle = a; c.lineWidth = 1.5;
    c.beginPath(); c.ellipse(0, -1.5, 8, 6, 0, Math.PI, P2); c.fill(); c.stroke();
    c.fillStyle = a;
    c.beginPath(); c.moveTo(-10.5, -1.5); c.lineTo(10.5, -1.5); c.bezierCurveTo(10.5, 5, 6, 9, 0, 9); c.bezierCurveTo(-6, 9, -10.5, 5, -10.5, -1.5); c.fill();
    rr(c, -4.5, 8, 9, 3, 1.5); c.fill();
  },
  smile(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10); c.fill();
    c.fillStyle = b; circ(c, -3.7, -2, 1.7); c.fill(); circ(c, 3.7, -2, 1.7); c.fill();
    c.strokeStyle = b; c.lineWidth = 1.9; c.beginPath(); c.arc(0, 1.2, 4.8, 0.5, Math.PI - 0.5); c.stroke();
  },
  bolt(c, a) { c.fillStyle = a; poly(c, [2.5, -11, -7.5, 1.6, -1, 1.6, -3, 11, 7.5, -2.6, 1.5, -2.6]); c.fill(); },
  drop(c, a, b) {
    c.fillStyle = a; c.beginPath(); c.moveTo(0, -11); c.bezierCurveTo(7, -2.5, 8.5, 1, 8.5, 3); c.arc(0, 3, 8.5, 0, Math.PI); c.bezierCurveTo(-8.5, 1, -7, -2.5, 0, -11); c.fill();
    c.fillStyle = b; c.beginPath(); c.ellipse(-3.4, 3.4, 1.7, 3, 0.4, 0, P2); c.fill();
  },
  cross(c, a) { c.fillStyle = a; rr(c, -3.7, -10, 7.4, 20, 2.6); c.fill(); rr(c, -10, -3.7, 20, 7.4, 2.6); c.fill(); },
  heart(c, a) { c.fillStyle = a; heartPath(c); c.fill(); },
  pray(c, a, b) {
    for (const side of [1, -1]) {
      c.save(); c.translate(0, -10.6); c.rotate(-side * 0.2); c.scale(side, 1);
      c.fillStyle = a;
      c.beginPath(); c.moveTo(0.1, 0); c.quadraticCurveTo(0.6, -0.9, 2.4, -0.2);
      c.bezierCurveTo(5.4, 2.6, 6.2, 9, 5.8, 15); c.lineTo(0.1, 15); c.closePath(); c.fill();
      rr(c, -0.2, 15.9, 6.6, 4.4, 1.3); c.fill();
      c.strokeStyle = b; c.lineWidth = 1.05; c.lineCap = 'round';
      for (const y of [4.2, 7.2]) { c.beginPath(); c.moveTo(5.3, y); c.quadraticCurveTo(4, y + 0.4, 3.2, y + 1.4); c.stroke(); }
      c.beginPath(); c.moveTo(1.1, 13.4); c.quadraticCurveTo(2.6, 11.2, 2.4, 8.6); c.stroke();
      c.restore();
    }
  },
  faith(c, a) { c.fillStyle = a; rr(c, -2.7, -11, 5.4, 22, 1.8); c.fill(); rr(c, -8.6, -5.6, 17.2, 5.4, 1.8); c.fill(); },
  bible(c, a, b) {
    c.fillStyle = a; rr(c, -8.4, -10.6, 17, 21.2, 2.6); c.fill();
    c.fillStyle = b;
    rr(c, -5.2, 6.4, 12.2, 2.4, 1.1); c.fill();
    c.fillRect(-5.6, -10.6, 1.3, 16.4);
    rr(c, 0.4, -7.4, 2.8, 11, 0.9); c.fill();
    rr(c, -2.6, -4.6, 8.8, 2.8, 0.9); c.fill();
  },
  coin(c) {
    c.fillStyle = '#E99A00'; circ(c, 0, 0.6, 10); c.fill();
    c.fillStyle = '#FFD24A'; circ(c, 0, -0.6, 9.4); c.fill();
    c.fillStyle = '#F2AC0C'; starPath(c, 0, -0.4, 5); c.fill();
    c.strokeStyle = 'rgba(255,255,255,.75)'; c.lineWidth = 1.5; c.beginPath(); c.arc(0, -0.6, 7.2, Math.PI * 1.05, Math.PI * 1.5); c.stroke();
  },
  ball(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10); c.fill();
    c.strokeStyle = b; c.lineWidth = 1.9;
    c.beginPath(); c.arc(-11, 0, 9, -0.95, 0.95); c.stroke();
    c.beginPath(); c.arc(11, 0, 9, Math.PI - 0.95, Math.PI + 0.95); c.stroke();
  },
  bubbles(c, a, b) {
    c.fillStyle = a; circ(c, -3, 2.5, 7.5); c.fill(); circ(c, 6, -5, 4.6); c.fill(); circ(c, 7, 7, 2.8); c.fill();
    c.fillStyle = b; circ(c, -5.6, -0.2, 2.1); c.fill(); circ(c, 4.8, -6.3, 1.3); c.fill();
  },
  pill(c, a, b) {
    c.rotate(-0.72);
    c.fillStyle = a; c.beginPath(); c.arc(-5, 0, 5, Math.PI / 2, Math.PI * 1.5); c.lineTo(0, -5); c.lineTo(0, 5); c.fill();
    c.fillStyle = b; c.beginPath(); c.arc(5, 0, 5, -Math.PI / 2, Math.PI / 2); c.lineTo(0, 5); c.lineTo(0, -5); c.fill();
    c.strokeStyle = a; c.lineWidth = 1.6; rr(c, -10, -5, 20, 10, 5); c.stroke();
  },
  moon(c, a, b) {
    c.fillStyle = a; moonPath(c); c.fill();
    if (b) { c.fillStyle = b; starPath(c, 5.5, -5.5, 3.8, 4, 0.36); c.fill(); }
  },
  status(c, a, b) {
    c.fillStyle = a; rr(c, -8.5, -10, 17, 20, 3.5); c.fill();
    c.save(); c.translate(0, -3.6); c.scale(0.44, 0.44); c.fillStyle = b; heartPath(c); c.fill(); c.restore();
    c.fillStyle = b; rr(c, -5, 3.2, 10, 2, 1); c.fill(); rr(c, -5, 6.4, 6.5, 2, 1); c.fill();
  },
  shirt(c, a, b) {
    c.fillStyle = a; poly(c, [-4, -9, -10.5, -5, -7.5, 0, -5, -1.8, -5, 9.5, 5, 9.5, 5, -1.8, 7.5, 0, 10.5, -5, 4, -9]); c.fill();
    c.fillStyle = b; c.beginPath(); c.arc(0, -9, 4, 0, Math.PI); c.fill();
  },
  hat(c, a, b) {
    c.fillStyle = a; c.beginPath(); c.ellipse(0, 5, 11.5, 3.8, 0, 0, P2); c.fill();
    c.beginPath(); c.moveTo(-6.6, 5); c.bezierCurveTo(-6.6, -9, 6.6, -9, 6.6, 5); c.fill();
    c.fillStyle = b; rr(c, -6.6, 1, 13.2, 3.2, 1); c.fill();
  },
  lamp(c, a, b) {
    c.fillStyle = b; rr(c, -1.1, 0, 2.2, 9, 1); c.fill(); rr(c, -5, 8, 10, 2.6, 1.3); c.fill();
    c.fillStyle = a; poly(c, [-4, -10, 4, -10, 8.5, 1, -8.5, 1]); c.fill();
  },
  palette(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10); c.fill();
    c.fillStyle = b; circ(c, 4.6, 4, 2.5); c.fill();
    c.fillStyle = '#FF5C93'; circ(c, -4.8, -2.6, 2); c.fill();
    c.fillStyle = '#FFD24A'; circ(c, 0.6, -5.6, 2); c.fill();
    c.fillStyle = '#5BC8FF'; circ(c, -4, 3.6, 2); c.fill();
  },
  bag(c, a, b) {
    c.strokeStyle = a; c.lineWidth = 2.2; c.beginPath(); c.arc(0, -4, 4.6, Math.PI, 0); c.stroke();
    c.fillStyle = a; rr(c, -8.5, -4, 17, 14.5, 3); c.fill();
    c.fillStyle = b; circ(c, 0, 3.4, 2.7); c.fill();
  },
  shop(c, a, b) {
    c.fillStyle = a; rr(c, -10.5, -10.5, 21, 5.5, 1.6); c.fill();
    for (let i = 0; i < 4; i++) { circ(c, -7.9 + i * 5.27, -5, 2.65); c.fill(); }
    rr(c, -8.5, -2, 17, 12, 1.6); c.fill();
    c.fillStyle = b; rr(c, -5.6, 1.2, 4.8, 8.8, 1.2); c.fill(); rr(c, 1.4, 1.2, 4.4, 4.2, 1.2); c.fill();
  },
  house(c, a, b) {
    c.fillStyle = a; poly(c, [0, -10.5, 10.5, -0.5, 7.5, -0.5, 7.5, 9.5, -7.5, 9.5, -7.5, -0.5, -10.5, -0.5]); c.fill();
    c.fillStyle = b; rr(c, -2.7, 2.6, 5.4, 6.9, 2); c.fill();
  },
  hanger(c, a) {
    c.strokeStyle = a; c.lineWidth = 2.3;
    c.beginPath(); c.moveTo(0, -4.5); c.lineTo(-10, 4.5); c.lineTo(10, 4.5); c.closePath(); c.stroke();
    c.beginPath(); c.arc(0, -7.6, 3, Math.PI / 2, -Math.PI * 0.85, true); c.stroke();
  },
  tree(c, a) {
    c.fillStyle = '#A9744F'; rr(c, -2, 2, 4, 9, 1.5); c.fill();
    c.fillStyle = a; circ(c, 0, -4, 7.2); c.fill(); circ(c, -5.6, 0.6, 5); c.fill(); circ(c, 5.6, 0.6, 5); c.fill();
  },
  gear(c, a, b) {
    c.fillStyle = a;
    for (let i = 0; i < 8; i++) { c.save(); c.rotate((i / 8) * P2); rr(c, -2.3, -11, 4.6, 6, 1.2); c.fill(); c.restore(); }
    circ(c, 0, 0, 7.7); c.fill();
    c.fillStyle = b; circ(c, 0, 0, 3.1); c.fill();
  },
  speaker(c, a) {
    c.fillStyle = a; poly(c, [-9.5, -3.5, -5, -3.5, 0.5, -8.5, 0.5, 8.5, -5, 3.5, -9.5, 3.5]); c.fill();
    c.strokeStyle = a; c.lineWidth = 1.9;
    c.beginPath(); c.arc(1, 0, 5, -0.8, 0.8); c.stroke();
    c.beginPath(); c.arc(1, 0, 9, -0.8, 0.8); c.stroke();
  },
  clicker(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10.2); c.fill();
    c.fillStyle = b; circ(c, 0, 0, 4.7); c.fill();
    c.fillStyle = a; circ(c, 0, 0, 2.6); c.fill();
    c.fillStyle = b; for (const [x, y] of [[0, -7.45], [7.45, 0], [0, 7.45], [-7.45, 0]]) { circ(c, x, y, 1.25); c.fill(); }
  },
  globe(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10); c.fill();
    c.fillStyle = b; circ(c, 0, 0, 7.6); c.fill();
    c.strokeStyle = a; c.lineWidth = 1.7;
    c.beginPath(); c.ellipse(0, 0, 3.4, 7.6, 0, 0, P2); c.stroke();
    c.beginPath(); c.moveTo(-7.6, 0); c.lineTo(7.6, 0); c.stroke();
    c.beginPath(); c.moveTo(-6.4, -3.9); c.lineTo(6.4, -3.9); c.moveTo(-6.4, 3.9); c.lineTo(6.4, 3.9); c.stroke();
  },
  clock(c, a, b) {
    c.fillStyle = a; circ(c, 0, 0, 10); c.fill();
    c.fillStyle = b; circ(c, 0, 0, 7.6); c.fill();
    c.strokeStyle = a; c.lineWidth = 1.9; c.beginPath(); c.moveTo(0, -5); c.lineTo(0, 0); c.lineTo(3.6, 2); c.stroke();
  },
  paw(c, a) {
    c.fillStyle = a; c.beginPath(); c.ellipse(0, 4.2, 6.2, 5.2, 0, 0, P2); c.fill();
    for (const [x, y, r] of [[-7.2, -2.2, 2.7], [-2.7, -7, 2.9], [2.7, -7, 2.9], [7.2, -2.2, 2.7]]) { circ(c, x, y, r); c.fill(); }
  },
  check(c, a) { c.strokeStyle = a; c.lineWidth = 3.4; c.beginPath(); c.moveTo(-7, 0.5); c.lineTo(-2, 5.5); c.lineTo(7.5, -5.5); c.stroke(); },
  x(c, a) { c.strokeStyle = a; c.lineWidth = 3.4; c.beginPath(); c.moveTo(-5.5, -5.5); c.lineTo(5.5, 5.5); c.moveTo(5.5, -5.5); c.lineTo(-5.5, 5.5); c.stroke(); },
  chevR(c, a) { c.strokeStyle = a; c.lineWidth = 3; c.beginPath(); c.moveTo(-3, -6); c.lineTo(3.5, 0); c.lineTo(-3, 6); c.stroke(); },
  chevL(c, a) { c.strokeStyle = a; c.lineWidth = 3; c.beginPath(); c.moveTo(3, -6); c.lineTo(-3.5, 0); c.lineTo(3, 6); c.stroke(); },
  star(c, a) { c.fillStyle = a; starPath(c, 0, 0.5, 10.5); c.fill(); },
  sun(c, a) {
    c.fillStyle = a; circ(c, 0, 0, 5.2); c.fill();
    for (let i = 0; i < 8; i++) { c.save(); c.rotate((i / 8) * P2); rr(c, -1.2, -11, 2.4, 3.8, 1.2); c.fill(); c.restore(); }
  },
  note(c, a) {
    c.fillStyle = a; c.beginPath(); c.ellipse(-3.2, 6.4, 4.2, 3.1, -0.3, 0, P2); c.fill();
    rr(c, -0.4, -9.5, 2.1, 16, 1); c.fill();
    c.beginPath(); c.moveTo(1.7, -9.5); c.bezierCurveTo(6.5, -8.5, 8.5, -5, 6.8, -1); c.bezierCurveTo(6.6, -4.4, 4.2, -5.6, 1.7, -5.8); c.fill();
  },
  sparkle(c, a) { c.fillStyle = a; starPath(c, -1.5, 1.5, 9.5, 4, 0.32); c.fill(); starPath(c, 7.5, -7.5, 3.6, 4, 0.32); c.fill(); },
  donut(c, a, b) {
    c.fillStyle = a; c.beginPath(); c.arc(0, 0.5, 10, 0, P2); c.arc(0, 0, 3.3, 0, P2, true); c.fill();
    c.fillStyle = b; c.beginPath(); c.arc(0, -0.8, 8.3, 0, P2); c.arc(0, 0, 4.4, 0, P2, true); c.fill();
    c.fillStyle = '#FFFFFF';
    for (const [x, y, r] of [[-5.5, -3, 0.5], [5.4, -2, -0.6], [-1, -6.4, 1.2], [2.5, 5.6, 0.2], [-5, 3.6, -0.9]]) { c.save(); c.translate(x, y); c.rotate(r); rr(c, -1.3, -0.5, 2.6, 1, 0.5); c.fill(); c.restore(); }
  },
  apple(c, a) {
    c.fillStyle = a; circ(c, -3, 2, 6.6); c.fill(); circ(c, 3, 2, 6.6); c.fill();
    c.strokeStyle = '#7F4F24'; c.lineWidth = 1.9; c.beginPath(); c.moveTo(0, -3.5); c.lineTo(1, -9); c.stroke();
    c.fillStyle = '#52B788'; c.beginPath(); c.ellipse(4.8, -8, 3.3, 1.7, -0.5, 0, P2); c.fill();
    c.fillStyle = 'rgba(255,255,255,.55)'; c.beginPath(); c.ellipse(-5, -0.5, 1.4, 2.4, 0.5, 0, P2); c.fill();
  },
  pencil(c, a, b) {
    c.rotate(0.78);
    c.fillStyle = a; rr(c, -2.6, -10.5, 5.2, 15, 1.2); c.fill();
    c.fillStyle = b; poly(c, [-2.6, 5, 2.6, 5, 0, 10.5]); c.fill();
    c.fillStyle = a; poly(c, [-1, 8.4, 1, 8.4, 0, 10.5]); c.fill();
  },
  hourglass(c, a, b) {
    c.fillStyle = a; poly(c, [-6.5, -10, 6.5, -10, 6.5, -7.8, 1.6, 0, 6.5, 7.8, 6.5, 10, -6.5, 10, -6.5, 7.8, -1.6, 0, -6.5, -7.8]); c.fill();
    c.fillStyle = b; poly(c, [-3.6, -6.6, 3.6, -6.6, 0, -1]); c.fill(); poly(c, [-3.8, 8.2, 3.8, 8.2, 0, 3.6]); c.fill();
  },
  trash(c, a, b) {
    c.fillStyle = a; rr(c, -6.5, -5, 13, 15.5, 2.5); c.fill(); rr(c, -8.6, -8.6, 17.2, 3.1, 1.5); c.fill(); rr(c, -2.6, -11, 5.2, 3.2, 1); c.fill();
    c.fillStyle = b; rr(c, -3.5, -1.8, 1.6, 9, 0.8); c.fill(); rr(c, -0.8, -1.8, 1.6, 9, 0.8); c.fill(); rr(c, 1.9, -1.8, 1.6, 9, 0.8); c.fill();
  },
  code(c, a) {
    c.strokeStyle = a; c.lineWidth = 2.6; c.lineCap = 'round'; c.lineJoin = 'round';
    c.beginPath(); c.moveTo(-4.5, -6); c.lineTo(-10, 0); c.lineTo(-4.5, 6); c.stroke();
    c.beginPath(); c.moveTo(4.5, -6); c.lineTo(10, 0); c.lineTo(4.5, 6); c.stroke();
    c.beginPath(); c.moveTo(2, -8.5); c.lineTo(-2, 8.5); c.stroke();
  },
  info(c, a, b) { c.fillStyle = a; circ(c, 0, 0, 10); c.fill(); c.fillStyle = b; circ(c, 0, -4.6, 1.7); c.fill(); rr(c, -1.6, -1.6, 3.2, 8, 1.6); c.fill(); },
  gift(c, a, b) {
    c.fillStyle = a; rr(c, -8.5, -3, 17, 13, 2); c.fill(); rr(c, -10, -7, 20, 5, 1.5); c.fill();
    c.fillStyle = b; c.fillRect(-1.7, -7, 3.4, 17);
    c.beginPath(); c.ellipse(-3.4, -8.8, 3.4, 2, 0.5, 0, P2); c.fill(); c.beginPath(); c.ellipse(3.4, -8.8, 3.4, 2, -0.5, 0, P2); c.fill();
  },
  zz(c, a) { c.strokeStyle = a; c.lineWidth = 2.6; c.beginPath(); c.moveTo(-5, -6); c.lineTo(5, -6); c.lineTo(-5, 6); c.lineTo(5, 6); c.stroke(); },
  bright(c, a, b) { ICONS.sun(c, a, b); },
  poop(c, a) { c.fillStyle = a; c.beginPath(); c.ellipse(0, 6.5, 9, 3.8, 0, 0, P2); c.fill(); c.beginPath(); c.ellipse(0, 1.5, 6.6, 3.6, 0, 0, P2); c.fill(); c.beginPath(); c.ellipse(0.5, -3.4, 4.2, 3.2, 0, 0, P2); c.fill(); circ(c, 1.5, -7, 2); c.fill(); },
};

export function icon(c, name, x, y, s, a, b = '#FFFFFF') {
  const f = ICONS[name];
  if (!f) return;
  c.save();
  c.translate(x, y); c.scale(s / 24, s / 24);
  c.lineCap = 'round'; c.lineJoin = 'round';
  f(c, a || TH.accent, b);
  c.restore();
}
export function hearts(c, x, y, n, of = 5, size = 11, on = '#FF5C8A', off = TH.track) {
  for (let i = 0; i < of; i++) icon(c, 'heart', x + i * (size + 2) + size / 2, y, size, i < n ? on : off);
}
export const battery = { level: 1, charging: false, known: false, test: null };
export const batteryNow = () => battery.test || battery;
export function batteryColor(level, charging) {
  if (charging || level >= 0.4) return '#34C46B';
  if (level >= 0.2) return '#F5B30A';
  return '#EE4351';
}
export function batteryTag(c, x, y, o = {}) {
  const b = batteryNow(), lv = clamp(b.level), pct = `${Math.round(lv * 100)}%`, size = TYPE.small;
  const col = batteryColor(lv, b.charging), low = !b.charging && lv < 0.2;
  const w = Math.ceil(tw(c, '100%', size) + 40);
  const bx = o.right ? x - w : x;
  panel(c, bx, y, w, 24, { r: 12 });
  const gx = bx + 8, gy = y + 7, gw = 19, gh = 10;
  fillRR(c, gx, gy, gw, gh, 2.8, TH.ink);
  fillRR(c, gx + 1.4, gy + 1.4, gw - 2.8, gh - 2.8, 1.7, TH.panel);
  fillRR(c, gx + gw + 0.4, gy + 2.8, 1.8, gh - 5.6, 0.8, TH.ink);
  const blink = low && lv < 0.1 ? 0.45 + 0.55 * Math.abs(Math.sin(ui.t * 3)) : 1;
  c.save(); c.globalAlpha *= blink;
  fillRR(c, gx + 2.4, gy + 2.4, Math.max(1.6, (gw - 4.8) * lv), gh - 4.8, 1, col);
  c.restore();
  if (b.charging) {
    c.save(); c.translate(gx + gw / 2, gy + gh / 2);
    c.fillStyle = '#FFFFFF'; c.strokeStyle = TH.ink; c.lineWidth = 1.1; c.lineJoin = 'round';
    poly(c, [1.2, -5.2, -3, 0.8, -0.3, 0.8, -1.2, 5.2, 3, -0.8, 0.3, -0.8]); c.stroke(); c.fill();
    c.restore();
  }
  txt(c, pct, bx + w - 8, y + 12.5, { size, align: 'right', color: low ? darken(col, 0.8) : TH.ink });
  return w;
}
export function coinTag(c, x, y, n, o = {}) {
  const s = String(n), size = o.size || TYPE.body;
  const w = tw(c, s, size) + 34;
  const bx = o.right ? x - w : x;
  panel(c, bx, y, w, 24, { r: 12 });
  icon(c, 'coin', bx + 13, y + 11.5, 16);
  txt(c, s, bx + 25, y + 12.5, { size });
  return w;
}

function glyph(c, kind, x, y, col) {
  c.save();
  c.translate(x, y);
  c.strokeStyle = col; c.fillStyle = col; c.lineCap = 'round'; c.lineJoin = 'round';
  let w = 14;
  if (kind === 'center') {
    c.lineWidth = 1.6; circ(c, 7, 0, 6); c.stroke(); circ(c, 7, 0, 3); c.fill();
  } else if (kind === 'wheel') {
    c.lineWidth = 2.2; c.beginPath(); c.arc(7, 0, 5.2, -2.3, 2.3); c.stroke();
    poly(c, [1.2, -7.2, 6.6, -5.4, 2.4, -1.2]); c.fill();
  } else if (kind === 'menu') {
    w = 38; c.lineWidth = 1.5; rr(c, 0.5, -7, 37, 14, 4.5); c.stroke();
    txt(c, 'MENU', 19, 0.5, { size: TYPE.micro, align: 'center', color: col, ls: 0.2 });
  } else if (kind === 'tabs') {
    w = 20;
    poly(c, [8, -4, 8, 4, 2, 0]); c.fill(); c.fillRect(0.5, -4, 1.6, 8);
    poly(c, [12, -4, 12, 4, 18, 0]); c.fill(); c.fillRect(18, -4, 1.6, 8);
  } else if (kind === 'play') {
    w = 15; poly(c, [0.5, -4, 0.5, 4, 6.5, 0]); c.fill(); c.fillRect(9, -4, 2, 8); c.fillRect(12.5, -4, 2, 8);
  } else if (kind === 'prev') {
    w = 13; c.fillRect(0.5, -4, 1.6, 8);
    poly(c, [7.5, -4, 7.5, 4, 2.5, 0]); c.fill(); poly(c, [12.5, -4, 12.5, 4, 7.5, 0]); c.fill();
  } else if (kind === 'next') {
    w = 13; poly(c, [0.5, -4, 0.5, 4, 5.5, 0]); c.fill(); poly(c, [5.5, -4, 5.5, 4, 10.5, 0]); c.fill();
    c.fillRect(10.9, -4, 1.6, 8);
  }
  c.restore();
  return w;
}

const GW = { menu: 38, tabs: 20, play: 15, prev: 13, next: 13 };

export function hints(c, list, a = 1, y = 228) {
  if (a <= 0.01 || !list || !list.length) return;
  c.save();
  c.globalAlpha = a;
  let total = 0;
  list = list.map(([g, label]) => [g, T(label)]);
  const ws = list.map(([g, label]) => {
    const gw = GW[g] || 14;
    const w = gw + 4 + tw(c, label, TYPE.small);
    total += w; return w;
  });
  const gap = 10;
  total += (list.length - 1) * gap;
  let x = Math.round((W - total) / 2);
  fillRR(c, x - 10, y - 10, total + 20, 20, 10, 'rgba(36,20,12,.78)');
  list.forEach(([g, label], i) => {
    const gw = glyph(c, g, x, y, '#FFFFFF');
    txt(c, label, x + gw + 4, y + 0.5, { size: TYPE.small, color: '#FFFFFF' });
    x += ws[i] + gap;
  });
  c.restore();
}

export function edgeHints(c, e, a = 1) {
  if (!e || a <= 0.01) return;
  c.save();
  c.globalAlpha = a;
  const y = 116, h = 46, w = 22;
  for (const side of ['left', 'right']) {
    if (!e[side]) continue;
    const s = side === 'left' ? -1 : 1;
    const nudge = Math.pow(Math.max(0, Math.sin(ui.t * 2.6)), 6) * 2.2 * s;
    const slide = (1 - a) * 10 * s;
    const cx = (s < 0 ? w / 2 - 1 : W - w / 2 + 1) + slide;
    fillRR(c, (s < 0 ? -12 : W - w) + slide, y - h / 2, w + 12, h, 11, 'rgba(40,24,14,.6)');
    glyph(c, s < 0 ? 'prev' : 'next', cx - 6.5 + nudge, y - 10, '#FFFFFF');
    icon(c, e[side], cx, y + 8.5, 14.5, '#FFFFFF', '#5A4030');
  }
  c.restore();
}

export const fx = {
  list: [],
  add(p) { this.list.push({ life: 0, max: 1, vx: 0, vy: 0, g: 0, rot: 0, vr: 0, size: 8, ...p }); },
  update(dt) {
    for (const p of this.list) {
      p.life += dt; p.vy += p.g * dt; p.x += p.vx * dt; p.y += p.vy * dt; p.rot += p.vr * dt;
      if (p.drag) { p.vx *= Math.exp(-p.drag * dt); p.vy *= Math.exp(-p.drag * dt); }
    }
    this.list = this.list.filter((p) => p.life < p.max);
  },
  draw(c) {
    for (const p of this.list) {
      const k = p.life / p.max;
      const a = k < 0.12 ? k / 0.12 : k > 0.7 ? 1 - (k - 0.7) / 0.3 : 1;
      const s = p.size * (p.grow ? 0.4 + ease.back(Math.min(1, k * 4)) * 0.6 : 1);
      c.save();
      c.globalAlpha = clamp(a);
      c.translate(p.x, p.y); c.rotate(p.rot);
      switch (p.type) {
        case 'heart': icon(c, 'heart', 0, 0, s, p.color || '#FF5C8A'); break;
        case 'star': c.fillStyle = p.color || '#FFD24A'; starPath(c, 0, 0, s / 2, 4, 0.34); c.fill(); break;
        case 'star5': c.fillStyle = p.color || '#FFD24A'; starPath(c, 0, 0, s / 2); c.fill(); break;
        case 'coin': c.scale(Math.abs(Math.cos(p.life * 9 + p.ph)) * 0.9 + 0.1, 1); icon(c, 'coin', 0, 0, s); break;
        case 'confetti': c.fillStyle = p.color; c.scale(1, Math.cos(p.life * 8 + p.ph)); c.fillRect(-s / 2, -s / 4, s, s / 2); break;
        case 'z': c.scale(s / p.size, s / p.size); txt(c, 'z', 0, 0, { size: Math.round(p.size), align: 'center', color: '#FFFFFF', stroke: '#6D5BD0', sw: 2.5 }); break;
        case 'bubble':
          c.strokeStyle = 'rgba(255,255,255,.95)'; c.lineWidth = 1.2; c.fillStyle = 'rgba(190,235,255,.35)';
          circ(c, 0, 0, s / 2); c.fill(); c.stroke();
          c.fillStyle = '#FFFFFF'; circ(c, -s * 0.16, -s * 0.16, s * 0.1); c.fill();
          break;
        case 'note': icon(c, 'note', 0, 0, s, p.color || '#FF6B9A'); break;
        case 'faith': icon(c, 'faith', 0, 0, s, p.color || '#FFE08A'); break;
        case 'dot': c.fillStyle = p.color || '#FFFFFF'; circ(c, 0, 0, s / 2); c.fill(); break;
        case 'ring': c.strokeStyle = p.color || '#FFFFFF'; c.lineWidth = 2 * (1 - k); circ(c, 0, 0, s * (0.3 + k)); c.stroke(); break;
        case 'vein': {
          c.strokeStyle = p.color || '#E8384F'; c.lineWidth = s * 0.16; c.lineCap = 'round';
          for (let i = 0; i < 4; i++) {
            c.save(); c.rotate(i * Math.PI / 2);
            c.beginPath(); c.moveTo(s * 0.12, -s * 0.48); c.quadraticCurveTo(s * 0.14, -s * 0.14, s * 0.48, -s * 0.12); c.stroke();
            c.restore();
          }
          break;
        }
        case 'puff': c.fillStyle = 'rgba(255,255,255,.85)'; circ(c, 0, 0, s * (0.3 + k * 0.4)); c.fill(); break;
        case 'text': c.scale(s / p.size, s / p.size); txt(c, p.text, 0, 0, { size: p.size, align: 'center', color: p.color || '#FFFFFF', stroke: p.stroke || '#5B3A1E', sw: 3 }); break;
        default: break;
      }
      c.restore();
    }
  },
  hearts(x, y, n = 3) {
    for (let i = 0; i < n; i++) this.add({ type: 'heart', x: x + (Math.random() - 0.5) * 30, y: y + (Math.random() - 0.5) * 10, vx: (Math.random() - 0.5) * 20, vy: -28 - Math.random() * 22, size: 9 + Math.random() * 6, max: 1.1 + Math.random() * 0.4, grow: true });
  },
  sparks(x, y, n = 8, color) {
    for (let i = 0; i < n; i++) { const a = Math.random() * P2, v = 30 + Math.random() * 60; this.add({ type: 'star', x, y, vx: Math.cos(a) * v, vy: Math.sin(a) * v, drag: 3, size: 6 + Math.random() * 7, max: 0.6 + Math.random() * 0.4, color, vr: 4 }); }
  },
  confetti(n = 60) {
    const cols = ['#FF5C8A', '#FFD24A', '#5BC8FF', '#7BE495', '#B39DFF', '#FF9F43'];
    for (let i = 0; i < n; i++) this.add({ type: 'confetti', x: Math.random() * W, y: -10 - Math.random() * 60, vx: (Math.random() - 0.5) * 40, vy: 50 + Math.random() * 70, g: 30, size: 5 + Math.random() * 4, max: 2.2 + Math.random(), color: cols[i % cols.length], ph: Math.random() * 6, vr: (Math.random() - 0.5) * 6 });
  },
  coins(x, y, n = 10) {
    for (let i = 0; i < n; i++) { const a = -Math.PI / 2 + (Math.random() - 0.5) * 2.2, v = 70 + Math.random() * 70; this.add({ type: 'coin', x, y, vx: Math.cos(a) * v, vy: Math.sin(a) * v, g: 260, size: 10 + Math.random() * 4, max: 0.9 + Math.random() * 0.4, ph: Math.random() * 6 }); }
  },
  text(x, y, text, color, size = TYPE.small, stroke) { this.add({ type: 'text', x, y, vy: -22, text, color, size, max: 0.9, grow: true, stroke }); },
  ring(x, y, color, size = 16) { this.add({ type: 'ring', x, y, color, size, max: 0.45 }); },
  clear() { this.list = []; },
};

const toastS = { msg: '', ic: null, t: 9, dur: 2 };
export function toast(msg, ic = null, dur = 2) { toastS.msg = msg; toastS.ic = ic; toastS.t = 0; toastS.dur = dur; }
const bannerS = { title: '', sub: '', t: 9, dur: 3 };
export function banner(title, sub = '', dur = 3) { bannerS.title = title; bannerS.sub = sub; bannerS.t = 0; bannerS.dur = dur; }

function drawToast(c) {
  const s = toastS;
  if (s.t > s.dur) return;
  const k = ease.back(prog(s.t, 0, 0.28)) * (1 - prog(s.t, s.dur - 0.2, 0.2));
  if (k <= 0) return;
  const pad = s.ic ? 40 : 24, lines = wrap(c, s.msg, 282 - pad, TYPE.body);
  const tw0 = Math.max(...lines.map((l) => tw(c, l, TYPE.body))), w = Math.ceil(tw0 + pad), h = 10 + lines.length * 18;
  c.save();
  c.translate(W / 2, 212 - h / 2); c.scale(0.6 + 0.4 * k, k);
  c.globalAlpha = clamp(k);
  panel(c, -w / 2, -h / 2, w, h, { r: Math.min(14, h / 2) });
  if (s.ic) icon(c, s.ic, -w / 2 + 17, 0, 18, TH.accent);
  lines.forEach((l, i) => txt(c, l, s.ic ? -w / 2 + 31 : 0, (i - (lines.length - 1) / 2) * 18 + 0.5, { align: s.ic ? 'left' : 'center' }));
  c.restore();
}
function drawBanner(c) {
  const s = bannerS;
  if (s.t > s.dur) return;
  const k = ease.back(prog(s.t, 0, 0.4)) * (1 - prog(s.t, s.dur - 0.25, 0.25));
  if (k <= 0) return;
  c.save();
  c.translate(W / 2, 42); c.scale(k, k);
  c.globalAlpha = clamp(k * 1.5);
  const size = tw(c, s.title, TYPE.title) + 50 <= 296 ? TYPE.title : TYPE.head;
  ribbon(c, 0, -16, s.title, { size, h: 28, minW: 150 });
  if (s.sub) {
    const w = tw(c, s.sub, TYPE.body) + 26;
    panel(c, -w / 2, 19, w, 24, { r: 12 });
    txt(c, s.sub, 0, 31.5, { align: 'center' });
  }
  c.restore();
}

export const ui = {
  stack: [], leaving: [], t: 0,
  letterbox: 0, letterT: 0,
  flash: 0,
  push(s) { s.t = 0; s.out = -1; this.stack.push(s); if (s.enter) s.enter(); return s; },
  pop() {
    const s = this.stack.pop();
    if (s) { s.out = 0; this.leaving.push(s); if (s.exit) s.exit(); }
    const top = this.top();
    if (top && top.resume) top.resume();
    return s;
  },
  popTo(base) { while (this.stack.length > 1 && this.top() !== base) this.pop(); },
  top() { return this.stack[this.stack.length - 1]; },
  input(e) { const s = this.top(); if (s && s.input && s.out < 0) s.input(e); },
  update(dt) {
    this.t += dt;
    toastS.t += dt; bannerS.t += dt;
    this.letterbox += (this.letterT - this.letterbox) * (1 - Math.exp(-dt * 7));
    this.flash = Math.max(0, this.flash - dt * 1.6);
    const top = this.top();
    for (const s of this.stack) { s.t += dt; if (s.update) s.update(dt, s === top); }
    for (const s of this.leaving) s.out += dt;
    this.leaving = this.leaving.filter((s) => s.out < 0.2);
    fx.update(dt);
  },
  draw(c) {
    const all = this.stack.concat(this.leaving);
    for (const s of this.stack) if (s.draw) s.draw(c, vis(s));
    for (const s of this.leaving) if (s.draw) s.draw(c, vis(s));
    if (this.letterbox > 0.01) {
      c.fillStyle = '#17121f';
      c.fillRect(0, 0, W, 18 * this.letterbox); c.fillRect(0, H - 18 * this.letterbox, W, 18 * this.letterbox);
    }
    fx.draw(c);
    for (const s of all) if (s.drawTop) s.drawTop(c, vis(s));
    drawBanner(c);
    drawToast(c);
    if (this.flash > 0) { c.fillStyle = `rgba(255,255,255,${clamp(this.flash)})`; c.fillRect(0, 0, W, H); }
  },
};
export function vis(s) { return s.out >= 0 ? 1 - clamp(s.out / 0.18) : clamp(s.t / 0.22); }
