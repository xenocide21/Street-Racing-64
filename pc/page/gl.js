/* Draws a picture from the lists of web/platform/gfx.c, as finely as the settings ask for. Two ways:
   clean     any number of lines, the graphics card's own texture filters, all shades of colour
   original  240 lines, worked out pixel by pixel the way the N64's RDP does it (as in web/page/gl.js, the browser demo) */
'use strict';
/* global HEAPU8 */
function makeGL(canvas) {
  const gl = canvas.getContext('webgl2', { alpha: false, antialias: false, depth: false, preserveDrawingBuffer: true, powerPreference: 'high-performance' });
  if (!gl) return null;
  const BLEND = 1, FOG = 2, ZTEST = 4, ZWRITE = 8, SQUARE = 16, BAYER = 32, BILINEAR = 64, MIP = 128, FLAT = 256, CLEARZ = 512, FILL = 1024;
  const SWRAP = 1 << 12, SMIRROR = 1 << 13, TWRAP = 1 << 14, TMIRROR = 1 << 15, WORDS = 22;
  const fittedVisors=new Map();
  const textures = new Map(), programs = new Map(), samplers = new Map(), fonts = new Map();
  const look = { lines: 240, wide: 1, samples: 0, original: false, smooth: true, sharp: false }; let W = 320, H = 240;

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

  const UNIFORMS = ['prim', 'env', 'fog', 'clip', 'size', 'off', 'least', 'most'], DECLARED = 'uniform sampler2D tex; uniform vec4 prim, env, fog, clip; uniform vec2 size, off; uniform float least, most; in vec2 uv; out vec4 o;\n';
  const DITHER = { [SQUARE]: '0,6,1,7,4,2,5,3,3,5,2,4,7,1,6,0', [BAYER]: '0,4,1,5,4,0,5,1,3,7,2,6,7,3,6,2' };
  const KEEP = BLEND | FOG | SQUARE | BAYER | BILINEAR | MIP | FILL | 0xf000, KEEP_CLEAN = BLEND | FOG | BILINEAR | FILL | FLAT | 0xf000;

  /* ---- clean: the RDP's sums, but in full, and what WebGL can do itself is left to it */
  function clean(d, k, flags, cut, picture, material) {
    const has = f => flags & f, textured = d[k + 5] !== 0 && !has(FILL), smooth = cut && look.samples > 0 && !has(BLEND);
    /* flat things name the edges of the texture's pixels, the scene their middles */
    const place = picture ? `q = clamp(q, clip.xy, clip.zw + 1.); q = vec2((q.x - ${(160 * (1 - look.wide)).toFixed(4)}) / ${(320 * look.wide).toFixed(4)}, 1. - q.y / 240.);`
      : has(FLAT) ? 'q = clamp(q, clip.xy + .5, clip.zw + .5) / size;' : `q = (q${has(BILINEAR) ? ' + .5' : ''}) / size;`;
    return compile(instrumentShaders[material] && !textured ? instrumentVertex : 'in vec4 pos; in vec2 st; in vec4 col; out vec2 uv; out vec4 shade; void main() { gl_Position = pos; uv = st; shade = col; }', DECLARED + `in vec4 shade;
uniform sampler2D mirrorCity;
void main() {
  vec4 c = vec4(0), s = shade, t0 = vec4(1), t1 = vec4(1);
  ${textured ? `vec2 q = uv - off; ${place} t0 = texture(tex, q); ${picture ? 't0.a = 1.;' : ''} t1 = t0;` : ''}
  ${has(FILL) ? 'c = vec4(prim.rgb, 1);' : combiner(d[k + 3], d[k + 2])}
  ${instrumentShaders[material] || (material==='treeBed' ? treeBedMaterial : material==='treeOff' ? 'if(uv.x < -890.)discard;' : material==='span' ? spanMaterial : textured && material ? nightMaterials[material] : '')}
  ${smooth ? 'c.a = clamp((c.a - least) / max(fwidth(c.a), .001) + .5, 0., 1.); if (c.a <= 0.) discard;' : cut ? 'if (c.a < least) discard;' : ''}
  ${has(FOG) ? 'c.rgb = mix(fog.rgb, c.rgb, s.a);' : ''}
  ${has(BLEND) ? 'if (c.a <= .002) discard; o = vec4(c.rgb * c.a, c.a);' : `ivec2 p = ivec2(gl_FragCoord.xy) & 1; o = vec4(c.rgb + (float((p.x ^ p.y) * 2 + p.y) - 1.5) / 1020., ${smooth ? 'c.a' : '1'});`}
}`);
  }
  /* ---- original: see web/page/gl.js */
  function original(d, k, flags, cut, picture, material) {
    const has = f => flags & f, textured = d[k + 5] !== 0 && !has(FILL), left = Math.round(160 * (1 - look.wide));
    const wrap = (n, on, mirror) => `int w${n}(int i, int l) { ${has(on) ? `int n = int(size.${n}) >> l, m = i & (n - 1); return ${has(mirror) ? '(i & n) != 0 ? n - 1 - m : m' : 'm'};` : `return clamp(i, int(clip.${n === 'x' ? 'x' : 'y'}) >> l, int(clip.${n === 'x' ? 'z' : 'w'}) >> l);`} }\n`;
    return compile('in vec4 pos; in vec2 st; in vec4 col; out vec2 uv; out vec4 shade; void main() { gl_Position = pos; uv = st; shade = col * pos.w; }', DECLARED + `in vec4 shade;
${textured ? wrap('x', SWRAP, SMIRROR) + wrap('y', TWRAP, TMIRROR) + `
vec4 at(int x, int y, int l) { ${picture ? `vec4 c = texelFetch(tex, ivec2(wx(x, 0) - ${left}, 239 - wy(y, 0)), 0); return vec4(c.rgb * 1.032, 1);` : 'return texelFetch(tex, ivec2(wx(x, l), wy(y, l)), l);'} }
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
  ${material==='treeOff' ? 'if(uv.x < -890.)discard;' : ''}
  ${cut ? 'if (c.a < least) discard;' : ''}
  ${has(FOG) ? 'float g = floor(s.a * 31.9) / 32. + step(.99, s.a) / 32.; c.rgb = c.rgb * g + fog.rgb * (1. - g);' : ''}
  ivec2 p = ivec2(int(gl_FragCoord.x), 239 - int(gl_FragCoord.y)) & 3; float n = ${flags & (SQUARE | BAYER) ? '7. - float(D[p.y * 4 + p.x])' : '0.'};
  ${has(BLEND) ? 'float a = floor(c.a * 31.9) / 32. + step(.985, c.a) / 32.; if (a <= 0.) discard; o = vec4(c.rgb * a + (n - 3.) / 255., a);' : 'o = vec4(min(floor((floor(c.rgb * 255. + .5) + n) / 8.), 31.) * 8. / 255., 1);'}
}`);
  }
  function program(d, k, material) {
    const flags = d[k + 4], cut = flags >>> 16 & 255 ? 1 : 0, picture = (d[k + 5] | 0) < 0 ? 1 : 0, some = d[k + 5] ? 1 : 0, key = d[k + 2] + ',' + d[k + 3] + ',' + (flags & (look.original ? KEEP : KEEP_CLEAN)) + ',' + (cut | picture << 1 | some << 2);
    let p = programs.get(key+material); if (p) return p;
    p = { p: (look.original ? original : clean)(d, k, material==='glass'? flags|BLEND : flags, cut, picture, material) };
    for (const n of UNIFORMS) p[n] = gl.getUniformLocation(p.p, n);
    if(instrumentShaders[material])p.first=gl.getUniformLocation(p.p,'first');
    if (material === 'road') p.mirror = gl.getUniformLocation(p.p,'mirrorCity');
    programs.set(key+material, p); return p;
  }

  const QUAD = 'out vec2 at; void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.; at = p; gl_Position = vec4(p * 2. - 1., 0, 1); }';
  let vbo, vao, empty, many, shallow, pictures = [], plain, finish, output, undot, undotted, dedither = false, shown = 0, most, ready = false;
  const edges = f => { gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE); };
  let mirror, halo, scratch, bloom, bw, bh, edgePass, detail, horizon;
  function surface(filter, width=W, height=H) { const t = gl.createTexture(), f = gl.createFramebuffer(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width, height); edges(filter); gl.bindFramebuffer(gl.FRAMEBUFFER, f); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0); gl.clearColor(0, 0, 0, 1); gl.disable(gl.SCISSOR_TEST); gl.clear(gl.COLOR_BUFFER_BIT); gl.enable(gl.SCISSOR_TEST); return { t, f }; }
  const drop = s => { if (s) { gl.deleteTexture(s.t); gl.deleteFramebuffer(s.f); } };
  /* the surfaces are as large as the settings say; what was in the last pictures is carried over, for the game may show one of them again */
  function surfaces() {
    const old = pictures, ow = W, oh = H; H = look.original ? 240 : Math.max(120, Math.min(most, Math.round(look.lines))); W = Math.min(most, Math.round(H * 4 / 3 * look.wide / 2) * 2);
    drop(plain); drop(undotted); if (many) { gl.deleteFramebuffer(many.f); gl.deleteRenderbuffer(many.c); } if (shallow) gl.deleteRenderbuffer(shallow); many = plain = undotted = null;
    const n = Math.min(look.original ? 4 : look.samples, gl.getParameter(gl.MAX_SAMPLES)); pictures = [0, 1, 2].map(() => surface(gl.LINEAR));
    old.forEach((o, k) => { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, o.f); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, pictures[k].f); gl.disable(gl.SCISSOR_TEST); gl.blitFramebuffer(0, 0, ow, oh, 0, 0, W, H, gl.COLOR_BUFFER_BIT, gl.LINEAR); gl.enable(gl.SCISSOR_TEST); drop(o); });
    shallow = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, shallow);
    if (n > 1) {
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, gl.DEPTH_COMPONENT24, W, H); many = { f: gl.createFramebuffer(), c: gl.createRenderbuffer() }; gl.bindRenderbuffer(gl.RENDERBUFFER, many.c); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, gl.RGBA8, W, H);
      gl.bindFramebuffer(gl.FRAMEBUFFER, many.f); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, many.c); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, shallow);
    } else {
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, W, H); for (const p of pictures) { gl.bindFramebuffer(gl.FRAMEBUFFER, p.f); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, shallow); }
    }
    if (look.original) { plain = surface(gl.NEAREST); undotted = surface(gl.LINEAR); }
    drop(mirror); drop(halo); drop(scratch);
    mirror = halo = scratch = null;
    if (look.night) {
      bw = Math.ceil(W/4); bh = Math.ceil(H/4);
      mirror = surface(gl.LINEAR);
      halo = surface(gl.LINEAR,bw,bh); scratch = surface(gl.LINEAR,bw,bh);
      bloom ||= nightBloom(compile,QUAD);
    }
  }
  let anisotropic = null;
  function start() {
    mirror = halo = scratch = bloom = edgePass = detail = horizon = null;
    programs.clear(); samplers.clear(); pictures = []; many = shallow = plain = undotted = null; most = gl.getParameter(gl.MAX_TEXTURE_SIZE); anisotropic = gl.getExtension('EXT_texture_filter_anisotropic');
    finish = compile(QUAD, 'uniform sampler2D tex; out vec4 o; void main() { o = vec4(min(floor((texelFetch(tex, ivec2(gl_FragCoord.xy), 0).rgb * 255. + 3.5) / 8.), 31.) * 8. / 255., 1); }');
    /* shown smaller than it was drawn, a point of the screen is the mean of all that lies under it */
    output = compile(QUAD, `uniform sampler2D tex; uniform vec2 step; uniform float n; in vec2 at; out vec4 o; void main() { if (n < 2.) { o = vec4(texture(tex, at).rgb, 1); return; } vec3 c = vec3(0); for (float y = 0.; y < n; y++) for (float x = 0.; x < n; x++) c += texture(tex, at + step * ((vec2(x, y) + .5) / n - .5)).rgb; o = vec4(c / (n * n), 1); }`);
    /* the console's video output can take the dots out of the 16-bit picture: each colour goes one step of 8 bits towards each of its eight neighbours */
    undot = compile(QUAD, `uniform sampler2D tex; out vec4 o; ivec2 most; vec3 five(ivec2 p) { return floor(texelFetch(tex, clamp(p, ivec2(0), most), 0).rgb * 255. / 8. + .5); }
      void main() { most = textureSize(tex, 0) - 1; ivec2 p = ivec2(gl_FragCoord.xy); vec3 c = five(p), n = vec3(0); for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++) n += sign(five(p + ivec2(x, y)) - c); o = vec4((c * 8. + n) / 255., 1); }`);
    vao = gl.createVertexArray(); empty = gl.createVertexArray(); vbo = gl.createBuffer(); gl.bindVertexArray(vao); gl.bindBuffer(gl.ARRAY_BUFFER, vbo);
    gl.enableVertexAttribArray(0); gl.enableVertexAttribArray(1); gl.enableVertexAttribArray(2); gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 28, 0); gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 28, 16); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 28, 24);
    gl.enable(gl.SCISSOR_TEST); gl.depthFunc(gl.LEQUAL); gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    surfaces(); for (const t of textures.values()) if (t.px) { upload(t); t.b = null; if (t.fine) finer(t); } for (const f of fonts.values()) letters(f); ready = true;
  }
  /* the levels that came with the texture, and below them those that WebGL makes, down to a single pixel */
  function upload(t) {
    t.t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t.t); const all = 1 + Math.floor(Math.log2(Math.max(t.w, t.h))); gl.texStorage2D(gl.TEXTURE_2D, all, gl.RGBA8, t.w, t.h); edges(gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST_MIPMAP_NEAREST);
    let at = 0; for (let l = 0; l < t.levels; l++) { const w = Math.max(1, t.w >> l), h = Math.max(1, t.h >> l); gl.texSubImage2D(gl.TEXTURE_2D, l, 0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, t.px.subarray(at, at += w * h * 4)); }
    if (t.levels < all) { gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_BASE_LEVEL, t.levels - 1); gl.generateMipmap(gl.TEXTURE_2D); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_BASE_LEVEL, 0); }
  }
  function sampler(flags, t) {
    const flat = flags & FLAT, smooth = flags & BILINEAR && look.smooth, deep = !flat && smooth ? flags & MIP ? 2 : 1 : 0, fine = t.b ? 1 : 0, key = (flags & 0xf000) | (smooth || fine ? 1 : 0) | deep << 1 | fine << 3; let s = samplers.get(key); if (s) return s;
    s = gl.createSampler(); const set = (n, v) => gl.samplerParameteri(s, n, v), way = (on, mirror) => flags & on ? flags & mirror ? gl.MIRRORED_REPEAT : gl.REPEAT : gl.CLAMP_TO_EDGE;
    set(gl.TEXTURE_WRAP_S, way(SWRAP, SMIRROR)); set(gl.TEXTURE_WRAP_T, way(TWRAP, TMIRROR)); set(gl.TEXTURE_MAG_FILTER, smooth || fine ? gl.LINEAR : gl.NEAREST);
    /* a texture that the console draws without its smaller copies may hold several pictures side by side: only the first two copies, or they run into each other */
    set(gl.TEXTURE_MIN_FILTER, deep || fine ? gl.LINEAR_MIPMAP_LINEAR : flat || smooth ? gl.LINEAR : gl.NEAREST_MIPMAP_LINEAR); if (deep !== 2 && !fine) gl.samplerParameterf(s, gl.TEXTURE_MAX_LOD, flat ? 0 : 2);
    if (deep && anisotropic && look.aniso > 1) gl.samplerParameterf(s, anisotropic.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(look.aniso, gl.getParameter(anisotropic.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
    samplers.set(key, s); return s;
  }
  function refreshPack(t) {
    if (!t.sprite) return;
    if (t.b) gl.deleteTexture(t.b);
    t.b = t.fine = null;
    if (!look.hd) return;
    try {
      t.fine = hdTexture(t.sprite, t);
      if (t.fine && !gl.isContextLost()) finer(t);
    } catch (error) {
      console.warn('Using original texture', t.sprite, error);
      if (t.b) gl.deleteTexture(t.b);
      t.b = t.fine = null;
    }
  }
  function finer(t) { if (t.b) gl.deleteTexture(t.b); t.b = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t.b); gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, t.fine); gl.generateMipmap(gl.TEXTURE_2D); }
  /* letters from the font files themselves, as large as they stand on the screen: white where the letter is, black round it. Their places in the picture are the game's (cells) */
  function letters(f) {
    let k = Math.max(1, Math.min(8, Math.ceil(H / 240))); while (k > 1 && Math.max(f.w, f.h) * k > most) k--;
    const c = new OffscreenCanvas(f.w * k, f.h * k), x = c.getContext('2d', { willReadFrequently: true }), both = [];
    x.font = `${f.size * k}px ${f.face}`; x.textBaseline = 'alphabetic'; x.lineJoin = x.lineCap = 'round'; x.lineWidth = 2 * k; x.fillStyle = x.strokeStyle = '#fff';
    // Fit smooth lettering inside the original glyph bounds. The game's
    // spacing, line breaks and clickable rectangles stay unchanged.
    const glyphs=f.cells.map(l=>{
      const m=x.measureText(l.s);
      return {...l,left:l.x*k-m.actualBoundingBoxLeft,width:m.actualBoundingBoxLeft+m.actualBoundingBoxRight};
    });
    if(look.hd){
      x.font='bold '+f.size*k*(f.face==='Pixel'?.89:.97)+'px Arial, sans-serif';
      x.lineWidth=1.32*k;
    }
    for(const pass of [0,1]){
      x.clearRect(0,0,c.width,c.height);
      for(const l of glyphs){
        let px=l.x*k,py=l.y*k;
        if(look.hd&&l.width>0){
          const m=x.measureText(l.s);
          px=l.left+Math.max(0,(l.width-m.width)*.5);
          if(pass)x.strokeText(l.s,px,py,l.width+.25*k);
          x.fillText(l.s,px,py,l.width+.25*k);
        }else{
          if(pass)x.strokeText(l.s,px,py);
          x.fillText(l.s,px,py);
        }
      }
      both.push(x.getImageData(0,0,c.width,c.height).data);
    }
    const [fill, line] = both, px = new Uint8Array(fill.length); for (let n = 0; n < px.length; n += 4) { const a = line[n + 3], v = fill[n + 3]; px[n] = px[n + 1] = px[n + 2] = a ? Math.min(255, v * 255 / a) : 0; px[n + 3] = a; }
    const was = textures.get(f.id); if (was && was.t && ready) gl.deleteTexture(was.t); const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, c.width, c.height, 0, gl.RGBA, gl.UNSIGNED_BYTE, px); edges(gl.LINEAR); textures.set(f.id, { t });
  }
  function whole(p, tex, to, w, h, x = 0, y = 0) { gl.bindFramebuffer(gl.FRAMEBUFFER, to); gl.viewport(x, y, w, h); gl.scissor(x, y, w, h); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST); gl.depthMask(false); gl.useProgram(p); gl.bindVertexArray(empty); gl.bindSampler(0, null); gl.bindTexture(gl.TEXTURE_2D, tex); gl.drawArrays(gl.TRIANGLES, 0, 3); }
  canvas.addEventListener('webglcontextlost', e => e.preventDefault()); canvas.addEventListener('webglcontextrestored', () => { ready = false; start(); }); start();

  const stats = { draws: 0, vertices: 0, programs };
  const api = {
    stats, gl, look,
    get size() { return [W, H]; },
    /* what changed in the settings */
    set(to) {
      const was = { ...look }; Object.assign(look, to);
      if (was.hd !== look.hd) textures.forEach(refreshPack);
      if (gl.isContextLost()) return;
      const other = (...n) => n.some(k => was[k] !== look[k]);
      if (other('smooth', 'aniso')) { samplers.forEach(s => gl.deleteSampler(s)); samplers.clear(); }
      if (other('wide', 'samples', 'original')) { programs.forEach(p => gl.deleteProgram(p.p)); programs.clear(); }
      if (other('lines', 'wide', 'samples', 'original', 'night', 'hd')) { surfaces(); fonts.forEach(letters); }
    },
    texture(id, w, h, px, levels) { let n = 0; for (let l = 0; l < levels; l++) n += Math.max(1, w >> l) * Math.max(1, h >> l) * 4; const t = { w, h, levels, px: HEAPU8.slice(px, px + n) }; textures.set(id, t); if (!gl.isContextLost()) upload(t); },
    free(id) { const t = textures.get(id); if (t) { gl.deleteTexture(t.t); if (t.b) gl.deleteTexture(t.b); } textures.delete(id); },
    /* Keep the cartridge dimensions for UVs, including when the HD pack is active. */
    sprite(id, path) {
      const t = textures.get(id), match = /\/gfx\/(\w+)\.sprite$/.exec(path);
      if (t && match) { t.sprite = match[1]; t.material = nightMaterial(t.sprite); refreshPack(t); }
    },
    better(id, image) { const t = textures.get(id); if (!t) return; t.fine = image; if (!gl.isContextLost()) finer(t); },
    font(f) { fonts.set(f.id, f); if (!gl.isContextLost()) letters(f); },
    picture(target, vert, nvert, draw, ndraw) {
      if (gl.isContextLost()) return;
      const d = new Uint32Array(HEAPU8.buffer, draw, ndraw * WORDS), f = new Float32Array(HEAPU8.buffer, draw, ndraw * WORDS); stats.draws = ndraw; stats.vertices = nvert;
      gl.bindBuffer(gl.ARRAY_BUFFER, vbo); gl.bufferData(gl.ARRAY_BUFFER, HEAPU8.subarray(vert, vert + nvert * 28), gl.STREAM_DRAW);
      const to = many ? many.f : look.original ? plain.f : pictures[target].f, kx = W / (320 * look.wide), ky = H / 240, left = 160 * (1 - look.wide), round = Math.round;
      gl.bindFramebuffer(gl.FRAMEBUFFER, to); gl.viewport(0, 0, W, H); gl.bindVertexArray(vao); if (many) gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
      let used = null, bound = null, filter = null, cover = false, sc = [-1, 0, 0, 0], state = -1; const now = new Uint32Array(3), scissor = (x, y, w, h) => { if (x !== sc[0] || y !== sc[1] || w !== sc[2] || h !== sc[3]) gl.scissor(...sc = [x, y, w, h]); };
      let reflected = false, skyDrawn = false;
      const vertices=new Float32Array(HEAPU8.buffer,vert,nvert*7);
      const bytes=HEAPU8.subarray(vert,vert+nvert*28);
      // Glass shares the paint reflection map but uses the two-cycle combiner.
      // Draw it after opaque cabin parts in each separate car pass, including
      // the mirrored pass, before drawing street lighting and overlays.
      // The cartridge omits visor pieces during the entire door animation.
      // Retain the nearest closed fitment, including removal, until it ends.
      const opened=new Set(),nearest=new Map();
      const frames=new Map(),order=[],panes=[],options=new Map(),rigs=[],hubs=[],glows=[];
      for(let k=0;k<ndraw*WORDS;k+=WORDS){
        const sprite=textures.get(d[k+5])?.sprite;
        if(look.hd&&sprite==='glow')glows.push(k);
        if(sprite==='parts'||sprite==='rimsa'||sprite==='rimsb')
          readFrames(vertices,d[k],d[k+1],frames);
        if(look.hd && sprite==='env' && d[k+3]>>>31) { panes.push(k); continue; }
        if(panes.length && !['parts','lamps','carbon','rimsa','rimsb'].includes(sprite)){
          order.push(...panes);panes.length=0;
        }
        order.push(k);
      }
      order.push(...panes);
      for(const marker of frames.values()){
        const {id,m,frame:key}=marker;
        if(!m||id>=943)continue;
        if(look.hd)collectRunningGear(marker,rigs,hubs);
        const info=bodyDetails.get(id);
        if(!info)continue;
        const {vehicle,part,side}=info;
        if(part===92||(part===93&&side)){opened.add(vehicle);continue;}
        const cfg=options.get(key)||{parts:[]};
        cfg.parts.push(id);
        if(part===93){
          cfg.depth=m[15];
          if(!nearest.has(vehicle)||cfg.depth<nearest.get(vehicle).depth)nearest.set(vehicle,cfg);
        }else if(part===77||part===78)cfg.visor=part;
        else if(info.kit)cfg.wide=part-30;
        else if(part>=57&&part<=59)cfg.roof=part;
        options.set(key,cfg);
      }
      for(const [vehicle,cfg] of nearest)if(!opened.has(vehicle))fittedVisors.set(vehicle,cfg.visor||0);
      for(const vehicle of opened)options.set('visor'+vehicle,fittedVisors.get(vehicle)||0);
      if(rigs.length)matchHubs(rigs,hubs,options);
      if(rigs.length&&glows.length)matchLampGlows(vertices,bytes,d,glows,rigs,options);
      if(look.hd)reflectDetails(frames,rigs,options);
      for (const k of order) {
        const flags = d[k + 4], flat = flags & FLAT;
        if (flags & CLEARZ) { scissor(0, 0, W, H); gl.depthMask(true); state = -1; gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT); continue; }
        const tex = d[k + 5] | 0, t = tex < 0 ? pictures[-1 - tex] : textures.get(tex);
        if(look.hd && t?.sprite==='skyline'){
          if(!skyDrawn){
            scissor(0,0,W,H);
            gl.disable(gl.BLEND);gl.disable(gl.DEPTH_TEST);gl.depthMask(false);
            gl.bindVertexArray(empty);
            horizon ||= nightHorizon(gl,compile,QUAD);
            horizon(vertices,d[k]*7,look.wide);
            gl.bindVertexArray(vao);used=null;state=-1;skyDrawn=true;
          }
          continue;
        }
        const glass=look.hd && t?.sprite==='env' && (d[k+3]>>>31);
        const material = !flat && t?.sprite==='tree' ? (look.hd ? 'treeBed' : 'treeOff') : look.hd && flat && tex>=0 ? instrumentMaterial(vertices,d,k,t,look.wide) : look.hd && !flat && !tex ? 'span' : glass ? 'glass' : mirror && !flat && t && t.material || '';
        if (material === 'road' && !reflected) {
          // The mirrored scene is complete just before the first road draw.
          // Resolve once, keeping the live depth buffer for the real city.
          scissor(0,0,W,H);
          gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER,mirror.f);
          gl.blitFramebuffer(0,0,W,H,0,0,W,H,gl.COLOR_BUFFER_BIT,gl.NEAREST);
          gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER,to);
          gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D,mirror.t);
          gl.activeTexture(gl.TEXTURE0); reflected = true;options.set('scene',mirror.t);
        }
        const p = program(d,k,material), fresh = p !== used;
        if (fresh) { gl.useProgram(p.p); used = p; if(p.mirror) gl.uniform1i(p.mirror,1); }
        if(p.first)gl.uniform1i(p.first,d[k]);
        if (t) { const name = t.b && !look.original ? t.b : t.t; if (name !== bound) { gl.bindTexture(gl.TEXTURE_2D, name); bound = name; } const s = look.original || tex < 0 ? null : sampler(material==='navMap'?flags|BILINEAR:flags, t); if (s !== filter) { gl.bindSampler(0, s); filter = s; } }
        const colour = (u, n) => { const c = d[k + 6 + n]; if (u && (fresh || p.is[n] !== c)) { gl.uniform4f(u, (c & 255) / 255, (c >>> 8 & 255) / 255, (c >>> 16 & 255) / 255, (c >>> 24) / 255); p.is[n] = c; } };
        p.is = p.is || now.slice(); colour(p.prim, 0); colour(p.env, 1); colour(p.fog, 2);
        if (p.size) gl.uniform2f(p.size, f[k + 13], f[k + 14]); if (p.off) gl.uniform2f(p.off, f[k + 15], f[k + 16]); if (p.clip) gl.uniform4f(p.clip, f[k + 17], f[k + 18], f[k + 19], f[k + 20]); if (p.least) gl.uniform1f(p.least, (flags >>> 16 & 255) / 255); if (p.most) gl.uniform1f(p.most, d[k + 21] - 1);
        const x0 = d[k + 9] | 0, y0 = d[k + 10] | 0, x1 = d[k + 11] | 0, y1 = d[k + 12] | 0, X0 = x0 <= 0 ? 0 : round((x0 - left) * kx), X1 = x1 >= 320 ? W : round((x1 - left) * kx), Y0 = round(y0 * ky), Y1 = round(y1 * ky); scissor(X0, H - Y1, Math.max(0, X1 - X0), Math.max(0, Y1 - Y0));
        const want = glass ? BLEND|ZTEST|ZWRITE : (flags & BLEND) | (flat ? 0 : flags & (ZTEST | ZWRITE));
        if (want !== state) {
          state = want; if (want & BLEND) { gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA); } else gl.disable(gl.BLEND);
          if (want & (ZTEST | ZWRITE)) { gl.enable(gl.DEPTH_TEST); gl.depthFunc(want & ZTEST ? gl.LEQUAL : gl.ALWAYS); gl.depthMask(!!(want & ZWRITE)); } else gl.disable(gl.DEPTH_TEST);
        }
        const smooth = !!(many && !look.original && flags >>> 16 & 255 && !(flags & BLEND)); if (smooth !== cover) { cover = smooth; if (cover) gl.enable(gl.SAMPLE_ALPHA_TO_COVERAGE); else gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE); }
        if (t && (t.sprite==='parts' || t.sprite==='rimsa' || t.sprite==='rimsb')) {
          detail ||= detailRenderer(gl,compile,vao);
          detail(frames,bytes,d[k],d[k+1],d[k+6],d[k+8],p.p,look.hd,options);
        } else if(options.has('skip'+k)){
          let start=d[k];
          for(const i of options.get('skip'+k)){
            if(i>start)gl.drawArrays(gl.TRIANGLES,start,i-start);
            start=i+3;
          }
          if(start<d[k]+d[k+1])gl.drawArrays(gl.TRIANGLES,start,d[k]+d[k+1]-start);
        } else gl.drawArrays(gl.TRIANGLES, d[k], d[k + 1]);
      }
      if (cover) gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
      if (many) { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, many.f); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, look.original ? plain.f : pictures[target].f); gl.scissor(0, 0, W, H); gl.blitFramebuffer(0, 0, W, H, 0, 0, W, H, gl.COLOR_BUFFER_BIT, gl.NEAREST); }
      if (look.original) whole(finish, plain.t, pictures[target].f, W, H);
      if (halo) {
        whole(bloom[0],pictures[target].t,halo.f,bw,bh);
        whole(bloom[1],halo.t,scratch.f,bw,bh);
        whole(bloom[2],scratch.t,halo.f,bw,bh);
        gl.bindFramebuffer(gl.FRAMEBUFFER,pictures[target].f);
        gl.viewport(0,0,W,H); gl.scissor(0,0,W,H);
        gl.useProgram(bloom[3]); gl.bindTexture(gl.TEXTURE_2D,halo.t);
        gl.enable(gl.BLEND); gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_COLOR);
        gl.drawArrays(gl.TRIANGLES,0,3); gl.disable(gl.BLEND);
      }
    },
    /* the texture that is on the screen, for the recorder */
    now() { return pictures[shown].t; },
    whole, compile, QUAD,
    show(target) {
      if (gl.isContextLost()) return; if (target !== undefined) shown = target; let t = pictures[shown].t; if (look.original && dedither) { whole(undot, t, undotted.f, W, H); t = undotted.t; }
      const w = canvas.width, h = canvas.height;
      if (look.hd && look.edges && H <= h*1.01) {
        edgePass ||= compile(QUAD,hdEdges);
        whole(edgePass,t,null,w,h); return;
      }
      gl.useProgram(output); output.step = output.step || gl.getUniformLocation(output, 'step'); output.n = output.n || gl.getUniformLocation(output, 'n'); gl.uniform2f(output.step, 1 / w, 1 / h); gl.uniform1f(output.n, H > h * 1.01 ? Math.ceil(H / h / 2) + 1 : 1);
      gl.bindTexture(gl.TEXTURE_2D, t); if (look.original) { const f = look.sharp ? gl.NEAREST : gl.LINEAR; gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f); } whole(output, t, null, w, h);
    },
    clean(on) { dedither = !!on; },
    lost: () => gl.isContextLost(),
    /* who draws: a graphics card, or the processor in its place */
    name() { const e = gl.getExtension('WEBGL_debug_renderer_info'); return String(gl.getParameter(e ? e.UNMASKED_RENDERER_WEBGL : gl.RENDERER)); }
  };
  return api;
}

// The cartridge already signals braking via the tail glare's half-width.
// Match each projected quad to its own fitted lens before suppressing it.
// Leave traffic without detailed bodies, police bars and neon untouched.
const lampColours=new Set([0xfff6dc,0xffeecd,0xe1f0ff,0x6ea0ff,0xffb032,
  0xff3c32,0x5aff78,0xff64c8,0xb45aff]);
function matchLampGlows(v,bytes,d,glows,rigs,options){
  const targets=[];
  for(const {info,m,frame} of rigs){
    const sx=Math.hypot(m[0],m[4],m[8]),sy=Math.hypot(m[1],m[5],m[9]);
    const centers=info.centers??=info.lenses.map((faces,rear)=>{
      const pts=faces.flat(),dir=rear?-1:1;
      const mid=a=>(Math.min(...a)+Math.max(...a))*.5;
      return [mid(pts.map(p=>Math.abs(p[0]))),mid(pts.map(p=>p[1])),
        dir*(Math.max(...pts.map(p=>dir*p[2]))+.022)];
    });
    for(const [rear,[x,y,z]] of centers.entries())for(const side of [-1,1]){
      const at=j=>m[j]*side*x+m[4+j]*y+m[8+j]*z+m[12+j];
      if(at(3)>0)targets.push({x:at(0),y:at(1),w:at(3),sx,sy,rear,frame});
    }
  }
  for(const k of glows){
    const skip=[];
    for(let i=d[k];i<d[k]+d[k+1];i+=3){
      const j=i*28+24,r=bytes[j],g=bytes[j+1],b=bytes[j+2];
      const tail=r===255&&g===34&&b===26;
      if(!tail&&!lampColours.has((r<<16)|(g<<8)|b))continue;
      // Clipping can remove both original diagonals. Recover the billboard
      // centre and half-width from the remaining triangle's UV gradients.
      const a=7*i,h=a+7,c=a+14;
      const u=v[h+4]-v[a+4],t=v[h+5]-v[a+5],U=v[c+4]-v[a+4],T=v[c+5]-v[a+5];
      const det=u*T-t*U;
      if(Math.abs(det)<1e-6)continue;
      const du=16-v[a+4],dt=16-v[a+5];
      const f=(du*T-dt*U)/det,l=(dt*u-du*t)/det;
      const mid=j=>v[a+j]+f*(v[h+j]-v[a+j])+l*(v[c+j]-v[a+j]);
      const w=mid(3);
      if(w<=0)continue;
      const x=mid(0)/w,y=mid(1)/w;
      const radius=16*Math.abs(((v[h]-v[a])*T-(v[c]-v[a])*t)/det);
      let found,best=.23**2,width;
      for(const p of targets){
        if(p.rear!==+tail||w<p.w*.66||w>p.w*1.06)continue;
        const err=((x*p.w-p.x)/p.sx)**2+((y*p.w-p.y)/p.sy)**2;
        if(err>=best)continue;
        const size=radius*p.w/(w*p.sx);
        if(tail&&Math.min(Math.abs(size-.4),Math.abs(size-.62))>.095)continue;
        best=err;found=p;width=size;
      }
      if(!found)continue;
      skip.push(i);
      const key='lamp'+found.frame;
      const state=options.get(key)||[1,.94,.82,0];
      if(tail)state[3]=Math.max(state[3],+(width>.51));
      else if(Math.abs(width-.85)<.12)state.splice(0,3,r/255,g/255,b/255);
      options.set(key,state);
    }
    if(skip.length)options.set('skip'+k,skip);
  }
}

// A reflected shell is a cheaper MODEL_FAR. Pair by vehicle and by the
// projected position at the road, including a raised chassis. Use its own
// mirrored basis, which already contains the local pitch of the road.
function reflectDetails(frames,rigs,options){
  for(const marker of frames.values()){
    const {id,m,frame}=marker;
    if(id<943||!m)continue;
    let best=2,source;
    for(const rig of rigs){
      if(rig.info.vehicle!==id-943)continue;
      const delta=[0,1,3].map((k,i)=>m[12+k]-rig.o[i]);
      const [x,y,z]=rig.rows.map(row=>gearDot(row,delta)/rig.det);
      const up=gearDot(rig.rows[1],[m[4],m[5],m[7]])/rig.det;
      if(up>-.45)continue;
      const error=x*x+z*z+.08*y*y;
      if(error<best){best=error;source=rig;}
    }
    if(!source)continue;
    const cfg=options.get(source.frame),existing=options.get(frame)?.parts||[];
    const parts=cfg.parts.filter(part=>!existing.includes(part));
    marker.reflected=parts;
    options.set(frame,cfg);
    options.set('lamp'+frame,options.get('lamp'+source.frame));
    if(source.wheels.length)options.set(marker.key,source.wheels);
  }
}
