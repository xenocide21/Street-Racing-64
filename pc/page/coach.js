'use strict';
// Tempesta, Comet GT and Imperatore. Values in metres from tools/gen_car.py.
const exotic = [
  {nose:2.02,tail:-2.10,duct:[.40,.68,-.86,-.50],deck:.92},
  {nose:1.98,tail:-2.10,duct:[.50,.72,-.84,-.62],deck:.87},
  {nose:2.18,tail:-2.20,duct:[.30,.66,-.88,-.42],deck:.96}
];
const frameKey=(v,i)=>v[i]+','+v[i+1]+','+v[i+3];
const fittings=[41,50,52,57,58,59]; // double deck, extractor, intake and three sunroofs

// The source uses strips of paired corners. Keep complete quads, rebuilding
// restart indices so removing an inside panel cannot bridge its neighbours.
function cutPanels(bytes,vehicle,part,info) {
  const input=new DataView(bytes.buffer,bytes.byteOffset,bytes.length);
  const h=p=>input.getUint16(p,true);
  const [name,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3]=cabins[vehicle];
  const spec=exotic[vehicle-27], [lo,hi,rear,front]=spec.duct;
  const index=h(6)*2, list=[], records=[];
  info.skin=[];
  for(let j=0;j<h(0);j++) {
    const m=8+4*j, mat=bytes[m], tag=bytes[m+1]&31;
    for(let b=bytes[m+3];b<bytes[m+3]+bytes[m+2];b++) {
      const rec=h(2)+8*b, begin=list.length, start=index+2*h(rec+2);
      function xyz(i){
        const p=h(4)+h(rec)*32+32*(i>>1)+8*(i&1);
        return [0,2,4].map(k=>input.getInt16(p+k,true)/64);
      }
      const strip=[];
      function flush(){
        for(let i=0;i+3<strip.length;i+=2){
          const ids=strip.slice(i,i+4), pts=ids.map(xyz);
          const every=fn=>pts.every(([x,y,z])=>fn(Math.abs(x),y,z));
          if(part===41||part===50||part===52)continue;
          if(part>=57 && part<=59 && mat===37)continue;
          if(!part || part===92){
            if(every((x,y,z)=>z<=z1+.012&&z>=z2-.012&&y>=Math.min(y1,y2)-.042)
               && pts.some(([x])=>Math.abs(x)<.01) && (mat===35||part===92))continue;
            // Only the center-to-shoulder panels form the false cabin floor.
            if(mat===35 && tag!==4 && tag!==5 && every((x,y,z)=>z<=z0+.02&&z>=z3-.02&&y<Math.max(y0,y3)+.11)
                && pts.some(([x])=>Math.abs(x)<.01) && pts.some(([x])=>Math.abs(x)>.45)
                && Math.abs(pts[0][2]-pts[1][2])>.01)continue;
          }
          if(mat===37 && every((x,y,z)=>x>.79&&z>=rear-.045&&z<=front+.045&&y>=lo-.045&&y<=hi+.045))continue;
          if(mat===35 && every((x,y,z)=>x>.51&&y<1.05) && pts.some(p=>p[2]<front+.16)&&pts.some(p=>p[2]>rear-.16))
            info.skin.push([pts[0],pts[1],pts[2]],[pts[1],pts[2],pts[3]]);
          list.push(ids[0]|32768,...ids.slice(1));
        }
        strip.length=0;
      }
      for(let t=0;t<h(rec+6);t++){
        const value=h(start+2*t);
        if(value&32768)flush();
        strip.push(value&4095);
      }
      flush();
      if(list.length===begin)list.push(32768,0,0);
      records.push([rec,begin,list.length-begin]);
      while(list.length%4)list.push(0);
    }
  }
  const out=new Uint8Array((index+2*list.length+15)&~15),dst=new DataView(out.buffer);
  out.set(bytes.subarray(0,index));
  for(const [rec,start,n] of records){dst.setUint16(rec+2,start,true);dst.setUint16(rec+6,n,true);}
  list.forEach((x,i)=>dst.setUint16(index+2*i,x,true));
  return out;
}

// Exact lateral intersection with the fitted skin, including its diagonal
// splits. Keep the duct inside the panel and wrap its edges back into it.
function flushDuct(info,{quad,black}) {
  const [lo,hi,rear,front]=exotic[info.vehicle-27].duct;
  const skin=info.skin;
  function surface(y,z) {
    let best=0;
    for(const [a,b,c] of skin){
      const u=b[1]-a[1],v=b[2]-a[2],s=c[1]-a[1],t=c[2]-a[2],det=u*t-v*s;
      if(Math.abs(det)<1e-7)continue;
      const f=((y-a[1])*t-(z-a[2])*s)/det,g=((z-a[2])*u-(y-a[1])*v)/det;
      if(f>=-.001&&g>=-.001&&f+g<=1.001)best=Math.max(best,Math.abs(a[0]+f*(b[0]-a[0])+g*(c[0]-a[0])));
    }
    return best;
  }
  for(const side of [-1,1]){
    function pt(u,v,d) {
      const y=lo+(hi-lo)*(.09+.81*v);
      const z=rear+(front-rear)*(.15+.08*(1-v)+(.67+.105*v)*u);
      const x=surface(y,z);
      return x?[side*(x+d),y,z]:null;
    }
    function panel(u,U,v,V,d,D,color,kind=0) {
      const nx=Math.ceil((U-u)*24),ny=Math.ceil((V-v)*20);
      for(let j=0;j<ny;j++) for(let i=0;i<nx;i++){
        const p=(a,b)=>pt(u+(U-u)*a/nx,v+(V-v)*b/ny,d+(D-d)*b/ny);
        const q=[p(i,j),p(i+1,j),p(i+1,j+1),p(i,j+1)];
        if(q.every(Boolean))quad(...q,color,kind);
      }
    }
    panel(0,1,0,1,.003,.003,black,5);
    for(const u of [0,.96])panel(u,u+.04,0,1,.009,.009,[.13,.14,.17]);
    panel(0,1,0,.055,-.002,.01,[.22,.23,.27]);
    panel(0,1,.945,1,.011,-.002,[.105,.11,.14]);
    for(let j=0;j<5;j++){
      const v=.12+.17*j;
      panel(.04,.96,v,v+.055,.004,.012,[.09,.1,.125]);
      panel(.04,.96,v+.055,v+.071,.012,.012,[.39,.42,.48]);
      panel(.04,.96,v+.071,v+.115,.012,.004,[.19,.2,.24]);
    }
  }
}

function cockpit(info,roof,{quad,box,solid,black,steel}) {
  const [,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3,w3]=cabins[info.vehicle];
  const dark=[.095,.10,.135],trim=[.23,.24,.28],hide=[.24,.115,.105],piping=[.85,.29,.125];
  const mix=(a,b,t)=>a+(b-a)*t;
  function bar(a,b,r,color){
    const dir=b.map((v,i)=>v-a[i]),len=Math.hypot(...dir);
    if(len<.00001)return;
    const [x,y,z]=dir.map(v=>v/len),u=Math.hypot(x,z)>.0001?[z,0,-x]:[1,0,0];
    const [i,j,k]=u.map(v=>v/Math.hypot(...u)),v=[y*k-z*j,z*i-x*k,x*j-y*i];
    const cap=p=>Array.from({length:8},(_,l)=>p.map((a,n)=>a+r*([i,j,k][n]*Math.sin(l*.785398)+v[n]*Math.cos(l*.785398))));
    solid(cap(a),cap(b),color);
  }
  // Build only the perimeter when a glass or sliding roof is fitted.
  const [a,b,f]=({57:[.16,.58,.66],58:[.08,.92,.80],59:[.16,.62,.68]})[roof]||[0,0,0];
  const lid=(x,t,d=0)=>[x*mix(w1,w2,t),mix(y1,y2,t)+.025*(1-Math.abs(x))+d,mix(z1,z2,t)];
  function span(l,r,t,T,c) {
    if(l===r||t===T)return;
    quad(lid(l,t),lid(r,t),lid(r,T),lid(l,T),c,6);
    quad(lid(l,t,-.018),lid(r,t,-.018),lid(r,T,-.018),lid(l,T,-.018),dark);
  }
  for(const s of [-1,1]){
    span(0,s,0,a,dark);span(0,s,b,1,dark);span(s*f,s,a,b,dark);
    if(f) {
      for(const t of [a,b]){
        bar(lid(0,t,.003),lid(s*f,t,.003),.012,black);
        quad(lid(0,t),lid(s*f,t),lid(s*f,t,-.018),lid(0,t,-.018),black);
      }
      quad(lid(s*f,a),lid(s*f,b),lid(s*f,b,-.018),lid(s*f,a,-.018),black);
      bar(lid(s*f,a,.003),lid(s*f,b,.003),.012,black);
    }
    // Close the beltline around the new cabin, leaving the middle open.
    const flank=(t,o)=>[s*(mix(w0,w3,t)+o),mix(y0,y3,t)-o*.18,mix(z0,z3,t)];
    quad(flank(0,-.035),flank(1,-.035),flank(1,.20),flank(0,.20),dark);
    quad(flank(0,-.035),flank(1,-.035),[s*.51,y0-.37,z3],[s*.51,y0-.37,z0],dark);
    bar(flank(.2,-.055),flank(.64,-.055),.012,steel);
  }
  box(-.61,.61,y0-.40,y0-.38,z3,z0,black);
  const seatZ=z2+.13, dash=z1+(z0-z1)*.49;
  const screen=(x,t,off)=>[x*mix(w0,w1,t),mix(y0,y1,t)+off,mix(z0,z1,t)];
  // Two parked arms with separate rubber blades on the windscreen plane.
  for(const s of [-1,1]){
    const l=s<0?-.89:.015, r=s<0?-.03:.88;
    const pivot=screen(l+.055,.055,.017), joint=screen((l+r)/2,.115,.024);
    bar(pivot,joint,.009,black);
    bar(pivot,screen(l+.055,.055,.03),.018,trim);
    bar(screen(l,.083,.015),screen(r,.147,.015),.011,black);
    bar(screen(l+.02,.085,.022),screen(r-.02,.145,.022),.004,steel);
  }
  // Continuous seal instead of the triangular cowl from HD 3.
  for(let i=-16;i<16;i++){
    const x=i/16,X=(i+1)/16;
    quad(screen(x,.013,.007),screen(X,.013,.007),screen(X,.048,.007),screen(x,.048,.007),black);
  }
  for(let j=0;j<28;j++){
    const x=j/14-1,X=x+1/14;
    const pad=(u,v)=>[u*w0*.94,y0-.04+.078*Math.sin(v*2.75)-.035*u*u,mix(z0,dash,v)];
    for(let k=0;k<8;k++)quad(pad(x,k/8),pad(X,k/8),pad(X,(k+1)/8),pad(x,(k+1)/8),dark);
    bar(pad(x,.93),pad(X,.93),.005,steel);
  }
  box(-.55,.55,y0-.21,y0-.017,dash-.008,dash+.12,black);
  for(const s of [-1,1]){
    const x=s*.29;
    for(let j=0;j<5;j++) box(x*1.55-.072,x*1.55+.072,y0-.088+j*.012,y0-.084+j*.012,dash-.016,dash,steel);
    // Sculpted seat shells, bolsters, piping and harness slots.
    const seat=(u,v,d=0)=>[x+u*(.194-.065*v**5),mix(y0-.32,y1-.064,v),seatZ+.14*(1-v)+.09*u*u+d];
    for(let i=-8;i<8;i++)for(let j=0;j<14;j++){
      const l=i/8,r=(i+1)/8,v=j/14,V=(j+1)/14;
      quad(seat(l,v),seat(r,v),seat(r,V),seat(l,V),Math.abs(l+.0625)>.64?dark:hide);
      quad(seat(l,v,-.048),seat(r,v,-.048),seat(r,V,-.048),seat(l,V,-.048),black,6);
      if(i===-8||i===7){
        const u=i<0?-1:1;
        quad(seat(u,v),seat(u,V),seat(u,V,-.048),seat(u,v,-.048),dark);
        bar(seat(u*.67,v,.006),seat(u*.67,V,.006),.004,piping);
      }
      if(j===13)quad(seat(l,V),seat(r,V),seat(r,V,-.048),seat(l,V,-.048),dark);
    }
    for(const d of [-1,1])bar(seat(.20*d,.795,.014),seat(.52*d,.795,.014),.018,black);
    box(x-.178,x+.178,y0-.36,y0-.292,seatZ+.04,seatZ+.53,hide);
  }
  const hub=[.29,y0-.053,dash-.245];
  const rim=(a,r=.153)=>[hub[0]+r*Math.cos(a),hub[1]+.92*r*Math.sin(a),hub[2]+.4*r*Math.sin(a)];
  for(let j=0;j<48;j++)bar(rim(j*Math.PI/24),rim((j+1)*Math.PI/24),.016,j===12?piping:black);
  for(const a of [0,Math.PI,1.5*Math.PI])bar(hub,rim(a,.144),.018,trim);
  bar(hub,[.29,y0-.078,dash],.05,black);
  bar(hub,[.29,y0-.053,hub[2]-.018],.031,steel);
  box(.125,.455,y0-.018,y0+.047,dash-.09,dash+.07,black);
  for(let i=0;i<14;i++)box(.15+i*.02,.163+i*.02,y0+.047,y0+.05,dash-.065,dash-.038,i<10?[.18,.72,.94]:piping);
  box(-.104,.104,y0-.37,y0-.135,seatZ-.13,dash+.03,dark);
  box(-.109,.109,y0-.155,y0+.025,dash-.10,dash+.03,black);
  box(-.093,.093,y0+.025,y0+.03,dash-.09,dash+.015,[.07,.35,.49]);
  for(let i=0;i<5;i++) box(-.07,.05-i*.013,y0+.03,y0+.032,dash-.07+.014*i,dash-.065+.014*i,[.47,.87,1]);
  bar([0,y0-.15,dash-.28],[0,y0-.022,dash-.32],.014,steel);
  bar([0,y0-.048,dash-.32],[0,y0-.01,dash-.32],.032,black);
  box(-.53,.53,y0-.385,y2-.082,z2-.16,z2-.10,dark);
  for(let i=0;i<12;i++)box(-.47,.47,y0+.04+i*.014,y0+.045+i*.014,z2-.10,z2-.092,black);
  quad([-.5,y3,z3],[.5,y3,z3],[.49,y0+.08,z2-.13],[-.49,y0+.08,z2-.13],dark,6);
}

function aero({vehicle,part,points},{quad,solid,box,black,steel}) {
  const [,z0,y0,w0]=cabins[vehicle], [z3,y3]=cabins[vehicle].slice(10);
  const {tail,deck}=exotic[vehicle-27];
  const fibre=[.15,.16,.195];
  const mix=(a,b,t)=>a+(b-a)*t;
  function grid(nx,ny,point,color=fibre,kind=6){
    for(let i=0;i<nx;i++)for(let j=0;j<ny;j++){
      const p=(a,b)=>point(a/nx,b/ny);
      quad(p(i,j),p(i+1,j),p(i+1,j+1),p(i,j+1),color,kind);
    }
  }
  if(part===50) {
    const rows=new Map();
    for(const [x,y,z,m] of points)if(m===35||m===250){
      if(!rows.has(z))rows.set(z,[]);
      rows.get(z).push([Math.abs(x),y]);
    }
    const ribs=Array.from(rows,([z,p])=>{
      p.sort((a,b)=>a[0]-b[0]);
      return [z,p.at(-1)[0],p.at(-1)[1],p[0][1]];
    }).sort((a,b)=>a[0]-b[0]);
    const at=(u,v)=>{
      const z=mix(ribs[0][0],ribs.at(-1)[0],v);
      let j=1;while(j<ribs.length-1 && ribs[j][0]<z)j++;
      const a=ribs[j-1],b=ribs[j],t=(z-a[0])/(b[0]-a[0]);
      function curve(k) {
        const before=ribs[Math.max(0,j-2)],after=ribs[Math.min(j+1,ribs.length-1)];
        const d=b[0]-a[0],m=d*(b[k]-before[k])/(b[0]-before[0]),n=d*(after[k]-a[k])/(after[0]-a[0]);
        return mix(a[k],b[k],t*t*(3-2*t))+t*(1-t)*(m*(1-t)-n*t);
      }
      const crown=curve(3)+.018*Math.sin(Math.PI*v)**2;
      const y=mix(crown,curve(2),u*u*(2-u*u))+.016*Math.exp(-((Math.abs(u)-.55)**2)/.025)*Math.sin(Math.PI*v);
      return [u*curve(1),y,z];
    };
    grid(56,56,(u,v)=>at(2*u-1,v));
    // Bridge the hood perimeter to the original straight fender seams.
    for(let j=1;j<ribs.length;j++)for(const s of [-1,1]) {
      const a=ribs[j-1],b=ribs[j];
      grid(12,1,(u,v)=>{
        const z=mix(a[0],b[0],u);
        return v?[s*mix(a[1],b[1],u),mix(a[2],b[2],u),z]:at(s,(z-ribs[0][0])/(ribs.at(-1)[0]-ribs[0][0]));
      });
    }
    grid(40,1,(u,v)=>v?[(2*u-1)*w0,y0+.004,z0]:at(2*u-1,0));
    for(const side of [-1,1]){
      for(const [a,b,l,r] of [[.075,.46,.48,.60],[.625,.85,.28,.326],[.625,.85,.397,.443]]){
        grid(14,6,(u,v)=>{
          const p=at(side*mix(a,b,u),mix(l,r,v));
          p[1]+=.004;return p;
        },black,7);
        grid(14,2,(u,v)=>{
          const p=at(side*mix(a,b,u),l+.012*v);
          p[1]+=.006+.003*v;return p;
        },steel,0);
      }
    }
  } else if(part===52){
    // The intake starts behind the rear window gasket and tapers out
    // before the wing pedestals. Its skirt penetrates the deck slightly.
    const start=z3-.055,end=tail+.075;
    const profile=(u,v)=>{
      const z=mix(start,end,v),w=.29-.075*v;
      const y=mix(y3,deck,(z-z3)/(tail-z3));
      const lift=.115*(1-v*v*(3-2*v));
      return [w*u,y-.025+(.044-.026*v*v+lift)*Math.sqrt(Math.max(0,1-u**6)),z];
    };
    grid(48,28,(u,v)=>profile(2*u-1,v));
    // Rounded return around the inlet joins the recessed screen to the lip.
    grid(48,2,(u,v)=>{
      const p=profile((2*u-1)*(1-.035*v),0);
      p[1]-=.008*v;p[2]-=.008*v;return p;
    });
    grid(48,4,(u,v)=>{
      const p=profile((2*u-1)*.965,0);
      p[1]=mix(y3-.024,p[1]-.008,v);p[2]-=.008;return p;
    },black,8);
    grid(48,2,(u,v)=>profile(2*u-1,.026*v),steel,0);
    for(const s of [-1,1])grid(20,1,(u,v)=>{
      const p=profile(s*(.985-.055*v),u);
      p[1]-=.004;return p;
    },black,0);
  } else if(part===41){
    // Swept double wing with curved airfoils and clipped end plates.
    for(let level=0;level<2;level++) {
      const wing=(u,v,side)=>[u*.974,deck+.234+level*.156+.068*v+.055*u**4+
        .018*Math.sin(Math.PI*v)+side*(.005+.015*Math.sin(Math.PI*v)),
        tail+.24-level*.135-v*(.282-level*.042)-.094*u*u];
      for(const s of [-1,1])grid(44,12,(u,v)=>wing(2*u-1,v,s));
      for(const v of [0,1])grid(44,1,(u,t)=>wing(2*u-1,v,2*t-1));
    }
    for(const s of [-1,1]){
      const plate=x=>[[.14,.21],[.18,-.22],[.53,-.29],[.52,-.055],[.31,.20]].map(([y,z])=>[s*x,deck+y,tail+z]);
      solid(plate(.983),plate(.961),fibre,6);
      const leg=x=>[[-.052,.11],[-.052,.235],[.258,.108],[.282,-.016],[.216,.003]].map(([y,z])=>[s*x,deck+y,tail+z]);
      solid(leg(.465),leg(.425),black);
      box(s*.445-.065,s*.445+.065,deck-.042,deck+.023,tail+.08,tail+.235,fibre,6);
      for(const dz of [.1,.21])box(s*.445-.013,s*.445+.013,deck+.023,deck+.031,tail+dz-.01,tail+dz+.01,steel);
    }
  }
}
