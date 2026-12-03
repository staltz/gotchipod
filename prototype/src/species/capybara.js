export default {
  tune: {
    S: 0.98, body: [1.2, 0.92, 1.3], head: [1.0, 0.9, 1.0],
    eye: [0.6, 0.5], eyeZ: 0.0, eyeSize: 1.08, neck: 1.5, armRest: 0.22, portraitY: 0.1,
  },

  palette() {
    return { main: '#BC8A56', head: '#B8854F', belly: '#D9B07C', inner: '#8E5E3C', nose: '#4A3029', paw: '#9A683F' };
  },

  skin(k) {
    const { toon, canvasTex } = k;
    const grad = (top, mid, bot) => canvasTex(4, 64, (g, W, H) => {
      const gr = g.createLinearGradient(0, 0, 0, H);
      gr.addColorStop(0, top); gr.addColorStop(0.5, mid); gr.addColorStop(1, bot);
      g.fillStyle = gr; g.fillRect(0, 0, W, H);
    });
    return {
      torso: toon('#FFFFFF', { map: grad('#A9774A', '#BC8A56', '#D2A672') }),
      skull: toon('#FFFFFF', { map: grad('#A8764A', '#BA8853', '#C9996A') }),
    };
  },

  build(k) {
    const { ell, at, toon, d, mat, body, head, THREE } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;

    body.add(at(ell(bw * 0.74, bh * 0.76, bd * 0.6, mat.belly), 0, bh * 0.86, bd * 0.46));
    body.add(at(ell(bw * 0.9, bh * 0.86, bd * 0.5, mat.main), 0, bh * 0.98, -bd * 0.42));

    const mPaw = mat.paw;
    for (const p of [k.armR, k.armL]) {
      p.add(at(ell(0.1, k.armLen * 0.78, 0.11, mat.main), 0, -k.armLen * 0.7, 0));
      p.add(at(ell(0.098, 0.075, 0.105, mPaw), 0, -k.armLen * 1.38, 0.01));
    }
    for (const p of [k.legR, k.legL]) {
      p.add(at(ell(0.15 * L, 0.1, 0.21 * L, mPaw), 0, k.footY + 0.09, 0.09));
    }

    k.tailBase = [0, 0, 0];

    const mH = mat.skull;
    head.add(at(ell(hw * 0.86, hh * 0.6, hd * 0.72, mH), 0, -hh * 0.22, hd * 0.5));
    head.add(at(ell(hw * 0.68, hh * 0.52, hd * 0.52, mH), 0, -hh * 0.2, hd * 1.0));
    const mNose = toon('#6A4838');
    const nose = ell(hw * 0.25, hh * 0.15, hd * 0.07, mNose);
    nose.rotation.x = -0.4;
    head.add(at(nose, 0, -hh * 0.08, hd * 1.47));
    for (const s of [1, -1]) {
      const n = ell(hw * 0.07, hh * 0.04, 0.02, mat.eye, true); n.castShadow = false;
      n.rotation.z = s * 0.3; n.rotation.x = -0.4;
      head.add(at(n, s * hw * 0.11, -hh * 0.065, hd * 1.51));
    }
    k.mouthPos.set(0, -hh * 0.4, hd * 1.52);
    k.mouthScale = 0.85;

    for (const s of [1, -1]) {
      const p = k.mkEar(s, hw * 0.55, hh * 0.76, -hd * 0.3, 0.35);
      p.add(at(ell(0.1 * E, 0.09 * E, 0.07, mat.head), 0, 0.045 * E, 0));
      p.add(at(ell(0.062 * E, 0.056 * E, 0.04, mat.inner), 0, 0.04 * E, 0.04));
    }

    const yuzu = k.yuzu = new THREE.Group();
    const mY = toon('#FFA42B'), mL = toon('#5DBB4A');
    const fruit = ell(0.115, 0.098, 0.115, mY);
    yuzu.add(at(fruit, 0, 0.09, 0));
    yuzu.add(at(ell(0.03, 0.03, 0.03, toon('#FFD27A'), true), -0.04, 0.14, 0.07));
    yuzu.add(at(ell(0.016, 0.03, 0.016, toon('#4C7A32'), true), 0, 0.19, 0));
    const leaf = ell(0.075, 0.018, 0.04, mL, true);
    leaf.position.set(0.06, 0.205, 0); leaf.rotation.z = 0.35;
    yuzu.add(leaf);
    const leaf2 = ell(0.06, 0.016, 0.034, mL, true);
    leaf2.position.set(-0.045, 0.2, 0.02); leaf2.rotation.set(0, 0.5, -0.4);
    yuzu.add(leaf2);
    yuzu.scale.setScalar(1.22);
    yuzu.position.set(0, hh * 0.94, hd * 0.02);
    head.add(yuzu);
    k.hatLift = 0.0;
  },

  animate(a) {
    const y = a.k.yuzu;
    y.visible = a.hatGroup.visible && a.hatGroup.children.length === 0;
    y.rotation.z = -a.P.headZ * 0.5 + Math.sin(a.t * 1.1) * 0.03;
  },
};
