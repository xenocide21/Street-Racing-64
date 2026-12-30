// Runs a ROM headless in the NetCart reference emulator, with scripted input.
//   node tools/run.js <core n64.js> <rom> <outdir> <script.json|-> [frames]
// Script: [{f:frame, joy:["A","START"], x:-32768..32767, y:.., cx:.., cy:.., shot:"name"}, ...]
// Inputs hold until the next entry that sets them. Prints the game's log and its
// telemetry block (magic "SR64TELE") at every shot.
"use strict";
const fs = require("fs"), path = require("path"), zlib = require("zlib");
const [corePath, romPath, OUT, scriptPath, framesArg] = process.argv.slice(2);
fs.mkdirSync(OUT, { recursive: true });
const BTN = { A: 1, B: 2, START: 8, UP: 16, DOWN: 32, LEFT: 64, RIGHT: 128, L: 1 << 10, R: 1 << 11, Z: 1 << 12 };
const crcT = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
function png(file, w, h, rgba) {
  const raw = Buffer.alloc(h * (1 + w * 3));
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) raw[y * (1 + w * 3) + 1 + x * 3 + c] = rgba[(y * w + x) * 4 + c];
  const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}
(async () => {
  const log = (t) => { if (process.env.LOG || /SR64|assert|exception|ERROR/i.test(t)) console.log(String(t).trimEnd()); };
  const M = await require(path.resolve(corePath))({ print: log, printErr: log });
  for (const d of ["/system", "/saves", "/rom"]) try { M.FS.mkdir(d); } catch (e) {}
  const rom = fs.readFileSync(romPath);
  M.FS.writeFile("/rom/game.z64", rom);
  M._or_init();
  for (const kv of (process.env.VARS || "").split(",").filter(Boolean)) { const [k, v] = kv.split("="); M._or_set_var(M.stringToNewUTF8(k), M.stringToNewUTF8(v)); }
  const p = M.stringToNewUTF8("/rom/game.z64");
  if (M._or_need_fullpath()) M._or_load(p, 0, 0); else { const d = M._malloc(rom.length); M.HEAPU8.set(rom, d); M._or_load(p, d, rom.length); }
  if (M._nc_enable) M._nc_enable(0);
  // OPX=host.js of NetCart Desktop (desktop/opx/): a gamepad on a virtual OPX. In the script, opx: ["L3"] and lx, rt (0 to 1) are its buttons, stick and trigger; opx2, lx2, rt2 those of a second one, with PAD2=its name
  const PADS = ["A", "B", "X", "Y", "LB", "RB", "LT", "RT", "BACK", "START", "L3", "R3", "UP", "DOWN", "LEFT", "RIGHT"], host = process.env.OPX && new (require(path.resolve(process.env.OPX)).OpxHost)({ Module: M });
  const gamepad = { index: 0, id: process.env.PAD || "Xbox 360 Controller (XInput STANDARD GAMEPAD)", standard: true, motors: true, axes: [0, 0, 0, 0], buttons: Array.from({ length: 17 }, () => ({ v: 0, p: false })) }, second = { ...structuredClone(gamepad), index: 1, id: process.env.PAD2 };
  // SRAM=file: the cartridge's save memory, loaded from the file if it exists and written back at the end
  const sram = process.env.SRAM;
  if (sram && fs.existsSync(sram)) M.HEAPU8.set(fs.readFileSync(sram).subarray(0, M._or_sram_size()), M._or_sram());
  const script = scriptPath && scriptPath !== "-" ? JSON.parse(fs.readFileSync(scriptPath)) : [];
  const frames = parseInt(framesArg || (script.length ? script[script.length - 1].f + 1 : 300), 10);
  const audio = [];
  let at = -1;
  const tele = () => {
    const base = M._or_ram() >> 2, n = M._or_ram_size() >> 2;
    const here = (i) => M.HEAPU32[base + i] === 0x53523634 && M.HEAPU32[base + i + 1] === 0x54454c45 && M.HEAPU32[base + i + 2] >= 1 && M.HEAPU32[base + i + 2] < 32;
    if (at >= 0 && !here(at)) at = -1;       // that was a copy, from while the game was loading
    if (at < 0) for (let i = 0; i + 1 < n; i++) if (here(i)) { at = i; break; }
    if (at < 0) return "no telemetry";
    const cnt = M.HEAPU32[base + at + 2], v = [];
    for (let k = 0; k < cnt; k++) v.push(+M.HEAPF32[base + at + 3 + k].toFixed(2));
    return v.join(" ");
  };
  let si = 0, lastT = "", froze = false; const t0 = Date.now();
  const every = +(process.env.EVERY || 0);
  for (let f = 0; f < frames; f++) {
    let shot = null;
    while (si < script.length && script[si].f <= f) {
      const s = script[si++];
      if (s.joy) M._or_set_joy(0, s.joy.reduce((a, b) => a | BTN[b], 0));
      if ("x" in s) M._or_set_analog(0, 0, 0, s.x | 0);
      if ("y" in s) M._or_set_analog(0, 0, 1, s.y | 0);
      if ("cx" in s) M._or_set_analog(0, 1, 0, s.cx | 0);
      if ("cy" in s) M._or_set_analog(0, 1, 1, s.cy | 0);
      if (s.opx) PADS.forEach((b, k) => { const p = s.opx.includes(b); gamepad.buttons[k] = { v: +p, p }; });
      if ("lx" in s) gamepad.axes[0] = s.lx;
      if ("rt" in s) gamepad.buttons[7] = { v: s.rt, p: s.rt > 0 };
      if (s.opx2) PADS.forEach((b, k) => { const p = s.opx2.includes(b); second.buttons[k] = { v: +p, p }; });
      if ("lx2" in s) second.axes[0] = s.lx2;
      if ("rt2" in s) second.buttons[7] = { v: s.rt2, p: s.rt2 > 0 };
      if (s.shot) shot = s.shot;
    }
    if (host) { host.setPads(process.env.PAD2 ? [gamepad, second] : [gamepad], f * 1000 / 60); host.publish(); host.feedback(); }
    M._or_run();
    if (process.env.AUDIO) audio.push(Buffer.from(M.HEAPU8.slice(M._or_audio(), M._or_audio() + M._or_audio_frames() * 4)));
    M._or_audio_clear();
    if (f % 20 === 0) { const t = tele().split(' ').pop(); if (t === lastT && t !== "0" && t !== "telemetry") { if (!froze) console.log("FROZEN near frame", f, tele()); froze = true; } lastT = t; }
    if (every && f % every === 0) shot = "f" + String(f).padStart(5, "0");
    if (shot) { const w = M._or_fb_w(), h = M._or_fb_h(); png(path.join(OUT, shot + ".png"), w, h, M.HEAPU8.subarray(M._or_fb(), M._or_fb() + w * h * 4)); console.log(shot, w + "x" + h, "|", tele()); }
  }
  if (process.env.TEXTS) {                   // what a build with -DTEXT_CHECK found
    const base = M._or_ram() >> 2, n = M._or_ram_size() >> 2; let said = false;
    for (let i = 0; i + 1 < n; i++) if (M.HEAPU32[base + i] === 0x54585453 && M.HEAPU32[base + i + 1] < 12000) {
      const len = M.HEAPU32[base + i + 1]; let t = ""; for (let k = 0; k < len; k++) t += String.fromCharCode(M.HEAPU32[base + i + 2 + (k >> 2)] >>> (24 - 8 * (k & 3)) & 255);
      if (!said || len) console.log("texts that meet:\n" + t); said = true;
    }
  }
  if (sram) fs.writeFileSync(sram, Buffer.from(M.HEAPU8.slice(M._or_sram(), M._or_sram() + M._or_sram_size())));
  if (process.env.AUDIO) fs.writeFileSync(process.env.AUDIO, Buffer.concat(audio));       // raw 16-bit stereo
  if (process.env.DUMP) fs.writeFileSync(process.env.DUMP, Buffer.from(M.HEAPU32.buffer, M._or_ram(), M._or_ram_size()));
  console.log(`ran ${frames} frames in ${((Date.now() - t0) / 1000).toFixed(1)}s`);
  process.exit(0);
})().catch((e) => { console.error(e); process.exit(1); });
