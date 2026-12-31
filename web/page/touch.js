/* The buttons on a touch screen. They are keys of page/input.js, and platform/sys.c says which page of the game is on, so that only what works there is shown.
   A finger presses every button that it is on, and may slide from one to the next: gas and nitrous take one thumb. */
'use strict';
function makeTouch(input, stage, sent) {
  /* name in css, what it says, key, on which pages: d driving, p photo mode, m menus, t film and title; and what has to be there for it, as bits of js_scene */
  const LIST = [['gas', 'GAS', 'ArrowUp', 'd'], ['brake', 'BRAKE', 'ArrowDown', 'd'], ['nitro', 'NITRO', 'ShiftLeft', 'd'], ['drift', 'DRIFT', 'Space', 'd'], ['act', 'A', 'KeyE', 'd'],
    ['menu', 'MENU', 'KeyP', 'd'], ['map', 'MAP', 'KeyM', 'd'], ['cam', 'CAM', 'KeyV', 'd'], ['look', 'LOOK', 'KeyC', 'd'], ['horn', 'HORN', 'KeyH', 'd'], ['radio', 'RADIO', 'KeyT', 'd', 16], ['trial', 'TRIAL', 'KeyF', 'd', 8],
    ['up', '', 'ArrowUp', 'm'], ['down', '', 'ArrowDown', 'm'], ['left', '', 'ArrowLeft', 'm'], ['right', '', 'ArrowRight', 'm'], ['a', 'A', 'Enter', 'mpt'], ['b', 'B', 'Escape', 'mp'], ['z', 'Z', 'KeyZ', 'm'], ['r', 'R', 'KeyR', 'm'],
    ['rise', 'UP', 'KeyR', 'p'], ['sink', 'DOWN', 'KeyZ', 'p'], ['doors', 'DOORS', 'KeyF', 'p'], ['bounce', 'BOUNCE', 'KeyH', 'p', 32]];
  const pad = document.createElement('div'); pad.id = 'pad'; pad.hidden = true; pad.setAttribute('aria-hidden', 'true'); stage.append(pad);
  const all = LIST.map(([id, text, key, on, needs]) => { const e = document.createElement('div'); e.className = 'key k-' + id; e.textContent = text; pad.append(e); return { id, e, key, on, needs, text, down: false }; });
  const stick = side => { const e = document.createElement('div'); e.className = 'stick s-' + side; e.append(document.createElement('i')); pad.append(e); return { e, knob: e.firstChild, finger: null, x: 0, y: 0 }; };
  const left = stick('left'), right = stick('right'), fingers = new Map(); let scene = 3, page = 't', shown = false;

  const place = () => { for (const k of all) k.box = k.e.hidden ? null : k.e.getBoundingClientRect(); };
  const on = (k, f) => { const b = k.box; if (!b) return false; const cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2, r = b.width / 2 + (k.id === 'nitro' || k.id === 'drift' ? 16 : 7);/* those two reach into the gas */ return (f.x - cx) ** 2 + (f.y - cy) ** 2 < r * r; };
  function drawn(s) { const f = fingers.get(s.finger); s.e.classList.toggle('held', !!f); s.e.style.translate = f ? `${s.dx}px ${s.dy}px` : ''; s.knob.style.translate = `${s.x * 34}px ${s.y * 34}px`; }
  /* where a thumb comes down is the middle of its stick, and that follows when the thumb goes farther */
  function moved(s) {
    const f = fingers.get(s.finger); if (!f) { s.finger = null; s.x = s.y = 0; return; }
    const far = Math.min(innerWidth, innerHeight) * .15, wide = page === 'd' ? 1 : 0; let x = f.x - f.x0, y = f.y - f.y0; if (Math.abs(x) > far) { f.x0 += x - Math.sign(x) * far; x = Math.sign(x) * far; } if (Math.abs(y) > far) { if (!wide) f.y0 += y - Math.sign(y) * far; y = Math.sign(y) * far; }
    s.x = x / far; s.y = y / far;
  }
  function update() {
    moved(left); moved(right); const keys = [];
    for (const k of all) { let is = false; for (const [id, f] of fingers) if (id !== left.finger && id !== right.finger && on(k, f)) is = true; if (is !== k.down) { k.down = is; k.e.classList.toggle('down', is); } if (is) keys.push(k.key); }
    for (const f of fingers.values()) if (f.anywhere) keys.push('Enter');
    input.touch(keys, left.x, -left.y, right.x, -right.y); drawn(left); drawn(right);
  }
  function grab(s, id, f) { s.finger = id; f.x0 = f.x; f.y0 = f.y; const b = s.e.parentNode.getBoundingClientRect(), css = getComputedStyle(s.e), cx = b.left + s.e.offsetLeft + s.e.offsetWidth / 2, cy = b.top + s.e.offsetTop + s.e.offsetHeight / 2; s.dx = f.x - cx; s.dy = f.y - cy; }
  const mine = e => e.pointerType === 'touch' && !(e.target.closest && e.target.closest('a,button,dialog,input'));
  stage.addEventListener('pointerdown', e => {
    if (!mine(e) || !sent.playing()) return; e.preventDefault(); input.begin(3); show(true); place();
    const f = { x: e.clientX, y: e.clientY, offer: sent.offer() }, key = all.some(k => on(k, f)); fingers.set(e.pointerId, f); try { e.target.releasePointerCapture(e.pointerId); } catch (x) { }
    if (!key) { if (page === 't') f.anywhere = true; else if (page !== 'm' && f.x < innerWidth * .5 && left.finger === null) grab(left, e.pointerId, f); else if (page === 'p' && f.x >= innerWidth * .5 && right.finger === null) grab(right, e.pointerId, f); }
    update();
  });
  addEventListener('pointermove', e => { const f = fingers.get(e.pointerId); if (!f) return; f.x = e.clientX; f.y = e.clientY; update(); });
  const up = e => { const f = fingers.get(e.pointerId); if (!f) return; if (e.type === 'pointerup' && f.offer && all.some(k => k.id === 'a' && k.down && on(k, f))) sent.chosen(); fingers.delete(e.pointerId); update(); };
  addEventListener('pointerup', up); addEventListener('pointercancel', up);
  const drop = () => { fingers.clear(); update(); }; addEventListener('blur', drop); document.addEventListener('visibilitychange', drop);
  /* no zoom, no menu of the browser's, no scrolling under the thumbs */
  for (const t of ['touchstart', 'touchmove', 'touchend']) stage.addEventListener(t, e => { if (shown && sent.playing() && !(e.target.closest && e.target.closest('a,button,dialog'))) e.preventDefault(); }, { passive: false });
  addEventListener('gesturestart', e => e.preventDefault()); stage.addEventListener('contextmenu', e => { if (shown) e.preventDefault(); });

  function refresh() {
    page = 'mdpt'[[0, 1, 2, 3].indexOf(scene & 3)]; pad.className = 'page-' + page;
    for (const k of all) { k.e.hidden = !k.on.includes(page) || !!(k.needs && !(scene & k.needs)); if (k.id === 'drift') k.e.textContent = scene & 4 ? 'SHIFT' : 'DRIFT'; }
    left.e.hidden = page !== 'd' && page !== 'p'; right.e.hidden = page !== 'p';
    /* a thumb that is down when the page changes lets go of the stick, and of a tap anywhere */
    for (const [id, f] of fingers) { f.anywhere = false; if ((id === left.finger && left.e.hidden) || (id === right.finger && right.e.hidden)) fingers.delete(id); }
    place(); update();
  }
  function show(is) { if (shown === is) return; shown = is; stage.classList.toggle('touch', is); sent.shown(is); pad.hidden = !is || !sent.playing(); if (!is) fingers.clear(); refresh(); }
  addEventListener('resize', () => { fingers.clear(); place(); update(); });
  input.onscene(n => { scene = n; refresh(); }); input.onkind(kind => { if (kind !== 3) show(false); });
  return { show, started() { pad.hidden = !shown; refresh(); }, get shown() { return shown; } };
}
