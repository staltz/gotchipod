const COATS = {
  cream: { main: '#E8CFA2', head: '#E2C597', muzzle: '#F7EAD0', bib: '#F6E6C6', inner: '#A9805C', paw: '#5A4234' },
  white: { main: '#FBFAF6', head: '#F3E6CF', muzzle: '#FFF6E6', bib: '#FFFFFF', inner: '#D9B6A2', paw: '#6A564A' },
  cocoa: { main: '#7D543A', head: '#70492F', muzzle: '#D2B08E', bib: '#9A6E4E', inner: '#3E2619', paw: '#2E2019' },
};

export default {
  tune(stage) {
    const neck = { baby: 2.35, young: 2.52, adult: 2.7 }[stage] || 2.4;
    return {
      S: 0.9, body: [0.98, 0.96, 1.08], head: [0.9, 1.05, 1.04],
      eye: [0.5, 0.06], eyeZ: 0, neck, armRest: 0.3, portraitY: 0.3,
    };
  },

  palette(coat) {
    const c = COATS[coat] || COATS.cream;
    return { main: c.main, head: c.head, belly: c.bib, inner: c.inner, nose: '#2E2224', paw: c.paw, muzzle: c.muzzle, wool: c.bib };
  },

  build(k) {
    const { ell, at, toon, d, mat, body, head, THREE } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;
    const pal = k.pal;
    const wool = toon(pal.wool);
    const fleece = mat.main;
    const muzzleM = toon(pal.muzzle);

    const B = (yaw, pitch, f = 1) => [
      bw * Math.sin(yaw) * Math.cos(pitch) * f,
      bh + bh * Math.sin(pitch) * f,
      bd * Math.cos(yaw) * Math.cos(pitch) * f];
    const puff = (m, r, p, sy = 1, parent = body) => {
      const o = ell(r, r * sy, r, m, true); o.position.set(p[0], p[1], p[2]); parent.add(o); return o;
    };

    body.add(at(ell(bw * 0.7, bh * 0.76, bd * 0.6, mat.belly), 0, bh * 0.88, bd * 0.46));
    const r0 = 0.115 * (bw / 0.5);
    for (const [yw, pt, r] of [
      [0, 0.72, 1.12], [-0.42, 0.62, 1.0], [0.42, 0.62, 1.0], [0, 0.3, 1.08],
      [-0.5, 0.18, 0.94], [0.5, 0.18, 0.94], [0, -0.1, 1.0], [-0.34, 0.42, 0.9], [0.34, 0.42, 0.9],
    ]) k.underOutfit.push(puff(wool, r0 * r, B(yw, pt, 1.0)));
    for (const [yw, pt, r] of [
      [1.1, 0.5, 1.0], [-1.1, 0.5, 1.0], [2.0, 0.55, 1.05], [-2.0, 0.55, 1.05],
      [3.14, 0.55, 1.15], [2.6, 0.1, 1.05], [-2.6, 0.1, 1.05], [1.4, -0.2, 0.9], [-1.4, -0.2, 0.9],
    ]) k.underOutfit.push(puff(fleece, r0 * r, B(yw, pt, 0.99)));

    const nr = Math.min(bw * 0.5, hw * 0.46);
    const y0 = bh * 1.45, y1 = d.neckY + 0.1;
    const nk = new THREE.Group(); nk.position.set(0, y0, 0); body.add(nk);
    k.nk = nk;
    const core = k.tube([new THREE.Vector3(0, 0, 0), new THREE.Vector3(0, (y1 - y0) * 0.5, bd * 0.06), new THREE.Vector3(0, y1 - y0, bd * 0.04)], nr, fleece, 12, 14);
    nk.add(core);
    const nh = y1 - y0;
    for (const [t, x, z, r, m] of [
      [0.12, 0, 0.2, 1.25, wool], [0.34, 0.0, 0.3, 1.1, fleece], [0.56, 0, 0.3, 1.0, fleece], [0.76, 0, 0.26, 0.92, fleece],
      [0.18, -0.9, 0.0, 1.05, fleece], [0.18, 0.9, 0.0, 1.05, fleece],
      [0.5, -0.88, 0.04, 0.82, fleece], [0.5, 0.88, 0.04, 0.82, fleece],
      [0.78, -0.8, 0.04, 0.75, fleece], [0.78, 0.8, 0.04, 0.75, fleece],
    ]) puff(m, nr * r * 0.9, [x * nr, nh * t, z * nr], 1, nk);
    d.neckR = nr * 1.42;
    d.neckZr = 0.9;
    k.neckLift = -(d.hh * 0.28 + 0.02);

    for (const p of [k.armR, k.armL]) {
      p.add(at(ell(0.095, k.armLen, 0.1, fleece), 0, -k.armLen * 0.85, 0));
      p.add(at(ell(0.11, 0.075, 0.115, wool), 0, -k.armLen * 1.3, 0));
      p.add(at(ell(0.082, 0.07, 0.092, mat.paw), 0, -k.armLen * 1.62, 0.005));
    }
    for (const p of [k.legR, k.legL]) {
      p.add(at(ell(0.15 * L, 0.11, 0.15 * L, fleece), 0, k.footY + 0.2, 0.0));
      p.add(at(ell(0.125 * L, 0.085, 0.165 * L, mat.paw), 0, k.footY + 0.08, 0.055));
    }

    k.tail.add(at(ell(0.12 * L, 0.12 * L, 0.11 * L, wool), 0, bh * 0.82, -bd * 0.97));
    k.tail.add(at(ell(0.08 * L, 0.08 * L, 0.08 * L, fleece), 0.04, bh * 0.68, -bd * 1.05));

    head.add(at(ell(hw * 0.32, hh * 0.43, hd * 0.55, muzzleM), 0, -hh * 0.33, hd * 0.68));
    head.add(at(ell(hw * 0.14, hh * 0.09, hd * 0.1, mat.nose), 0, -hh * 0.13, hd * 1.15));
    head.add(at(ell(hw * 0.02, hh * 0.07, hd * 0.03, mat.nose), 0, -hh * 0.3, hd * 1.2));
    k.mouthPos.set(0, -hh * 0.49, hd * 1.17);
    k.mouthScale = 0.9;

    const tf = (yaw, pitch, r, m, sy = 1) => {
      const o = ell(r, r * sy, r, m, true);
      o.position.copy(k.surf(yaw, pitch, 1)); head.add(o); return o;
    };
    const tr = hw * 0.215;
    tf(0, 1.2, tr * 1.45, wool, 1.0);
    tf(0.0, 0.88, tr * 1.15, wool);
    tf(0.5, 1.02, tr * 1.1, fleece);
    tf(-0.5, 1.02, tr * 1.1, fleece);
    tf(0.28, 1.42, tr * 1.05, wool);
    tf(-0.28, 1.42, tr * 1.05, wool);
    tf(0.0, 1.45, tr * 1.1, fleece).position.z -= hd * 0.12;
    tf(0.8, 0.8, tr * 0.9, fleece);
    tf(-0.8, 0.8, tr * 0.9, fleece);
    k.hatLift = hh * 0.27;

    const pink = toon('#FF7FA6'), teal = toon('#3EC7C0'), yel = toon('#FFC93C');
    const eL = 0.31 * E;
    for (const s of [1, -1]) {
      const p = k.mkEar(s, hw * 0.36, hh * 0.76, -hd * 0.12, 0.1);
      const w = 0.135 * E;
      const lo = ell(w, eL * 0.62, 0.07, mat.head); lo.position.set(0, eL * 0.55, 0); p.add(lo);
      const hi = ell(w * 0.78, eL * 0.6, 0.064, mat.head); hi.position.set(-s * 0.06 * E, eL * 1.4, 0); hi.rotation.z = s * 0.5; p.add(hi);
      const il = ell(w * 0.56, eL * 0.5, 0.03, mat.inner); il.position.set(0, eL * 0.55, 0.05); p.add(il);
      const ih = ell(w * 0.4, eL * 0.5, 0.03, mat.inner); ih.position.set(-s * 0.062 * E, eL * 1.4, 0.047); ih.rotation.z = s * 0.5; p.add(ih);
      const tx = s * 0.15 * E;
      p.add(at(ell(0.065 * E, 0.058 * E, 0.065 * E, pink), tx, eL * 0.22, 0.02));
      p.add(at(ell(0.045 * E, 0.05 * E, 0.045 * E, teal), tx + s * 0.015, eL * 0.22 - 0.09 * E, 0.02));
      p.add(at(ell(0.026 * E, 0.06 * E, 0.026 * E, yel), tx + s * 0.02, eL * 0.22 - 0.17 * E, 0.02));
    }
  },

  animate(a, dt, P) {
    const nk = a.k.nk;
    nk.rotation.x = P.headX * 0.42;
    nk.rotation.z = P.headZ * 0.42;
    if (P.ear > 0.12) for (const e of a.ears) if (e.userData.side > 0) e.rotation.z = e.userData.base + 0.1;
  },
};
