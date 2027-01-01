'use strict';
// Mesh positions in metres. Keep circular profiles and planar spokes in
// floating point until projection, including the recessed barrel and brake.
function detailMesh(id,roof=0,wide=false,visor=0) {
  const data=[], tau=2*Math.PI;
  function tri(a,b,c,color,kind) {
    for(const p of [a,b,c]) data.push(...p,...color,kind);
  }
  function quad(a,b,c,d,color,kind=0) {
    tri(a,b,c,color,kind);tri(a,c,d,color,kind);
  }
  const tone=(color,f)=>color.map(v=>v*f);
  function solid(front,back,color,kind=0) {
    const end=front.length;
    for(let i=1;i<end-1;i++) {
      tri(front[0],front[i],front[i+1],color,kind);
      tri(back[0],back[i],back[i+1],tone(color,.48),kind);
    }
    for(let i=0;i<end;i++) {
      const j=(i+1)%end;
      quad(front[i],front[j],back[j],back[i],tone(color,.55),kind);
    }
  }
  function box(x,X,y,Y,z,Z,c,k=0) {
    const side=a=>[[a,y,z],[a,Y,z],[a,Y,Z],[a,y,Z]];
    solid(side(X),side(x),c,k);
  }
  const black=[.037,.038,.055],steel=[.46,.51,.62],chrome=[.83,.85,.93];
  if(id>=10) {
    const info=bodyDetails.get(id), tools={quad,solid,box,black,steel,chrome};
    if(id>=40&&id<100){
      showInterior(info,tools);
      if(visor)windowVisor(info.vehicle,visor,tools,info.part===92?0:info.side,info.part===92);
    }
    else if(id<100)aero(info,tools);
    else {
      if(info.vehicle>=27){
        if(!info.kit)cockpit(info,roof,tools);
        if(info.kit||!wide)flushDuct(info,tools);
      }
      coachwork(info,tools);
    }
    return new Float32Array(data);
  }
  const P=(x,r,a)=>[x,r*Math.cos(a),r*Math.sin(a)];
  function ring(x,r,X,R,c,k=0,n=128) {
    for(let i=0;i<n;i++) {
      const a=i*tau/n,b=(i+1)*tau/n;
      quad(P(x,r,a),P(x,r,b),P(X,R,b),P(X,R,a),c,k);
    }
  }
  function disc(x,r,y,z,c,n=16) {
    for(let i=0;i<n;i++) {
      const p=a=>[x,y+r*Math.cos(a),z+r*Math.sin(a)];
      tri([x,y,z],p(i*tau/n),p((i+1)*tau/n),c,0);
    }
  }
  const R=id ? .239 : .217, rubber=[.078,.079,.096];
  const profile=[[.004,R],[.001,.274],[.006,.292],[.014,.304],[.026,.309],[.048,.31],[.157,.31],[.177,.308],[.193,.3],[.202,.286],[.206,.266],[.203,R]];
  for(let i=1;i<profile.length;i++)ring(...profile[i-1],...profile[i],rubber,2);
  for(const x of [.045,.09,.135,.159])ring(x,.3103,x+.006,.3103,black);
  for(const r of [R+.008,.277,.284])ring(.206,r,.206,r+.0017,[.125,.123,.14]);
  // Raised sidewall lettering follows the same circle as the tread.
  const glyphs={S:'111100111001111',R:'110101110101101',6:'111100111101111',4:'101101111001001',
    T:'111010010010010',E:'111100110100111'};
  for(const start of [0,Math.PI]) {
    const label='STREET  SR64';
    for(let j=0;j<label.length;j++) {
      const bits=glyphs[label[j]];
      if(!bits)continue;
      for(let i=0;i<15;i++)if(bits[i]==='1'){
        const a=start+(j-label.length/2)*.057+(i%3)*.013;
        const r=.270-Math.floor(i/3)*.0035;
        quad(P(.207,r,a),P(.207,r,a+.013),P(.207,r-.0035,a+.013),P(.207,r-.0035,a),[.33,.32,.37]);
      }
    }
  }
  for(let j=0;j<84;j++){
    const a=j*tau/84;
    quad(P(.174,.309,a),P(.174,.309,a+.022),P(.203,.286,a+.056),P(.203,.286,a+.034),black);
  }
  ring(.004,R,.19,R,black);
  ring(.185,R+.001,.202,R-.004,chrome,1);
  ring(.202,R-.004,.201,R-.012,steel,1);
  ring(.201,R-.012,.184,R-.022,chrome,1);
  ring(.184,R-.022,.035,R-.022,[.18,.19,.24],1);
  ring(.03,R-.022,.03,0,black);
  const rotor=R*.76;
  ring(.116,rotor,.128,rotor,steel);
  ring(.128,rotor,.128,.069,[.39,.4,.44],3);
  ring(.128,.07,.147,.06,steel);
  ring(.147,.06,.147,0,black);
  for(let i=0;i<32;i++) for(const q of [.76,.91]) {
    const a=(i+q)*tau/32;
    disc(.1285,.004,rotor*q*Math.cos(a),rotor*q*Math.sin(a),black,9);
  }
  // Kind 4 follows the upright, independent of wheel spin.
  const jaw=x=>[[x,-.075,rotor-.028],[x,-.055,rotor-.061],[x,.055,rotor-.061],[x,.075,rotor-.028],[x,.056,rotor+.003],[x,0,rotor+.012],[x,-.056,rotor+.003]];
  solid(jaw(.154),jaw(.094),[.94,.067,.034],4);
  box(.154,.156,-.036,.036,rotor-.037,rotor-.031,[1,.8,.64],4);
  const spokes=[5,6,5,8,8,4,12,7,5][id], width=[.018,.019,.011,.008,.035,.029,.009,.017,.012][id];
  const center=[.18,.178,.17,.174,.173,.166,.18,.172,.183][id];
  for(let i=0;i<spokes;i++) for(const offset of [2,3,8].includes(id)?[-.125,.125]:[0]){
    const a=tau*i/spokes+offset;
    const pt=(x,r,w)=>[x,r*Math.cos(a)-w*Math.sin(a),r*Math.sin(a)+w*Math.cos(a)];
    const arm=(dx,w)=>[pt(center+dx,.035,-w),pt(.191+dx,R-.015,-w),pt(.191+dx,R-.015,w),pt(center+dx,.035,w)];
    solid(arm(0,width),arm(-.014,width),steel,1);
    solid(arm(.003,width*.72),arm(0,width),chrome,1);
    if(width>.013)quad(...arm(.0035,width*.21),[.32,.34,.41],1);
  }
  ring(.148,.056,center+.005,.054,steel,1);
  ring(center+.005,.054,center+.008,.05,chrome,1);
  ring(center+.008,.05,center+.008,0,steel,1);
  disc(center+.009,.024,0,0,chrome,48); disc(center+.01,.02,0,0,black,48);
  for(let i=0;i<5;i++){
    const [,y,z]=P(0,.038,i*tau/5);
    disc(center+.009,.009,y,z,black);disc(center+.01,.0065,y,z,chrome,6);
  }
  return new Float32Array(data);
}

function coachwork({vehicle,kit,points,axles,radius},{quad,solid,box,black,steel,chrome}) {
  const [name,z0,y0,w0,z1,y1,w1,z2,y2,w2]=cabins[vehicle];
  if(!kit && vehicle<27) {
    // Cowl and elastomer seal along the foot of the actual windscreen.
    const base=(x,t,dy)=>[x*(w0+(w1-w0)*t),y0+(y1-y0)*t+dy,z0+(z1-z0)*t];
    for(let j=0;j<24;j++) {
      const a=j/12-1,b=(j+1)/12-1;
      const lip=x=>[x*w0,y0-.035+.025*(1-x*x),z0+.085*(1-x*x)];
      quad(lip(a),lip(b),base(b,.032,.009),base(a,.032,.009),[.054,.06,.08]);
      quad(base(a,.032,.009),base(b,.032,.009),base(b,.059,.009),base(a,.059,.009),black);
      quad(base(a,.058,.01),base(b,.058,.01),base(b,.063,.01),base(a,.063,.01),steel);
    }
    const z=z1*.35+z2*.65, top=Math.min(y1,y2)-.052;
    const deck=(z,y,w)=>[[-w,y+.035,z],[w,y+.035,z]];
    const frontDeck=deck(z0-.12,y0,w0*.83), backDeck=deck(z2,y0+.072,w2*.91);
    quad(...frontDeck,backDeck[1],backDeck[0],black);
    box(-w0*.84,w0*.84,y0-.05,y0+.042,z0-(z0-z1)*.56,z0-.125,black);
    for(const s of [-1,1]) {
      const x=s*w1*.5, width=w1*.32;
      const seat=d=>[[x-width,y0-.08,z+d+.09],[x+width,y0-.08,z+d+.09],
        [x+width*.8,top-.09,z+d],[x-width*.8,top-.09,z+d]];
      solid(seat(.07),seat(-.025),[.145,.128,.175]);
      box(x-.105,x+.105,top-.128,top,z-.062,z+.052,[.096,.085,.12]);
      for(const d of [-1,1])box(x+d*.071-.005,x+d*.071+.005,top-.113,top-.008,z+.052,z+.055,[.4,.24,.2]);
      const p=(t,r)=>[s*w0*(.05+.79*t),y0+.021+.031*t+r,z0-.045-.083*t];
      quad(p(0,0),p(1,0),p(1,.012),p(0,.012),black);
    }
  }
  // Locate the lip in the fitted panel, including the wider aftermarket kits.
  if(name!=='WASP') for(const axle of axles) {
    const r=radius+.06;
    const skin=points.filter(([x,y,z,m])=>m===35 && x>.45 && Math.abs(z-axle)<r*1.12 && y<radius+r+.12);
    if(!skin.length)continue;
    const width=z=>{
      let best=0,score=Infinity;
      for(const [x,y,p] of skin){
        const ideal=radius+Math.sqrt(Math.max(0,r*r-(p-axle)**2));
        const d=Math.abs(p-z)+.28*Math.abs(y-ideal)-.12*x;
        if(d<score){score=d;best=x;}
      }
      return best;
    };
    const samples=Array.from({length:9},(_,i)=>width(axle+r*(i-4)/4));
    for(const side of [-1,1]) {
      function point(i,extra,depth) {
        const a=Math.PI*i/80;
        const dz=Math.cos(a), j=(dz+1)*4, k=Math.min(7,Math.floor(j));
        const x=samples[k]+(samples[k+1]-samples[k])*(j-k);
        return [side*(x+depth),radius+(r+extra)*Math.sin(a),axle+(r+extra)*dz];
      }
      const layers=[[-.028,-.09],[-.028,.009],[-.022,.017],[-.014,.019],[.009,.011],[.023,-.02]];
      const colors=[black,[.078,.069,.107],[.31,.28,.39],[.111,.098,.16],[.064,.056,.081]];
      for(let i=0;i<80;i++)for(let j=0;j<5;j++){
        const a=layers[j],b=layers[j+1];
        quad(point(i,...a),point(i+1,...a),point(i+1,...b),point(i,...b),colors[j]);
      }
    }
  }
  if(vehicle>=27)return;
  // Side ducts from the generator's "add" boxes. Sample the overlaid kit
  // patch at each rib so the vanes follow its changing depth.
  const duct=({IMPERATORE:[1.02,.30,.66,-.88,-.42],COMET:[.95,.50,.72,-.84,-.62],
    TEMPESTA:[.96,.40,.68,-.86,-.50],RAIJIN:[.985,.45,.62,-1,-.72]})[name];
  if(!duct)return;
  const [x,lo,hi,rear,front]=duct;
  const patch=points.filter(([a,b,c,m])=>m===37 && a>x-.026 && b>=lo-.038 && b<=hi+.038 && c>=rear-.04 && c<=front+.04);
  for(const side of [-1,1]) {
    function p(u,v,d) {
      const z=rear+u*(front-rear),y=lo+v*(hi-lo);
      let face=x;
      if(kit) for(const [a,b,c] of patch)face=Math.max(face,a-.25*Math.abs(b-y)-.45*Math.abs(c-z));
      return [side*(face+d+.013),y,z];
    }
    function panel(u,U,v,V,d,D,col,kind=0) {
      for(let j=0;j<12;j++){
        const a=u+(U-u)*j/12,b=u+(U-u)*(j+1)/12;
        quad(p(a,v,d),p(b,v,d),p(b,V,D),p(a,V,D),col,kind);
      }
    }
    panel(0,1,0,1,0,0,black,5);
    panel(0,1,0,.065,.021,0,steel);
    panel(0,1,.935,1,0,.021,[.19,.19,.24]);
    for(const u of [0,.944])panel(u,u+.056,0,1,.02,.02,[.14,.14,.19]);
    for(let j=1;j<=5;j++){
      const v=.04+j*.15;
      panel(.05,.95,v-.047,v,.005,.028,[.086,.098,.127]);
      panel(.05,.95,v,v+.013,.028,.029,chrome);
      panel(.05,.95,v+.013,v+.052,.029,.005,[.225,.244,.29]);
    }
  }
}

// Decode the local frames submitted by wheels.js. Batch the unaffected
// triangles as before, and issue one cached GPU mesh per visible detail.
function detailRenderer(gl,compile,vao) {
  const meshes=new Map();
  let gear;
  const shader=compile(`
    in vec3 pos; in vec3 col; in float st;
    layout(location=3) in vec4 socket;
    layout(location=4) in vec3 tip;
    uniform mat4 frame;
    out vec3 rgb,local,viewPos;
    flat out int kind;
    void main(){
      kind=int(st); rgb=col; local=pos;
      vec3 p=pos;
      if(kind==9){
        vec3 axis=normalize(tip-socket.xyz);
        vec3 u=normalize(cross(axis,abs(axis.y)<.94?vec3(0,1,0):vec3(0,0,1)));
        vec3 v=cross(axis,u);
        p=mix(socket.xyz,tip,pos.z)+socket.w*(u*pos.x+v*pos.y);
      }
      if(kind==4) {
        // Project screen up into the wheel plane to cancel axle rotation.
        vec2 up=vec2(frame[1].y,frame[2].y);
        up/=max(length(up),.00001);
        p.yz=mat2(up,vec2(-up.y,up.x))*p.yz;
      }
      gl_Position=frame*vec4(p,1.);
      viewPos=vec3(gl_Position.xy,gl_Position.w);
    }`,`
    in vec3 rgb,local,viewPos; flat in int kind;
    uniform vec3 tint,haze; uniform float distanceFog;
    out vec4 o;
    void main(){
      vec3 n=normalize(cross(dFdx(viewPos),dFdy(viewPos)));
      float key=abs(dot(n,normalize(vec3(.38,.84,.42))));
      float spec=pow(abs(dot(n,normalize(vec3(.18,.41,.90)))),12.);
      vec3 c=rgb*(.65+.53*key);
      if(kind==1) {
        c*=mix(vec3(1),tint,.74);
        c+=rgb*(vec3(.56,.65,.96)*spec+.12*sin(26.*viewPos.y/max(.01,viewPos.z)));
      }
      if(kind==9){
        c+=rgb*(vec3(.36,.45,.70)*spec+.12*max(n.y,0.));
      }
      if(kind==2) {
        float a=atan(local.y,local.z);
        float tread=sin(96.*a+abs(local.x-.10)*94.);
        c*=1.+.24*smoothstep(.29,.31,length(local.yz))*tread;
        c+=vec3(.045,.045,.07)*spec;
      }
      if(kind==3)c*=.89+.11*cos(2350.*length(local.yz));
      if(kind==4)c+=vec3(.13,.016,.006);
      if(kind==5){
        vec2 uv=local.zy*85.;
        uv.x+=.5*mod(floor(uv.y),2.);
        c+=vec3(.10,.11,.14)*smoothstep(.32,.48,length(fract(uv)-.5));
      }
      if(kind==6){
        vec2 uv=vec2(local.x+.74*local.y,local.z-.87*local.y)*155.;
        vec2 footprint=fwidth(uv);
        float warp=step(2.,mod(floor(uv.x)+floor(uv.y),4.));
        float t=mix(uv.x,uv.y,warp);
        float thread=.72+.28*sin(3.14159*fract(t))+.055*sin(25.133*t);
        float visible=1.-smoothstep(.32,1.,max(footprint.x,footprint.y));
        float sheen=.5+.5*cos(5.*local.x+7.*local.z+viewPos.y*2.);
        c=rgb*(.8+.26*sheen)*mix(.94,thread*(.69+.7*warp),visible)
          +vec3(.08,.105,.15)*spec;
      }
      if(kind==7||kind==8){
        vec2 uv=(kind==7?local.xz:local.xy)*90.;
        float aa=1.-smoothstep(.3,.9,length(fwidth(uv)));
        uv.x+=.5*mod(floor(uv.y),2.);
        c+=vec3(.11,.13,.15)*mix(.42,smoothstep(.32,.46,length(fract(uv)-.5)),aa);
      }
      o=vec4(mix(c,haze,distanceFog),1.);
    }`);
  const loc=name=>gl.getUniformLocation(shader,name);
  const frame=loc('frame'),tint=loc('tint'),haze=loc('haze'),distanceFog=loc('distanceFog');
  function model(id,roof,wide,visor) {
    const key=id+':'+roof+':'+wide+':'+visor;
    if(meshes.has(key))return meshes.get(key);
    const geometry=detailMesh(id,roof,wide,visor), object=gl.createVertexArray();
    gl.bindVertexArray(object);gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER,geometry,gl.STATIC_DRAW);
    for(const [index,n,offset] of [[0,3,0],[1,1,24],[2,3,12]]) {
      gl.enableVertexAttribArray(index);gl.vertexAttribPointer(index,n,gl.FLOAT,false,28,offset);
    }
    const mesh={object,count:geometry.length/7};
    meshes.set(key,mesh);return mesh;
  }
  const matrix=new Float32Array(16);
  function draw(id,axes,vertices,bytes,paint,fog,p,options) {
    detailFrame(matrix,id,axes,vertices);
    const cfg=id>=262?options.get(frameKey(vertices,axes[0])):null;
    const info=bodyDetails.get(id);
    const visor=info&&(info.part===92||(info.part===93&&info.side))?options.get('visor'+info.vehicle):0;
    const mesh=model(id,cfg?.roof||0,!!cfg?.wide,visor||0);
    gl.bindVertexArray(mesh.object);gl.useProgram(shader);
    gl.uniformMatrix4fv(frame,false,matrix);
    gl.uniform3f(tint,(paint&255)/255,(paint>>8&255)/255,(paint>>16&255)/255);
    gl.uniform3f(haze,(fog&255)/255,(fog>>8&255)/255,(fog>>16&255)/255);
    gl.uniform1f(distanceFog,1-bytes[axes[0]*4+27]/255);
    gl.drawArrays(gl.TRIANGLES,0,mesh.count);
    const wheels=options.get(axes[0]);
    if(wheels){
      gear ||= gearRenderer(gl);
      gear(bodyDetails.get(id),wheels);
    }
    gl.bindVertexArray(vao);gl.useProgram(p);
  }
  return function submit(vertices,bytes,first,count,paint,fog,p,hd,options) {
    let start=first;
    const end=first+count;
    for(let i=first;i<end;i+=3) {
      const s=vertices[i*7+4];
      if(s > -680 || s < -960)continue;
      if(start<i)gl.drawArrays(gl.TRIANGLES,start,i-start);
      const id=Math.round(s+960),axes=[];
      // One of each pair of opposing windings survives the CPU cull.
      let j=i;
      while(j<end && vertices[7*j+4]===s) {
        if(j!==i && vertices[7*j+5]<4)break;
        for(let v=j;v<j+3;v++){
          const axis=vertices[v*7+5]%4;
          if(Number.isInteger(axis)&&axis>=0&&axis<4)axes[axis]=v*7;
        }
        j+=3;
        if(axes.length===4 && axes.includes(undefined)===false)break;
      }
      if(axes.length===4 && !axes.includes(undefined) && (id<9 || (bodyDetails.has(id) &&
          (hd || bodyDetails.get(id).vehicle>=27) && (id>=40 || bodyDetails.get(id).part<57))))
        draw(id,axes,vertices,bytes,paint,fog,p,options);
      start=j;i=j-3;
    }
    if(start<end)gl.drawArrays(gl.TRIANGLES,start,end-start);
  };
}
