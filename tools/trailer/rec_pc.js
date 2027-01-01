"use strict";
// node rec_pc.js <dist> <out> <view> <pictures> [from] : records the version for computers (web/build.js --pc) at 60 pictures a second, however long
// each takes to draw: out.mkv, out.wav. SET='{"original":true}' changes its settings, SIZE=1920x1080 the window, DO=file.js what else happens (picture by picture).
const http = require("http"), fs = require("fs"), path = require("path"), cp = require("child_process"), { chromium } = require("playwright");
const [dist, out, view, count, from] = process.argv.slice(2), [W, H] = (process.env.SIZE || "1920x1080").split("x").map(Number), RATE = 26000;
const SET = { quality: "own", lines: 1080, ss: 1, aa: 4, fps: 60, wide: "16:9", detail: 150, aniso: 16, smooth: true, original: false, sharp: false, level: null, volume: 1, quiet: false, full: true, size: null, draw: "auto", software: false, name: "", port: 6464, address: "", recent: [], mac: null, keep: null, dir: "", keys: {}, ...JSON.parse(process.env.SET || "{}") };
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".png": "image/png", ".ttf": "font/ttf" };
(async () => {
  let ff = null;
  const server = http.createServer((q, r) => {
    if (q.method === "POST") { const parts = []; q.on("data", (d) => parts.push(d)); q.on("end", () => { const go = () => r.end("ok"); if (ff.stdin.write(Buffer.concat(parts))) go(); else ff.stdin.once("drain", go); }); return; }
    const f = path.join(dist, path.normalize(q.url.split("?")[0])); fs.readFile(f, (e, b) => { r.writeHead(e ? 404 : 200, { "content-type": TYPES[path.extname(f)] || "application/octet-stream" }); r.end(b); });
  }).listen(0, "127.0.0.1"); await new Promise((r) => server.on("listening", r));
  const browser = await chromium.launch({ args: ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"] }), page = await browser.newPage({ viewport: { width: W, height: H } });
  if (process.env.LOG) page.on("console", (m) => console.log(m.text())); page.on("pageerror", (e) => console.log(String(e)));
  await page.addInitScript(({ SET, view }) => {
    const no = async () => null; window.liveView = view; window.sound = []; window.ready = 0;
    window.host = { start: { settings: SET, save: null, other: false, platform: "linux", version: "1.0.0" }, saveSettings: no, storeGame() { }, onFullscreen() { }, fullscreen: no, quit() { }, restart() { }, net: { state: () => null }, record: {}, recordings: {} };
    let game; Object.defineProperty(window, "game", { get: () => game, set(g) { game = g; const push = g.audio.push; g.audio.push = (mix, n) => { if (window.taking) window.sound.push(new Float32Array(mix.slice(0, n * 2))); push(mix, n); }; const picture = g.recorder.picture; g.recorder.picture = () => { window.ready++; picture(); }; } });
  }, { SET, view: +view });
  await page.goto(`http://127.0.0.1:${server.address().port}/index.html?step=60`); await page.waitForFunction(() => window.ready > 0, null, { timeout: 60000 });
  await page.evaluate(() => {
    let px = null; const wait = (n) => new Promise((done) => { const c = new MessageChannel(); c.port1.onmessage = () => (window.ready > n ? done() : c.port2.postMessage(0)); c.port2.postMessage(0); });
    window.next = async (take) => {
      window.taking = take; const n = window.ready; window.steps = 1; await wait(n); if (!take) return;
      const c = document.getElementById("screen"), gl = window.game.gl.gl; px = px || new Uint8Array(c.width * c.height * 4); gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, null); gl.readPixels(0, 0, c.width, c.height, gl.RGBA, gl.UNSIGNED_BYTE, px); await fetch("/", { method: "POST", body: px });
    };
    window.run = async (n, take) => { for (let k = 0; k < n; k++) await window.next(take); };
  });
  const DO = process.env.DO ? require(path.resolve(process.env.DO)) : null, t0 = Date.now();
  // up to where it begins the picture is drawn small: that is much quicker, and the game does not know
  await page.evaluate(async (n) => { const g = window.game.gl, { lines, samples } = g.look; if (n > 4) { g.set({ lines: 120, samples: 0 }); await window.run(n - 4, false); g.set({ lines, samples }); n = 4; } await window.run(n, false); }, +(from || 0)); const t1 = Date.now();
  const size = await page.evaluate(() => { const c = document.getElementById("screen"); return `${c.width}x${c.height}`; });      // the N64's look: 320x240
  ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${size}`, "-r", "60", "-i", "-", "-vf", "vflip", "-threads", "2", "-c:v", "libx264", "-preset", "ultrafast", "-crf", "8", "-pix_fmt", "yuv444p", out + ".mkv"], { stdio: ["pipe", "inherit", "inherit"] });
  if (DO) await DO(page, +count, ff); else await page.evaluate((n) => window.run(n, true), +count);
  const b64 = await page.evaluate(() => { const n = window.sound.reduce((s, a) => s + a.length, 0), all = new Int16Array(n); let at = 0; for (const a of window.sound) for (const v of a) all[at++] = Math.max(-1, Math.min(1, v)) * 32767; const b = new Uint8Array(all.buffer); let s = ""; for (let k = 0; k < b.length; k += 32768) s += String.fromCharCode(...b.subarray(k, k + 32768)); return btoa(s); });
  const pcm = Buffer.from(b64, "base64"), h = Buffer.alloc(44); h.write("RIFF", 0); h.writeUInt32LE(36 + pcm.length, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(2, 22); h.writeUInt32LE(RATE, 24); h.writeUInt32LE(RATE * 4, 28); h.writeUInt16LE(4, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(pcm.length, 40); fs.writeFileSync(out + ".wav", Buffer.concat([h, pcm]));
  ff.stdin.end(); await new Promise((r) => ff.on("close", r)); await browser.close(); server.close(); console.log(out, count, "pictures,", ((t1 - t0) / 1000).toFixed(0), "+", ((Date.now() - t1) / 1000).toFixed(0), "s,", (pcm.length / 4 / RATE).toFixed(2), "s of sound");
})().catch((e) => { console.error(e); process.exit(1); });
