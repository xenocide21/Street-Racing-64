/* The save chip's 32 KB, kept by the browser. As a file they are what NetCart Desktop and flash cartridges call an .srm: the full game loads them. */
'use strict';
function makeSave() {
  const KEY = 'street-racer-64-demo'; let bytes = null; const heard = [];
  const store = () => { try { let s = ''; for (const b of bytes) s += String.fromCharCode(b); localStorage.setItem(KEY, btoa(s)); return true; } catch (e) { return false; } };
  return {
    load(to) { try { const s = atob(localStorage.getItem(KEY) || ''); if (s.length === to.length) for (let k = 0; k < s.length; k++) to[k] = s.charCodeAt(k); } catch (e) { } bytes = to.slice(); },
    store(b) { bytes = b; store(); heard.forEach(f => f()); },
    any() { return !!bytes && [4096, 8192].some(k => bytes[k] === 0x53 && bytes[k + 1] === 0x52); },
    onstore(f) { heard.push(f); },
    file() { return new Blob([bytes], { type: 'application/octet-stream' }); }
  };
}
