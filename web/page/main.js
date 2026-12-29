/* Loads the game, starts it on a click and minds the page around it. */
'use strict';
(async () => {
  const $ = id => document.getElementById(id), canvas = $('screen'), ask = new URLSearchParams(location.search);
  const say = s => { $('status').textContent = s; };
  /* for tests: ?step stops the clock, and window.steps pictures are drawn, each a 30th of a second after the last */
  if (ask.has('step')) { let clock = 0; window.steps = 0; performance.now = () => clock; window.tick = () => { clock += 1000 / 30; }; }
  const gl = makeGL(canvas); if (!gl) { say('This browser cannot show the game: WebGL 2 is off or missing.'); return; }
  const audio = makeAudio(), input = makeInput(), save = makeSave();
  let due = 0, module = null, asleep = false; const fast = ask.has('fast');
  const M = {
    gl, audio, input, save, canvas,
    /* a picture each 30th of a second, set to the screen's own beat */
    turn(ms) {
      return new Promise(done => {
        if (window.tick) { const wait = () => { if (window.steps > 0) { window.steps--; window.tick(); done(); } else setTimeout(wait, 1); }; if (window.steps > 0) wait(); else setTimeout(wait, 1); return; }
        if (fast) { setTimeout(done, 0); return; }
        const step = now => { if (asleep || now < due - 4) { requestAnimationFrame(step); return; } due = now - due > ms * 2 ? now + ms : due + ms; done(); }; requestAnimationFrame(step);
      });
    },
    stopped(why) { console.error(why); $('stopped').hidden = false; $('why').textContent = why; },
    print: s => console.log(s), printErr: s => console.warn(s)
  };
  document.addEventListener('visibilitychange', () => { asleep = document.hidden; audio.sleep(asleep); });

  async function fetched(url, progress) {
    const r = await fetch(url); if (!r.ok) throw new Error(url + ': ' + r.status); const parts = [], reader = r.body.getReader(); let n = 0;
    for (;;) { const { done, value } = await reader.read(); if (done) break; parts.push(value); n += value.length; progress(n); }
    return new Blob(parts);
  }
  try {
    const all = +document.body.dataset.size || 6e6, blob = await fetched('game.pack', n => { $('bar').style.width = Math.min(100, n / all * 100) + '%'; });
    const pack = new Uint8Array(await new Response(blob.stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
    module = await StreetRacer(M); window.HEAPU8 = module.HEAPU8; const at = module._malloc(pack.length + 16) + 15 & ~15; module.HEAPU8.set(pack, at); module._web_pack(at);
  } catch (e) { console.error(e); say('The game could not be loaded. Please reload the page.'); return; }
  $('loading').hidden = true; $('play').hidden = false; $('play').focus(); window.game = { module, gl, audio, input, save };
  const go = () => { $('play').removeEventListener('click', go); audio.start(); $('start').hidden = true; canvas.focus(); module.callMain([]); };
  $('play').addEventListener('click', go); if (ask.has('go')) go();
  for (const e of ['pointerdown', 'keydown']) addEventListener(e, () => { if ($('start').hidden) audio.start(); });
})();
