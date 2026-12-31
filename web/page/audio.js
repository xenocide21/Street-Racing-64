/* Plays what platform/audio.c mixes: 26000 samples a second, in pieces set end to end. */
'use strict';
function makeAudio() {
  const RATE = 26000; let ctx = null, out = null, quiet = false, end = 0, started = performance.now(), given = 0;
  const running = () => ctx && ctx.state === 'running';
  return {
    /* must be called from a click or a key: browsers allow no sound before */
    start() { if (window.tick) return; if (!ctx) { try { ctx = new AudioContext({ sampleRate: RATE, latencyHint: 'interactive' }); if (navigator.audioSession) navigator.audioSession.type = 'playback';          /* an iPhone's silent switch is for calls */ out = ctx.createGain(); out.connect(ctx.destination); out.gain.value = quiet ? 0 : 1; } catch (e) { ctx = null; } } if (ctx && ctx.state !== 'running') ctx.resume(); },
    mute(on) { quiet = on; if (out) out.gain.value = on ? 0 : 1; },
    sleep(on) { if (ctx) on ? ctx.suspend() : ctx.resume(); },
    /* samples that were mixed and not yet heard. Without sound the clock takes them, for the film goes by the music */
    waiting() { if (running()) { if (end < ctx.currentTime) end = ctx.currentTime + .02; return Math.max(0, (end - ctx.currentTime) * RATE) | 0; } const heard = (performance.now() - started) * RATE / 1000; if (given < heard - RATE) given = heard; return Math.max(0, given - heard) | 0; },
    push(mix, n) {
      if (!running()) { given += n; return; }
      const b = ctx.createBuffer(2, n, RATE), l = b.getChannelData(0), r = b.getChannelData(1); for (let k = 0; k < n; k++) { l[k] = mix[k * 2]; r[k] = mix[k * 2 + 1]; }
      const s = ctx.createBufferSource(); s.buffer = b; s.connect(out); s.start(end); end += n / RATE;
    }
  };
}
