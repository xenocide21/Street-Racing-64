#!/usr/bin/env node
/* Builds the browser demo: node web/build.js [--release] [--define NAME[=VALUE]]...    See README.md.
   With --pc: the whole game, for the version for computers. See ../pc/README.md.
   Needs emcc on the path (or EMSDK), LIBDRAGON and TINY3D: the folders of their sources, with libdragon's tools built. */
'use strict';
const fs = require('fs'), path = require('path'), os = require('os'), zlib = require('zlib'), { execFileSync, execFile } = require('child_process');
const root = path.resolve(__dirname, '..'), args = process.argv.slice(2), release = args.includes('--release'), PC = args.includes('--pc'), home = PC ? path.join(root, 'pc') : __dirname, defines = args.flatMap((a, k) => args[k - 1] === '--define' ? ['-D' + a] : []);
const need = (name, probe) => { const d = process.env[name]; if (!d || !fs.existsSync(path.join(d, probe))) { console.error(`${name} must name the folder that has ${probe}`); process.exit(1); } return path.resolve(d); };
const LD = need('LIBDRAGON', 'include/libdragon.h'), T3 = need('TINY3D', 'src/t3d/t3d.h'), emcc = process.env.EMSDK ? path.join(process.env.EMSDK, 'upstream/emscripten/emcc') : 'emcc';
const outAt = args.indexOf('--out'), out = outAt < 0 ? path.join(home, 'build') : path.resolve(args[outAt + 1]), dist = path.join(out, 'dist'), inc = path.join(out, 'inc'); for (const d of ['inc', 'src', 'o', 'tmp', 'gfx', 'audio', 'fonts', 'dist']) fs.mkdirSync(path.join(out, d), { recursive: true });
const write = (f, s) => { if (!fs.existsSync(f) || !fs.readFileSync(f).equals(Buffer.from(s))) fs.writeFileSync(f, s); };       /* only when it changed: the rest is built by age */
const newer = (f, deps) => !fs.existsSync(f) || deps.some(d => fs.statSync(d).mtimeMs > fs.statSync(f).mtimeMs);
const HORNS = fs.existsSync(path.join(root, 'assets/data/horns.bin'));        /* the game has them since 0.26.0 */
/* what is written for the console's chips gets another text; it is an error if that text is not there any more */
const patch = (name, s, list) => { for (const [from, to] of list) { if (!s.includes(from)) throw new Error(`${name}: not found: ${from}`); s = s.split(from).join(to); } return s; };

/* ---- headers: libdragon's and Tiny3D's own, and overlay/ over them */
const HEADERS = {
  'rsp.h': s => s + '\n#undef RSP_WAIT_LOOP\n#define RSP_WAIT_LOOP(ms) for (;;)\n',
  'n64sys.h': s => s + '\n#undef TICKS_READ\n#define TICKS_READ() ((uint32_t)(get_ticks_us() * 46875 / 1000))\n#undef UncachedAddr\n#define UncachedAddr(a) ((void *)(a))\n#undef CachedAddr\n#define CachedAddr(a) ((void *)(a))\n',
  'rdpq_paragraph.h': s => patch('rdpq_paragraph.h', s, [['            uint8_t font_id   : 8;     ///< Font ID\n            uint8_t atlas_id  : 8;     ///< Atlas ID\n            uint8_t style_id  : 8;     ///< Style ID\n            int x             : 12;    ///< Y position\n            int y             : 12;    ///< X position\n            int16_t glyph     : 16;    ///< Glyph index\n',
    '            uint8_t low; uint8_t style_id; uint8_t atlas_id; uint8_t font_id;      /* sort_key, on a little-endian machine */\n            int16_t x, y, glyph;\n'], ['sizeof(rdpq_paragraph_char_t) == 8', 'sizeof(rdpq_paragraph_char_t) == 12']]),
  't3d/t3d.h': s => patch('t3d.h', s, [['rspq_write(T3D_RSP_ID, T3D_CMD_TRI_SYNC, 0);', ''], ['rspq_write(T3D_RSP_ID, T3D_CMD_FOG_STATE, isEnabled ? 0x0B : 0x0C);', 'extern void web_fog(bool on); web_fog(isEnabled);']]),
  'rdpq.h': s => patch('rdpq.h', s, [['    __rdpq_write8(RDPQ_CMD_SET_LOOKUP_ADDRESS, index << 2, PhysicalAddr(rdram_addr));', '    extern void web_lookup(const void *); web_lookup(rdram_addr);']]),
};
const own = new Set(fs.readdirSync(path.join(__dirname, 'overlay')));
for (const [from, to] of [[path.join(LD, 'include'), ''], [path.join(T3, 'src/t3d'), 't3d/']]) {
  fs.mkdirSync(path.join(inc, to), { recursive: true });
  for (const f of fs.readdirSync(from, { recursive: true })) { const at = path.join(from, f), name = to + f; if (!/\.(h|inc)$/.test(f) || own.has(name)) continue; fs.mkdirSync(path.dirname(path.join(inc, name)), { recursive: true }); const s = fs.readFileSync(at, 'utf8'); write(path.join(inc, name), HEADERS[name] ? HEADERS[name](s) : s); }
}
for (const f of own) write(path.join(inc, f), fs.readFileSync(path.join(__dirname, 'overlay', f)));

/* ---- C */
const NEW = fs.readFileSync(path.join(root, 'src/shop.c'), 'utf8').includes('SHOP_HYDRO');        /* 0.26.0's shops, parts and hydraulics */
const SOURCES = { 'opx.c': [['((volatile uint32_t*)0xA4600010)', 'web_pi'], ['((volatile uint32_t*)0xA4600024)', '(web_pi + 4)'], ['#include "opx.h"', '#include "opx.h"\nextern volatile uint32_t web_pi[8];\n#define opx_button_name opx_button_name_of_pad']],
  /* the keyboard's own names for things: it has no stick and no D-pad */
  'front.c': [['    const bool soft = pads_pressure(), analog = pads_analog();\n', `    if (web_keyboard()) {
        static const char *const K[][2] = { { "LEFT, RIGHT", "STEER" }, { "UP", "GAS" }, { "DOWN", "BRAKE / REVERSE" }, { "SPACE", "HANDBRAKE. DRAG RACES: SHIFT UP" }, { "SHIFT", "NITROUS" }, { "V / C", "CAMERA / LOOK BACK" }, { "M", "CITY MAP. THERE, R: CAMPAIGN" }, { "E", "ENTER A PLACE, CHALLENGE A RIVAL" }, { "F", "AT A RACE: ITS TIME TRIAL" },${HORNS ? ' { "H", "HORN" },' : ''} { "T", "STEREO ON OR OFF, IF FITTED" } };
        hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 76, "KEYBOARD"); for (int k = 0; k < COUNT(K); k++) { hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 90 + k * ${HORNS ? 10 : 11}, K[k][0]); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 134, 90 + k * ${HORNS ? 10 : 11}, K[k][1]); }
        return;
    }
    if (web_touch()) {
        static const char *const K[][2] = { { "LEFT THUMB", "STEER: PUT IT DOWN AND SLIDE" }, { "GAS", "GAS" }, { "BRAKE", "BRAKE / REVERSE" }, { "DRIFT", "HANDBRAKE" }, { "SHIFT", "DRAG RACES: THE NEXT GEAR" }, { "NITRO", "NITROUS" }, { "A", "ENTER A PLACE, CHALLENGE A RIVAL" }, { "MAP", "CITY MAP. THERE, R: CAMPAIGN" }, { "CAM / LOOK", "CAMERA / LOOK BACK" }, { "TRIAL", "AT A RACE: ITS TIME TRIAL" }${HORNS ? ', { "HORN", "HORN" }' : ''} };
        hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 76, "TOUCH SCREEN"); for (int k = 0; k < COUNT(K); k++) { hud_text(F_SMALL, S_GOLD, ALIGN_LEFT, 48, 90 + k * 10, K[k][0]); hud_text(F_SMALL, S_WHITE, ALIGN_LEFT, 122, 90 + k * 10, K[k][1]); }
        return;
    }
    const bool soft = pads_pressure(), analog = pads_analog();\n`]],
  'ui.c': [['say(S_GOLD, "D-PAD DOWN:  TIME TRIAL");', 'say(S_GOLD, web_keyboard() ? "F: TIME TRIAL" : web_touch() ? "TRIAL: TIME TRIAL" : "D-PAD DOWN:  TIME TRIAL");']],
  'shop.c': [[NEW ? '"D-PAD UP: ON AND OFF"' : '"D-PAD UP OR OPTIONS: ON OR OFF"', '"TURN IT ON OR OFF IN OPTIONS"'],
    /* what the demo does not sell, on the pages of the looks */
    ['c = price_of(&w[k], o); if (me.rep < r)', 'c = price_of(&w[k], o); if (not_here(k, o)) sprintf(b, "FULL GAME"); else if (me.rep < r)'], ['hud_text(F_SMALL, me.rep >= r && me.cash >= c ?', 'hud_text(F_SMALL, not_here(k, o) ? S_GOLD : me.rep >= r && me.cash >= c ?'],
    ...(NEW ? [['!rows(&n)[k].shade && o > 1)', '!rows(&n)[k].shade && o > first_sold(&rows(&n)[k]))'], ['/* the demo sells', '/* some choices cost nothing: those, and the first that does */\nstatic int first_sold(const row_t *w) { int o = 1; while (o < w->n - 1 && !w->opt[o].price) o++; return o; }\n/* the demo sells'],
      ['shop == SHOP_HYDRO ? pads_text(line, true)', 'shop == SHOP_HYDRO ? web_keyboard() ? "PARKED: HOLD SPACE, ARROWS" : web_touch() ? "PARKED: HOLD DRIFT, STEER" : pads_text(line, true)']] : [])],
  'finds.c': [['STEREO. D-PAD UP, OR", "THE OPTIONS, TURN IT ON OR OFF."', 'STEREO. TURN IT", "ON OR OFF IN THE OPTIONS."']],
  'pads.c': [['{ "C BUTTONS", "R STICK" }', '{ "C BUTTONS", strcmp(pads_name(), "KEYBOARD") ? "R STICK" : "W A S D" }'], ['{ "START:", pads_key(OPX_BTN_START) }, {', '{ "START:", pads_key(OPX_BTN_START) }, { "STICK:", web_keyboard() || web_touch() ? "ARROWS" : "STICK" }, {'], ['int k = 5, len = 0;', 'int k = 6, len = 0;'], ['for (k = 0; k < 5; k++)', 'for (k = 0; k < 6; k++)'], ['if (k < 5) { n += sprintf(out + n, k > 2 ?', 'if (k < 6) { n += sprintf(out + n, k > 3 ?'], ['    out[n] = 0;\n    /* longer', '    out[n] = 0; char *twice = strstr(out, "ENTER: ENTER"); if (twice) memcpy(twice + 7, "GO   ", 5);\n    /* longer']],        /* the keyboard has no stick */
  'main.c': [['        if (photo.on) { photo_step(j, p, dt);', '        web_photo = photo.on;\n        if (photo.on) { photo_step(j, p, dt);']],
  'save.c': [['*(volatile uint32_t *)0xA4600010', '0']] };
const units = [];
/* since 0.26.0 the console gets its materials as bare commands for the RSP; here they are display lists, as before */
if (NEW) Object.assign(SOURCES, {
  /* the arrows are the pedals, too: with the handbrake on they work the hydraulics */
  'main.c': [...SOURCES['main.c'], ['(pedals ? own.handbrake && own.throttle < .1f && own.brake < .1f :', '(pedals ? own.handbrake && (web_keyboard() || (own.throttle < .1f && own.brake < .1f)) :']],
  'hud.c': [['160, 202, dpad ? l :', '160, 202, web_keyboard() ? hydro ? "F: DOORS, HOOD, TRUNK    H: HYDRAULICS" : "F: DOORS, HOOD AND TRUNK" : web_touch() ? hydro ? "DOORS: ALSO HOOD, TRUNK    BOUNCE: HYDRAULICS" : "DOORS: ALSO HOOD AND TRUNK" : dpad ? l :'],
    ['pads_text("STICK: LOOK    C BUTTONS: MOVE", false)', 'web_touch() ? "LEFT THUMB: LOOK    RIGHT THUMB: MOVE" : pads_text("STICK: LOOK    C BUTTONS: MOVE", false)'],
    ['pads_text("R / Z: UP AND DOWN    A: ZOOM", false)', 'web_touch() ? "UP, DOWN: HOW HIGH    A: ZOOM" : pads_text("R / Z: UP AND DOWN    A: ZOOM", false)']],
});
if (fs.readFileSync(path.join(root, 'src/render.c'), 'utf8').includes('cmds_t')) SOURCES['render.c'] = [
  ['typedef volatile uint32_t *cmds_t;', 'typedef rspq_block_t *cmds_t;'],
  ['static cmds_t cmds_begin(void) { rspq_queue_switch(rspq_queue_create()); return rspq_cur_pointer; }', 'static cmds_t cmds_begin(void) { rspq_block_begin(); return NULL; }'],
  ['static void cmds_end(void) { rspq_write(0, 4 /* RET */, 7 << 2); rspq_queue_switch(NULL); }\n', ''],
  ['{ rspq_write(0, 3 /* CALL */, PhysicalAddr(c), 7 << 2); rspq_block_run_rsp(0); }', '{ rspq_block_run(c); }'],
  ['cmds_end(); return c;', '(void)c; return rspq_block_end();'],
];
if (PC) {
  /* the NetCart's registers are those of platform/net.c, and what goes out and comes in through them is turned round there */
  SOURCES['netcart.c'] = [['(*(volatile uint32_t *)0xA4600010 & 3)', '(0)'], ['bool net_send(int dest', 'bool net_send_bytes(int dest'], ['int net_recv(void *buf', 'int net_recv_bytes(void *buf']];
  delete SOURCES['ui.c']; SOURCES['ui.c'] = [['say(S_GOLD, "D-PAD DOWN:  TIME TRIAL");', 'say(S_GOLD, web_keyboard() ? "F: TIME TRIAL" : "D-PAD DOWN:  TIME TRIAL");']];
}
for (const f of fs.readdirSync(path.join(root, 'src')).filter(f => f.endsWith('.c') && ![...(PC ? [] : ['netcart.c']), 'hang.c'].includes(f))) { let at = path.join(root, 'src', f); if (SOURCES[f]) { const to = path.join(out, 'src', f); write(to, patch(f, fs.readFileSync(at, 'utf8'), SOURCES[f])); at = to; } units.push(at); }
for (const f of fs.readdirSync(path.join(__dirname, 'platform')).filter(f => f.endsWith('.c') && !(PC && f === 'demo.c'))) units.push(path.join(__dirname, 'platform', f));
if (PC) for (const f of fs.readdirSync(path.join(home, 'platform')).filter(f => f.endsWith('.c'))) units.push(path.join(home, 'platform', f));
units.push(path.join(LD, 'src/rdpq/rdpq_paragraph.c'), path.join(LD, 'src/rdpq/rdpq_text.c'));
const flags = ['-std=gnu2x', '-O2', '-DLIBDRAGON_PREVIEW=2', PC ? '-DSR_PC' : '-DWEB_DEMO', '-Wno-everything', '-include', 'web.h', '-I' + inc, '-I' + path.join(root, 'src'), '-I' + path.join(LD, 'src/rdpq'), '-I' + path.join(LD, 'src'), `-DT3DMATH_C="${path.join(T3, 'src/t3d/t3dmath.c')}"`, ...defines];
write(path.join(out, 'flags'), flags.join('\n'));
const headers = dir => fs.readdirSync(dir, { recursive: true }).filter(f => /\.(h|inc)$/.test(f)).map(f => path.join(dir, f)), common = [path.join(out, 'flags'), ...headers(inc), ...headers(path.join(root, 'src'))];
const objects = units.map(u => path.join(out, 'o', path.basename(u, '.c') + '.o'));
/* mkfont looks for mksprite where the N64 toolchain is installed */
const inst = path.join(out, 'n64'); fs.mkdirSync(path.join(inst, 'bin'), { recursive: true }); { const at = path.join(inst, 'bin/mksprite'); if (!fs.existsSync(at)) fs.symlinkSync(path.join(LD, 'tools/mksprite/mksprite'), at); } process.env.N64_INST = inst;
async function pool(jobs) { let next = 0, bad = 0; await Promise.all(Array.from({ length: os.cpus().length }, async () => { while (next < jobs.length) { const [cmd, a, label] = jobs[next++]; await new Promise(done => execFile(cmd, a, { maxBuffer: 1 << 26 }, (e, so, se) => { if (e) { bad++; console.error(label + '\n' + (se || e.message).split('\n').filter(l => /error|Error/.test(l)).slice(0, 12).join('\n')); } done(); })); } })); if (bad) process.exit(1); }

/* ---- pictures, letters, sound and worlds, as the Makefile makes them; into one pack, with numbers the browser's way round */
const A = path.join(root, 'assets'), tool = n => path.join(LD, 'tools', n, n), MIPS = 'road4 road2 asph walk grass xwalk bays track hway apron dirt'.split(' ');
const pack = new Map(), made = [];
for (const f of fs.readdirSync(path.join(A, 'gfx')).filter(f => f.endsWith('.png'))) {
  const [name, format] = f.split('.'), src = path.join(A, 'gfx', f), tmp = path.join(out, 'tmp', name + '.png'), to = path.join(out, 'gfx', name + '.sprite'); pack.set(`/gfx/${name}.sprite`, () => fs.readFileSync(to));
  if (newer(to, [src])) { fs.copyFileSync(src, tmp); made.push([tool('mksprite'), ['-f', format.toUpperCase(), ...(MIPS.includes(name) ? ['-m', 'BOX'] : []), '-c', '0', '-o', path.join(out, 'gfx'), tmp], f]); }
}
for (const [name, font, opt] of [['small', 'Silkscreen-Regular', ['--monochrome', '--outline', '1', '-s', '8']], ['big', 'SairaStencilOne-Regular', ['--outline', '1', '-s', '21']], ['head', 'SairaStencilOne-Regular', ['--outline', '1', '-s', '13']]]) {
  const src = path.join(A, 'fonts', font + '.ttf'), dir = path.join(out, 'fonts', name), to = path.join(dir, font + '.font64'); fs.mkdirSync(dir, { recursive: true }); pack.set(`/fonts/${name}.font64`, () => fs.readFileSync(to)); if (newer(to, [src])) made.push([tool('mkfont'), [...opt, '-c', '0', '-o', dir, src], name]);
}
for (const f of fs.readdirSync(path.join(A, 'audio')).filter(f => f.endsWith('.wav'))) {
  const name = f.slice(0, -4), src = path.join(A, 'audio', f);
  if (name === 'film' || name === 'title') { const to = path.join(out, 'audio', name + '.wav64'); pack.set(`/audio/${name}.wav64`, () => fs.readFileSync(to)); if (newer(to, [src])) made.push([tool('audioconv64'), ['--wav-compress', 'vadpcm,huffman=false', ...(name === 'title' ? ['--wav-loop', 'true'] : []), '-o', path.join(out, 'audio'), src], f]); }
  else pack.set(`/audio/${name}.wav64`, () => {
    const b = fs.readFileSync(src); let rate = 0; if (b.readUInt16LE(22) !== 1 || b.readUInt16LE(34) !== 16) throw new Error(f + ': not 16 bits, one channel');
    for (let at = 12; at < b.length; at += 8 + b.readUInt32LE(at + 4) + (b.readUInt32LE(at + 4) & 1)) { const id = b.toString('latin1', at, at + 4), n = b.readUInt32LE(at + 4); if (id === 'fmt ') rate = b.readUInt32LE(at + 12); if (id === 'data') { const h = Buffer.alloc(12); h.write('PCM '); h.writeUInt32LE(rate, 4); h.writeUInt32LE(n >> 1, 8); return Buffer.concat([h, b.subarray(at + 8, at + 8 + n)]); } }
    throw new Error(f + ': no sound in it');
  });
}
/* turns the numbers of a file round; fields: a letter each, b(yte), h(alf), w(ord) */
function turner(name) {
  const b = Buffer.from(fs.readFileSync(path.join(A, 'data', name + '.bin'))), W = k => b.readUInt32BE(k * 4), jobs = [];
  return { b, W, table(at, count, fields) { jobs.push([at, count, fields]); }, done() { for (const [start, count, fields] of jobs) { let at = start; for (let k = 0; k < count; k++) for (const f of fields) { const n = f === 'w' ? 4 : f === 'h' ? 2 : 1; if (n > 1) b.subarray(at, at + n).reverse(); at += n; } if (at > b.length) throw new Error(`${name}.bin: a table goes beyond its end`); } return b; } };
}
const CHUNK = 'w'.repeat(13) + 'hhhh', MESH = 'bbhhh', BATCH = 'wwhh', VERT = 'hhhhhhhhwwhhhh';
function world(name) {
  const t = turner(name), f = k => t.W(k), o = k => f(24 + k), first = o(0), last = first === 176 ? 17 : 15, size = k => { let end = t.b.length; for (let j = 0; j < last; j++) { if (j > k && o(j) === o(k)) return 0; if (o(j) > o(k) && o(j) < end) end = o(j); } return end - o(k); };      /* an empty table starts where the next one does */
  if (f(0) !== 0x53523144) throw new Error(name + '.bin: not a world'); if (first !== 160 && first !== 176) throw new Error(name + '.bin: its header changed');
  t.table(0, first / 4, 'w'); t.table(o(0), f(1), CHUNK); t.table(o(1), f(2), MESH); t.table(o(2), f(3), BATCH); t.table(o(3), f(4), VERT); t.table(o(4), f(5), 'h'); t.table(o(5), f(6), 'wwwwbbbb');
  for (const [k, w] of [[6, 'w'], [7, 'w'], [8, 'w'], [9, 'h'], [10, 'h'], [12, 'w'], [13, 'h']]) if (o(k)) t.table(o(k), size(k) / (w === 'w' ? 4 : 2) | 0, w);
  if (first === 176 && o(15)) { t.table(o(15), size(15) >> 1, 'h'); t.table(o(16), size(16) >> 2, 'w'); }
  return t.done();
}
const DATA = {
  cars() { const t = turner('cars'), f = t.W; t.table(0, f(6) / 4, 'w'); t.table(f(6), f(1), CHUNK); t.table(f(7), f(2), MESH); t.table(f(8), f(3), BATCH); t.table(f(9), f(4), VERT); t.table(f(10), f(5), 'h'); return t.done(); },
  engines() { const t = turner('engines'); t.table(0, 9 * 4 * 3, 'w'); t.table(432, (t.b.length - 432) >> 1, 'h'); return t.done(); },
  horns() { const t = turner('horns'); t.table(0, 14 * 4, 'w'); t.table(224, (t.b.length - 224) >> 1, 'h'); return t.done(); },       
  radio() { const t = turner('radio'); t.table(0, t.b.length >> 1, 'h'); return t.done(); },
};
const MORE = ['hills', 'airport', 'drift', 'derby', 'rally'], HAS = ['city', 'highway', 'track', 'hall', ...(PC ? MORE : [])], LEFT_OUT = PC ? [] : MORE;
for (const w of HAS) pack.set(`/${w}.bin`, () => world(w)); for (const w of LEFT_OUT) pack.set(`/${w}.bin`, () => Buffer.alloc(64)); if (!HORNS) delete DATA.horns; for (const d in DATA) pack.set(`/${d}.bin`, DATA[d]);
pack.set('/carbits.bin', carbits);
/* a vehicle's own vertices and indices follow each other, as cars.bin's batches of that vehicle say */
function carbits() {
  const c = fs.readFileSync(path.join(A, 'data/cars.bin')), f = k => c.readUInt32BE(k * 4), piece = f(11), t = turner('carbits');
  if (f(6) > 48) {        /* since 0.26.0: pieces, each with its own meshes, batches, corners and strips (piece_t in src/render.c), and at f(11) where they begin */
    const table = f(11) / 4, n = t.b.length / 4 - table; t.table(f(11), n, 'w');
    for (let k = 0; k < n - 1; k++) {
      const at = t.W(table + k), end = t.W(table + k + 1); if (at === end) continue;
      const h = j => t.b.readUInt16BE(at + j * 2), batch = h(1), vert = h(2), idx = h(3) * 2; let batches = 0; for (let m = 0; m < h(0); m++) batches += t.b[at + 8 + m * 4 + 2];
      if ((idx - vert) % 32 || at + idx > end || batch + batches * 8 > vert) throw new Error(`carbits.bin: piece ${k} is not as expected`);
      t.table(at, 4, 'h'); t.table(at + batch, batches * 4, 'h'); t.table(at + vert, (idx - vert) / 32, VERT); t.table(at + idx, (end - at - idx) >> 1, 'h');
    }
    return t.done();
  }
  for (let v = 0; v * piece < t.b.length; v++) {
    let first = piece / 2;
    for (let m = v * 10; m < v * 10 + 10; m++) if (m % 10 !== 1) { const chunk = f(6) + m * 60, mesh = c.readUInt16BE(chunk + 52), n = c.readUInt16BE(chunk + 54); for (let k = mesh; k < mesh + n; k++) { const q = f(7) + k * 8, b = c.readUInt16BE(q + 4) * 65536 + c.readUInt16BE(q + 6); for (let i = b; i < b + c.readUInt16BE(q + 2); i++) first = Math.min(first, c.readUInt32BE(f(8) + i * 12 + 4)); } }
    if (first % 16) throw new Error('carbits.bin: the indices of vehicle ' + v + ' start at ' + first); t.table(v * piece, first / 16, VERT); t.table(v * piece + first * 2, piece / 2 - first, 'h');
  }
  return t.done();
}

(async () => {
  await pool(units.map((u, k) => [u, objects[k]]).filter(([u, o]) => newer(o, [u, ...common])).map(([u, o]) => [emcc, ['-c', u, ...flags, '-o', o], path.basename(u)]));
  await pool(made);
  const parts = [...pack].map(([name, get]) => [name, get()]); let at = 8 + parts.length * 48; const head = Buffer.alloc(at); head.write('SRPK'); head.writeUInt32LE(parts.length, 4); const blobs = [head];
  parts.forEach(([name, b], k) => { head.write(name, 8 + k * 48, 39, 'latin1'); const pad = -at & 15; blobs.push(Buffer.alloc(pad), b); at += pad; head.writeUInt32LE(at, 48 + k * 48); head.writeUInt32LE(b.length, 52 + k * 48); at += b.length; });
  const whole = Buffer.concat(blobs); const zipped = zlib.gzipSync(whole, { level: 9 }); fs.writeFileSync(path.join(dist, 'game.pack'), zipped);
  const js = path.join(dist, 'game.js');
  if (newer(js, [...objects, __filename])) { fs.rmSync(js, { force: true }); try { execFileSync(emcc, [...objects, release ? '-O3' : '-O2', '-sASYNCIFY', '-sASYNCIFY_STACK_SIZE=65536', '-sSTACK_SIZE=1048576', '-sINITIAL_MEMORY=134217728', '-sMODULARIZE', '-sEXPORT_NAME=StreetRacer', '-sENVIRONMENT=web', '-sEXPORTED_FUNCTIONS=_main,_malloc,_free,_web_pack', '-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP32,HEAPF32,callMain', '-sINVOKE_RUN=0', '-sEXIT_RUNTIME=0', ...(release ? [] : ['-g2']), '-o', js], { stdio: ['ignore', 'inherit', 'pipe'] }); } catch (e) { console.error(String(e.stderr).split('\n').map(l => l.slice(0, 300)).slice(0, 20).join('\n')); process.exit(1); } }
  const page = path.join(home, 'page'); for (const f of PC ? ['input.js', 'audio.js'] : []) fs.copyFileSync(path.join(__dirname, 'page', f), path.join(dist, f));
  for (const f of fs.readdirSync(page)) fs.copyFileSync(path.join(page, f), path.join(dist, f));
  for (const f of ['SairaStencilOne-Regular.ttf', 'Silkscreen-Regular.ttf', 'OFL-SairaStencilOne.txt', 'OFL-Silkscreen.txt']) fs.copyFileSync(path.join(root, 'assets/fonts', f), path.join(dist, f));
  if (!PC) { const index = path.join(dist, 'index.html'); fs.writeFileSync(index, fs.readFileSync(index, 'utf8').replace(HORNS ? ' data-horn' : /.*data-horn.*\n/, '').replace('<body>', `<body data-size="${zipped.length}">`)); }
  let sum = 0; for (const f of fs.readdirSync(dist)) { const n = fs.statSync(path.join(dist, f)).size; sum += n; console.log(String(n).padStart(9), f); } console.log(String(sum).padStart(9), 'in all; pack unpacked:', whole.length);
})();
