const COATS = {
  red: {
    main: '#D8682A', head: '#DE7231', belly: '#FFF0DA', cheek: '#EA8F52', thigh: '#C65A22', paw: '#B9511F',
    tailA: '#CE5F25', tailB: '#EE8E47', tailTip: '#F9BE86', tuft: '#7A3A20', inner: '#F6B6B0', nose: '#B8605E',
  },
  grey: {
    main: '#8B98AE', head: '#97A2B6', belly: '#FBF9F4', cheek: '#B3A7A9', thigh: '#B89A82', paw: '#7A879E',
    tailA: '#8794AA', tailB: '#BAC3D2', tailTip: '#DCE1EB', tuft: '#6F7C94', inner: '#F2B7C0', nose: '#B3606B',
  },
};

export default {
  tune: { S: 0.93, body: [0.96, 0.98, 0.96], head: [1.02, 1, 1], eye: [0.46, -0.04], eyeZ: 0.01, eyeSize: 1.06, portraitY: 0.1 },

  palette(coat) { return { ...(COATS[coat] || COATS.red) }; },

  build(k) {
    const { ell, cone, at, toon, d, mat, body, head, pal, THREE } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;
    const red = k.coat !== 'grey';
    const M = (c) => toon(c);

    body.add(at(ell(bw * 0.7, bh * 0.78, bd * 0.62, mat.belly), 0, bh * 0.9, bd * 0.44));
    const mThigh = M(pal.thigh);
    for (const s of [1, -1]) body.add(at(ell(bw * 0.34, bh * 0.38, bd * 0.46, mThigh), s * bw * 0.74, bh * 0.5, -bd * 0.3));

    k.stdArms(mat.main, mat.paw);
    k.stdFeet(mat.paw, 0.28);

    const sc = (d.neckY + d.headCY + hh) / 1.79;
    const base = new THREE.Vector3(0, bh * 0.56, -bd * 0.8);
    k.tail.position.copy(base);
    k.tailBase = [0, 0, 0.26];
    const rel = [[0, 0], [0.25, -0.28], [0.62, -0.53], [1.0, -0.6], [1.38, -0.47], [1.7, -0.25], [1.86, 0.0]]
      .map(([y, z]) => new THREE.Vector3(0, y * sc, z * sc));
    const curve = new THREE.CatmullRomCurve3(rel, false, 'centripetal');
    const prof = [[0, 0.18], [0.2, 0.27], [0.45, 0.37], [0.65, 0.41], [0.85, 0.35], [1, 0.24]];
    const radius = (t) => {
      for (let i = 1; i < prof.length; i++) if (t <= prof[i][0]) {
        const u = (t - prof[i - 1][0]) / (prof[i][0] - prof[i - 1][0]);
        return (prof[i - 1][1] + (prof[i][1] - prof[i - 1][1]) * u) * sc;
      }
      return prof[prof.length - 1][1] * sc;
    };
    const T1 = 0.4, T2 = 0.72;
    const pA = curve.getPointAt(T1), pB = curve.getPointAt(T2);
    const seg1 = k.tail, seg2 = new THREE.Group(), seg3 = new THREE.Group();
    seg2.position.copy(pA); seg3.position.copy(pB).sub(pA);
    seg1.add(seg2); seg2.add(seg3);
    k.tailSeg = [seg2, seg3];

    const cA = new THREE.Color(pal.tailA), cB = new THREE.Color(pal.tailB), cT = new THREE.Color(pal.tailTip);
    const ramp = [];
    for (let i = 0; i < 6; i++) ramp.push(toon(cA.clone().lerp(cB, Math.pow(i / 5, 1.6) * 0.8)));
    const mFringe = M(pal.tailB), mTip = M(pal.tailTip);
    const put = (t, m, p, rx, ry, rz, ang) => {
      const e = ell(rx, ry, rz, m, true);
      const g = t < T1 ? seg1 : t < T2 ? seg2 : seg3;
      const o = t < T1 ? null : t < T2 ? pA : pB;
      e.position.copy(p); if (o) e.position.sub(o);
      e.rotation.x = ang;
      g.add(e);
    };
    const N = 8;
    for (let i = 0; i < N; i++) {
      const t = i / (N - 1), p = curve.getPointAt(t), tg = curve.getTangentAt(t);
      const r = radius(t), ang = Math.atan2(tg.z, tg.y);
      const rm = ramp[Math.min(5, Math.floor(t * 5.99))];
      put(t, rm, p, r * (0.95 + 0.45 * Math.max(0, t - 0.4)), r * 2.0, r * 1.02, ang);
      const ny = -tg.z, nz = tg.y;
      for (const s of [1, -1]) {
        const q = p.clone(); q.y += ny * s * r * 0.56; q.z += nz * s * r * 0.56;
        put(t, t > 0.88 ? mTip : (s < 0 ? rm : ramp[Math.min(5, Math.floor(t * 5.99) + 1)]), q, r * 0.78, r * 1.1, r * 0.7, ang);
      }
    }
    put(1, mTip, curve.getPointAt(1).clone().add(new THREE.Vector3(0, 0.02 * sc, 0.1 * sc)), radius(1) * 0.78, radius(1) * 0.7, radius(1) * 0.78, 0);
    d.neckZr = d.neckZr || 0.74;

    const mIn = mat.inner, mTuft = M(pal.tuft);
    for (const s of [1, -1]) {
      if (red) {
        const p = k.mkEar(s, hw * 0.55, hh * 0.76, -hd * 0.1, 0.16);
        p.add(cone(0.2 * E, 0.36 * E, 0.085, mat.head));
        p.add(at(cone(0.12 * E, 0.25 * E, 0.045, mIn), 0, 0.02, 0.05));
        const tf = cone(0.1 * E, 0.36 * E, 0.055, mTuft);
        tf.position.set(0, 0.27 * E, 0); tf.rotation.z = -s * 0.16;
        p.add(tf);
        const tf2 = cone(0.06 * E, 0.22 * E, 0.04, mTuft);
        tf2.position.set(s * 0.065, 0.25 * E, 0.01); tf2.rotation.z = -s * 0.55;
        p.add(tf2);
      } else {
        const p = k.mkEar(s, hw * 0.62, hh * 0.72, -hd * 0.08, 0.3);
        p.add(at(ell(0.19 * E, 0.2 * E, 0.085, mat.head), 0, 0.15 * E, 0));
        p.add(at(ell(0.115 * E, 0.13 * E, 0.045, mIn), 0, 0.14 * E, 0.05));
        p.add(at(ell(0.04 * E, 0.07 * E, 0.035, mTuft), s * 0.01, 0.34 * E, 0));
      }
    }

    const mCheek = M(pal.cheek);
    for (const s of [1, -1]) head.add(at(ell(hw * 0.38, hh * 0.32, hd * 0.44, mCheek), s * hw * 0.68, -hh * 0.27, hd * 0.1));
    const my = -hh * 0.3, mz = hd * 0.8, mry = hh * 0.2, mrz = hd * 0.26;
    head.add(at(ell(hw * 0.27, mry, mrz, mat.belly), 0, my, mz));
    head.add(at(ell(0.04, 0.03, 0.034, mat.nose), 0, -hh * 0.2, hd * 1.03));
    const mouthY = -hh * 0.37, mouthZ = hd * 1.04;
    k.mouthPos.set(0, mouthY, mouthZ);
    const tw = toon('#FFFFFF');
    for (const s of [1, -1]) head.add(at(ell(0.029, 0.04, 0.02, tw), s * 0.03, mouthY - 0.058, mouthZ - 0.015));
  },

  animate(a, dt, P) {
    const t = a.t, s = a.k.tailSeg;
    if (!s) return;
    const fl = Math.max(0, Math.sin(t * 0.9)) ** 12;
    s[0].rotation.set(Math.sin(t * 1.1 + 1) * 0.035, 0, Math.sin(t * 1.7) * 0.05 + P.tail * 0.2);
    s[1].rotation.set(Math.sin(t * 1.3 - 0.5) * 0.07 + fl * 0.14, 0, Math.sin(t * 1.7 - 0.9) * 0.1 + P.tail * 0.35 + fl * 0.12);
  },
};
