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
  const spec=exotic[vehicle-27], [lo,hi,rear,front]=spec?.duct||[];
  const index=h(6)*2, list=[], records=[];
  info.skin=[];
  if(!part)info.pan=[];
  if(!part||part>=63&&part<=70)info.lenses=[[],[]];
  if(part===97)info.bay={low:Infinity,high:-Infinity,start:Infinity,end:-Infinity};
  info.waist=new Map();
  if(part===93)info.sections=new Map();
  if(part===93||info.kit)info.doorFaces=[];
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
          if((!part&&tag===1)||(part>=60&&part<=62))continue;
          const every=fn=>pts.every(([x,y,z])=>fn(Math.abs(x),y,z));
          if(!part&&mat===37&&every((x,y,z)=>x===.234375&&z<0))
            info.plate=[Math.max(...pts.map(p=>p[1])),pts[0][2]];
          if(info.lenses&&(part||tag===9||tag===10))
            info.lenses[+(part?part>=67:tag===10)].push(pts);
          // Discard the second low-detail seat/dash assembly, keeping
          // the fixed glass, window trim, sills and lower floor.
          if(part===92 && mat!==36 && !(mat===35&&every((x,y)=>x>w1*.54&&y>=y0-.035)))continue;
          if(info.doorFaces&&mat===35&&(tag===7||tag===8))info.doorFaces.push({tag,pts});
          if(part===93&&mat===35&&tag===7&&pts[0][2]===pts[2][2]&&pts[0][2]>pts[1][2]){
            for(const [x,y,z] of pts){
              if(!info.sections.has(z))info.sections.set(z,new Map());
              info.sections.get(z).set(x+','+y,[x,y,z]);
            }
          }
          // Retain the end caps and inner return, replacing the flat card.
          if(part===93&&mat===37&&pts[0][2]!==pts[1][2]&&every((x,y)=>y<y0+.15)
             && (every((x,y)=>y<y0-.07)||Math.max(...pts.map(p=>p[1]))-Math.min(...pts.map(p=>p[1]))>.25))continue;
          if(part===97)for(const [,y,z] of pts){
            const b=info.bay;
            b.low=Math.min(b.low,y);b.high=Math.max(b.high,y);
            b.start=Math.min(b.start,z);b.end=Math.max(b.end,z);
          }
          if(part>=97&&part<=100)continue;
          if(!part&&mat===37&&!tag&&every((x,y)=>x>=.49&&y<y0-.035)){
            // Full-width floor strips and the old rectangular axle plugs.
            const both=pts.some(p=>p[0]<0)&&pts.some(p=>p[0]>0);
            if(every(x=>x===.5)&&Math.min(...pts.map(p=>p[1]))<.43)continue;
            const edge=pts.filter(p=>p[0]>0).sort((a,b)=>a[2]-b[2]);
            if(both&&edge.length===2&&edge[0][2]!==edge[1][2]&&
                edge.every(([x,y,z])=>pts.some(p=>p[0]===-x&&p[1]===y&&p[2]===z))){
              info.pan.push(edge);
              continue;
            }
          }
          if(part===77||part===78)continue;
          if(!part&&!spec&&mat===35&&[0,11].includes(tag)&&pts[0][2]===pts[2][2]
            &&pts[0][2]>pts[1][2]&&pts[0][0]>pts[2][0]+.04&&pts[2][0]>w0*.6){
            for(const p of pts.slice(2))if(!info.waist.has(p[2])||info.waist.get(p[2])[1]<p[1])info.waist.set(p[2],p);
          }
          if(!part&&spec&&(tag===6||tag===11)&&mat===35){
            for(const [x,y,z] of pts){
              if((tag===6&&z>[57,50,61][vehicle-27]/64)||x<.60||z<z3-.01||z>z0+.01||y<.61||y>.99)continue;
              if(!info.waist.has(z)||info.waist.get(z)[1]<y)info.waist.set(z,[x,y,z]);
            }
          }
          if(!part&&tag===6)continue;
          // Replace just the box-section sport rack, retaining stacks,
          // spare tyres, running lights and the independent bed cover.
          if(!part&&mat===37&&rackDepth[name]&&every((x,y,z)=>
            Math.abs(z-rackDepth[name])<.05&&y>=loadBeds[name][3]-.02))continue;
          if(part===41||part===50||part===52)continue;
          if(part>=57 && part<=59 && mat===37)continue;
          if(!part || part===92){
            if(every((x,y,z)=>z<=z1+.012&&z>=z2-.012&&y>=Math.min(y1,y2)-.042)
               && pts.some(([x])=>Math.abs(x)<.01) && (mat===35||part===92))continue;
            // Only the center-to-shoulder panels form the false cabin floor.
            if(mat===35 && tag!==4 && tag!==5 && every((x,y,z)=>y<Math.max(y0,y3)+.22)
                && (pts[0][2]+pts[1][2])*.5<z0 && (pts[0][2]+pts[1][2])*.5>z3
                && pts.some(([x])=>Math.abs(x)<.01) && pts.some(([x])=>Math.abs(x)>w0*.55)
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

function cockpit(info,roof,tools) {
  const {quad,box,solid,black,steel}=tools;
  const {floor,card,front,rear,bed}=info.fit;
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
    // Leave the actual doorway clear. Close the upper rear quarters
    // between the window foot and the painted fender shoulder.
    const t=(z0+.453125)/(z0-z3);
    const edge=(x,y,z)=>[s*x,y,z];
    const {nose,tail}=beltRows(info);
    for(const run of [nose,tail]){
      for(let i=1;i<run.length;i++){
        const [a,b]=run.slice(i-1,i+1);
        const p=(r,dx,dy)=>edge(r.inner+dx,r.level+dy,r.z);
        if(run===tail)quad(p(a,0,0),p(b,0,0),edge(b.x,b.y,b.z),edge(a.x,a.y,a.z),dark,6);
        // Continue the door's rubber bead and bright edge onto fixed glass.
        const profile=[[.014,-.008],[.014,.003],[.01,.008],[.005,.01],[-.012,.01],[-.023,0],[-.024,-.082]];
        for(let k=1;k<profile.length;k++){
          const l=profile[k-1],r=profile[k];
          quad(p(a,...l),p(b,...l),p(b,...r),p(a,...r),k===3?trim:black);
        }
      }
    }
    if(info.vehicle>=27)quad(flank(t,-.012),flank(1,-.012),edge(.51,y3-.21,z3),edge(.51,y0-.25,-.453125),dark);
    quad(lid(s,0),lid(s,1),lid(s,1,-.028),lid(s,0,-.028),black);
    for(const j of [0,1]){
      quad(lid(0,j),lid(s,j),lid(s,j,-.03),lid(0,j,-.03),dark);
      const z=j?z2:z1,y=j?y2:y1,w=j?w2:w1;
      quad(lid(0,j),lid(s,j),edge(w,y-.01,z+(j?-.029:.029)),edge(0,y-.01,z+(j?-.029:.029)),dark,6);
    }
  }
  const base=floor;
  const back=bed?z3+.025:z3;
  for(const s of [-1,1])box(s*.094,s*card,base-.036,base,back,z0,black);
  const dash=Math.min(front-.028,z1+(z0-z1)*.49);
  const seatZ=info.vehicle>=27?z2+.13:Math.max(z2+.105,Math.min(dash-.62,Math.max(rear+.073,dash-.94)));
  const width=info.vehicle>=27?1:Math.min(1.12,(card-.088)/.55,w1/.49,w2/.46);
  tunnel(info,back,z0,y0,width,tools);
  footwell(info,tools,bar,dash,width);
  if(info.vehicle<27)rearCabin(info,tools,bar,base,seatZ,width);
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
  // Scale the controls and seating independently of the windshield.
  seating(cabinTools(tools,bar,width));
  function seating({box,quad,bar}){
    box(-.55,.55,y0-.21,y0-.017,dash-.008,dash+.12,black);
    for(const s of [-1,1]){
      const x=s*.29;
      for(let j=0;j<5;j++) box(x*1.55-.072,x*1.55+.072,y0-.088+j*.012,y0-.084+j*.012,dash-.016,dash,steel);
      sportSeat(s*.308,seatZ,base,y0,Math.min(y1,y2),dash,{box,quad,bar,black,steel,hide,piping,dark});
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
  }
  if(info.vehicle<27)return;
  box(-.53,.53,y0-.385,y2-.082,z2-.16,z2-.10,dark);
  for(let i=0;i<12;i++)box(-.47,.47,y0+.04+i*.014,y0+.045+i*.014,z2-.10,z2-.092,black);
  // The engine is visible through the rear glass between two carbon rails.
  for(const s of [-1,1])quad([s*.411,y3,z3],[s*.5,y3,z3],
    [s*.49,y0+.08,z2-.13],[s*.411,y0+.08,z2-.13],dark,6);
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

function showInterior(info,tools){
  const {vehicle,part,side}=info,{quad,solid,box,black,steel,chrome}=tools;
  if(part===77||part===78)return windowVisor(vehicle,part,tools);
  if(part===93&&!side){
    showInterior({...info,part:92,closed:true},tools);
    for(const s of [-1,1])showInterior({...info,side:s},tools);
    return;
  }
  if(!info.local&&(part===92||part===93)){
    const fit=bodyDetails.get(100+6*vehicle).fit;
    jambLining(fit,part===93?side:0,tools);
  }
  if(part===92&&!info.local){
    const fit=bodyDetails.get(100+6*vehicle).fit;
    doorSteps(fit,vehicle,tools);
    if(!info.closed)rocker(fit,vehicle,tools);
  }
  if(vehicle<27&&!info.local){
    const body=bodyDetails.get(100+6*vehicle),fit=body.fit;
    if(part===93)doorSeal(info,fit.card,tools);
    showInterior({...info,local:true},doorTools(tools,fit));
    return;
  }
  const i=vehicle-27,front=info.local ? .891 : [.891,.781,.953][i],rear=-.453;
  const [,z0,y0]=info.local?cabins[27]:cabins[vehicle];
  const lining=[.125,.135,.18],leather=[.27,.12,.115],ice=[.19,.78,1];
  function speaker(point){
    const rings=[[1,0,black],[.97,.04,steel],[.94,.065,chrome],[.91,.07,ice],[.88,.06,black],
      [.81,.1,lining],[.74,.06,black],[.69,.035,steel],[.34,-.046,lining],[.30,.01,black],
      [.255,.06,steel],[.22,.084,lining],[0,.125,black]];
    const polar=(k,j)=>{
      const [r,h]=rings[k],a=j*Math.PI/32;
      return point(r*Math.cos(a),r*Math.sin(a),h);
    };
    for(let k=1;k<rings.length;k++)for(let j=0;j<64;j++)
      quad(polar(k-1,j),polar(k-1,j+1),polar(k,j+1),polar(k,j),rings[k][2]);
  }
  if(part===92){
    for(const s of [-1,1]){
      const block=(x,X,y,Y,z,Z,c,k)=>box(s*x,s*X,y,Y,z,Z,c,k);
      for(const z of [rear,front]){
        const top=z===rear?y0+.022:y0-.062;
        block(.54,.792,.19,top,z-.032,z+.032,lining);
        block(.66,.685,.22,top,z-.04,z+.04,black);
        block(.771,.80,.22,top,z-.037,z+.037,black);
      }
      for(const y of [.32,.55])block(.7,.815,y,y+.057,front-.065,front+.04,steel);
      block(.73,.82,.42,.54,rear+.032,rear+.045,steel);
      block(.755,.795,.45,.51,rear+.045,rear+.077,black);
      block(.764,.786,.459,.5,rear+.077,rear+.086,chrome);
      // Solid returns behind the latch and below the fixed quarter glass.
      if(!info.local)block(.48,.79,.19,y0+.012,rear-.31,rear-.025,lining,6);
      if(!info.local)block(.52,.785,.19,y0-.055,front+.03,z0,black);
    }
  }else if(part===93){
    const x=info.local ? .717 : [.717,.703,.718][i],s=side;
    if(!info.local)doorSeal(info,x,tools);
    const block=(a,b,y,Y,z,Z,c,k)=>box(s*(x+a),s*(x+b),y,Y,z,Z,c,k);
    block(-.025,.085,.177,.701,rear+.012,front-.014,lining);
    block(-.038,-.025,.214,.668,rear+.045,front-.055,black,6);
    block(-.052,-.038,.405,.64,rear+.082,front-.093,leather);
    block(-.059,-.052,.602,.612,rear+.086,front-.10,ice);
    block(-.111,-.035,.387,.443,rear+.155,front-.41,lining);
    block(-.115,-.049,.441,.45,rear+.165,front-.42,steel);
    block(-.068,-.051,.49,.56,front-.45,front-.16,black);
    block(-.09,-.068,.515,.541,front-.417,front-.20,chrome);
    block(-.105,-.04,.212,.292,rear+.13,front-.45,lining);
    block(-.018,.084,.17,.667,rear-.006,rear+.022,black);
    block(.008,.078,.42,.54,rear-.011,rear-.006,steel);
    block(.036,.081,.45,.513,rear-.017,rear-.01,black);
    block(.02,.094,.247,.28,rear-.012,rear-.006,[1,.09,.045]);
    speaker((a,b,h)=>[s*(x-.067-.111*h),.337+.111*b,front-.235+.111*a]);
  }else{
    // Follow the underside of the hood, with a drop at the nose.
    const nose=[2.016,1.984,2.188][i],span=nose-z0;
    const deck=t=>[.646,.665,.63][i]-.052*t-.257*Math.max(0,(t-.56)/.44);
    const P=(x,t,h=0)=>[x,deck(t)+h,z0+span*t];
    if(part===94){
      for(const [a,b] of [[0,.56],[.56,1]]){
        quad(P(-.475,a),P(.475,a),P(.475,b),P(-.475,b),lining,6);
        for(const s of [-1,1]){
          const x=s*.468;
          quad(P(x,a),P(x,b),P(x,b,-.30),P(x,a,-.30),black);
          quad(P(x,a,.004),P(x,b,.004),P(x-s*.012,b,.004),P(x-s*.012,a,.004),steel);
        }
      }
    }else{
      const four=part===100,r=four?.102:part===99?.18:.154;
      const slab=(a,b,h,H,c,k=0)=>{
        const face=d=>[P(-.458,a,d),P(.458,a,d),P(.458,b,d),P(-.458,b,d)];
        solid(face(H),face(h),c,k);
      };
      slab(.028,.55,.001,.029,black,6);
      slab(.034,.045,.03,.033,ice);
      for(const x of four?[-.333,-.111,.111,.333]:[-.224,.224])
        speaker((a,b,h)=>P(x+r*a,.294+r*b/span,.044+h*r));
      slab(.59,.83,.005,.03,lining);
      for(let j=0;j<12;j++)slab(.6+j*.018,.607+j*.018,.03,.038,j===6?ice:steel);
    }
  }
}

// Follow the same A-D glass baseline as tools/car_parts.py. The outer
// ends land on the packed body ribs, not on a constant-width box.
function doorSeal({vehicle,side:s},card,{quad,black}){
  const body=bodyDetails.get(100+6*vehicle),{door:rows}=beltRows(body);
  const top=vehicle<27?body.fit.top:.701;
  const vinyl=[.114,.125,.158],trim=[.29,.33,.4];
  function section({inner:u,y:v,z}){
    const p=(u,v)=>[s*u,v,z];
    return [p(u+.014,v-.008),p(u+.014,v+.003),p(u+.01,v+.008),
      p(u+.005,v+.01),p(u-.012,v+.01),p(u-.023,v),
      p(card-.03,top-.005),p(card+.06,top-.011)];
  }
  const colors=[black,vinyl,trim,black,black,vinyl,black];
  for(let i=1;i<rows.length;i++){
    const a=section(rows[i-1]),b=section(rows[i]);
    for(let j=0;j<colors.length;j++)quad(a[j],b[j],b[j+1],a[j+1],colors[j]);
    if(i===1||i===rows.length-1){
      const end=i===1?a:b;
      quad(end[0],end[2],end[6],end[7],black);
    }
  }
}

// A rounded rain channel runs up the A pillar, along the roof rail,
// then tapers over the rear quarter. Both shop finishes use the same lip.
function windowVisor(vehicle,part,{quad,black},side=0,fixed=false){
  const [,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3,w3]=cabins[vehicle];
  const A=[w0,y0,z0],B=[w1,y1,z1],C=[w2,y2,z2],D=[w3,y3,z3];
  const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
  const trim=part===78?[.52,.59,.68]:[.155,.183,.24];
  const smoke=part===78?[.205,.245,.30]:[.068,.081,.127];
  const {front,rear}=bodyDetails.get(100+6*vehicle).fit;
  // Follow the moving frame behind the little fixed triangular front pane.
  const foot=mix(A,D,Math.max(0,(z0-front)/(z0-z3)));
  const path=[mix(B,foot,.87),mix(B,foot,.10)];
  function corner(a,b,c){
    for(let j=1;j<=12;j++){
      const t=j/12;
      path.push(mix(mix(a,b,t),mix(b,c,t),t));
    }
  }
  corner(path[1],B,mix(B,C,.14));
  path.push(mix(C,B,.14));
  corner(path.at(-1),C,mix(C,D,.09));
  path.push(mix(C,D,.35));
  // Split at the actual packed rear corner, shared by both frames.
  const split=Math.round(Math.max(z2,rear)*64)/64;
  const cut=path.findIndex(p=>p[2]<split);
  const a=path[cut-1],b=path[cut];
  path.splice(cut,0,mix(a,b,(a[2]-split)/(a[2]-b[2])));
  for(const s of side?[side]:[-1,1]){
    let prev;
    for(let j=1;j<path.length;j++){
      const mid=(path[j-1][2]+path[j][2])*.5;
      const moving=mid>=split;
      const steps=Math.max(3,Math.ceil(Math.abs(path[j][2]-path[j-1][2])*48));
      for(let k=0;k<=steps;k++){
        if(j>1&&!k)continue;
        const [x,y,z]=mix(path[j-1],path[j],k/steps);
        const fade=Math.min(1,(path[0][2]-z)/.34,(z-path.at(-1)[2])/.31);
        const f=Math.sqrt(Math.max(0,fade)),p=(dx,dy)=>[s*(x+.003+dx*f),y+dy*f,z];
        const row=[p(-.009,.003),p(.006,.009),p(.022,.005),p(.041,-.009),
          p(.057,-.035),p(.057,-.04),p(.051,-.041),p(.034,-.014),p(0,-.006),p(-.009,.003)];
        if(prev&&(fixed?!moving:!side||moving)){
          const materials=[black,trim,smoke,smoke,trim,black,black,black,black];
          for(let n=0;n<materials.length;n++)quad(prev[n],row[n],row[n+1],prev[n+1],materials[n]);
        }
        prev=row;
      }
    }
  }
}

// The four inner lip coordinates are the quantized SHOW_DOORS paint edges,
// rear to front. Use the same terminal sections for the two fixed pieces.
function beltRows(info){
  if(info.fit.rows)return info.fit.rows;
  const i=info.vehicle-27,front=[57,50,61][i]/64,rear=-29/64;
  const [,z0,y0,w0,,y1,w1,,,,z3,y3,w3]=cabins[info.vehicle];
  const lip=[[37,40,42,43],[38,40,42,43],[33,36,39,41]][i];
  const rows=[...info.waist.values()].sort((a,b)=>a[2]-b[2]).map(([x,y,z])=>{
    const t=(z0-z)/(z0-z3),h=y0+t*(y3-y0);
    const glass=w0+t*(w3-w0)-(w0-w1)*Math.max(0,y-h)/(y1-y0);
    // Turn the last section down into the windshield corner.
    const corner=z===Math.round(z0*64)/64;
    return {x,y,z,inner:Math.round((corner?w0:glass)*64)/64,level:corner?Math.round(y0*64)/64:y};
  });
  const door=rows.filter(r=>r.z>=rear&&r.z<=front);
  door.forEach((r,j)=>r.inner=lip[j]/64);
  return {door,nose:rows.filter(r=>r.z>=front),tail:rows.filter(r=>r.z<=rear)};
}

// Cab-to-bed join and rail dimensions from the bed tuples in gen_car.py.
// z of front wall, z of tailgate, inside half-width and rail datum.
const rackDepth={TANUKI:-.52,RIDGEBACK:-.95,SANDSTORM:-.73};
const loadBeds={
  RANCHER:[-.68,-2.32,.66,1],HAULMASTER:[-.88,-2.72,.78,1.32],
  TANUKI:[-.42,-2.08,.60,.94],RIDGEBACK:[-.86,-2.52,.74,1.14],
  COPPERHEAD:[-.62,-2.36,.72,1.01],SANDSTORM:[-.62,-2.28,.66,1.22],
  IRONSIDE:[-.78,-2.86,.82,1.44]
};

function cabinFit(vehicle,measure,waist){
  const [name,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3,w3]=cabins[vehicle];
  const bed=loadBeds[name],van=name==='PARCEL'||name==='KURIER';
  const ribs=[...measure.sections.values()].map(row=>[...row.values()])
    .filter(row=>row.length>=4&&row.some(p=>p[1]<y0-.28)).sort((a,b)=>a[0][2]-b[0][2]);
  const front=ribs.at(-1)[0][2],rear=ribs[0][0][2];
  const floor=Math.min(...ribs.flat().map(p=>p[1]))+.07;
  const card=Math.min(...ribs.map(row=>row[0][0]))-.133;
  const glass=(x,y,z)=>{
    const t=Math.min(1,Math.max(0,(z0-z)/(z0-z3))),h=y0+t*(y3-y0);
    const inner=w0+t*(w3-w0)-(w0-w1)*Math.max(0,y-h)/(y1-y0);
    return {x,y,z,inner,level:Math.max(h,y)};
  };
  const door=ribs.map(row=>{
    const r=glass(...row[3]);
    const lip=row.find(([x,y])=>x<r.x&&y>=r.y-.001);
    if(lip){r.inner=lip[0];r.level=lip[1];}
    return r;
  });
  const run=(start,end,width,height)=>{
    const sign=Math.sign(end-start.z);
    const list=[start,...[...waist.values()].filter(p=>(p[2]-start.z)*sign>.008&&(end-p[2])*sign>.008)
      .sort((a,b)=>sign*(a[2]-b[2])).map(p=>glass(...p))];
    if(Math.abs(end-start.z)>.008){
      const [x,y]=waist.get(end)||[Math.max(width+.045,list.at(-1).x),height];
      list.push({x,y,z:end,inner:width,level:height});
    }
    return list;
  };
  const snap=x=>Math.round(64*x)/64;
  const nose=run(door.at(-1),Math.max(front,snap(z0)),snap(w0),snap(y0));
  const tail=run(door[0],Math.min(rear,snap(z3)),snap(w3),snap(y3)).reverse();
  const top=Math.min(y0,...door.map(p=>p.y))-.049;
  const contour=ribs.map(row=>row.slice(0,4)),jambs=[contour[0],contour.at(-1)];
  return {bed,van,front,rear,card,floor,top,jambs,contour,rows:vehicle<27?{nose,tail,door}:null};
}

// Keep the paired racing stripes back from the glass seals and panel ends.
// Interpolate on the original painted slope when shortening a strip.
function fitStripes(bytes,vehicle){
  const out=bytes.slice(),d=new DataView(out.buffer),h=p=>d.getUint16(p,true);
  const [,z0,, ,z1,y1,,z2,y2,,z3]=cabins[vehicle];
  const rows=new Map();
  for(let j=0;j<h(0);j++){
    const m=8+4*j;
    for(let b=out[m+3];b<out[m+3]+out[m+2];b++){
      const rec=h(2)+8*b;
      for(let i=0;i<h(rec+4);i++){
        const p=h(4)+h(rec)*32+32*(i>>1)+8*(i&1);
        const [x,y,z]=[0,2,4].map(k=>d.getInt16(p+k,true));
        if(!x)continue;
        const zone=y>=Math.min(y1,y2)*64-1?'roof':z>=z0*64-1?'front':'rear';
        const key=zone+':'+x;
        if(!rows.has(key))rows.set(key,[]);
        rows.get(key).push({p,y,z,zone});
      }
    }
  }
  for(const row of rows.values()){
    const {zone}=row[0],a=Math.min(...row.map(r=>r.z)),b=Math.max(...row.map(r=>r.z));
    const lo=zone==='roof'?Math.round(z2*64):zone==='front'?Math.round(z0*64):a;
    const hi=zone==='roof'?Math.round(z1*64):zone==='rear'?Math.round(z3*64):b;
    if(hi-lo<4)continue;
    for(const r of row){
      const z=Math.max(lo+2,Math.min(hi-2,r.z));
      if(z===r.z)continue;
      const next=row.filter(q=>(q.z-r.z)*(z-r.z)>0).sort((a,b)=>Math.abs(a.z-r.z)-Math.abs(b.z-r.z))[0];
      if(next)d.setInt16(r.p+2,Math.round(r.y+(next.y-r.y)*(z-r.z)/(next.z-r.z)),true);
      d.setInt16(r.p+4,z,true);
    }
  }
  return out;
}

// The moving door is always present under the optional flare. Keep the
// entire fixed step inboard of its lining, including the illuminated insert.
function doorSteps({card,floor,front,rear},vehicle,{box,black,steel}){
  const lining=vehicle<27?card:[.717,.703,.718][vehicle-27];
  const scale=Math.min(1,lining/.717);
  const edge=lining+.012*scale;
  const ledge=(side,l,r,y,Y,inset,color,material=0)=>
    box(side*(edge-l*scale),side*(edge-r*scale),floor+y,floor+Y,
      rear+inset,front-inset,color,material);
  for(const s of [-1,1]){
    ledge(s,.224,0,-.063,.006,.012,[.125,.135,.18],6);
    ledge(s,.196,.028,.006,.016,.065,steel);
    ledge(s,.164,.06,.016,.021,.151,black);
    ledge(s,.119,.106,.021,.025,.202,[.19,.78,1]);
  }
}

// Keep material and primitive handling shared with Tempesta while fitting
// each door to its measured inner skin, hinge, striker and sill.
function doorTools(tools,fit){
  const {rear,front,card,floor,top}=fit;
  const point=([x,y,z])=>[x*card/.717,
    floor+(y-.245)*(top-floor)/(.701-.245),
    rear+(z+.453)*(front-rear)/1.344];
  return {...tools,
    box(x,X,y,Y,z,Z,c,k){
      const a=point([x,y,z]),b=point([X,Y,Z]);
      tools.box(a[0],b[0],a[1],b[1],a[2],b[2],c,k);
    },
    quad(a,b,c,d,color,k){tools.quad(point(a),point(b),point(c),point(d),color,k);}
  };
}
function cabinTools(tools,bar,width){
  const point=([x,y,z])=>[x*width,y,z];
  return {
    box(x,X,...rest){tools.box(x*width,X*width,...rest);},
    bar(a,b,r,c){bar(point(a),point(b),r*Math.min(width,1),c);},
    quad(a,b,c,d,color,k){tools.quad(point(a),point(b),point(c),point(d),color,k);}
  };
}

function rearCabin(info,{box,quad,black,steel},bar,base,seat,width){
  const [name,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3,w3]=cabins[info.vehicle];
  const {card,front,rear,bed,van,top}=info.fit;
  const dark=[.086,.093,.129],liner=[.14,.15,.18],red=[.7,.042,.031];
  const snap=n=>Math.round(64*n)/64;
  const back=snap(z3),bottom=snap(y3),glass=snap(w3);
  const end=Math.max(back,rear);
  for(const s of [-1,1]){
    // Transition from the sill to the fixed quarters without a cross-car shelf.
    for(const run of [info.fit.rows.tail,info.fit.rows.nose]){
      for(let j=1;j<run.length;j++){
        const p=(r,lower)=>[s*(lower?card-.024:r.inner-.022),lower?base:r.level-.014,r.z];
        const a=run[j-1],b=run[j];
        quad(p(a,true),p(b,true),p(b,false),p(a,false),dark);
      }
    }
    bar([s*glass,bottom,back],[s*snap(w2),snap(y2),snap(z2)],bed?.032:.017,black);
    bar([s*w0,y0,z0],[s*w1,y1,z1],.014,black);
  }
  box(-glass,glass,base,bottom,back,back+.032,liner);
  bar([-glass,bottom,back],[glass,bottom,back],.019,black);
  if(bed){
    // The bed, its cover and accessories sit aft of this wall. Frame the
    // glass using its four packed corners, leaving its centre transparent.
    const [head,tail,w,y]=bed;
    const upper=snap(y2),roof=snap(z2),half=snap(w2);
    const rack=rackDepth[name];
    if(rack){
      const radius=.09,high=upper-.049,post=w+.028;
      const metal=[.20,.224,.26];
      bar([-post+radius,high,rack],[post-radius,high,rack],.032,metal);
      for(const s of [-1,1]){
        const point=a=>[s*(post-radius+radius*Math.cos(a)),high-radius+radius*Math.sin(a),rack];
        for(let j=0;j<8;j++)bar(point(j*Math.PI/16),point((j+1)*Math.PI/16),.032,metal);
        for(const [z,h] of [[rack,high-radius],[rack-.33,high-.153]]){
          bar([s*post,y+.108,z],[s*post,h,rack],.029,metal);
          box(s*w,s*(w+.067),y+.106,y+.136,z-.056,z+.056,black);
        }
      }
    }
    for(const s of [-1,1]){
      const side=(x,h,z)=>[s*x,h,z];
      // A deep cab post returns from the rear pane to the side glass.
      quad(side(glass,bottom,back),side(half,upper,roof),
        side(half+.012,upper-.014,roof+.085),side(glass+.012,bottom,back+.096),liner);
      quad(side(glass,bottom,back),side(half,upper,roof),
        side(half-.093,upper-.031,roof+.011),side(glass-.105,bottom,back+.011),dark);
      box(s*(glass-.092),s*(glass+.009),base,bottom,back,back+.052,dark);
      bar(side(half-.087,upper-.03,roof-.003),side(glass-.096,bottom+.02,back-.003),.011,black);
      for(let i=1;i<=7;i++){
        const x=s*i*w/8;
        box(x-.009,x+.009,y+.052,y+.064,tail+.025,head-.025,dark);
      }
      box(s*w,s*(w+.066),y+.098,y+.108,tail,head,black);
    }
    box(-half,half,upper-.042,upper,roof-.013,roof+.016,dark);
    box(-.163,.163,upper-.039,upper-.01,roof-.024,roof-.014,red);
    box(-w,w,y+.045,y+.095,head-.022,head,dark);
    return;
  }
  if(van){
    const z=end-.08;
    box(-card,card,base,y2-.052,z-.03,z,liner);
    for(let j=-4;j<=4;j++)box(j*.141-.019,j*.141+.019,base,y2-.063,z,z+.016,dark);
    return;
  }
  if(name==='FRECCIA'||name==='WASP'){
    box(-card,card,base,y0+.013,seat-.113,seat-.084,liner);
    return;
  }
  if(seat-back>1.14&&seat-z2>.51){
    const z=Math.max(back+.25,z2+.025);
    box(-card*.84,card*.84,base,y0-.25,z,z+.395,dark);
    box(-card*.84,card*.84,y0-.26,y0+.073,z-.056,z+.063,liner);
    for(const s of [-1,1]){
      const x=s*.29*width;
      box(x-.114,x+.114,y0+.073,Math.min(y2-.08,y0+.24),z-.039,z+.053,dark);
      bar([x-.087,y0-.245,z+.067],[x-.087,y0+.064,z+.067],.005,steel);
    }
  }else if(seat-back>.56){
    box(-glass*.88,glass*.88,base,top,back+.03,seat-.095,dark);
    for(let j=-3;j<=3;j++)box(j*.11-.022,j*.11+.022,top,top+.008,back+.075,seat-.15,liner);
  }
}

// Fixed to the cabin, independent of door and bonnet transforms.
function footwell(info,{box,solid,black,steel},bar,dash,width){
  const [,z0,y0]=cabins[info.vehicle];
  const {floor,card,front}=info.fit;
  const wall=Math.min(front-.018,z0-.04,dash+.175);
  const top=y0-.115,under=y0-.191;
  const felt=[.088,.094,.119],rubber=[.047,.053,.074],alloy=[.64,.69,.77];
  // Overlap floor, dash pad and hinge returns, including the short van cowl.
  box(-card,card,floor-.014,top,wall,wall+.025,felt);
  box(-card,card,under,top,dash-.004,wall+.014,black);
  for(const side of [-1,1]){
    box(side*(card-.033),side*(card+.009),floor-.01,top,wall-.012,front+.025,felt);
    box(side*(.122*width),side*(.515*width),floor+.001,floor+.006,dash-.16,wall,rubber);
  }
  const height=Math.min(1,(under-floor)/.315);
  const bank=wall-.125;
  // The driver sits on +X. Suspended brake and clutch, longer throttle face.
  for(const [x,w,h,lift,depth] of [
    [.426,.081,.081,.148,0],[.296,.09,.081,.148,0],[.177,.057,.129,.119,.026]
  ]){
    const point=(dx,dy,d=0)=>[(x+dx)*width,floor+(lift+dy)*height,bank+depth+.31*dy*height+d];
    const stem=point(0,0,.015);
    bar(stem,[x*width,under+.015,wall-.022],.012,steel);
    const face=(inset,d)=>{
      const a=w/2-inset,b=h/2-inset,c=.008;
      return [[-a+c,-b],[a-c,-b],[a,-b+c],[a,b-c],[a-c,b],[-a+c,b],[-a,b-c],[-a,-b+c]]
        .map(([u,v])=>point(u,v,d));
    };
    solid(face(0,0),face(0,.015),rubber);
    solid(face(.003,-.004),face(.003,0),alloy);
    for(let v=-h/2+.017;v<h/2-.009;v+=.016){
      const pad=d=>[[-1,-1],[1,-1],[1,1],[-1,1]].map(([i,j])=>point(i*(w/2-.011),v+j*.004,d));
      solid(pad(-.007),pad(-.004),rubber);
    }
  }
}

// A continuous return down both ends of the door card, and a matching
// recessed wall on the fixed side of the opening. Keep the latch proud.
function jambLining({jambs,card,floor,top},moving,{quad,black}){
  const liner=[.119,.131,.167],rubber=[.056,.061,.078];
  for(const side of moving?[moving]:[-1,1]){
    for(const [j,rib] of jambs.entries()){
      const outward=j?1:-1,z=rib[0][2],p=(x,y,d)=>[side*x,y,z+outward*d];
      if(moving){
        const [x,y]=rib[3],low=floor-.02;
        const lip=p(card+.063,low,0),upper=p(Math.min(card+.063,x-.018),Math.min(y,top+.04),0);
        const a=p(card-.019,low,-.004),b=p(card-.019,top,-.004);
        const rim=rib.map(([w,h])=>p(w,h,-.002));
        quad(lip,rim[0],rim[1],upper,liner);
        quad(upper,rim[1],rim[2],rim[3],liner);
        quad(lip,upper,b,a,liner);
        quad(a,b,p(card-.019,top,-.042),p(card-.019,low,-.042),black);
        quad(upper,p(x,y,0),p(card-.019,top,-.042),b,rubber);
        quad(lip,a,p(card-.019,low,-.042),p(card+.063,low,-.042),black);
      }else{
        const rows=rib.map(([x,y])=>[
          p(x-.012,y,.01),p(x-.035,y,.018),
          p(card-.021,Math.min(top+.02,y),.018),p(card-.021,Math.min(top+.02,y),.068)
        ]);
        for(let i=1;i<rows.length;i++)for(let k=0;k<3;k++){
          const a=rows[i-1],b=rows[i];
          quad(a[k],b[k],b[k+1],a[k+1],k===1?liner:rubber);
        }
        quad(...rows.at(-1),black);
      }
    }
  }
}

// Fixed part of the opening, submitted only when the hinged doors replace
// the closed shell. Bridge the floor to every rib, including both jambs.
function rocker({contour,card,floor},vehicle,{quad,black,steel}){
  const lining=vehicle<27?card:[.717,.703,.718][vehicle-27];
  const edge=lining+.012*Math.min(1,lining/.717);
  const colours=[black,[.17,.185,.221],steel,[.091,.098,.126],black,black];
  for(const side of [-1,1]){
    let previous;
    for(const [index,rib] of contour.entries()){
      const [x,y,z]=rib[0],end=index===0?-.025:index===contour.length-1 ? .025 : 0;
      const p=(w,h)=>[side*w,h,z+end];
      const outer=Math.max(x,rib[1][0]);
      const row=[p(edge-.042,floor-.009),p(edge-.006,floor+.003),
        p(x-.046,floor+.002),p(x-.038,floor+.004),p(x-.017,floor-.008),
        p(outer,y+.014),p(outer,y-.025)];
      if(previous)for(let k=0;k<colours.length;k++)
        quad(previous[k],row[k],row[k+1],previous[k+1],colours[k],k===1?6:0);
      if(end)for(let k=1;k<row.length-1;k++)quad(row[0],row[k],row[k+1],p(edge-.042,y-.025),black);
      previous=row;
    }
  }
}

// Closed upholstery sections. Both faces meet at the same rolled perimeter.
function sportSeat(x,z,base,belt,roof,dash,{box,quad,bar,black,steel,hide,piping,dark}){
  const hip=Math.max(base+.17,Math.min(base+.30,belt-.29));
  const length=Math.min(.54,dash-z-.11),shoulder=roof-.235;
  const leather=[.35,.147,.12],gusset=[.155,.085,.084];
  function pad(surface,rows,kind){
    const point=(i,j,back=false)=>{
      const u=i/10,v=j/rows,t=2*v-1;
      const round=Math.sqrt(Math.max(0,(1-u**8)*(1-t**8)));
      const wing=Math.exp(-45*(Math.abs(u)-.79)**2);
      return surface(u*(1-.115*t**8),v,round,wing,back);
    };
    for(let j=0;j<rows;j++){
      for(let i=-10;i<10;i++){
        const zone=Math.abs(i+.5);
        const face=(back,c,k)=>quad(point(i,j,back),point(i+1,j,back),
          point(i+1,j+1,back),point(i,j+1,back),c,k);
        face(false,zone<5?leather:zone<6?gusset:zone<9?hide:dark,zone<5?kind:0);
        face(true,dark,kind===11?6:0);
      }
      // Follow each panel break with narrow contrasting welt.
      for(const sign of [-1,1]){
        const seam=(j,f)=>{
          const a=point(sign*5,j),b=point(sign*6,j);
          a[kind===10?1:2]+=.002;
          return a.map((v,k)=>v+(b[k]-v)*f);
        };
        quad(seam(j,0),seam(j,.16),seam(j+1,.16),seam(j+1,0),piping);
      }
    }
  }
  for(const s of [-1,1]){
    const rail=x+s*.12;
    box(rail-.017,rail+.017,base,base+.033,z+.04,z+length-.035,steel);
    box(rail-.023,rail+.023,base+.026,hip-.071,z+.062,z+length-.05,black);
  }
  box(x-.154,x+.154,hip-.105,hip-.059,z+.056,z+length-.047,dark);
  pad((u,v,r,w,b)=>[x+.194*u,
    hip-.052+.035*v-.024*v**6+r*(b?-.052:.049+.072*w+.004*Math.cos(10*Math.PI*v)),
    z+.012+length*v],14,10);
  pad((u,v,r,w,b)=>[x+u*(.185+.023*Math.sin(Math.PI*v)-.047*v**6),
    hip-.04+v*(shoulder-hip+.04),
    z+.112-.124*v+r*(b?-.044:.054+.035*Math.exp(-28*(v-.28)**2)+.086*w+.004*Math.cos(12*Math.PI*v))],16,11);
  for(const s of [-1,1])bar([x+s*.064,shoulder-.04,z+.006],[x+s*.064,shoulder+.06,z+.006],.009,steel);
  pad((u,v,r,w,b)=>[x+.122*u,shoulder+.022+.144*v,z+.007-.02*v+r*(b?-.05:.064+.009*w)],8,11);
}

// Box the console into the carpet. Leave the underside of the arch open.
function tunnel({radius,fit:{floor}},rear,front,belt,width,{quad}){
  const h=Math.max(radius+.081,floor+.105,belt-.328);
  const w=Math.max(.105,.115*width),lining=[.114,.121,.156];
  const profile=[[-w,floor-.018],[-w,h-.055],[-w*.83,h-.014],[-w*.58,h],
    [w*.58,h],[w*.83,h-.014],[w,h-.055],[w,floor-.018]];
  const at=(i,z)=>[...profile[i],z];
  for(let i=1;i<profile.length;i++)
    quad(at(i-1,rear),at(i,rear),at(i,front),at(i-1,front),lining);
  for(const z of [rear,front])for(let i=1;i<profile.length-1;i++)
    quad(at(0,z),at(i,z),at(i+1,z),at(0,z),lining);
}
