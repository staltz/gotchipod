import * as THREE from 'three';
import { Animal, toon, flat, ell, RIM } from './animal.js';
import { W, H, SPECIES, ITEMS, HUD_THEMES } from './data.js';
import { t as T } from './i18n.js';

const V = (x, y, z) => new THREE.Vector3(x, y, z);
const ROOM_W = 27;
const WIDE = ROOM_W / 16;
const C = (hex) => new THREE.Color(hex);

function tex(w, h, draw, rx = 1, ry = 1) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  draw(c.getContext('2d'), w, h);
  const t = new THREE.CanvasTexture(c);
  t.colorSpace = THREE.SRGBColorSpace;
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.repeat.set(rx, ry);
  t.anisotropy = 8;
  return t;
}
function box(w, h, d, color, x = 0, y = 0, z = 0) {
  const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), typeof color === 'string' ? toon(color) : color);
  m.position.set(x, y, z); m.castShadow = true; m.receiveShadow = true;
  return m;
}
function cyl(rt, rb, h, color, x = 0, y = 0, z = 0, seg = 28) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(rt, rb, h, seg), typeof color === 'string' ? toon(color) : color);
  m.position.set(x, y, z); m.castShadow = true;
  return m;
}
function P(m, x, y, z) { m.position.set(x, y, z); return m; }
function star4(g, x, y, r) {
  g.beginPath();
  for (let i = 0; i < 8; i++) {
    const a = (i / 8) * Math.PI * 2, rr = i % 2 ? r * 0.35 : r;
    g.lineTo(x + Math.cos(a) * rr, y + Math.sin(a) * rr);
  }
  g.closePath(); g.fill();
}
function star5(g, x, y, r, rot = -Math.PI / 2) {
  g.beginPath();
  for (let i = 0; i < 10; i++) {
    const a = rot + (i / 10) * Math.PI * 2, rr = i % 2 ? r * 0.48 : r;
    g.lineTo(x + Math.cos(a) * rr, y + Math.sin(a) * rr);
  }
  g.closePath(); g.fill();
}

function rrShape(w, h, r) {
  const s = new THREE.Shape(), x = -w / 2, y = -h / 2;
  r = Math.min(r, w / 2, h / 2);
  s.moveTo(x + r, y); s.lineTo(x + w - r, y); s.quadraticCurveTo(x + w, y, x + w, y + r);
  s.lineTo(x + w, y + h - r); s.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
  s.lineTo(x + r, y + h); s.quadraticCurveTo(x, y + h, x, y + h - r);
  s.lineTo(x, y + r); s.quadraticCurveTo(x, y, x + r, y);
  return s;
}
function rbox(w, h, d, r, color, x = 0, y = 0, z = 0, b = 0.018) {
  b = Math.min(b, d / 2 - 0.001, w / 4, h / 4);
  const geo = new THREE.ExtrudeGeometry(rrShape(w - 2 * b, h - 2 * b, Math.max(0.002, r - b)), {
    depth: Math.max(0.001, d - 2 * b), bevelEnabled: true, bevelSize: b, bevelThickness: b, bevelSegments: 3, curveSegments: 8,
  });
  geo.center();
  const m = new THREE.Mesh(geo, typeof color === 'string' ? toon(color) : color);
  m.position.set(x, y, z); m.castShadow = true; m.receiveShadow = true;
  return m;
}
function slab(shape, depth, color, bev = 0.015) {
  const geo = new THREE.ExtrudeGeometry(shape, { depth, bevelEnabled: true, bevelSize: bev, bevelThickness: bev, bevelSegments: 3, curveSegments: 12 });
  const m = new THREE.Mesh(geo, typeof color === 'string' ? toon(color) : color);
  m.castShadow = true; m.receiveShadow = true;
  return m;
}
function heartShape(s) {
  const h = new THREE.Shape();
  h.moveTo(0, -0.9 * s);
  h.bezierCurveTo(-0.25 * s, -0.6 * s, -1 * s, -0.2 * s, -1 * s, 0.3 * s);
  h.bezierCurveTo(-1 * s, 0.85 * s, -0.3 * s, 1 * s, 0, 0.55 * s);
  h.bezierCurveTo(0.3 * s, 1 * s, 1 * s, 0.85 * s, 1 * s, 0.3 * s);
  h.bezierCurveTo(1 * s, -0.2 * s, 0.25 * s, -0.6 * s, 0, -0.9 * s);
  return h;
}
function stick(a, b, r, color, seg = 10) {
  const d = new THREE.Vector3().subVectors(b, a), len = d.length();
  const m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, len, seg), typeof color === 'string' ? toon(color) : color);
  m.position.copy(a).addScaledVector(d, 0.5);
  m.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), d.normalize());
  m.castShadow = true;
  return m;
}
function ringShape(rx, ry, t) {
  const s = new THREE.Shape(); s.absellipse(0, 0, rx, ry, 0, Math.PI * 2, false, 0);
  const h = new THREE.Path(); h.absellipse(0, 0, rx - t, ry - t, 0, Math.PI * 2, true, 0); s.holes.push(h);
  return s;
}
function mirrorTex() {
  return tex(64, 128, (g, w, h) => {
    const gr = g.createLinearGradient(0, 0, w, h); gr.addColorStop(0, '#F4FBFF'); gr.addColorStop(0.5, '#BFE3F2'); gr.addColorStop(1, '#9ACFE6');
    g.fillStyle = gr; g.fillRect(0, 0, w, h);
    g.strokeStyle = 'rgba(255,255,255,.85)'; g.lineWidth = 7; g.beginPath(); g.moveTo(8, 60); g.lineTo(46, 20); g.stroke();
    g.lineWidth = 3; g.beginPath(); g.moveTo(14, 78); g.lineTo(52, 38); g.stroke();
  });
}
function shirtShape() {
  const s = new THREE.Shape();
  s.moveTo(-0.06, -0.02); s.lineTo(-0.16, -0.05); s.lineTo(-0.27, -0.17); s.lineTo(-0.2, -0.26); s.lineTo(-0.145, -0.21);
  s.lineTo(-0.145, -0.56); s.quadraticCurveTo(0, -0.59, 0.145, -0.56);
  s.lineTo(0.145, -0.21); s.lineTo(0.2, -0.26); s.lineTo(0.27, -0.17); s.lineTo(0.16, -0.05); s.lineTo(0.06, -0.02);
  s.quadraticCurveTo(0, -0.09, -0.06, -0.02);
  return s;
}
function dressShape() {
  const s = new THREE.Shape();
  s.moveTo(-0.055, -0.02); s.lineTo(-0.13, -0.05); s.lineTo(-0.12, -0.25); s.quadraticCurveTo(-0.24, -0.5, -0.25, -0.68);
  s.quadraticCurveTo(0, -0.73, 0.25, -0.68); s.quadraticCurveTo(0.24, -0.5, 0.12, -0.25); s.lineTo(0.13, -0.05); s.lineTo(0.055, -0.02);
  s.quadraticCurveTo(0, -0.08, -0.055, -0.02);
  return s;
}
function coatShape() {
  const s = new THREE.Shape();
  s.moveTo(-0.06, -0.02); s.lineTo(-0.17, -0.05); s.lineTo(-0.28, -0.2); s.lineTo(-0.25, -0.5); s.lineTo(-0.18, -0.5); s.lineTo(-0.17, -0.3);
  s.lineTo(-0.18, -0.78); s.quadraticCurveTo(0, -0.81, 0.18, -0.78);
  s.lineTo(0.17, -0.3); s.lineTo(0.18, -0.5); s.lineTo(0.25, -0.5); s.lineTo(0.28, -0.2); s.lineTo(0.17, -0.05); s.lineTo(0.06, -0.02);
  s.quadraticCurveTo(0, -0.1, -0.06, -0.02);
  return s;
}

function wallpaperTex(id) {
  switch (id) {
    case 'wp_mint':
      return tex(128, 128, (g, w) => {
        g.fillStyle = '#BDEAD6'; g.fillRect(0, 0, w, w);
        g.fillStyle = '#E2F8EE';
        for (const [x, y] of [[32, 32], [96, 96]]) { g.beginPath(); g.arc(x, y, 10, 0, 7); g.fill(); }
      }, 11, 4.8);
    case 'wp_sky':
      return tex(256, 256, (g, w) => {
        g.fillStyle = '#A8D9F8'; g.fillRect(0, 0, w, w);
        g.fillStyle = '#FFFFFF';
        const cloud = (x, y, s) => { for (const [dx, dy, r] of [[0, 0, 22], [24, 6, 17], [-24, 7, 16], [8, -12, 16]]) { g.beginPath(); g.arc(x + dx * s, y + dy * s, r * s, 0, 7); g.fill(); } g.fillRect(x - 38 * s, y + 6 * s, 76 * s, 17 * s); };
        cloud(70, 70, 1); cloud(190, 190, 0.8);
      }, 5.5, 2.4);
    case 'wp_night':
      return tex(256, 256, (g, w) => {
        g.fillStyle = '#35337C'; g.fillRect(0, 0, w, w);
        g.fillStyle = '#FFE08A';
        star4(g, 60, 60, 14); star4(g, 190, 150, 10); star4(g, 110, 210, 8);
        g.fillStyle = '#C9C6FF';
        for (const [x, y] of [[150, 40], [30, 150], [220, 80], [80, 120], [230, 230], [150, 250]]) { g.beginPath(); g.arc(x, y, 2.6, 0, 7); g.fill(); }
        g.fillStyle = '#FFE9A8'; g.beginPath(); g.arc(196, 44, 15, 0, 7); g.fill();
        g.fillStyle = '#35337C'; g.beginPath(); g.arc(203, 39, 13, 0, 7); g.fill();
      }, 5.5, 2.4);
    default:
      return tex(128, 128, (g, w) => {
        g.fillStyle = '#FFD7BC'; g.fillRect(0, 0, w, w);
        g.fillStyle = '#FFCAAA'; g.fillRect(0, 0, 32, w); g.fillRect(64, 0, 32, w);
        g.fillStyle = '#FFE4D2'; for (const x of [0, 32, 64, 96]) g.fillRect(x, 0, 3, w);
      }, 6.5, 3);
  }
}

function floorTex(id) {
  switch (id) {
    case 'fl_tatami':
      return tex(256, 256, (g, w) => {
        g.fillStyle = '#CFD594'; g.fillRect(0, 0, w, w);
        g.strokeStyle = '#C3CA86'; g.lineWidth = 2;
        for (let y = 4; y < w; y += 7) { g.beginPath(); g.moveTo(0, y); g.lineTo(w, y); g.stroke(); }
        g.fillStyle = '#74864F'; g.fillRect(0, 0, w, 9); g.fillRect(0, 128, w, 9); g.fillRect(0, 0, 9, 128); g.fillRect(128, 128, 9, 128);
        g.fillStyle = '#8A9C62'; g.fillRect(0, 3, w, 2); g.fillRect(0, 131, w, 2);
      }, 5, 3.4);
    case 'fl_check':
      return tex(128, 128, (g, w) => {
        g.fillStyle = '#FFF4F7'; g.fillRect(0, 0, w, w);
        g.fillStyle = '#F8C4D2'; g.fillRect(0, 0, 64, 64); g.fillRect(64, 64, 64, 64);
        g.strokeStyle = 'rgba(190,120,140,.25)'; g.lineWidth = 2; g.strokeRect(0, 0, 64, 64); g.strokeRect(64, 64, 64, 64); g.strokeRect(64, 0, 64, 64); g.strokeRect(0, 64, 64, 64);
      }, 9, 6.2);
    default:
      return tex(256, 256, (g, w) => {
        const cols = ['#E2AD72', '#D9A064', '#E7B67E', '#DDA76B'];
        for (let i = 0; i < 4; i++) {
          g.fillStyle = cols[i]; g.fillRect(i * 64, 0, 64, w);
          g.strokeStyle = 'rgba(150,95,45,.22)'; g.lineWidth = 1.5;
          for (let k = 0; k < 3; k++) { const x = i * 64 + 14 + k * 18; g.beginPath(); g.moveTo(x, 0); g.bezierCurveTo(x + 5, 80, x - 5, 170, x, w); g.stroke(); }
          g.fillStyle = '#B67C45'; g.fillRect(i * 64, 0, 2.5, w);
          g.fillRect(i * 64, (i * 97 + 40) % 256, 64, 2.5);
        }
      }, 8, 5.5);
  }
}

function rugTex(id) {
  return tex(256, 256, (g, w) => {
    const c = w / 2;
    const ring = (r, col) => { g.fillStyle = col; g.beginPath(); g.arc(c, c, r, 0, 7); g.fill(); };
    if (id === 'rug_flower') {
      ring(128, '#FF8FAB'); ring(112, '#FFB3C6'); ring(104, '#FF9EB5');
      g.fillStyle = '#FFF5F8';
      for (let i = 0; i < 8; i++) { const a = (i / 8) * Math.PI * 2; g.beginPath(); g.ellipse(c + Math.cos(a) * 46, c + Math.sin(a) * 46, 34, 20, a, 0, 7); g.fill(); }
      ring(24, '#FFD166');
    } else if (id === 'rug_star') {
      ring(128, '#3A0CA3'); ring(116, '#7B93FF'); ring(108, '#4361EE');
      g.fillStyle = '#FFD166'; star5(g, c, c + 4, 50);
      g.fillStyle = '#FFE9A8';
      for (let i = 0; i < 6; i++) { const a = (i / 6) * Math.PI * 2 + 0.5; star5(g, c + Math.cos(a) * 82, c + Math.sin(a) * 82, 11); }
    } else {
      ring(128, '#F1D49C'); ring(114, '#FFF6E2'); ring(104, '#F8E3B8'); ring(98, '#FFF4DC');
      g.fillStyle = '#F6E2B6';
      for (let i = 0; i < 12; i++) { const a = (i / 12) * Math.PI * 2; g.beginPath(); g.arc(c + Math.cos(a) * 74, c + Math.sin(a) * 74, 6, 0, 7); g.fill(); }
    }
  });
}

const NIGHT = { top: '#0B1033', bot: '#222C66', key: '#8FA8FF', keyI: 0.5, sky: '#6470BD', gnd: '#2B2850', hemiI: 0.95, rim: '#9FB4FF', day: 0 };
const DAYE = { top: '#4FB2F5', bot: '#D7F0FF', key: '#FFF3DA', keyI: 1.5, sky: '#FFFFFF', gnd: '#EFD3B5', hemiI: 1.7, rim: '#FFF4DE', day: 1 };
const ENV = [
  [0, NIGHT], [5.2, NIGHT],
  [6.8, { top: '#5B6FB8', bot: '#FFC2A0', key: '#FFCBA6', keyI: 1.15, sky: '#E5D3EE', gnd: '#C39C92', hemiI: 1.4, rim: '#FFD9B8', day: 0.6 }],
  [8.5, DAYE], [16.5, DAYE],
  [18.6, { top: '#5F6FC2', bot: '#FFA36C', key: '#FFB877', keyI: 1.4, sky: '#FFDCC6', gnd: '#D0A084', hemiI: 1.45, rim: '#FFC38F', day: 0.6 }],
  [20.2, { top: '#2A2F6E', bot: '#7A5A9A', key: '#B8A8E8', keyI: 0.8, sky: '#A49DD8', gnd: '#514670', hemiI: 1.15, rim: '#C9B8FF', day: 0.15 }],
  [21.5, NIGHT], [24, NIGHT],
];
const INTERIOR = { key: '#FFE6C0', keyI: 1.4, sky: '#FFF3E0', gnd: '#E2BE98', hemiI: 1.6, rim: '#FFE9C8' };

function envAt(hour) {
  let i = 0;
  while (i < ENV.length - 2 && hour >= ENV[i + 1][0]) i++;
  const [h0, a] = ENV[i], [h1, b] = ENV[i + 1];
  const k = Math.max(0, Math.min(1, (hour - h0) / (h1 - h0)));
  const out = {};
  for (const key of ['top', 'bot', 'key', 'sky', 'gnd', 'rim']) out[key] = C(a[key]).lerp(C(b[key]), k);
  for (const key of ['keyI', 'hemiI', 'day']) out[key] = a[key] + (b[key] - a[key]) * k;
  return out;
}

export class World {
  constructor(canvas) {
    const r = this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: false });
    r.setPixelRatio(1);
    r.shadowMap.enabled = true;
    r.shadowMap.type = THREE.PCFSoftShadowMap;
    this.bw = W; this.bh = H;
    this.signs = [];

    const scene = this.scene = new THREE.Scene();
    scene.background = C('#191730');
    this.cam = new THREE.PerspectiveCamera(28, W / H, 0.1, 80);

    this.hemi = new THREE.HemisphereLight(0xffffff, 0xefd3b5, 1.7);
    scene.add(this.hemi);
    const key = this.key = new THREE.DirectionalLight(0xffffff, 1.5);
    key.position.set(-3.4, 6.5, 5);
    key.castShadow = true;
    key.shadow.mapSize.set(2048, 2048);
    Object.assign(key.shadow.camera, { left: -11.5, right: 11.5, top: 7, bottom: -7, near: 0.5, far: 26 });
    key.shadow.bias = -0.0006; key.shadow.normalBias = 0.03; key.shadow.radius = 5;
    key.shadow.intensity = 0.5;
    scene.add(key);
    this.nightLight = new THREE.PointLight('#FFC27A', 0, 6, 1.4);
    this.nightLight.position.set(1.0, 1.1, -0.3);
    scene.add(this.nightLight);

    this.room = new THREE.Group(); scene.add(this.room);
    this.stage = new THREE.Group(); this.stage.visible = false; scene.add(this.stage);
    this.roomIds = {};
    this.buildRoom();
    this.buildStage();
    this.buildProps();

    this.pet = null;
    this.focus = V(0, 0, 0); this.focusT = V(0, 0, 0);
    this.shotName = 'home';
    this.camPos = V(0, 2, 7.4); this.camLook = V(0, 1, 0); this.camOff = 0;
    this.snapCam = true;
    this.hour = -1; this.lights = 1; this.lightsT = 1; this.sleepGlow = 0;
    this.env = envAt(12);
    this.t = 0;
    this._v = V(0, 0, 0);

    this.pScene = new THREE.Scene();
    this.pScene.add(new THREE.HemisphereLight(0xffffff, 0xf2d7bd, 1.75));
    const pk = new THREE.DirectionalLight(0xfff3da, 1.45); pk.position.set(-2.5, 4, 5); this.pScene.add(pk);
    this.pCam = new THREE.PerspectiveCamera(22, 1, 0.1, 30);
    this.portraits = new Map();
  }

  relabel() { for (const f of this.signs) f(); }

  resize(bw, bh) {
    this.bw = bw; this.bh = bh;
    this.renderer.setSize(bw, bh, false);
  }

  buildRoom() {
    const room = this.room;
    this.floorMat = toon('#FFFFFF');
    const floor = new THREE.Mesh(new THREE.PlaneGeometry(ROOM_W, 11), this.floorMat);
    floor.rotation.x = -Math.PI / 2; floor.position.set(0, 0, 2.9); floor.receiveShadow = true;
    room.add(floor);
    this.wallMat = toon('#FFFFFF');
    const wall = new THREE.Mesh(new THREE.PlaneGeometry(ROOM_W, 7), this.wallMat);
    wall.position.set(0, 3.5, -2.6); wall.receiveShadow = true;
    room.add(wall);
    room.add(box(ROOM_W, 0.2, 0.08, '#FFF8EE', 0, 0.1, -2.56));

    const win = new THREE.Group(); win.position.set(-0.95, 1.95, -2.6);
    this.skyCanvas = document.createElement('canvas'); this.skyCanvas.width = this.skyCanvas.height = 128;
    this.skyTex = new THREE.CanvasTexture(this.skyCanvas); this.skyTex.colorSpace = THREE.SRGBColorSpace;
    const sky = new THREE.Mesh(new THREE.PlaneGeometry(1.34, 1.34), flat('#FFFFFF', { map: this.skyTex }));
    sky.position.z = 0.012; win.add(sky);
    const fr = toon('#FFFDF8');
    win.add(box(1.52, 0.1, 0.12, fr, 0, 0.71, 0.05), box(1.52, 0.1, 0.12, fr, 0, -0.71, 0.05));
    win.add(box(0.1, 1.5, 0.12, fr, 0.71, 0, 0.05), box(0.1, 1.5, 0.12, fr, -0.71, 0, 0.05));
    win.add(box(0.05, 1.34, 0.06, fr, 0, 0, 0.04), box(1.34, 0.05, 0.06, fr, 0, 0, 0.04));
    win.add(box(1.74, 0.07, 0.26, fr, 0, -0.79, 0.12));
    const rod = cyl(0.028, 0.028, 2.2, '#B98558', 0, 0.9, 0.16); rod.rotation.z = Math.PI / 2; win.add(rod);
    win.add(P(ell(0.055, 0.055, 0.055, toon('#B98558')), 1.1, 0.9, 0.16), P(ell(0.055, 0.055, 0.055, toon('#B98558')), -1.1, 0.9, 0.16));
    const mCur = toon('#FFF4F1'), mFold = toon('#F6DAD6'), mTie = toon('#FF9FB5');
    const drape = new THREE.Shape();
    drape.moveTo(1.08, 0.93); drape.lineTo(0.24, 0.93);
    drape.bezierCurveTo(0.3, 0.5, 0.58, 0.06, 0.83, -0.22);
    drape.bezierCurveTo(0.8, -0.5, 0.75, -0.78, 0.72, -0.98);
    drape.quadraticCurveTo(0.78, -1.07, 0.84, -0.99);
    drape.quadraticCurveTo(0.9, -1.07, 0.96, -0.99);
    drape.quadraticCurveTo(1.03, -1.07, 1.1, -0.98);
    drape.lineTo(1.08, 0.93);
    const drapeGeo = new THREE.ExtrudeGeometry(drape, { depth: 0.04, bevelEnabled: true, bevelSize: 0.025, bevelThickness: 0.025, bevelSegments: 3, curveSegments: 14 });
    const fold = (x0, x1, y1, wd) => {
      const f = new THREE.Shape();
      f.moveTo(x0 - wd, 0.9); f.lineTo(x0 + wd, 0.9); f.quadraticCurveTo((x0 + x1) / 2 + 0.05, (0.9 + y1) / 2, x1 + wd * 0.3, y1); f.lineTo(x1 - wd * 0.3, y1);
      f.quadraticCurveTo((x0 + x1) / 2 + 0.02, (0.9 + y1) / 2, x0 - wd, 0.9);
      return new THREE.ShapeGeometry(f, 8);
    };
    const foldGeos = [fold(0.46, 0.88, -0.18, 0.016), fold(0.66, 0.93, -0.18, 0.016), fold(0.86, 0.99, -0.18, 0.014)];
    for (const sd of [1, -1]) {
      const cg = new THREE.Group(); cg.scale.x = sd; cg.position.z = 0.13;
      const dm = new THREE.Mesh(drapeGeo, mCur); dm.castShadow = true; cg.add(dm);
      for (const fg of foldGeos) { const fm = new THREE.Mesh(fg, mFold); fm.position.z = 0.068; if (sd < 0) fm.material = mFold; cg.add(fm); }
      for (const fx of [0.8, 0.9, 1.0]) { const lf = new THREE.Mesh(fold(fx, fx - 0.02, -0.92, 0.012), mFold); lf.scale.y = 0.62; lf.position.set(0, -0.86, 0.068); cg.add(lf); }
      cg.add(P(ell(0.16, 0.05, 0.075, mTie), 0.95, -0.22, 0.06), P(ell(0.05, 0.05, 0.05, mTie), 1.09, -0.22, 0.07));
      win.add(cg);
    }
    mFold.side = THREE.DoubleSide; mCur.side = THREE.DoubleSide;
    room.add(win);

    const bed = new THREE.Group(); bed.position.set(1.65, 0, -1.35);
    const b1 = ell(0.82, 0.2, 0.66, toon('#8FCDE8')); b1.position.y = 0.16; b1.receiveShadow = true;
    const b2 = ell(0.62, 0.13, 0.48, toon('#FFF6E6')); b2.position.y = 0.3; b2.receiveShadow = true;
    bed.add(b1, b2);
    for (let i = 0; i < 10; i++) {
      const a = (i / 10) * Math.PI * 2;
      bed.add(P(ell(0.05, 0.05, 0.05, toon('#FFFFFF')), Math.cos(a) * 0.79, 0.2, Math.sin(a) * 0.63));
    }
    room.add(bed);
    this.bedPos = V(1.65, 0.36, -1.33);

    this.rugMat = toon('#FFFFFF');
    const rug = new THREE.Mesh(new THREE.CircleGeometry(1.75, 56), this.rugMat);
    rug.rotation.x = -Math.PI / 2; rug.position.set(0, 0.012, 0.25); rug.receiveShadow = true;
    room.add(rug);

    this.slots = {
      plant: P(new THREE.Group(), 2.85, 0, -2.0),
      wall: P(new THREE.Group(), 1.3, 2.25, -2.56),
      furn: P(new THREE.Group(), -2.75, 0, -1.95),
    };
    room.add(this.slots.plant, this.slots.wall, this.slots.furn);
    this.clockHands = null; this.lampGlow = null; this.bulbs = [];
    this.buildStations();

    this.messes = [];
    const mM = toon('#9A6A4A');
    for (const [x, z] of [[-1.55, 0.95], [1.3, 1.2], [-0.5, 1.65]]) {
      const g = new THREE.Group(); g.position.set(x, 0, z);
      g.add(P(ell(0.15, 0.08, 0.15, mM), 0, 0.07, 0), P(ell(0.11, 0.07, 0.11, mM), 0, 0.16, 0), P(ell(0.065, 0.065, 0.065, mM), 0, 0.24, 0));
      g.visible = false; g.scale.setScalar(0.9);
      room.add(g); this.messes.push(g);
    }
  }

  buildStations() {
    const room = this.room;
    this.station = null;
    this.stationK = { wardrobe: 0, shop: 0 };
    const st = (pet, at, out = 0) => ({ pet, at, out });
    this.stops = {
      'wardrobe:clothes': st(V(-4.05, 0, -0.55)),
      'wardrobe:acc': st(V(-6.15, 0, -0.45), null, 0.22),
      'wardrobe:hud': st(null, V(-9.08, 0.95, -1.7)),
      'wardrobe:room': st(null),
      'shop:clothes': st(V(4.45, 0, -0.55)),
      'shop:acc': st(V(6.55, 0, -0.5)),
      'shop:hud': st(null, V(8.8, 0.82, -1.9)),
      'shop:room': st(null),
    };

    const paint = toon('#A8D8C2'), paint2 = toon('#C4E7D6'), trim = toon('#FFF8EC'), inside = toon('#6FA58D');
    const gold = toon('#F2BE4E'), wood = toon('#C98F5A');
    const wd = new THREE.Group(); wd.position.set(-4.5, 0, -2.24); room.add(wd);
    const D = 0.62, FZ = D / 2;
    wd.add(rbox(0.09, 2.0, D, 0.03, paint, -0.715, 1.13, 0), rbox(0.09, 2.0, D, 0.03, paint, 0.715, 1.13, 0));
    wd.add(box(1.36, 1.98, 0.04, inside, 0, 1.13, -FZ + 0.03));
    wd.add(rbox(1.52, 0.14, D + 0.02, 0.04, paint, 0, 0.2, 0));
    wd.add(rbox(1.6, 0.09, D + 0.08, 0.04, trim, 0, 2.15, 0.02), rbox(1.52, 0.07, D + 0.02, 0.03, paint, 0, 2.08, 0));
    wd.add(rbox(1.66, 0.05, D + 0.12, 0.025, paint, 0, 2.21, 0.03));
    const crest = new THREE.Shape();
    crest.moveTo(-0.66, 0); crest.lineTo(-0.66, 0.05);
    crest.bezierCurveTo(-0.4, 0.07, -0.22, 0.27, 0, 0.27); crest.bezierCurveTo(0.22, 0.27, 0.4, 0.07, 0.66, 0.05);
    crest.lineTo(0.66, 0); crest.lineTo(-0.66, 0);
    const cr = slab(crest, 0.05, trim, 0.012); cr.position.set(0, 2.22, FZ - 0.02); wd.add(cr);
    const hm = slab(heartShape(0.075), 0.02, toon('#FF8FAB'), 0.01); hm.position.set(0, 2.36, FZ + 0.04); wd.add(hm);
    for (const x of [-0.64, 0.64]) for (const z of [-0.22, 0.22]) wd.add(P(ell(0.075, 0.07, 0.075, wood), x, 0.07, z));
    wd.add(rbox(1.36, 0.05, D - 0.06, 0.02, paint, 0, 0.66, 0));
    wd.add(rbox(1.36, 0.36, 0.05, 0.05, paint2, 0, 0.45, FZ - 0.01));
    wd.add(rbox(1.18, 0.24, 0.02, 0.05, trim, 0, 0.45, FZ + 0.015), rbox(1.1, 0.17, 0.02, 0.04, paint2, 0, 0.45, FZ + 0.025));
    for (const x of [-0.3, 0.3]) wd.add(P(ell(0.04, 0.04, 0.03, gold), x, 0.45, FZ + 0.05));
    const fold = ['#F6C453', '#FF8FAB', '#7BC6E8', '#FFFFFF', '#E4572E', '#B8E0A6'];
    for (let i = 0; i < 3; i++) wd.add(rbox(0.32, 0.075, 0.26, 0.035, fold[i], -0.4 + (i % 2) * 0.015, 0.73 + i * 0.075, 0.02));
    for (let i = 0; i < 2; i++) wd.add(rbox(0.3, 0.075, 0.26, 0.035, fold[i + 3], 0.4 - (i % 2) * 0.015, 0.73 + i * 0.075, 0.02));
    wd.add(cyl(0.15, 0.15, 0.2, '#FFD6E0', 0.04, 0.79, -0.04), cyl(0.16, 0.16, 0.04, '#FF8FAB', 0.04, 0.9, -0.04));
    const rail = cyl(0.018, 0.018, 1.34, '#E8D9C0', 0, 1.9, -0.02, 10); rail.rotation.z = Math.PI / 2; wd.add(rail);
    const garments = [[shirtShape, '#E4572E', -0.46], [dressShape, '#FFD23F', -0.22], [coatShape, '#4F7CAC', 0.02], [shirtShape, '#FFFFFF', 0.26], [dressShape, '#2EC4B6', 0.47]];
    const mHang = toon('#C98F5A');
    garments.forEach(([shape, col, x], i) => {
      const g = new THREE.Group(); g.position.set(x, 1.9, -0.05 + (i % 2) * 0.06); g.rotation.y = (i % 2 ? -0.28 : 0.22);
      const hook = new THREE.Mesh(new THREE.TorusGeometry(0.03, 0.006, 6, 14, Math.PI * 1.4), mHang); hook.position.y = 0.0; hook.rotation.z = -0.2; g.add(hook);
      const bar = box(0.3, 0.014, 0.014, mHang, 0, -0.04, 0); g.add(bar);
      const m = slab(shape(), 0.035, col, 0.02); m.position.set(0, -0.02, -0.03); g.add(m);
      if (col === '#FFFFFF') { for (const y of [-0.22, -0.32, -0.42]) g.add(P(ell(0.016, 0.016, 0.01, toon('#2B4C7E')), 0, y, 0.03)); }
      if (shape === coatShape) { for (const y of [-0.28, -0.42, -0.56]) g.add(P(ell(0.018, 0.018, 0.01, gold), 0.07, y, 0.03)); }
      wd.add(g);
    });
    this.doors = [];
    for (const sd of [-1, 1]) {
      const pv = new THREE.Group(); pv.position.set(sd * 0.71, 1.37, FZ + 0.03); wd.add(pv);
      const dg = new THREE.Group(); dg.position.x = -sd * 0.355; pv.add(dg);
      dg.add(rbox(0.7, 1.38, 0.05, 0.05, paint));
      dg.add(rbox(0.5, 1.1, 0.02, 0.06, trim, 0, 0.02, 0.03), rbox(0.43, 1.02, 0.02, 0.05, paint2, 0, 0.02, 0.04));
      const dh = slab(heartShape(0.05), 0.012, toon('#FF8FAB'), 0.006); dh.position.set(0, 0.36, 0.05); dg.add(dh);
      dg.add(P(ell(0.035, 0.035, 0.03, gold), sd * -0.29, 0, 0.05), P(ell(0.03, 0.03, 0.025, gold), sd * -0.29, 0, -0.04));
      if (sd > 0) {
        const mirT = mirrorTex();
        const fr = new THREE.Mesh(new THREE.CircleGeometry(1, 40), gold); fr.scale.set(0.25, 0.5, 1); fr.position.set(0.02, 0.02, -0.031); fr.rotation.y = Math.PI; dg.add(fr);
        const mi = new THREE.Mesh(new THREE.CircleGeometry(1, 40), flat('#FFFFFF', { map: mirT })); mi.scale.set(0.215, 0.46, 1); mi.position.set(0.02, 0.02, -0.036); mi.rotation.y = Math.PI; dg.add(mi);
      } else {
        dg.add(P(ell(0.02, 0.02, 0.03, gold), 0.1, 0.4, -0.05), P(ell(0.02, 0.02, 0.03, gold), -0.12, 0.4, -0.05));
        const sc = rbox(0.09, 0.62, 0.03, 0.04, '#D7263D', 0.1, 0.1, -0.06); dg.add(sc);
        for (let i = 0; i < 3; i++) dg.add(box(0.09, 0.025, 0.035, trim, 0.1, -0.12 + i * 0.05, -0.065));
        const bg = rbox(0.2, 0.17, 0.06, 0.05, '#FFB4A2', -0.12, 0.22, -0.07); dg.add(bg);
        const hd = new THREE.Mesh(new THREE.TorusGeometry(0.07, 0.012, 6, 16, Math.PI), toon('#E07A5F')); hd.position.set(-0.12, 0.3, -0.07); dg.add(hd);
      }
      this.doors.push({ pv, sd });
    }

    const sh = new THREE.Group(); sh.position.set(6.7, 0, 0); room.add(sh);
    const cream = toon('#FFF6E6'), blue = toon('#8FCDE8'), blue2 = toon('#7BBFDC'), dark = toon('#B97D42');
    const CZ = -1.6;
    sh.add(rbox(1.66, 0.06, 0.5, 0.02, dark, 0, 0.03, CZ));
    sh.add(rbox(1.7, 0.78, 0.56, 0.04, cream, 0, 0.45, CZ));
    sh.add(rbox(1.58, 0.62, 0.03, 0.05, blue, 0, 0.44, CZ + 0.285));
    for (let i = -3; i <= 3; i++) sh.add(box(0.018, 0.56, 0.02, blue2, i * 0.2, 0.44, CZ + 0.3));
    sh.add(rbox(1.84, 0.08, 0.66, 0.035, wood, 0, 0.88, CZ + 0.02));
    const badge = new THREE.Mesh(new THREE.CircleGeometry(0.13, 32), toon('#FFF6E6')); badge.position.set(0, 0.48, CZ + 0.31); sh.add(badge);
    const coinM = new THREE.Mesh(new THREE.CylinderGeometry(0.095, 0.095, 0.03, 28), toon('#FFC93C')); coinM.rotation.x = Math.PI / 2; coinM.position.set(0, 0.48, CZ + 0.32); coinM.castShadow = true; sh.add(coinM);
    const coinS = slab(heartShape(0.04), 0.01, toon('#FF8FAB'), 0.005); coinS.position.set(0, 0.48, CZ + 0.335); sh.add(coinS);
    const reg = new THREE.Group(); reg.position.set(0.48, 0.92, CZ - 0.02); reg.rotation.y = -0.35; sh.add(reg);
    reg.add(rbox(0.4, 0.17, 0.3, 0.05, '#FF9FB5', 0, 0.085, 0));
    const keys = rbox(0.34, 0.05, 0.18, 0.03, '#FFD6E0', 0, 0.2, 0.03); keys.rotation.x = 0.45; reg.add(keys);
    const kc = ['#FFFFFF', '#FFE066', '#7BDFF2'];
    for (let i = 0; i < 6; i++) { const k = ell(0.022, 0.012, 0.022, toon(kc[i % 3])); k.position.set(-0.09 + (i % 3) * 0.09, 0.23 - Math.floor(i / 3) * 0.035, 0.0 + Math.floor(i / 3) * 0.07); reg.add(k); }
    reg.add(cyl(0.015, 0.015, 0.1, '#E07A9A', 0, 0.25, -0.1, 8));
    reg.add(rbox(0.2, 0.1, 0.04, 0.03, '#E07A9A', 0, 0.33, -0.1), box(0.15, 0.055, 0.01, flat('#7EE0B8'), 0, 0.33, -0.077));
    const jar = new THREE.Group(); jar.position.set(-0.55, 0.92, CZ + 0.04); sh.add(jar);
    jar.add(cyl(0.085, 0.085, 0.1, '#FFC93C', 0, 0.06, 0));
    for (const [x, y, z] of [[0.03, 0.13, 0.02], [-0.03, 0.14, -0.02], [0, 0.155, 0.03]]) { const c = cyl(0.03, 0.03, 0.01, '#FFD86B', x, y, z, 14); c.rotation.x = 0.4; jar.add(c); }
    const glass = cyl(0.1, 0.1, 0.24, toon('#E8F6FF', { transparent: true, opacity: 0.38, depthWrite: false }), 0, 0.12, 0); glass.castShadow = false; jar.add(glass);
    jar.add(cyl(0.106, 0.106, 0.03, '#FF8FAB', 0, 0.25, 0));
    const bell = new THREE.Group(); bell.position.set(-0.2, 0.92, CZ + 0.1); sh.add(bell);
    bell.add(cyl(0.08, 0.08, 0.02, dark, 0, 0.01, 0));
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.065, 20, 10, 0, Math.PI * 2, 0, Math.PI / 2), gold); dome.position.y = 0.02; dome.castShadow = true; bell.add(dome);
    bell.add(P(ell(0.014, 0.018, 0.014, gold), 0, 0.095, 0));
    const BZ = -2.44;
    for (const y of [1.2, 1.68]) {
      sh.add(rbox(1.6, 0.05, 0.3, 0.02, wood, 0, y, BZ));
      for (const x of [-0.6, 0.6]) sh.add(box(0.04, 0.12, 0.2, dark, x, y - 0.08, BZ - 0.04));
    }
    const hat1 = new THREE.Group(); hat1.position.set(-0.5, 1.225, BZ); sh.add(hat1);
    hat1.add(cyl(0.2, 0.2, 0.02, '#F2D58A', 0, 0.01, 0), P(new THREE.Mesh(new THREE.SphereGeometry(0.11, 20, 10, 0, Math.PI * 2, 0, Math.PI / 2), toon('#F2D58A')), 0, 0.015, 0), cyl(0.112, 0.112, 0.035, '#E4572E', 0, 0.035, 0));
    const hat2 = new THREE.Group(); hat2.position.set(0.02, 1.225, BZ); sh.add(hat2);
    hat2.add(P(new THREE.Mesh(new THREE.SphereGeometry(0.12, 20, 12, 0, Math.PI * 2, 0, Math.PI / 2), toon('#3A86FF')), 0, 0.02, 0), cyl(0.125, 0.125, 0.05, '#FFFFFF', 0, 0.03, 0), P(ell(0.05, 0.05, 0.05, toon('#FFFFFF')), 0, 0.15, 0));
    hat2.children.forEach((c) => { c.castShadow = true; });
    const party = new THREE.Mesh(new THREE.ConeGeometry(0.09, 0.26, 20), toon('#FF70A6')); party.position.set(0.48, 1.355, BZ); party.castShadow = true; sh.add(party);
    sh.add(P(ell(0.035, 0.035, 0.035, toon('#FFD670')), 0.48, 1.49, BZ));
    for (let i = 0; i < 3; i++) sh.add(rbox(0.28, 0.06, 0.2, 0.03, ['#2EC4B6', '#FFFFFF', '#5F4BB6'][i], -0.48, 1.735 + i * 0.06, BZ));
    sh.add(cyl(0.07, 0.055, 0.12, '#E08A5B', 0.02, 1.765, BZ));
    for (let i = 0; i < 5; i++) { const pv = new THREE.Group(); pv.position.set(0.02, 1.82, BZ); pv.rotation.y = i * 1.25; pv.rotation.z = 0.5; pv.add(P(ell(0.035, 0.12, 0.015, toon(i % 2 ? '#52B788' : '#74C69D')), 0, 0.1, 0)); sh.add(pv); }
    sh.add(rbox(0.24, 0.07, 0.2, 0.04, '#C8B6FF', 0.48, 1.74, BZ));
    const crown = new THREE.Mesh(new THREE.CylinderGeometry(0.075, 0.07, 0.07, 6, 1, true), toon('#FFC93C', { side: THREE.DoubleSide })); crown.position.set(0.48, 1.81, BZ); crown.castShadow = true; sh.add(crown);
    for (let i = 0; i < 6; i++) { const a = (i / 6) * Math.PI * 2; sh.add(P(ell(0.017, 0.017, 0.017, toon(i % 2 ? '#EF476F' : '#FFE9A8')), 0.48 + Math.cos(a) * 0.075, 1.855, BZ + Math.sin(a) * 0.075)); }
    for (const x of [-0.88, 0.88]) {
      sh.add(cyl(0.045, 0.05, 2.14, wood, x, 1.07, -1.24, 14));
      sh.add(P(ell(0.07, 0.05, 0.07, wood), x, 0.02, -1.24));
    }
    const stripes = (n) => tex(256, 16, (g, w, h) => { for (let i = 0; i < n; i++) { g.fillStyle = i % 2 ? '#FFF6E6' : '#FF7A6B'; g.fillRect((i * w) / n, 0, w / n + 1, h); } });
    const aw = new THREE.Group(); aw.position.set(0, 2.38, -1.88); aw.rotation.x = 0.3; sh.add(aw);
    aw.add(box(2.06, 0.04, 1.42, toon('#FFFFFF', { map: stripes(9) })));
    const front = new THREE.Group(); front.position.set(0, -0.02, 0.71); aw.add(front);
    front.rotation.x = -0.3;
    front.add(box(2.06, 0.06, 0.03, toon('#FFFFFF', { map: stripes(9) }), 0, -0.02, 0));
    const scal = new THREE.CircleGeometry(0.1145, 18, Math.PI, Math.PI);
    for (let i = 0; i < 9; i++) {
      const m = new THREE.Mesh(scal, toon(i % 2 ? '#FFF6E6' : '#FF7A6B', { side: THREE.DoubleSide }));
      m.position.set(-1.03 + 0.1145 + i * 0.229, -0.05, 0.016); m.castShadow = true; front.add(m);
    }
    this.shopBulbs = [];
    for (let i = 0; i < 9; i++) {
      const m = flat('#FFE2A8');
      front.add(P(ell(0.028, 0.034, 0.028, m, true), -0.92 + i * 0.23, -0.2, -0.02));
      this.shopBulbs.push(m);
    }
    const wire = new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(Array.from({ length: 17 }, (_, i) => V(-0.98 + i * 0.1225, -0.14 - Math.abs(Math.sin(i * Math.PI / 2)) * 0.03, -0.02))), 40, 0.005, 5), flat('#6B4A3A'));
    front.add(wire);
    const signC = document.createElement('canvas'); signC.width = 256; signC.height = 96;
    const signT = new THREE.CanvasTexture(signC); signT.colorSpace = THREE.SRGBColorSpace; signT.anisotropy = 8;
    const drawSign = () => {
      const g = signC.getContext('2d');
      g.fillStyle = '#FFF6E6'; g.fillRect(0, 0, 256, 96);
      g.fillStyle = '#FFC93C'; g.beginPath(); g.arc(52, 48, 26, 0, 7); g.fill();
      g.fillStyle = '#F2A81D'; g.beginPath(); g.arc(52, 48, 19, 0, 7); g.fill();
      g.fillStyle = '#FFE08A'; g.font = '900 26px "M PLUS Rounded 1c", "Arial Rounded MT Bold", sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText('¢', 52, 50);
      const word = T('SHOP'); let fs = 52;
      g.font = `900 ${fs}px "M PLUS Rounded 1c", "Arial Rounded MT Bold", sans-serif`;
      const mw = g.measureText(word).width; if (mw > 158) fs = Math.floor(fs * 158 / mw);
      g.fillStyle = '#E4572E'; g.font = `900 ${fs}px "M PLUS Rounded 1c", "Arial Rounded MT Bold", sans-serif`; g.textAlign = 'left'; g.fillText(word, 88, 52);
      signT.needsUpdate = true;
    };
    drawSign(); if (document.fonts) document.fonts.ready.then(drawSign);
    this.signs.push(drawSign);
    const sign = new THREE.Group(); sign.position.set(0, 2.78, -2.32); sign.rotation.x = -0.12; sh.add(sign);
    sign.add(rbox(0.98, 0.4, 0.06, 0.1, wood));
    const face = new THREE.Mesh(new THREE.PlaneGeometry(0.86, 0.3), flat('#FFFFFF', { map: signT })); face.position.z = 0.035; sign.add(face);
    for (const x of [-0.3, 0.3]) sign.add(box(0.035, 0.3, 0.035, dark, x, -0.28, -0.02));
    sh.add(P(ell(0.06, 0.06, 0.06, toon('#FF8FAB')), 0.52, 2.98, -2.3), P(ell(0.04, 0.04, 0.04, toon('#FFE066')), -0.52, 2.95, -2.3));
    this.buildVanity(); this.buildEasel(); this.buildRack(); this.buildPaints();
  }

  buildVanity() {
    const paint = toon('#A8D8C2'), trim = toon('#FFF8EC'), gold = toon('#F2BE4E');
    const va = new THREE.Group(); va.position.set(-6.65, 0, -2.2); this.room.add(va);
    va.add(rbox(1.2, 0.07, 0.52, 0.035, trim, 0, 0.76, 0));
    va.add(rbox(1.1, 0.16, 0.44, 0.03, paint, 0, 0.645, 0));
    va.add(rbox(0.4, 0.1, 0.02, 0.03, trim, 0, 0.645, 0.225), P(ell(0.028, 0.028, 0.02, gold), 0, 0.645, 0.245));
    for (const x of [-0.5, 0.5]) for (const z of [-0.17, 0.17]) {
      va.add(stick(V(x, 0.58, z), V(x * 1.06, 0.04, z * 1.15), 0.028, paint));
      va.add(P(ell(0.035, 0.03, 0.035, gold), x * 1.06, 0.03, z * 1.15));
    }
    va.add(rbox(0.36, 0.05, 0.16, 0.03, paint, 0, 0.82, -0.08));
    va.add(stick(V(0, 0.82, -0.1), V(0, 1.0, -0.1), 0.03, gold));
    const mg = new THREE.Group(); mg.position.set(0, 1.36, -0.1); mg.rotation.x = -0.06; va.add(mg);
    const fr = slab(ringShape(0.3, 0.38, 0.05), 0.04, gold, 0.012); mg.add(fr);
    const gl = new THREE.Mesh(new THREE.CircleGeometry(1, 40), flat('#FFFFFF', { map: mirrorTex() })); gl.scale.set(0.26, 0.34, 1); gl.position.z = 0.02; mg.add(gl);
    const bk = new THREE.Mesh(new THREE.CircleGeometry(1, 40), paint); bk.scale.set(0.27, 0.35, 1); bk.position.z = 0.005; bk.rotation.y = Math.PI; mg.add(bk);
    const ht = slab(heartShape(0.06), 0.02, toon('#FF8FAB'), 0.008); ht.position.set(0, 0.42, 0.02); mg.add(ht);
    const gls = new THREE.Group(); gls.position.set(-0.36, 0.82, 0.1); gls.rotation.set(-1.05, 0.35, 0); va.add(gls);
    const mG = toon('#C99700');
    for (const x of [-0.065, 0.065]) { const r = new THREE.Mesh(new THREE.TorusGeometry(0.05, 0.009, 8, 22), mG); r.position.x = x; r.castShadow = true; gls.add(r); }
    gls.add(box(0.03, 0.01, 0.01, mG, 0, 0.012, 0));
    va.add(cyl(0.05, 0.06, 0.12, toon('#FFB3C6', { transparent: true, opacity: 0.8 }), 0.36, 0.86, 0.06), cyl(0.018, 0.018, 0.04, '#FFE9A8', 0.36, 0.94, 0.06), P(ell(0.035, 0.03, 0.035, toon('#FF5C8A')), 0.36, 0.975, 0.06));
    va.add(rbox(0.2, 0.09, 0.14, 0.03, '#C8B6FF', 0.15, 0.835, 0.11), rbox(0.21, 0.03, 0.15, 0.02, '#9B87F5', 0.15, 0.89, 0.11), P(ell(0.02, 0.02, 0.02, gold), 0.15, 0.835, 0.185));
    const hs = new THREE.Group(); hs.position.set(-7.5, 0, -1.9); this.room.add(hs);
    const wood = toon('#C98F5A');
    hs.add(cyl(0.22, 0.26, 0.06, wood, 0, 0.03, 0), cyl(0.032, 0.04, 1.75, wood, 0, 0.9, 0, 12), P(ell(0.06, 0.06, 0.06, wood), 0, 1.8, 0));
    const arms = [[0.5, 1.55, 0.0], [2.6, 1.6, 0.25], [4.4, 1.5, -0.2]];
    for (const [a, y] of arms) { const e = V(Math.sin(a) * 0.24, y + 0.14, Math.cos(a) * 0.24); hs.add(stick(V(0, y, 0), e, 0.016, wood, 8), P(ell(0.03, 0.03, 0.03, wood), e.x, e.y, e.z)); }
    const straw = new THREE.Group(); straw.position.set(Math.sin(0.5) * 0.24, 1.72, Math.cos(0.5) * 0.24); straw.rotation.set(0.3, 0, -0.4); hs.add(straw);
    straw.add(cyl(0.22, 0.22, 0.02, '#F2D58A'), P(new THREE.Mesh(new THREE.SphereGeometry(0.12, 20, 10, 0, Math.PI * 2, 0, Math.PI / 2), toon('#F2D58A')), 0, 0, 0), cyl(0.122, 0.122, 0.04, '#E4572E', 0, 0.02, 0));
    straw.children.forEach((c) => { c.castShadow = true; });
    const bean = new THREE.Group(); bean.position.set(Math.sin(2.6) * 0.24, 1.77, Math.cos(2.6) * 0.24); bean.rotation.z = 0.35; hs.add(bean);
    bean.add(P(new THREE.Mesh(new THREE.SphereGeometry(0.12, 20, 12, 0, Math.PI * 2, 0, Math.PI / 2), toon('#FF70A6')), 0, 0, 0), cyl(0.125, 0.125, 0.05, '#FFFFFF', 0, 0.01, 0), P(ell(0.05, 0.05, 0.05, toon('#FFFFFF')), 0, 0.14, 0));
    bean.children.forEach((c) => { c.castShadow = true; });
    const sc = rbox(0.09, 0.7, 0.03, 0.04, '#2EC4B6', Math.sin(4.4) * 0.24, 1.32, Math.cos(4.4) * 0.24); sc.rotation.z = 0.1; hs.add(sc);
    for (let i = 0; i < 3; i++) hs.add(box(0.095, 0.025, 0.035, '#FFFFFF', Math.sin(4.4) * 0.24 - 0.01, 1.05 + i * 0.06, Math.cos(4.4) * 0.24));
  }

  buildEasel() {
    const wood = toon('#C98F5A'), light = toon('#E2B07A');
    const ez = new THREE.Group(); ez.position.set(-9.0, 0, -1.75); ez.rotation.y = 0.12; this.room.add(ez);
    ez.add(stick(V(-0.34, 0, 0.16), V(-0.1, 1.78, -0.02), 0.03, wood), stick(V(0.34, 0, 0.16), V(0.1, 1.78, -0.02), 0.03, wood));
    ez.add(stick(V(0, 0, -0.5), V(0, 1.62, -0.06), 0.026, wood));
    ez.add(rbox(0.86, 0.05, 0.12, 0.02, light, 0, 0.72, 0.13));
    this.artC = document.createElement('canvas'); this.artC.width = 160; this.artC.height = 128;
    this.artT = new THREE.CanvasTexture(this.artC); this.artT.colorSpace = THREE.SRGBColorSpace; this.artT.anisotropy = 8;
    const cv = new THREE.Group(); cv.position.set(0, 1.1, 0.12); cv.rotation.x = -0.1; ez.add(cv);
    cv.add(rbox(0.82, 0.66, 0.04, 0.02, '#FFFDF8'));
    const art = new THREE.Mesh(new THREE.PlaneGeometry(0.76, 0.6), flat('#FFFFFF', { map: this.artT })); art.position.z = 0.022; cv.add(art);
    ez.add(rbox(0.3, 0.06, 0.08, 0.02, light, 0, 1.46, 0.1));
    const stl = new THREE.Group(); stl.position.set(-0.74, 0, 0.32); ez.add(stl);
    stl.add(cyl(0.2, 0.2, 0.05, '#FF9FB5', 0, 0.5, 0));
    for (let i = 0; i < 3; i++) { const a = (i / 3) * Math.PI * 2 + 0.4; stl.add(stick(V(Math.cos(a) * 0.12, 0.48, Math.sin(a) * 0.12), V(Math.cos(a) * 0.17, 0, Math.sin(a) * 0.17), 0.02, wood, 8)); }
    const pal = new THREE.Shape(); pal.absellipse(0, 0, 0.17, 0.12, 0, Math.PI * 2, false, 0);
    const hole = new THREE.Path(); hole.absellipse(-0.1, -0.03, 0.025, 0.02, 0, Math.PI * 2, true, 0); pal.holes.push(hole);
    const pm = slab(pal, 0.01, light, 0.006); pm.rotation.x = -Math.PI / 2; pm.position.set(-0.03, 0.535, 0.02); stl.add(pm);
    this.paletteBlobs = [];
    [[0.02, -0.06], [0.09, -0.01], [0.07, 0.06], [-0.02, 0.07], [-0.06, 0.02]].forEach(([x, z]) => { const m = toon('#FFFFFF'); stl.add(P(ell(0.03, 0.014, 0.026, m), x - 0.03, 0.55, z + 0.02)); this.paletteBlobs.push(m); });
    stl.add(cyl(0.05, 0.045, 0.12, toon('#BFE3F2', { transparent: true, opacity: 0.6 }), 0.1, 0.585, -0.08));
    ['#FF5C93', '#19B394', '#FFC857'].forEach((c, i) => { const b = stick(V(0.1 + (i - 1) * 0.015, 0.56, -0.08), V(0.1 + (i - 1) * 0.05, 0.78, -0.08 + (i - 1) * 0.02), 0.008, wood, 6); stl.add(b); stl.add(P(ell(0.014, 0.03, 0.014, toon(c)), 0.1 + (i - 1) * 0.053, 0.8, -0.08 + (i - 1) * 0.021)); });
  }

  buildRack() {
    const metal = toon('#E8D9C0'), wood = toon('#C98F5A');
    const rk = new THREE.Group(); rk.position.set(4.4, 0, -1.85); this.room.add(rk);
    for (const x of [-0.72, 0.72]) {
      rk.add(cyl(0.025, 0.025, 1.62, metal, x, 0.92, 0, 12), P(ell(0.04, 0.04, 0.04, metal), x, 1.74, 0));
      rk.add(box(0.05, 0.04, 0.56, metal, x, 0.1, 0));
      for (const z of [-0.26, 0.26]) rk.add(P(ell(0.045, 0.045, 0.03, toon('#6B4A3A')), x, 0.05, z));
    }
    const rail = cyl(0.022, 0.022, 1.48, metal, 0, 1.68, 0, 12); rail.rotation.z = Math.PI / 2; rk.add(rail);
    const looks = [[shirtShape, '#E4572E', '#FFF1D6'], [shirtShape, '#FFFFFF', '#2B4C7E'], [coatShape, '#FFD23F', '#E59500'], [dressShape, '#4F7CAC', '#F6C453'], [shirtShape, '#5F4BB6', '#F6C453']];
    const mHang = toon('#C98F5A');
    looks.forEach(([shape, col, col2], i) => {
      const x = -0.54 + i * 0.27;
      const g = new THREE.Group(); g.position.set(x, 1.68, (i % 2) * 0.05 - 0.02); g.rotation.y = (i - 2) * 0.12; rk.add(g);
      g.add(new THREE.Mesh(new THREE.TorusGeometry(0.03, 0.006, 6, 14, Math.PI * 1.4), mHang), box(0.3, 0.014, 0.014, mHang, 0, -0.04, 0));
      const m = slab(shape(), 0.035, col, 0.02); m.position.set(0, -0.02, -0.03); g.add(m);
      g.add(box(0.27, 0.035, 0.012, toon(col2), 0, -0.3, 0.032));
      const tag = new THREE.Group(); tag.position.set(0.11, -0.2, 0.04); tag.rotation.z = 0.35; g.add(tag);
      tag.add(rbox(0.07, 0.045, 0.01, 0.012, '#FFFFFF'), P(ell(0.009, 0.009, 0.006, toon('#FFC93C')), -0.018, 0, 0.007));
    });
    const cb = new THREE.Group(); cb.position.set(5.45, 0, -1.25); cb.rotation.y = -0.35; this.room.add(cb);
    const bc = document.createElement('canvas'); bc.width = 128; bc.height = 160;
    const bt = new THREE.CanvasTexture(bc); bt.colorSpace = THREE.SRGBColorSpace; bt.anisotropy = 8;
    const draw = () => {
      const g = bc.getContext('2d');
      g.fillStyle = '#35584A'; g.fillRect(0, 0, 128, 160);
      g.fillStyle = 'rgba(255,255,255,.06)'; for (let i = 0; i < 9; i++) g.fillRect(0, i * 18 + 4, 128, 6);
      g.fillStyle = '#FFF6E6'; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.font = '900 34px "M PLUS Rounded 1c", "Arial Rounded MT Bold", sans-serif'; g.fillText(T('NEW'), 64, 40, 116);
      g.font = '800 22px "M PLUS Rounded 1c", "Arial Rounded MT Bold", sans-serif'; g.fillText(T('arrivals'), 64, 72, 116);
      g.fillStyle = '#FFC93C'; g.beginPath(); g.arc(64, 116, 22, 0, 7); g.fill();
      g.fillStyle = '#F2A81D'; g.beginPath(); g.arc(64, 116, 15, 0, 7); g.fill();
      g.strokeStyle = '#FF8FAB'; g.lineWidth = 4; g.beginPath(); g.moveTo(14, 90); g.quadraticCurveTo(64, 98, 114, 90); g.stroke();
      bt.needsUpdate = true;
    };
    draw(); if (document.fonts) document.fonts.ready.then(draw);
    this.signs.push(draw);
    for (const sd of [1, -1]) {
      const leaf = new THREE.Group(); leaf.rotation.x = sd * 0.2; leaf.position.z = sd * 0.0; cb.add(leaf);
      leaf.add(rbox(0.5, 0.74, 0.03, 0.04, wood, 0, 0.42, sd * 0.09));
      if (sd > 0) { const f = new THREE.Mesh(new THREE.PlaneGeometry(0.42, 0.56), flat('#FFFFFF', { map: bt })); f.position.set(0, 0.44, 0.11); leaf.add(f); }
    }
    const cols = ['#FF7A6B', '#FFD166', '#7BDFF2', '#FF8FAB', '#B8E0A6'];
    const pts = [[3.3, 2.95], [5.3, 2.62], [7.6, 2.95], [9.9, 2.62]];
    const tri = new THREE.Shape(); tri.moveTo(-0.07, 0); tri.lineTo(0.07, 0); tri.lineTo(0, -0.15); tri.lineTo(-0.07, 0);
    const tg = new THREE.ShapeGeometry(tri);
    let n = 0;
    for (let k = 0; k < pts.length - 1; k++) {
      const [x0, y0] = pts[k], [x1, y1] = pts[k + 1];
      const curve = new THREE.QuadraticBezierCurve3(V(x0, y0, -2.5), V((x0 + x1) / 2, Math.min(y0, y1) - 0.3, -2.42), V(x1, y1, -2.5));
      this.room.add(new THREE.Mesh(new THREE.TubeGeometry(curve, 24, 0.006, 5), flat('#8A6A50')));
      for (let i = 1; i < 10; i++) {
        const p = curve.getPoint(i / 10);
        const f = new THREE.Mesh(tg, toon(cols[n++ % cols.length], { side: THREE.DoubleSide })); f.position.copy(p); f.position.z += 0.01; f.castShadow = true;
        this.room.add(f);
      }
    }
  }

  buildPaints() {
    const wood = toon('#C98F5A'), dark = toon('#B97D42');
    const pd = new THREE.Group(); pd.position.set(8.85, 0, -2.25); this.room.add(pd);
    for (const x of [-0.62, 0.62]) pd.add(rbox(0.06, 0.98, 0.4, 0.02, wood, x, 0.49, 0));
    for (const y of [0.08, 0.55, 0.97]) pd.add(rbox(1.3, 0.05, 0.42, 0.02, wood, 0, y, 0));
    pd.add(box(1.2, 0.95, 0.03, dark, 0, 0.5, -0.19));
    for (const [x, c] of [[-0.42, '#FF8FAB'], [0.4, '#FFD166']]) pd.add(P(ell(0.07, 0.07, 0.07, toon(c)), x, 1.06, 0));
    const themes = ITEMS.filter((i) => i.cat === 'hud');
    this.paintTins = [];
    themes.forEach((it, i) => {
      const T = HUD_THEMES[it.id];
      const row = i < 3 ? 0 : 1, col = row ? i - 3 : i;
      const x = row ? -0.25 + col * 0.5 : -0.4 + col * 0.4, y = row ? 0.575 : 0.105;
      const g = new THREE.Group(); g.position.set(x, y, 0.04); pd.add(g);
      g.add(cyl(0.12, 0.12, 0.26, T.panel, 0, 0.13, 0), cyl(0.122, 0.122, 0.11, T.accent, 0, 0.13, 0), cyl(0.125, 0.125, 0.025, '#D9DDE1', 0, 0.27, 0));
      g.add(P(ell(0.04, 0.04, 0.012, toon(T.accent2)), 0, 0.13, 0.122));
      const drip = ell(0.03, 0.06, 0.02, toon(T.accent)); drip.position.set(0.06, 0.22, 0.11); g.add(drip);
      const handle = new THREE.Mesh(new THREE.TorusGeometry(0.12, 0.006, 6, 20, Math.PI), toon('#B0B6BC')); handle.position.y = 0.28; handle.rotation.x = -0.5; g.add(handle);
      g.children.forEach((c) => { c.castShadow = true; });
      this.paintTins.push({ g, id: it.id, y });
    });
    const sb = new THREE.Group(); sb.position.set(8.85, 1.5, -2.53); this.room.add(sb);
    sb.add(rbox(1.2, 0.62, 0.04, 0.08, '#FFF6E6'));
    themes.forEach((it, i) => {
      const T = HUD_THEMES[it.id];
      const card = new THREE.Group(); card.position.set(-0.42 + i * 0.21, -0.02, 0.03); card.rotation.z = (2 - i) * 0.06; sb.add(card);
      card.add(rbox(0.17, 0.46, 0.015, 0.03, T.panel));
      for (let k = 0; k < 3; k++) card.add(rbox(0.13, 0.11, 0.01, 0.02, [T.accent, T.accent2, T.edge][k], 0, 0.13 - k * 0.13, 0.012));
    });
    const bk = new THREE.Group(); bk.position.set(9.75, 0, -1.6); this.room.add(bk);
    bk.add(cyl(0.2, 0.18, 0.3, '#FFFFFF', 0, 0.15, 0), cyl(0.19, 0.19, 0.02, '#FF5C93', 0, 0.29, 0), cyl(0.2, 0.18, 0.12, '#FF5C93', 0, 0.12, 0));
    const br = stick(V(0.1, 0.3, 0), V(0.32, 0.62, 0.05), 0.016, wood, 8); bk.add(br);
    bk.add(box(0.07, 0.07, 0.025, '#FF5C93', 0.08, 0.27, 0));
  }

  paintTheme(id) {
    const T = HUD_THEMES[id] || HUD_THEMES.hud_mochi;
    this.hudPick = id;
    if (this.paletteBlobs) [T.accent, T.accent2, T.panel, T.edge, T.soft].forEach((c, i) => this.paletteBlobs[i].color.set(c));
    if (!this.artC) return;
    const g = this.artC.getContext('2d'), w = 160, h = 128;
    g.fillStyle = T.patA; g.fillRect(0, 0, w, h);
    g.fillStyle = T.patB;
    for (let y = 0; y < h; y += 16) for (let x = (y / 16) % 2 ? 8 : 0; x < w; x += 16) { g.beginPath(); g.arc(x + 4, y + 4, 3.5, 0, 7); g.fill(); }
    const card = (x, y, cw, ch, r, col) => { g.fillStyle = col; g.beginPath(); g.roundRect(x, y, cw, ch, r); g.fill(); };
    card(22, 22, 116, 84, 14, T.edge); card(25, 25, 110, 77, 12, T.panel);
    g.fillStyle = T.accent; g.beginPath(); g.arc(46, 46, 12, 0, 7); g.fill();
    g.fillStyle = T.accentInk; for (const [dx, dy, r] of [[0, 3, 4.5], [-5, -3, 2], [0, -5, 2], [5, -3, 2]]) { g.beginPath(); g.arc(46 + dx, 46 + dy, r, 0, 7); g.fill(); }
    card(64, 40, 58, 12, 6, T.ink);
    card(36, 66, 88, 14, 7, T.accent); card(36, 84, 52, 10, 5, T.accent2);
    card(92, 84, 32, 10, 5, T.track);
    this.artT.needsUpdate = true;
  }

  applyRoom(eq) {
    const ids = this.roomIds;
    const set = (mat, t) => { if (mat.map) mat.map.dispose(); mat.map = t; mat.needsUpdate = true; };
    if (ids.wallpaper !== eq.wallpaper) { ids.wallpaper = eq.wallpaper; const t = wallpaperTex(eq.wallpaper); t.repeat.x *= WIDE; set(this.wallMat, t); }
    if (ids.floor !== eq.floor) { ids.floor = eq.floor; const t = floorTex(eq.floor); t.repeat.x *= WIDE; set(this.floorMat, t); }
    if (ids.hud !== eq.hud) { ids.hud = eq.hud; this.paintTheme(eq.hud); }
    if (ids.rug !== eq.rug) { ids.rug = eq.rug; set(this.rugMat, rugTex(eq.rug)); }
    for (const slot of ['plant', 'wall', 'furn']) {
      if (ids[slot] === eq[slot]) continue;
      ids[slot] = eq[slot];
      const g = this.slots[slot];
      g.clear();
      if (slot === 'wall') { this.clockHands = null; this.bulbs = []; }
      if (slot === 'furn') this.lampGlow = null;
      if (eq[slot]) this.buildDecor(eq[slot], g);
    }
  }

  buildDecor(id, g) {
    const pot = (col, r = 0.24, h = 0.32) => { const p = cyl(r, r * 0.76, h, col, 0, h / 2, 0); g.add(p); g.add(cyl(r * 1.08, r * 1.08, 0.06, col, 0, h, 0)); g.add(cyl(r * 0.92, r * 0.92, 0.02, '#6B4A3A', 0, h + 0.035, 0)); return h; };
    switch (id) {
      case 'pl_fern': {
        const h = pot('#E08A5B');
        const cols = ['#52B788', '#40916C', '#74C69D'];
        for (let i = 0; i < 9; i++) {
          const a = (i / 9) * Math.PI * 2, piv = new THREE.Group();
          piv.position.y = h; piv.rotation.y = a; piv.rotation.z = 0.45 + (i % 3) * 0.2;
          piv.add(P(ell(0.075, 0.36, 0.03, toon(cols[i % 3])), 0, 0.34, 0));
          g.add(piv);
        }
        g.add(P(ell(0.07, 0.4, 0.03, toon('#52B788')), 0, h + 0.36, 0));
        break;
      }
      case 'pl_monstera': {
        const h = pot('#FFFFFF', 0.26, 0.36);
        const mL = toon('#2D6A4F'), mS = toon('#40916C');
        for (const [a, tilt, len] of [[0.3, 0.5, 0.75], [1.9, 0.6, 0.62], [3.4, 0.4, 0.85], [4.7, 0.7, 0.55], [0, 0.05, 1.0]]) {
          const piv = new THREE.Group(); piv.position.y = h; piv.rotation.y = a; piv.rotation.z = tilt;
          piv.add(cyl(0.018, 0.018, len, mS, 0, len / 2, 0, 8));
          const leaf = ell(0.23, 0.27, 0.02, mL); leaf.position.y = len + 0.12; leaf.rotation.x = 0.5; piv.add(leaf);
          g.add(piv);
        }
        break;
      }
      case 'pl_cactus': {
        const h = pot('#F4A261', 0.22, 0.28);
        const mC = toon('#74C69D');
        g.add(P(ell(0.17, 0.42, 0.17, mC), 0, h + 0.4, 0));
        const a1 = ell(0.075, 0.16, 0.075, mC); a1.position.set(0.21, h + 0.5, 0); g.add(a1); g.add(P(ell(0.075, 0.06, 0.075, mC), 0.14, h + 0.38, 0));
        const a2 = ell(0.07, 0.13, 0.07, mC); a2.position.set(-0.2, h + 0.36, 0); g.add(a2); g.add(P(ell(0.07, 0.055, 0.07, mC), -0.14, h + 0.27, 0));
        g.add(P(ell(0.07, 0.045, 0.07, toon('#FF8FAB')), 0, h + 0.83, 0));
        break;
      }
      case 'pl_sunflower': {
        const h = pot('#6CA6C1', 0.22, 0.3);
        g.add(cyl(0.025, 0.025, 1.0, '#52B788', 0, h + 0.5, 0, 8));
        const head = new THREE.Group(); head.position.set(0, h + 1.05, 0.05); head.rotation.x = -0.15;
        const mP = toon('#FFC300');
        for (let i = 0; i < 12; i++) { const a = (i / 12) * Math.PI * 2; const p = ell(0.05, 0.12, 0.02, mP); p.position.set(Math.cos(a) * 0.19, Math.sin(a) * 0.19, 0); p.rotation.z = a - Math.PI / 2; head.add(p); }
        head.add(ell(0.14, 0.14, 0.05, toon('#7F4F24')));
        g.add(head);
        for (const s of [1, -1]) { const l = ell(0.14, 0.06, 0.02, toon('#40916C')); l.position.set(s * 0.14, h + 0.45, 0); l.rotation.z = s * 0.5; g.add(l); }
        break;
      }
      case 'wall_clock': {
        const face = cyl(0.36, 0.36, 0.05, '#FFFDF8'); face.rotation.x = Math.PI / 2; g.add(face);
        const rim = new THREE.Mesh(new THREE.TorusGeometry(0.36, 0.045, 10, 36), toon('#FF8A3D')); rim.castShadow = true; g.add(rim);
        for (let i = 0; i < 12; i++) { const a = (i / 12) * Math.PI * 2; g.add(P(ell(i % 3 ? 0.012 : 0.022, i % 3 ? 0.012 : 0.022, 0.01, flat('#5B3A1E'), true), Math.sin(a) * 0.28, Math.cos(a) * 0.28, 0.03)); }
        const hh = new THREE.Group(), mh = new THREE.Group();
        hh.add(box(0.035, 0.17, 0.012, flat('#5B3A1E'), 0, 0.07, 0.04)); mh.add(box(0.024, 0.25, 0.012, flat('#5B3A1E'), 0, 0.11, 0.045));
        g.add(hh, mh, P(ell(0.03, 0.03, 0.02, flat('#FF8A3D'), true), 0, 0, 0.05));
        this.clockHands = [hh, mh];
        break;
      }
      case 'wall_lights': {
        const cols = ['#FFD670', '#FF70A6', '#70D6FF', '#E9FF70', '#FF9770'];
        const pts = [];
        for (let i = 0; i <= 14; i++) {
          const u = i / 14, x = -4.4 + u * 6.2, seg = (u * 3) % 1;
          pts.push(V(x, 0.55 - Math.sin(seg * Math.PI) * 0.22, 0.05));
        }
        const line = new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts), 60, 0.012, 6), flat('#6B4A3A'));
        g.add(line);
        pts.forEach((p, i) => {
          const m = flat(cols[i % cols.length]);
          g.add(P(ell(0.06, 0.075, 0.06, m, true), p.x, p.y - 0.07, 0.06));
          this.bulbs.push({ m, base: C(cols[i % cols.length]) });
        });
        break;
      }
      case 'wall_poster': {
        const art = tex(128, 160, (c, w, h) => {
          const gr = c.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, '#FFD6A5'); gr.addColorStop(1, '#FDFFB6');
          c.fillStyle = gr; c.fillRect(0, 0, w, h);
          c.fillStyle = '#FF9770'; c.beginPath(); c.arc(88, 52, 20, 0, 7); c.fill();
          c.fillStyle = '#70C1B3'; c.beginPath(); c.moveTo(-10, h); c.lineTo(48, 62); c.lineTo(104, h); c.fill();
          c.fillStyle = '#247BA0'; c.beginPath(); c.moveTo(50, h); c.lineTo(100, 84); c.lineTo(150, h); c.fill();
          c.fillStyle = '#FFFFFF'; c.beginPath(); c.moveTo(48, 62); c.lineTo(62, 86); c.lineTo(50, 80); c.lineTo(40, 88); c.lineTo(34, 78); c.fill();
        });
        g.add(box(0.86, 1.06, 0.04, '#FFFDF8'));
        const a = new THREE.Mesh(new THREE.PlaneGeometry(0.74, 0.94), flat('#FFFFFF', { map: art })); a.position.z = 0.025; g.add(a);
        break;
      }
      case 'furn_lamp': {
        g.add(cyl(0.26, 0.28, 0.06, '#8D6E63', 0, 0.03, 0));
        g.add(cyl(0.03, 0.03, 1.7, '#8D6E63', 0, 0.9, 0, 10));
        const m = new THREE.MeshBasicMaterial({ color: '#FFE9B8' });
        const shade = new THREE.Mesh(new THREE.CylinderGeometry(0.2, 0.36, 0.42, 28, 1, true), m); shade.position.y = 1.85; g.add(shade);
        const shadeOut = new THREE.Mesh(new THREE.CylinderGeometry(0.205, 0.365, 0.42, 28, 1, true), toon('#FFD59A', { transparent: true, opacity: 0.55 })); shadeOut.position.y = 1.85; g.add(shadeOut);
        this.lampGlow = m;
        break;
      }
      case 'furn_shelf': {
        const mW = toon('#B98558');
        g.add(box(1.1, 1.9, 0.05, '#9C6B43', 0, 0.95, -0.17));
        for (const x of [-0.53, 0.53]) g.add(box(0.06, 1.9, 0.38, mW, x, 0.95, 0));
        for (const y of [0.03, 0.62, 1.22, 1.87]) g.add(box(1.1, 0.06, 0.38, mW, 0, y, 0));
        const cols = ['#EF476F', '#FFD166', '#06D6A0', '#118AB2', '#9B5DE5', '#F78C6B'];
        let x = -0.42;
        for (let i = 0; i < 7; i++) { const w = 0.07 + (i % 3) * 0.02, h = 0.36 + (i % 4) * 0.04; g.add(box(w, h, 0.26, cols[i % 6], x + w / 2, 0.65 + h / 2, 0.02)); x += w + 0.012; }
        x = -0.1;
        for (let i = 0; i < 5; i++) { const w = 0.08 + (i % 2) * 0.03, h = 0.34 + (i % 3) * 0.05; g.add(box(w, h, 0.26, cols[(i + 3) % 6], x + w / 2, 1.25 + h / 2, 0.02)); x += w + 0.012; }
        g.add(P(ell(0.14, 0.14, 0.14, toon('#FFD166')), -0.3, 1.39, 0.03));
        g.add(P(ell(0.16, 0.13, 0.13, toon('#F4A6B8')), 0.2, 0.19, 0.03), P(ell(0.09, 0.09, 0.09, toon('#F4A6B8')), 0.2, 0.37, 0.03));
        g.add(box(0.3, 0.22, 0.24, '#70C1B3', -0.25, 0.17, 0.03));
        break;
      }
      case 'furn_toys': {
        g.add(box(0.95, 0.5, 0.6, '#F94144', 0, 0.25, 0));
        g.add(box(0.99, 0.08, 0.64, '#F9C74F', 0, 0.5, 0));
        const lid = box(0.95, 0.08, 0.6, '#F94144', 0, 0.82, -0.3); lid.rotation.x = -1.25; g.add(lid);
        g.add(box(0.14, 0.14, 0.05, '#F9C74F', 0, 0.3, 0.3));
        g.add(P(ell(0.2, 0.2, 0.2, toon('#43AA8B')), -0.18, 0.68, 0.02), P(ell(0.13, 0.13, 0.13, toon('#577590')), 0.2, 0.63, 0.1));
        const bl = box(0.22, 0.22, 0.22, '#F9C74F', 0.72, 0.11, 0.3); bl.rotation.y = 0.5; g.add(bl);
        const b2 = box(0.2, 0.2, 0.2, '#90BE6D', 0.7, 0.32, 0.28); b2.rotation.y = 0.15; g.add(b2);
        break;
      }
      default: break;
    }
  }

  buildStage() {
    const s = this.stage;
    const skyT = tex(8, 128, (g, w, h) => { const gr = g.createLinearGradient(0, 0, 0, h); gr.addColorStop(0, '#6EC6FF'); gr.addColorStop(0.7, '#D9F4FF'); gr.addColorStop(1, '#FFF7D6'); g.fillStyle = gr; g.fillRect(0, 0, w, h); });
    const sky = new THREE.Mesh(new THREE.PlaneGeometry(40, 16), flat('#FFFFFF', { map: skyT })); sky.position.set(0, 5.5, -7); s.add(sky);
    const ground = new THREE.Mesh(new THREE.CircleGeometry(14, 48), toon('#9BDB8A')); ground.rotation.x = -Math.PI / 2; ground.receiveShadow = true; s.add(ground);
    const path = new THREE.Mesh(new THREE.CircleGeometry(3.2, 48), toon('#B9E8A6')); path.rotation.x = -Math.PI / 2; path.position.y = 0.01; path.receiveShadow = true; s.add(path);
    for (const [x, z, r, c] of [[-5, -5.5, 3.2, '#7CC96F'], [0.5, -6.2, 4, '#8AD27C'], [5.5, -5.4, 3, '#7CC96F']]) s.add(P(ell(r, r * 0.55, r * 0.6, toon(c)), x, 0, z));
    const mC = flat('#FFFFFF');
    for (const [x, y, sc] of [[-3.6, 4.4, 1], [2.8, 5.0, 0.8], [5.4, 3.7, 0.6], [-0.4, 5.6, 0.5]]) {
      const c = new THREE.Group(); c.position.set(x, y, -6.2); c.scale.setScalar(sc);
      c.add(ell(0.8, 0.42, 0.3, mC, true), P(ell(0.5, 0.36, 0.3, mC, true), 0.7, -0.08, 0), P(ell(0.55, 0.34, 0.3, mC, true), -0.7, -0.1, 0), P(ell(0.5, 0.4, 0.3, mC, true), 0.15, 0.25, 0));
      c.traverse((o) => { o.castShadow = false; });
      s.add(c);
    }
    const fc = ['#FF8FAB', '#FFD166', '#FFFFFF', '#C8B6FF'];
    for (let i = 0; i < 16; i++) {
      const a = i * 2.4, r = 3.6 + (i % 5) * 0.55;
      s.add(P(ell(0.07, 0.05, 0.07, toon(fc[i % 4])), Math.cos(a) * r, 0.05, Math.sin(a) * r * 0.6 - 1));
    }
  }

  setMode(mode) {
    this.room.visible = mode === 'room';
    this.stage.visible = mode === 'stage';
    this.mode = mode;
  }

  buildProps() {
    const sc = this.scene;
    const b = this.basket = new THREE.Group();
    const weave = tex(64, 64, (g, w) => {
      g.fillStyle = '#DDA868'; g.fillRect(0, 0, w, w);
      g.fillStyle = '#C98F50';
      for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) if ((x + y) % 2) g.fillRect(x * 16, y * 16, 16, 16);
      g.strokeStyle = 'rgba(120,70,30,.3)'; g.lineWidth = 1; for (let i = 0; i <= 4; i++) { g.strokeRect(i * 16, 0, 0.1, w); g.strokeRect(0, i * 16, w, 0.1); }
    }, 6, 1.5);
    const bm = new THREE.Mesh(new THREE.CylinderGeometry(0.72, 0.56, 0.5, 36, 1, true), toon('#FFFFFF', { map: weave, side: THREE.DoubleSide }));
    bm.position.y = 0.27; bm.castShadow = true; b.add(bm);
    b.add(cyl(0.56, 0.56, 0.04, '#C98F50', 0, 0.03, 0));
    const rim = new THREE.Mesh(new THREE.TorusGeometry(0.72, 0.06, 10, 36), toon('#B97D42')); rim.rotation.x = Math.PI / 2; rim.position.y = 0.52; rim.castShadow = true; b.add(rim);
    this.blanket = ell(0.66, 0.26, 0.66, toon('#FFC8DD')); this.blanket.position.y = 0.5; b.add(this.blanket);
    const bow = new THREE.Group(); bow.position.set(0, 0.36, 0.69);
    for (const s of [1, -1]) { const l = ell(0.12, 0.08, 0.05, toon('#FF5C8A')); l.position.x = s * 0.11; l.rotation.z = s * 0.3; bow.add(l); }
    bow.add(ell(0.05, 0.055, 0.05, toon('#D6336C')));
    b.add(bow);
    b.position.set(0, 0, 0.2); b.visible = false;
    sc.add(b);

    const f = this.food = new THREE.Group(); f.visible = false; sc.add(f);
    const bowl = new THREE.Group();
    const bp = [[0.001, 0], [0.16, 0], [0.24, 0.06], [0.28, 0.15], [0.27, 0.16], [0.22, 0.08], [0.001, 0.05]].map(([x, y]) => new THREE.Vector2(x, y));
    const bw = new THREE.Mesh(new THREE.LatheGeometry(bp, 28), toon('#FF7A7A', { side: THREE.DoubleSide })); bw.castShadow = true;
    bowl.add(bw);
    this.mound = ell(0.22, 0.12, 0.22, toon('#C98B5E')); this.mound.position.y = 0.12; bowl.add(this.mound);
    this.foodBowl = bowl; f.add(bowl);
    const donut = new THREE.Group();
    const d1 = new THREE.Mesh(new THREE.TorusGeometry(0.14, 0.075, 12, 28), toon('#E9B872')); d1.rotation.x = Math.PI / 2; d1.castShadow = true;
    const d2 = new THREE.Mesh(new THREE.TorusGeometry(0.14, 0.078, 12, 28, Math.PI * 2), toon('#FF8FB8')); d2.rotation.x = Math.PI / 2; d2.scale.set(1, 1, 0.62); d2.position.y = 0.03;
    donut.add(d1, d2);
    const spr = ['#FFFFFF', '#FFE066', '#7BDFF2', '#B8F2A6'];
    for (let i = 0; i < 8; i++) { const a = i * 0.8; const s = ell(0.02, 0.008, 0.008, flat(spr[i % 4]), true); s.castShadow = false; s.position.set(Math.cos(a) * 0.14, 0.085, Math.sin(a) * 0.14); s.rotation.y = a * 2; donut.add(s); }
    donut.position.y = 0.09;
    this.foodDonut = donut; f.add(donut);

    const bub = this.bubbles = new THREE.Group(); bub.visible = false; sc.add(bub);
    const mB = toon('#F4FBFF');
    this.bubbleList = [];
    for (let i = 0; i < 16; i++) {
      const a = (i / 16) * Math.PI * 2 + (i % 2) * 0.2, r = 0.42 + (i % 3) * 0.1;
      const s = ell(1, 1, 1, mB); s.castShadow = false;
      s.userData = { x: Math.cos(a) * r, z: Math.sin(a) * r * 0.9 + 0.1, y: 0.12 + (i % 4) * 0.13, r: 0.13 + (i % 3) * 0.04, ph: i };
      bub.add(s); this.bubbleList.push(s);
    }
    this.bathK = 0; this.bathOn = false;

    this.drops = [];
    const mk = (kind) => {
      const g = new THREE.Group();
      if (kind === 'apple') {
        g.add(ell(0.2, 0.19, 0.2, toon('#FF5A5F')));
        g.add(cyl(0.015, 0.015, 0.12, '#7F4F24', 0, 0.22, 0, 6));
        const l = ell(0.07, 0.03, 0.04, toon('#52B788')); l.position.set(0.07, 0.25, 0); l.rotation.z = 0.5; g.add(l);
      } else if (kind === 'donut') {
        const a = new THREE.Mesh(new THREE.TorusGeometry(0.15, 0.08, 12, 24), toon('#E9B872')); a.castShadow = true;
        const c = new THREE.Mesh(new THREE.TorusGeometry(0.15, 0.083, 12, 24), toon('#FF8FB8')); c.scale.z = 0.6; c.position.z = 0.03;
        g.add(a, c);
      } else {
        const sh = new THREE.Shape();
        for (let i = 0; i < 10; i++) { const a = -Math.PI / 2 + (i / 10) * Math.PI * 2, r = i % 2 ? 0.12 : 0.25; if (i) sh.lineTo(Math.cos(a) * r, -Math.sin(a) * r); else sh.moveTo(Math.cos(a) * r, -Math.sin(a) * r); }
        const geo = new THREE.ExtrudeGeometry(sh, { depth: 0.06, bevelEnabled: true, bevelSize: 0.03, bevelThickness: 0.03, bevelSegments: 3 });
        geo.center();
        const m = new THREE.Mesh(geo, toon('#FFD23F')); m.castShadow = true; g.add(m);
      }
      g.visible = false; g.userData.kind = kind;
      sc.add(g);
      return g;
    };
    for (let i = 0; i < 4; i++) this.drops.push(mk('apple'), mk('donut'));
    this.drops.push(mk('star'), mk('star'));
  }

  showFood(kind) {
    this.food.visible = !!kind;
    this.foodBowl.visible = kind === 'meal';
    this.foodDonut.visible = kind === 'snack';
    this.mound.scale.set(0.22, 0.12, 0.22);
    this.foodDonut.scale.setScalar(1);
    if (this.pet) this.food.position.set(this.pet.pos.x, 0, this.pet.pos.z + 0.62 * this.pet.d.S + 0.25);
  }
  eatProgress(k) {
    const s = Math.max(0.02, 1 - k);
    this.mound.scale.set(0.22 * (0.5 + s * 0.5), 0.12 * s, 0.22 * (0.5 + s * 0.5));
    this.foodDonut.scale.setScalar(s);
  }
  setMesses(n) { this.messes.forEach((m, i) => { m.visible = i < n; }); }
  bath(on) { this.bathOn = on; if (on) this.bubbles.visible = true; }

  setPet(spec) {
    if (this.pet) { this.scene.remove(this.pet.group); this.pet = null; }
    if (!spec) return null;
    const a = this.pet = new Animal(spec.species, spec.stage, spec.coat);
    this.scene.add(a.group);
    return a;
  }

  setEnv(hour, lightsOn, asleepGlow) {
    this.lightsT = lightsOn ? 1 : 0;
    this.glowT = asleepGlow ? 1 : 0;
    if (Math.abs(hour - this.hour) > 0.02) {
      this.hour = hour;
      this.env = envAt(hour);
      this.drawSky();
      if (this.clockHands) {
        this.clockHands[0].rotation.z = -((hour % 12) / 12) * Math.PI * 2;
        this.clockHands[1].rotation.z = -(hour % 1) * Math.PI * 2;
      }
    }
  }

  drawSky() {
    const c = this.skyCanvas, g = c.getContext('2d'), e = this.env, h = this.hour;
    const gr = g.createLinearGradient(0, 0, 0, 128);
    gr.addColorStop(0, '#' + e.top.getHexString()); gr.addColorStop(1, '#' + e.bot.getHexString());
    g.fillStyle = gr; g.fillRect(0, 0, 128, 128);
    if (e.day < 0.5) {
      g.fillStyle = `rgba(255,255,255,${0.9 * (1 - e.day * 2)})`;
      for (const [x, y, r] of [[18, 22, 1.6], [44, 60, 1.2], [70, 16, 1.4], [102, 44, 1.8], [30, 96, 1.2], [112, 90, 1.3], [58, 34, 1], [88, 72, 1.1]]) { g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); }
    }
    const dayT = (h - 6) / 13;
    if (dayT > -0.05 && dayT < 1.05) {
      const x = 14 + dayT * 100, y = 100 - Math.sin(Math.max(0, Math.min(1, dayT)) * Math.PI) * 76;
      g.fillStyle = 'rgba(255,244,200,.35)'; g.beginPath(); g.arc(x, y, 22, 0, 7); g.fill();
      g.fillStyle = '#FFF4C2'; g.beginPath(); g.arc(x, y, 13, 0, 7); g.fill();
    } else {
      const nt = ((h + 5) % 24) / 11;
      const x = 18 + nt * 92, y = 96 - Math.sin(Math.max(0, Math.min(1, nt)) * Math.PI) * 66;
      g.fillStyle = 'rgba(255,255,230,.18)'; g.beginPath(); g.arc(x, y, 20, 0, 7); g.fill();
      g.fillStyle = '#FFF6D6'; g.beginPath(); g.arc(x, y, 12, 0, 7); g.fill();
      g.fillStyle = '#' + e.top.clone().lerp(e.bot, y / 128).getHexString(); g.beginPath(); g.arc(x + 6, y - 4, 10.5, 0, 7); g.fill();
    }
    if (e.day > 0.4) {
      g.fillStyle = `rgba(255,255,255,${0.85 * e.day})`;
      for (const [x, y, s] of [[34, 38, 1], [96, 84, 0.8]]) { g.beginPath(); g.ellipse(x, y, 18 * s, 7 * s, 0, 0, 7); g.ellipse(x + 8 * s, y - 6 * s, 9 * s, 7 * s, 0, 0, 7); g.fill(); }
    }
    this.skyTex.needsUpdate = true;
  }

  shot(name, snap) { this.shotName = name; if (snap) this.snapCam = true; }

  shotTarget() {
    const h = this.pet ? this.pet.height : 1.2;
    const f = this.focus;
    const ps = this.station === 'wardrobe' ? -1 : 1;
    const stop = this.stops[this.shotName];
    if (stop) {
      const sd = this.shotName.startsWith('shop') ? -1 : 1, off = -0.31 * sd;
      if (stop.pet) {
        const sp = stop.pet;
        const ox = sd * stop.out;
        return [V(sp.x - sd * 0.12 - ox, 1.95 + h * 0.2, sp.z + 6.4 + h * 0.5), V(sp.x - sd * 0.12 - ox, 0.62 + h * 0.5, sp.z - 0.4), off];
      }
      if (stop.at) { const a = stop.at; return [V(a.x, a.y + 0.9, a.z + 5.1), V(a.x, a.y, a.z), off]; }
      return [V(-sd * 0.45, 3.4, 14.2), V(-sd * 0.45, 1.0, -1.2), off];
    }
    switch (this.shotName) {
      case 'side': return [V(f.x, f.y + 1.62 + h * 0.16, f.z + 5.7 + h * 0.5), V(f.x, f.y + h * 0.52, f.z), 0.25];
      case 'room': return [V(0, 2.5, 9.8), V(0, 1.3, -0.8), 0.25 * ps];
      case 'plant': return [V(2.85, 1.75, 3.9), V(2.85, 0.8, -2.0), 0.3 * ps];
      case 'wall': return [V(1.3, 2.3, 3.4), V(1.3, 2.15, -2.56), 0.3 * ps];
      case 'furn': return [V(-2.75, 2.3, 5.6), V(-2.75, 1.2, -1.95), 0.3 * ps];
      case 'game': return [V(0, 2.5, 9.6), V(0, 1.45, 0), 0];
      case 'intro': return [V(0, 1.6, 5.5), V(0, 0.55, 0.2), 0];
      case 'close': return [V(f.x, f.y + 1.2 + h * 0.3, f.z + 4.5 + h * 0.5), V(f.x, f.y + h * 0.56, f.z), 0];
      case 'name': return [V(f.x, f.y + 1.2 + h * 0.3, f.z + 5.2 + h * 0.5), V(f.x, f.y + h * 0.1 - 0.25, f.z), 0];
      default: return [V(f.x, f.y + 1.72 + h * 0.18, f.z + 6.2 + h * 0.6), V(f.x, f.y + h * 0.5 + 0.1, f.z), 0];
    }
  }

  update(dt) {
    this.t += dt;
    const k = (r) => 1 - Math.exp(-dt * r);

    this.lights += (this.lightsT - this.lights) * k(3);
    this.sleepGlow += ((this.glowT || 0) - this.sleepGlow) * k(3);
    const e = this.env;
    const stageMode = this.mode === 'stage';
    const mix = stageMode ? 0 : this.lights * (1 - e.day);
    const src = stageMode ? envAt(12) : e;
    this.key.color.copy(src.key).lerp(C(INTERIOR.key), mix);
    this.key.intensity = src.keyI + (INTERIOR.keyI - src.keyI) * mix;
    this.hemi.color.copy(src.sky).lerp(C(INTERIOR.sky), mix);
    this.hemi.groundColor.copy(src.gnd).lerp(C(INTERIOR.gnd), mix);
    this.hemi.intensity = src.hemiI + (INTERIOR.hemiI - src.hemiI) * mix;
    RIM.rimColor.value.copy(src.rim).lerp(C(INTERIOR.rim), mix);
    const dark = stageMode ? 0 : (1 - e.day) * (1 - this.lights);
    this.nightLight.intensity = dark * (2.2 + this.sleepGlow * 2.5);
    if (this.lampGlow) this.lampGlow.color.set('#FFE9B8').multiplyScalar(0.55 + 0.45 * Math.max(mix, dark * 0.9));
    for (const b of this.bulbs) b.m.color.copy(b.base).multiplyScalar(0.7 + 0.3 * Math.sin(this.t * 2 + b.base.r * 9));

    for (const n of ['wardrobe', 'shop']) this.stationK[n] += ((this.station === n ? 1 : 0) - this.stationK[n]) * k(n === 'wardrobe' ? 3.2 : 4);
    {
      const o = this.stationK.wardrobe, ang = (o < 1 ? 1 - Math.pow(1 - o, 3) : 1) * 1.95;
      for (const d of this.doors) d.pv.rotation.y = d.sd * ang;
      for (const t of this.paintTins || []) {
        const on = t.id === this.hudPick && this.station === 'shop';
        t.g.position.y = t.y + (on ? Math.abs(Math.sin(this.t * 5)) * 0.05 : 0);
        t.g.rotation.z = on ? Math.sin(this.t * 10) * 0.05 : 0;
      }
      const sk = this.stationK.shop;
      this.shopBulbs.forEach((m, i) => m.color.set('#FFE2A8').multiplyScalar(0.62 + sk * (0.38 + Math.sin(this.t * 3 + i * 0.9) * 0.08)));
    }

    this.bathK += ((this.bathOn ? 1 : 0) - this.bathK) * k(7);
    if (this.bubbles.visible) {
      if (this.pet) this.bubbles.position.copy(this.pet.pos);
      const S = this.pet ? this.pet.d.S : 1;
      for (const s of this.bubbleList) {
        const u = s.userData, r = u.r * this.bathK * (1 + Math.sin(this.t * 5 + u.ph) * 0.12) * S;
        s.scale.setScalar(Math.max(0.001, r));
        s.position.set(u.x * S, (u.y + Math.sin(this.t * 3 + u.ph) * 0.03) * S, u.z * S);
      }
      if (!this.bathOn && this.bathK < 0.02) this.bubbles.visible = false;
    }

    this.focus.lerp(this.focusT, this.snapCam ? 1 : k(4));
    const [p, l, off] = this.shotTarget();
    const kk = this.snapCam ? 1 : k(4.5);
    this.camPos.lerp(p, kk); this.camLook.lerp(l, kk); this.camOff += (off - this.camOff) * kk;
    this.snapCam = false;
    this.cam.position.copy(this.camPos);
    this.cam.lookAt(this.camLook);
    this.cam.setViewOffset(W, H, this.camOff * W, 0, W, H);

    if (this.pet) this.pet.update(dt);
  }

  render() {
    const r = this.renderer;
    r.setViewport(0, 0, this.bw, this.bh);
    r.render(this.scene, this.cam);
  }

  project(v, out = {}) {
    this._v.copy(v).project(this.cam);
    out.x = (this._v.x * 0.5 + 0.5) * W;
    out.y = (-this._v.y * 0.5 + 0.5) * H;
    return out;
  }

  portrait(spec) {
    const key = [spec.species, spec.stage, spec.coat, spec.wear ? Object.values(spec.wear).join(',') : ''].join('|');
    if (this.portraits.has(key)) return this.portraits.get(key);
    const size = Math.min(this.bw, this.bh, 256);
    const a = new Animal(spec.species, spec.stage || 'adult', spec.coat);
    if (spec.wear) a.setWear(spec.wear);
    a.play('still', { expr: 'smile', tilt: 0.06 });
    for (let i = 0; i < 20; i++) a.update(0.05);
    this.pScene.add(a.group);
    const hy = (a.d.hipY + a.d.neckY + a.d.headCY) * a.d.S;
    this.pCam.position.set(0.35, hy + 0.2, 4.6);
    this.pCam.lookAt(0, hy - 0.02 + a.tune.portraitY, 0);
    const r = this.renderer;
    const rim = RIM.rimColor.value.clone(); RIM.rimColor.value.set('#FFF4DE');
    this.pScene.background = C(SPECIES[spec.species].bg);
    r.setViewport(0, 0, size, size); r.setScissor(0, 0, size, size); r.setScissorTest(true);
    r.render(this.pScene, this.pCam);
    const out = document.createElement('canvas'); out.width = out.height = 128;
    out.getContext('2d').drawImage(r.domElement, 0, this.bh - size, size, size, 0, 0, 128, 128);
    r.setScissorTest(false);
    RIM.rimColor.value.copy(rim);
    this.pScene.remove(a.group);
    this.portraits.set(key, out);
    return out;
  }
}
