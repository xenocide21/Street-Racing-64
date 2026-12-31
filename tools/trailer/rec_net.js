"use strict";
// node rec_net.js <NetCart checkout> <rom> <out> : four consoles with NetCarts, each its own process, over UDP on this machine. They meet in
// the lobby, drive in one city and race. Writes out-0 to out-3 .mkv (30 pictures a second), .wav, .json (when each picture was, by the clock).
// LOCKSTEP=1, for a machine too slow for four at once: they wait for each other after every field, and the clock is the fields'.
// A % in the ROM's name is the console's number, so that each can have its own vehicle: scenes.sh net0 to net3.
// The ROM: make DEFS="-DTRAILER_NET -DNETCHECK -DAUTOPILOT -DCITY_AT=0"
const fs = require("fs"), cp = require("child_process"), path = require("path");
const [D, rom, out, me, port] = process.argv.slice(2);
if (me === undefined) {
  const p = 20000 + Math.floor(Math.random() * 20000); let left = 4;
  let here = 0; const all = []; for (let i = 0; i < 4; i++) { const c = cp.fork(__filename, [D, rom, out, i, p]); all.push(c);
    c.on("exit", () => { left--; all[i] = null; if (!left) process.exit(); if (here >= left) { here = 0; for (const x of all) if (x) x.send(0); } });
    c.on("message", () => { if (++here >= left) { here = 0; for (const x of all) if (x) x.send(0); } }); }
} else (async () => {
  const step = !!process.env.LOCKSTEP; let vt = 0, go = null;
  if (step) { Object.defineProperty(globalThis, "performance", { value: { now: () => vt, timeOrigin: 0 } }); Date.now = () => 1e12 + vt; process.on("message", () => { if (go) { const g = go; go = null; g(); } }); }
  const i = +me, host = !i, { NetCartESP32, S } = require(path.join(D, "emu/netcart-esp32")), { Hub } = require(path.join(D, "desktop/net/hub")), { UdpMedium } = require(path.join(D, "desktop/net/udp-medium"));
  const log = (m) => console.log(`[${(performance.now() / 1000).toFixed(1)}] ${i}: ${m}`);
  if (host) { const hub = new Hub({ port: +port, host: "127.0.0.1", log: () => {} }); await hub.start(); } else await new Promise((r) => setTimeout(r, 1500));
  const M = require(path.join(D, "desktop/native/native.js"))(process.env.ADDON || path.join(D, "desktop/native/dist/netcart-ares.node")); M.FS.writeFile("x", fs.readFileSync(rom.replace("%", me))); if (!M._or_load(0, 0, 0)) throw new Error("load");
  const medium = new UdpMedium({ host: "127.0.0.1", port: +port, clock: () => performance.now() }); await medium.open();
  const esp = new NetCartESP32({ Module: M, medium, mac: Uint8Array.from([0x26, 1, 2, 3, 4, i + 1]), name: ["ACE", "MIKO", "TAO", "ROXY"][i], log: () => {} }); esp.attach();
  let last = null, seen = 0; const send = esp.sendData.bind(esp);      // what a NETCHECK build says about itself stays here
  esp.sendData = (a, b, d) => { if (d[0] === 69) { seen++; return; } if (d[0] === 68) { last = { clock: new DataView(d.buffer, d.byteOffset).getFloat32(4) }; return; } send(a, b, d); };
  const all = () => esp.roster.filter((x) => x && x.present).length === 4 && esp.roster.every((x) => !x || !x.present || x.ready), B = { A: 1, ST: 8, DN: 32, CR: 2048 }, marks = [];
  const mark = (n) => () => { marks.push([n, performance.timeOrigin + performance.now()]); log(n); return true; };
  const script = [150, "ST", 30, "ST", 30, "DN", 12, "DN", 12, mark("menu"), ...(host ? ["A", 110, "A", () => esp.state === S.HOSTING, mark("hosting"), all, mark("all in"), 70, "ST", () => esp.state === S.GAME]
    : [30 * i, "A", 12, "DN", () => esp.lobbies.length > 0 && !esp.cmd, 10, "DN", 10, "A", () => esp.state === S.LOBBY, mark("joined"), () => esp.state === S.GAME]),
  mark("session"), () => seen > 20, "A", 100, mark("city"), ...(host ? [60, "CR", 40] : [150 + 12 * i, "CR", 40]), () => last && last.clock > 0.1, mark("race"), 60 * 26, mark("end")];
  let ff = null, W, H, wait = 0, hold = 0, f = 0, next = performance.now(), n = 0; const audio = [], rows = [];
  while (script.length) {
    if (hold) { if (!--hold) { M._or_set_joy(0, 0); wait = 6; } } else if (wait) wait--; else {
      const s = script[0]; if (typeof s === "number") { wait = s; script.shift(); } else if (typeof s === "string") { M._or_set_joy(0, B[s]); hold = 6; script.shift(); } else if (s()) script.shift(); else if ((s.n = (s.n || 0) + 1) > 5000) { log("stuck " + s); break; }
    }
    M._or_run(); const k = M._or_audio_frames(); if (k) audio.push(Buffer.from(M.HEAPU8.subarray(M._or_audio(), M._or_audio() + k * 4))); M._or_audio_clear();
    esp.tick(performance.now());
    if (f++ & 1 && marks.length) {
      if (!ff) { W = M._or_fb_w(); H = M._or_fb_h(); ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", "30", "-i", "-", "-threads", "1", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "8", "-pix_fmt", "yuv444p", `${out}-${i}.mkv`], { stdio: ["pipe", "inherit", "inherit"] }); }
      const at = M._or_fb(); if (M._or_fb_w() === W && M._or_fb_h() === H) { if (!ff.stdin.write(Buffer.from(M.HEAPU8.subarray(at, at + W * H * 4)))) await new Promise((r) => ff.stdin.once("drain", r)); rows.push([performance.timeOrigin + performance.now(), n]); }
    }
    n += k; if (step) { vt += 1000 / 60; await new Promise((r) => setTimeout(r, 1)); await new Promise((r) => { go = r; process.send(1); }); continue; }
    next += 16.67; const d = next - performance.now(); if (d < -200) next = performance.now(); await new Promise((r) => setTimeout(r, Math.max(0, d)));
  }
  if (ff) { ff.stdin.end(); await new Promise((r) => ff.on("close", r)); }
  const pcm = Buffer.concat(audio), h = Buffer.alloc(44); h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(2, 22); h.writeUInt32LE(44100, 24); h.writeUInt32LE(176400, 28); h.writeUInt16LE(4, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(pcm.length, 40);
  fs.writeFileSync(`${out}-${i}.wav`, Buffer.concat([h, pcm])); fs.writeFileSync(`${out}-${i}.json`, JSON.stringify({ marks, rows })); log(`${rows.length} pictures`); process.exit(0);
})().catch((e) => { console.error(me, e); process.exit(1); });
