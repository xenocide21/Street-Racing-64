/* Draws a picture from the lists of platform/gfx.c. The shaders work each pixel out the way the N64's RDP does: 320 x 240 pixels, three-point
   texture filter, 32 shades of each colour with its pattern of dots. Edges are smoothed as the console smooths them, and no more than that. */
'use strict';
function makeGL(canvas) {
  const gl = canvas.getContext('webgl2', { alpha: false, antialias: false, depth: false, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
  if (!gl) return null;
  const W = 320, H = 240, BLEND = 1, FOG = 2, ZTEST = 4, ZWRITE = 8, SQUARE = 16, BAYER = 32, BILINEAR = 64, MIP = 128, FLAT = 256, CLEARZ = 512, FILL = 1024;
  const textures = new Map(), programs = new Map(), WORDS = 22;

  function compile(vs, fs) {
    const p = gl.createProgram();
    for (const [kind, src] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) { const s = gl.createShader(kind); gl.shaderSource(s, '#version 300 es\nprecision highp float; precision highp int; precision highp sampler2D;\n' + src); gl.compileShader(s); gl.attachShader(p, s); if (!gl.getShaderParameter(s, gl.COMPILE_STATUS) && !gl.isContextLost()) throw new Error(gl.getShaderInfoLog(s) + src); }
    ['pos', 'st', 'col'].forEach((n, k) => gl.bindAttribLocation(p, k, n)); gl.linkProgram(p); if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(p));
    return p;
  }

  /* the colour combiner: (A - B) * C + D, for colour and alpha, once or twice */
  const at = n => ({ tex: [`t0.${n}`, `t1.${n}`], n });
  function combiner(hi, lo) {
    const two = hi >>> 31, z = 'vec3(0)', o = 'vec3(1)', swap = (s, second) => second ? s.replace(/t0|t1/g, m => m === 't0' ? 't1' : 't0') : s;
    const rgb = ['c.rgb', 't0.rgb', 't1.rgb', 'prim.rgb', 's.rgb', 'env.rgb'], alpha = ['c.a', 't0.a', 't1.a', 'prim.a', 's.a', 'env.a', '1.', '0.'];
    const mul = [...rgb, z, 'vec3(c.a)', 'vec3(t0.a)', 'vec3(t1.a)', 'vec3(prim.a)', 'vec3(s.a)', 'vec3(env.a)', z, z, z];
    const step = (a, b, c, d, aa, ab, ac, ad, second) => swap(`c = vec4((${[...rgb, o, z][a] || z} - ${rgb[b] || z}) * ${mul[c] || z} + ${[...rgb, o, z][d]}, (${alpha[aa]} - ${alpha[ab]}) * ${['0.', ...alpha.slice(1, 6), '0.', '0.'][ac]} + ${alpha[ad]}); c = clamp(c, 0., 1.);\n`, second);
    const first = [hi >>> 20 & 15, lo >>> 28 & 15, hi >>> 15 & 31, lo >>> 15 & 7, hi >>> 12 & 7, lo >>> 12 & 7, hi >>> 9 & 7, lo >>> 9 & 7], second = [hi >>> 5 & 15, lo >>> 24 & 15, hi & 31, lo >>> 6 & 7, lo >>> 21 & 7, lo >>> 3 & 7, lo >>> 18 & 7, lo & 7];
    return two ? step(...first, false) + step(...second, true) : step(...first, false);
  }

  const VS = `in vec4 pos; in vec2 st; in vec4 col; out vec2 uv; out vec4 shade; void main() { gl_Position = pos; uv = st; shade = col * pos.w; }`;       /* the RDP's shading runs evenly over the screen, not in depth */
  const DITHER = { [SQUARE]: '0,6,1,7,4,2,5,3,3,5,2,4,7,1,6,0', [BAYER]: '0,4,1,5,4,0,5,1,3,7,2,6,7,3,6,2' };
  const KEEP = BLEND | FOG | SQUARE | BAYER | BILINEAR | MIP | FILL | 0xf000;
  function program(d, k) {
    const flags = d[k + 4], cut = flags >>> 16 & 255 ? 1 : 0, picture = (d[k + 5] | 0) < 0 ? 1 : 0, key = d[k + 2] + ',' + d[k + 3] + ',' + (flags & KEEP) + cut + picture;
    let p = programs.get(key); if (p) return p;
    const has = f => flags & f, textured = d[k + 5] !== 0 && !has(FILL);
    const wrap = (n, on, mirror) => `int w${n}(int i, int l) { ${has(on) ? `int n = int(size.${n}) >> l, m = i & (n - 1); return ${has(mirror) ? '(i & n) != 0 ? n - 1 - m : m' : 'm'};` : `return clamp(i, int(clip.${n === 'x' ? 'x' : 'y'}) >> l, int(clip.${n === 'x' ? 'z' : 'w'}) >> l);`} }\n`;
    const fs = `uniform sampler2D tex; uniform vec4 prim, env, fog, clip; uniform vec2 size, off; uniform float least, most; in vec2 uv; in vec4 shade; out vec4 o;
${textured ? wrap('x', 1 << 12, 1 << 13) + wrap('y', 1 << 14, 1 << 15) + `
vec4 at(int x, int y, int l) { ${picture ? 'vec4 c = texelFetch(tex, ivec2(wx(x, 0), 239 - wy(y, 0)), 0); return vec4(c.rgb * 1.032, 1);' : 'return texelFetch(tex, ivec2(wx(x, l), wy(y, l)), l);'} }
vec4 look(vec2 q, int l) {
  q = floor(q * 32. / float(1 << l) + .01) / 32.; ivec2 i = ivec2(floor(q));
  ${has(BILINEAR) ? 'vec2 f = q - floor(q); vec4 b = at(i.x + 1, i.y, l), c = at(i.x, i.y + 1, l); if (f.x + f.y < 1.) { vec4 a = at(i.x, i.y, l); return a + f.x * (b - a) + f.y * (c - a); } vec4 d = at(i.x + 1, i.y + 1, l); return d + (1. - f.x) * (c - d) + (1. - f.y) * (b - d);' : 'return at(i.x, i.y, l);'}
}` : ''}
${flags & (SQUARE | BAYER) ? `const int D[16] = int[](${DITHER[flags & (SQUARE | BAYER)]});` : ''}
void main() {
  vec4 c = vec4(0), s = clamp(shade * gl_FragCoord.w, 0., 1.), t0 = vec4(1), t1 = vec4(1);
  ${textured ? `vec2 q = uv - off; ${has(MIP) ? `vec2 dx = abs(dFdx(uv)), dy = abs(dFdy(uv)); float lod = max(max(dx.x, dx.y), max(dy.x, dy.y)); int l = lod < 1. ? 0 : int(floor(log2(lod))); float part = lod < 1. ? 0. : lod / float(1 << l) - 1.; if (l >= int(most)) { l = int(most); part = 0.; }
  t0 = look(q, l); if (part > 0.) t0 = mix(t0, look(q, l + 1), floor(part * 32.) / 32.);` : 't0 = look(q, 0);'} t1 = t0;` : ''}
  ${has(FILL) ? 'c = vec4(prim.rgb, 1);' : combiner(d[k + 3], d[k + 2])}
  ${cut ? 'if (c.a < least) discard;' : ''}
  ${has(FOG) ? 'float g = floor(s.a * 31.9) / 32. + step(.99, s.a) / 32.; c.rgb = c.rgb * g + fog.rgb * (1. - g);' : ''}
  ivec2 p = ivec2(int(gl_FragCoord.x), 239 - int(gl_FragCoord.y)) & 3; float n = ${flags & (SQUARE | BAYER) ? '7. - float(D[p.y * 4 + p.x])' : '0.'};
  ${has(BLEND) ? `float a = floor(c.a * 31.9) / 32. + step(.985, c.a) / 32.; if (a <= 0.) discard; o = vec4(c.rgb * a + (n - 3.) / 255., a);` : 'o = vec4(min(floor((floor(c.rgb * 255. + .5) + n) / 8.), 31.) * 8. / 255., 1);'}
}`;
    p = { p: compile(VS, fs) }; for (const n of ['prim', 'env', 'fog', 'clip', 'size', 'off', 'least', 'most']) p[n] = gl.getUniformLocation(p.p, n); programs.set(key, p); return p;
  }

  const QUAD = `out vec2 at; void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; at = p; gl_Position = vec4(p * 2. - 1., 0, 1); }`;
  let copy, finish, output, vbo, vao, empty, smooth, plain, last, raw, pictures, shown = 0, undot, undotted, dedither = false;
  const linear = (t, f) => { gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE); };
  function surface(filter) { const t = gl.createTexture(), f = gl.createFramebuffer(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, W, H); linear(t, filter); gl.bindFramebuffer(gl.FRAMEBUFFER, f); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0); return { t, f }; }
  function start() {
    programs.clear(); canvas.width = 640; canvas.height = 480;
    copy = compile(QUAD, 'uniform sampler2D tex; out vec4 o; void main() { o = texelFetch(tex, ivec2(gl_FragCoord.xy), 0); }');
    finish = compile(QUAD, 'uniform sampler2D tex; out vec4 o; void main() { o = vec4(min(floor((texelFetch(tex, ivec2(gl_FragCoord.xy), 0).rgb * 255. + 3.5) / 8.), 31.) * 8. / 255., 1); }');
    output = compile(QUAD, 'uniform sampler2D tex; in vec2 at; out vec4 o; void main() { o = vec4(texture(tex, at).rgb, 1); }');
    /* the console's video output can take the dots out of the 16-bit picture: each colour goes one step of 8 bits towards each of its eight neighbours */
    undot = compile(QUAD, `uniform sampler2D tex; out vec4 o; vec3 five(ivec2 p) { return floor(texelFetch(tex, clamp(p, ivec2(0), ivec2(${W - 1}, ${H - 1})), 0).rgb * 255. / 8. + .5); }
      void main() { ivec2 p = ivec2(gl_FragCoord.xy); vec3 c = five(p), n = vec3(0); for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) n += sign(five(p + ivec2(x, y)) - c); o = vec4((c * 8. + n) / 255., 1); }`);
    vao = gl.createVertexArray(); empty = gl.createVertexArray(); vbo = gl.createBuffer(); gl.bindVertexArray(vao); gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.enableVertexAttribArray(0); gl.enableVertexAttribArray(1); gl.enableVertexAttribArray(2); gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 28, 0); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 28, 16); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 28, 24);
    smooth = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, smooth); const n = Math.min(4, gl.getParameter(gl.MAX_SAMPLES));
    for (const [a, f] of [[gl.COLOR_ATTACHMENT0, gl.RGBA8], [gl.DEPTH_ATTACHMENT, gl.DEPTH_COMPONENT24]]) { const r = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, r); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, f, W, H); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, a, gl.RENDERBUFFER, r); }
    plain = surface(gl.NEAREST); undotted = surface(gl.LINEAR); pictures = [0, 1, 2].map(() => surface(gl.LINEAR)); gl.enable(gl.SCISSOR_TEST); gl.depthFunc(gl.LEQUAL); gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    for (const t of textures.values()) upload(t);
  }
  function upload(t) { t.t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t.t); gl.texStorage2D(gl.TEXTURE_2D, t.levels, gl.RGBA8, t.w, t.h); linear(t.t, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST_MIPMAP_NEAREST); let at = 0; for (let l = 0; l < t.levels; l++) { const w = Math.max(1, t.w >> l), h = Math.max(1, t.h >> l); gl.texSubImage2D(gl.TEXTURE_2D, l, 0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, t.px.subarray(at, at += w * h * 4)); } }
  function whole(p, tex, to, w, h) { gl.bindFramebuffer(gl.FRAMEBUFFER, to); gl.viewport(0, 0, w, h); gl.scissor(0, 0, w, h); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.useProgram(p); gl.bindVertexArray(empty); gl.bindTexture(gl.TEXTURE_2D, tex); gl.drawArrays(gl.TRIANGLES, 0, 3); }
  canvas.addEventListener('webglcontextlost', e => e.preventDefault()); canvas.addEventListener('webglcontextrestored', start); start();

  const stats = { draws: 0, vertices: 0, programs };
  return {
    stats,
    texture(id, w, h, px, levels) { let n = 0; for (let l = 0; l < levels; l++) n += Math.max(1, w >> l) * Math.max(1, h >> l) * 4; const t = { w, h, levels, px: HEAPU8.slice(px, px + n) }; textures.set(id, t); upload(t); },
    free(id) { const t = textures.get(id); if (t) gl.deleteTexture(t.t); textures.delete(id); },
    picture(target, vert, nvert, draw, ndraw) {
      if (gl.isContextLost()) return;
      const d = new Uint32Array(HEAPU8.buffer, draw, ndraw * WORDS), f = new Float32Array(HEAPU8.buffer, draw, ndraw * WORDS); stats.draws = ndraw; stats.vertices = nvert;
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo); gl.bufferData(gl.ARRAY_BUFFER, HEAPU8.subarray(vert, vert + nvert * 28), gl.STREAM_DRAW);
      /* the scene is drawn with smooth edges, what lies flat over it without */
      let soft = true, solid = false; const go = () => { gl.bindFramebuffer(gl.FRAMEBUFFER, soft ? smooth : plain.f); gl.viewport(0, 0, W, H); gl.bindVertexArray(vao); };
      go(); let used = null, bound = null;
      for (let n = 0, k = 0; n < ndraw; n++, k += WORDS) {
        const flags = d[k + 4], flat = flags & FLAT;
        if (flags & CLEARZ) { gl.scissor(0, 0, W, H); gl.depthMask(true); gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT); continue; }
        if (flat && solid && soft) { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, smooth); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, plain.f); gl.scissor(0, 0, W, H); gl.blitFramebuffer(0, 0, W, H, 0, 0, W, H, gl.COLOR_BUFFER_BIT, gl.NEAREST); soft = false; go(); }
        else if (!flat) { if (!soft) { whole(copy, plain.t, smooth, W, H); soft = true; used = bound = null; go(); } solid = true; }
        const p = program(d, k); if (p !== used) { gl.useProgram(p.p); used = p; }
        const tex = d[k + 5] | 0, t = tex < 0 ? pictures[-1 - tex] : textures.get(tex); if (t && t.t !== bound) { gl.bindTexture(gl.TEXTURE_2D, t.t); bound = t.t; }
        const colour = (u, c) => { if (u) gl.uniform4f(u, (c & 255) / 255, (c >>> 8 & 255) / 255, (c >>> 16 & 255) / 255, (c >>> 24) / 255); };
        colour(p.prim, d[k + 6]); colour(p.env, d[k + 7]); colour(p.fog, d[k + 8]);
        if (p.size) gl.uniform2f(p.size, f[k + 13], f[k + 14]); if (p.off) gl.uniform2f(p.off, f[k + 15], f[k + 16]); if (p.clip) gl.uniform4f(p.clip, f[k + 17], f[k + 18], f[k + 19], f[k + 20]); if (p.least) gl.uniform1f(p.least, (flags >>> 16 & 255) / 255); if (p.most) gl.uniform1f(p.most, d[k + 21] - 1);
        const x0 = d[k + 9] | 0, y0 = d[k + 10] | 0, x1 = d[k + 11] | 0, y1 = d[k + 12] | 0; gl.scissor(x0, H - y1, Math.max(0, x1 - x0), Math.max(0, y1 - y0));
        if (flags & BLEND) { gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA); } else gl.disable(gl.BLEND);
        if (!flat && flags & (ZTEST | ZWRITE)) { gl.enable(gl.DEPTH_TEST); gl.depthFunc(flags & ZTEST ? gl.LEQUAL : gl.ALWAYS); gl.depthMask(!!(flags & ZWRITE)); } else gl.disable(gl.DEPTH_TEST);
        gl.drawArrays(gl.TRIANGLES, d[k], d[k + 1]);
      }
      if (soft) { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, smooth); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, plain.f); gl.scissor(0, 0, W, H); gl.blitFramebuffer(0, 0, W, H, 0, 0, W, H, gl.COLOR_BUFFER_BIT, gl.NEAREST); }
      whole(finish, plain.t, pictures[target].f, W, H);
    },
    show(target) { if (gl.isContextLost()) return; let t = pictures[shown = target].t; if (dedither) { whole(undot, t, undotted.f, W, H); t = undotted.t; } whole(output, t, null, canvas.width, canvas.height); },
    clean(on) { dedither = !!on; }
  };
}
