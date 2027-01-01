'use strict';
// node pc/check-cabins.cjs path/to/game.pack [path/to/packaged/dist]
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const assert=require('node:assert/strict');
const dir=process.argv[3]||path.join(__dirname,'page');
const game=fs.readFileSync(process.argv[2]||path.join(dir,'game.pack'));
const pack=new Uint8Array(require('node:zlib').gunzipSync(game));
const source=['wheels','coach','detail'].map(file=>fs.readFileSync(path.join(dir,file+'.js'),'utf8')).join('\n');
const {hdWheels,cabins,bodyDetails,detailMesh,beltRows,doorSteps}=vm.runInNewContext(
  source+'\n;({hdWheels,cabins,bodyDetails,detailMesh,beltRows,doorSteps})',{TextDecoder});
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
function checkReturns(list,fit,label,kit){
  const ends=new Set(),closed=new Set();
  const key=(tag,a,b)=>tag+':'+[a.join(),b.join()].sort().join('/');
  for(const {tag,mat,q:[a,b,c,d]} of list){
    if(tag!==7&&tag!==8)continue;
    if(mat===37){
      for(const [p,r] of [[a,b],[a,c],[b,d],[c,d]])closed.add(key(tag,p,r));
    }else if(mat===35&&a[2]!==b[2]){
      if(Math.min(a[1],b[1])<=fit.floor-.04)ends.add(key(tag,a,b));
      if(kit)for(const [p,r] of [[a,c],[b,d]]){
        const edge=key(tag,p,r);
        if(ends.has(edge))ends.delete(edge);else ends.add(edge);
      }
    }
  }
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
  assert.equal(closed.length,pieces.reduce((n,k)=>n+detailMesh(k).length,0),name);
  for(const guard of [77,78]){
    const length=pieces.reduce((n,k)=>{
      const mesh=detailMesh(k,0,false,guard);
      assert(mesh.every(Number.isFinite),name);
      return n+mesh.length;
    },0);
    assert.equal(length,closed.length+detailMesh(part(guard)).length,name);
  }
  console.log(name,'OK');
}
assert.equal(stock,60);
assert.equal(wide,290);
console.log('Sill checks passed on',stock,'stock sides and',wide,'widebody sides');
assert.equal(trucks,7);
assert.equal(cabins.length,30);
