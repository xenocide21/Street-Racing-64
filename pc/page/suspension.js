'use strict';
// src/garage.c DRIVE and tools/gen_car.py rear engine layouts.
const frontDrive=new Set(['TENSHI','GRILLO','PARCEL']);
const allDrive=new Set(['ESTATE','TERRANE','TANUKI','ARASHI','RIDGEBACK','YAMA',
  'SIDEWINDER','GIPFEL','TEMPESTA','RAIJIN','SANDSTORM','MASTINO']);
const rearMotor=new Set(['WASP','KOMET','FRECCIA','TEMPESTA','COMET','IMPERATORE']);
const liveRear=new Set(['RANCHER','HAULMASTER','IRONSIDE','KURIER','RIDGEBACK','SANDSTORM']);

function detailFrame(matrix,id,axes,v){
  const scale=64/(id<10?18:48);
  for(let k=0;k<4;k++){
    const a=v[axes[0]+k],b=v[axes[1]+k],c=v[axes[2]+k],o=(a+b)*.5;
    matrix[12+k]=o;
    matrix[k]=(v[axes[3]+k]-o)*scale;
    matrix[4+k]=(c-a)*scale*.5;
    matrix[8+k]=(b-c)*scale*.5;
  }
  return matrix;
}
const gearCross=([a,b,c],[x,y,z])=>[b*z-c*y,c*x-a*z,a*y-b*x];
const gearDot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const gearMix=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);

// Clip X,Y,W are affine in model coordinates, unlike the depth-biased Z.
// Invert that basis to express each spinning wheel in chassis metres.
function collectRunningGear(v,first,count,rigs,hubs){
  for(let i=7*first,end=i+7*count;i+41<end;i+=21){
    const id=v[i+4]+960;
    if(id<0||id>279||v[i+5]!==0||v[i+25]!==v[i+4]||v[i+26]!==4)continue;
    const info=bodyDetails.get(id);
    if(id>=10 && info?.part!==0)continue;
    const axes=[];
    for(let j=i;j<i+42;j+=7)axes[v[j+5]%4]=j;
    if(axes.length!==4||axes.includes(undefined))continue;
    const m=detailFrame([],id,axes,v),col=k=>[m[k],m[k+1],m[k+3]];
    const x=col(0),y=col(4),z=col(8),o=col(12),r=gearCross(y,z),det=gearDot(x,r);
    if(Math.abs(det)<1e-9)continue;
    if(id<10)hubs.push({x,o,det});
    else rigs.push({info,o,det,key:axes[0],rows:[r,gearCross(z,x),gearCross(x,y)],wheels:[]});
    i+=21;
  }
}

function matchHubs(rigs,hubs,options){
  for(const hub of hubs){
    let best=.19,match;
    for(const rig of rigs){
      if(hub.det*rig.det<=0)continue; // mirrored pass has opposite handedness
      const {axles,track,radius,trike}=rig.info;
      const delta=hub.o.map((x,i)=>x-rig.o[i]);
      const p=rig.rows.map(row=>gearDot(row,delta)/rig.det);
      const rear=p[2]<0?1:0,single=rear&&trike,side=single||p[0]>0?1:-1;
      const dz=p[2]-axles[rear],dy=p[1]-radius;
      if(Math.abs(dz)>.37||dy<-.95||dy>.58)continue;
      const axis=rig.rows.map(row=>gearDot(row,hub.x)/rig.det);
      if(axis[0]*side<.4)continue;
      const dx=single?p[0]+.1*axis[0]:Math.abs(p[0])-track;
      const score=dx*dx+dz*dz+.09*dy*dy;
      if(score<best){
        best=score;
        match={rig,slot:2*rear+(side<0?1:0),p,axis,side,score};
      }
    }
    if(match){
      const {rig,slot}=match;
      if(!rig.wheels[slot]||rig.wheels[slot].score>best)rig.wheels[slot]=match;
    }
  }
  for(const rig of rigs)if(rig.wheels.length)options.set(rig.key,rig.wheels);
}

// One capped cylinder, instanced for every length of tube, coil and collar.
function gearRenderer(gl){
  const object=gl.createVertexArray(),stream=gl.createBuffer(),vertices=[];
  gl.bindVertexArray(object);
  const n=12;
  for(let j=0;j<n;j++){
    const pt=(i,h)=>[Math.cos(i*2*Math.PI/n),Math.sin(i*2*Math.PI/n),h];
    const a=pt(j,0),b=pt(j+1,0),c=pt(j+1,1),d=pt(j,1);
    vertices.push(...a,...b,...c,...a,...c,...d,0,0,0,...a,...b,0,0,1,...c,...d);
  }
  gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
  gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(vertices),gl.STATIC_DRAW);
  gl.enableVertexAttribArray(0);gl.vertexAttribPointer(0,3,gl.FLOAT,false,12,0);
  gl.bindBuffer(gl.ARRAY_BUFFER,stream);
  for(const [loc,size,offset] of [[2,3,0],[3,4,12],[4,3,28]]){
    gl.enableVertexAttribArray(loc);gl.vertexAttribPointer(loc,size,gl.FLOAT,false,40,offset);
    gl.vertexAttribDivisor(loc,1);
  }
  const data=new Float32Array(10240);
  let used;
  function tube(a,b,r,color){
    data.set(color,used);data.set(a,used+3);data[used+6]=r;data.set(b,used+7);used+=10;
  }
  return (info,wheels)=>{
    used=0;
    runningGear(info,wheels,tube);
    gl.bindVertexArray(object);gl.vertexAttrib1f(1,9);
    gl.bindBuffer(gl.ARRAY_BUFFER,stream);
    gl.bufferData(gl.ARRAY_BUFFER,data.subarray(0,used),gl.STREAM_DRAW);
    gl.drawArraysInstanced(gl.TRIANGLES,0,vertices.length/3,used/10);
  };
}

function runningGear({vehicle,axles,radius:r,track,trike},wheels,tube){
  const name=cabins[vehicle][0],front=frontDrive.has(name),all=allDrive.has(name);
  const live=liveRear.has(name),mid=rearMotor.has(name);
  const rubber=[.065,.067,.09],iron=[.195,.205,.255],metal=[.45,.49,.59];
  const bright=[.79,.84,.94],gold=[.94,.49,.085],red=[.79,.085,.045];
  const offset=(p,x,y,z)=>[p[0]+x,p[1]+y,p[2]+z];
  const band=(a,b,t,T,size,c)=>tube(gearMix(a,b,t),gearMix(a,b,T),size,c);
  function pivot(p){
    tube(offset(p,0,0,-.041),offset(p,0,0,.041),.043,iron);
    tube(offset(p,0,0,-.045),offset(p,0,0,.045),.022,bright);
  }
  function strut(a,b){
    // The polished rod slides into the barrel. The spring follows the
    // line of the damper even when only one corner of the car rises.
    const dir=b.map((v,i)=>v-a[i]),len=Math.hypot(...dir);
    if(len<.01)return;
    const unit=dir.map(x=>x/len),perp=gearCross(unit,[0,0,1]);
    const u=perp.map(x=>x/Math.max(.001,Math.hypot(...perp))),v=gearCross(unit,u);
    const end=Math.min(.74,.245/len);
    tube(a,b,.021,bright);
    band(a,b,0,end,.039,iron);
    band(a,b,.08,end*.88,.041,gold);
    band(a,b,end*.89,end,.046,metal);
    band(a,b,.89,1,.047,rubber);
    band(a,b,.94,1,.076,metal);
    const start=end*.52;
    band(a,b,start-.044,start,.072,gold);
    band(a,b,.86,.89,.071,gold);
    let prev;
    for(let i=0;i<=108;i++){
      const t=i/108,angle=t*12*Math.PI;
      const p=gearMix(a,b,start+(.86-start)*t);
      for(let j=0;j<3;j++)p[j]+=.056*(Math.cos(angle)*u[j]+Math.sin(angle)*v[j]);
      if(i)tube(prev,p,.0095,red);
      prev=p;
    }
    pivot(a);
  }
  const diffs=[];
  for(let k=0;k<2;k++){
    const z=axles[k],driven=all||(k?!front:front),solid=k&&live;
    const pair=wheels.slice(2*k,2*k+2);
    if(trike&&k){
      if(!pair[0])continue;
      const {p,axis}=pair[0];
      for(const s of [-1,1]){
        const tip=p.map((x,i)=>x+axis[i]*(s<0?-.055:.255));
        const base=[s*.19,r-.065,z+.50];
        tube(base,tip,.038,metal);pivot(tip);
        tube(tip,p.map((x,i)=>x+.1*axis[i]),.038,iron);
        strut(gearMix(tip,base,.27),[s*.18,r+.26,z+.26]);
        if(s<0)tube(offset(base,0,.056,0),offset(tip,0,.056,0),.022,rubber);
      }
      continue;
    }
    const center=solid&&pair[0]&&pair[1]?gearMix(pair[0].p,pair[1].p,.5):[0,r-.042,z];
    diffs.push(center);
    tube([-track*.55,r-.088,z],[track*.55,r-.088,z],.054,iron);
    if(!k)tube([-.24,r-.025,z-.128],[.24,r-.025,z-.128],.033,iron);
    if(driven){
      const A=offset(center,-.165,0,0),B=offset(center,.165,0,0);
      tube(A,B,.099,iron);band(A,B,.19,.81,.132,metal);
      for(let i=0;i<5;i++)band(A,B,.24+i*.11,.26+i*.11,.14,iron);
      if(mid===!!k)tube(center,offset(center,0,.05,k?.33:-.33),.145,iron);
    }
    for(const w of pair){
      if(!w)continue;
      const {p,axis,side:s}=w;
      const outer=t=>p.map((x,i)=>x+t*axis[i]);
      const hub=outer(-.065),lo=offset(hub,0,-.097,0),hi=offset(hub,-s*.016,.104,0);
      tube(outer(-.10),outer(.055),.072,iron);
      tube(lo,hi,.036,metal);
      pivot(lo);pivot(hi);
      const rail=[s*track*.38,r-.088,z];
      const tower=[s*track*.69,r+.245,z+.054];
      tube(rail,tower,.044,iron);
      tube(offset(tower,0,-.014,0),offset(tower,0,.025,0),.085,iron);
      if(solid){
        tube(center,hub,.061,iron);
        for(const [dy,dz] of [[-.065,.66],[.067,.48]]){
          const mount=[s*track*.63,r+dy,z+dz];
          tube(rail,mount,.037,iron);
          tube(offset(hub,0,dy,0),mount,.027,metal);pivot(mount);
        }
      }else{
        for(const upper of [false,true]){
          const ball=upper?hi:lo;
          for(const d of [-1,1]){
            const mount=[s*track*(upper?.48:.38),r+(upper?.086:-.103),z+d*(upper?.15:.215)];
            tube(mount,upper?gearMix(rail,tower,.51):rail,.034,iron);
            tube(ball,mount,upper?.020:.026,metal);
            band(ball,mount,.04,.21,upper?.026:.032,iron);
            pivot(mount);
          }
        }
        if(driven){
          const output=offset(center,s*.135,0,0);
          tube(output,hub,.024,bright);
          for(const [a,b] of [[output,hub],[hub,output]]){
            band(a,b,0,.24,.047,rubber);
            for(let j=0;j<4;j++)band(a,b,.045+j*.047,.071+j*.047,.064-.004*j,iron);
            band(a,b,.236,.262,.039,metal);
          }
        }
      }
      if(!k){
        const end=offset(hub,-s*.025,0,-.106);
        tube(hub,end,.021,iron);tube(end,[s*.19,r-.025,z-.128],.014,bright);
        pivot(end);
      }
      const foot=offset(lo,-s*.069,.025,.062);
      tube(lo,foot,.029,iron);
      strut(foot,tower);
    }
  }
  if(!front&&!trike&&(!mid||all)){
    const [a,b]=diffs;
    if(!all)tube(a,gearMix(a,b,.24),.115,iron);
    tube(a,b,.038,metal);
    for(const [p,q] of [[a,b],[b,a]]){
      band(p,q,.055,.13,.065,iron);
      band(p,q,.093,.108,.071,bright);
    }
  }
}
