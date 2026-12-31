/* Keyboard and gamepads for platform/sys.c: whichever was touched last is the player's. */
'use strict';
function makeInput() {
  const KEYS = { ArrowUp: 1, KeyW: 524289, ArrowDown: 2, KeyS: 1048578, ArrowLeft: 4, KeyA: 2097156, ArrowRight: 8, KeyD: 4194312, Enter: 16, NumpadEnter: 16, Escape: 32, Backspace: 32, Space: 64, ShiftLeft: 128, ShiftRight: 128, KeyM: 256, Tab: 256, KeyV: 512, KeyC: 1024, KeyE: 2048, KeyT: 4096, KeyZ: 16384, KeyR: 32768, KeyP: 65536, KeyF: 131072, KeyH: 262144 };       /* the K_ list in sys.c */
  const held = new Set(); let tapped = 0, kind = 1, pad = null, count = 0; const listeners = [];
  const mask = () => { let m = 0; for (const c of held) m |= KEYS[c]; return m; };
  addEventListener('keydown', e => { if (e.ctrlKey || e.metaKey || e.altKey || !KEYS[e.code] || (e.target.closest && e.target.closest('a,button,input,dialog'))) return; e.preventDefault(); if (e.repeat) return; held.add(e.code); tapped |= KEYS[e.code]; kind = 1; });
  addEventListener('keyup', e => { held.delete(e.code); }); addEventListener('blur', () => held.clear());
  const active = p => p.buttons.some(b => b.pressed) || p.axes.some(a => Math.abs(a) > .5 && Math.abs(a) <= 1);
  function pads() { let list = []; try { list = [...navigator.getGamepads()]; } catch (e) { } return list.filter(p => p && p.connected && p.mapping === 'standard'); }
  const about = p => { const id = p.id.toLowerCase(); return /054c|playstation|dualshock|dualsense|wireless controller/.test(id) ? [2, /0ce6|dualsense/.test(id) ? 0x205 : /ps3|0268/.test(id) ? 0x203 : 0x204] : /057e|nintendo|switch|joy-con/.test(id) ? [3, 0x302] : [1, /360/.test(id) ? 0x102 : 0x105]; };
  /* standard button numbers to OPX's bits */
  const BIT = [0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15, 8, 9, 10, 11, 16];
  return {
    read(heap, at) {
      const list = pads(); let p = pad !== null && list.find(q => q.index === pad); const other = list.find(active); if (other && (kind === 1 || !p)) { if (pad !== other.index || kind === 1) count++; p = other; pad = p.index; kind = 2; } if (kind === 2 && !p) kind = 1;
      const v = new Array(12).fill(0); v[0] = kind;
      if (kind === 1) { v[1] = mask() | tapped; v[9] = 1; v[10] = 0; }
      else {
        const a = p.axes, ax = x => Math.max(-32768, Math.min(32767, Math.round((x || 0) * 32767))), nintendo = about(p)[0] === 3;
        p.buttons.forEach((b, n) => { if (n < 17 && b.pressed) v[2] |= 1 << BIT[n]; }); v[3] = ax(a[0]); v[4] = ax(-a[1]); v[5] = ax(a[2]); v[6] = ax(-a[3]); v[7] = Math.round((p.buttons[6] ? p.buttons[6].value : 0) * 65535); v[8] = Math.round((p.buttons[7] ? p.buttons[7].value : 0) * 65535); [v[9], v[10]] = about(p);
      }
      v[11] = count; tapped = 0; for (let k = 0; k < 12; k++) heap[at + k] = v[k];
    },
    name() { const p = kind === 2 && pads().find(q => q.index === pad); return p ? p.id.replace(/\s*\(.*$/, '').replace(/[^ -~]/g, '').toUpperCase().slice(0, 30) || 'GAMEPAD' : 'KEYBOARD'; },
    rumble(a, b) { if (kind !== 2) return; const p = pads().find(q => q.index === pad), v = p && p.vibrationActuator; if (v && v.playEffect) v.playEffect('dual-rumble', { duration: a || b ? 1000 : 0, strongMagnitude: a, weakMagnitude: b }).catch(() => { }); },
    press(code) { held.add(code); tapped |= KEYS[code] || 0; kind = 1; }, release(code) { held.delete(code); }, KEYS
  };
}
