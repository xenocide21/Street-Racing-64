/* The recorder's side of the page: turns the picture on the screen into what video encoders take (NV12), on the graphics card, and fetches it a few pictures
   later, so that the game never waits for it. recorder-worker.js encodes and writes. Times are the game's: what stands still is not in the video. */
'use strict';
function makeCapture(api) {
  const gl = api.gl, AHEAD = 4; let program = null, u = {}, target = null, w = 0, h = 0, spare = [], waiting = [], lost = 0;
  const FS = `uniform sampler2D tex; uniform ivec2 size; uniform vec2 fit, tap; out vec4 o;
    vec3 at(vec2 p) { p = (p / vec2(size) - .5) * fit + .5; if (min(p.x, p.y) < 0. || max(p.x, p.y) > 1.) return vec3(0); p.y = 1. - p.y; return tap.x == 0. ? texture(tex, p).rgb : (texture(tex, p + tap).rgb + texture(tex, p - tap).rgb + texture(tex, p + tap * vec2(1, -1)).rgb + texture(tex, p + tap * vec2(-1, 1)).rgb) / 4.; }
    float Y(vec2 p) { return (16. + 219. * dot(at(p), vec3(.2126, .7152, .0722))) / 255.; }
    vec2 UV(vec2 p) { vec3 c = at(p); float y = dot(c, vec3(.2126, .7152, .0722)); return (128. + 224. * vec2((c.b - y) / 1.8556, (c.r - y) / 1.5748)) / 255.; }
    void main() { ivec2 p = ivec2(gl_FragCoord.xy); float x = float(p.x * 4);
      if (p.y < size.y) { float y = float(p.y) + .5; o = vec4(Y(vec2(x + .5, y)), Y(vec2(x + 1.5, y)), Y(vec2(x + 2.5, y)), Y(vec2(x + 3.5, y))); }
      else { float y = float((p.y - size.y) * 2 + 1); o = vec4(UV(vec2(x + 1., y)), UV(vec2(x + 3., y))); } }`;
  function open(width, height) {
    close(); w = width; h = height; program = api.compile(api.QUAD, FS); for (const n of ['size', 'fit', 'tap']) u[n] = gl.getUniformLocation(program, n);
    const t = gl.createTexture(), f = gl.createFramebuffer(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, w / 4, h * 3 / 2); gl.bindFramebuffer(gl.FRAMEBUFFER, f); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0); target = { t, f };
    for (let k = 0; k < AHEAD; k++) { const b = gl.createBuffer(); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, b); gl.bufferData(gl.PIXEL_PACK_BUFFER, w * h * 3 / 2, gl.STREAM_READ); spare.push(b); } gl.bindBuffer(gl.PIXEL_PACK_BUFFER, null);
  }
  function close() { if (!target) return; for (const x of waiting) { gl.deleteSync(x.sync); gl.deleteBuffer(x.b); } spare.forEach(b => gl.deleteBuffer(b)); gl.deleteTexture(target.t); gl.deleteFramebuffer(target.f); gl.deleteProgram(program); target = null; spare = []; waiting = []; }
  return {
    open, close, get on() { return !!target; }, get lost() { return lost; },
    grab(at) {
      if (!target || gl.isContextLost()) return; if (!spare.length) { lost++; return; }
      const [W, H] = api.size, is = W / H, wants = w / h, b = spare.shift(); gl.useProgram(program); gl.uniform2i(u.size, w, h); gl.uniform2f(u.fit, wants > is ? wants / is : 1, wants > is ? 1 : is / wants); gl.uniform2f(u.tap, H > h * 1.2 ? .25 / w : 0, H > h * 1.2 ? .25 / h : 0);
      api.whole(program, api.now(), target.f, w / 4, h * 3 / 2); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, b); gl.readPixels(0, 0, w / 4, h * 3 / 2, gl.RGBA, gl.UNSIGNED_BYTE, 0); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, null);
      waiting.push({ b, at, sync: gl.fenceSync(gl.SYNC_GPU_COMMANDS_COMPLETE, 0) }); gl.flush();
    },
    /* memory(): a buffer to fill; done(buffer, at) */
    fetch(memory, done) {
      while (waiting.length && !gl.isContextLost()) {
        const x = waiting[0], is = gl.clientWaitSync(x.sync, 0, 0); if (is !== gl.ALREADY_SIGNALED && is !== gl.CONDITION_SATISFIED) return;
        waiting.shift(); gl.deleteSync(x.sync); const to = memory(w * h * 3 / 2); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, x.b); gl.getBufferSubData(gl.PIXEL_PACK_BUFFER, 0, new Uint8Array(to)); gl.bindBuffer(gl.PIXEL_PACK_BUFFER, null); spare.push(x.b); done(to, x.at);
      }
    },
    size: () => [w, h]
  };
}

/* what the player asks for, and what comes of it. After NetCart Desktop's renderer/recorder.js */
function makeRecorder(api, { say, changed, settings, soft }) {
  const GAME = 'Street Racer 64', IN = 26000, OUT = 48000, camera = makeCapture(api); let worker = null, port = null, clock = 0, last = 0, spare = [], recording = false, asked = false, seconds = 0, file = null, keep = 0, sound = null;
  const time = s => { s = Math.floor(s); return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`; };
  const wanted = () => (settings.keep === null ? soft ? 0 : 30 : settings.keep);
  /* the game mixes 26000 samples a second, which no encoder takes: straight lines between them, at 48000 */
  let phase = 0, before = [0, 0];
  function finer(mix, n) {
    const out = new Int16Array(Math.ceil((n + 1) * OUT / IN) * 2); let k = 0; const step = IN / OUT, get = (i, c) => (i < 0 ? before[c] : mix[i * 2 + c]);
    for (; phase < n; phase += step) { const i = Math.floor(phase), f = phase - i; for (let c = 0; c < 2; c++) { const v = get(i - 1, c) * (1 - f) + get(i, c) * f; out[k++] = Math.max(-32768, Math.min(32767, v * 32767)); } }
    phase -= n; before = [mix[n * 2 - 2], mix[n * 2 - 1]]; return out.slice(0, k);
  }
  function heard(m) {
    if (m.type === 'log') console.log(m.text);
    else if (m.type === 'open') { if (!m.hardware) { if (settings.keep === null && !recording && !asked) { keep = 0; worker.postMessage({ type: 'keep', seconds: 0 }); } else say('No video chip found here: the processor records, at 720 lines. The game may slow down.', 6000); } }
    else if (m.type === 'recording') { recording = true; asked = false; seconds = 0; file = m.file; }
    else if (m.type === 'progress') seconds = m.seconds;
    else if (m.type === 'saved') { if (!m.clip) { recording = asked = false; file = null; } say(m.nothing ? 'Nothing to save yet.' : `${m.clip ? 'Clip' : 'Recording'} saved, ${time(m.seconds)}`, 5000); }
    else if (m.type === 'failed') { recording = asked = false; file = null; say(`Recording stopped: ${m.text}`, 8000); }
    changed();
  }
  const me = {
    time, get recording() { return recording; }, get seconds() { return seconds; }, get file() { return file; }, get keep() { return keep; },
    async start() {
      if (worker) return; keep = wanted(); const c = new MessageChannel(), w = worker = new Worker('recorder-worker.js'); port = c.port1;
      w.onmessage = e => heard(e.data); w.onerror = e => { console.error('recorder: ' + e.message); worker = null; port = null; camera.close(); heard({ type: 'failed', text: 'the recorder stopped working' }); };
      port.onmessage = e => { const m = e.data; if (m.back) { if (spare.length < 6) spare.push(m.back); } else if (m.on) camera.open(m.w, m.h); else { camera.close(); spare = []; } };
      w.postMessage({ type: 'start', port: c.port2, rate: OUT, aspect: api.size[0] / api.size[1], name: GAME, game: GAME, dir: await window.host.recordDir(settings.dir), keep }, [c.port2]);
    },
    /* after each picture */
    picture() {
      const now = performance.now(); clock += Math.min(100, now - last); last = now; if (!camera.on) return;
      camera.fetch(n => { while (spare.length) { const b = spare.pop(); if (b.byteLength === n) return b; } return new ArrayBuffer(n); }, (buffer, at) => { if (worker) worker.postMessage({ type: 'picture', w: camera.size()[0], h: camera.size()[1], at, buffer }, [buffer]); });
      camera.grab(Math.round(clock * 1000));
    },
    sound(mix, n, ahead) { if (camera.on && port && n) port.postMessage({ samples: finer(mix, n), at: Math.round((clock + ahead / IN * 1000) * 1000) }); },
    async toggle() { if (asked) return; await me.start(); if (!worker) return; asked = true; worker.postMessage({ type: recording ? 'stop' : 'record' }); },
    clip() { if (!worker || !keep) say('Quick capture is off. Switch it on under Recording in the settings.', 5000); else worker.postMessage({ type: 'clip' }); },
    /* other settings: a new worker, once what is being recorded is on the disk */
    end() {
      const w = worker; if (!w) return Promise.resolve(); worker = null;
      return new Promise(ok => { const done = () => { clearTimeout(t); w.terminate(); camera.close(); recording = asked = false; file = null; changed(); ok(); }, t = setTimeout(done, 5000); w.addEventListener('message', e => { if (e.data.type === 'ended') done(); }); w.postMessage({ type: 'end' }); });
    },
    async again() { await me.end(); if (wanted()) await me.start(); }
  };
  return me;
}
