/* The pages over the game with a gamepad or the arrow keys: a highlight, which is the page's own focus, moves to the nearest button in that direction. */
'use strict';
function makeNav({ root, back, tab, busy }) {
  const FIRST = 380, NEXT = 90, STEP = { up: [0, -1], down: [0, 1], left: [-1, 0], right: [1, 0] }, REACH = 'button:not([disabled]),input:not([disabled])', last = new Map(); let held = null, board = null, from = null;
  const area = () => (board ? board.over : root()), all = () => [...area().querySelectorAll(REACH)].filter(e => e.getClientRects().length), middle = r => [(r.left + r.right) / 2, (r.top + r.bottom) / 2];
  const set = e => { if (e) { e.focus({ preventScroll: true }); e.scrollIntoView({ block: 'nearest' }); from = e.getBoundingClientRect(); } };
  const tell = (e, t) => e.dispatchEvent(new Event(t, { bubbles: true }));
  function first() { const l = all(), b = document.getElementById('body'); set(l.find(e => board || b.contains(e)) || l[0]); }
  function move(dir) {
    const [dx, dy] = STEP[dir], list = all(), at = list.includes(document.activeElement) ? document.activeElement : null; if (!at && !from) return first();
    if (at && dx && at.type === 'range') { const v = +at.value; at.value = v + dx * (+at.step || 1); if (+at.value !== v) { tell(at, 'input'); tell(at, 'change'); } return; }
    if (at && dx && at.dataset.choice) { at.dispatchEvent(new CustomEvent('turn', { detail: dx })); return; }
    const r = at ? at.getBoundingClientRect() : from, a = middle(r); let best = null, least = Infinity;
    for (const e of list) {
      if (e === at) continue; const q = e.getBoundingClientRect(), b = middle(q), ahead = dx ? (dx > 0 ? q.left - r.right : r.left - q.right) : dy > 0 ? q.top - r.bottom : r.top - q.bottom; if (ahead < -3) continue;
      const aside = dx ? Math.max(0, q.top - r.bottom, r.top - q.bottom) : Math.max(0, q.left - r.right, r.left - q.right); if (dx && aside) continue;
      const score = Math.max(0, ahead) + aside * 2 + Math.abs(dx ? a[1] - b[1] : a[0] - b[0]) * .2; if (score < least) { least = score; best = e; }
    }
    if (best) set(best);
  }
  /* letters for who has only a gamepad in their hands */
  function type(input) {
    const over = document.createElement('div'), box = document.createElement('div'), out = document.createElement('output'), was = input.value; let v = was; over.className = 'keyboard'; box.append(out); over.append(box);
    const show = () => { out.textContent = v || ' '; }, end = keep => { over.remove(); board = null; if (keep && v !== was) { input.value = v; tell(input, 'change'); } set(input); }, row = keys => { const p = document.createElement('p'); for (const [name, f] of keys) { const b = document.createElement('button'); b.textContent = name; b.onclick = f; p.append(b); } box.append(p); };
    for (const l of ['1234567890', 'QWERTYUIOP', 'ASDFGHJKL-', 'ZXCVBNM.:_']) row([...l].map(c => [c, () => { if (v.length < (input.maxLength > 0 ? input.maxLength : 99)) v += c; show(); }]));
    row([['Space', () => { v += ' '; show(); }], ['Delete', () => { v = v.slice(0, -1); show(); }], ['Cancel', () => end(false)], ['Done', () => end(true)]]);
    document.body.append(over); board = { over, end, erase() { v = v.slice(0, -1); show(); } }; show(); from = null; set(box.querySelector('button'));
  }
  function press() { const e = document.activeElement; if (!all().includes(e)) return first(); if (e.type === 'text') type(e); else if (e.type !== 'range') e.click(); }
  const leave = () => { if (board) board.end(false); else back(); };
  addEventListener('keydown', e => {
    if (!root() || busy()) return; const dir = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right' }[e.code], typing = e.target.type === 'text';
    if (e.code === 'Escape') { e.preventDefault(); e.stopImmediatePropagation(); leave(); return; } if (typing && e.code === 'Enter') { e.target.blur(); set(e.target); return; }
    if (dir && !(typing && (dir === 'left' || dir === 'right'))) { e.preventDefault(); move(dir); }
  }, true);
  return {
    first, forget() { from = null; }, get typing() { return !!board; },
    /* once a picture, whether a page is open or not: what is held when one opens or closes must not count there */
    poll() {
      const now = performance.now(), down = new Set(), fresh = new Set(); let list = []; try { list = [...navigator.getGamepads()].filter(p => p && p.connected && p.mapping === 'standard'); } catch (e) { }
      for (const p of list) {
        const swap = /057e|nintendo/i.test(p.id), is = new Set(), names = { [swap ? 1 : 0]: 'a', [swap ? 0 : 1]: 'b', 2: 'x', 4: 'lb', 5: 'rb', 12: 'up', 13: 'down', 14: 'left', 15: 'right' }; for (const n in names) if (p.buttons[n] && p.buttons[n].pressed) is.add(names[n]);
        const x = p.axes[0] || 0, y = p.axes[1] || 0; if (Math.max(Math.abs(x), Math.abs(y)) > .5) is.add(Math.abs(x) > Math.abs(y) ? x < 0 ? 'left' : 'right' : y < 0 ? 'up' : 'down');
        const was = last.get(p.index); for (const n of is) { down.add(n); if (was && !was.has(n)) fresh.add(n); } last.set(p.index, is);
      }
      if (!root() || busy() || !document.hasFocus()) { held = null; return; }
      for (const d in STEP) if (fresh.has(d)) { held = { d, next: now + FIRST }; move(d); } if (held && !down.has(held.d)) held = null; if (held && now >= held.next) { held.next = now + NEXT; move(held.d); }
      if (fresh.has('b')) leave(); else if (fresh.has('a')) press(); else if (fresh.has('x') && board) board.erase(); else if (!board && fresh.has('lb')) tab(-1); else if (!board && fresh.has('rb')) tab(1);
    }
  };
}
