const TAU = Math.PI * 2;
const EYE = [0.5, 0.06];

const COATS = {
  scarlet: {
    head: '#E5483E', body: '#E5483E', belly: '#EE6B52', cov: '#E5483E', mid: '#F8C94A', prim: '#3F80DA', primTip: '#2A56AE',
    tail: '#E5483E', tailTip: '#3F80DA', crest: '#E5483E', crestTip: '#F38C46', beak: '#F5EBD6', beak2: '#34303A', face: '#FFF6EE',
  },
  green: {
    head: '#5BC05E', body: '#5BC05E', belly: '#BDE35C', cov: '#3FA755', mid: '#74CF69', prim: '#5BC05E', primTip: '#3F82DA',
    tail: '#49B158', tailTip: '#CDEA62', crest: '#5BC05E', crestTip: '#BDE35C', beak: '#5E5B69', beak2: '#34303A', forehead: '#F26B4B',
  },
  blue: {
    head: '#3F82D8', body: '#3F82D8', belly: '#FBC030', cov: '#3F82D8', mid: '#5DA5EA', prim: '#3F82D8', primTip: '#2B58AF',
    tail: '#3F82D8', tailTip: '#2FA2CC', crest: '#3F82D8', crestTip: '#33AFCF', beak: '#F5EBD6', beak2: '#34303A', face: '#FFF6EE',
    forehead: '#6BC95C', gold: '#FBC030',
  },
};
const coatOf = (coat) => COATS[coat] || COATS.scarlet;

const U = (psi, W) => ((Math.PI / 2 + psi) / TAU) * W;
const V = (p, H) => (0.5 - p / Math.PI) * H;
function blob(g, W, H, psi, p, rpsi, rp, col) {
  g.fillStyle = col; g.beginPath();
  g.ellipse(U(psi, W), V(p, H), (rpsi * W) / TAU, (rp * H) / Math.PI, 0, 0, TAU); g.fill();
}
function scallops(g, W, H) {
  g.strokeStyle = 'rgba(80,10,10,0.10)'; g.lineWidth = 3; g.lineCap = 'round';
  const s = 28;
  for (let row = 0, y = 18; y < H - 6; row++, y += s * 0.62) {
    for (let x = (row % 2) * s * 0.5; x < W + s; x += s) {
      g.beginPath(); g.arc(x, y, s * 0.42, 0.15 * Math.PI, 0.85 * Math.PI); g.stroke();
    }
  }
}

let FEATHER = null;
function featherGeos(THREE) {
  if (FEATHER) return FEATHER;
  const shape = (t) => Math.pow(Math.sin(Math.PI * Math.pow(t, 0.6)), 0.55);
  const prof = (t0) => {
    const pts = [];
    for (let i = 0; i <= 14; i++) {
      const t = 1 - (1 - t0) * (i / 14);
      pts.push(new THREE.Vector2(Math.max(0.0005, shape(t)), -t));
    }
    return pts;
  };
  FEATHER = {
    body: new THREE.LatheGeometry(prof(0), 18),
    band: new THREE.LatheGeometry(prof(0.6), 18),
  };
  return FEATHER;
}

function beakGeo(THREE, pts, r0x, r0y, nu = 26, nv = 16) {
  const curve = new THREE.CatmullRomCurve3(pts.map(([y, z]) => new THREE.Vector3(0, y, z)));
  const pos = [], idx = [];
  const prof = (u) => (1 - 0.5 * u) * Math.sqrt(1 - Math.pow(u, 4.5));
  for (let i = 0; i <= nu; i++) {
    const u = i / nu, c = curve.getPointAt(u), t = curve.getTangentAt(u), r = prof(u);
    const nY = -t.z, nZ = t.y;
    for (let j = 0; j < nv; j++) {
      const a = (j / nv) * TAU, cx = Math.cos(a) * r0x * r, cy = Math.sin(a) * r0y * r;
      pos.push(cx, c.y + cy * nY, c.z + cy * nZ);
    }
  }
  for (let i = 0; i < nu; i++) for (let j = 0; j < nv; j++) {
    const a = i * nv + j, b = i * nv + ((j + 1) % nv), c = (i + 1) * nv + j, d = (i + 1) * nv + ((j + 1) % nv);
    idx.push(a, b, c, b, d, c);
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setIndex(idx);
  g.computeVertexNormals();
  const n = g.attributes.normal, mid = Math.floor(nu * 0.5) * nv;
  if (n.getX(mid) < 0) {
    const fl = [];
    for (let i = 0; i < idx.length; i += 3) fl.push(idx[i], idx[i + 2], idx[i + 1]);
    g.setIndex(fl); g.computeVertexNormals();
  }
  return g;
}

export default {
  tune: { S: 1, body: [0.96, 1.02, 0.94], head: [1, 0.97, 0.98], eye: EYE, eyeSize: 1.1, neck: 1.62, armRest: 0.4, portraitY: 0.12 },

  palette(coat) {
    const c = coatOf(coat);
    return { main: c.body, head: c.head, belly: c.belly, inner: c.mid, nose: c.beak, paw: '#A19CAE', coat: c };
  },

  skin(k) {
    const { toon, canvasTex } = k;
    const c = coatOf(k.coat);
    const gold = k.coat === 'blue';
    const torso = canvasTex(512, 256, (g, W, H) => {
      g.fillStyle = c.body; g.fillRect(0, 0, W, H);
      if (gold) {
        blob(g, W, H, 0, -0.15, 1.3, 1.55, c.gold);
      } else {
        const gr = g.createRadialGradient(U(0, W), V(-0.1, H), 4, U(0, W), V(-0.1, H), W * 0.17);
        gr.addColorStop(0, c.belly); gr.addColorStop(0.65, c.belly); gr.addColorStop(1, c.body);
        g.fillStyle = gr; g.fillRect(0, 0, W, H);
      }
      scallops(g, W, H);
    });
    const skull = canvasTex(512, 256, (g, W, H) => {
      g.fillStyle = c.head; g.fillRect(0, 0, W, H);
      if (gold) { g.fillStyle = c.gold; g.fillRect(U(-1.7, W), V(-0.42, H), (3.4 * W) / TAU, H); }
      if (c.forehead) blob(g, W, H, 0, 0.62, 0.7, 0.3, c.forehead);
      if (c.face) {
        for (const s of [1, -1]) blob(g, W, H, s * (EYE[0] + 0.02), 0.0, 0.41, 0.42, c.face);
        g.strokeStyle = 'rgba(190,140,120,0.5)'; g.lineWidth = 2; g.lineCap = 'round';
        for (const s of [1, -1]) for (const dy of [-0.2, -0.1, 0.0]) {
          g.beginPath();
          g.moveTo(U(s * 0.7, W), V(dy - 0.12, H)); g.lineTo(U(s * 0.9, W), V(dy - 0.08, H)); g.stroke();
        }
      }
      if (gold) {
        g.strokeStyle = '#2A2A36'; g.lineWidth = 5; g.lineCap = 'round';
        g.beginPath(); g.moveTo(U(-0.62, W), V(-0.74, H)); g.lineTo(U(0.62, W), V(-0.74, H)); g.stroke();
      }
    });
    return { torso: toon('#FFFFFF', { map: torso }), skull: toon('#FFFFFF', { map: skull }) };
  },

  build(k) {
    const { THREE, ell, at, toon, d, mat, body, head, tail, stage } = k;
    const { bw, bh, bd, hw, hh, hd, L, sn } = d;
    const c = coatOf(k.coat);
    const G = featherGeos(THREE);
    const growth = stage === 'baby' ? 0.7 : stage === 'young' ? 0.88 : 1;
    const tailGrow = stage === 'baby' ? 0.5 : stage === 'young' ? 0.8 : 1;

    const feather = (sx, len, sz, colA, colB) => {
      const g = new THREE.Group();
      const m = new THREE.Mesh(G.body, colA); m.scale.set(sx, len, sz); m.castShadow = true; g.add(m);
      if (colB) {
        const b = new THREE.Mesh(G.band, colB); b.scale.set(sx + 0.012, len * 1.002, sz + 0.012); b.castShadow = true; g.add(b);
      }
      return g;
    };
    const M = {
      cov: toon(c.cov), mid: toon(c.mid), prim: toon(c.prim), primTip: toon(c.primTip),
      tail: toon(c.tail), tailTip: toon(c.tailTip), crest: toon(c.crest), crestTip: toon(c.crestTip),
      beak: mat.nose, beak2: toon(c.beak2),
    };

    const wing = (s) => {
      const w = new THREE.Group();
      w.position.x = s * 0.07; w.rotation.y = -s * 0.42; w.scale.setScalar(growth * 1.12);
      const prim = [[0.6, 0.22, -0.09], [0.56, 0.09, -0.01], [0.48, -0.04, 0.075]];
      for (const [len, rx, z] of prim) {
        const f = feather(0.065, len, 0.105, M.prim, M.primTip);
        f.position.set(0, -0.05, z); f.rotation.x = rx; w.add(f);
      }
      for (const [len, rx, z] of [[0.42, 0.14, -0.055], [0.36, 0.0, 0.05]]) {
        const f = feather(0.07, len, 0.115, M.mid);
        f.position.set(s * 0.018, -0.03, z); f.rotation.x = rx; w.add(f);
      }
      const f = feather(0.078, 0.32, 0.14, M.cov);
      f.position.set(s * 0.036, 0.05, 0); w.add(f);
      return w;
    };
    k.armR.add(wing(1));
    k.armL.add(wing(-1));

    tail.position.set(0, bh * 0.55, -bd * 0.6);
    const tf = [[1.0, 0, 0.85, 0], [0.9, 0.6, 0.62, 0.1], [0.9, -0.6, 0.62, -0.1]];
    for (const [len, sp, rx, px] of tf) {
      const f = feather(0.23, 0.8 * len * tailGrow, 0.06, M.tail, M.tailTip);
      f.rotation.set(rx, 0, sp);
      f.position.set(px, -0.02, 0);
      tail.add(f);
    }

    const mFoot = mat.paw;
    for (const p of [k.legR, k.legL]) {
      const y = k.footY;
      p.add(at(ell(0.1 * L, 0.075, 0.1 * L, mFoot), 0, y + 0.075, 0.03));
      for (const s of [1, -1]) {
        const toe = ell(0.045 * L, 0.044, 0.125 * L, mFoot);
        toe.position.set(s * 0.06 * L, y + 0.046, 0.15 * L); toe.rotation.y = s * 0.3; p.add(toe);
      }
      p.add(at(ell(0.042 * L, 0.04, 0.085 * L, mFoot), 0, y + 0.042, -0.09 * L));
    }

    const crest = new THREE.Group();
    crest.position.set(0, hh * 0.8, -hd * 0.2);
    head.add(crest);
    for (const [len, sp] of [[0.36, 0], [0.29, 0.5], [0.29, -0.5]]) {
      const pv = new THREE.Group(); pv.rotation.z = sp;
      const f = feather(0.075, len * (0.8 + 0.2 * growth), 0.055, M.crest, M.crestTip);
      f.rotation.x = Math.PI; pv.add(f); crest.add(pv);
    }
    crest.rotation.x = -0.35;

    const B = sn;
    const bp = [[0.035, 0.36], [0.03, 0.47], [0.0, 0.57], [-0.065, 0.63], [-0.13, 0.625], [-0.185, 0.57]]
      .map(([y, z]) => [y * B, (z - 0.36) * B + 0.36]);
    const upper = new THREE.Mesh(beakGeo(THREE, bp, 0.215 * B, 0.185 * B), M.beak);
    upper.castShadow = true;
    head.add(upper);
    const jaw = new THREE.Group();
    jaw.position.set(0, -0.12 * B, 0.44);
    const lower = at(ell(0.12 * B, 0.075 * B, 0.135 * B, M.beak2), 0, -0.045 * B, 0.115 * B);
    jaw.add(lower);
    const inside = at(ell(0.09 * B, 0.03 * B, 0.1 * B, new THREE.MeshBasicMaterial({ color: '#7A2233' })), 0, 0.012 * B, 0.1 * B);
    inside.castShadow = false;
    jaw.add(inside);
    head.add(jaw);

    k.mouthPos = null;
    k.hatLift = 0.03;
    k.neckLift = 0.02;

    k.a.pj = { jaw, crest, inside, J: 0 };
  },

  sleeve(a, m) { return a.k.ell(0.1, a.armLen * 0.78, 0.15, m); },

  animate(a, dt, P) {
    const o = a.pj;
    if (!o) return;
    const t = a.t, at = a.at;
    let open = 0;
    switch (a.expr) {
      case 'happy': open = 0.1 + 0.2 * (0.5 + 0.5 * Math.sin(t * 13)); break;
      case 'eat': open = 0.08 + 0.3 * (0.5 + 0.5 * Math.sin(at * 9.5)); break;
      case 'laugh': open = 0.1 + 0.28 * Math.abs(Math.sin(at * 10.5)); break;
      case 'wow': open = 0.34; break;
      case 'shock': open = 0.42; break;
      case 'yawn': open = 0.5; break;
      default: break;
    }
    o.J += (open - o.J) * (1 - Math.exp(-dt * 20));
    o.jaw.rotation.x = o.J;
    o.inside.visible = o.J > 0.06;
    o.crest.visible = a.hatGroup.children.length === 0;
    o.crest.rotation.x = -0.35 + Math.max(-0.5, P.ear) * 0.45;
  },
};
