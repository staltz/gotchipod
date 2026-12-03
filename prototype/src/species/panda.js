const DARK = '#2D2B35';

export default {
  tune: { S: 0.98, body: [1.1, 0.97, 1.08], head: [1.15, 0.94, 1.04], eye: [0.5, -0.05], eyeZ: 0, eyeSize: 1.08, neck: 1.66, portraitY: 0.1 },

  palette() {
    return { main: '#F6EDDB', belly: '#FFF9EE', inner: '#4A4753', nose: '#1E1D25', paw: DARK, dark: DARK };
  },

  skin(k) {
    const { canvasTex, toon, d, pal } = k;
    const head = canvasTex(1024, 512, (g, W, H) => {
      g.fillStyle = pal.main; g.fillRect(0, 0, W, H);
      const px = (yaw) => (0.25 + yaw / (Math.PI * 2)) * W;
      const py = (pitch) => ((Math.PI / 2 - pitch) / Math.PI) * H;
      const rad = W / (Math.PI * 2);
      g.fillStyle = pal.dark;
      for (const s of [1, -1]) {
        g.save();
        g.translate(px(s * 0.54), py(-0.1));
        g.rotate(s * 0.55);
        g.beginPath();
        g.ellipse(0, 0, 0.31 * rad, 0.235 * rad, 0, 0, Math.PI * 2);
        g.fill();
        g.restore();
      }
    });
    const torso = canvasTex(1024, 512, (g, W, H) => {
      g.fillStyle = pal.main; g.fillRect(0, 0, W, H);
      const py = (th) => (th / Math.PI) * H;
      g.fillStyle = pal.dark;
      g.beginPath();
      g.moveTo(0, 0);
      g.lineTo(W, 0);
      for (let i = W; i >= 0; i -= 8) {
        const u = i / W;
        const a = u * Math.PI * 2;
        const front = Math.max(0, Math.sin(a));
        const side = Math.abs(Math.cos(a));
        const th = 1.05 + side * side * 0.75;
        g.lineTo(i, py(th));
      }
      g.closePath();
      g.fill();
    });
    return {
      torso: toon('#FFFFFF', { map: torso }),
      skull: toon('#FFFFFF', { map: head }),
    };
  },

  build(k) {
    const { ell, at, toon, d, mat, body, head, pal } = k;
    const { bw, bh, bd, hw, hh, hd, L, E } = d;
    const dark = toon(pal.dark);
    const white = toon('#FFFCF4');

    k.stdArms(dark, dark);
    for (const p of [k.armR, k.armL]) p.children[0].scale.set(0.13, k.armLen * 1.05, 0.133);
    k.stdFeet(dark, 0.22);

    k.tail.add(at(ell(0.1 * L, 0.1 * L, 0.095 * L, white), 0, bh * 0.38, -bd * 0.96));

    const eR = 0.185 * E;
    for (const s of [1, -1]) {
      const p = k.mkEar(s, hw * 0.66, hh * 0.72, -hd * 0.02, 0.42);
      p.add(at(ell(eR, eR, eR * 0.62, dark), 0, eR * 0.5, 0));
      p.add(at(ell(eR * 0.52, eR * 0.52, eR * 0.3, mat.inner), 0, eR * 0.5, eR * 0.42));
    }

    head.add(at(ell(hw * 0.28, hh * 0.21, hd * 0.27, white), 0, -hh * 0.3, hd * 0.82));
    head.add(at(ell(0.066, 0.045, 0.04, mat.nose), 0, -hh * 0.2, hd * 1.04));
    k.mouthPos.set(0, -hh * 0.37, hd * 1.06);
  },

  sleeve(a, m) { return a.k.ell(0.152, a.armLen * 0.7, 0.155, m); },

  animate(a, dt, P) {
    if (a._pd) return;
    a._pd = true;
    const { ell, d } = a.k;
    const er = d.er;
    const light = a.k.flat('#FFF6E6');
    const ringM = a.k.flat('#F4EBDA');
    for (const e of a.eyes) {
      e.arc.material = light;
      const ring = ell(er * 1.16, er * 1.26, er * 0.2, ringM, true);
      ring.castShadow = false; ring.position.z = -er * 0.05;
      e.open.add(ring);
    }
  },
};
