'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict'),vm=require('node:vm');
const source=fs.readFileSync(__dirname+'/page/bridge.js','utf8');
const {bridgeSteel,streetBeds}=vm.runInNewContext(source+'\n;({bridgeSteel,streetBeds})',{TextDecoder,Uint8Array});
const pack=new Uint8Array(require('node:zlib').gunzipSync(fs.readFileSync(process.argv[2])));
bridgeSteel(pack);
const out=streetBeds(pack);
const input=new DataView(pack.buffer),output=new DataView(out.buffer);
let pits=0;
for(let e=8;e<8+48*input.getUint32(4,true);e+=48){
  const file=(data,v)=>data.subarray(v.getUint32(e+40,true),v.getUint32(e+40,true)+v.getUint32(e+44,true));
  const orig=file(pack,input),updated=file(out,output);
  if(updated.length===orig.length){assert.deepEqual(orig,updated);continue;}
  assert.equal(new TextDecoder().decode(pack.subarray(e,e+9)),'/city.bin');
  const view=new DataView(updated.buffer,updated.byteOffset,updated.length);
  const h=p=>view.getUint16(p,true),u=p=>view.getUint32(p,true);
  const old=new DataView(orig.buffer,orig.byteOffset,orig.length);
  assert.deepEqual(orig.subarray(old.getUint32(116,true)),updated.subarray(u(116)));
  for(let j=0;j<u(8);j++){
    const m=u(100)+8*j,start=h(m+4)*65536+h(m+6);
    assert(start+h(m+2)<=u(12));
    if(updated[m]!==22)continue;
    for(let k=0;k<h(m+2);k++){
      const p=u(104)+12*(start+k),n=h(p+8),count=h(p+10);
      assert(n<=72&&n%2===0&&u(p)+n/2<=u(16)&&u(p+4)+count<=u(20));
      for(let i=0;i<count;i++)assert((h(u(112)+2*(u(p+4)+i))&4095)<n);
      if(u(p)>=old.getUint32(16,true))pits+=n/20;
    }
  }
}
assert.equal(Math.round(pits),127);
console.log('Checked',Math.round(pits),'beds, tree batches and unaffected pack files');
