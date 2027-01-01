'use strict';
// The original needles and text are separate draws. Match src/hud.c in
// dial coordinates so the same dial also works in the enlarged view.
function instrumentFace(boost){
  const size=boost?32:72,canvas=document.createElement('canvas');
  canvas.width=canvas.height=size*16;
  const g=canvas.getContext('2d');
  g.scale(16,16);g.translate(size/2,size/2);
  if(boost)g.scale(.45,.45);
  const tau=Math.PI*2,rad=x=>x*Math.PI/180;
  const start=boost?150:135,sweep=boost?240:270,limit=boost?25:9,warning=boost?20:6.5;
  const angle=value=>start+sweep*value/limit;
  const ice='#73dfff',hot='#ff414d',white='#f4faff',accent=boost?'#ffb648':ice;
  function gradient(p,...stops){
    stops.forEach((s,i)=>p.addColorStop(i/(stops.length-1),s));return p;
  }
  function disk(r,ink){
    g.beginPath();g.arc(0,0,r,0,tau);g.fillStyle=ink;g.fill();
  }
  function arc(r,a,b,w,c){
    g.beginPath();g.arc(0,0,r,rad(a),rad(b));g.strokeStyle=c;g.lineWidth=w;g.stroke();
  }
  function glow(color,blur){
    g.shadowColor=color;g.shadowBlur=blur*(boost?7.2:16);
  }
  function text(s,x,y,h,c){
    g.font='bold '+h+'px "Arial", sans-serif';g.fillStyle=c;
    g.textAlign='center';g.textBaseline='middle';g.fillText(s,x,y);
  }
  const metal=gradient(g.createLinearGradient(-9,-34,9,34),'#eff9ff','#586876','#192332','#8595a4','#101622','#485564','#bfceda');
  disk(35.35,'#030711');disk(35,metal);disk(34.45,'#0a111c');
  disk(33.9,metal);
  disk(33.6,gradient(g.createRadialGradient(0,-6,1,0,0,34),'#212b39','#101824','#050914','#161f2c','#030810'));
  for(let i=0;i<135;i++)arc(3+i*.22,0,360,.046,i%3?'#ffffff0b':'#ffffff18');
  arc(32.65,0,360,.12,'#aec7e090');
  glow(accent,1.35);arc(31.9,start,angle(warning),.53,accent);
  glow(hot,1.65);arc(31.72,angle(warning),start+sweep,1.05,hot);
  glow('#0000',0);
  arc(28.4,angle(warning),start+sweep,5.6,'#ff1b3f38');
  const steps=boost?25:90;
  for(let j=0;j<=steps;j++){
    const val=limit*j/steps,a=angle(val),major=j%(boost?5:10)===0,half=j%5===0;
    const ink=val>=warning?hot:major?white:accent;
    g.save();g.rotate(rad(a));g.fillStyle=ink;
    const length=major?5.4:half?3.55:1.98,w=major?.85:half?.49:.235;
    g.fillRect(31.23-length,-w/2,length,w);
    if(major){g.fillStyle='#fff';g.fillRect(30.2,-w/2,1,w);}
    g.restore();
    if(major && (boost || (j>0 && j<steps))){
      const r=boost?21:21.65;
      glow(ink,boost?.45:.62);
      text(String(Math.round(val)),Math.cos(rad(a))*r,Math.sin(rad(a))*r+.3,boost?5.3:6.35,ink);
      glow('#0000',0);
    }
  }
  if(boost){
    text('BOOST',0,-10,4.6,accent);
    text('PSI',0,-5,3.7,'#c1cedb');
    disk(3.6,metal);disk(2.85,'#111826');
  }else{
    text('RPM',0,-12,3.6,white);
    text('× 1000',0,-8.4,2.85,ice);
    // Recessed gear indicator and lower digital speed window.
    g.beginPath();g.roundRect(-6.5,-6.1,13,12.8,2.1);
    g.fillStyle='#050a14';g.fill();g.strokeStyle='#6895ac';g.lineWidth=.2;g.stroke();
    for(const s of [-1,1]){
      for(let j=0;j<4;j++){
        g.fillStyle=j<3?'#6091aa':'#a64150';
        g.fillRect(s*(8.5+2*j)-.55,-.45,1.1,.9);
      }
    }
    g.beginPath();g.moveTo(-19,8);g.lineTo(19,8);g.lineTo(19,22);
    g.quadraticCurveTo(0,36,-19,22);g.closePath();
    g.fillStyle='#040915';g.fill();g.strokeStyle='#466078';g.stroke();
    arc(32,53,67,.45,ice);arc(32,113,127,.45,ice);
  }
  // A broad reflection in the upper half of the lens.
  g.beginPath();g.arc(0,0,33.4,Math.PI*1.04,Math.PI*1.94);
  g.quadraticCurveTo(-9,-19,-33,-4);
  g.fillStyle=gradient(g.createLinearGradient(0,-34,0,-4),'#c3e2ff28','#98cbff08','#ebffff16');g.fill();
  return canvas;
}

// Identify the game's flat HUD draws by colour and native dimensions.
// The minimap comes from sprite_load_buf and has no sprite name.
function instrumentMaterial(v,d,k,t,wide){
  const color=d[k+6]&0xffffff,n=d[k+1],i=d[k]*7;
  if(t)return (color===0xebaa6e||color===0xd78c5a)&&t.w>=128?'navMap':'';
  if(n===3){
    if(color===0x3c5aff||color===0xc8ebff)return 'pointer';
    if(color===0x5a46ff)return 'locator';
  }
  if(n<6||n%6)return '';
  const w=(v[i+7]-v[i])*160*wide,h=(v[i+1]-v[i+15])*120,y=(1-v[i+1])*120;
  if(Math.abs(h-4)<.05){
    if(w>=3.9&&w<=5.1&&Math.abs(y-150)<.05)return 'heatCell';
    if(Math.abs(y-222)<.05&&(color===0xff8c3c||color===0xffebc8))return 'nitrous';
  }
  if(n===6&&w>30&&h>=5.9&&w<319&&h<235&&(d[k+6]>>>24)>95&&
     (color&255)<35&&(color>>8&255)<40&&(color>>16)<66)
    return Math.abs(w-64)<.1&&Math.abs(h-64)<.1?'navCase':'panelGlass';
  return '';
}
const instrumentVertex=`
  in vec4 pos; uniform int first;
  out vec2 uv;out vec4 shade;
  void main(){
    gl_Position=pos;
    int j=(gl_VertexID-first)%6;
    uv=vec2(j==1||j==4||j==5?1.:0.,j==2||j==3||j==5?1.:0.);
    shade=vec4(1.);
  }`;
const panelFinish=`
  vec2 gap=min(uv,1.-uv)/max(fwidth(uv),vec2(.00001));
  float border=min(gap.x,gap.y);
  c.rgb=mix(vec3(.027,.047,.087),vec3(.086,.139,.20),pow(1.-uv.y,2.));
  c.rgb+=vec3(.15,.32,.44)*(1.-smoothstep(.4,1.75,border));
  c.a=min(1.,c.a+.09);
`;
const instrumentShaders={
  panelGlass:panelFinish,
  navCase:panelFinish+`
    vec2 line=abs(fract(uv*8.)-.5);
    c.rgb+=.033*step(min(line.x,line.y),.012);
    c.rgb+=vec3(.16,.48,.61)*(1.-smoothstep(1.,3.,border))*step(max(gap.x,gap.y),22.);
    c.a=.92;
  `,
  navMap:`
    vec2 shift=.43/size;
    float road=(t0.r*4.+texture(tex,q+shift).r+texture(tex,q-shift).r+
      texture(tex,q+vec2(shift.x,-shift.y)).r+texture(tex,q+vec2(-shift.x,shift.y)).r)*.125;
    float core=smoothstep(.61,.82,road);
    float line=smoothstep(.49,.64,road)-smoothstep(.66,.82,road);
    c.rgb=mix(vec3(.046,.10,.17),vec3(.15,.30,.39),smoothstep(.08,.50,road));
    c.rgb=mix(c.rgb,vec3(.45,.77,.89),core)+vec3(.14,.52,.68)*line;
    c.a=prim.a*t0.a;
  `,
  heatCell:`
    float intensity=max(c.r,max(c.g,c.b));
    float d=uv.x+.16*(uv.y-.5);
    if(d<.075||d>.925)discard;
    c.rgb*=.82+.37*uv.y;
    c.rgb+=vec3(.16,.20,.24)*(1.-smoothstep(.06,.20,uv.y));
    c.rgb+=smoothstep(.35,.85,intensity)*.35*exp(-abs(uv.y-.38)*6.);
  `,
  nitrous:`
    c.rgb=mix(c.rgb,vec3(.22,.94,1.),uv.x*.78)+.25*exp(-abs(uv.y-.24)*7.);
    c.rgb*=.85+.15*step(.065,fract(uv.x*24.));
  `,
  pointer:`
    float axial=uv.x+uv.y,across=abs(uv.x-uv.y);
    float core=1.-smoothstep(.03,.13,across);
    c.rgb=mix(c.rgb*.63,c.rgb+vec3(.22,.32,.25),core);
    c.a*=1.-smoothstep(.32,.8,across);
  `,
  locator:`
    float d=min(uv.x,uv.y);
    c.rgb=mix(vec3(1.),vec3(1.,.135,.22),smoothstep(.015,.085,d));
    if(uv.x+uv.y>.76+abs(uv.x-uv.y)*.24)discard;
  `
};
