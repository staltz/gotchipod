import { FONT } from '/src/ui.js';
import { family, out, meta, ONLY } from './lib.js';

const EXTRA = ['·', '…', '–', '°', 'ä', 'ö', 'å', 'Ä', 'Ö', 'Å'];
const FONTS = [
  ['f900_11', 900, 11], ['f900_12', 900, 12], ['f900_14', 900, 14], ['f900_16', 900, 16],
  ['f900_20', 900, 20], ['f900_24', 900, 24], ['f900_32', 900, 32],
  ['f900_8', 900, 8], ['f800_10', 800, 10], ['f700_10', 700, 10],
];
async function bakeFont(name, weight, size, only) {
  const chars = [];
  for (let c = 32; c < 127; c++) chars.push(String.fromCharCode(c));
  chars.push(...EXTRA);
  const S = Math.ceil(size * 3), c = document.createElement('canvas'); c.width = c.height = S;
  const g = c.getContext('2d', { willReadFrequently: true });
  g.font = `${weight} ${size}px ${FONT}`;
  g.textBaseline = 'middle'; g.textAlign = 'left';
  const ox = Math.round(size * 0.5), oy = Math.round(S / 2);
  const glyphs = [];
  let dataLen = 0;
  for (const ch of chars) for (let ph = 0; ph < 4; ph++) {
    g.clearRect(0, 0, S, S); g.fillStyle = '#FFFFFF'; g.fillText(ch, ox + ph / 4, oy);
    const adv = g.measureText(ch).width;
    const id = g.getImageData(0, 0, S, S).data;
    let x0 = S, y0 = S, x1 = -1, y1 = -1;
    for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) if (id[(y * S + x) * 4 + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    const gl0 = { adv, ox: 0, oy: 0, w: 0, h: 0, bits: new Uint8Array(0) };
    if (x1 >= 0 && (!only || only.includes(ch))) {
      gl0.w = x1 - x0 + 1; gl0.h = y1 - y0 + 1; gl0.ox = x0 - ox; gl0.oy = y0 - oy;
      gl0.bits = new Uint8Array(gl0.w * gl0.h);
      for (let y = 0; y < gl0.h; y++) for (let x = 0; x < gl0.w; x++) gl0.bits[y * gl0.w + x] = id[((y + y0) * S + x + x0) * 4 + 3];
    }
    glyphs.push(gl0); dataLen += gl0.bits.length;
  }
  const buf = new ArrayBuffer(12 + glyphs.length * 12 + dataLen + 4);
  const dv = new DataView(buf);
  dv.setUint16(0, 3, true); dv.setUint16(2, chars.length, true); dv.setUint16(4, 32, true); dv.setUint16(6, Math.round(size * 16), true);
  let off = 12 + glyphs.length * 12;
  const u8 = new Uint8Array(buf);
  glyphs.forEach((q, i) => {
    const e = 12 + i * 12;
    dv.setUint16(e, Math.round(q.adv * 16), true); dv.setInt8(e + 2, q.ox); dv.setInt8(e + 3, q.oy);
    dv.setUint8(e + 4, q.w); dv.setUint8(e + 5, q.h); dv.setUint16(e + 6, 0, true); dv.setUint32(e + 8, off, true);
    u8.set(q.bits, off); off += q.bits.length;
  });
  return buf;
}

family('fonts', 10, async () => {
  meta('fonts', FONTS.map((f) => f[0]));
  meta('extra', EXTRA);
  if (ONLY) return;
  for (const [n, w, s, only] of FONTS) await out(n, 'common', await bakeFont(n, w, s, only));
});
