/* Loads the game, starts it on a click and minds the page around it. */
'use strict';
(async () => {
  const FULL = 'https://xenocide21.itch.io/street-racer-64', SAVE = 'street_racing_64.srm';
  const $ = id => document.getElementById(id), canvas = $('screen'), ask = new URLSearchParams(location.search);
  const say = s => { $('status').textContent = s; };
  /* for tests: ?step stops the clock, and window.steps pictures are drawn, each a 30th of a second after the last */
  if (ask.has('step')) { let clock = 0; window.steps = 0; performance.now = () => clock; window.tick = () => { clock += 1000 / 30; }; }
  const gl = makeGL(canvas); if (!gl) { say('This browser cannot show the game: WebGL 2 is off or missing.'); return; }
  const audio = makeAudio(), input = makeInput(), save = makeSave();
  let due = 0, module = null, asleep = false, playing = false; const fast = ask.has('fast');
  const shop = () => { const w = window.open(FULL, '_blank'); if (w) w.opener = null; };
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
    stopped(why) { console.error(why); playing = false; audio.mute(true); $('stopped').hidden = false; $('why').textContent = why; },
    /* the page of the demo that offers the full game is on the screen: a real link over its button, and A opens it, too */
    offer(on) { $('offer').hidden = !on; if (on) wake(); },
    download() { if (!touch.shown) shop(); },
    print: s => console.log(s), printErr: s => console.warn(s)
  };
  /* the game waits while the page is out of sight or one of the page's own windows is open */
  const rest = () => { asleep = document.hidden || !!document.querySelector('dialog[open]'); audio.sleep(asleep); };
  document.addEventListener('visibilitychange', rest);

  /* the page's own buttons go away while nobody moves the mouse */
  let away = 0; const wake = () => { $('stage').classList.remove('away'); clearTimeout(away); away = setTimeout(() => { if (playing && !document.querySelector('dialog[open]') && $('offer').hidden) $('stage').classList.add('away'); }, 2500); };
  for (const e of ['pointermove', 'pointerdown', 'focusin']) addEventListener(e, wake); wake();
  document.querySelectorAll('[data-full]').forEach(a => { a.href = FULL; });
  /* the buttons on a touch screen: from the start where a finger is the way to point, elsewhere from the first touch of the picture, until a key or a gamepad is used */
  const nav = $('bar-top'), touch = makeTouch(input, $('stage'), {
    playing: () => playing,
    offer: () => !$('offer').hidden, chosen: shop,          /* here, for a phone opens a new page only while a finger is being lifted */
    shown(is) { if (is) $('more').querySelector('p').after(nav); else { if ($('more').open) $('more').close(); $('stage').append(nav); } $('b-more').hidden = !is; document.querySelectorAll('.for-keys').forEach(e => { e.hidden = is; }); document.querySelectorAll('.for-touch').forEach(e => { e.hidden = !is; }); }
  });
  const finger = navigator.maxTouchPoints > 0 && matchMedia('(pointer: coarse)').matches; if (finger) { input.begin(3); touch.show(true); }
  const open = id => { $(id).showModal(); rest(); };
  document.querySelectorAll('dialog').forEach(d => { d.addEventListener('close', () => { rest(); canvas.focus(); }); d.querySelector('[data-close]').onclick = () => d.close(); });
  $('b-more').onclick = () => open('more'); $('b-keys').onclick = () => open('keys');
  $('b-save').onclick = () => { const any = save.any(); $('saves-none').hidden = any; $('saves-some').hidden = !any; open('saves'); };
  $('save-download').onclick = () => { const a = document.createElement('a'); a.href = URL.createObjectURL(save.file()); a.download = SAVE; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 10000); };
  let quiet = false; $('b-sound').onclick = () => { quiet = !quiet; audio.mute(quiet); $('b-sound').textContent = quiet ? 'Sound off' : 'Sound on'; $('b-sound').setAttribute('aria-pressed', quiet); canvas.focus(); };
  const screen = $('b-screen'); if (!document.fullscreenEnabled) screen.hidden = true;
  screen.onclick = async () => { try { if (document.fullscreenElement) await document.exitFullscreen(); else { await $('stage').requestFullscreen(); if (navigator.keyboard && navigator.keyboard.lock) await navigator.keyboard.lock(['Escape']); } } catch (e) { } canvas.focus(); };
  document.addEventListener('fullscreenchange', () => { screen.textContent = document.fullscreenElement ? 'Leave full screen' : 'Full screen'; });
  /* a phone has no room to give away: full screen and on its side, where the browser lets a page do so and nobody else has done it already */
  async function fill() { try { if (document.fullscreenEnabled && !document.fullscreenElement && Math.min(innerWidth, innerHeight) < Math.min(window.screen.width, window.screen.height) * .95) await $('stage').requestFullscreen(); await window.screen.orientation.lock('landscape'); } catch (e) { } }
  $('reload').onclick = () => location.reload();

  async function fetched(url, progress) {
    const r = await fetch(url); if (!r.ok) throw new Error(url + ': ' + r.status); const parts = [], reader = r.body.getReader(); let n = 0;
    for (;;) { const { done, value } = await reader.read(); if (done) break; parts.push(value); n += value.length; progress(n); }
    return new Blob(parts);
  }
  try {
    const all = +document.body.dataset.size || 6e6, blob = await fetched('game.pack', n => { $('bar').style.width = Math.min(100, n / all * 100) + '%'; });
    /* some hosts, itch.io among them, see that the file is a gzip and label it so: then the browser has unpacked it already */
    const head = new Uint8Array(await blob.slice(0, 2).arrayBuffer()), zipped = head[0] === 0x1f && head[1] === 0x8b;
    const pack = new Uint8Array(await (zipped ? new Response(blob.stream().pipeThrough(new DecompressionStream('gzip'))) : blob).arrayBuffer());
    module = await StreetRacer(M); window.HEAPU8 = module.HEAPU8; const at = module._malloc(pack.length + 16) + 15 & ~15; module.HEAPU8.set(pack, at); module._web_pack(at);
  } catch (e) { console.error(e); say('The game could not be loaded. Please reload the page. (' + String(e && e.message || e).slice(0, 80) + ')'); return; }
  $('loading').hidden = true; $('play').hidden = false; $('play').focus(); window.game = { module, gl, audio, input, save };
  const go = () => { $('play').removeEventListener('click', go); audio.start(); $('start').hidden = true; playing = true; wake(); canvas.focus(); touch.started(); if (touch.shown) fill(); module.callMain([]); };
  $('play').addEventListener('click', go); if (ask.has('go')) go();
  for (const e of ['pointerdown', 'pointerup', 'touchend', 'keydown']) addEventListener(e, () => { if ($('start').hidden) audio.start(); });
})();
