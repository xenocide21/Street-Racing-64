'use strict';
// Snippets inserted after the cartridge combiner and before distance fog.
const nightMaterials = {
  road: `
    vec2 screen = gl_FragCoord.xy / vec2(textureSize(mirrorCity, 0));
    float grain = t0.r - .44;
    float wet = clamp((1. - c.a) * 1.65, 0., .78);
    // Keep detail close to the contact patch, stretch distant highlights.
    float spread=mix(.21,1.,smoothstep(.03,.52,screen.y));
    vec2 ripple = vec2(grain*.011, (t0.a-.65)*.013 + grain*.026)*spread;
    vec2 hit = screen + ripple;
    vec2 stretch = vec2(0., .004 + .022 * abs(grain))*spread;
    vec3 reflection = texture(mirrorCity, hit).rgb * .36;
    for(int i=1;i<=3;i++){
      vec2 delta = stretch * float(i);
      reflection += (texture(mirrorCity, hit+delta).rgb + texture(mirrorCity, hit-delta).rgb) * (i==1 ? .16 : i==2 ? .10 : .06);
    }
    float spec = smoothstep(.18,.82,max(reflection.r,max(reflection.g,reflection.b)));
    vec3 asphalt = c.rgb * vec3(.81,.85,.97) * (1. + grain*.68);
    c.rgb = mix(asphalt, reflection*(1.16+spec*.85),wet) + reflection*spec*wet*.44;
    c.a = 1.;`,
  glass: `
    vec3 glassTint = clamp(prim.rgb * .34,vec3(.035,.052,.083),vec3(.16,.18,.235));
    float glint = smoothstep(.09,.68,max(t0.r,max(t0.g,t0.b)));
    c.rgb = glassTint + t0.rgb * (.26 + .34*prim.a) + vec3(.028,.042,.069);
    c.a = .29 + .12*prim.a + .17*glint;`,
  paint: `
    float height = abs(fract(q.y)-.5);
    vec3 coat = t0.rgb * (.54 + 1.35*smoothstep(.04,.48,max(t0.r,max(t0.g,t0.b))));
    float band = exp(-height*54.);
    vec3 specular = vec3(.22,.25,.38)*band + vec3(.12,.17,.28)*exp(-abs(height-.22)*95.);
    c.rgb = c.rgb*vec3(1.07,1.04,1.10) + coat*.47 + specular*.63;
    c.rgb += vec3(.06,.035,.095) * smoothstep(.26,.48,height);`,
  lamp: `
    float hot = smoothstep(.38,.95,max(t0.r,t0.b));
    c.rgb = max(c.rgb,t0.rgb*(.35+.63*hot)) + hot*hot*t0.rgb*.26;`,
  parts: `
    if (q.y < .249) {
      float hot = smoothstep(.38,.98,max(t0.r,t0.b));
      c.rgb = max(c.rgb,t0.rgb*(.28+.8*hot));
    } else if(q.y>.5 && q.x<.5) {
      c.rgb = c.rgb*1.48 + t0.rgb*t0.rgb*.28;
    } else if(q.y<.5 && q.x>.5) c.rgb=max(c.rgb,t0.rgb*.65);`,
  alloy: `c.rgb = c.rgb*1.55 + t0.rgb*t0.rgb*.32;`,
  carbon: `c.rgb *= 1.36; c.rgb += t0.rgb*t0.rgb*vec3(.18,.23,.38);`,
  glow: `
    float core = exp(-dot(q-.5,q-.5)*200.);
    float ray = exp(-abs(q.y-.5)*130.-abs(q.x-.5)*9.);
    c.rgb = c.rgb*1.35 + vec3(.95,.72,.52)*core;
    c.a = min(1.,c.a*1.52 + (core*.45+ray*.48)*s.a);`,
  windows: `
    float light = smoothstep(.41,.96,max(t0.r,max(t0.g,t0.b)));
    c.rgb = mix(c.rgb*1.08,max(c.rgb,t0.rgb*.94),light);
    c.rgb += light*t0.rgb*t0.rgb*.24;`
};
function nightMaterial(name) {
  if (/^(road2|road4|asph|bays|xwalk|hway|apron)$/.test(name)) return 'road';
  if (/^(apt|glass|office|brick|conc|shop[abc]|board[ab]|neon[ab]|garage|dealer|body|bassline|home|chroma|tuner|barn|peak|vine|vista|lacquer|owl|rally|rustbowl|cuphall)$/.test(name)) return 'windows';
  return ({env:'paint',glow:'glow',parts:'parts',lamps:'lamp',carbon:'carbon',rimsa:'alloy',rimsb:'alloy'})[name] || '';
}

// Quarter-resolution highlight extraction and separable blur. Reduce the
// response to neutral white, especially menu text and instrument markings.
function nightBloom(compile,quad) {
  const pass = body => compile(quad,`uniform sampler2D tex; in vec2 at; out vec4 o;
    void main(){vec2 pixel=1./vec2(textureSize(tex,0)); ${body}}`);
  const extract=pass(`
    vec3 c=vec3(0);
    for(int i=-1;i<=1;i+=2) for(int j=-1;j<=1;j+=2){
      vec3 a=texture(tex,at+pixel*vec2(i,j)).rgb;
      float peak=max(a.r,max(a.g,a.b)), chroma=peak-min(a.r,min(a.g,a.b));
      c+=a*smoothstep(.39,.91,peak)*(.075+.925*smoothstep(.04,.38,chroma));
    }
    o=vec4(c*.25,1.);`);
  const blur=axis=>pass(`
    vec2 stepUV = pixel * ${axis};
    vec3 c=texture(tex,at).rgb*.2;
    for(int i=1;i<=5;i++){
      vec2 d=float(i)*stepUV;
      c+=(texture(tex,at+d).rgb+texture(tex,at-d).rgb)*(.16-.027*float(i));
    }
    o=vec4(c,1.);`);
  return [extract,blur('vec2(1.65,0.)'),blur('vec2(0.,1.2)'),
    pass('o=vec4(texture(tex,at).rgb*.57,0.);')];
}

// Directional edge filter at native resolution. Follow diagonal edges
// rather than blurring the whole frame, and reject samples outside local contrast.
const hdEdges = `
uniform sampler2D tex;
in vec2 at;
out vec4 o;
float luma(vec3 c) {return dot(c,vec3(.299,.587,.114));}
void main() {
  vec2 px=1./vec2(textureSize(tex,0));
  vec3 center=texture(tex,at).rgb;
  float nw=luma(texture(tex,at+px*vec2(-1,1)).rgb);
  float ne=luma(texture(tex,at+px).rgb);
  float sw=luma(texture(tex,at-px).rgb);
  float se=luma(texture(tex,at+px*vec2(1,-1)).rgb);
  float low=min(luma(center),min(min(nw,ne),min(sw,se)));
  float high=max(luma(center),max(max(nw,ne),max(sw,se)));
  vec2 dir=vec2(nw+ne-sw-se,nw+sw-ne-se);
  float bias=max(.01,(nw+ne+sw+se)*.03125);
  dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+bias),vec2(-5.),vec2(5.))*px;
  vec3 a=(texture(tex,at-dir/6.).rgb+texture(tex,at+dir/6.).rgb)*.5;
  vec3 b=a*.5+(texture(tex,at-dir*.5).rgb+texture(tex,at+dir*.5).rgb)*.25;
  vec3 candidate=luma(b)<low || luma(b)>high ? a : b;
  o=vec4(mix(center,candidate,.68*smoothstep(.055,.24,high-low)),1.);
}`;
