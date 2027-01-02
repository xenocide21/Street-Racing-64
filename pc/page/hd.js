/* Desktop HD pack. Work in the original texel coordinates from tools/gen_tex.py.
   Build each replacement once per sprite lifetime. The road alpha is a material
   channel (reflection strength), so keep it independent of RGB throughout. */
'use strict';
function hdTexture(name, { w, h, px }) {
  if(name==='tree'||name==='pine')return roadsideTree(name==='pine');
  if(name==='badges')return makerSheet();
  if(name==='tach'||name==='boost')return instrumentFace(name==='boost');
  const buildings = {
    brick: [5, 4, .28, .22], apt: [4, 4, .26, .24], office: [6, 4, .10, .2],
    glass: [8, 8, .06, .06], conc: [2, 4, .05, .36]
  };
  const shops = {
    shopa: ['RAMEN','24H'], shopb: ['TUNE','BAR'], shopc: ['CAFE','ARCADE'],
    dealer: ['MOTOR ROW'], body: ['WIDEBODY'], garage: ['REDLINE'], chroma: ['CHROMA'],
    bassline: ['BASSLINE'], tuner: ['DIALED IN'], home: ['GARAGE'], peak: ['PEAK POWER'],
    vista: ['VISTA AUTO'], vine: ['VINE & CO'], lacquer: ['LACQUER'], owl: ['NIGHT OWL'],
    barn: ['DYNO BARN'], rustbowl: ['RUST BOWL'], rally: ['MUDHOUND'], cuphall: ['STREET CUP']
  };
  const ground = ['road2','road4','asph','xwalk','bays','hway','apron','walk','grass','dirt','track'];
  const car = ['parts','lamps','carbon','env','rimsa','rimsb'];
  const boards = ['boarda','boardb','neona','neonb'];
  if (!buildings[name] && !shops[name] && !ground.includes(name) && !car.includes(name) && !boards.includes(name)) return null;
  const scale = ground.includes(name) || buildings[name] || car.includes(name) || w === 32 ? 16 : 8;
  const W = w * scale, H = h * scale;
  let seed = 127;
  for (const c of name) seed = Math.imul(seed, 31) + c.charCodeAt(0);
  const rand = () => ((seed = Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296;
  const sample = (x, y) => 4 * (Math.floor(y) * w + Math.floor(x));
  const color = (x, y, gain = 1) => {
    const i = sample(x, y);
    return 'rgb(' + [0,1,2].map(k => Math.round(px[i+k] * gain)).join(',') + ')';
  };
  if (ground.includes(name) || name === 'carbon') {
    const image = new ImageData(W, H), data = image.data;
    const mono = ['walk','grass','dirt','track'].includes(name);
    // Interpolate the original wet patches periodically. Keep painted edges sharp.
    for (let y = 0, i = 0; y < H; ++y) for (let x = 0; x < W; ++x, i += 4) {
      if (name === 'carbon') {
        const warp = ((x >> 2) + (y >> 2)) % 4 < 2;
        const u = (warp ? x : y) % 4;
        const v = (warp ? 54 : 26) + 21 * Math.sin((u+.5)*Math.PI/4) + (u % 2) * 5 + 9 * Math.sin((x+y)*Math.PI/128);
        data[i] = v; data[i+1] = v*1.06; data[i+2] = v*1.23; data[i+3] = 255;
        continue;
      }
      const sx = (x+.5)/scale, sy = (y+.5)/scale, p = sample(sx,sy);
      const a = Math.floor(sx-.5), b = Math.floor(sy-.5), fx = sx-.5-a, fy = sy-.5-b;
      const l = (a+w)%w, r = (a+1)%w, t = (b+h)%h, d = (b+1)%h;
      const interp = k => (px[4*(t*w+l)+k]*(1-fx)+px[4*(t*w+r)+k]*fx)*(1-fy)
                        + (px[4*(d*w+l)+k]*(1-fx)+px[4*(d*w+r)+k]*fx)*fy;
      const grain = (rand()+rand()+rand()-1.5)*39;
      const stone = rand(), painted = !mono && px[p] >= 204;
      let v = interp(0), alpha = interp(3);
      if (name === 'walk') v = sx%16 < .18 || sy%16 < .18 ? 62 : sx%16 < .31 || sy%16 < .31 ? 192 : 150 + (v-150)*.45;
      if (painted) {
        v = 235 + grain*.45 - (stone < .045 ? 95 : 0); alpha = 235;
      } else {
        if (!mono) v = Math.min(v, 148);
        v += grain + (stone < .04 ? -40 : stone > .96 ? 42 : 0);
        // Break up reflected lights into fine wet flecks and broad pools.
        alpha = 157 + (alpha-157)*1.42 + grain*.7;
        if (!mono) v += (rand()-.5)*19 - Math.max(0,alpha-155)*.21;
      }
      data[i] = data[i+1] = data[i+2] = v; data[i+3] = mono ? v : alpha;
    }
    if(name==='grass')grassTufts(image,rand);
    return image;
  }

  const canvas = document.createElement('canvas');
  canvas.width = W; canvas.height = H;
  const g = canvas.getContext('2d');
  g.scale(scale,scale);
  function rect(x,y,width,height,fill) { g.fillStyle = fill; g.fillRect(x,y,width,height); }
  function grad(y,height,...colors) {
    const f = g.createLinearGradient(0,y,0,y+height);
    colors.forEach((c,i) => f.addColorStop(i/(colors.length-1), c));
    return f;
  }
  function label(str,x,y,width,size,ink) {
    g.font = 'bold ' + size + 'px Stencil, sans-serif';
    g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillStyle = ink;
    g.fillText(str,x,y,width);
  }
  function disc(x,y,r,c) { g.fillStyle = c; g.beginPath(); g.arc(x,y,r,0,Math.PI*2); g.fill(); }
  if (buildings[name]) {
    const [cols,rows,inset,top] = buildings[name], cw = w/cols, ch = h/rows;
    const masonry = name === 'brick' || name === 'apt';
    rect(0,0,w,h,color(0,0,.76));
    const bh = masonry ? .5 : 4, bw = masonry ? 1.25 : 8;
    for (let y=0;y<h;y+=bh) for (let x=(y/bh%2 && masonry ? -bw/2 : 0);x<w;x+=bw) {
      rect(x,y,bw-.06,bh-.06,color(0,0,.86+rand()*.28));
      rect(x,y,bw-.06,.06,'#ffffff13');
    }
    for (let row=0;row<rows;row++) {
      const y = row*ch+ch*top, height = ch*(1-2*top), width = cw*(1-2*inset);
      if (name !== 'glass') rect(0,(row+1)*ch-.9,w,.9,grad((row+1)*ch-.9,.9,'#0005','#fff3','#0008'));
      for (let col=0;col<cols;col++) {
        const x = col*cw+cw*inset, cx = x+width/2, cy = y+height*.72;
        const lit = px[sample(cx,cy)] > 80;
        rect(x-.45,y-.45,width+.9,height+.9,grad(y,height,'#16151c','#665c57','#26222a'));
        rect(x,y,width,height,grad(y,height,color(cx,cy,.55),color(cx,cy,1.2),color(cx,cy,.85)));
        if (lit) {
          g.save(); g.shadowBlur=scale*1.65; g.shadowColor=color(cx,cy);
          rect(x+.18,y+height-.38,width-.36,.25,color(cx,cy,1.45)); g.restore();
          const blind = rand()*height*.52;
          for (let j=0;j<blind;j+=.26) rect(x,y+j,width,.21,'#2a1b215e');
          for (let j=0;j<4;j++) {
            const a = rand()*height*.29;
            rect(x+rand()*width*.8,y+height-a,width*.18,a,'#281b2499');
          }
          rect(x+.3,y+.25,width*.15,height-.25,'#60332244');
        } else rect(x,y+.25,width,.13,'#a6caff44');
        rect(cx-.09,y,.18,height,'#191922dd');
        rect(x,y+height*.32,width,.15,'#1d1922cc');
        rect(x-.46,y+height+.18,width+.92,.3,grad(y+height+.18,.3,'#958784','#25232a'));
      }
    }
    return canvas;
  }
  if (name.startsWith('board')) {
    const volt = name === 'boarda';
    rect(0,0,w,h,grad(0,h,volt?'#ff4015':'#14caff',volt?'#780036':'#091e91'));
    g.save(); g.transform(1,0,-.47,1,0,0);
    for (let x=7;x<80;x+=16) rect(x,0,7,h,volt?'#700033':'#081678');
    g.restore();
    g.shadowColor = '#160623'; g.shadowBlur = 8;
    label(volt?'VOLT':'KAZURA',32,11,58,22,volt?'#fff02f':'white');
    label(volt?'ENERGY DRINK':'MOTOR WORKS',32,26,54,8,'white');
    return canvas;
  }
  if (name.startsWith('neon')) {
    const signs = name === 'neona' ? ['HOTEL','KARAOKE','SUSHI','CLUB 64'] : ['NITRO','PACHI','LOTUS','DRIFT'];
    const inks = name === 'neona' ? ['#ff285a','#28dcff','#ff7814','#c83cff'] : ['#3cff78','#ffdc28','#ff50c8','#4678ff'];
    rect(0,0,w,h,'#0c0816');
    signs.forEach((s,k) => {
      g.shadowBlur = 12; g.shadowColor = g.strokeStyle = inks[k]; g.lineWidth = .6;
      g.strokeRect(1,16*k+1,62,14);
      label(s,32,16*k+8,55,12,inks[k]);
      g.globalAlpha = .38; label(s,32,16*k+8,55,12,'white'); g.globalAlpha = 1;
    });
    return canvas;
  }

  // Keep the individual workshop interiors and lamp designs from the game.
  const base = document.createElement('canvas');
  base.width = w; base.height = h;
  base.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px.buffer,px.byteOffset,w*h*4),w,h),0,0);
  g.drawImage(base,0,0,w,h);
  if (shops[name]) {
    const signs = shops[name], span = w/signs.length;
    signs.forEach((s,k) => {
      const x = k*span, dark = s === 'TUNE' || s === 'DIALED IN';
      rect(x,0,span,10,'#191824');
      rect(x+.25,.5,span-.5,8.7,grad(.5,8.7,color(x+2,3,1.26),color(x+2,3),color(x+2,3,.78)));
      rect(x+.25,9,span-.5,.25,'#fff9');
      const ink=dark?'#221810':s==='BASSLINE'?'#9cffff':'#fff6de';
      g.save();g.shadowColor=ink;g.shadowBlur=dark?0:6;
      label(s,x+span/2,4.8,span-3,9,ink);g.restore();
      if (s === 'TUNE') {
        for (let y=10;y<30;y++) rect(x,y,span,1,grad(y,1,'#555965','#dce1ee','#9298a8'));
      } else {
        const bottom = span === 32 ? 10 : 13;
        for (let j=0;j<=4;j++) rect(x+j*span/4-.15,bottom,.3,30-bottom,'#161725cc');
        rect(x,bottom,span,.6,'#fffa');
        rect(x,bottom+3,span,.25,'#292630bb');
        rect(x,bottom,span,30-bottom,grad(bottom,30-bottom,'#fff4','#91bdff11','#100d2155'));
      }
    });
  } else if (name === 'env') {
    // Narrow light bands and colored points for the desktop paint shader.
    for (let j=0;j<36;j++) {
      const height = rand()*4+.3;
      rect(rand()*w,15.8-height,.14+rand()*.32,height,['#765135','#354b76','#763552'][j%3]);
    }
    rect(0,15.85,w,.23,'#766670');
    for (let j=0;j<26;j++) {
      const x=rand()*32, y=10+rand()*5, ink=['#ffc078','#81caff','#ff529a'][j%3];
      g.shadowBlur=10;g.shadowColor=ink;
      rect(x,y,.13+rand()*.38,.28,ink);
      rect(x,16.3,.09,rand()*2,ink+'70');
    }
    g.shadowBlur=0;
    rect(0,7,w,.12,'#848daa');
    rect(0,18,w,.18,'#986584');
  } else if (name.startsWith('rims')) {
    rect(0,0,w,h,'#111119');
    for(let j=0;j<4;j++) alloy(g,16+32*(j&1),16+16*(j&2),(name==='rimsa'?1:5)+j);
  } else {
    if (name === 'parts') {
      rect(0,32,32,32,'#101017'); alloy(g,16,48,0);
      for(const x of [9,22,40,54]) {
        const tail=x>32;
        const f=g.createRadialGradient(x-1,7,.1,x,8,5.7);
        [tail?'#fff0b9':'white',tail?'#ff4832':'#bfdfff',tail?'#d10b16':'#5b6784',tail?'#430514':'#161825'].forEach((c,j)=>f.addColorStop(j/3,c));
        disc(x,8,5.8,f);
        for(let j=0;j<24;j++)disc(x+4.65*Math.cos(j*Math.PI/12),8+4.65*Math.sin(j*Math.PI/12),.35,tail?'#ff9781':'#f4ffff');
        disc(x-1.2,6.7,1.1,'#ffffffab');
      }
      rect(0,16,32,16,'#0c0c12');
      for (let row=0;row<12;row++) for (let col=0;col<21;col++) {
        const x = col*1.5 + (row%2)*.75, y = 16.7+row*1.3;
        disc(x,y,.65,'#737888'); disc(x,y+.1,.53,'#090910');
      }
      rect(32,16,32,16,'#292731'); rect(32.6,16.6,30.8,14.8,grad(17,14,'#b5bbcb','#fffdee','#c7c6c1'));
      label('SR-64',48,24,26,11,'#192549');
      for (const x of [34,62]) for (const y of [18,30]) disc(x,y,.43,'#50535e');
    }
    if(name==='lamps') {
      for(let j=0;j<6;j++) {
        const x=34+5*j;
        rect(x,50,3,12,grad(50,12,'#9e0010','#ff5033','#ff1612','#80000a'));
        for(let k=0;k<10;k++)rect(x+.5,51+k,2,.33,'#ffb697');
      }
      for(const x of [9,23,41,55,8.5,23.5]) {
        const y=x%1===0?8:40;
        for(let j=0;j<36;j++)disc(x+5.6*Math.cos(j*Math.PI/18),y+5.6*Math.sin(j*Math.PI/18),.24,y===40?'#ff9275':'#ddfaff');
      }
    }
    const end = name === 'parts' ? 16 : 64;
    for (let y=0;y<end;y+=16) {
      rect(0,y,64,16,grad(y,16,'#080819aa','#fff2','#0000','#09061177'));
      rect(0,y+1.5,64,.25,'#fff6');
      for (let j=0;j<64;j+=.5) rect(j,y,.125,16,'#0002');
      for (let j=2;j<15;j+=.75) rect(0,y+j,64,.125,'#fff1');
    }
  }
  return canvas;
}

/* Draw the nine designs in the same 32-unit cells the car models sample. */
function alloy(g,x,y,style) {
  g.save(); g.translate(x,y);
  const tau=Math.PI*2;
  function radial(r,stops) {
    const f=g.createRadialGradient(0,0,0,0,0,r);
    stops.forEach(([p,c])=>f.addColorStop(p,c));
    return f;
  }
  function circle(r,c,w=0) {
    g.beginPath(); g.arc(0,0,r,0,tau);
    if(w){g.strokeStyle=c;g.lineWidth=w;g.stroke();}
    else {g.fillStyle=c;g.fill();}
  }
  function repeat(n,fn) {g.save();for(let i=0;i<n;i++){fn(i);g.rotate(tau/n);}g.restore();}
  function bolt(r,size) {
    g.save(); g.translate(r,0); circle(size,'#10111a'); circle(size*.72,chrome); circle(size*.32,'#36333e'); g.restore();
  }
  const chrome=g.createLinearGradient(-5,-12,5,12);
  ['#77788d','#fcfcff','#959bb3','#4d5269','#fff7e7','#949bb4'].forEach((c,i)=>chrome.addColorStop(i/5,c));
  circle(15.85,radial(15.85,[[0,'#14141b'],[.72,'#191920'],[.78,'#474652'],[.84,'#24252d'],[.92,'#363744'],[1,'#090910']]));
  repeat(96,()=>{g.fillStyle='#101019';g.fillRect(14.7,-.14,1.15,.28);});
  for(const r of [12.95,13.15,14.5]) circle(r,'#555664',.09);
  repeat(2,()=>{
    const s='STREET  •  SR64';
    g.save();g.rotate(-.54);g.font='bold .94px sans-serif';g.fillStyle='#9697a4';
    for(const c of s){g.fillText(c,0,-13.48);g.rotate(.078);}g.restore();
  });
  const R=style===0?10.7:12.35;
  circle(R,chrome); circle(R-.35,'#36374a'); circle(R-.58,chrome); circle(R-1.1,'#10101a');
  g.scale((R-1.15)/11,(R-1.15)/11);
  circle(9.3,'#434554');circle(9,chrome);circle(8.9,'#646778');
  for(let r=6;r<9;r+=.28)circle(r,'#92929e',.07);
  repeat(22,()=>{bolt(7.2,.24);g.save();g.rotate(.088);bolt(8.2,.2);g.restore();});
  circle(5.8,'#353744');
  if(style===4) {
    circle(10.85,chrome);
    repeat(8,()=>{g.save();g.translate(7.4,0);circle(1.97,'#f6f3fe');circle(1.75,'#191a24');g.restore();});
  } else {
    const count=[5,6,5,8,8,4,12,7,5][style];
    const width=[1.55,1.35,.68,.49,1,2.9,.8,1.8,1.3][style];
    function spoke(side) {
      const bend=style===7?4:side*(style===3?2.3:style===8?2.1:1.7);
      g.beginPath();g.moveTo(1,-width*.7);
      g.lineTo(11.3,bend-width);g.lineTo(11.3,bend+width);g.lineTo(1,width*.7);g.closePath();
      g.strokeStyle='#10121b';g.lineWidth=.72;g.stroke();
      g.fillStyle=chrome;g.fill();g.strokeStyle='#f4f5ff';g.lineWidth=.13;g.stroke();
      g.beginPath();g.moveTo(3,bend*.2);g.lineTo(10.7,bend);g.lineWidth=width*.39;g.strokeStyle='#525973';g.stroke();
    }
    repeat(count,()=>{if([2,3,8].includes(style)){spoke(1);spoke(-1);}else spoke(0);});
  }
  circle(3.35,'#242631');circle(3.1,chrome);repeat(5,()=>bolt(2.35,.56));
  circle(1.55,'#343847');circle(1.25,chrome);circle(.9,'#202130');
  if([2,4,5].includes(style))repeat(32,()=>bolt(11.65,.23));
  g.restore();
}

// Original maker artwork from tools/gen_tex.py, redrawn on a 32-unit grid.
function makerMark(g,make,x,y,size){
  g.save();g.translate(x,y);g.scale(size/32,size/32);
  const silver=g.createLinearGradient(0,0,3,32);
  for(const [t,c] of [[0,'#fff'],[.36,'#eef6ff'],[.48,'#8691ac'],[.68,'#fff'],[1,'#75839e']])silver.addColorStop(t,c);
  const gold='#ffc448',ink='#0a1020',red='#c41126';
  const path=(d,c)=>{g.fillStyle=c;g.fill(new Path2D(d))};
  const disk=(r,c,X=16,Y=16)=>{g.fillStyle=c;g.beginPath();g.arc(X,Y,r,0,Math.PI*2);g.fill()};
  const radial=(n,fn)=>{g.save();g.translate(16,16);for(let i=0;i<n;i++){fn(i);g.rotate(2*Math.PI/n)}g.restore()};
  if(make===0){
    disk(15.8,silver);disk(15,red);disk(12.6,silver);
    for(let j=0;j<3;j++)path('M'+(5+j*3)+' '+(13+j*5)+'h11q4 0 10 -6l-1 3q-5 6 -10 6H'+(6+j*3)+'Z',red);
  }else if(make===1){
    disk(15.5,silver);disk(13.2,'#10397c');
    radial(4,i=>{path('M0 0L-3 -3 0 -13 3 -3Z',i%2?'#94b4dc':'#fff');path('M0 0V-13L3 -3Z','#bac6de')});
  }else if(make===2){
    path('M2 4H30L27 21Q23 26 16 30Q9 26 5 21Z',silver);
    path('M4 6H28L25 20 16 27 7 20Z',red);
    path('M6 9Q16 18 26 9L22 17 18 24H14L10 17Z',silver);
    path('M11 16L14 17 14 19Z M21 16L18 17 18 19Z',ink);
  }else if(make===3){
    disk(14.6,gold,16,17);disk(12.6,ink,16,17);
    path('M5 1Q12 7 15 20H17Q20 7 27 1L22 13 17 28H15L10 13Z',gold);
    path('M10 18H22L17 25H15Z',gold);
  }else if(make===4){
    path('M16 0L32 16 16 32 0 16Z',silver);path('M16 2L30 16 16 30 2 16Z','#007f93');
    path('M5 17Q16 5 27 9L18 13 25 16 16 17 20 23 11 20Z',silver);
  }else if(make===5){
    path('M1 16L8.5 3H23.5L31 16 23.5 29H8.5Z','#ffcb18');
    for(const [t,w] of [[8,9],[14,12],[20,8]])path('M'+(16-w)+' '+t+'h'+2*w+'l-2 4h-'+(2*w-4)+'Z',ink);
  }else if(make===6){
    disk(15.5,silver);disk(14,'#172654');
    radial(5,()=>{path('M0 0L-3 -4 0 -13 3 -4Z','#fff');path('M0 0V-13L3 -4Z','#94aedb')});
  }else if(make===7){
    radial(8,()=>path('M9 -3L15 -2V2L9 3Z',silver));disk(12.6,silver);disk(10,ink);
    path('M22 9H12L10 14 18 19 17 20H10V23H20L22 18 14 13 15 12H22Z','#ff5228');
  }else if(make===8){
    disk(15,silver);disk(7,'#ff791a',16,20);
    g.save();g.translate(16,20);g.rotate(-1.3);g.fillStyle='#ed6d0e';
    for(let j=0;j<6;j++){g.fillRect(-.9,-12.6,1.8,4);g.rotate(.52)}g.restore();
    path('M2 20H30Q16 41 2 20Z','#087959');
  }else{
    path('M3 1H29V18L16 31.5 3 18Z',gold);path('M5 3H27V17L16 28.5 5 17Z','#00513a');
    path('M12 12L18 10Q21 12 21 20L16 26 10 21Z',silver);disk(4.4,silver,15.5,11.5);
    path('M11 8L11 4 14 6 16 3 18 6 20 5 19 9Z M12 14H15L13 19Z',red);
    path('M12 10L6 12 12 14Z',gold);disk(1.1,ink,14,11);
  }
  g.restore();
}
function makerSheet(){
  const canvas=new OffscreenCanvas(2560,1024),g=canvas.getContext('2d');
  for(let i=0;i<10;i++)makerMark(g,i,i%5*512,Math.floor(i/5)*512,512);
  return canvas;
}

// Each row is an enamel emblem, model script and trim, read left to right.
const nameplates=[
 [0,'TENSHI','XR-S'],[1,'N40','SE'],[1,'N40 ESTATE','R AWD'],[2,'RANCHER','XLT'],
 [2,'OUTLAW','V Sport'],[0,'RONIN','R-2'],[3,'TERRANE','TX'],[2,'HAULMASTER','HD'],
 [4,'PARCEL','Sport'],[5,'T3','R'],[8,'GRILLO','Corsa'],[6,'ARASHI','ST-R'],
 [1,'N60','RS'],[2,'VIGILANTE','V Sport'],[7,'KOMET','GT-S'],[0,'RAIJIN','XR-S'],
 [6,'TANUKI','X4'],[2,'RIDGEBACK','FX'],[2,'COPPERHEAD','V8 R'],[3,'SANDSTORM','Baja'],
 [1,'KURIER','Sport'],[2,'IRONSIDE','HD-R'],[6,'YAMA','XT'],[3,'SIDEWINDER','TX-R'],
 [7,'GIPFEL','S8'],[9,'MASTINO','V12'],[8,'FRECCIA','Corsa'],[9,'TEMPESTA','V10 S'],
 [4,'COMET GT','R'],[9,'IMPERATORE','V12 R']
];
function coachAtlas(){
  const atlas=new OffscreenCanvas(2048,3072),g=atlas.getContext('2d');
  const fonts=['italic 900 90px Arial','700 85px Segoe UI','900 84px Arial Black','bold 88px Verdana',
    'italic bold 88px Georgia','900 95px Impact','bold 88px Tahoma','bold 85px Bahnschrift',
    'italic bold 92px Times New Roman','italic 700 88px Georgia'];
  nameplates.forEach(([make,model,trim],i)=>{
    g.save();g.translate(i%2*1024,Math.floor(i/2)*128);
    g.shadowColor='#000';g.shadowBlur=4;g.shadowOffsetY=4;
    makerMark(g,make,6,7,112);
    const chrome=g.createLinearGradient(0,26,0,100);
    for(const [p,c] of [[0,'#fff'],[.39,'#ddeafa'],[.5,'#78889c'],[.85,'#fff'],[1,'#b3bfce']])chrome.addColorStop(p,c);
    g.textAlign='center';g.textBaseline='middle';g.font=fonts[make];g.letterSpacing='5px';
    g.strokeStyle='#0a0d18';g.lineWidth=7;g.lineJoin='round';g.strokeText(model,443,67,586);
    g.fillStyle=chrome;g.fillText(model,443,64,586);
    g.fillStyle='#b51228';g.fill(new Path2D('M789 25H1014L993 103H768Z'));
    g.font='italic 900 57px Arial';g.letterSpacing='1px';g.fillStyle='white';g.fillText(trim,891,66,195);
    g.restore();
  });
  return atlas;
}

// Tile across both boundaries. Keep the original terrain tint and baked lighting.
function grassTufts({data,width:w,height:h},rand){
  for(let n=0;n<w*h/24;n++){
    const x=rand()*w,y=rand()*h;
    const lean=Math.sin(4*Math.PI*x/w+Math.sin(6*Math.PI*y/h))*1.1;
    const hue=rand(),sun=rand()*46-18;
    for(let j=0;j<5;j++){
      const a=lean+rand()*2-1,dx=Math.sin(a),dy=-Math.cos(a);
      const len=3+rand()*8,ox=x+rand()*5,oy=y+rand()*4;
      for(let k=0;k<len;k++){
        const i=4*((Math.floor(oy+k*dy)+h)%h*w+(Math.floor(ox+k*dx)+w)%w);
        const value=data[i]*.76+sun+78*k/len;
        data[i]=value*(.94+.41*hue);data[i+1]=value;data[i+2]=value*(.97-.43*hue);
      }
    }
  }
}

// A cutout texture on the game's crossed cards. Clustered leaves leave gaps
// between limbs, while a denser core keeps the canopy at distant mip levels.
function roadsideTree(pine){
  const canvas=document.createElement('canvas');
  canvas.width=512;canvas.height=1024;
  const g=canvas.getContext('2d');
  let seed=pine?441:239;
  const rand=()=>((seed=Math.imul(seed,1664525)+1013904223)>>>0)/4294967296;
  const leaves=[];
  function limb(x,y,X,Y,r){
    g.lineCap='round';
    for(const [d,w,c] of [[0,r,'#20191e'],[-r*.12,r*.72,'#493531'],[-r*.29,r*.15,'#81604b']]){
      g.beginPath();g.moveTo(x+d,y);g.lineTo(X+d,Y);g.strokeStyle=c;g.lineWidth=w;g.stroke();
    }
  }
  let x=256,y=1030;
  for(let i=0;i<29;i++){
    const X=x+(rand()-.5)*(pine?4:11),Y=y-(pine?33:30),r=40-i*1.29;
    if(i>=10)limb(x,y,X,Y,r);
    else {
      // Continuous bark and root flare at the soil line.
      const width=h=>20-.019*(1030-h)+18*Math.exp((h-1024)/49);
      for(let row=0;row<33;row++){
        const cy=y-row,cx=x+(X-x)*row/33,w=width(cy);
        for(let j=-Math.ceil(w);j<=w;j++){
          const u=j/w;
          const v=40+29*(1-u*u)-14*u+8*Math.sin(33*u+.02*cy)+5*Math.cos(66*u+.04*cy);
          g.fillStyle='rgb('+[v,v*.72,v*.59].join(',')+')';
          g.fillRect(Math.round(cx)+j,cy,1,1);
        }
      }
    }
    if(i>=(pine?4:9)){
      for(const side of [-1,1]){
        const reach=(pine?215*(30-i)/26:178*Math.sin((i-5)*.129))*(.62+rand()*.38);
        let bx=x,by=y;
        for(let j=1;j<=5;j++){
          const ex=x+side*reach*j/5,ey=y+(pine?Math.sin(j*.55)*37:-j*19)-rand()*18;
          limb(bx,by,ex,ey,Math.max(2,r*(6-j)*.09));
          if(pine||j>=2)leaves.push([ex,ey,(pine?24:45)*(rand()*.55+.73)]);
          bx=ex;by=ey;
        }
      }
    }
    x=X;y=Y;
  }
  for(let i=0;i<10;i++)leaves.push([x+rand()*26-13,y+rand()*85-(pine?24:85),25]);
  for(const [x,y,r] of leaves){
    const light=.68+rand()*.52;
    const color=v=>'rgb('+[pine?42:72,pine?96:124,pine?90:68].map(c=>Math.round(c*light*v)).join(',')+')';
    g.fillStyle=color(.44);g.beginPath();g.ellipse(x,y,r*.72,r*.58,0,0,7);g.fill();
    for(let i=0;i<115;i++){
      const a=rand()*6.283,d=Math.sqrt(rand()),dx=Math.cos(a)*d,dy=Math.sin(a)*d;
      g.fillStyle=color(.58+rand()*.47-.42*dy-.17*dx);
      g.beginPath();g.ellipse(x+r*dx,y+r*dy*.88,4+rand()*6,pine?1.8:2+rand()*3,pine?dx*.72:a,0,7);g.fill();
    }
  }
  return canvas;
}
