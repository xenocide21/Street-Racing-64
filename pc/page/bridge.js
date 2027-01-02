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
