export function setupInput(emit) {
  const wheel = document.getElementById('wheel');
  const center = document.getElementById('center');
  const STEP = 24;
  let drag = null;

  const angle = (e) => {
    const r = wheel.getBoundingClientRect();
    return Math.atan2(e.clientY - (r.top + r.height / 2), e.clientX - (r.left + r.width / 2)) * 180 / Math.PI;
  };
  const tilt = (b) => {
    const t = { menu: 'rotateX(7deg)', play: 'rotateX(-7deg)', prev: 'rotateY(-7deg)', next: 'rotateY(7deg)' }[b];
    wheel.style.transform = t ? `perspective(600px) ${t}` : '';
    if (t) setTimeout(() => { wheel.style.transform = ''; }, 110);
  };
  const press = (b) => { tilt(b); emit({ type: 'btn', b }); };

  wheel.addEventListener('pointerdown', (e) => {
    if (e.target === center) return;
    wheel.setPointerCapture(e.pointerId);
    drag = { a: angle(e), acc: 0, total: 0, t: performance.now() };
    wheel.classList.add('drag');
  });
  wheel.addEventListener('pointermove', (e) => {
    if (!drag) return;
    const a = angle(e);
    let d = a - drag.a;
    if (d > 180) d -= 360; else if (d < -180) d += 360;
    drag.a = a; drag.acc += d; drag.total += Math.abs(d);
    while (drag.acc >= STEP) { drag.acc -= STEP; emit({ type: 'wheel', d: 1 }); }
    while (drag.acc <= -STEP) { drag.acc += STEP; emit({ type: 'wheel', d: -1 }); }
  });
  const end = (e) => {
    if (!drag) return;
    wheel.classList.remove('drag');
    if (drag.total < 9 && performance.now() - drag.t < 500) {
      const a = angle(e);
      press(a > -135 && a <= -45 ? 'menu' : a > -45 && a <= 45 ? 'next' : a > 45 && a <= 135 ? 'play' : 'prev');
    }
    drag = null;
  };
  wheel.addEventListener('pointerup', end);
  wheel.addEventListener('pointercancel', () => { drag = null; wheel.classList.remove('drag'); });

  const centerDown = () => { center.classList.add('down'); setTimeout(() => center.classList.remove('down'), 110); };
  center.addEventListener('pointerdown', (e) => { e.stopPropagation(); centerDown(); emit({ type: 'btn', b: 'center' }); });

  let scrollAcc = 0;
  document.getElementById('ipod').addEventListener('wheel', (e) => {
    e.preventDefault();
    scrollAcc += e.deltaY;
    while (scrollAcc >= 40) { scrollAcc -= 40; emit({ type: 'wheel', d: 1 }); }
    while (scrollAcc <= -40) { scrollAcc += 40; emit({ type: 'wheel', d: -1 }); }
  }, { passive: false });

  window.addEventListener('keydown', (e) => {
    if (e.target && /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const k = e.key;
    let handled = true;
    if (k === 'ArrowRight' || k === 'ArrowDown') emit({ type: 'wheel', d: 1 });
    else if (k === 'ArrowLeft' || k === 'ArrowUp') emit({ type: 'wheel', d: -1 });
    else if (k === 'Enter' || k === ' ') { if (!e.repeat) { centerDown(); emit({ type: 'btn', b: 'center' }); } }
    else if (k === 'Escape' || k === 'm' || k === 'M' || k === 'Backspace') { if (!e.repeat) press('menu'); }
    else if (k === 'p' || k === 'P') { if (!e.repeat) press('play'); }
    else if (k === ',' || k === '[') { if (!e.repeat) press('prev'); }
    else if (k === '.' || k === ']') { if (!e.repeat) press('next'); }
    else handled = false;
    if (handled) e.preventDefault();
  });
}
