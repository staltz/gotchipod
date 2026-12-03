import { patternBG, setTheme } from '/src/ui.js';
import { HUD_THEMES, W, H } from '/src/data.js';
import { family, out } from './lib.js';

const KINDS = [['dots', 28, 28], ['checks', 56, 56], ['stars', 28, 56], ['petals', 28, 112], ['stripes', 376, 296]];

function encodeMask(w, h, cov) {
  const n = w * h, pad = (4 - (n % 4)) % 4;
  const buf = new ArrayBuffer(12 + n + pad);
  const dv = new DataView(buf);
  dv.setUint16(0, 5, true); dv.setUint16(2, w, true); dv.setUint16(4, h, true);
  dv.setInt16(6, 0, true); dv.setInt16(8, 0, true); dv.setUint16(10, 0, true);
  new Uint8Array(buf, 12, n).set(cov);
  return buf;
}

family('patterns', 90, async () => {
  const save = HUD_THEMES.hud_mochi;
  for (const [kind, w, h] of KINDS) {
    HUD_THEMES.hud_bakepat = { ...save, patA: '#000000', patB: '#FFFFFF', pat: kind };
    setTheme('hud_bakepat');
    const sheet = kind === 'stripes';
    const cw = sheet ? w : W, ch = sheet ? h : H;
    const c = document.createElement('canvas'); c.width = cw; c.height = ch;
    const g = c.getContext('2d', { willReadFrequently: true });
    g.fillStyle = '#000000'; g.fillRect(0, 0, cw, ch);
    if (sheet) g.translate(28, 28);
    patternBG(g, 0, 1);
    const id = g.getImageData(0, 0, cw, ch).data;
    const cov = new Uint8Array(w * h);
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) cov[y * w + x] = id[(y * cw + x) * 4];
    await out('pat_' + kind, 'common', encodeMask(w, h, cov));
  }
  delete HUD_THEMES.hud_bakepat;
  setTheme('hud_mochi');
});
