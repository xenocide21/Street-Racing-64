"use strict";
// node rec_pad.js <core.js> <rom> <out> <fields> <from> '[[field, buttons], ...]' : plays the game with these buttons and records it from a field on
const fs = require("fs"), cp = require("child_process"); const [core, rom, out, N, from, pad] = process.argv.slice(2);
(async () => {
  const M = await require(core)({ file: process.env.ADDON }); M.FS.writeFile("x", fs.readFileSync(rom)); if (!M._or_load()) throw new Error("load");
  let ff = null, W, H, n = 0, k = 0; const audio = [], J = JSON.parse(pad);
  for (let f = 0; f < +N; f++) {
    for (const q of J) if (q[0] === f) { M._or_set_joy(0, q[1]); M._or_set_analog(0, 0, 0, q[2] || 0); M._or_set_analog(0, 0, 1, q[3] || 0); }
    M._or_run(); await new Promise((r) => setTimeout(r, 8)); const a = M._or_audio_frames();
    if (f >= +from) {
      if (a) audio.push(Buffer.from(M.HEAPU8.subarray(M._or_audio(), M._or_audio() + a * 4)));
      if (f & 1) { if (!ff) { W = M._or_fb_w(); H = M._or_fb_h(); ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", "30", "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "6", "-pix_fmt", "yuv444p", out + ".mkv"], { stdio: ["pipe", "inherit", "inherit"] }); }
        const at = M._or_fb(); if (!ff.stdin.write(Buffer.from(M.HEAPU8.subarray(at, at + W * H * 4)))) await new Promise((r) => ff.stdin.once("drain", r)); n++; }
    } M._or_audio_clear();
  }
  ff.stdin.end(); await new Promise((r) => ff.on("close", r)); const pcm = Buffer.concat(audio), h = Buffer.alloc(44); h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(2, 22);
  h.writeUInt32LE(44100, 24); h.writeUInt32LE(176400, 28); h.writeUInt16LE(4, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(pcm.length, 40); fs.writeFileSync(out + ".wav", Buffer.concat([h, pcm])); console.log(out, n, "pictures"); process.exit(0);
})().catch((e) => { console.error(e); process.exit(1); });
