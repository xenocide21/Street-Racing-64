"use strict";
// node rec_live.js <core.js> <rom> <out> <view> <pictures> [from] : records one view of a LIVE build (live.h): out.mkv, out.wav and out.json as rec.js writes them
const fs = require("fs"), cp = require("child_process");
const [core, rom, out, view, count, from] = process.argv.slice(2), PAD = [16, 64, 1024, 2048, 4096];
// PRESS='[[picture, buttons], ...]' : buttons held from that picture on, for a card on the screen
const PRESS = JSON.parse(process.env.PRESS || "[]");
(async () => {
  const M = await require(core)({ file: process.env.ADDON }); M.FS.writeFile("x", fs.readFileSync(rom)); if (!M._or_load()) throw new Error("load");
  let ff = null, last = -1, idle = 0, samples = 0, seen = 0; const rows = [], audio = [];
  M._or_set_joy(0, PAD.reduce((s, b, k) => s | (+view >> k & 1 ? b : 0), 0));
  for (let f = 0; f < 60000 && rows.length < +count; f++) {
    M._or_run(); await new Promise((r) => setTimeout(r, +(process.env.WAIT || 2)));
    const n = M._or_audio_frames(); if (n) audio.push(Buffer.from(M.HEAPU8.subarray(M._or_audio(), M._or_audio() + n * 4)));
    const w = M._or_fb_w(), h = M._or_fb_h(), at = M._or_fb();
    let code = 0; const u = w / 320; for (let b = 0; b < 32; b++) code = (code << 1 | (M.HEAPU8[at + (w * 1 + Math.round((36 + b * 8) * u)) * 4 + 1] > 128 ? 1 : 0)) >>> 0;
    const ok = code >>> 31 && (code & 15) === 5, take = code >>> 23 & 255, frame = code >>> 13 & 1023;
    if (ok && (code >>> 13) !== last) {
      M._or_set_joy(0, 0); last = code >>> 13; idle = 0;
      ++seen; for (const q of PRESS) if (q[0] <= seen) M._or_set_joy(0, q[1]);
      if (seen > +(from || 0)) {
        if (!ff) ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${w}x${h}`, "-r", "30", "-i", "-", "-threads", "2", "-c:v", "libx264", "-preset", "veryfast", "-crf", "6", "-pix_fmt", "yuv444p", out + ".mkv"], { stdio: ["pipe", "inherit", "inherit"] });
        if (!ff.stdin.write(Buffer.from(M.HEAPU8.subarray(at, at + w * h * 4)))) await new Promise((r) => ff.stdin.once("drain", r));
        rows.push({ take, frame, steer: ((code >>> 9 & 15) - 8) / 7, gas: code >>> 8 & 1, brake: code >>> 7 & 1, slide: code >>> 6 & 1, nitro: code >>> 5 & 1, gear: 0, field: f, at: samples });
      }
    } else if (seen && ++idle > 400) break;
    samples += n; M._or_audio_clear();
  }
  if (ff) { ff.stdin.end(); await new Promise((r) => ff.on("close", r)); }
  const pcm = Buffer.concat(audio), hdr = Buffer.alloc(44); hdr.write("RIFF", 0); hdr.writeUInt32LE(36 + pcm.length, 4); hdr.write("WAVEfmt ", 8); hdr.writeUInt32LE(16, 16); hdr.writeUInt16LE(1, 20); hdr.writeUInt16LE(2, 22);
  hdr.writeUInt32LE(44100, 24); hdr.writeUInt32LE(176400, 28); hdr.writeUInt16LE(4, 32); hdr.writeUInt16LE(16, 34); hdr.write("data", 36); hdr.writeUInt32LE(pcm.length, 40);
  fs.writeFileSync(out + ".wav", Buffer.concat([hdr, pcm])); fs.writeFileSync(out + ".json", JSON.stringify(rows)); console.log(out, rows.length, "pictures", rows.length && rows[rows.length - 1].field - rows[0].field, "fields"); process.exit(0);
})().catch((e) => { console.error(e); process.exit(1); });
