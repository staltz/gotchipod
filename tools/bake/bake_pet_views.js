import * as THREE from 'three';
import { Animal } from '/src/animal.js';
import { SPECIES } from '/src/data.js';
import { family, out, meta, log, encodeRGBA, previewPNG, spriteOf, render, setEnv, scene, world, ONLY } from './lib.js';
import * as BP from './bake_pets.js';

const BAD = { x: 1.65, y: 0.25, z: -1.33 };

const CALM = ['idle', 'blink', 'smile', 'smile_blink', 'sad', 'sad_blink', 'tired', 'tired_blink', 'yawn', 'sick', 'sick_blink', 'happy', 'hop_arms', 'joy',
  'idle_look_r', 'idle_look_l', 'smile_look_r', 'smile_look_l', 'idle_ear', 'smile_ear'];
const CLOSE = ['idle', 'blink', 'smile', 'smile_blink', 'happy', 'hop_arms', 'joy', 'wow', 'wave_a', 'wave_b', 'wave_c', 'pop'];
const INTRO = ['idle', 'blink', 'smile', 'smile_blink', 'happy', 'hop_arms', 'joy', 'wave_a', 'wave_b', 'wave_c', 'pop'];
const BEDP = ['sleep', 'stir', 'sick_sleep', 'sick_stir'];

export const EXTRA_POSES = [['pop', { act: 'pop', at: 0.6 }]];
const VIEW_ONLY = ['pop', 'sick_sleep', 'sick_stir'];
const VP0 = 100;
const specOf = (n) => {
  const e = EXTRA_POSES.find((p) => p[0] === n);
  if (e) return e[1];
  const p = BP.POSES.find((q) => q[0] === n);
  if (!p) throw new Error('no pose ' + n);
  return p[1];
};

export const PCAMS = [
  { id: 'stop', shot: 'wardrobe:clothes', at: { x: -4.05, z: -0.55 }, stages: [0, 1, 2], poses: CALM },
  { id: 'name', shot: 'name', at: { x: 0, z: 0.15 }, stages: [0], poses: CALM },
  { id: 'close', shot: 'close', at: { x: 0, z: 0.15 }, stages: [0, 1, 2], poses: CLOSE },
  { id: 'intro', shot: 'intro', at: { x: 0, z: 0.2, y: 0.12 }, stages: [0], poses: INTRO },
  { id: 'bed', shot: 'home', focus: BAD, bed: true, stages: [0, 1, 2], poses: BEDP },
];
export const VIEW_POSES = Object.fromEntries(PCAMS.map((c) => [c.id, c.poses]));
const STAGE_NAMES = BP.STAGES;

export const camSpec = (cam, name) => {
  const s = specOf(name);
  return cam.bed ? { ...s, bed: true } : s;
};
export const camWhere = (cam) => (cam.bed ? undefined : cam.at);

const cid = (s) => s.replace(/[^A-Za-z0-9]/g, '_').toUpperCase();

meta('external_pcam', true);
meta('slot_PCAM', 'pcam');

family('petviews', 72, async () => {
  const t0 = performance.now();
  const species = Object.keys(SPECIES);
  const headTab = {};
  const feet = {};
  for (const cam of PCAMS) { headTab[cam.id] = []; feet[cam.id] = []; }
  for (const cam of PCAMS) {
    for (const st of cam.stages) {
      const stage = STAGE_NAMES[st];
      BP.setCamera('dog', stage, cam.shot, cam.focus);
      setEnv(12, true, false);
      const plate = render();
      const where = camWhere(cam);
      const f0 = cam.bed ? BP.project(new THREE.Vector3(world.bedPos.x, world.bedPos.y, world.bedPos.z)) : BP.project(new THREE.Vector3(where.x, 0, where.z));
      feet[cam.id][st] = f0;
      for (const sp of species) {
        if (ONLY && ONLY !== `${sp}:${stage}`) continue;
        let first = true;
        for (const [ci, coat] of SPECIES[sp].coats.entries()) {
          const a = new Animal(sp, stage, coat);
          scene.add(a.group);
          const frames = cam.poses.map((pn) => {
            BP.pose(a, camSpec(cam, pn), where);
            return { name: pn, s: spriteOf([a.group], plate) };
          });
          BP.cluster(frames);
          const group = `pcam:${cam.id}:${sp}:${coat}:${stage}`;
          for (const f of frames) {
            await out(`pcam_${cam.id}_${sp}_${coat}_${stage}_${f.name}`, group, encodeRGBA(f.s.img, f.s.x, f.s.y));
            if (ci === 0 && f.name === cam.poses[0]) await previewPNG(`pcam_${cam.id}_${sp}_${stage}_${f.name}`, f.s.img);
          }
          if (ci === 0) {
            const HEAD = new THREE.Vector3();
            headTab[cam.id][species.indexOf(sp) * 3 + st] = cam.poses.map((pn) => { BP.pose(a, camSpec(cam, pn), where); const p = BP.project(a.headTop(HEAD.clone())); return [Math.round(p[0]), Math.round(p[1])]; });
          }
          scene.remove(a.group);
        }
      }
      log('petviews', cam.id, stage, Math.round(performance.now() - t0));
    }
  }
  BP.clearCamera();
  setEnv(12, true, false);
  if (ONLY) return;

  const L = [];
  L.push(`enum { ${PCAMS.map((c) => 'PCAM_' + c.id.toUpperCase()).join(', ')}, PCAM_COUNT };`);
  L.push(`enum { ${VIEW_ONLY.map((n, i) => 'VP_' + n.toUpperCase() + ' = ' + (VP0 + i)).join(', ')}, VP_MAX = ${VP0 + VIEW_ONLY.length} };`);
  L.push('static const unsigned short pcam_group[PCAM_COUNT][PET_SPECIES][PET_MAX_COATS][PET_STAGES] = {');
  for (const cam of PCAMS) {
    L.push('  {');
    for (const sp of species) {
      const rows = [];
      for (let c = 0; c < 3; c++) {
        const coat = SPECIES[sp].coats[c] ?? SPECIES[sp].coats[0];
        rows.push('{ ' + [0, 1, 2].map((st) => (cam.stages.includes(st) ? 'G_' + cid(`pcam:${cam.id}:${sp}:${coat}:${STAGE_NAMES[st]}`) : '0')).join(', ') + ' }');
      }
      L.push(`    { ${rows.join(', ')} },`);
    }
    L.push('  },');
  }
  L.push('};');
  L.push('static const unsigned char pcam_pose[PCAM_COUNT][VP_MAX] = {');
  const poseId = (n) => (VIEW_ONLY.includes(n) ? VP0 + VIEW_ONLY.indexOf(n) : BP.POSES_BASE.findIndex((p) => p[0] === n));
  for (const cam of PCAMS) {
    const row = new Array(VP0 + VIEW_ONLY.length).fill(255);
    cam.poses.forEach((n, i) => { const id = poseId(n); if (id < 0) throw new Error('pose id ' + n); row[id] = i; });
    L.push('    { ' + row.join(',') + ' },');
  }
  L.push('};');
  L.push('#define PCAM_MAX_POSES ' + Math.max(...PCAMS.map((c) => c.poses.length)));
  L.push('static const short pcam_feet[PCAM_COUNT][3][2] = {');
  for (const cam of PCAMS) L.push('    { ' + [0, 1, 2].map((st) => (feet[cam.id][st] ? `{${Math.round(feet[cam.id][st][0] * 16)}, ${Math.round(feet[cam.id][st][1] * 16)}}` : '{0, 0}')).join(', ') + ' },');
  L.push('};');
  L.push('static const short pcam_head[PCAM_COUNT][PET_SPECIES * PET_STAGES][PCAM_MAX_POSES][2] = {');
  const NP = Math.max(...PCAMS.map((c) => c.poses.length));
  for (const cam of PCAMS) {
    L.push('  {');
    for (let i = 0; i < species.length * 3; i++) {
      const h = headTab[cam.id][i] || [];
      const row = Array.from({ length: NP }, (_, k) => (h[k] ? `{${h[k][0]},${h[k][1]}}` : '{0,0}'));
      L.push('    { ' + row.join(',') + ' },');
    }
    L.push('  },');
  }
  L.push('};');
  meta('cgen_pcam', L);
  meta('pcamPoses', Object.fromEntries(PCAMS.map((c) => [c.id, c.poses])));
});
