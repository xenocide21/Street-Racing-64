"use strict";
// node rec.js <core.js> <rom> <out> <first take> <last take> : records the takes of a TRAILER build (takes.h).
// Writes out.mkv (every picture once, 640x240), out.wav (44100 Hz, as it came) and out.json: for each picture its take, frame,
// the driver's hands and where its sound begins. All of that stands in the picture's top lines, see cine_frame in src/cine.c.
const fs = require("fs"), cp = require("child_process");
const [core, rom, out, from, to] = process.argv.slice(2);
const PAD = [16, 64, 1024, 2048, 4096, 1, 2];
(async () => {
  const M = await require(core)({ file: process.env.ADDON }); M.FS.writeFile("x", fs.readFileSync(rom)); if (!M._or_load()) throw new Error("load");
  let ff = null, W = 0, H = 0, last = -1, idle = 0, samples = 0; const rows = [], audio = [];
  M._or_set_joy(0, PAD.reduce((s, b, k) => s | (+from >> k & 1 ? b : 0), 0));
  for (let f = 0; f < 60000; f++) {
    M._or_run(); await new Promise((r) => setTimeout(r, +(process.env.WAIT || 8)));
    const n = M._or_audio_frames(); if (n) audio.push(Buffer.from(M.HEAPU8.subarray(M._or_audio(), M._or_audio() + n * 4)));
    const w = M._or_fb_w(), h = M._or_fb_h(), at = M._or_fb();
    let code = 0; const u = w / 320; for (let b = 0; b < 32; b++) code = (code << 1 | (M.HEAPU8[at + (w * 1 + Math.round((36 + b * 8) * u)) * 4 + 1] > 128 ? 1 : 0)) >>> 0;
    const ok = code >>> 31 && (code & 15) === 5, take = code >>> 23 & 255, frame = code >>> 13 & 1023;
    if (ok && (code >>> 13) !== last) {
      M._or_set_joy(0, 0); last = code >>> 13; if (take > +to) break;
      if (!ff) { W = w; H = h; ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", "30", "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "6", "-pix_fmt", "yuv444p", out + ".mkv"], { stdio: ["pipe", "inherit", "inherit"] }); }
      if (!ff.stdin.write(Buffer.from(M.HEAPU8.subarray(at, at + W * H * 4)))) await new Promise((r) => ff.stdin.once("drain", r));
      rows.push({ take, frame, steer: ((code >>> 9 & 15) - 8) / 7, gas: code >>> 8 & 1, brake: code >>> 7 & 1, slide: code >>> 6 & 1, nitro: code >>> 5 & 1, gear: code >>> 4 & 1, field: f, at: samples }); idle = 0;
    } else if (rows.length && ++idle > 400) break;
    samples += n; M._or_audio_clear();
  }
  if (ff) { ff.stdin.end(); await new Promise((r) => ff.on("close", r)); }
  const pcm = Buffer.concat(audio), hdr = Buffer.alloc(44); hdr.write("RIFF", 0); hdr.writeUInt32LE(36 + pcm.length, 4); hdr.write("WAVEfmt ", 8); hdr.writeUInt32LE(16, 16); hdr.writeUInt16LE(1, 20); hdr.writeUInt16LE(2, 22);
  hdr.writeUInt32LE(44100, 24); hdr.writeUInt32LE(176400, 28); hdr.writeUInt16LE(4, 32); hdr.writeUInt16LE(16, 34); hdr.write("data", 36); hdr.writeUInt32LE(pcm.length, 40);
  fs.writeFileSync(out + ".wav", Buffer.concat([hdr, pcm])); fs.writeFileSync(out + ".json", JSON.stringify(rows)); console.log(out, rows.length, "pictures"); process.exit(0);
})().catch((e) => { console.error(e); process.exit(1); });
