/* Desktop HD pack. Work in the original texel coordinates from tools/gen_tex.py.
   Build each replacement once per sprite lifetime. The road alpha is a material
   channel (reflection strength), so keep it independent of RGB throughout. */
'use strict';
function hdTexture(name, { w, h, px }) {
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
  const scale = ground.includes(name) || buildings[name] || w === 32 ? 16 : 8;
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
        const warp = ((x >> 3) + (y >> 3)) % 4 < 2;
        const u = (warp ? x : y) % 8;
        const v = (warp ? 62 : 31) + 18 * Math.sin(u * .45) + (u % 2) * 6 + 9 * Math.sin((x+y)*Math.PI/128);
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
        alpha += grain*.38;
      }
      data[i] = data[i+1] = data[i+2] = v; data[i+3] = mono ? v : alpha;
    }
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
      label(s,x+span/2,4.8,span-3,9,dark?'#221810':'#fff6de');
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
    // Add narrow bands of light to the existing reflection map, below the
    // original half-intensity limit for the paint combiner.
    for (let j=0;j<36;j++) {
      const height = rand()*4+.3;
      rect(rand()*w,15.8-height,.14+rand()*.32,height,['#765135','#354b76','#763552'][j%3]);
    }
    rect(0,15.85,w,.23,'#766670');
  } else if (name.startsWith('rims')) {
    for (const x of [16,48]) for (const y of [16,48]) {
      for (const r of [11.6,12.3,14.5]) {
        g.strokeStyle = r>14 ? '#35353c' : grad(y-12,24,'white','#717888','white','#787d90');
        g.lineWidth = .38; g.beginPath(); g.arc(x,y,r,0,Math.PI*2); g.stroke();
      }
      disc(x,y,2.6,'#4e5260'); disc(x,y,1.25,'#bdc6d5');
      for (let j=0;j<5;j++) disc(x+2*Math.cos(j*1.257),y+2*Math.sin(j*1.257),.34,'#191921');
    }
  } else {
    if (name === 'parts') {
      rect(0,16,32,16,'#0c0c12');
      for (let row=0;row<12;row++) for (let col=0;col<21;col++) {
        const x = col*1.5 + (row%2)*.75, y = 16.7+row*1.3;
        disc(x,y,.65,'#494954'); disc(x,y+.1,.53,'#090910');
      }
      rect(32,16,32,16,'#292731'); rect(32.6,16.6,30.8,14.8,grad(17,14,'#b5bbcb','#fffdee','#c7c6c1'));
      label('SR-64',48,24,26,11,'#192549');
      for (const x of [34,62]) for (const y of [18,30]) disc(x,y,.43,'#50535e');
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
