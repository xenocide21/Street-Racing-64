/* The save chip's 32 KB, kept by the browser. As a file they are the .srm of NetCart Desktop: the full game loads it. */
'use strict';
function makeSave() {
  const KEY = 'street-racer-64-demo'; let bytes = null; const heard = [];
  const store = () => { try { let s = ''; for (const b of bytes) s += String.fromCharCode(b); localStorage.setItem(KEY, btoa(s)); return true; } catch (e) { return false; } };
  return {
    load(to) { try { const s = atob(localStorage.getItem(KEY) || ''); if (s.length === to.length) for (let k = 0; k < s.length; k++) to[k] = s.charCodeAt(k); } catch (e) { } bytes = to.slice(); },
    store(b) { bytes = b; store(); heard.forEach(f => f()); },
    any() { return !!bytes && [4096, 8192, 12288, 20480].some(k => bytes[k] === 0x53 && bytes[k + 1] === 0x52); },
    onstore(f) { heard.push(f); },
    /* one block with every kind of save memory a cartridge can have, the chip's 32 KB at 0x20800 and each word of four bytes turned round: how the emulator cores store them */
    file() { const all = new Uint8Array(0x48800); for (let k = 0; k < bytes.length; k++) all[0x20800 + (k ^ 3)] = bytes[k]; return new Blob([all], { type: 'application/octet-stream' }); }
  };
}
