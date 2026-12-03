import * as THREE from 'three';
import { ITEM } from './data.js';
import { SPECIES_DEFS } from './species/index.js';

export const RIM = { rimColor: { value: new THREE.Color('#FFF4DE') }, rimAmt: { value: 0.3 } };

let _grad = null;
function gradientMap() {
  if (_grad) return _grad;
  const c = document.createElement('canvas'); c.width = 128; c.height = 1;
  const g = c.getContext('2d');
  const gr = g.createLinearGradient(0, 0, 128, 0);
  gr.addColorStop(0, '#8e8e8e'); gr.addColorStop(0.4, '#9a9a9a');
  gr.addColorStop(0.6, '#ffffff'); gr.addColorStop(1, '#ffffff');
  g.fillStyle = gr; g.fillRect(0, 0, 128, 1);
  _grad = new THREE.CanvasTexture(c);
  _grad.minFilter = _grad.magFilter = THREE.LinearFilter;
  _grad.generateMipmaps = false;
  return _grad;
}

export function toon(color, o = {}) {
  const m = new THREE.MeshToonMaterial({ color, gradientMap: gradientMap(), ...o });
  m.onBeforeCompile = (sh) => {
    sh.uniforms.rimColor = RIM.rimColor;
    sh.uniforms.rimAmt = RIM.rimAmt;
    sh.fragmentShader = sh.fragmentShader
      .replace('#include <common>', '#include <common>\nuniform vec3 rimColor;\nuniform float rimAmt;')
      .replace('#include <opaque_fragment>',
        'float rimF = pow(1.0 - saturate(dot(normalize(vViewPosition), normal)), 2.6);\n' +
        'outgoingLight += rimColor * rimF * rimAmt;\n#include <opaque_fragment>');
  };
  return m;
}
export const flat = (color, o = {}) => new THREE.MeshBasicMaterial({ color, ...o });

const SPH = new THREE.SphereGeometry(1, 40, 28);
const SPH_LO = new THREE.SphereGeometry(1, 18, 12);
const DOME = new THREE.SphereGeometry(1, 32, 14, 0, Math.PI * 2, 0, Math.PI / 2);
const CONE = (() => {
  const p = [[1, 0], [0.9, 0.18], [0.72, 0.42], [0.48, 0.68], [0.25, 0.87], [0.1, 0.97], [0.001, 1]];
  return new THREE.LatheGeometry(p.map(([x, y]) => new THREE.Vector2(x, y)), 24);
})();
const ARC = new THREE.TorusGeometry(1, 0.22, 8, 18, Math.PI);
const ARC_THIN = new THREE.TorusGeometry(1, 0.3, 8, 14, Math.PI);
const DISC = new THREE.CircleGeometry(1, 24);

export function ell(rx, ry, rz, material, lo) {
  const m = new THREE.Mesh(lo ? SPH_LO : SPH, material);
  m.scale.set(rx, ry, rz);
  m.castShadow = true;
  return m;
}
export function cone(r, h, rz, material) {
  const m = new THREE.Mesh(CONE, material);
  m.scale.set(r, h, rz);
  m.castShadow = true;
  return m;
}
export function at(m, x, y, z) { m.position.set(x, y, z); return m; }

export function canvasTex(w, h, draw) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  draw(c.getContext('2d'), w, h);
  const t = new THREE.CanvasTexture(c);
  t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = 4;
  return t;
}

export function stripe(g, x0, y0, x1, y1, hw) {
  const dx = x1 - x0, dy = y1 - y0, l = Math.hypot(dx, dy) || 1;
  const nx = (-dy / l) * hw, ny = (dx / l) * hw;
  const mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
  g.beginPath();
  g.moveTo(x0, y0);
  g.quadraticCurveTo(mx + nx * 1.6, my + ny * 1.6, x1, y1);
  g.quadraticCurveTo(mx - nx * 1.6, my - ny * 1.6, x0, y0);
  g.fill();
}

function clothTex(c1, c2, pat) {
  return canvasTex(64, 64, (g, W, H) => {
    g.fillStyle = c1; g.fillRect(0, 0, W, H);
    g.fillStyle = c2;
    if (pat === 'stripes') { for (let y = 6; y < H; y += 20) g.fillRect(0, y, W, 8); }
    if (pat === 'sailor') { g.fillRect(0, H - 14, W, 14); g.fillStyle = c1; g.fillRect(0, H - 9, W, 3); }
  });
}

const ST = {
  baby: { S: 0.72, body: [0.36, 0.34, 0.33], head: [0.52, 0.47, 0.48], limb: 0.72, ear: 0.78, eye: 1.14, snout: 0.78 },
  young: { S: 0.86, body: [0.43, 0.44, 0.39], head: [0.54, 0.485, 0.49], limb: 0.9, ear: 0.92, eye: 1.05, snout: 0.9 },
  adult: { S: 1.0, body: [0.5, 0.54, 0.44], head: [0.56, 0.5, 0.5], limb: 1, ear: 1, eye: 1, snout: 1 },
};
const TUNE_DEFAULT = {
  S: 1, body: [1, 1, 1], head: [1, 1, 1],
  eye: [0.43, 0.0],
  eyeZ: 0,
  eyeSize: 1,
  neck: 1.7,
  armRest: 0.34,
  portraitY: 0.05,
};

const EXPR = {
  neutral: { eyes: 'open', lid: 1, brow: null, mouth: 'w', blush: 0.35 },
  happy: { eyes: 'up', lid: 1, brow: null, mouth: 'open', blush: 0.7 },
  smile: { eyes: 'open', lid: 1, brow: null, mouth: 'smile', blush: 0.55 },
  sad: { eyes: 'open', lid: 0.85, brow: 0.45, mouth: 'frown', blush: 0 },
  tired: { eyes: 'open', lid: 0.5, brow: 0.15, mouth: 'w', blush: 0 },
  yawn: { eyes: 'down', lid: 1, brow: null, mouth: 'o', blush: 0.2 },
  sick: { eyes: 'open', lid: 0.55, brow: 0.5, mouth: 'frown', blush: 0.9 },
  sleep: { eyes: 'down', lid: 1, brow: null, mouth: 'w', blush: 0.4 },
  eat: { eyes: 'up', lid: 1, brow: null, mouth: 'open', blush: 0.6 },
  wow: { eyes: 'open', lid: 1.12, brow: null, mouth: 'o', blush: 0.5 },
  shock: { eyes: 'open', lid: 1.32, brow: -0.12, mouth: 'o', blush: 0.25 },
  laugh: { eyes: 'up', lid: 1, brow: null, mouth: 'open', blush: 1 },
  squeeze: { eyes: 'down', lid: 1, brow: 0.5, mouth: 'frown', blush: 0.45 },
  grump: { eyes: 'open', lid: 0.66, brow: -0.42, mouth: 'frown', blush: 0.95 },
  pray: { eyes: 'down', lid: 1, brow: null, mouth: 'smile', blush: 0.55 },
  read: { eyes: 'open', lid: 0.8, brow: null, mouth: 'smile', blush: 0.55 },
};
const MOOD_EXPR = { happy: 'smile', neutral: 'neutral', sad: 'sad', hungry: 'sad', tired: 'tired', sick: 'sick', dirty: 'neutral' };

const lerp = (a, b, t) => a + (b - a) * t;

export const KIT = { toon, flat, ell, cone, at, canvasTex, stripe, lerp, THREE, SPH, SPH_LO, DOME, CONE, DISC };

export class Animal {
  constructor(species, stage, coat) {
    this.species = species; this.stage = stage; this.coat = coat;
    const def = this.def = SPECIES_DEFS[species] || SPECIES_DEFS.bunny;
    const st = ST[stage];
    const tn = this.tune = { ...TUNE_DEFAULT, ...(typeof def.tune === 'function' ? def.tune(stage, coat) : def.tune) };
    const pal = this.pal = def.palette(coat, stage);
    const [bw, bh, bd] = st.body.map((v, i) => v * tn.body[i]);
    const [hw, hh, hd] = st.head.map((v, i) => v * tn.head[i]);
    const L = st.limb, sn = st.snout;
    const hipY = 0.15 * L;
    const neckY = bh * tn.neck;
    const headCY = hh * 0.74;
    const er = 0.078 * st.eye * tn.eyeSize;
    const S = st.S * tn.S;
    const d = this.d = { bw, bh, bd, hw, hh, hd, L, hipY, neckY, headCY, er, S, sn, E: st.ear };
    this.height = (hipY + neckY + headCY + hh) * S;

    const root = this.group = new THREE.Group();
    const inner = this.inner = new THREE.Group(); root.add(inner);
    const hip = this.hip = new THREE.Group(); inner.add(hip);
    const body = this.body = new THREE.Group(); body.position.y = hipY; hip.add(body);

    const mMain = toon(pal.main);
    const mHead = pal.head ? toon(pal.head) : mMain;
    const mat = {
      main: mMain, head: mHead,
      belly: pal.belly ? toon(pal.belly) : mMain,
      paw: pal.paw && pal.paw !== pal.main ? toon(pal.paw) : mMain,
      inner: pal.inner ? toon(pal.inner) : mMain,
      nose: toon(pal.nose || '#3A2626'),
      eye: flat('#2A1C20'),
      white: flat('#FFFFFF'),
      torso: mMain, skull: mHead,
    };
    const k = this.k = {
      ...KIT, a: this, species, stage, coat, st, tn, pal, d, mat,
      root, inner, hip, body,
      mouthPos: new THREE.Vector3(0, -hh * 0.4, hd * 0.98),
      armLen: 0.2 * L + bh * 0.12,
      underOutfit: [],
    };
    if (def.skin) Object.assign(mat, def.skin(k));

    k.torso = at(ell(bw, bh, bd, mat.torso), 0, bh, 0); body.add(k.torso);
    const neck = this.neck = k.neck = new THREE.Group(); neck.position.y = neckY; body.add(neck);
    const head = this.head = k.head = new THREE.Group(); head.position.y = headCY; neck.add(head);
    k.skull = ell(hw, hh, hd, mat.skull); head.add(k.skull);
    k.surf = (yaw, pitch, f = 1) => new THREE.Vector3(
      hw * Math.sin(yaw) * Math.cos(pitch) * f, hh * Math.sin(pitch) * f, hd * Math.cos(yaw) * Math.cos(pitch) * f);

    this.armLen = k.armLen;
    const mkArmPivot = (side) => { const p = new THREE.Group(); p.position.set(side * bw * 0.8, bh * 1.36, bd * 0.08); body.add(p); return p; };
    this.armR = k.armR = mkArmPivot(1); this.armL = k.armL = mkArmPivot(-1);
    const mkLegPivot = (side) => { const p = new THREE.Group(); p.position.set(side * bw * 0.46, hipY + 0.03, 0); hip.add(p); return p; };
    this.legR = k.legR = mkLegPivot(1); this.legL = k.legL = mkLegPivot(-1);
    k.footY = -(hipY + 0.03);
    const tail = this.tail = k.tail = new THREE.Group(); body.add(tail);
    this.tailBase = [0, 0, 0];

    this.ears = [];
    k.mkEar = (side, x, y, z, tilt) => {
      const p = new THREE.Group();
      p.position.set(side * x, y, z);
      p.userData.base = -side * tilt;
      p.userData.side = side;
      head.add(p);
      this.ears.push(p);
      return p;
    };
    k.stdArms = (m = mat.main, paw = mat.paw) => {
      for (const p of [k.armR, k.armL]) {
        p.add(at(ell(0.095, k.armLen, 0.1, m), 0, -k.armLen * 0.85, 0));
        if (paw !== m) p.add(at(ell(0.092, 0.09, 0.097, paw), 0, -k.armLen * 1.55, 0));
      }
    };
    k.stdFeet = (m = mat.paw, len = 0.19) => {
      for (const p of [k.legR, k.legL]) p.add(at(ell(0.145 * L, 0.095, len * L, m), 0, k.footY + 0.09, 0.08));
    };
    k.tube = (pts, r, m, seg = 20, rad = 10) => {
      const curve = new THREE.CatmullRomCurve3(pts);
      const t = new THREE.Mesh(new THREE.TubeGeometry(curve, seg, r, rad), m);
      t.castShadow = true;
      t.userData.curve = curve;
      return t;
    };

    def.build(k);
    if (k.tailBase) this.tailBase = k.tailBase;
    this.armBase = [this.armR.position.clone(), this.armL.position.clone()];
    this.underOutfit = k.underOutfit;

    const [eyeYaw, eyePitch] = tn.eye;
    const ez = hd * tn.eyeZ;
    this.eyes = [];
    this.eyePos = [];
    for (const side of [1, -1]) {
      const g = new THREE.Group();
      const yaw = side * eyeYaw;
      g.position.copy(k.surf(yaw, eyePitch, 0.985)); g.position.z += ez;
      g.rotation.set(-eyePitch, yaw * 0.95, 0, 'YXZ');
      const open = new THREE.Group();
      const ball = ell(er * 0.82, er, er * 0.4, mat.eye, true); ball.castShadow = false;
      const h1 = ell(er * 0.3, er * 0.3, er * 0.2, mat.white, true); h1.castShadow = false; h1.position.set(-er * 0.2, er * 0.36, er * 0.34);
      const h2 = ell(er * 0.14, er * 0.14, er * 0.1, mat.white, true); h2.castShadow = false; h2.position.set(er * 0.28, -er * 0.32, er * 0.36);
      open.add(ball, h1, h2);
      const arc = new THREE.Mesh(ARC, mat.eye); arc.scale.setScalar(er * 0.9); arc.position.z = er * 0.18;
      const brow = ell(er * 0.8, er * 0.17, er * 0.16, mat.eye, true); brow.castShadow = false; brow.position.set(0, er * 1.55, er * 0.25);
      g.add(open, arc, brow);
      head.add(g);
      this.eyes.push({ g, open, arc, brow, side });
      const ep = k.surf(yaw, eyePitch, 1); ep.z += ez;
      this.eyePos.push({ pos: ep, yaw, pitch: eyePitch });
    }

    this.blush = [];
    const mBlush = flat('#FF7E9D', { transparent: true, opacity: 0.4, depthWrite: false });
    this.mBlush = mBlush;
    for (const side of [1, -1]) {
      const b = new THREE.Mesh(DISC, mBlush);
      const yaw = side * (eyeYaw + 0.36), pitch = eyePitch - 0.3;
      b.position.copy(k.surf(yaw, pitch, 1.012)); b.position.z += hd * tn.eyeZ * 1.2;
      b.rotation.set(-pitch, yaw, 0, 'YXZ');
      b.scale.set(er * 0.95, er * 0.58, 1);
      head.add(b);
      this.blush.push(b);
    }

    this.mouth = null;
    if (k.mouthPos) {
      const m = new THREE.Group(); m.position.copy(k.mouthPos);
      const mk = (r, flip, x = 0) => {
        const a = new THREE.Mesh(ARC_THIN, mat.eye); a.scale.setScalar(r);
        a.rotation.z = flip ? 0 : Math.PI; a.position.x = x; return a;
      };
      const w = new THREE.Group(); w.add(mk(0.032, false, -0.032), mk(0.032, false, 0.032)); w.position.y = 0.03;
      const smile = mk(0.05, false); smile.position.y = 0.035;
      const frown = mk(0.042, true); frown.position.y = -0.03;
      const open = new THREE.Group();
      const hole = ell(0.062, 0.058, 0.03, flat('#7A2233'), true); hole.castShadow = false;
      const tongue = ell(0.04, 0.03, 0.02, flat('#FF8FA8'), true); tongue.castShadow = false; tongue.position.set(0, -0.026, 0.016);
      open.add(hole, tongue); open.position.y = -0.01;
      const o = ell(0.034, 0.042, 0.025, flat('#7A2233'), true); o.castShadow = false;
      m.add(w, smile, frown, open, o);
      if (k.mouthScale) m.scale.setScalar(k.mouthScale);
      head.add(m);
      this.mouth = { w, smile, frown, open, o };
    }

    this.hatAnchor = new THREE.Group();
    this.hatAnchor.position.y = hh * 0.9 + (k.hatLift || 0);
    this.hatAnchor.scale.setScalar(hw / 0.56);
    head.add(this.hatAnchor);
    this.neckAnchor = new THREE.Group(); this.neckAnchor.position.y = neckY + (k.neckLift || 0); body.add(this.neckAnchor);
    this.wear = [];
    this.iceBag = new THREE.Group();
    this.iceBag.add(at(ell(0.21, 0.11, 0.19, toon('#8FD3F4')), 0, 0.05, 0.04));
    this.iceBag.add(at(ell(0.06, 0.05, 0.06, toon('#FFFFFF')), 0, 0.16, 0.04));
    this.iceBag.visible = false;
    this.hatAnchor.add(this.iceBag);
    this.hatGroup = new THREE.Group(); this.hatAnchor.add(this.hatGroup);

    this.t = Math.random() * 10; this.at = 0;
    this.action = 'idle'; this.mood = 'neutral';
    this.opts = {}; this.onDone = null;
    this.P = { hop: 0, squash: 1, leanX: 0, leanZ: 0, twist: 0, sit: 0, headX: 0, headY: 0, headZ: 0, armL: 0, armR: 0, armSw: 0, armFwd: 0, armIn: 0, legL: 0, legR: 0, ear: 0, tail: 0 };
    this.T = { ...this.P };
    this.face = 0; this.faceT = 0;
    this.pos = new THREE.Vector3(); this.baseY = 0;
    this.pop = 1;
    this.blinkT = 2; this.blink = 0;
    this.expr = null; this.beatT = 9; this.walkPh = 0; this.vx = 0;
    this.setExpr('neutral');
    this.update(0);
  }

  setExpr(name) {
    if (this.expr === name) return;
    this.expr = name;
    const e = EXPR[name] || EXPR.neutral;
    this.lid = e.lid;
    for (const eye of this.eyes) {
      eye.open.visible = e.eyes === 'open';
      eye.arc.visible = e.eyes !== 'open';
      eye.arc.rotation.z = e.eyes === 'up' ? 0 : Math.PI;
      eye.arc.position.y = e.eyes === 'up' ? -this.d.er * 0.4 : this.d.er * 0.4;
      eye.brow.visible = e.brow != null;
      if (e.brow != null) eye.brow.rotation.z = eye.side * e.brow;
    }
    this.mBlush.opacity = e.blush * 0.6;
    for (const b of this.blush) b.visible = e.blush > 0;
    if (this.mouth) for (const k in this.mouth) this.mouth[k].visible = k === e.mouth;
  }

  setSick(v) { this.iceBag.visible = v; this.hatGroup.visible = !v; }

  play(action, opts = {}, onDone = null) {
    this.action = action; this.at = 0; this.opts = opts; this.onDone = onDone;
  }
  done() {
    const cb = this.onDone; this.onDone = null;
    this.action = 'idle'; this.at = 0;
    if (cb) cb();
  }
  walkTo(x, z, onDone, speed) { this.play('walk', { x, z, speed }, onDone); }
  beat() { this.beatT = 0; }

  setWear(w) {
    const key = [w.outfit, w.hat, w.face, w.neck].join('|');
    if (key === this.wearKey) return;
    this.wearKey = key;
    for (const o of this.wear) o.parent && o.parent.remove(o);
    this.wear = [];
    const add = (parent, o) => { parent.add(o); this.wear.push(o); };
    const d = this.d;
    for (const m of this.underOutfit) m.visible = !(w.outfit && ITEM[w.outfit]);
    if (w.hat && ITEM[w.hat]) add(this.hatGroup, buildHat(ITEM[w.hat]));
    if (w.face && ITEM[w.face]) add(this.head, buildFace(ITEM[w.face], this));
    if (w.neck && ITEM[w.neck]) add(this.neckAnchor, buildNeck(ITEM[w.neck], d));
    if (w.outfit && ITEM[w.outfit]) {
      const it = ITEM[w.outfit];
      add(this.body, buildOutfit(it, d));
      if (it.pat !== 'overalls') {
        const mS = toon(it.c);
        for (const arm of [this.armR, this.armL]) {
          const s = this.def.sleeve ? this.def.sleeve(this, mS) : ell(0.115, this.armLen * 0.62, 0.12, mS);
          s.position.y = -this.armLen * 0.52;
          add(arm, s);
        }
      }
    }
  }

  update(dt) {
    this.t += dt; this.at += dt; this.beatT += dt;
    const t = this.t, a = this.at, T = this.T, P = this.P, d = this.d;
    for (const k in T) T[k] = 0;
    T.squash = 1;
    const m = this.mood;
    const slow = (m === 'sad' || m === 'tired' || m === 'sick' || m === 'hungry') ? 0.6 : 1;
    T.squash = 1 + Math.sin(t * 2.1 * slow) * 0.014;
    T.tail = Math.sin(t * 2.4 * slow) * (m === 'happy' ? 0.5 : 0.22);
    let expr = MOOD_EXPR[m] || 'neutral';
    let face = 0;
    const tw = Math.sin(t * 1.3) > 0.95 ? 0.3 : 0;

    switch (this.action) {
      case 'idle': {
        T.headZ = Math.sin(t * 0.8) * 0.07;
        T.headY = Math.sin(t * 0.37 + 1) * 0.16;
        T.ear = tw;
        if (m === 'happy') {
          const ph = t % 5.5;
          if (ph < 0.9) { T.hop = Math.abs(Math.sin((ph / 0.45) * Math.PI)) * 0.13 * d.S; T.armL = T.armR = 0.9; expr = 'happy'; }
        } else if (m === 'sad' || m === 'hungry') {
          T.headX = 0.26; T.ear = -0.5; T.headY *= 0.4;
        } else if (m === 'tired') {
          const ph = t % 6.5;
          T.headX = 0.22; T.ear = -0.3;
          if (ph < 1.3) { T.headX = -0.18; expr = 'yawn'; T.armR = 1.4; }
        } else if (m === 'sick') {
          T.sit = 1; T.headX = 0.2; T.leanZ = Math.sin(t * 0.9) * 0.05; T.ear = -0.5; T.headY = 0;
        }
        break;
      }
      case 'walk': {
        const dx = this.opts.x - this.pos.x, dz = this.opts.z - this.pos.z;
        const dist = Math.hypot(dx, dz);
        const sp = (this.opts.speed || 0.85) * d.S + 0.2;
        if (dist < 0.04) { this.done(); break; }
        const stp = Math.min(dist, sp * dt);
        this.pos.x += (dx / dist) * stp; this.pos.z += (dz / dist) * stp;
        face = Math.atan2(dx, dz);
        this.walkPh += dt * 11 * Math.sqrt(Math.max(1, (this.opts.speed || 0.85) / 0.85));
        T.legL = Math.sin(this.walkPh) * 0.7; T.legR = -T.legL;
        T.armSw = Math.sin(this.walkPh) * 0.5;
        T.hop = Math.abs(Math.sin(this.walkPh)) * 0.05;
        T.leanX = 0.08;
        break;
      }
      case 'joy': {
        const dur = this.opts.dur || 1.5;
        T.hop = Math.abs(Math.sin(a * Math.PI * 2.3)) * 0.34 * d.S * Math.max(0, 1 - a / (dur * 1.2));
        T.armL = T.armR = 2.3;
        T.squash = 1 + Math.sin(a * Math.PI * 4.6) * 0.06;
        expr = 'happy';
        if (a > dur) this.done();
        break;
      }
      case 'stroke': {
        T.leanX = 0.14; T.headZ = Math.sin(a * 7) * 0.16; T.headX = -0.08;
        T.squash = 0.96 + Math.sin(a * 7) * 0.015; T.armL = T.armR = 0.7; T.ear = -0.25;
        T.tail = Math.sin(a * 9) * 0.7;
        expr = 'happy';
        if (a > (this.opts.hold || 0.9)) this.done();
        break;
      }
      case 'eat': {
        const dur = this.opts.dur || 2.8;
        const bite = Math.sin(a * 9.5);
        T.leanX = 0.32; T.headX = 0.3 + bite * 0.1;
        T.armL = T.armR = 0.5;
        expr = bite > 0 ? 'eat' : 'smile';
        if (a > dur) this.done();
        break;
      }
      case 'refuse': {
        T.headY = Math.sin(a * 13) * 0.45; expr = this.opts.expr || 'neutral';
        if (a > 0.9) this.done();
        break;
      }
      case 'sleep': {
        T.sit = 1; T.leanX = 0.1; T.headX = 0.36; T.headZ = 0.16; T.ear = -0.5;
        T.squash = 1 + Math.sin(t * 1.25) * 0.03; T.tail = 0;
        expr = 'sleep';
        const st = this.opts.stir != null ? a - this.opts.stir : 9;
        if (st >= 0 && st < 1.1) {
          const k = Math.sin((st / 1.1) * Math.PI);
          T.headX = 0.36 - k * 0.2; T.headZ = 0.16 - k * 0.12; T.ear = Math.sin(st * 32) * 0.5 * (1 - st / 1.1);
          if (st < 0.12) T.squash = 0.93;
          if (st > 0.2 && st < 0.8) expr = 'tired';
        }
        break;
      }
      case 'bath': {
        T.headZ = Math.sin(a * 8) * 0.14;
        T.armR = 1.3 + Math.sin(a * 15) * 0.5; T.armL = 1.3 + Math.cos(a * 15) * 0.5;
        T.squash = 1 + Math.sin(a * 8) * 0.03;
        expr = 'happy';
        if (a > (this.opts.dur || 3)) this.done();
        break;
      }
      case 'wave': {
        T.armR = 2.45 + Math.sin(a * 9) * 0.32; T.headZ = -0.12;
        expr = this.opts.expr || 'smile';
        if (a > (this.opts.dur || 2)) this.done();
        break;
      }
      case 'gulp': {
        if (a < 0.6) { T.headX = -0.42; T.armR = 2.0; expr = 'yawn'; }
        else if (a < 1.3) { T.headY = Math.sin(a * 40) * 0.08; T.squash = 0.94; expr = 'wow'; }
        else this.done();
        break;
      }
      case 'dance': {
        const b = this.beatT;
        if (b < 0.36) { T.hop = Math.sin((b / 0.36) * Math.PI) * 0.3 * d.S; T.armL = T.armR = 2.0; }
        T.squash = b < 0.36 ? 1.05 : 1 - Math.max(0, 0.08 - (b - 0.36) * 0.4);
        T.headZ = Math.sin(t * 5.2) * 0.12;
        T.tail = Math.sin(t * 8) * 0.6;
        expr = b < 0.5 ? 'happy' : 'smile';
        break;
      }
      case 'run': {
        const v = this.vx;
        this.walkPh += dt * (6 + Math.abs(v) * 5);
        const k = Math.min(1, Math.abs(v) * 0.8);
        T.legL = Math.sin(this.walkPh) * 0.7 * k; T.legR = -T.legL;
        T.leanZ = -v * 0.09; T.armL = T.armR = 2.1;
        T.hop = Math.abs(Math.sin(this.walkPh)) * 0.05 * k;
        if (b_lt(this.beatT, 0.3)) { T.squash = 1.08; expr = 'eat'; } else expr = 'smile';
        break;
      }
      case 'pop': {
        const k = Math.min(1, a / 0.55);
        const c1 = 1.70158, c3 = c1 + 1;
        this.pop = 1 + c3 * Math.pow(k - 1, 3) + c1 * Math.pow(k - 1, 2);
        T.hop = Math.sin(Math.min(1, a / 0.7) * Math.PI) * 0.5;
        T.armL = T.armR = 2.3; expr = 'happy';
        if (a > 1.1) { this.pop = 1; this.done(); }
        break;
      }
      case 'startle': {
        const big = this.opts.big ?? 1;
        if (a < 0.09) { T.squash = 0.84; T.armL = T.armR = 0.5; T.ear = 0.5; expr = 'shock'; }
        else if (a < 0.56) {
          const k = (a - 0.09) / 0.47;
          T.hop = Math.sin(k * Math.PI) * 0.42 * d.S * big;
          T.squash = k < 0.5 ? 1.12 : 1.03; T.armL = T.armR = 2.65; T.ear = 0.8; T.headX = -0.24;
          T.legL = 0.4; T.legR = -0.4; T.tail = 1.3; expr = 'shock';
        } else if (a < 0.68) { T.squash = 0.84; T.armL = T.armR = 1.7; T.ear = 0.6; expr = 'shock'; }
        else { T.armL = T.armR = 1.05; T.ear = 0.45; T.headX = -0.1; T.leanZ = Math.sin(a * 42) * 0.025; T.tail = 0.9; expr = 'shock'; }
        if (a > (this.opts.dur || 1.15)) this.done();
        break;
      }
      case 'cower': {
        const peek = a > 1.15;
        T.sit = 0.55; T.squash = 0.9; T.leanX = 0.12; T.ear = -0.75; T.tail = -0.3;
        T.headX = peek ? 0.12 : 0.36; T.armL = T.armR = peek ? 1.15 : 2.25;
        if (peek) { T.headY = Math.sin((a - 1.15) * 5) * 0.3; expr = 'wow'; }
        else { T.leanZ = Math.sin(a * 40) * 0.03; expr = 'squeeze'; }
        if (a > (this.opts.dur || 1.9)) this.done();
        break;
      }
      case 'laugh': {
        const dur = this.opts.dur || 2;
        const fade = Math.max(0, 1 - Math.max(0, a - dur + 0.45) / 0.45), g = Math.sin(a * 21);
        expr = 'laugh'; T.ear = 0.25; T.tail = Math.sin(a * 12) * 0.85;
        if (this.opts.big) {
          T.sit = 1; T.leanX = -0.3; T.leanZ = Math.sin(a * 5.5) * 0.3 * fade; T.headX = -0.28;
          T.legL = (0.5 + Math.sin(a * 15) * 0.6) * fade; T.legR = (0.5 - Math.sin(a * 15) * 0.6) * fade;
          T.armL = T.armR = 0.55 + g * 0.12; T.squash = 1 + g * 0.04 * fade;
        } else {
          T.leanX = -0.13; T.headX = -0.2 + g * 0.06; T.headZ = Math.sin(a * 6) * 0.16;
          T.armL = T.armR = 0.55 + g * 0.12; T.squash = 1 + g * 0.045 * fade;
          T.hop = Math.abs(Math.sin(a * 10.5)) * 0.03 * d.S * fade;
        }
        if (a > dur) this.done();
        break;
      }
      case 'huff': {
        const dur = this.opts.dur || 1.8;
        expr = 'grump'; T.ear = -0.35; T.leanX = -0.06; T.headX = -0.16; T.headZ = 0.12;
        T.armL = T.armR = 0.15;
        T.squash = 1 + (a < 0.3 ? Math.sin((a / 0.3) * Math.PI) * 0.09 : 0);
        if (a < 0.5) { T.hop = Math.abs(Math.sin((a / 0.25) * Math.PI)) * 0.04 * d.S; T.legL = a < 0.25 ? 0.35 : 0; T.legR = a >= 0.25 ? 0.35 : 0; }
        T.tail = Math.sin(a * 16) * 0.5;
        if (a > dur) this.done();
        break;
      }
      case 'still': { expr = this.opts.expr || expr; T.headZ = this.opts.tilt || 0; break; }
      case 'pray': {
        T.sit = 1; T.leanX = 0.05; T.headX = 0.32 + Math.sin(t * 1.1) * 0.025; T.ear = -0.22;
        T.armIn = 1; T.armFwd = 2.4; T.armL = T.armR = -0.7;
        T.squash = 1 + Math.sin(t * 1.25) * 0.02; T.tail = Math.sin(t * 1.2) * 0.12;
        expr = 'pray';
        if (a > (this.opts.dur || 3)) this.done();
        break;
      }
      case 'read': {
        T.sit = 1; T.leanX = 0.06; T.headX = 0.3; T.headY = Math.sin(a * 1.6) * 0.1; T.ear = 0.1;
        T.armIn = 0.8; T.armFwd = 1.0; T.armL = T.armR = -0.45;
        T.squash = 1 + Math.sin(t * 1.4) * 0.015; T.tail = Math.sin(t * 2) * 0.25;
        expr = 'read';
        if (a > (this.opts.dur || 4)) this.done();
        break;
      }
      default: break;
    }
    if (this.opts.face != null && this.action !== 'walk') face = this.opts.face;
    this.setExpr(expr);

    const s = (k, r) => { P[k] += (T[k] - P[k]) * (1 - Math.exp(-dt * r)); };
    P.hop = T.hop;
    s('squash', 30);
    for (const k of ['leanX', 'leanZ', 'twist', 'sit', 'headX', 'headY', 'headZ', 'armL', 'armR', 'armFwd', 'armIn', 'ear']) s(k, 11);
    for (const k of ['legL', 'legR', 'armSw', 'tail']) s(k, 22);
    let df = face - this.face; df = Math.atan2(Math.sin(df), Math.cos(df));
    this.face += df * (1 - Math.exp(-dt * 9));

    this.blinkT -= dt;
    if (this.blinkT < 0) { this.blink = 0.13; this.blinkT = 1.8 + Math.random() * 3.5; }
    this.blink = Math.max(0, this.blink - dt);
    const lid = this.blink > 0 ? 0.08 : this.lid;
    for (const e of this.eyes) e.open.scale.y = lid;

    const g = this.group;
    g.position.set(this.pos.x, this.baseY + this.pos.y + P.hop, this.pos.z);
    g.rotation.y = this.face;
    const inv = 1 / Math.sqrt(Math.max(0.3, P.squash));
    this.inner.scale.set(d.S * inv * this.pop, d.S * P.squash * this.pop, d.S * inv * this.pop);
    this.hip.position.y = -P.sit * d.hipY * 0.5;
    this.body.rotation.set(P.leanX, P.twist, P.leanZ);
    this.neck.rotation.set(P.headX, P.headY, P.headZ);
    const rest = this.tune.armRest;
    for (const [i, arm] of [this.armR, this.armL].entries()) {
      const b = this.armBase[i];
      arm.position.set(b.x * (1 - 0.6 * P.armIn), b.y - 0.04 * P.armIn, b.z + d.bd * 0.62 * P.armIn);
    }
    this.armR.rotation.set(-P.armSw - P.armFwd, 0, rest + P.armR);
    this.armL.rotation.set(P.armSw - P.armFwd, 0, -(rest + P.armL));
    if (this.action === 'read' && !this.book) this.book = this.mkBook();
    if (this.book) this.book.visible = this.action === 'read';
    this.legR.rotation.x = P.legR - P.sit * 1.2;
    this.legL.rotation.x = P.legL - P.sit * 1.2;
    for (const e of this.ears) {
      const side = e.userData.side;
      e.rotation.z = e.userData.base + side * (P.ear < 0 ? P.ear * 0.9 : (side > 0 ? P.ear : 0));
      e.rotation.x = P.ear < 0 ? P.ear * 0.25 : 0;
    }
    this.tail.rotation.set(this.tailBase[0], this.tailBase[1] + P.tail, this.tailBase[2] + P.tail * 0.3);
    if (this.def.animate) this.def.animate(this, dt, P);
  }

  mkBook() {
    const d = this.d, g = new THREE.Group();
    const mCover = toon('#8E2D3A'), mPage = toon('#FFF4DC'), mGold = toon('#F2C14E');
    const w = 0.19 + d.bw * 0.12, h = w * 1.3, open = 0.5;
    for (const side of [1, -1]) {
      const half = new THREE.Group();
      half.rotation.y = side * open;
      const cover = new THREE.Mesh(new THREE.BoxGeometry(w, h, 0.016), mCover);
      cover.position.set(side * w / 2, 0, 0); cover.castShadow = true;
      const pages = new THREE.Mesh(new THREE.BoxGeometry(w * 0.94, h * 0.93, 0.03), mPage);
      pages.position.set(side * w * 0.49, 0, -0.022);
      half.add(cover, pages);
      if (side > 0) {
        const v = new THREE.Mesh(new THREE.BoxGeometry(w * 0.11, h * 0.5, 0.008), mGold); v.position.set(w * 0.5, h * 0.04, 0.011);
        const hz = new THREE.Mesh(new THREE.BoxGeometry(w * 0.38, h * 0.085, 0.008), mGold); hz.position.set(w * 0.5, h * 0.12, 0.011);
        half.add(v, hz);
      }
      g.add(half);
    }
    const ribbon = new THREE.Mesh(new THREE.BoxGeometry(0.018, h * 0.32, 0.006), toon('#E04A5A'));
    ribbon.position.set(0.012, -h * 0.6, -0.01); g.add(ribbon);
    g.position.set(0, d.bh * 1.36 - this.armLen * 0.55, d.bd + 0.16);
    g.rotation.x = -0.35;
    this.body.add(g);
    return g;
  }

  headTop(out = new THREE.Vector3()) {
    out.set(0, this.d.hh * 1.2, 0);
    return this.head.localToWorld(out);
  }
  center(out = new THREE.Vector3()) {
    out.set(0, this.d.bh, 0);
    return this.body.localToWorld(out);
  }
}

function b_lt(v, x) { return v < x; }

function cyl(rt, rb, h, material, open) {
  const m = new THREE.Mesh(new THREE.CylinderGeometry(rt, rb, h, 28, 1, !!open), material);
  m.castShadow = true;
  return m;
}
function torus(R, r, material) {
  const m = new THREE.Mesh(new THREE.TorusGeometry(R, r, 10, 28), material);
  m.castShadow = true;
  return m;
}

function buildHat(it) {
  const g = new THREE.Group();
  const A = toon(it.c), B = toon(it.c2 || '#FFFFFF');
  switch (it.id) {
    case 'hat_straw': {
      g.add(at(cyl(0.47, 0.47, 0.03, A), 0, 0, 0));
      g.add(at(cyl(0.24, 0.27, 0.2, A), 0, 0.1, 0));
      g.add(at(ell(0.24, 0.05, 0.24, A), 0, 0.2, 0));
      g.add(at(cyl(0.278, 0.283, 0.065, B), 0, 0.05, 0));
      g.position.set(0, -0.03, 0.02); g.rotation.set(-0.12, 0, 0.07);
      break;
    }
    case 'hat_beanie': {
      const dome = new THREE.Mesh(DOME, A); dome.castShadow = true;
      dome.scale.set(0.5, 0.36, 0.46); dome.position.y = -0.2;
      g.add(dome);
      const cuff = torus(0.47, 0.055, B); cuff.rotation.x = Math.PI / 2; cuff.scale.set(1, 0.93, 1.2); cuff.position.y = -0.19;
      g.add(cuff);
      g.add(at(ell(0.09, 0.09, 0.09, B), 0, 0.2, 0));
      g.rotation.x = -0.1;
      break;
    }
    case 'hat_party': {
      const c = new THREE.Mesh(new THREE.ConeGeometry(0.16, 0.38, 28), A); c.castShadow = true; c.position.y = 0.17;
      g.add(c);
      g.add(at(ell(0.055, 0.055, 0.055, B), 0, 0.37, 0));
      const rim = torus(0.16, 0.022, B); rim.rotation.x = Math.PI / 2; rim.position.y = -0.01; g.add(rim);
      g.position.set(0.1, -0.03, 0.04); g.rotation.z = -0.24;
      break;
    }
    case 'hat_flower': {
      for (let i = 0; i < 5; i++) {
        const a = (i / 5) * Math.PI * 2 + 0.3;
        g.add(at(ell(0.07, 0.07, 0.028, A), Math.cos(a) * 0.08, Math.sin(a) * 0.08, 0));
      }
      g.add(at(ell(0.052, 0.052, 0.046, B), 0, 0, 0.012));
      g.position.set(0.33, -0.1, 0.33); g.rotation.set(-0.35, 0.7, 0);
      break;
    }
    case 'hat_bow': {
      for (const s of [1, -1]) {
        const l = ell(0.14, 0.09, 0.07, A); l.position.x = s * 0.125; l.rotation.z = s * 0.28; g.add(l);
      }
      g.add(at(ell(0.058, 0.066, 0.066, B), 0, 0, 0.012));
      g.position.set(0.17, -0.005, 0.08); g.rotation.set(-0.2, 0, -0.32);
      break;
    }
    case 'hat_crown': {
      const ring = cyl(0.165, 0.14, 0.1, toon(it.c, { side: THREE.DoubleSide }), true); ring.position.y = 0.05; g.add(ring);
      for (let i = 0; i < 5; i++) {
        const a = (i / 5) * Math.PI * 2 + Math.PI / 2;
        const p = new THREE.Mesh(new THREE.ConeGeometry(0.042, 0.09, 12), A); p.castShadow = true;
        p.position.set(Math.cos(a) * 0.155, 0.135, Math.sin(a) * 0.155); g.add(p);
        g.add(at(ell(0.022, 0.022, 0.022, B), Math.cos(a) * 0.155, 0.19, Math.sin(a) * 0.155));
      }
      g.position.set(0.08, -0.03, 0.03); g.rotation.z = -0.16;
      break;
    }
    default: break;
  }
  return g;
}

function buildFace(it, animal) {
  const g = new THREE.Group();
  const er = animal.d.er;
  const sun = it.id === 'face_sun';
  const M = sun ? flat('#22223B') : toon(it.c);
  const pts = [];
  for (const e of animal.eyePos) {
    const h = new THREE.Group();
    h.position.copy(e.pos).multiplyScalar(1.07);
    h.rotation.set(-e.pitch, e.yaw * 0.8, 0, 'YXZ');
    if (sun) {
      const lens = ell(er * 1.75, er * 1.4, er * 0.3, M, true);
      const hl = ell(er * 0.5, er * 0.16, er * 0.1, flat('#8F8FB8'), true); hl.castShadow = false;
      hl.position.set(-er * 0.5, er * 0.6, er * 0.26); hl.rotation.z = 0.5;
      h.add(lens, hl);
    } else {
      const ring = torus(er * 1.65, er * 0.2, M);
      const glass = new THREE.Mesh(DISC, flat('#FFFFFF', { transparent: true, opacity: 0.22, depthWrite: false }));
      glass.scale.setScalar(er * 1.6);
      h.add(ring, glass);
    }
    g.add(h);
    pts.push(h.position.clone());
  }
  const mid = pts[0].clone().add(pts[1]).multiplyScalar(0.5);
  const bridge = ell(Math.abs(pts[0].x) * 0.55, er * 0.2, er * 0.2, M, true);
  bridge.position.set(0, mid.y + er * 0.2, animal.d.hd * 1.05);
  g.add(bridge);
  return g;
}

function buildNeck(it, d) {
  const g = new THREE.Group();
  const A = toon(it.c), B = toon(it.c2 || '#FFFFFF');
  const R = d.neckR || Math.min(d.bw, d.hw) * 0.74;
  const zr = d.neckZr || Math.min(d.bd, d.hd) * 0.74 / R;
  const band = (r, mat) => {
    const t = torus(R, r, mat); t.rotation.x = Math.PI / 2; t.scale.set(1, zr, 1.15); return t;
  };
  const fz = R * zr * 1.04;
  switch (it.id) {
    case 'neck_scarf': {
      g.add(band(0.085, A));
      const tail = ell(0.075, 0.17, 0.05, A); tail.position.set(R * 0.5, -0.15, fz * 0.92); tail.rotation.z = 0.2; g.add(tail);
      g.add(at(ell(0.078, 0.035, 0.052, B), R * 0.53, -0.29, fz * 0.92));
      break;
    }
    case 'neck_bandana': {
      g.add(band(0.045, A));
      const tri = new THREE.Mesh(new THREE.ConeGeometry(0.2, 0.24, 3), A); tri.castShadow = true;
      tri.scale.z = 0.3; tri.rotation.set(Math.PI + 0.25, Math.PI / 6 * 0, 0); tri.rotation.y = Math.PI;
      tri.position.set(0, -0.12, fz * 0.98);
      g.add(tri);
      g.add(at(ell(0.03, 0.03, 0.02, B), 0, -0.1, fz * 1.08));
      break;
    }
    case 'neck_bowtie': {
      g.add(band(0.03, A));
      for (const s of [1, -1]) { const l = ell(0.095, 0.068, 0.05, A); l.position.set(s * 0.09, -0.03, fz * 1.02); l.rotation.z = s * 0.2; g.add(l); }
      g.add(at(ell(0.04, 0.045, 0.05, B), 0, -0.03, fz * 1.04));
      break;
    }
    case 'neck_bell': {
      g.add(band(0.032, A));
      g.add(at(ell(0.06, 0.06, 0.06, B), 0, -0.075, fz * 1.03));
      g.add(at(ell(0.012, 0.03, 0.02, flat('#7A5200'), true), 0, -0.1, fz * 1.03 + 0.05));
      break;
    }
    default: break;
  }
  return g;
}

function buildOutfit(it, d) {
  const g = new THREE.Group();
  const { bw, bh, bd } = d;
  const band = (th0, thL, mat, k = 1.055, ph0 = 0, phL = Math.PI * 2) => {
    const m = new THREE.Mesh(new THREE.SphereGeometry(1, 40, 14, ph0, phL, th0 * Math.PI, thL * Math.PI), mat);
    m.scale.set(bw * k, bh * k, bd * k); m.position.y = bh; m.castShadow = true;
    return m;
  };
  const side = { side: THREE.DoubleSide };
  if (it.pat === 'stripes' || it.pat === 'sailor') {
    const tex = clothTex(it.c, it.c2, it.pat);
    tex.wrapS = THREE.RepeatWrapping; tex.repeat.set(2, 1);
    g.add(band(0.2, 0.55, toon('#FFFFFF', { map: tex, ...side })));
    if (it.pat === 'sailor') {
      g.add(band(0.17, 0.12, toon(it.c2, side), 1.085));
      g.add(at(ell(0.06, 0.07, 0.04, toon('#E63946')), 0, bh * 1.45, bd * 0.86));
    }
  } else if (it.pat === 'buttons') {
    g.add(band(0.18, 0.62, toon(it.c, side)));
    const mB = toon(it.c2);
    for (const v of [0.34, 0.46, 0.58]) {
      const th = v * Math.PI;
      g.add(at(ell(0.035, 0.035, 0.025, mB), 0, bh + Math.cos(th) * bh * 1.06, Math.sin(th) * bd * 1.06));
    }
  } else if (it.pat === 'overalls') {
    const A = toon(it.c, side), mB = toon(it.c2);
    g.add(band(0.46, 0.4, A));
    g.add(band(0.26, 0.22, A, 1.06, Math.PI / 2 - 0.55, 1.1));
    for (const s of [1, -1]) {
      g.add(band(0.06, 0.24, A, 1.065, Math.PI / 2 + s * 0.42 - 0.09, 0.18));
      const th = 0.29 * Math.PI, ph = Math.PI / 2 + s * 0.42;
      g.add(at(ell(0.035, 0.035, 0.025, mB),
        -Math.cos(ph) * Math.sin(th) * bw * 1.08, bh + Math.cos(th) * bh * 1.08, Math.sin(ph) * Math.sin(th) * bd * 1.08));
    }
  }
  return g;
}
