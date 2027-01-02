/* Starts the game and stands between it and the computer: the picture's settings, pacing, input, saves, NetCart, recording. */
'use strict';
(async () => {
  const $ = id => document.getElementById(id), canvas = $('screen'), ask = new URLSearchParams(location.search), start = host.start, settings = JSON.parse(JSON.stringify(start.settings)); let saving = 0;
  const keepSettings = () => { clearTimeout(saving); saving = setTimeout(() => host.saveSettings(settings), 300); };
  addEventListener('unhandledrejection', e => console.error('page: ' + (e.reason && e.reason.stack || e.reason))); addEventListener('error', e => console.error('page: ' + (e.error && e.error.stack || e.message)));
  /* for tests: ?step stops the clock, and window.steps pictures are drawn */
  const real = performance.now.bind(performance); if (ask.has('step')) { let clock = 0; window.steps = 0; performance.now = () => clock; window.tick = () => { clock += 1000 / +(ask.get('step') || 60); }; }
  if (navigator.usb) { const x = new window.NetCartXid.XidPads(navigator.usb), own = navigator.getGamepads.bind(navigator); navigator.getGamepads = () => { const more = x.list(); return more.length ? [...own(), ...more] : own(); }; }
  const note = (text, ms = 4000) => { const n = $('note'); n.textContent = text; n.hidden = false; clearTimeout(note.t); note.t = setTimeout(() => { n.hidden = true; }, ms); };

  const gl = makeGL(canvas); if (!gl) { $('status').textContent = 'The picture cannot be drawn: WebGL 2 is missing on this computer.'; return; }
  const renderer = gl.name(), soft = /swiftshader|llvmpipe|softpipe|software|basic render/i.test(renderer), few = (navigator.hardwareConcurrency || 4) < 5; console.log(`drawn by ${renderer}, ${navigator.hardwareConcurrency} threads`);

  /* ---- how finely the picture is drawn */
  const LEVELS = [{ lines: 240, ss: 1, aa: 1, aniso: 1, fps: 30, detail: 30 }, { lines: 360, ss: 1, aa: 1, aniso: 1, fps: 30, detail: 75 }, { lines: 480, ss: 1, aa: 1, aniso: 2, fps: 60, detail: 75 }, { lines: 720, ss: 1, aa: 1, aniso: 4, fps: 60, detail: 100 }, { lines: 1080, ss: 1, aa: 4, aniso: 8, fps: 60, detail: 100 }, { lines: 0, ss: 1.5, aa: 4, aniso: 16, fps: 60, detail: 150 }];
  const auto = () => (settings.level === null || settings.level === undefined ? soft ? few ? 0 : 1 : 4 : settings.level), OWN = ['lines', 'ss', 'aa', 'aniso', 'fps', 'detail'];
  const quality = {
    names: ['Lowest', 'Low', 'Medium low', 'Medium', 'High', 'Very high'], renderer, level: auto,
    now: () => (settings.quality === 'own' ? { aniso: 8, ...settings } : LEVELS[settings.quality === 'auto' ? auto() : settings.quality]),
    choose(v) { if (v === 'own') quality.own({}); else set({ quality: v, ...(v === 'auto' ? { level: null } : {}) }); },
    own(to) { const now = quality.now(), all = {}; for (const k of OWN) all[k] = now[k]; set({ ...all, ...to, quality: 'own' }); }
  };
  let module = null, wide = 1, shape = 0;
  function apply() {
    const q = quality.now(), k = devicePixelRatio || 1, ww = Math.max(1, innerWidth * k), wh = Math.max(1, innerHeight * k);
    const aspect = settings.wide === '4:3' ? 4 / 3 : settings.wide === '16:9' ? 16 / 9 : Math.min(21.5 / 9, Math.max(4 / 3, ww / wh)); wide = aspect * 3 / 4;
    const h = Math.min(wh, ww / aspect), w = h * aspect, screen = Math.max(240, Math.round(h)), lines = Math.round(Math.min(q.lines || screen, screen) * q.ss);
    canvas.style.width = `${w / k}px`; canvas.style.height = `${h / k}px`;
    const hd = settings.hdTextures && !settings.original;
    gl.set({ lines, wide, samples: q.aa > 1 ? q.aa : 0, aniso: q.aniso, hd, night: hd && settings.nightLighting, edges: settings.edgeFilter, original: settings.original, smooth: settings.smooth }); const [W, H] = gl.size;
    /* drawn with fewer lines than the window has, the window's own scaling does the rest */
    const cw = Math.min(Math.round(w), Math.max(W, 1)), ch = Math.min(Math.round(h), H); if (canvas.width !== cw || canvas.height !== ch) { canvas.width = cw; canvas.height = ch; } gl.show();
    if (module) { module._web_look(wide, settings.original ? 0 : 1); module._pc_set(q.fps, q.detail); }
  }
  const set = to => { Object.assign(settings, to); keepSettings(); apply(); };
  addEventListener('resize', () => { clearTimeout(shape); shape = setTimeout(apply, 120); });
  document.documentElement.dataset.full = settings.full ? '1' : ''; host.onFullscreen(on => { document.documentElement.dataset.full = on ? '1' : ''; settings.full = on; keepSettings(); if (panel.open === 'Picture') panel.again(); });
  /* "Automatic" goes a step lower when the pictures come too late for a while: not for a moment's loading */
  let since = 0, pictures = 0, late = 0; const rate = { shown: 0 };
  function watch(now, ms) {
    const gap = now - watch.last; watch.last = now; if (gap > 250 || document.hidden) { since = now; pictures = 0; return; } pictures++;
    if (now - since < 3000) return; const is = (now - since) / pictures; rate.shown = 1000 / is; since = now; pictures = 0;
    if (settings.quality !== 'auto' || window.tick || panel.open) { late = 0; return; } late = is > Math.max(ms, 8) * 1.15 ? late + 1 : 0;
    if (late >= 2 && auto() > 0) { late = 0; const to = auto() - 1; set({ level: to }); console.log(`${rate.shown.toFixed(1)} pictures a second: quality now ${quality.names[to]}`); }
  }

  /* ---- keys */
  const input = makeInput(), KEYS = input.KEYS, FIRST = { ...KEYS };
  const ACTIONS = [['left', 'Steer left', 'ArrowLeft'], ['right', 'Steer right', 'ArrowRight'], ['up', 'Gas', 'ArrowUp'], ['down', 'Brake, reverse', 'ArrowDown'], ['brake', 'Handbrake, shift up in drag races', 'Space'], ['nitro', 'Nitrous', 'ShiftLeft'], ['view', 'Camera', 'KeyV'], ['behind', 'Look back', 'KeyC'], ['act', 'Enter a place, challenge a rival', 'KeyE'], ['map', 'City map', 'KeyM'], ['trial', 'Time trial at a race', 'KeyF'], ['horn', 'Horn', 'KeyH'], ['stereo', 'Stereo', 'KeyT'], ['r', 'R', 'KeyR'], ['z', 'Z', 'KeyZ'], ['pause', 'Pause', 'KeyP'], ['ok', 'Choose', 'Enter']];
  const keyName = c => c.replace(/^Key|^Digit/, '').replace(/^Arrow(.*)/, '$1 arrow').replace(/^Numpad(.*)/, 'Keypad $1').replace(/^Shift(.*)/, '$1 Shift').replace(/^Control(.*)/, '$1 Ctrl').replace(/([a-z])([A-Z])/g, '$1 $2');
  function useKeys() { for (const c in KEYS) delete KEYS[c]; Object.assign(KEYS, FIRST); for (const [id, , first] of ACTIONS) if (settings.keys[id]) delete KEYS[first]; for (const [id, , first] of ACTIONS) if (settings.keys[id]) KEYS[settings.keys[id]] = FIRST[first]; }
  const keys = { list: () => ACTIONS.map(([id, name, first]) => ({ id, name, key: keyName(settings.keys[id] || first) })), set(id, code) { for (const k in settings.keys) if (settings.keys[k] === code) delete settings.keys[k]; settings.keys[id] = code; keepSettings(); useKeys(); }, reset() { settings.keys = {}; keepSettings(); useKeys(); } }; useKeys();
  let press = 0;         /* a key for the game, from the page */
  const pads = { ...input, read(heap, at) { input.read(heap, at); if (panel.open) for (let k = 1; k < 9; k++) heap[at + k] = 0; else if (press) { heap[at] = 1; heap[at + 1] |= press; heap[at + 9] = 1; heap[at + 10] = 0; press = 0; } }, rumble(a, b) { input.rumble(panel.open ? 0 : a, panel.open ? 0 : b); } };

  /* ---- the mouse */
  const mouse = { x: -1, y: -1, moved: 0, l: 0, r: 0, w: 0, inside: 0 }; let far = 0, still = 0, menu = true; window.mouse = mouse;
  const place = e => { const r = canvas.getBoundingClientRect(); mouse.x = (e.clientX - r.left) / r.width * 320 * wide - 160 * (wide - 1); mouse.y = (e.clientY - r.top) / r.height * 240; mouse.inside = e.clientX >= r.left && e.clientX < r.right && e.clientY >= r.top && e.clientY < r.bottom ? 1 : 0; };
  const awake = () => { document.body.classList.remove('still'); clearTimeout(still); still = setTimeout(() => { if (!panel.open) document.body.classList.add('still'); }, menu ? 4000 : 1200); };
  addEventListener('pointermove', e => { place(e); if (panel.open) return; mouse.moved = 1; far += Math.abs(e.movementX) + Math.abs(e.movementY); if (far > 6) { far = 0; input.begin(1); awake(); } });
  canvas.addEventListener('pointerdown', e => { place(e); if (e.button === 0) mouse.l = 1; if (e.button === 2) mouse.r = 1; input.begin(1); awake(); }); addEventListener('contextmenu', e => e.preventDefault());
  addEventListener('wheel', e => { if (!panel.open) mouse.w = Math.sign(e.deltaY); }, { passive: true }); document.addEventListener('pointerleave', () => { mouse.inside = 0; });

  /* ---- sound */
  const speaker = makeAudio(), audio = { ...speaker, push(mix, n) { recorder.sound(mix, n, speaker.waiting()); const v = settings.quiet || panel.open === 'Recordings' ? 0 : settings.volume; if (v < 1) for (let k = 0; k < n * 2; k++) mix[k] *= v; speaker.push(mix, n); } };

  /* ---- recording */
  const recorder = makeRecorder(gl, { say: note, settings, soft, changed() { $('mark').hidden = !recorder.recording; $('mark').textContent = recorder.time(recorder.seconds); } });
  const recordings = makeRecordings({ box: () => $('body'), folder: () => settings.dir, busy: () => recorder.file, volume: () => (settings.quiet ? 0 : settings.volume), time: recorder.time });

  /* ---- NetCart: what the cartridge would do, and the hub's address */
  let esp = null, link = { on: false }, told = '', state = null;
  const radio = { attach: (a, e) => host.net.attach(a, (from, bytes) => e.onDatagram(from, bytes, performance.now())), advertise: (a, r) => host.net.advertise(a, r), scan: a => host.net.scan(a), send: (a, b, bytes) => host.net.send(a, b, bytes) };
  const net = {
    async begin(address, port, more) {
      net.stop(); link = { on: true, address, port, addresses: [], ...more }; if (!settings.mac) { const m = crypto.getRandomValues(new Uint8Array(6)); m[0] = m[0] & 0xfc | 2; settings.mac = [...m]; keepSettings(); }
      try { await host.net.open(address, port); esp = new NetCartESP32({ Module: module, medium: radio, mac: settings.mac, name: settings.name || 'PLAYER', log: t => console.log('netcart: ' + t) }); } catch (e) { link = { on: false, error: `No connection: ${e.message}` }; }
    },
    async host() { const r = await host.net.host(settings.port); if (r.error) { link = { on: false, error: r.error }; panel.again(); return; } await net.begin('127.0.0.1', settings.port, { hosting: true, addresses: (await host.net.addresses()).map(a => a.address) }); panel.again(); },
    async join(text) {
      const t = text.trim(), m = /^([^\s:]+)(?::(\d+))?$/.exec(t); if (!m) { link = { on: false, error: 'Enter the address of the host first.' }; panel.again(); return; } set({ address: t, recent: [t, ...settings.recent.filter(a => a !== t)].slice(0, 4) }); await net.begin(m[1], +m[2] || settings.port, { address: t }); panel.again();
    },
    stop() { if (esp) { try { esp.leave(); esp.tick(performance.now()); } catch (e) { console.error(e); } esp = null; host.net.close(); } if (link.hosting) host.net.stopHost(); link = { on: false }; state = null; panel.open === 'NetCart' && panel.again(); },
    state: () => ({ ...link, connected: !!(state && state.connected), full: !!(state && state.full), rtt: state ? Math.round(state.rtt) : 0 }),
    changed() { state = esp ? host.net.state() : null; const s = net.state(), now = JSON.stringify([s.on, s.connected, s.full, s.error, s.rtt >> 3]); if (now === told) return false; told = now; return true; },
    /* from "NETCART" in the title menu: the line is still chosen there */
    go() { panel.close(); if (net.wanted) press = 16; net.wanted = false; }
  };

  const panel = makePanel({ settings, set, recorder, recordings, net, keys, quality, note, closed() { canvas.focus(); nav.forget(); awake(); } });
  const nav = makeNav({ root: () => (panel.open ? panel.el : null), back: () => panel.back(), tab: d => panel.tab(d), busy: () => panel.waiting });
  addEventListener('keydown', e => {
    if (panel.waiting) return; const k = e.code; if (k === 'F11' || (k === 'Enter' && e.altKey)) host.fullscreen(); else if (e.repeat) return; else if (k === 'F8') recorder.clip(); else if (k === 'F9') recorder.toggle(); else if (k === 'F10') { if (panel.open) panel.close(); else panel.show('Picture'); } else return; e.preventDefault();
  });
  /* the right stick pressed: at once let go keeps a clip, held records */
  let stick = 0; function rightStick() { let on = false; try { for (const p of navigator.getGamepads()) if (p && p.connected && p.mapping === 'standard' && p.buttons[11] && p.buttons[11].pressed) on = true; } catch (e) { } const now = real(); if (on && !stick) stick = now; else if (on && stick > 0 && now - stick > 600) { stick = -1; recorder.toggle(); } else if (!on) { if (stick > 0) recorder.clip(); stick = 0; } }

  let due = 0; const PAGES = ['Picture', 'Recordings', 'NetCart'];
  const M = {
    gl, audio, input: pads, canvas, print: s => console.log(s), printErr: s => console.warn(s),
    save: { load(to) { if (start.save) to.set(start.save); }, store(b) { host.storeGame(b); } },
    font(id, name, size, w, h, c) { const cells = []; for (let k = 0; k < c.length; k += 3) cells.push({ s: String.fromCodePoint(c[k]), x: c[k + 1], y: c[k + 2] }); gl.font({ id, face: /big|head|Stencil/i.test(name) ? 'Stencil' : 'Pixel', size, w, h, cells }); },
    better(id, name) { if (/\/logo\./.test(name)) M.logo.then(b => gl.better(id, b)); else gl.sprite(id, name); },
    turn(ms) {
      recorder.picture(); if (esp) esp.tick(performance.now()); nav.poll(); rightStick();
      return new Promise(done => {
        if (window.tick) { const wait = () => { if (window.steps > 0) { window.steps--; window.tick(); done(); } else setTimeout(wait, 1); }; wait(); return; }
        if (ask.has('fast')) { setTimeout(done, 0); return; }
        /* a window that is out of sight gets no beat from the screen, but the others in a race must not wait for it */
        let over = false, t = 0; const go = now => { if (over) return; over = true; clearTimeout(t); watch(now, ms); done(); }, step = now => { if (over) return; if (now < due - 4) { requestAnimationFrame(step); return; } due = now - due > ms * 2 ? now + ms : due + ms; go(now); }; t = setTimeout(() => go(real()), 200); requestAnimationFrame(step);
      });
    },
    stopped(why) { console.error(why); audio.mute(true); $('stopped').hidden = false; $('why').textContent = why; },
    host: {
      mouse(h, at) { const m = mouse; h[at] = m.x; h[at + 1] = m.y; h[at + 2] = panel.open ? 0 : m.moved; h[at + 3] = m.l; h[at + 4] = m.r; h[at + 5] = m.w; h[at + 6] = panel.open ? 0 : m.inside; m.moved = m.l = m.r = m.w = 0; },
      cursor(over, inMenu) { document.body.classList.toggle('over', over && !panel.open); if (inMenu !== menu) { menu = inMenu; awake(); } },
      page(which) { net.wanted = PAGES[which] === 'NetCart'; if (net.wanted) state = esp ? host.net.state() : null; setTimeout(() => panel.show(PAGES[which]), 0); },
      quit() { host.saveSettings(settings).then(() => recorder.end()).then(() => host.quit()); },
      connected() { state = esp ? host.net.state() : null; return !!(state && state.connected); }
    }
  };
  $('reload').onclick = () => host.restart(settings); addEventListener('beforeunload', () => { host.saveSettings(settings); });
  try {
    M.logo = fetch('logo.png').then(r => r.blob()).then(b => createImageBitmap(b, { premultiplyAlpha: 'none' })); M.logo.catch(() => { });
    await Promise.all([document.fonts.load('20px Pixel'), document.fonts.load('20px Stencil')]); apply();
    let blob;
    try {
      blob = await (await fetch('game.pack')).blob();
    } catch (error) {
      if (!host.bundledGame) throw error;
      const assets = await host.bundledGame();
      blob = new Blob([assets.pack]);
      M.wasmBinary = assets.wasm;
    }
    $('bar').style.width = '40%'; const source = new Uint8Array(await new Response(blob.stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer()); $('bar').style.width = '75%';
    bridgeSteel(source);
    const pack = hdWheels(streetBeds(source), settings.roundWheels);
    module = await StreetRacer(M); window.HEAPU8 = module.HEAPU8; const at = module._malloc(pack.length + 16) + 15 & ~15; module.HEAPU8.set(pack, at); module._web_pack(at);
  } catch (e) { console.error(e); $('status').textContent = `The game could not be loaded: ${String(e && e.message || e).slice(0, 120)}`; return; }
  apply(); $('loading').remove(); window.game = { module, gl, audio, input, recorder, panel, net, settings, quality, rate, get esp() { return esp; } }; canvas.focus(); awake(); audio.start(); for (const e of ['pointerdown', 'keydown']) addEventListener(e, () => audio.start());
  if (start.other) note('You have a save in NetCart Desktop. F10, Save file brings it in.', 9000);
  recorder.again(); module.callMain([]);
})();
