'use strict';
// src/garage.c DRIVE and tools/gen_car.py rear engine layouts.
const frontDrive=new Set(['TENSHI','GRILLO','PARCEL']);
const allDrive=new Set(['ESTATE','TERRANE','TANUKI','ARASHI','RIDGEBACK','YAMA',
  'SIDEWINDER','GIPFEL','TEMPESTA','RAIJIN','SANDSTORM','MASTINO']);
const rearMotor=new Set(['WASP','KOMET','FRECCIA','TEMPESTA','COMET','IMPERATORE']);
const liveRear=new Set(['RANCHER','HAULMASTER','IRONSIDE','KURIER','RIDGEBACK','SANDSTORM']);

// Recover the projected origin and basis of each clipped marker. Keep
// ranges even for incomplete markers so no carrier geometry is rasterized.
function readFrames(v,first,count,frames){
  const end=first+count;
  function code(i){
    const s=v[7*i+4],t=v[7*i+5];
    if(s> -64||t> -238)return -1;
    return Math.round((s+1016)/16)+60*Math.floor((t+1023)/16);
  }
  for(let i=first;i<end;){
    let key=code(i);
    if(key<0){i+=3;continue;}
    const start=i,id=Math.floor(key/3),scale=id<10?.125:1;
    const planes=[];
    let last=-1;
    while(i<end&&Math.floor(key/3)===id&&key%3>last){
      const plane=last=key%3;
      const S=-1016+(key%60)*16,T=-1016+Math.floor(key/60)*16;
      let area=0,basis;
      do {
        const a=i*7,b=a+7,c=a+14;
        const x=v[a+4]-S,z=v[a+5]-T;
        const u=v[b+4]-v[a+4],w=v[b+5]-v[a+5];
        const U=v[c+4]-v[a+4],W=v[c+5]-v[a+5],det=u*W-w*U;
        if(Math.abs(det)>area){
          basis={slope:(plane-1)*.5,x:[],z:[],origin:[]};
          for(let j=0;j<4;j++){
            const d=v[b+j]-v[a+j],D=v[c+j]-v[a+j];
            const X=(d*W-D*w)/det,Z=(D*u-d*U)/det;
            basis.x.push(X/scale);basis.z.push(Z/scale);
            basis.origin.push(v[a+j]-x*X-z*Z);
          }
          area=Math.abs(det);
        }
        i+=3;
      }while(i<end&&code(i)===key);
      if(area>.0001)planes.push({...basis,area});
      key=i<end?code(i):-1;
    }
    const marker={id,end:i,key:start*7};
    frames.set(start,marker);
    if(planes.length<2)continue;
    const [p,q]=planes.sort((a,b)=>b.area-a.area);
    const m=marker.m=[];
    for(let j=0;j<4;j++){
      const y=(p.x[j]-q.x[j])/(p.slope-q.slope);
      m[j]=p.x[j]-p.slope*y;m[4+j]=y;m[8+j]=p.z[j];
      m[12+j]=p.origin[j]-(id<10?0:.625)*y;
    }
    // Near-plane clamping in gfx.c breaks affine interpolation of Z.
    // Recover the projection from two unclamped samples of the same draw.
    let lo=-1,hi=-1,clamped=false;
    for(let k=7*start;k<7*i;k+=7){
      if(v[k+2]<=-v[k+3]+1e-5){clamped=true;continue;}
      if(lo<0||v[k+3]<v[lo+3])lo=k;
      if(hi<0||v[k+3]>v[hi+3])hi=k;
    }
    if(clamped&&lo>=0&&v[hi+3]-v[lo+3]>.01){
      const a=(v[hi+2]-v[lo+2])/(v[hi+3]-v[lo+3]);
      for(let j=2;j<16;j+=4)m[j]=a*m[j+1];
      m[14]+=v[lo+2]-a*v[lo+3];
    }
    // Z includes a per-material depth bias, so use X, Y, W for identity.
    marker.frame=[m[12],m[13],m[15],m[4],m[5],m[7]].map(x=>Math.round(x*32)).join();
  }
}
const gearCross=([a,b,c],[x,y,z])=>[b*z-c*y,c*x-a*z,a*y-b*x];
const gearDot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
const gearMix=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);

// Clip X,Y,W are affine in model coordinates, unlike the depth-biased Z.
// Invert that basis to express each spinning wheel in chassis metres.
function collectRunningGear({id,m,key,frame},rigs,hubs){
  if(!m||id>=943)return;
  const info=bodyDetails.get(id);
  if(id>=10&&(id>=280||info?.part!==0))return;
  const col=k=>[m[k],m[k+1],m[k+3]];
  const x=col(0),y=col(4),z=col(8),o=col(12),r=gearCross(y,z),det=gearDot(x,r);
  if(Math.abs(det)<1e-9)return;
  if(id<10)hubs.push({x,o,det,key,round:id!==9});
  else rigs.push({info,m,o,det,key,frame,rows:[r,gearCross(z,x),gearCross(x,y)],wheels:[]});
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
      if(hub.round&&!rig.info.trike){
        const fit=wheelFit(rig.info,match.p,match.axis,slot>>1,options.get(rig.frame)?.wide);
        options.set('tyre'+hub.key,fit);
      }
      if(!rig.wheels[slot]||rig.wheels[slot].score>best)rig.wheels[slot]=match;
    }
  }
  for(const rig of rigs)if(rig.wheels.length)options.set(rig.key,rig.wheels);
}

// The root of each wheel is at the inside bead. At full compression
// tuck the outside shoulder under the lip, moving the knuckle with it.
function wheelFit(info,p,axis,k,kit){
  const {radius:r,track,axles}=info;
  const wide=Math.abs(p[0])>track+.04;
  const body=wide?bodyDetails.get(100+6*info.vehicle+(kit||1))||info:info;
  const lips=body.lips??=axles.map(z=>{
    const rib=body.points.filter(([x,y,Z,m])=>m===35&&x>.45&&Math.abs(Z-z)<.055&&Math.abs(y-2*r-.06)<.09);
    return rib.length?Math.max(...rib.map(a=>a[0])):track+(wide?.30:.226);
  });
  const compression=Math.max(0,Math.min(1,(p[1]-r-.012)/.10));
  const room=lips[k]-Math.abs(p[0])-.019;
  // Keep tyre width constant as steering changes the axis direction.
  const size=Math.min(1,Math.max(.68,room/(.206*Math.hypot(...axis))));
  const inset=Math.max(0,.206*size*Math.abs(axis[0])-room+.054*compression);
  const shift=Math.min(.083,inset/Math.abs(axis[0]));
  for(let i=0;i<3;i++){p[i]-=axis[i]*shift;axis[i]*=size;}
  return {shift,size};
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

function runningGear(info,wheels,tube){
  const {vehicle,axles,radius:r,track,trike}=info;
  const layout=powerLayout(info);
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
        if(s<0){
          tube(offset(base,0,.056,0),offset(tip,0,.056,0),.022,rubber);
          tube([0,layout.axis,layout.center],base,.076,metal);
          tube(base,offset(base,.17,0,0),.089,iron);
        }
      }
      continue;
    }
    const center=solid&&pair[0]&&pair[1]?gearMix(pair[0].p,pair[1].p,.5):[0,layout.axis,z];
    diffs.push(center);
    const cross=layout.axis-.046;
    tube([-track*.55,cross,z],[track*.55,cross,z],.048,iron);
    if(!k)tube([-.24,r-.025,z-.128],[.24,r-.025,z-.128],.033,iron);
    if(driven){
      const A=offset(center,-.165,0,0),B=offset(center,.165,0,0);
      tube(A,B,.099,iron);band(A,B,.19,.81,.132,metal);
      for(let i=0;i<5;i++)band(A,B,.24+i*.11,.26+i*.11,.14,iron);
    }
    // Ribbed bellhousing, gear case and output neck at the powered end.
    if(mid===!!k){
      const axis=front?[.31,0,0]:[0,0,k?(layout.mid?-.375:layout.center-z):-.39];
      const crank=[front?-.15:0,layout.axis,layout.center];
      if(Math.hypot(...crank.map((x,i)=>x-center[i]))>.01)tube(center,crank,.086,iron);
      if(layout.mid&&info.bay)tube(center,[0,layout.axis,(info.bay.start+info.bay.end)/2],.081,metal);
      const at=t=>offset(center,...axis.map(v=>v*t));
      for(const [a,b,size] of [[-.22,.05,.147],[.05,.25,.132],[.25,.74,.103],[.74,1,.072]]){
        tube(at(a),at(b),size,metal);
        tube(at(a),at(a+.045),size+.008,iron);
      }
      for(let j=0;j<4;j++)tube(at(.31+.10*j),at(.34+.10*j),.112,iron);
      for(const s of [-1,1]){
        const lug=t=>front?offset(at(t),0,0,s*.092):offset(at(t),s*.092,0,0);
        tube(lug(.2),lug(.76),.017,bright);
      }
    }
    for(const w of pair){
      if(!w)continue;
      const {p,axis,side:s}=w;
      const outer=t=>p.map((x,i)=>x+t*axis[i]);
      const hub=outer(-.065),lo=offset(hub,0,-.097,0),hi=offset(hub,-s*.016,.104,0);
      tube(outer(-.10),outer(.055),.072,iron);
      tube(lo,hi,.036,metal);
      pivot(lo);pivot(hi);
      // Steering arm and carrier turn with the measured wheel axis.
      const fore=[-s*axis[2],0,s*axis[0]];
      const arm=(d,h)=>hub.map((x,i)=>x+fore[i]*d+(i===1?h:0));
      for(const d of [-1,1]){
        const cheek=arm(d*.055,.004);
        tube(lo,cheek,.023,metal);tube(cheek,hi,.021,metal);
        tube(cheek,outer(.008),.022,iron);
      }
      band(outer(-.114),outer(.041),.28,.51,.087,metal);
      const rail=[s*track*.38,cross,z];
      const tower=trike?[s*.315,.338,z]:[s*track*.69,Math.min(r+.245,cabins[vehicle][2]-.091),z+.054];
      tube(rail,tower,.044,iron);
      tube(offset(tower,0,-.014,0),offset(tower,0,.025,0),.085,iron);
      const strutFront=!k&&(front||name==='TANUKI'||name==='ARASHI');
      if(solid){
        tube(center,hub,.061,iron);
        for(const [dy,dz] of [[-.065,.66],[.067,.48]]){
          const mount=[s*track*.63,r+dy,z+dz];
          tube(rail,mount,.037,iron);
          tube(offset(hub,0,dy,0),mount,.027,metal);pivot(mount);
        }
      }else{
        for(const upper of strutFront?[false]:[false,true]){
          const ball=upper?hi:lo;
          for(const d of [-1,1]){
            const mount=[s*track*(upper?.48:.38),r+(upper?.086:-.103),z+d*(upper?.15:.215)];
            tube(mount,upper?gearMix(rail,tower,.51):rail,.034,iron);
            tube(ball,mount,upper?.020:.026,metal);
            tube(offset(mount,0,0,-.035),offset(mount,0,0,.035),.04,rubber);
            tube(offset(mount,0,0,-.041),offset(mount,0,0,.041),.016,bright);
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
        const end=arm(-.112,-.025),rack=[s*.19,r-.025,z-.128];
        tube(hub,end,.021,iron);tube(end,rack,.014,bright);
        for(let j=0;j<5;j++)band(rack,end,j*.035,j*.035+.022,.032-j*.002,rubber);
        tube(rail,rack,.023,iron);
        pivot(end);
      }
      const foot=strutFront?hi:offset(lo,-s*.069,.025,.062);
      if(!strutFront)tube(lo,foot,.029,iron);
      strut(foot,tower);
    }
  }
  if(!front&&!trike&&(!mid||all)){
    const [a,b]=diffs;
    if(!all)tube(offset(a,0,0,-.37),gearMix(a,b,.24),.062,iron);
    tube(a,b,.038,metal);
    for(const [p,q] of [[a,b],[b,a]]){
      band(p,q,.055,.13,.065,iron);
      band(p,q,.093,.108,.071,bright);
    }
  }
}

// Match the stock VOICE table in src/garage.c. Diesel uses a straight six.
const engines={
  boxer:['ARASHI','TANUKI','YAMA'], rotary:['RONIN'], twin:['WASP'],
  V6:['ESTATE','N60','KURIER','KOMET','RAIJIN','RANCHER','TERRANE','SIDEWINDER'],
  V8:['OUTLAW','VIGILANTE','RIDGEBACK','COPPERHEAD','SANDSTORM','COMET','GIPFEL'],
  V10:['TEMPESTA'],V12:['MASTINO','IMPERATORE'],diesel:['HAULMASTER','IRONSIDE']
};
function powerLayout({vehicle,axles,radius,fit,bay}){
  const [name,,y0,,,,,z2,,,,y3]=cabins[vehicle];
  const type=Object.keys(engines).find(k=>engines[k].includes(name))||'inline';
  const rear=rearMotor.has(name),mid=rear&&name!=='KOMET',fwd=frontDrive.has(name);
  const axle=axles[+rear],floor=fit.floor;
  // The mid-engine cars have an aft service hatch behind the rear pane.
  // Fit the block ahead of the axle and the gearbox under that hatch.
  let start=bay?.start,end=bay?.end,high=bay?.high;
  if(name==='WASP'){
    start=axle+.36;end=axle+.78;high=y0-.12;
  }else if(mid){
    start=axle-.055;
    end=Math.min(z2-.155,fit.rear-.065);
    high=Math.min(y3-.075,bay?.high||y0-.08);
  }else if(!bay){
    start=axle-.23;end=axle+.26;high=floor-.045;
  }
  const axis=Math.min(radius-.042,floor+.045,high-.085),bottom=Math.max(.063,axis-.135);
  const transverse=fwd||name==='KOMET'||name==='KURIER'||name==='FRECCIA';
  const size=type==='rotary'?.38:type==='V12'||type==='diesel'?.78:type==='V10'?.71:.59;
  const length=Math.min(size,(end-start)*.81);
  const center=mid?start+length*.5+.025:(start+end)*.5;
  return {type,rear,mid,fwd,transverse,center,axis,axle,bottom,high:high-.018,
    half:transverse?.31:length*.5,span:transverse?Math.min(.285,(end-start)*.39):.31};
}

function chassis(info,tools){
  const {box,quad,solid,steel,black,chrome}=tools;
  const {track,axles:[front,rear],fit:{floor},pan,bay,vehicle,radius}=info;
  const layout=powerLayout(info),{axis,center,high,bottom,mid,type}=layout;
  const iron=[.205,.226,.27],coat=[.103,.116,.152],rail=track*.38;
  // Return the outer strips of the stock pan to the chassis, leaving
  // space for the running gear down the centre and around each axle.
  for(const side of [-1,1]){
    for(const [a,b] of pan){
      const inner=([x,y,z])=>{
        const d=Math.min(Math.abs(z-front),Math.abs(z-rear));
        // Recess the well behind the tyre instead of crossing its tread.
        const gap=info.trike ? .11 : d<radius+.18 ? Math.max(.46,x-.024) : .115;
        return [side*Math.min(x,gap),y,z];
      };
      const edge=([x,y,z])=>[side*x,y,z];
      quad(edge(a),edge(b),inner(b),inner(a),black);
    }
    const x=side*rail,lo=Math.max(.066,Math.min(axis-.048,floor-.088));
    box(x-.04,x+.04,lo,lo+.081,Math.min(rear-.19,center-.08),Math.max(front+.19,center+.08),coat);
    box(x-.044,x+.044,lo-.006,lo+.007,rear-.19,front+.19,iron);
    for(const z of [rear,front]){
      box(x-.044,x+.044,lo,Math.max(lo+.07,axis-.025),z-.068,z+.068,iron);
      for(const d of [-1,1])box(x-.053,x+.053,lo-.01,lo+.086,z+d*.153-.012,z+d*.153+.012,steel);
    }
    for(const t of [.29,.66]){
      const z=rear+(front-rear)*t;
      box(x,side*.095,lo+.014,lo+.063,z-.036,z+.036,iron);
    }
  }
  // Inboard splash shields sit above the open underside. The running
  // gear stays exposed from below without a sightline through the body.
  const [,nose,,,,,,,,,tail]=cabins[vehicle];
  if(!info.trike)for(const z of [front,rear]){
    const lip=z===front?nose:tail;
    const far=z+(z===front?1:-1)*(radius+.17);
    const cover=Math.min(radius+.13,bay?.low??floor+.12);
    if(z===front?far>lip:far<lip)box(-.463,.463,cover-.018,cover,lip,far,black);
  }
  const block=layout.fwd?-.075:0;
  const h=high-bottom,half=layout.half,span=layout.span;
  // Normalized crank coordinates. Rotate the entire assembly for a
  // transverse installation, including the head and manifold runners.
  const P=(x,y,z)=>layout.transverse?[block+half*z,bottom+h*y,center+span*x]:
    [block+span*x,bottom+h*y,center+half*z];
  const casting=(x,X,y,Y,z,Z,c,slope=0,k=0)=>{
    const face=v=>[[x,z],[X,z],[X,Z],[x,Z]].map(([u,t])=>P(u+slope*(v-y),v,t));
    solid(face(Y),face(y),c,k);
  };
  const drum=(x,y,z,Z,r,c)=>{
    const ring=t=>Array.from({length:16},(_,i)=>P(x+r*Math.cos(i*Math.PI/8),
      y+r*span/h*Math.sin(i*Math.PI/8),t));
    solid(ring(Z),ring(z),c);
  };
  casting(-.43,.43,0,.13,-.85,.85,iron);
  casting(-.5,.5,.12,.17,-.92,.92,steel);
  casting(-.43,.43,.17,.55,-.96,.96,iron);
  for(let i=-4;i<=4;i++)casting(-.38,.38,-.009,0,i*.17,i*.17+.034,steel);
  // Cast runners over the valley with bright collars on each port.
  function runner(s,t){
    const ring=a=>Array.from({length:8},(_,i)=>{
      const angle=i*Math.PI/4,d=.052*Math.cos(angle);
      return P(s*(.075+(.266+d)*Math.sin(a)),.749+(.211+d*span/h)*Math.cos(a),
        t+.016*Math.sin(angle)/half);
    });
    let left=ring(0);
    for(let j=1;j<=6;j++){
      const right=ring(j*Math.PI/12);
      for(let i=0;i<8;i++)quad(left[i],right[i],right[(i+1)%8],left[(i+1)%8],j===2?chrome:steel);
      left=right;
    }
  }
  const red=[.62,.068,.041],brass=[.76,.46,.14];
  if(type==='rotary'){
    for(let j=-2;j<=2;j++){
      drum(0,.54,j*.32-.16,j*.32+.16,.42,steel);
      drum(0,.54,j*.32-.16,j*.32-.11,.45,iron);
    }
    casting(-.26,.26,.7,.86,-.72,.72,red);
  }else{
    const flat=type==='boxer',single=type==='inline'||type==='diesel';
    const count=flat?2:single?(type==='diesel'?6:4):type==='twin'?1:Number(type.slice(1))/2;
    for(const s of single?[0]:[-1,1]){
      const x=s*(flat?.73:.47),y=flat?.55:.81;
      const color=flat?[.083,.25,.54]:single?coat:red;
      casting(x-.235-s*.29,x+.235-s*.29,.32,y,-.96,.96,steel,s*.29/(y-.32));
      casting(x-.25,x+.25,y,y+.039,-.99,.99,iron);
      casting(x-.222,x+.222,y+.039,y+.108,-.975,.975,color);
      for(const u of [-.16,.16])casting(x+u-.012,x+u+.012,y+.108,y+.119,-.91,.91,chrome);
      for(let i=0;i<count;i++){
        const t=1.78*((i+.5)/count-.5);
        casting(x-.065,x+.065,y+.108,y+.131,t-.045,t+.045,black);
        casting(x-.026,x+.026,y+.131,y+.14,t-.022,t+.022,chrome);
        const k=s||1;
        if(!single&&!flat)runner(s,t);
        else casting(k*.08,k*.23,.59,.83,t-.068,t+.068,steel,k*.45);
        casting(k*.57,k*.68,.28,.63,t-.054,t+.054,brass,k*.52);
      }
      drum((s||1)*.64,.31,-.96,.96,.08,iron);
    }
    if(!single){
      casting(-.14,.14,.68,.977,-.95,.95,coat,0,6);
      for(const s of [-1,1])casting(s*.079,s*.091,.977,.987,-.86,.86,steel);
    }
    else casting(-.59,-.33,.56,.81,-.87,.87,steel);
    drum(0,.37,.96,1.075,.205,black);
    drum(0,.37,1.075,1.1,.132,steel);
    drum(0,.37,1.1,1.12,.05,chrome);
  }
  // Rubber engine mounts on both longitudinal frame members.
  for(const s of [-1,1]){
    box(s*.084,s*rail,axis-.045,axis-.007,center-.05,center+.05,iron);
    box(s*rail-.043,s*rail+.043,axis-.068,axis-.031,center-.044,center+.044,black);
  }
  if(!bay)return;
  const {start,end,low}=bay;
  if(mid){
    // Transaxle access and twin oil coolers.
    const y=low+.045,z=(start+end)/2;
    box(-.16,.16,axis-.066,y+.094,start+.02,end-.02,iron);
    for(let i=-4;i<=4;i++)box(-.162,.162,y+.094,y+.108,z+i*.018,z+i*.018+.007,steel);
    for(const s of [-1,1]){
      box(s*.215,s*.401,y,y+.13,start+.025,end-.025,black);
      for(let i=0;i<9;i++)box(s*.22,s*.396,y+.13,y+.141,start+.03+i*(end-start-.07)/9,start+.037+i*(end-start-.07)/9,steel);
    }
  }else if(end-start>.55){
    box(-.383,.383,low+.012,high-.047,end-.056,end-.016,coat);
    for(let i=-18;i<=18;i++)box(i*.02,i*.02+.006,low+.023,high-.06,end-.065,end-.056,steel);
    box(-.441,-.327,low,high-.103,start+.025,start+.22,black);
    box(-.44,-.328,high-.103,high-.095,start+.025,start+.22,iron);
    box(-.423,-.391,high-.095,high-.072,start+.048,start+.079,red);
  }
}
