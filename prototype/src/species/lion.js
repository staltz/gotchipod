const rng = (seed) => () => { seed = (seed + 0x6D2B79F5) | 0; let t = Math.imul(seed ^ (seed >>> 15), 1 | seed); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };

export default {
  tune: (stage) => ({
    S: stage === 'adult' ? 0.9 : stage === 'young' ? 0.96 : 1,
    body: [1, 0.98, 1], head: stage === 'adult' ? [0.9, 0.9, 0.92] : stage === 'young' ? [0.96, 0.96, 0.97] : [1, 1, 1],
    eye: [0.5, 0.0], eyeZ: 0.0, neck: 1.7, portraitY: 0.12,
  }),

  palette(coat, stage) {
    return {
      main: '#EDB75E', belly: '#FFF0CE', inner: '#9B5F3E', nose: '#A8584F', paw: '#F2C573',
      mane1: '#BE6A24',
      mane2: '#E8993A',
      tuft: '#5B341C',
      spot: '#D9A04C',
      cub: '#E39A38',
    };
  },

  build(k) {
    const { THREE, ell, at, toon, d, mat, body, head, pal, stage } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;
    const R = rng(7);
    const s = hw / 0.56;
    const adult = stage === 'adult', young = stage === 'young', baby = stage === 'baby';
    const mOut = toon(pal.mane1), mIn = toon(pal.mane2), mCub = toon(pal.cub), mTuft = toon(pal.tuft);

    body.add(at(ell(bw * 0.72, bh * 0.78, bd * 0.62, mat.belly), 0, bh * 0.9, bd * 0.44));
    k.stdArms();
    k.stdFeet(mat.paw, 0.22);

    k.tail.position.set(0, bh * 0.42, -bd * 0.82);
    const tp = [[0, 0, 0], [0.08, -0.015, -0.09], [0.24, -0.005, -0.15], [0.42, 0.07, -0.13], [0.55, 0.2, -0.08], [0.58, 0.36, -0.03], [0.52, 0.5, 0.0], [0.48, 0.6, 0.0]]
      .map((p) => new THREE.Vector3(p[0] * L * 1.05, p[1] * L * 1.05, p[2] * L * 1.05));
    const tr = 0.04 * L + 0.006;
    const tube = k.tube(tp, tr, mat.main, 28, 8);
    k.tail.add(tube);
    const end = tp[tp.length - 1];
    const tt = new THREE.Group(); tt.position.copy(end).add(new THREE.Vector3(-0.01, 0.02 * L, 0.0)); tt.rotation.z = 0.2; tt.rotation.x = 0.05;
    tt.add(at(ell(0.09 * L, 0.15 * L, 0.085 * L, mTuft, true), 0, 0.06 * L, 0));
    tt.add(at(ell(0.06 * L, 0.08 * L, 0.06 * L, mTuft, true), 0.012, 0.175 * L, 0));
    tt.add(at(ell(0.04 * L, 0.06 * L, 0.04 * L, mTuft, true), -0.04 * L, 0.06 * L, 0.02));
    k.tail.add(tt);

    const eS = adult ? 1.12 : 1.0;
    for (const sd of [1, -1]) {
      const p = k.mkEar(sd, hw * 0.64, hh * 0.8, hd * (adult || young ? 0.14 : 0.02), 0.2);
      p.add(at(ell(0.14 * E * eS, 0.13 * E * eS, 0.075 * eS, mat.main, true), 0, 0.1 * E, 0));
      p.add(at(ell(0.085 * E * eS, 0.08 * E * eS, 0.05 * eS, mat.inner, true), 0, 0.095 * E, 0.04 * eS));
    }

    const mCream = mat.belly;
    for (const sd of [1, -1]) head.add(at(ell(hw * 0.17, hh * 0.135, hd * 0.15, mCream), sd * hw * 0.125, -hh * 0.3, hd * 0.86));
    head.add(at(ell(hw * 0.14, hh * 0.1, hd * 0.14, mCream), 0, -hh * 0.55, hd * 0.8));
    head.add(at(ell(hw * 0.11, hh * 0.17, hd * 0.12, mCream), 0, -hh * 0.15, hd * 0.9));
    const tri = new THREE.Shape();
    const tw = 0.062, th = 0.05;
    tri.moveTo(-tw, th * 0.5); tri.quadraticCurveTo(-tw, th * 0.9, -tw * 0.55, th * 0.9);
    tri.lineTo(tw * 0.55, th * 0.9); tri.quadraticCurveTo(tw, th * 0.9, tw, th * 0.5);
    tri.quadraticCurveTo(tw * 0.9, 0.0, 0, -th); tri.quadraticCurveTo(-tw * 0.9, 0.0, -tw, th * 0.5);
    const ng = new THREE.ExtrudeGeometry(tri, { depth: 0.025, bevelEnabled: true, bevelSize: 0.012, bevelThickness: 0.014, bevelSegments: 3, curveSegments: 6 });
    const nose = new THREE.Mesh(ng, mat.nose); nose.castShadow = true;
    nose.position.set(0, -hh * 0.185, hd * 1.0); nose.rotation.x = -0.15;
    head.add(nose);
    k.mouthPos.set(0, -hh * 0.4, hd * 1.015);

    const TEAR = (() => {
      const pts = [];
      for (let i = 0; i <= 12; i++) { const a = -Math.PI / 2 + (i / 12) * (Math.PI / 2); pts.push(new THREE.Vector2(Math.max(0.001, Math.cos(a)), Math.sin(a))); }
      for (let i = 1; i <= 12; i++) { const a = (i / 12) * (Math.PI / 2); pts.push(new THREE.Vector2(Math.max(0.001, Math.cos(a) * (1 - 0.18 * Math.sin(a))), Math.sin(a) * 1.4)); }
      return new THREE.LatheGeometry(pts, 24);
    })();
    const tuft = (m, g, x, y, z, dir, w, l, dz) => {
      const e = new THREE.Mesh(TEAR, m); e.castShadow = true;
      e.scale.set(w, l, dz);
      e.position.set(x, y, z);
      e.rotation.z = -dir;
      e.rotation.x = (R() - 0.5) * 0.3;
      g.add(e);
      return e;
    };
    const mane = new THREE.Group(); head.add(mane);
    const halo = (m, n, cy, tx, ty, w, l, dz, z, o = {}) => {
      const { off = 0, jit = 0.12, rj = 0.04, noBot = false, zb = 0 } = o;
      const rv = [];
      for (let i = 0; i < n; i++) rv.push([R(), R(), R(), R()]);
      for (let i = 0; i < n; i++) {
        const mi = (((n - i - 2 * off) % n) + n) % n;
        const r = rv[Math.min(i, mi)];
        const th = (i + off) / n * Math.PI * 2;
        const sn = Math.sin(th), c = Math.cos(th);
        if (noBot && c < -0.85) continue;
        const f = (0.92 + r[1] * 0.2) * (1 + (R() - 0.5) * 0.08);
        const side = sn >= 0 ? 1 : -1;
        const dir = Math.atan2(sn * ty, c * tx) + side * (r[3] - 0.5) * jit * 2;
        const rr = 1 + (r[2] - 0.5) * rj * 2;
        const px = sn * tx * rr - Math.sin(dir) * l * f * 1.4, py = cy + c * ty * rr - Math.cos(dir) * l * f * 1.4;
        tuft(m, mane, px, py, z + hd * zb * Math.max(0, (-c - 0.2) / 0.8), dir, w * f, l * f, dz * f);
      }
    };
    if (adult) {
      const cy = -hh * 0.05, rim = 0.28 * s;
      mane.add(at(ell(hw + rim * 0.6, hh + rim * 0.6, hd * 0.5, mOut), 0, cy, -hd * 0.5));
      halo(mOut, 10, cy, hw + rim * 0.95, hh + rim * 0.95, 0.27 * s, 0.24 * s, 0.26 * s, -hd * 0.5, { off: 0.5 });
      halo(mOut, 12, cy, hw + rim * 1.05, hh + rim * 1.05, 0.23 * s, 0.22 * s, 0.2 * s, -hd * 0.1, { zb: 0.4 });
      halo(mIn, 12, cy, hw + rim * 0.58, hh + rim * 0.58, 0.18 * s, 0.16 * s, 0.17 * s, hd * 0.08, { off: 0.5, jit: 0.18, zb: 0.25 });
      k.hatLift = 0.15;
      d.neckR = bw * 0.93; d.neckZr = 0.92; k.neckLift = -0.24;
    } else if (young) {
      const cy = -hh * 0.06, rim = 0.18 * s;
      mane.add(at(ell(hw + rim * 0.6, hh + rim * 0.6, hd * 0.5, mOut), 0, cy, -hd * 0.5));
      halo(mOut, 10, cy, hw + rim * 1.0, hh + rim * 1.0, 0.19 * s, 0.17 * s, 0.2 * s, -hd * 0.1, { off: 0.5, zb: 0.5 });
      halo(mIn, 10, cy, hw + rim * 0.55, hh + rim * 0.55, 0.14 * s, 0.12 * s, 0.15 * s, hd * 0.08, { jit: 0.18, zb: 0.45 });
      k.hatLift = 0.07;
      d.neckR = bw * 0.86; d.neckZr = 0.92; k.neckLift = -0.1;
    }
    if (baby || young) {
      const t = new THREE.Group();
      t.position.copy(k.surf(0, 1.05, 1.0)); t.position.z += hd * 0.12; t.rotation.x = 0.25;
      const m = baby ? mCub : mIn;
      const q = baby ? 1 : 0.8;
      for (const [a, x, l] of [[-0.55, -0.075, 0.1], [0.0, 0, 0.14], [0.55, 0.075, 0.1]]) {
        const e = ell(0.05 * q, l * q, 0.05 * q, m, true);
        e.position.set(x * q, l * 0.55 * q, 0); e.rotation.z = a;
        t.add(e);
      }
      head.add(t);
    }

    if (baby) {
      const mS = toon(pal.spot);
      const spot = (parent, cx, cy, A, B, C, yaw, pt, r) => {
        const e = ell(r, r * 0.8, 0.012, mS, true); e.castShadow = false;
        e.position.set(A * Math.sin(yaw) * Math.cos(pt) * 1.0, cy + B * Math.sin(pt), C * Math.cos(yaw) * Math.cos(pt) * 1.0);
        e.rotation.set(-pt, yaw, 0, 'YXZ');
        parent.add(e);
      };
      for (const [yw, pt, r] of [[0.9, 0.2, 0.05], [1.25, -0.1, 0.04], [-0.95, 0.35, 0.045], [-1.3, -0.2, 0.05], [2.3, 0.25, 0.05], [-2.4, 0.1, 0.045], [3.0, 0.3, 0.05]])
        spot(body, 0, bh, bw * 0.99, bh * 0.99, bd * 0.99, yw, pt, r);
      for (const sd of [1, -1]) {
        const p = k.surf(sd * 0.95, 0.45, 1.0);
        const e = ell(0.03, 0.024, 0.01, mS, true); e.position.copy(p); e.rotation.set(-0.45, sd * 0.95, 0, 'YXZ'); head.add(e);
      }
    }
  },
};
