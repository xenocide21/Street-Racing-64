'use strict';
// Extend the little-endian desktop copy of cars.bin. The ROM, collision
// dimensions, player setup and far traffic model retain their original data.
function hdWheels(pack,round) {
  const directory = new DataView(pack.buffer, pack.byteOffset, pack.length);
  const token = new TextDecoder();
  let entry = 8;
  for (let i = 0; i < directory.getUint32(4,true); i++, entry += 48) {
    if (token.decode(pack.subarray(entry,entry+10)) === '/cars.bin\0') break;
  }
  if (entry >= 8 + 48*directory.getUint32(4,true)) return pack;
  const at = directory.getUint32(entry+40,true), length = directory.getUint32(entry+44,true);
  const old = pack.subarray(at,at+length), src = new DataView(old.buffer,old.byteOffset,old.length);
  const field = i => src.getUint32(i*4,true);
  // tools/gen_car.py: two models per car, rig, drum, two banks of nine
  // wheels, rough tyre, one tiny model per car.
  const vehicles = (field(1)-21)/3, first = vehicles*2+2;
  if (field(0)!==0x53523144 || !Number.isInteger(vehicles) || vehicles<1 || field(6)!==64) return pack;
  const batches=[], vertices=[], indices=[], meshes=[];
  function strip(points) {
    const count=points.length;
    batches.push([field(4)+vertices.length/2,field(5)+indices.length,count+(count&1),count]);
    vertices.push(...points);
    if(count&1) vertices.push(points[count-1]);
    for(let i=0;i<count;i++) indices.push(i || 0x8000);
    while(indices.length%4) indices.push(0);
  }
  for (let k=0;k<9;k++) {
    for(const model of [first+k,first+k+9]) {
      const chunk=field(6)+model*60;
      const m=field(7)+src.getUint16(chunk+52,true)*8;
      if(src.getUint16(chunk+54,true)!==1 || src.getUint8(m)!==(k===0?37:k<5?67:68)) return pack;
      const firstBatch=batches.length;
      // Marker 9 is a hub only. Preserve the original tyre batches when
      // Round wheels is disabled, while still reporting wheel positions.
      if(!round){
        const u=p=>src.getUint16(p,true),start=u(m+4)*65536+u(m+6);
        for(let j=0;j<u(m+2);j++){
          const p=field(8)+12*(start+j);
          batches.push([src.getUint32(p,true),src.getUint32(p+4,true),u(p+8),u(p+10)]);
        }
      }
      for(const triangle of detailAxes(round?k:9))strip(triangle);
      meshes.push([m,field(3)+firstBatch,batches.length-firstBatch]);
    }
  }
  // The road pass uses MODEL_FAR, including for the player's own car.
  // Give its untagged parts draw a frame so we can reuse the fitted details.
  for(let vehicle=0;vehicle<vehicles;vehicle++){
    const chunk=field(6)+120*vehicle+60;
    const u=p=>src.getUint16(p,true);
    for(let j=0;j<u(chunk+54);j++){
      const m=field(7)+8*(u(chunk+52)+j);
      if(src.getUint8(m)!==37||src.getUint8(m+1)!==0)continue;
      const start=u(m+4)*65536+u(m+6),firstBatch=batches.length;
      for(let k=0;k<u(m+2);k++){
        const p=field(8)+12*(start+k);
        batches.push([src.getUint32(p,true),src.getUint32(p+4,true),u(p+8),u(p+10)]);
      }
      for(const triangle of detailAxes(943+vehicle))strip(triangle);
      meshes.push([m,field(3)+firstBatch,batches.length-firstBatch]);
      break;
    }
  }
  const align = n => (n+15)&~15;
  const start=align(pack.length), vb=align(field(9)+12*batches.length), ib=vb+field(4)*32+vertices.length*16;
  const size=align(ib+2*(field(5)+indices.length)), result=new Uint8Array(start+size);
  result.set(pack);
  const file=result.subarray(start), dst=new DataView(file.buffer,start);
  const word=(p,x)=>dst.setUint32(p,x,true), half=(p,x)=>dst.setUint16(p,x,true);
  file.set(old.subarray(0,field(9)));
  file.set(old.subarray(field(9),field(10)),vb);
  file.set(old.subarray(field(10),field(10)+field(5)*2),ib);
  word(12,field(3)+batches.length); word(16,field(4)+vertices.length/2);
  word(20,field(5)+indices.length); word(36,vb); word(40,ib);
  for(const [m,b,n] of meshes) { half(m+2,n); half(m+4,b>>>16); half(m+6,b); }
  batches.forEach(([v,i,n,c],k)=>{
    const p=field(8)+12*(field(3)+k);
    word(p,v); word(p+4,i); half(p+8,n); half(p+10,c);
  });
  vertices.forEach(([x,y,z,n,c,u,v],i)=>{
    const p=vb+32*(field(4)+(i>>1)), a=p+8*(i&1), b=p+4*(i&1);
    half(a,x); half(a+2,y); half(a+4,z); half(a+6,n);
    word(b+16,c*0x1010100+255); half(b+24,u); half(b+26,v);
  });
  indices.forEach((v,i)=>half(ib+2*(field(5)+i),v));
  const header=new DataView(result.buffer);
  header.setUint32(entry+40,start,true); header.setUint32(entry+44,size,true);
  return cabinPack(result,dst,vehicles);
}

const cabins = [["TENSHI",0.98,0.87,0.69,0.16,1.245,0.53,-0.62,1.23,0.52,-1.52,0.955,0.64],
["NORDEN",1.02,0.91,0.72,0.3,1.42,0.57,-0.92,1.41,0.56,-1.55,0.99,0.68],
["ESTATE",1.02,0.91,0.72,0.3,1.42,0.57,-1.72,1.43,0.58,-2.18,0.99,0.7],
["RANCHER",0.98,0.98,0.73,0.42,1.53,0.6,-0.36,1.53,0.6,-0.6,1.02,0.72],
["OUTLAW",0.78,0.94,0.72,0.12,1.29,0.56,-0.52,1.28,0.55,-1.92,1.01,0.62],
["RONIN",1.04,0.82,0.72,0.06,1.17,0.53,-0.46,1.16,0.52,-1.78,0.94,0.56],
["TERRANE",1.02,1.14,0.78,0.5,1.74,0.66,-1.9,1.75,0.66,-2.18,1.17,0.77],
["HAULMASTER",1.3,1.31,0.86,0.8,2.02,0.72,-0.56,2.02,0.72,-0.8,1.34,0.84],
["PARCEL",1.9,1.12,0.8,1.22,1.98,0.73,-2,2,0.74,-2.13,1.17,0.82],
["WASP",0.86,0.71,0.46,0.34,1.1,0.34,-0.3,1.12,0.33,-0.98,0.86,0.34],
["GRILLO",0.98,0.91,0.68,0.36,1.4,0.55,-1.28,1.38,0.55,-1.74,0.98,0.66],
["ARASHI",1.02,0.88,0.7,0.28,1.38,0.56,-0.86,1.37,0.55,-1.48,0.99,0.66],
["N60",1.12,0.92,0.76,0.32,1.41,0.6,-1.02,1.4,0.59,-1.8,1,0.7],
["VIGILANTE",0.88,0.95,0.74,0.16,1.32,0.58,-0.72,1.31,0.57,-1.74,1.03,0.62],
["KOMET",1,0.86,0.7,0.28,1.28,0.53,-0.42,1.27,0.52,-1.86,0.97,0.54],
["RAIJIN",0.9,0.86,0.73,0,1.2,0.55,-0.62,1.19,0.54,-1.9,0.99,0.58],
["TANUKI",0.94,0.92,0.65,0.46,1.44,0.54,-0.16,1.44,0.54,-0.36,0.96,0.64],
["RIDGEBACK",1.16,1.13,0.8,0.56,1.76,0.67,-0.58,1.76,0.67,-0.8,1.16,0.79],
["COPPERHEAD",1.02,0.98,0.76,0.36,1.48,0.61,-0.34,1.48,0.61,-0.58,1.02,0.74],
["SANDSTORM",1,1.19,0.72,0.42,1.74,0.58,-0.36,1.74,0.58,-0.58,1.22,0.7],
["KURIER",1.86,1.16,0.84,0.96,2.06,0.76,-2.46,2.1,0.78,-2.6,1.24,0.88],
["IRONSIDE",1.36,1.45,0.88,0.9,2.02,0.74,-0.44,2.02,0.74,-0.7,1.46,0.86],
["YAMA",1.1,1.05,0.76,0.34,1.62,0.62,-1.36,1.6,0.6,-2.12,1.12,0.7],
["SIDEWINDER",0.82,1.19,0.74,0.56,1.78,0.68,-1.72,1.78,0.68,-1.8,1.22,0.74],
["GIPFEL",1.12,1.1,0.8,0.3,1.62,0.63,-1.16,1.6,0.61,-2.16,1.15,0.7],
["MASTINO",1.16,1.06,0.78,0.2,1.54,0.61,-0.9,1.52,0.59,-2.14,1.18,0.62],
["FRECCIA",0.94,0.75,0.66,0.22,1.14,0.52,-0.42,1.14,0.52,-0.72,0.87,0.64],
["TEMPESTA",1.16,0.73,0.72,0.18,1.11,0.52,-0.38,1.11,0.51,-1.5,0.92,0.52],
["COMET",1,0.74,0.7,0.24,1.05,0.52,-0.3,1.05,0.52,-1.76,0.88,0.54],
["IMPERATORE",1.3,0.7,0.7,0.26,1.07,0.48,-0.34,1.08,0.46,-1.74,0.95,0.4]];

const bodyDetails = new Map();
// Three overlapping planes carry a local coordinate system. The CPU
// clipper interpolates UV even when none of the original corners survive.
// Each plane lives in its own UV cell. Opposite windings cover both passes.
function detailAxes(id){
  const scale=id<10?8:64,center=id<10?0:40;
  const triangles=[];
  for(let plane=0;plane<3;plane++){
    const key=id*3+plane;
    const points=[[-6,-6],[6,-6],[0,8]].map(([x,z])=>[
      scale*x,center+scale*x*(plane-1)/2,scale*z,0,255,
      32*(-1016+(key%60)*16+x),32*(-1016+Math.floor(key/60)*16+z)]);
    triangles.push(points,[points[0],points[2],points[1]]);
  }
  return triangles;
}

// Add the same frame to the parts pass of the near body and fender kits.
// Offsets in the piece header use bytes, except for the strip index table.
function cabinPack(pack,cars,count) {
  const view=new DataView(pack.buffer), read=p=>view.getUint32(p,true);
  const decoder=new TextDecoder(), align=n=>(n+15)&~15;
  let e=8;
  while(e<8+48*read(4) && decoder.decode(pack.subarray(e,e+12))!=='/carbits.bin') e+=48;
  if(e>=8+48*read(4))return pack;
  const base=read(e+40),table=cars.getUint32(44,true), pieces=124;
  if(read(e+44)!==table+4*(pieces*count+1)||count!==cabins.length)return pack;
  const offsets=[], chunks=[];
  let length=0;
  for(let i=0;i<count*pieces;i++){
    const start=base+read(base+table+4*i),end=base+read(base+table+4*i+4);
    let bytes=pack.subarray(start,end);
    const vehicle=Math.floor(i/pieces),part=i%pieces;
    const fitting=vehicle>=27?fittings.indexOf(part):-1,kit=part>=31 && part<=35;
    const extra=[57,58,59,77,78,92,93].includes(part);
    const optic=part>=63&&part<=70;
    const housing=part>=60&&part<=62;
    const show=housing||optic||extra||vehicle>=27&&[94,98,99,100].includes(part);
    // Use the original engine's measured space, but attach the HD motor
    // to the chassis so it is also present when the lid is shut.
    if(part===97&&bytes.length){
      const body=bodyDetails.get(100+6*vehicle);
      const bounds={};
      bytes=cutPanels(bytes,vehicle,part,bounds);
      body.bay=bounds.bay;
    }
    if(part>=21&&part<=30&&bytes.length){
      bytes=sealSkirt(bytes,bodyDetails.get(100+6*vehicle).fit);
      cars.setUint32(52,Math.max(cars.getUint32(52,true),bytes.length),true);
    }
    if(part===79&&bytes.length)bytes=fitStripes(bytes,vehicle);
    if(bytes.length && (!part || kit || fitting>=0 || show)){
      const info={vehicle,kit,part};
      bytes=cutPanels(bytes,vehicle,part,info);
      if(info.doorFaces){
        bytes=doorReturns(bytes,info.doorFaces,bodyDetails.get(100+6*vehicle).fit,kit);
        delete info.doorFaces;
      }
      if(!part){
        const panel=(k,measure={})=>{
          const p=base+table+4*(i+k);
          return cutPanels(pack.subarray(base+read(p),base+read(p+4)),vehicle,k,measure);
        };
        const measure={},doors=panel(93,measure);
        info.fit=cabinFit(vehicle,measure,info.waist);
        bytes=closedPanels([bytes,panel(92),doorReturns(doors,measure.doorFaces,info.fit,false)]);
        if(beltRows(info).nose.length>1)bytes=closedPanels([bytes,cornerPaint(info)],0);
      }
      if(!part||housing)bytes=closedPanels([bytes,mirrorShell(vehicle,housing?part-59:0)],null);
      // The two door interiors follow separate hinge matrices.
      for(const tag of part===93?[7,8]:!part?[0,6,9,10,1]:[0]){
      // Nine additional local frames per model, beyond the original 0..279.
      const slot=tag===6?0:tag===8?8:[0,57,58,59,77,78,92,93].indexOf(part);
      // Stock lamps inherit the shell's skip tags when shop parts replace them.
      const lamp=optic||tag===9||tag===10;
      const lens=optic?part-62+(part>=67?1:0):tag===10?5:0;
      const pod=housing?part-59:tag===1?0:undefined;
      const id=pod!==undefined?823+4*vehicle+pod:lamp?523+10*vehicle+lens:vehicle<27&&(tag===6||extra)?280+9*vehicle+slot:
        tag===6?80+vehicle-27:show&&part<92&&part>=77?84+2*(vehicle-27)+part-77:show&&part>=92?40+12*(vehicle-27)+part-92+(tag===8?9:0):
        fitting>=0?10+(vehicle-27)*fittings.length+fitting:100+vehicle*6+(kit?part-30:0);
      info.side=tag===8?-1:1;
      const data=new DataView(bytes.buffer,bytes.byteOffset,bytes.length), h=p=>data.getUint16(p,true);
      const n=h(0), batch=h(2), vert=h(4), idx=2*h(6);
      let nb=0;
      const points=[];
      for(let j=0;j<n;j++) {
        const m=8+4*j;
        nb+=bytes[m+2];
        for(let b=bytes[m+3];b<bytes[m+3]+bytes[m+2];b++){
          const rec=batch+b*8;
          for(let v=0;v<h(rec+4);v++){
            const p=vert+h(rec)*32+(v>>1)*32+8*(v&1);
            points.push([0,2,4].map(k=>data.getInt16(p+k,true)/64).concat(bytes[m]));
          }
        }
      }
      const chunk=cars.getUint32(24,true)+120*vehicle;
      bodyDetails.set(id,{...info,points,pod,...(lamp?{lens}:{}),...(tag===6?{part:93,side:0}:{}),track:cars.getFloat32(chunk+8,true),
        trike:!!cars.getUint16(chunk+58,true),axles:[0,4].map(k=>cars.getFloat32(chunk+k,true)),radius:cars.getUint16(chunk+56,true)/1000});
      const B=batch+4,V=align(B+8*(nb+1)),I=V+idx-vert+288;
      const out=new Uint8Array(align(I+bytes.length-idx+36)), dst=new DataView(out.buffer);
      const put=(p,x)=>dst.setUint16(p,x,true);
      out.set(bytes.subarray(0,batch)); out.set([37,tag,1,nb],batch);
      put(0,n+1);put(2,B);put(4,V);put(6,I/2);
      out.set(bytes.subarray(batch,batch+nb*8),B);
      out.set(bytes.subarray(vert,idx),V);
      out.set(bytes.subarray(idx),I);
      [(idx-vert)/32,(bytes.length-idx)/2,18,18].forEach((x,k)=>put(B+8*nb+2*k,x));
      detailAxes(id).flat().forEach(([x,y,z,n,c,s,t],j)=>{
        const p=V+idx-vert+32*(j>>1),a=p+8*(j&1),b=p+4*(j&1);
        put(a,x);put(a+2,y);put(a+4,z);put(b+24,s);put(b+26,t);
        put(I+bytes.length-idx+j*2,j|(j%3?0:0x8000));
      });
      bytes=out;
      }
      const limit=part?52:48;
      cars.setUint32(limit,Math.max(cars.getUint32(limit,true),bytes.length),true);
    }
    offsets.push(length);chunks.push(bytes);length+=bytes.length;
  }
  offsets.push(length);cars.setUint32(44,length,true);
  const result=new Uint8Array(align(pack.length)+length+offsets.length*4);
  result.set(pack);
  const address=align(pack.length), header=new DataView(result.buffer);
  chunks.forEach((chunk,i)=>result.set(chunk,address+offsets[i]));
  offsets.forEach((off,i)=>header.setUint32(address+length+i*4,off,true));
  header.setUint32(e+40,address,true);header.setUint32(e+44,result.length-address,true);
  return result;
}

// Reuse the showroom panels at rest. TAG_SIDE lets the game hide these
// exact copies when it starts submitting the hinged parts independently.
function closedPanels(parts,tag=6) {
  let meshes=0,batches=0,verts=0,indices=0;
  const sources=parts.map(bytes=>{
    const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.length);
    const h=p=>view.getUint16(p,true);
    const n=h(0),b=h(2),v=h(4),i=2*h(6);
    let count=0;
    for(let j=0;j<n;j++)count+=bytes[10+4*j];
    meshes+=n;batches+=count;verts+=i-v;indices+=bytes.length-i;
    return {bytes,h,n,b,v,i,count};
  });
  const B=8+4*meshes,V=(B+8*batches+15)&~15,I=V+verts;
  if(batches>254||V>65535||I+indices>131070)throw Error('Oversized door assembly');
  const out=new Uint8Array(I+indices),dst=new DataView(out.buffer);
  const put=(p,x)=>dst.setUint16(p,x,true);
  put(0,meshes);put(2,B);put(4,V);put(6,I/2);
  let m=8,nb=0,vp=0,ip=0;
  for(const {bytes,h,n,b,v,i,count} of sources){
    for(let j=0;j<n;j++,m+=4){
      out.set(bytes.subarray(8+4*j,12+4*j),m);
      if(bytes!==parts[0]&&tag!==null)out[m+1]=tag;
      out[m+3]+=nb;
    }
    for(let j=0;j<count;j++,nb++){
      const src=b+8*j,p=B+8*nb;
      put(p,h(src)+vp/32);put(p+2,h(src+2)+ip/2);
      put(p+4,h(src+4));put(p+6,h(src+6));
    }
    out.set(bytes.subarray(v,i),V+vp);vp+=i-v;
    out.set(bytes.subarray(i),I+ip);ip+=bytes.length-i;
  }
  return out;
}

// Fixed front ledge. Render through the regular body paint pass so the
// colour and reflections continue across the hinge even with custom paint.
function cornerPaint(info){
  const {nose}=beltRows(info),points=[];
  for(const side of [1,-1]){
    for(let i=1;i<nose.length;i++){
      const pair=[nose[i],nose[i-1]];
      if(side<0)pair.reverse();
      for(const key of ['x','inner'])for(const r of pair){
        const slope=(nose[i].y-nose[i-1].y)/(nose[i].z-nose[i-1].z);
        const normal=31<<5|(-Math.round(15*slope)&31);
        points.push([side*r[key]*64,(key==='inner'?r.level:r.y)*64,r.z*64,normal]);
      }
    }
  }
  const n=points.length,V=32,I=V+16*n;
  const out=new Uint8Array((I+2*n+15)&~15),dst=new DataView(out.buffer);
  const put=(p,x)=>dst.setUint16(p,x,true);
  [1,12,V,I/2].forEach((x,j)=>put(2*j,x));
  out.set([35,0,1,0],8);
  put(16,n);put(18,n);
  points.forEach((point,j)=>{
    const p=V+32*(j>>1);
    point.forEach((x,k)=>put(p+8*(j&1)+2*k,x));
    dst.setUint32(p+16+4*(j&1),0xffffffff,true);
    put(I+2*j,j|(j%4?0:32768));
  });
  return out;
}

// Close each lower skin in the same packed piece as its outer face. That
// keeps both ends on the correct hinge even in reflections or mid-animation.
function doorReturns(bytes,faces,fit,kit){
  const parts=[bytes];
  for(const tag of [7,8]){
    const side=tag===7?1:-1,points=[];
    const panel=(a,b,c,d)=>{
      // Both windings so the return is visible from above and below.
      points.push(a,b,c,d,a,c,b,d);
    };
    const inner=p=>[side*(fit.card+(kit ? .108 : .063)),fit.floor-(kit ? .04 : .02),p[2]];
    const ends=new Map();
    for(const f of faces){
      if(f.tag!==tag)continue;
      const [a,b,c,d]=f.pts;
      // The stock paint is culled from inside the raised door. Reverse
      // each strip across its original diagonal for a continuous backing.
      points.push(a,c,b,d);
      if(a[2]===b[2])continue;
      if(kit){
        // Join all three bands of the flare to the matching stock contour.
        // The wide skin may end just beyond the stock seam.
        for(const [p,q] of [[a,c],[b,d]]){
          const key=p.join()+':'+q.join();
          if(ends.has(key))ends.delete(key);
          else ends.set(key,[p,q]);
        }
      }
      if(Math.min(a[1],b[1])>fit.floor-.04)continue;
      panel(a,b,inner(a),inner(b));
      if(kit){
        const stock=p=>[side*(fit.card+.063),fit.floor-.02,p[2]];
        panel(inner(a),inner(b),stock(a),stock(b));
      }else{
        const lip=p=>[side*(fit.card-.009),fit.floor+.021,p[2]];
        panel(inner(a),inner(b),lip(a),lip(b));
      }
    }
    // Only unmatched edges are terminations. Some kits have separate
    // front and rear sections and neither is obliged to end at the hinge.
    for(const [p,q] of ends.values()){
      const z=Math.min(fit.front,Math.max(fit.rear,p[2]));
      const i=fit.contour.findIndex(row=>row[0][2]>=z);
      const a=fit.contour[Math.max(0,i-1)],b=fit.contour[i];
      const t=a===b?0:(z-a[0][2])/(b[0][2]-a[0][2]);
      const section=a.map(([x,y],j)=>[side*(x+t*(b[j][0]-x)),y+t*(b[j][1]-y),z]);
      const stock=point=>section.reduce((best,r)=>
        Math.abs(r[1]-point[1])<Math.abs(best[1]-point[1])?r:best);
      panel(p,q,stock(p),stock(q));
      if(p[1]<fit.floor-.04)panel(p,inner(p),stock(p),inner(stock(p)));
    }
    if(!points.length)continue;
    parts.push(panelBatch(points,37,tag));
  }
  return parts.length===1?bytes:closedPanels(parts,null);
}
function panelBatch(points,mat,tag){
    const batches=Math.ceil(points.length/48),V=(12+8*batches+15)&~15,I=V+16*points.length;
    const out=new Uint8Array((I+2*points.length+15)&~15),view=new DataView(out.buffer);
    const put=(p,x)=>view.setUint16(p,x,true);
    [1,12,V,I/2].forEach((x,j)=>put(j*2,x));
    out.set([mat,tag,batches,0],8);
    for(let j=0;j<batches;j++){
      const start=j*48,n=Math.min(48,points.length-start);
      [start/2,start,n,n].forEach((x,i)=>put(12+8*j+i*2,x));
    }
    points.forEach((p,j)=>{
      const pair=V+32*(j>>1),v=pair+8*(j&1),uv=pair+24+4*(j&1);
      p.slice(0,3).forEach((x,i)=>put(v+2*i,Math.round(64*x)));
      put(v+6,p[3]??(32<<5));
      view.setUint32(pair+16+4*(j&1),0xffffffff,true);
      put(uv,40*32);put(uv+2,40*32);
      put(I+2*j,(j%48)|(j%4?0:32768));
    });
    return out;
}

// All profiles share the same angled seat for the gasket and lens.
// Positive z faces the nose. The inner end of the glass points aft.
function mirrorProfile(vehicle,style,side){
  const [,z,y,w]=cabins[vehicle],big=y>.99?1.31:1;
  const [reach,a,b,d,power,sweep]=[
    [.139,.107,.071,.118,.59,.13],[.19,.119,.061,.133,.73,.29],
    [.219,.092,.048,.109,.91,.31],[.198,.045,.038,.144,1,.09]
  ][style];
  const X=w+reach*big,Y=y+.098*big,Z=z-.41;
  function at(t,r,h){
    const signPow=x=>Math.sign(x)*Math.pow(Math.abs(x),power);
    const u=signPow(Math.cos(t)),v=signPow(Math.sin(t));
    return [side*(X+a*big*(r*u-.14*h)),Y+b*big*r*(v*(1-.12*u)+.09*u),
      Z+big*(d*h+a*sweep*r*u)];
  }
  return {at,X,Y,Z,w,y,big};
}
function mirrorShell(vehicle,style){
  const pts=[];
  for(const side of [-1,1]){
    const {at}=mirrorProfile(vehicle,style,side);
    const rings=[[1,0],[1.01,.28],[.87,.64],[.52,.91],[0,1]];
    function point(i,j){
      const t=Math.PI*i/8,z=j/4*Math.PI/2;
      const x=Math.cos(t)*Math.cos(z)*side,y=Math.sin(t)*Math.cos(z);
      const n=(Math.round(x*15)&31)<<11|(Math.round(y*31)&63)<<5|(Math.round(15*Math.sin(z))&31);
      return [...at(t,...rings[j]),n];
    }
    for(let i=0;i<16;i++)for(let j=0;j<4;j++){
      const a=point(i,j),b=point(i+1,j),c=point(i,j+1),d=point(i+1,j+1);
      pts.push(...(side>0?[a,b,c,d]:[a,c,b,d]));
    }
  }
  return panelBatch(pts,35,style?0:1);
}

// Close the upper return of each actual skirt, including the long flat
// kits whose straight inner edge can miss the waist of a tapered body.
function sealSkirt(bytes,fit){
  const data=new DataView(bytes.buffer,bytes.byteOffset,bytes.length);
  const h=i=>data.getUint16(i,true);
  const points=[];
  for(let i=0;i<h(0);i++){
    const mesh=8+4*i;
    if(bytes[mesh]!==35)continue;
    for(let j=0;j<bytes[mesh+2];j++){
      const b=h(2)+8*(bytes[mesh+3]+j);
      for(let k=0;k<h(b+4);k++){
        const p=h(4)+32*h(b)+32*(k>>1)+8*(k&1);
        points.push([0,2,4].map(offset=>data.getInt16(p+offset,true)/64));
      }
    }
  }
  const height=Math.max(...points.map(p=>p[1])),cap=[];
  const rim=new Map();
  for(const [x,y,z] of points)if(x>0&&y===height)
    rim.set(z,Math.min(x,rim.get(z)??Infinity));
  const rows=[...rim].sort((a,b)=>a[0]-b[0]);
  for(const side of [-1,1])for(let i=1;i<rows.length;i++){
    const [[z,x],[Z,X]]=rows.slice(i-1,i+1);
    const inside=Math.min(fit.card-.018,x-.04,X-.04);
    const a=[side*x,height,z],b=[side*X,height,Z];
    const c=[side*inside,height-.049,z],d=[side*inside,height-.049,Z];
    cap.push(a,b,c,d,a,c,b,d);
  }
  return cap.length?closedPanels([bytes,panelBatch(cap,37,0)],null):bytes;
}
