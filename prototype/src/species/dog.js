const COATS = {
  red: { main: '#E09A55', dark: null, cream: '#FFF1DB', dot: '#FFF6E6', paw: '#FFF1DB', ear: '#E09A55' },
  sesame: { main: '#CC8C56', dark: '#8C5A3A', cream: '#FBEDD6', dot: '#FFF2DC', paw: '#FBEDD6', ear: '#B27646' },
  black: { main: '#403B3C', dark: null, cream: '#F1E3CA', dot: '#D0955B', paw: '#C78C55', ear: '#403B3C' },
};
const coatOf = (c) => COATS[c] || COATS.red;

export default {
  tune: { S: 1, body: [0.97, 0.98, 0.97], head: [1.05, 0.98, 1.0], eye: [0.5, -0.03], eyeSize: 0.98, eyeZ: 0.0, portraitY: 0.1 },

  palette(coat) {
    const c = coatOf(coat);
    return { main: c.main, belly: c.cream, inner: '#F4B1AE', nose: '#1C1517', paw: c.paw };
  },

  skin(k) {
    const c = coatOf(k.coat);
    if (!c.dark) return {};
    const mk = (fadeTo, top) => k.canvasTex(8, 128, (g, W, H) => {
      g.fillStyle = c.main; g.fillRect(0, 0, W, H);
      const gr = g.createLinearGradient(0, 0, 0, H);
      gr.addColorStop(0, c.dark); gr.addColorStop(top, c.dark + 'DD'); gr.addColorStop(fadeTo, c.dark + '00');
      g.fillStyle = gr; g.fillRect(0, 0, W, H);
    });
    return {
      torso: k.toon('#FFFFFF', { map: mk(0.7, 0.12) }),
      skull: k.toon('#FFFFFF', { map: mk(0.55, 0.1) }),
    };
  },

  build(k) {
    const { THREE, ell, at, toon, d, mat, body, head, stage } = k;
    const { bw, bh, bd, hw, hh, hd, L, E, sn } = d;
    const c = coatOf(k.coat);
    const baby = stage === 'baby';
    const cream = mat.belly;

    body.add(at(ell(bw * 0.76, bh * 0.88, bd * 0.56, cream), 0, bh * 1.02, bd * 0.46));

    k.stdArms(mat.main, mat.paw);
    k.stdFeet(mat.paw, 0.21);

    k.tail.position.set(bw * 0.1, bh * 1.0, -bd * 0.84);
    k.tailBase = [-0.12, 0, 0.5];
    const sc = L * 1.3;
    const P = [[0, 0, 0], [0, 0.06, -0.1], [0, 0.17, -0.18], [0, 0.3, -0.17], [0, 0.38, -0.06], [0, 0.36, 0.07], [0, 0.26, 0.12]]
      .map((p) => new THREE.Vector3(p[0] * sc, p[1] * sc, p[2] * sc));
    const R = 0.155 * L;
    k.tail.add(k.tube(P, R, mat.main, 32, 14));
    k.tail.add(at(ell(R, R, R, mat.main), P[0].x, P[0].y, P[0].z));
    const ctr = new THREE.Vector3(0, 0.23 * sc, -0.03 * sc);
    const Q = P.slice(1).map((p) => { const v = ctr.clone().sub(p).setX(0).normalize(); return p.clone().addScaledVector(v, R * 0.55); });
    k.tail.add(k.tube(Q, R * 0.66, cream, 28, 12));
    k.tail.add(at(ell(R * 1.02, R * 1.02, R * 1.02, cream), P[6].x, P[6].y, P[6].z));

    const prof = [[1, 0], [0.97, 0.18], [0.85, 0.4], [0.66, 0.62], [0.44, 0.8], [0.25, 0.92], [0.12, 0.98], [0.0, 1.0]]
      .map(([x, y]) => new THREE.Vector2(x, y));
    const EAR = new THREE.LatheGeometry(prof, 22);
    const earMesh = (r, h, rz, m) => { const e = new THREE.Mesh(EAR, m); e.scale.set(r, h, rz); e.castShadow = true; return e; };
    const mEar = c.dark ? toon(c.ear) : mat.main;
    const er = (baby ? 0.235 : 0.2) * E, eh = (baby ? 0.32 : 0.36) * E, ez = 0.115 * E;
    for (const s of [1, -1]) {
      const p = k.mkEar(s, hw * (baby ? 0.62 : 0.55), hh * (baby ? 0.64 : 0.7), -hd * 0.06, baby ? 0.62 : 0.2);
      const sub = new THREE.Group();
      sub.rotation.x = baby ? 0.42 : 0.14;
      sub.position.y = -0.04;
      p.add(sub);
      sub.add(earMesh(er, eh, ez, mEar));
      sub.add(at(earMesh(er * 0.6, eh * 0.7, ez * 0.62, mat.inner), 0, 0.02, ez * 0.55));
    }

    head.add(at(ell(hw * 0.62, hh * 0.36, hd * 0.62, cream), 0, -hh * 0.55, hd * 0.34));
    for (const s of [1, -1]) {
      head.add(at(ell(hw * 0.27, hh * 0.25, hd * 0.27, cream), s * hw * 0.46, -hh * 0.4, hd * 0.6));
    }
    const mz = hd * 0.31 * sn, myC = -hh * 0.36, mzC = hd * 0.8;
    head.add(at(ell(hw * 0.3, hh * 0.22, mz, cream), 0, myC, mzC));
    const noseY = myC + hh * 0.08, noseZ = mzC + mz * 0.88;
    head.add(at(ell(0.058, 0.04, 0.04, mat.nose), 0, noseY, noseZ));
    const shine = ell(0.016, 0.01, 0.01, toon('#FFFFFF')); shine.castShadow = false;
    head.add(at(shine, -0.02, noseY + 0.022, noseZ + 0.03));
    head.add(at(ell(0.007, 0.022, 0.008, mat.nose), 0, noseY - 0.04, noseZ - 0.005));
    k.mouthPos.set(0, myC - hh * 0.07, mzC + mz * 0.8);

    const mDot = toon(c.dot);
    for (const s of [1, -1]) {
      const yaw = s * 0.52, pitch = 0.4;
      const dot = ell(0.043, 0.032, 0.02, mDot);
      dot.castShadow = false;
      dot.position.copy(k.surf(yaw, pitch, 1.0));
      dot.rotation.set(-pitch, yaw * 0.95, 0, 'YXZ');
      head.add(dot);
    }
    if (k.coat === 'black') {
      const mTan = toon(c.dot);
      for (const s of [1, -1]) head.add(at(ell(hw * 0.2, hh * 0.15, hd * 0.2, mTan), s * hw * 0.8, -hh * 0.3, hd * 0.36));
    }
  },
};
