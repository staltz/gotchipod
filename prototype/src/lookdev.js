import { World } from './world.js';
import { DEFAULT_EQUIP, SPECIES } from './data.js';

const gl = document.getElementById('gl');
const world = new World(gl);
world.resize(960, 720);
if (new URLSearchParams(location.search).get('dev')) {
  document.body.innerHTML = '';
  document.body.style.display = 'block';
  document.body.appendChild(gl);
  gl.style.cssText = 'position:fixed;left:0;top:0;width:100vw;height:75vw';
  world.resize(1600, 1200);
}
world.setMode('room');
world.applyRoom({ ...DEFAULT_EQUIP });
const q = new URLSearchParams(location.search);
const sp0 = q.get('s') || 'dog';
const pet = world.setPet({ species: sp0, stage: q.get('st') || 'adult', coat: q.get('c') || SPECIES[sp0].coats[0] });
pet.mood = q.get('m') || 'neutral';
if (q.get('wear')) pet.setWear(JSON.parse(q.get('wear')));
world.setEnv(+(q.get('h') || 12), true, false);
world.shot(q.get('shot') || 'home', true);
window.world = world; window.pet = pet;
let last = performance.now();
function frame(t) {
  const dt = Math.min(0.05, (t - last) / 1000); last = t;
  world.update(dt); world.render();
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);

import { Animal } from './animal.js';
window.Animal = Animal;
if (q.get('sheet')) {
  world.setPet(null);
  const only = q.get('only');
  const list = only
    ? (q.get('stages') ? ['baby', 'young', 'adult'].map((st) => [only, q.get('c') || SPECIES[only].coats[0], st]) : SPECIES[only].coats.map((c) => [only, c]))
    : Object.keys(SPECIES).map((s) => [s, SPECIES[s].coats[0]]);
  const n = list.length, cols = n > 3 ? Math.ceil(n / 2) : n;
  const wear = q.get('wear') ? JSON.parse(q.get('wear')) : null;
  window.sheet = list.map(([s, c, st], i) => {
    const a = new Animal(s, st || q.get('sheet'), c);
    const row = Math.floor(i / cols), inRow = Math.min(cols, n - row * cols);
    a.pos.set((i % cols - (inRow - 1) / 2) * (cols > 3 ? 1.75 : 2.0), 0, n > cols ? (row ? 1.3 : -1.7) : 0);
    a.mood = q.get('m') || 'neutral';
    if (q.get('act')) a.play(q.get('act'), { dur: 999, hold: 999 });
    if (wear) a.setWear(wear);
    if (q.get('yaw')) a.opts.face = +q.get('yaw');
    world.scene.add(a.group);
    return a;
  });
  const upd = world.update.bind(world);
  world.update = (dt) => { upd(dt); for (const a of window.sheet) a.update(dt); world.cam.position.set(0, 4.4, cols > 3 ? 12.5 : 11.5); world.cam.lookAt(0, 0.9, 0); };
}
