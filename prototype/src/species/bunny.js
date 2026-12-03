export default {
  tune: { S: 0.95, body: [0.96, 0.98, 0.98], head: [1, 1, 1], eye: [0.47, -0.02], portraitY: 0.16 },

  palette(coat) {
    const c = { snow: ['#FBF6EE', '#FFFFFF'], cocoa: ['#B98B69', '#F4E4D4'], ash: ['#B3B2C3', '#F2F1F7'] }[coat] || ['#FBF6EE', '#FFFFFF'];
    return { main: c[0], belly: c[1], inner: '#F8B2C3', nose: '#F28CA4', paw: c[0] };
  },

  build(k) {
    const { ell, at, toon, d, mat, body, head } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;

    body.add(at(ell(bw * 0.72, bh * 0.78, bd * 0.62, mat.belly), 0, bh * 0.9, bd * 0.44));

    k.stdArms();
    k.stdFeet(mat.paw, 0.23);

    k.tail.add(at(ell(0.11 * L, 0.11 * L, 0.11 * L, toon('#FFFFFF')), 0, bh * 0.4, -bd * 0.95));

    const eL = 0.4 * E;
    for (const s of [1, -1]) {
      const p = k.mkEar(s, hw * 0.3, hh * 0.76, -hd * 0.1, 0.14);
      p.add(at(ell(0.105 * E, eL, 0.06, mat.main), 0, eL * 0.9, 0));
      p.add(at(ell(0.06 * E, eL * 0.76, 0.03, mat.inner), 0, eL * 0.9, 0.04));
    }

    head.add(at(ell(hw * 0.27, hh * 0.19, hd * 0.22, mat.belly), 0, -hh * 0.3, hd * 0.84));
    head.add(at(ell(0.036, 0.028, 0.03, mat.nose), 0, -hh * 0.21, hd * 1.03));
    k.mouthPos.set(0, -hh * 0.35, hd * 1.045);
  },
};
