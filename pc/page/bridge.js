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
    if(f(c+32)<334)continue;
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
  if(uv.x>=-990.01 && uv.x< -958.){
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
