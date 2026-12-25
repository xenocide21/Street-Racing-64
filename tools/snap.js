"use strict";
// Plays a ROM in the ares core with buttons from a list and saves pictures: node tools/snap.js <native.js> <rom> <out prefix> '[[field, buttons, x, y], ...]' '[fields]'
// ADDON is the core's .node file; native.js comes with it (N64-NetCart, desktop/native). 60 fields are a second. Buttons add up: A 1, B 2, Start 8,
// up 16, down 32, left 64, right 128, C left 1024, C right 2048, Z 4096, R 8192. NETCART_QUALITY=UHD draws at four times the resolution.
const fs = require("fs"), cp = require("child_process"); const [core, rom, out, pad, shots] = process.argv.slice(2);
(async () => {
  const M = await require(require("path").resolve(core))({ file: process.env.ADDON }); M.FS.writeFile("x", fs.readFileSync(rom)); if (!M._or_load()) throw new Error("load");
  const P = JSON.parse(pad), S = JSON.parse(shots);
  for (let f = 0; f <= Math.max(...S); f++) {
    for (const q of P) if (q[0] === f) { M._or_set_joy(0, q[1]); M._or_set_analog(0, 0, 0, q[2] || 0); M._or_set_analog(0, 0, 1, q[3] || 0); }
    M._or_run(); await new Promise((r) => setTimeout(r, 8)); M._or_audio_clear();
    if (!S.includes(f)) continue;
    const w = M._or_fb_w(), h = M._or_fb_h(), at = M._or_fb();
    cp.spawnSync("ffmpeg", ["-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${w}x${h}`, "-i", "-", "-frames:v", "1", "-pix_fmt", "rgb24", `${out}-${f}.png`], { input: Buffer.from(M.HEAPU8.subarray(at, at + w * h * 4)), stdio: ["pipe", 2, 2] });
  }
  process.exit(0);
})().catch((e) => { console.error(e); process.exit(1); });
