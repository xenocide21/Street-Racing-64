'use strict';
// Extend the little-endian desktop copy of cars.bin. The ROM, collision
// dimensions, player setup and far traffic model retain their original data.
function hdWheels(pack) {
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
  const normal = (n,max) => Math.min(max,Math.round(n*(max+.5))) & (2*max+1);
  // Integer model units are 1/64 m. Use points near the ideal circle
  // instead of rounding uniformly spaced points into visibly uneven flats.
  const octant = [[20,0],[20,3],[19,6],[18,9],[16,12],[14,14]];
  const quadrant = octant.concat(octant.slice(1,-1).reverse().map(([a,b])=>[b,a]));
  const ring = [];
  for (let q=0;q<4;q++) for(let [a,b] of quadrant) {
    for(let i=0;i<q;i++) [a,b]=[-b,a];
    ring.push([a,b]);
  }
  const N=ring.length;
  function strip(points) {
    const count=points.length;
    batches.push([field(4)+vertices.length/2,field(5)+indices.length,count+(count&1),count]);
    vertices.push(...points);
    if(count&1) vertices.push(points[count-1]);
    for(let i=0;i<count;i++) indices.push(i || 0x8000);
    while(indices.length%4) indices.push(0);
  }
  for (let k=0;k<9;k++) {
    const firstBatch = batches.length, u=k?16+32*((k-1)&1):16, v=k?16+16*((k-1)&2):48;
    const depth=[2,2,4,2,3,5,2,3,2][k];
    // Cross section from the back bead across the tread to the inset hub.
    const profile=[[0,19,110,0],[2,20,160,0],[11,20,180,0],[13,19,222,.8],
      [13,16,255,1],[12,15,216,.7],[13-depth,14,150,.65]];
    function point(i,[x,r,shade,nx],plain=false) {
      const [a,b]=ring[i%N], nyz=Math.sqrt(1-nx*nx)/Math.hypot(a,b);
      const n=(normal(nx,15)<<11)|(normal(a*nyz,31)<<5)|normal(b*nyz,15);
      const s=plain?(k?u-15:40):u+b*r*.0385, t=plain?(k?v-15:40):v-a*r*.0385;
      return [x,Math.round(a*r/20),Math.round(b*r/20),n,shade,Math.round(s*32),Math.round(t*32)];
    }
    for(let j=1;j<profile.length;j++) for(let start=0;start<N;start+=20) {
      const pts=[];
      for(let i=start;i<=start+20;i++) pts.push(point(i,profile[j],j<3),point(i,profile[j-1],j<3));
      strip(pts);
    }
    for(const back of [false,true]) {
      const face=[];
      for(let i=0;i<N;i++) {
        const j=i%2?(i+1)/2:(N-i/2)%N;
        face.push(point(back?N-j:j,back?[0,19,95,-1]:[13-depth,14,255,1],back));
      }
      strip(face);
    }
    for(const model of [first+k,first+k+9]) {
      const chunk=field(6)+model*60;
      const m=field(7)+src.getUint16(chunk+52,true)*8;
      if(src.getUint16(chunk+54,true)!==1 || src.getUint8(m)!==(k===0?37:k<5?67:68)) return pack;
      meshes.push([m,field(3)+firstBatch,batches.length-firstBatch]);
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
  return result;
}
