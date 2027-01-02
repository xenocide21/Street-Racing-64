'use strict';
// Simulate gfx.c's guard band and near depth clamp for close-up camera orbits.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const src=['wheels','coach','suspension','detail'].map(n=>fs.readFileSync(__dirname+'/page/'+n+'.js','utf8')).join('\n');
const {detailAxes,readFrames}=vm.runInNewContext(src+'\n;({detailAxes,readFrames})');
function clip(poly){
  for(const d of [p=>p[3]-.25,p=>2*p[3]-p[0],p=>2*p[3]+p[0],p=>2*p[3]-p[1],p=>2*p[3]+p[1]]){
    const out=[];
    let a=poly.at(-1);
    for(const b of poly){
      if((d(a)<0)!==(d(b)<0))out.push(a.map((x,j)=>x+(b[j]-x)*d(a)/(d(a)-d(b))));
      if(d(b)>=0)out.push(b);
      a=b;
    }
    poly=out;
  }
  return poly;
}
let tests=0,missing=0,worst=0;
for(const target of [[.4,.65,1.55],[-.5,1,-1.9],[.92,.65,0],[0,1,0]])
for(const dist of [1.2,2.4,4.5])for(const e of [.1,.55,1.35])for(let deg=0;deg<360;deg+=5){
  const a=deg*Math.PI/180,s=Math.sin(a),c=Math.cos(a),h=Math.sin(e),r=Math.cos(e);
  function project(pt){
    const [x,y,z]=pt.map((x,i)=>x-target[i]),w=16*(dist-r*(s*x+c*z)-h*y);
    return [16*(c*x-s*z),28*(r*y-h*(s*x+c*z)),1.001*w-6.4,w];
  }
  const v=[],id=[100,523,972][tests++%3];
  for(const tri of detailAxes(id).filter((_,i)=>i%2===0)){
    const poly=clip(tri.map(([x,y,z,,,u,t])=>[...project([x/64,y/64,z/64]),u/32,t/32,0]));
    for(let i=2;i<poly.length;i++)for(const p of [poly[0],poly[i-1],poly[i]]){
      p[2]=Math.max(p[2],-p[3]);v.push(...p);
    }
  }
  const frames=new Map();
  readFrames(Float32Array.from(v),0,v.length/7,frames);
  const marker=frames.get(0);
  if(!marker?.m){missing++;continue;}
  assert.equal(marker.id,id);
  const m=marker.m;
  for(const pt of [target,[0,0,0],[1,1,2]])project(pt).forEach((x,j)=>{
    worst=Math.max(worst,Math.abs(x-m[j]*pt[0]-m[4+j]*pt[1]-m[8+j]*pt[2]-m[12+j]));
  });
}
console.log({tests,missing,worst});
assert.equal(missing,0);
assert(worst<.1);
