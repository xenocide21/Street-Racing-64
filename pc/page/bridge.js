'use strict';
// Locate the two spans in the desktop /city.bin. Flat steel has unused
// texture coordinates. Encode distances there for the HD material only.
function bridgeSteel(pack){
  const dir=new DataView(pack.buffer,pack.byteOffset,pack.length),decoder=new TextDecoder();
  let e=8;
  const stop=8+dir.getUint32(4,true)*48;
  while(e<stop&&decoder.decode(pack.subarray(e,e+9))!=='/city.bin')e+=48;
  if(e===stop)return;
  const b=dir.getUint32(e+40,true);
  const view=new DataView(pack.buffer,pack.byteOffset+b,dir.getUint32(e+44,true));
  const u=p=>view.getUint32(p,true),h=p=>view.getUint16(p,true),f=p=>view.getFloat32(p,true);
  if(u(0)!==0x53523144)return;
  for(let i=0;i<u(4);i++){
    const c=u(96)+60*i;
    const nearSpan=f(c+32)>=334;
    for(let j=h(c+52);j<h(c+52)+h(c+54);j++){
      const m=u(100)+8*j;
      if(view.getUint8(m)!==21)continue;
      const first=h(m+4)*65536+h(m+6);
      for(let k=first;k<first+h(m+2);k++){
        const batch=u(104)+12*k;
        const points=[];
        for(let n=0;n<h(batch+8);n++){
          const pair=u(108)+32*(u(batch)+(n>>1)),p=pair+8*(n&1),uv=pair+24+4*(n&1);
          const coord=d=>view.getInt16(p+d,true)/16;
          const x=f(c)+coord(0),y=coord(2),z=f(c+8)+coord(4);
          points.push({x,y,z,uv});
        }
        const indices=u(112)+2*u(batch+4);
        for(let a=0;a+3<h(batch+10);a++){
          if(!(h(indices+2*a)&32768))continue;
          const q=[0,1,2,3].map(n=>points[h(indices+2*(a+n))&4095]);
          if(q.some(p=>!p))continue;
          const range=k=>Math.max(...q.map(p=>p[k]))-Math.min(...q.map(p=>p[k]));
          const x=q[0].x,z=q[0].z;
          // The downtown lamp has two crossing posts, a rising arm and
          // a narrow downward-facing diffuser. Use their unused UVs only.
          const run=Math.hypot(q[2].x-x,q[2].z-z);
          const width0=Math.hypot(q[1].x-x,q[1].z-z);
          const rise=q[2].y-q[0].y;
          const pole=run===0&&Math.abs(rise-7.6)<.07&&width0>=.125&&width0<=.25;
          const arm=Math.abs(run-2.2)<.09&&Math.abs(rise-.3)<.08;
          const lens=Math.abs(run-.9)<.09&&Math.abs(rise-.04)<.08;
          if((pole||((arm||lens)&&Math.abs(width0-.36)<.09))&&q[1].y===q[0].y&&q[2].y===q[3].y
             &&q.every(p=>h(p.uv)===0&&h(p.uv+2)===0)){
            q.forEach((p,j)=>{
              view.setInt16(p.uv,32*((pole?-940:arm?-930:-920)+(j%2)),true);
              view.setInt16(p.uv+2,j>=2?32:0,true);
            });
            continue;
          }
          if(!nearSpan)continue;
          const far=z>=435&&Math.abs(x-214)<12&&f(c+32)>800;
          if(!far&&(Math.min(Math.abs(z-363),Math.abs(z-336.8))>1.4||x< -207||x>187))continue;
          const dx=range('x'),dy=range('y'),dz=range('z');
          const length=far?dz:dx,width=far?dx:dz;
          let kind=0;
          if(dy>44&&Math.max(dx,dz)<3)kind=1;
          else if(width>18&&width<27&&dy<3)kind=2;
          else if(length>.2&&length<15&&width===0&&dy>.2)kind=3;
          else if(length>0&&length<.2&&width===0&&dy>1)kind=4;
          if(!kind)continue;
          const min=k=>Math.min(...q.map(p=>p[k]));
          for(const p of q){
            const along=far?p.z-436:p.x+206;
            const face=kind===1?(dx?p.x-min('x'):p.z-min('z'))/Math.max(dx,dz):
              kind===2?(far?p.x-min('x'):p.z-min('z'))/width:0;
            const v=kind===2?(p.y-min('y'))/Math.max(.01,dy):kind===3?along:p.y;
            view.setInt16(p.uv,(-1000+kind*10+face)*32,true);
            view.setInt16(p.uv+2,v*32,true);
          }
        }
      }
    }
  }
}

const spanMaterial=`
  if(uv.x>=-940.01 && uv.x< -918.){
    float u=fract((uv.x+940.1)*.1)*10.-.1,v=uv.y;
    float edge=min(u,1.-u);
    vec3 warm=vec3(1.,.67,.33);
    if(uv.x< -935.){
      float collar=step(v,.103)+step(.968,v);
      float band=1.-smoothstep(.004,.01,abs(v-.108));
      if(edge<.14*v*(1.-collar))discard;
      vec3 metal=vec3(.34,.39,.47)*(.52+.56*sin(u*3.14)+.68*exp(-abs(u-.3)*18.));
      c.rgb=mix(c.rgb,metal,.58)*(1.-.48*collar);
      c.rgb+=warm*(band*.75+.78*pow(v,7.)+.35*exp(-abs(v-.958)*190.));
    }else if(uv.x< -925.){
      c.rgb=vec3(.14,.16,.2)+warm*(.24+.64*v);
      c.rgb*=.48+.52*smoothstep(.08,.15,edge);
      c.rgb+=.16*step(.94,v);
    }else{
      float bezel=min(edge,min(v,1.-v)*2.);
      vec2 led=fract(vec2(u*3.,v*8.))-.5;
      vec3 panel=vec3(1.,.76,.44)+vec3(.74,.59,.53)*exp(-6.*dot(led,led));
      c.rgb=mix(vec3(.21,.17,.14),panel,smoothstep(.055,.12,bezel));
    }
  }else if(uv.x>=-990.01 && uv.x< -958.){
    float part=floor((uv.x+1000.1)/10.);
    float u=uv.x+1000.-part*10.,v=uv.y;
    float edge=min(u,1.-u);
    vec3 ember=vec3(1.,.33,.095),lamp=vec3(1.,.87,.59);
    if(part==1.){
      float beam=exp(-.42*abs(mod(v+2.,15.)-3.));
      float flange=1.-smoothstep(.055,.095,edge);
      float seam=step(.945,fract(v*.5));
      c.rgb=vec3(.48,.077,.047)*(.72+.21*cos(u*19.)+.46*flange-.28*seam);
      c.rgb+=ember*(beam*.76+exp(-edge*18.)*.73);
      c.rgb+=lamp*(1.-smoothstep(.008,.035,abs(edge-.085)))*.61;
      if(length(vec2((edge-.13)*2.5,mod(v,.4)-.2))<.043)c.rgb+=.28;
    }else if(part==2.){
      float brace=abs(abs(fract(u*6.)*2.-1.)-v);
      c.rgb=mix(vec3(.18,.027,.044),vec3(.78,.20,.093),1.-smoothstep(.05,.11,brace));
      c.rgb+=ember*(exp(-edge*9.)+.56*step(.39,abs(v-.5)));
      c.rgb+=lamp*exp(-abs(v-.10)*37.);
    }else if(part==3.){
      float bulb=abs(fract(v/3.)-.5);
      c.rgb=vec3(.83,.34,.13)+lamp*(.28+1.7*exp(-bulb*10.));
    }else c.rgb=vec3(.73,.32,.18)+lamp*.26*pow(abs(cos(v*.95)),12.);
  }`;

// Fit the tree pits to the rendered pavement, including its slope and curb height.
// Keep extra strips in the tree mesh so the near-detail and reflection passes agree.
function streetBeds(pack){
  const dir=new DataView(pack.buffer,pack.byteOffset,pack.length),text=new TextDecoder();
  const stop=8+48*dir.getUint32(4,true);
  let entry=8;
  while(entry<stop&&text.decode(pack.subarray(entry,entry+10))!=='/city.bin\0')entry+=48;
  if(entry>=stop)return pack;
  const b=dir.getUint32(entry+40,true),size=dir.getUint32(entry+44,true);
  const view=new DataView(pack.buffer,pack.byteOffset+b,size);
  const u=p=>view.getUint32(p,true),h=p=>view.getUint16(p,true),f=p=>view.getFloat32(p,true);
  if(u(0)!==0x53523144||u(96)<164)return pack;
  const walks=[],trees=[];
  for(let i=0;i<u(4);i++){
    const c=u(96)+60*i;
    for(let j=h(c+52);j<h(c+52)+h(c+54);j++){
      const m=u(100)+8*j,mat=view.getUint8(m);
      if(mat!==5&&mat!==22)continue;
      const start=h(m+4)*65536+h(m+6);
      for(let k=start;k<start+h(m+2);k++){
        const rec=u(104)+k*12,vs=[];
        for(let n=0;n<h(rec+8);n++){
          const p=u(108)+32*(u(rec)+(n>>1))+8*(n&1);
          vs.push([f(c)+view.getInt16(p,true)/16,view.getInt16(p+2,true)/16,f(c+8)+view.getInt16(p+4,true)/16]);
        }
        let a,d;
        for(let n=0;n<h(rec+10);n++){
          const ix=h(u(112)+2*(u(rec+4)+n)),q=vs[ix&4095];
          if(ix&32768)a=d=null;
          if(a&&mat===5){
            const dx=d[0]-a[0],dz=d[2]-a[2],ex=q[0]-a[0],ez=q[2]-a[2],det=dx*ez-dz*ex;
            if(det)walks.push({a,d,q,dx,dz,ex,ez,det});
          }
          // Only the horizontal X arm of each pair of crossed cards.
          if(a&&mat===22&&d[0]-a[0]>2&&q[1]>a[1]+4)
            trees.push({m,c,x:(a[0]+d[0])/2,y:(a[1]+d[1])/2,z:a[2]});
          a=d;d=q;
        }
      }
    }
  }
  const beds=new Map();
  for(const {m,c,x,y,z} of trees){
    const nearby=walks.filter(t=>Math.abs(t.a[0]-x)<32&&Math.abs(t.a[2]-z)<32);
    function surface(X,Z){
      for(const {a,d,q,dx,dz,ex,ez,det} of nearby){
        const s=((X-a[0])*ez-(Z-a[2])*ex)/det,t=((Z-a[2])*dx-(X-a[0])*dz)/det;
        if(s<-.0001||t<-.0001||s+t>1.0001)continue;
        const Y=a[1]+s*(d[1]-a[1])+t*(q[1]-a[1]);
        if(Math.abs(Y-y)<.55)return Y;
      }
    }
    if(surface(x,z)==null)continue;
    for(const radius of [.75,.625,.5]){
      const corners=[[-1,1],[1,1],[-1,-1],[1,-1]].map(([s,t])=>{
        const X=Math.round(16*(x-f(c)+s*radius)),Z=Math.round(16*(z-f(c+8)+t*radius));
        const Y=surface(f(c)+X/16,f(c+8)+Z/16);
        return [X,Math.ceil(16*Y+.15),Z,s,t];
      });
      if(!corners.every(v=>Number.isFinite(v[1])))continue;
      if(!beds.has(m))beds.set(m,[]);
      const list=beds.get(m);
      list.push(...corners);
      for(const [i,j] of [[0,1],[1,3],[3,2],[2,0]]){
        const lip=(k,s,t)=>[corners[k][0],corners[k][1]-2*t,corners[k][2],s,2+t];
        list.push(lip(i,-1,0),lip(j,1,0),lip(i,-1,1),lip(j,1,1));
      }
      break;
    }
  }
  if(!beds.size)return pack;
  // Extend the three sections without changing the original strips or collision data.
  const add=[],points=[],changes=[];
  for(const [m,verts] of beds){
    const start=h(m+4)*65536+h(m+6),count=h(m+2);
    changes.push([m,u(12)+add.length,count+Math.ceil(verts.length/48)]);
    for(let i=0;i<count;i++){
      const p=u(104)+12*(start+i);
      add.push([u(p),u(p+4),h(p+8),h(p+10)]);
    }
    for(let n=0;n<verts.length;n+=48){
      const part=verts.slice(n,n+48);
      add.push([u(16)+points.length/2,u(20)+points.length,part.length,part.length]);
      points.push(...part);
    }
  }
  const delta=((add.length*12+15)&~15)+16*points.length+((2*points.length+15)&~15);
  const out=new Uint8Array(pack.length+delta),v=new DataView(out.buffer);
  const word=(p,n)=>v.setUint32(p,n,true),half=(p,n)=>v.setUint16(p,n,true);
  const V=u(108)+((12*add.length+15)&~15),I=u(112)+V-u(108)+16*points.length;
  out.set(pack.subarray(0,b+u(108)));
  out.set(pack.subarray(b+u(108),b+u(112)),b+V);
  out.set(pack.subarray(b+u(112),b+u(116)),b+I);
  out.set(pack.subarray(b+u(116)),b+u(116)+delta);
  for(let e=8;e<stop;e+=48)if(dir.getUint32(e+40,true)>b)word(e+40,dir.getUint32(e+40,true)+delta);
  word(entry+44,size+delta);
  word(b+12,u(12)+add.length);word(b+16,u(16)+points.length/2);word(b+20,u(20)+points.length);
  word(b+108,V);word(b+112,I);
  for(let i=116;i<=160;i+=4)if(u(i))word(b+i,u(i)+delta);
  for(const [m,start,count] of changes){
    half(b+m+2,count);half(b+m+4,start>>>16);half(b+m+6,start);
  }
  add.forEach(([vert,index,n,k],i)=>{
    const p=b+u(104)+12*(u(12)+i);
    word(p,vert);word(p+4,index);half(p+8,n);half(p+10,k);
  });
  let j=0;
  for(const [vert,index,n] of add){
    if(vert<u(16))continue;
    for(let k=0;k<n;k++){
      const [x,y,z,s,t]=points[j++],p=b+V+32*(vert+(k>>1)),a=p+8*(k&1),q=p+4*(k&1);
      half(a,x);half(a+2,y);half(a+4,z);half(a+6,31<<5);
      word(q+16,0xffffffff);half(q+24,32*(-900+s));half(q+26,32*t);
      half(b+I+2*(index+k),k|(k%4?0:32768));
    }
  }
  return out;
}

const treeBedMaterial=`
  if(uv.x < -890.){
    vec2 p=vec2(uv.x+900.,uv.y);
    vec3 steel=vec3(.21,.24,.26);
    if(p.y>1.5){
      c=vec4(steel*(.75-.52*(p.y-2.)),1.);
    }else{
      vec2 a=abs(p);
      float d=max(a.x,a.y),r=length(p);
      vec2 cell=floor(p*54.);
      float grain=fract(sin(dot(cell,vec2(41.73,87.81)))*4375.7);
      vec3 mulch=mix(vec3(.105,.067,.047),vec3(.32,.195,.113),grain);
      float ao=smoothstep(.09,.55,r)*(1.-.62*smoothstep(.68,.85,d));
      float t=atan(p.y,p.x);
      float root=abs(sin(3.*t+sin(t*5.)+r*2.));
      mulch=mix(mulch,vec3(.25,.16,.12), (1.-smoothstep(.04,.28,root))*(1.-smoothstep(.19,.55,r)));
      c=vec4(mulch*(.38+.62*ao),1.);
      if(d>.8){
        float along=min(a.x,a.y);
        float notch=step(.66,fract(along*14.))*step(.825,d)*step(d,.925)*step(along,.76);
        vec3 frame=steel*(.78+.53*smoothstep(.91,.98,d)-.63*notch);
        frame+=vec3(.18)*exp(-140.*abs(d-.96));
        if(length(a-.89)<.035)frame=vec3(.48,.47,.44);
        c.rgb=frame;
      }
    }
  }`;
