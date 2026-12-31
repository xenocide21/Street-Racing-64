/* The Recordings page: every video in the folder, and a player to watch, rename or delete one. After NetCart Desktop's; the files are the main process's business. */
'use strict';
function makeRecordings({ box, folder, busy, volume, time }) {
  const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; }, size = n => (n >= 1e9 ? `${(n / 1e9).toFixed(1)} GB` : `${Math.max(1, Math.round(n / 1e6))} MB`), date = ms => new Date(ms).toLocaleString(undefined, { dateStyle: 'medium', timeStyle: 'short' });
  const KIND = { All: () => true, Recordings: v => !v.clip, Clips: v => v.clip }, ORDER = { 'Newest first': (a, b) => b.made - a.made, 'Oldest first': (a, b) => a.made - b.made, 'By name': (a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }), 'Longest first': (a, b) => (b.seconds || 0) - (a.seconds || 0) };
  const turn = (o, k) => { const n = Object.keys(o); return n[(n.indexOf(k) + 1) % n.length]; }; let kind = 'All', order = 'Newest first', videos = [], free = null, now = null, video = null, seen = null, sure = 0;
  const release = v => { v.pause(); v.removeAttribute('src'); v.load(); };
  function still(at, on) { const old = at.querySelector('video'); if (!on) { if (old) { release(old); old.remove(); } return; } if (old) return; const v = el('video'); v.muted = true; v.preload = 'metadata'; v.src = `${at.dataset.url}#t=${at.dataset.at}`; at.prepend(v); }
  async function list(focus) {
    clear(); const r = await host.recordings(folder()); videos = r.videos.filter(v => v.file !== busy()); free = r.free; draw(focus);
  }
  function draw(focus) {
    clear(); const root = box(), shown = videos.filter(KIND[kind]).sort(ORDER[order]), bar = el('div'), b = (t, f) => { const x = el('button', 'plain', t); x.onclick = f; bar.append(x); return x; };
    b(`Show: ${kind}`, () => { kind = turn(KIND, kind); draw('kind'); }).dataset.key = 'kind'; b(order, () => { order = turn(ORDER, order); draw('order'); }).dataset.key = 'order'; b('Open the folder', () => host.openRecordDir(folder()));
    const n = videos.length, all = videos.reduce((a, v) => a + v.size, 0); root.append(bar, el('p', 'text', n ? `${n} video${n === 1 ? '' : 's'}, ${size(all)}.${free === null ? '' : ` ${size(free)} free on this drive.`}` : 'No recordings yet. While you play, press F9 or hold the right stick to record, and press it once or F8 to keep the last seconds.'));
    const grid = el('div', 'videos'); seen = new IntersectionObserver(a => { for (const e of a) still(e.target, e.isIntersecting); }, { rootMargin: '200px' });
    for (const v of shown) {
      const x = el('button', 'video'), p = el('span', 'picture'); x.dataset.key = v.file; p.dataset.url = v.url; p.dataset.at = v.seconds ? Math.min(v.seconds / 2, 60) : 0; if (v.seconds !== null) p.append(el('span', '', time(v.seconds))); if (v.clip) p.append(el('span', 'kind', 'Clip'));
      x.append(p, el('b', '', v.name), el('small', '', `${date(v.made)}, ${size(v.size)}`)); x.onclick = () => open(v); grid.append(x); seen.observe(p);
    }
    root.append(grid); const f = [...root.querySelectorAll('[data-key]')].find(x => x.dataset.key === focus) || root.querySelector('.video') || bar.firstChild; f.focus({ preventScroll: focus === undefined });
  }
  function open(v) {
    clear(); now = v; const root = box(), page = el('div', 'player'), bar = el('div', 'bar'), at = el('input'), out = el('output'), play = el('button', 'plain', 'Pause'), about = el('p', 'text', `${v.clip ? 'Clip' : 'Recording'}, ${date(v.made)}, ${size(v.size)}`), row = el('label', 'row'), name = el('input'), say = el('p', 'text'), more = el('div');
    video = el('video'); video.volume = volume(); video.src = v.url; video.onerror = () => { if (video && video.getAttribute('src')) say.textContent = 'This video cannot be played here.'; }; at.type = 'range'; at.min = 0; at.max = 1000; at.step = 10; at.value = 0; at.setAttribute('aria-label', 'Place in the video');
    const show = () => { if (!video) return; const all = Number.isFinite(video.duration) ? video.duration : v.seconds || 0; play.textContent = video.paused ? 'Play' : 'Pause'; at.value = all ? video.currentTime / all * 1000 : 0; out.textContent = `${time(video.currentTime)} / ${time(all)}`; }; for (const t of ['timeupdate', 'play', 'pause', 'loadedmetadata', 'ended']) video.addEventListener(t, show);
    const swap = () => { if (video.paused) video.play().catch(() => { }); else video.pause(); }; play.onclick = swap; video.onclick = swap; at.oninput = () => { if (video.duration) video.currentTime = at.value / 1000 * video.duration; }; bar.append(play, at, out);
    name.type = 'text'; name.value = v.name; name.maxLength = 120; row.append(el('span', '', 'Name'), name);
    name.onchange = async () => { const to = name.value.trim(); if (to === v.name) return; const t = video.currentTime; release(video); const r = await host.renameRecording(folder(), v.file, to); const all = await host.recordings(folder()), x = all.videos.find(q => q.file === (r.file || v.file)); if (!x || !video) return; Object.assign(v, x); video.src = v.url; video.currentTime = t; name.value = v.name; say.textContent = r.error || 'Renamed.'; };
    const b = (t, f) => { const x = el('button', 'plain', t); x.onclick = f; more.append(x); return x; }; b('Back to the list', () => list(v.file)); b('Show in its folder', () => host.showRecording(folder(), v.file));
    const del = b('Delete', async () => { if (!sure) { del.textContent = 'Press again to delete'; sure = setTimeout(() => { sure = 0; del.textContent = 'Delete'; }, 4000); return; } clearTimeout(sure); sure = 0; release(video); const r = await host.trashRecording(folder(), v.file); if (r.error) { say.textContent = r.error; video.src = v.url; del.textContent = 'Delete'; } else list(); });
    page.append(video, bar, about, row, say, more); root.append(page); video.play().catch(() => { }); play.focus();
  }
  function clear() { if (seen) seen.disconnect(); seen = null; if (video) release(video); const was = now; video = null; now = null; clearTimeout(sure); sure = 0; for (const v of box().querySelectorAll('.picture video')) release(v); box().textContent = ''; return was; }
  return { list, close: clear, /* true: went from a video back to the list */ back() { if (!now) return false; list(now.file); return true; } };
}
