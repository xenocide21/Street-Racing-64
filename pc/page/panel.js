/* The pages over the game: picture, sound, keys, NetCart, recording, recordings, the save file. */
'use strict';
function makePanel({ settings, set, reset, recorder, recordings, net, keys, quality, note, closed }) {
  const $ = id => document.getElementById(id), panel = $('panel'), body = $('body'), tabs = $('tabs'), help = $('help'), TABS = ['Picture', 'Sound', 'Keys', 'NetCart', 'Recording', 'Recordings', 'Save file']; let open = null, waiting = null, timer = 0;
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
  const about = (e, text) => { if (text) { e.addEventListener('focus', () => { help.textContent = text; }); e.addEventListener('pointerenter', () => { help.textContent = text; }); } return e; };
  let rows = null;
  const head = t => rows.append(el('h3', '', t)), text = t => { const p = el('p', 'text', t); rows.append(p); return p; };
  /* options: [value, name]...; a click on the left part goes back */
  function choice(name, options, get, put, hint) {
    const b = about(el('button', 'row'), hint), v = el('span', 'value'), t = el('b'); v.append(el('i', '', '‹'), t, el('i', '', '›')); b.append(el('span', '', name), v); b.dataset.choice = '1';
    const at = () => { const now = get(); let k = options.findIndex(o => o[0] === now); if (k < 0) k = 0; return k; }, show = () => { t.textContent = options[at()][1]; }, turn = d => { put(options[(at() + d + options.length) % options.length][0]); b.isConnected && show(); };
    b.addEventListener('click', e => { const r = v.getBoundingClientRect(); turn(e.detail && e.clientX > r.left && e.clientX < r.left + r.width / 3 ? -1 : 1); }); b.addEventListener('turn', e => turn(e.detail)); show(); rows.append(b); return b;
  }
  const onoff = [[false, 'Off'], [true, 'On']], key = (name, k, options, hint) => choice(name, options, () => settings[k], v => set({ [k]: v }), hint);
  function action(name, f, hint) { const b = about(el('button', 'row do', name), hint); b.onclick = f; rows.append(b); return b; }
  function field(name, value, put, hint, max = 60) { const l = el('label', 'row'), i = about(el('input'), hint); i.type = 'text'; i.value = value; i.maxLength = max; i.spellcheck = false; i.onchange = () => put(i.value.trim(), i); l.append(el('span', '', name), i); rows.append(l); return i; }
  const big = (name, f, cls = 'big') => { const b = el('button', cls, name); b.onclick = f; return b; };

  const PAGES = {
    Picture() {
      choice('Quality', [...['auto', ...quality.names.keys()].map(k => [k, k === 'auto' ? `Automatic (${quality.names[quality.level()]})` : quality.names[k]]), ['own', 'My own']], () => settings.quality, v => { quality.choose(v); again(); }, 'Automatic begins with what your computer should manage, and goes lower by itself if the game does not run evenly. Changing anything below makes it your own.');
      const own = (name, k, options, hint) => choice(name, options, () => quality.now()[k], v => { quality.own({ [k]: v }); if (settings.quality === 'own') { const q = body.querySelector('.row b'); if (q) q.textContent = 'My own'; } }, hint);
      own('Resolution', 'lines', [[240, '240 lines'], [360, '360 lines'], [480, '480 lines'], [600, '600 lines'], [720, '720 lines'], [900, '900 lines'], [1080, '1080 lines'], [1440, '1440 lines'], [2160, '2160 lines'], [0, 'As the screen']], 'How finely the picture is drawn. Fewer lines need less of the graphics card.');
      own('Supersampling', 'ss', [[1, 'Off'], [1.5, '1.5 times'], [2, '2 times'], [3, '3 times']], 'Draws the picture larger than it is shown and shrinks it: the smoothest picture there is, and the most work.');
      own('Smooth edges (MSAA)', 'aa', [[1, 'Off'], [2, '2x'], [4, '4x'], [8, '8x']], 'Smooths the edges of cars and buildings. Much cheaper than supersampling.');
      own('Frame rate', 'fps', [[30, '30 pictures a second'], [60, '60 pictures a second'], [120, '120 pictures a second'], [0, 'As the screen']], 'The game runs at the same speed with each of them. 30 is what the N64 shows.');
      own('Texture filter', 'aniso', [[1, 'Simple'], [2, '2x'], [4, '4x'], [8, '8x'], [16, '16x']], 'Keeps roads and walls clear when you look along them.');
      own('Detail in the distance', 'detail', [[30, 'Least'], [50, 'Half'], [75, 'Less'], [100, 'As on the N64'], [150, 'More'], [200, 'Most']], 'How much of the city, traffic and trees is drawn far away.');
      head('Look');
      key('Width', 'wide', [['fill', 'Fill the window'], ['16:9', '16:9'], ['4:3', '4:3, as on the N64']], 'A wide picture shows more of the road to the left and right.');
      key('Texture pack', 'hdTextures', [[false, 'Original'], [true, 'HD']], 'HD adds detail to streets, buildings, signs and cars. N64 look always uses original textures.');
      key('HD lighting', 'nightLighting', onoff, 'Wet reflections, paint highlights and light bloom. Requires HD textures with N64 look off.');
      key('HD edge smoothing', 'edgeFilter', onoff, 'Softens jagged outlines in HD. Supersampling takes over above screen resolution.');
      key('Round wheels (restart)', 'roundWheels', onoff, 'Reopen the game to change wheel geometry. Works independently of texture pack and N64 look.');
      key('Smooth textures', 'smooth', onoff, 'Off: the pixels of the textures are square.');
      key('N64 look', 'original', onoff, 'Draws 240 lines the way the N64 does, with its colours and its dots. Resolution and supersampling rest meanwhile.');
      choice('Full screen', onoff, () => document.documentElement.dataset.full === '1', v => host.fullscreen(v), 'F11 does the same.');
      head('If the picture has faults');
      choice('Drawn by', [['auto', 'Automatic'], ['opengl', 'Graphics card, OpenGL'], ['processor', 'The processor']], () => settings.draw, v => set({ draw: v }), `Counts after a restart of the game. Now: ${quality.renderer}`);
      action('Restart the game now', () => host.restart(settings), 'Your progress is saved first.');
    },
    Sound() {
      const l = el('label', 'row'), i = el('input'); i.type = 'range'; i.min = 0; i.max = 100; i.step = 5; i.value = settings.volume * 100; i.oninput = () => set({ volume: i.value / 100 }); l.append(el('span', '', 'Volume'), i); rows.append(l);
      key('Sound', 'quiet', [[false, 'On'], [true, 'Off']]); text('Music, engines and effects have their own volumes in the game, under Options.');
    },
    Keys() {
      text('Choose a line, then press the key you want for it. The arrow keys and WASD steer unless you change them here. Gamepads work without any setting; their layouts are in the game, under Options.');
      for (const k of keys.list()) {
        const b = el('button', 'row'), v = el('span', 'value'), t = el('b', '', k.key); v.append(t); b.append(el('span', '', k.name), v); rows.append(b);
        b.onclick = () => { if (waiting) waiting.end(); t.textContent = 'Press a key'; waiting = { b, end() { waiting = null; again(k.name); }, take(code) { waiting = null; keys.set(k.id, code); again(k.name); } }; }; b.dataset.name = k.name;
      }
      action('Back to the original keys', () => { keys.reset(); again(); }); text('Always the same: F8 clip, F9 record, F10 these pages, F11 full screen.');
    },
    NetCart() {
      const s = net.state(), box = el('div', 'state'); if (s.on) box.classList.add(s.connected ? 'on' : 'off');
      if (s.error) { box.classList.add('bad'); box.textContent = s.error; } else if (!s.on) box.textContent = 'Race with up to four players over the internet or your own network. Players with the N64 version on NetCart Desktop can join, too.';
      else if (s.hosting) { box.append('You are hosting. The others enter your address: '); s.addresses.forEach((a, k) => { if (k) box.append(', '); box.append(el('b', '', a)); }); box.append(`, port ${s.port}. Over the internet they need your public address, and UDP port ${s.port} must be open in your router, or use a VPN such as Tailscale.`); }
      else box.textContent = s.full ? 'This game is full.' : s.connected ? `Connected to ${s.address}, ${s.rtt} ms.` : `Looking for ${s.address} ...`;
      rows.append(box);
      const bar = el('div'); if (s.on) { if (s.connected) bar.append(big('To the lobby', () => net.go())); bar.append(big(s.hosting ? 'Stop hosting' : 'Disconnect', () => net.stop(), 'plain')); } else bar.append(big('Host a game', () => net.host()), big('Join a game', () => net.join(settings.address)));
      rows.append(bar);
      if (!s.on) {
        field('Address of the host', settings.address, (v) => set({ address: v }), 'The address the host tells you, for example 192.168.1.20 or 203.0.113.5:6464.'); for (const a of settings.recent) action(`Join ${a} again`, () => net.join(a));
        field('Your name', settings.name, v => set({ name: v.toUpperCase().replace(/[^ -~]/g, '').slice(0, 15) }), 'What the others see in the lobby.', 15); field('Port for hosting', String(settings.port), (v, i) => { const n = +v; if (Number.isInteger(n) && n > 0 && n < 65536) set({ port: n }); i.value = settings.port; }, 'NetCart uses 6464. Everybody must use the same.', 5);
      }
      timer = setTimeout(() => { if (open === 'NetCart' && document.activeElement.type !== 'text' && net.changed()) again(); else watch(); }, 500);
    },
    Recording() {
      text('F9, or holding the right stick, starts and stops a recording. F8, or pressing the right stick once, keeps the last seconds as a clip. The videos are MP4 files, ready to share.');
      choice('Quick capture', [[null, 'Automatic'], [0, 'Off'], [15, 'Last 15 seconds'], [30, 'Last 30 seconds'], [60, 'Last minute'], [120, 'Last 2 minutes']], () => settings.keep, v => { set({ keep: v }); recorder.again(); }, 'Keeps the last moments in memory all the time. Automatic: 30 seconds, where the computer has a video chip for it.');
      action(recorder.recording ? 'Stop the recording' : 'Start a recording', () => { recorder.toggle(); setTimeout(() => open === 'Recording' && again(), 600); });
      head('Folder'); const where = text(''); host.recordDir(settings.dir).then(d => { where.textContent = d; });
      action('Choose another folder', async () => { const d = await host.chooseRecordDir(settings.dir); if (d) { set({ dir: d }); recorder.again(); again(); } }); action('Open the folder', () => host.openRecordDir(settings.dir)); action('Watch the recordings', () => show('Recordings'));
    },
    Recordings() { recordings.list(); },
    'Save file'() {
      text('Your cars, money and progress are one file, the same kind that NetCart Desktop writes for the N64 version. You can take a save from one to the other.');
      const said = el('p', 'text'); action('Bring in a save', async () => { const r = await host.importGame(); if (!r) return; if (r.error) said.textContent = r.error; else { said.textContent = 'The save is in place. The game starts again.'; setTimeout(() => host.restart(settings), 900); } }, 'Replaces the save of this game. The old one stays beside it, with .before at the end of its name.');
      action('Save a copy', async () => { const r = await host.exportGame(); if (r) said.textContent = r.error || `Saved as ${r.file}`; }); rows.append(said);
    }
  };
  const watch = () => { clearTimeout(timer); timer = setTimeout(() => { if (open !== 'NetCart') return; if (document.activeElement.type !== 'text' && net.changed()) again(); else watch(); }, 500); };
  function fill() { clearTimeout(timer); recordings.close(); body.textContent = ''; help.textContent = ''; waiting = null; rows = el('div', 'rows'); if (open !== 'Recordings') body.append(rows); PAGES[open](); for (const b of tabs.children) b.setAttribute('aria-selected', b.textContent === open); }
  /* the same page anew, the highlight where it was */
  function again(name) { if (!open) return; const l = [...body.querySelectorAll('button,input')], k = l.indexOf(document.activeElement), top = body.scrollTop; fill(); body.scrollTop = top; const m = [...body.querySelectorAll('button,input')], to = name ? m.find(e => e.dataset.name === name) : m[k]; if (to) to.focus({ preventScroll: true }); else if (m[0]) m[0].focus({ preventScroll: true }); }
  function show(name) { const was = open; open = name; panel.hidden = false; fill(); body.scrollTop = 0; if (name !== 'Recordings') { const f = body.querySelector('button,input'); if (f) f.focus({ preventScroll: true }); } if (!was) document.body.classList.add('paged'); }
  function close() { if (!open) return; recordings.close(); clearTimeout(timer); open = null; waiting = null; body.textContent = ''; panel.hidden = true; document.body.classList.remove('paged'); closed(); }
  for (const t of TABS) { const b = el('button', '', t); b.setAttribute('role', 'tab'); b.onclick = () => show(t); tabs.append(b); } $('close').onclick = close;
  addEventListener('keydown', e => { if (!waiting) return; e.preventDefault(); e.stopImmediatePropagation(); const w = waiting; if (e.code === 'Escape' || /^F\d+$/.test(e.code)) w.end(); else w.take(e.code); }, true);
  return { show, close, again, get open() { return open; }, get waiting() { return !!waiting; }, tab(d) { show(TABS[(TABS.indexOf(open) + d + TABS.length) % TABS.length]); }, back() { if (open === 'Recordings' && recordings.back()) return; close(); }, el: panel };
}
