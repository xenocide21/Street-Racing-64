'use strict';
// node pc/check-cabins.cjs path/to/game.pack [path/to/packaged/dist]
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const assert=require('node:assert/strict');
const dir=process.argv[3]||path.join(__dirname,'page');
const game=fs.readFileSync(process.argv[2]||path.join(dir,'game.pack'));
const pack=new Uint8Array(require('node:zlib').gunzipSync(game));
const source=['wheels','coach','suspension','detail'].map(file=>fs.readFileSync(path.join(dir,file+'.js'),'utf8')).join('\n');
const {hdWheels,cabins,bodyDetails,detailMesh,beltRows,doorSteps,rocker,runningGear,chassis,powerLayout,wheelFit}=vm.runInNewContext(
  source+'\n;({hdWheels,cabins,bodyDetails,detailMesh,beltRows,doorSteps,rocker,runningGear,chassis,powerLayout,wheelFit})',{TextDecoder});
const data=hdWheels(pack,true),view=new DataView(data.buffer);
function find(file){
  for(let p=8;p<8+48*view.getUint32(4,true);p+=48){
    if(Buffer.from(data.subarray(p,p+32)).toString().startsWith(file+'\0'))return view.getUint32(p+40,true);
  }
  throw Error('Missing '+file);
}
const base=find('/carbits.bin'),table=base+view.getUint32(find('/cars.bin')+44,true);
function panels(v,k){
  const ptr=table+4*(124*v+k);
  const start=base+view.getUint32(ptr,true),end=base+view.getUint32(ptr+4,true);
  const h=p=>view.getUint16(start+p,true),result=[];
  if(start===end)return result;
  for(let j=0;j<h(0);j++){
    const m=start+8+4*j,mat=data[m],tag=data[m+1]&31;
    for(let n=0;n<data[m+2];n++){
      const b=h(2)+8*(n+data[m+3]),p=start+h(4)+32*h(b),idx=start+2*(h(6)+h(b+2));
      assert(h(b+4)<=72&&h(b+4)%2===0,cabins[v][0]+' part '+k+' vertex count '+h(b+4));
      assert(p+16*h(b+4)<=start+2*h(6)&&idx+2*h(b+6)<=end);
      const strip=[];
      for(let t=0;t<h(b+6);t++){
        const r=view.getUint16(idx+2*t,true),i=r&4095;
        if(r&32768)strip.length=0;
        assert(i<h(b+4));
        const pos=p+32*(i>>1)+8*(i%2);
        strip.push([0,2,4].map(l=>view.getInt16(pos+l,true)/64));
        if(strip.length>=4&&strip.length%2===0)result.push({mat,tag,q:strip.slice(-4)});
      }
    }
  }
  return result;
}
// Exercise all packed variants, including pieces that aren't part of a fit test.
for(let v=0;v<cabins.length;v++)for(let k=0;k<124;k++)panels(v,k);
function checkFootwell(name,mesh,fit,y0){
  let faceVertices=0;
  const wall=new Map();
  for(let p=0;p<mesh.length;p+=7){
    const x=mesh[p],y=mesh[p+1],z=mesh[p+2];
    if(Math.abs(mesh[p+3]-.64)<1e-5&&Math.abs(mesh[p+4]-.69)<1e-5&&Math.abs(mesh[p+5]-.77)<1e-5){
      assert(x>0&&x<fit.card&&y>fit.floor&&y<y0-.19,name+' pedal bounds');
      faceVertices++;
    }
    if(Math.abs(Math.abs(x)-fit.card)<1e-5&&z>0){
      if(!wall.has(z))wall.set(z,new Set());
      if(y<=fit.floor||y>=y0-.12)wall.get(z).add(Math.sign(x)+':'+(y<=fit.floor));
    }
  }
  assert([...wall.values()].some(corners=>corners.size===4),name+' firewall coverage');
  // Each brushed alloy face is an octagon triangulated into six faces.
  assert.equal(faceVertices,3*6*3,name+' pedal faces');
}
let trucks=0,stock=0,wide=0;
// Upper envelope of the packed body. Compare the chassis and suspension
// against the closed surfaces above them, including both triangles per strip.
function checkGear(body,shell,name){
  const {axles,radius,track,trike}=body,layout=powerLayout(body);
  const triangles=[];
  for(const {mat,q} of shell)if(mat===35||mat===36){
    for(const [a,b,c] of [[q[0],q[1],q[2]],[q[1],q[2],q[3]]]){
      const [x,y,z]=a,u=b[0]-x,v=b[2]-z,U=c[0]-x,V=c[2]-z,det=u*V-v*U;
      if(Math.abs(det)<1e-6)continue;
      triangles.push({x,y,z,u,v,U,V,det,h:b[1]-y,H:c[1]-y});
    }
  }
  let worst=0,bad;
  const seen=new Set();
  function check([x,y,z],r=0){
    assert([x,y,z,r].every(Number.isFinite),name);
    if(y+r<.38||Math.abs(x)>track-.09)return;
    const key=[x,y,z,r].join();
    if(seen.has(key))return;
    seen.add(key);
    let cap=-Infinity;
    for(const t of triangles){
      const a=((x-t.x)*t.V-(z-t.z)*t.U)/t.det,b=((z-t.z)*t.u-(x-t.x)*t.v)/t.det;
      if(a>=-1e-5&&b>=-1e-5&&a+b<=1.00001)cap=Math.max(cap,t.y+t.h*a+t.H*b);
    }
    if(cap>.38&&y+r-cap>worst){worst=y+r-cap;bad=[x,y,z,r,cap];}
  }
  const face=p=>p.forEach(v=>check(v));
  chassis(body,{quad:(a,b,c,d)=>face([a,b,c,d]),solid:(a,b)=>{face(a);face(b);},
    box:(x,X,y,Y,z,Z)=>{for(const a of [x,X])for(const b of [z,Z])check([a,Y,b]);}});
  for(const lift of [0,.28,.48])for(const steer of [-.45,0,.45]){
    const wheels=Array.from({length:trike?3:4},(_,j)=>{
      const s=j%2?-1:1,t=j<2?steer:0;
      return {side:s,p:[trike&&j===2?-.10:s*track,radius-lift,axles[j>>1]],axis:[s*Math.cos(t),0,s*Math.sin(t)]};
    });
    let count=0;
    runningGear(body,wheels,(a,b,r)=>{
      check(a,r);check(b,r);count++;
      assert(Math.hypot(...a.map((x,i)=>x-b[i]))>.00001,name+' collapsed link');
    });
    assert(count>0&&count<=1024,name+' gear instance budget');
  }
  assert(worst<=.001,name+' body penetration '+worst+' at '+bad);
  assert(layout.high>layout.bottom&&layout.axis<layout.high,name+' engine height');
  assert(layout.mid?layout.center>layout.axle:layout.rear?layout.center<layout.axle:layout.center>0,name+' engine placement');
}
function checkReturns(list,fit,label,kit){
  const ends=new Set(),closed=new Set();
  const reverse=new Set(list.filter(p=>p.mat===35&&(p.tag===7||p.tag===8)).map(({tag,q:[a,b,c,d]})=>[tag,a,c,b,d].join()));
  const key=(tag,a,b)=>tag+':'+[a.join(),b.join()].sort().join('/');
  for(const {tag,mat,q:[a,b,c,d]} of list){
    if(tag!==7&&tag!==8)continue;
    if(mat===37){
      if(reverse.delete([tag,a,b,c,d].join()))continue;
      for(const [p,r] of [[a,b],[a,c],[b,d],[c,d]])closed.add(key(tag,p,r));
    }else if(mat===35&&a[2]!==b[2]){
      if(Math.min(a[1],b[1])<=fit.floor-.04)ends.add(key(tag,a,b));
      if(kit)for(const [p,r] of [[a,c],[b,d]]){
        const edge=key(tag,p,r);
        if(ends.has(edge))ends.delete(edge);else ends.add(edge);
      }
    }
  }
  assert.equal(reverse.size,0,label+' door backing');
  for(const edge of ends)assert(closed.has(edge),label+' unsealed edge '+edge);
}
function checkSteps(v,name,fit,shell){
  const steps=[];
  doorSteps(fit,v,{box:(x,X,y,Y,z,Z)=>steps.push({side:Math.sign(x),edge:Math.max(Math.abs(x),Math.abs(X)),y,Y,z,Z})});
  const doors=panels(v,93);
  checkReturns(doors,fit,name,false);
  for(const side of [-1,1]){
    const layers=steps.filter(s=>s.side===side);
    assert.equal(layers.length,4,name);
    const base=layers[0];
    for(const layer of layers.slice(1)){
      assert(layer.edge<base.edge&&layer.z>base.z&&layer.Z<base.Z,name+' step trim');
    }
    // Use conservative bounds on each overlapping strip. A triangle cannot
    // be closer to the centre line than its innermost vertex on this side.
    const test=(list,label)=>{
      let hits=0;
      for(const {mat,q} of list){
        if(mat!==35||!q.every(p=>p[0]*side>0))continue;
        for(const {edge,y,Y,z,Z} of layers){
          if(q.every(p=>p[1]<y)||q.every(p=>p[1]>Y)||q.every(p=>p[2]<z)||q.every(p=>p[2]>Z))continue;
          const gap=Math.min(...q.map(p=>p[0]*side))-edge;
          assert(gap>.02,name+' '+side+' '+label+' clearance '+gap);
          hits++;
        }
      }
      return hits;
    };
    assert(test(doors,'open door at rest')&&test(shell.filter(p=>p.tag===6),'stock'),name);
    stock++;
    for(let k=31;k<=35;k++){
      const kit=panels(v,k);
      if(name==='WASP'){assert(!kit.length);continue;}
      assert(kit.length,name+' missing flare '+k);
      if(side===1)checkReturns(kit,fit,name+ k,true);
      test(kit,'wide '+k);
      wide++;
    }
  }
}
for(const [v,[name,z0,y0,w0,z1,y1,w1,z2,y2,w2,z3,y3]] of cabins.entries()){
  const id=100+6*v,body=bodyDetails.get(id),fit=body.fit;
  const {door,nose,tail}=beltRows(body);
  assert(fit.floor<fit.top&&fit.top<y0&&door.length>=3,name);
  assert.equal(door[0],tail.at(-1),name);
  assert.equal(door.at(-1),nose[0],name);
  const shell=panels(v,0),open=[...panels(v,92),...panels(v,93)];
  checkSteps(v,name,fit,shell);
  checkGear(body,shell,name);
  checkFootwell(name,detailMesh(id),fit,y0);
  const paint=list=>list.filter(p=>p.mat===35||p.mat===36).map(p=>p.q);
  assert.deepEqual(paint(shell.filter(p=>p.tag===6)),paint(open),name);
  assert(open.some(p=>p.mat===36),name);
  if(fit.bed){
    trucks++;
    assert(fit.bed[0]<z3,name);
    const rear=shell.filter(p=>p.mat===36&&p.q.every(a=>a[2]<z2&&a[2]>z3));
    assert(rear.some(p=>p.tag===0&&p.q.every(a=>a[1]>y3-.01)),name+' cab glass');
  }
  for(const {q} of panels(v,79)){
    assert(q.every(([,y,z])=>y>Math.min(y1,y2)-.02?z<z1&&z>z2:z>z0||z<z3),name+' stripe');
  }
  for(const roof of [0,57,58,59])assert(detailMesh(id,roof).every(Number.isFinite),name);
  const entries=[...bodyDetails].filter(([,p])=>p.vehicle===v);
  const part=(k,s)=>entries.find(([,p])=>p.part===k&&(s===undefined||p.side===s))[0];
  const closed=detailMesh(part(93,0)),pieces=[part(92),part(93,-1),part(93,1)];
  const ledge=[];
  rocker(fit,v,{quad:(...q)=>ledge.push(...q.slice(0,4))});
  for(const side of [-1,1])for(const rib of fit.contour){
    const row=ledge.filter(([x,y,z])=>x*side>0&&Math.abs(z-rib[0][2])<.026);
    assert(row.some(([x])=>Math.abs(x)>=rib[0][0])&&row.some(([x])=>Math.abs(x)<fit.card),name+' sill');
  }
  const openLength=closed.length+42*ledge.length/4;
  assert.equal(openLength,pieces.reduce((n,k)=>n+detailMesh(k).length,0),name);
  for(const guard of [77,78]){
    const length=pieces.reduce((n,k)=>{
      const mesh=detailMesh(k,0,false,guard);
      assert(mesh.every(Number.isFinite),name);
      return n+mesh.length;
    },0);
    assert.equal(length,openLength+detailMesh(part(guard)).length,name);
  }
  console.log(name,'OK');
}
assert.equal(stock,60);
assert.equal(wide,290);
console.log('Sill checks passed on',stock,'stock sides and',wide,'widebody sides');
assert.equal(trucks,7);
assert.equal(cabins.length,30);

// Test the projected front and back surfaces of every bumper against
// each style's optical face at triangle centroids.
let optics=0;
for(const [v,[name]] of cabins.entries()){
  for(let pod=0;pod<4;pod++){
    const mesh=detailMesh(823+4*v+pod);
    assert(mesh.every(Number.isFinite));
    for(const side of [-1,1]){
      assert(mesh.some((k,j)=>j%7===6&&k===23&&mesh[j-6]*side>0),name+' mirror '+pod);
    }
  }
  for(let kit=0;kit<=(name==='WASP'?0:5);kit++){
    const info=bodyDetails.get(100+6*v);
    if(!info.trike)for(const side of [-1,1])for(const lift of [-.12,.33]){
      for(const [k,z] of info.axles.entries()){
        const p=[side*(info.track+(kit?.075:0)),info.radius-lift,z];
        const axis=[side*(info.radius>.37?1.25:1),0,0];
        wheelFit(info,p,axis,k,kit);
        const lip=bodyDetails.get(100+6*v+kit).lips[k];
        assert(side*(p[0]+.206*axis[0])<lip,name+' tyre '+kit);
      }
    }
    const skin=(kit?[0,kit+5,kit+15,kit+30]:[0]).flatMap(k=>panels(v,k))
      .filter(p=>p.mat===35&&!(kit&&p.tag===11));
    for(let lens=0;lens<10;lens++){
      const mesh=detailMesh(523+10*v+lens),dir=lens<5?1:-1;
      assert(mesh.length&&mesh.every(Number.isFinite));
      let end=0;
      for(let i=0;i<mesh.length-84;i+=7)end=Math.max(end,mesh[i+2]*dir);
      for(let i=0;i<mesh.length;i+=21){
        if(mesh[i+6]<13||[28,29].includes(mesh[i+6])||mesh[i+2]*dir<end-.001||mesh[i+9]*dir<end-.001||mesh[i+16]*dir<end-.001)continue;
        const x=(mesh[i]+mesh[i+7]+mesh[i+14])/3,y=(mesh[i+1]+mesh[i+8]+mesh[i+15])/3;
        for(const {q} of skin){
          for(const [a,b,c] of [[q[0],q[1],q[2]],[q[1],q[2],q[3]]]){
            const u=b[0]-a[0],h=b[1]-a[1],U=c[0]-a[0],H=c[1]-a[1],det=u*H-U*h;
            if(Math.abs(det)<1e-7)continue;
            const s=((x-a[0])*H-(y-a[1])*U)/det,t=(u*(y-a[1])-h*(x-a[0]))/det;
            if(s<0||t<0||s+t>1)continue;
            const z=a[2]+s*(b[2]-a[2])+t*(c[2]-a[2]);
            assert(dir*z<end,name+' kit '+kit+' lens '+lens+' buried '+(dir*z-end));
          }
        }
      }
      optics++;
    }
  }
}
assert.equal(optics,1750);
console.log('Passed',optics,'lamp fits and 120 mirror pairs');

let skirts=0;
for(const [v,[name]] of cabins.entries())for(let k=21;k<=30;k++){
  const mesh=panels(v,k),paint=mesh.filter(p=>p.mat===35).flatMap(p=>p.q);
  if(!paint.length)continue;
  const top=Math.max(...paint.map(p=>p[1]));
  const rim=new Map();
  for(const [x,y,z] of paint)if(y===top&&x>0)rim.set(z,Math.min(x,rim.get(z)??Infinity));
  const caps=mesh.filter(p=>p.mat===37).flatMap(p=>p.q);
  assert(rim.size>=2,name+' skirt '+k);
  for(const [z,x] of rim)for(const side of [-1,1]){
    assert(caps.some(p=>p[0]===side*x&&p[1]===top&&p[2]===z),name+' rim '+k);
    assert(caps.some(p=>p[0]*side<x&&p[0]*side>0&&p[1]<top&&p[2]===z),name+' return '+k);
  }
  skirts++;
}
assert(skirts>0);
console.log('Checked',skirts,'skirt variants on both sides');
