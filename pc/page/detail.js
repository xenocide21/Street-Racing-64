'use strict';
// Mesh positions in metres. Keep circular profiles and planar spokes in
// floating point until projection, including the recessed barrel and brake.
function detailMesh(id,roof=0,wide=false,visor=0) {
  const data=[], tau=2*Math.PI;
  function vertex(p,color,kind){data.push(...p,...color,kind);}
  function tri(a,b,c,color,kind) {
    for(const p of [a,b,c])vertex(p,color,kind);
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
    if(info.pod!==undefined){
      mirrorGlass(info.vehicle,info.pod,vertex,quad,solid);
      return new Float32Array(data);
    }
    if(info.lens!==undefined){
      fitLights(info,vertex,quad);
      return new Float32Array(data);
    }
    if(info.part>=57&&info.part<=59)return new Float32Array();
    if(id>=280||id>=40&&id<100){
      showInterior(info,tools);
      if(visor)windowVisor(info.vehicle,visor,tools,info.part===92?0:info.side,info.part===92);
    }
    else if(id<100)aero(info,tools);
    else {
      if(!info.kit){cockpit(info,roof,tools);chassis(info,tools);nameplate(info,vertex);}
      if(info.vehicle>=27){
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
  const [name]=cabins[vehicle];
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
      const layers=[[-.028,-.011],[-.028,.009],[-.022,.017],[-.014,.019],[.009,.011],[.023,-.02]];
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
    uniform sampler2D coachSheet,street; uniform bool hasStreet; uniform vec4 lampState;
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
      if(kind==10||kind==11){
        vec2 uv=(kind==10?local.xz:local.xy)*144.;
        float fade=1.-smoothstep(.32,.86,length(fwidth(uv)));
        uv.x+=.5*mod(floor(uv.y),2.);
        c*=1.-.44*fade*(1.-smoothstep(.09,.22,length(fract(uv)-.5)));
        c+=vec3(.057,.042,.038)*spec;
      }
      if(kind==7||kind==8){
        vec2 uv=(kind==7?local.xz:local.xy)*90.;
        float aa=1.-smoothstep(.3,.9,length(fwidth(uv)));
        uv.x+=.5*mod(floor(uv.y),2.);
        c+=vec3(.11,.13,.15)*mix(.42,smoothstep(.32,.46,length(fract(uv)-.5)),aa);
      }
      if(kind==12){
        vec4 badge=texture(coachSheet,rgb.xy);
        if(badge.a<.36)discard;
        c=badge.rgb*(.84+.27*key)+.13*spec;
      }
      if(kind==23){
        vec2 uv=rgb.xy;
        vec3 ray=reflect(normalize(viewPos),n);
        // Reuse the live, vertically inverted city pass. Mirror horizontally
        // and offset the fields of view toward opposite shoulders.
        vec2 q=vec2(.5-.19*sign(local.x)+.243*uv.x,.49-.18*uv.y)+.17*ray.xy;
        vec3 city=hasStreet?texture(street,clamp(q,.005,.995)).rgb:vec3(.18,.23,.33);
        float edge=smoothstep(.77,1.,length(uv));
        c=(city.bgr*.12+city*.87+vec3(.14,.19,.23)+.10*uv.y)*(1.-.55*edge);
        c+=.23*exp(-18.*abs(uv.y-.23*uv.x-ray.y));
        if(rgb.z>.5)c=c*.43+vec3(.03,.12,.22)*(1.-edge);
      }
      if(kind==28||kind==29){
        bool rear=kind==29;
        vec2 d=vec2(max(0.,abs(rgb.x)-rgb.z*.72)/(1.-rgb.z*.72),rgb.y);
        float spill=exp(-5.*dot(d,d))+.45*exp(-26.*dot(d,d));
        vec3 hue=rear?vec3(1.,.034,.018):lampState.rgb;
        float power=rear?.28+.42*lampState.a:.55;
        o=vec4(hue*power*spill*(1.-distanceFog),0.);
        return;
      }
      if(kind>=13&&kind!=23){
        bool rear=(kind>=18&&kind<=22)||kind>=26;
        int style=kind>=24?0:(kind-13)%5;
        float u=rgb.x,v=rgb.y,aspect=clamp(abs(rgb.z),.55,9.);
        float aa=clamp(fwidth(v)*.65,.009,.12);
        float edge=min(min(u,rgb.z<0.?1.-u:1.22-u)*aspect,min(v,1.-v));
        float glass=smoothstep(.03,.055,edge);
        float scale=min(1.,aspect*.54);
        float center=style==2?.45:.265;
        float dx=style==2?abs(u-center):abs(abs(u-.5)-(.5-center));
        float r=length(vec2(dx*aspect,v-.53))/scale;
        float rim=1.-smoothstep(.024,.046+aa,abs(r-.302));
        float core=1.-smoothstep(.19,.26+aa,r);
        float run=1.-smoothstep(.027,.053+aa,abs(v-.155-.36*max(0.,u-.72)));
        float cell=1.-smoothstep(.385,.448+aa,abs(fract(u*6.)-.5));
        float stripe=1.-smoothstep(.105,.14+aa,abs(v-.56));
        float mask=1.-smoothstep(.24,.33+aa,abs(v-.54));
        float mainBeam=core;
        if(style==0){
          bool single=kind==24||kind==26;
          float lensX=single?u-.5:abs(u-.5)-.235;
          float oval=length(vec2(lensX*(single?1.04:2.15),v-.51));
          float bowl=1.-smoothstep(.285,.355+aa,oval);
          float ring=1.-smoothstep(.022,.044+aa,abs(oval-.283));
          mainBeam=bowl*(.33+.67*exp(-45.*oval*oval))+.5*ring;
          run=.62*ring;
          if(kind==30){
            // Five vertical reflectors inside the Tempesta's stock housing.
            float rib=abs(fract(5.*u+.14*abs(v-.5))-.5);
            float slot=1.-smoothstep(.25,.37+aa,rib);
            mainBeam=slot*mask;
            run=slot*(1.-smoothstep(.32,.43+aa,abs(v-.5)));
          }
          if(kind==25||kind==27){
            mainBeam=mask*(.65+.35*cell);
            run=1.-smoothstep(.025,.055+aa,abs(v-.18));
          }
        }
        if(style==1){
          mainBeam=max(core,.8*rim);
          run=.52*rim;
        }
        if(style==2){
          float fin=step(.68,u)*step(.22,v)*step(v,.78);
          run=max(run,fin*step(.45,fract((u-.12*v)*15.)));
        }
        if(style==3){mainBeam=stripe;run=max(run,1.-smoothstep(.03,.06+aa,abs(v-.81)));}
        if(style==4){
          mainBeam=rear?cell*mask:core*.14;
          run=rear?run:1.25*rim;
        }
        if(u>1.){mainBeam=0.;run=stripe*.65;}
        float prisms=.93+.07*cos(136.*v)*max(0.,1.-aa*16.);
        vec3 lens=rear?vec3(.33,.016,.028):vec3(.085,.108,.152);
        if(style==2&&rear)lens=vec3(.31,.28,.30);
        vec3 light=rear?vec3(1.,.032,.016):lampState.rgb;
        if(!rear&&u>1.)light=vec3(1.,.38,.025);
        float drive=rear?.57+lampState.a*1.9:1.62;
        c=lens*(.52+.52*v)+vec3(.18,.22,.28)*spec;
        if(style==1||style==2||(!rear&&style==4))c+=vec3(.39,.43,.51)*rim;
        c+=light*(mainBeam*drive+.85*run)*prisms;
        if(rear)c+=lampState.a*mainBeam*vec3(.14,.27,.17);
        c=mix(vec3(.03,.035,.056),c,glass)+.21*exp(-abs(edge-.061)*100.);
        c+=.14*exp(-abs(v-.87)*24.);
      }
      o=vec4(mix(c,haze,distanceFog),1.);
    }`);
  const loc=name=>gl.getUniformLocation(shader,name);
  const frame=loc('frame'),tint=loc('tint'),haze=loc('haze'),distanceFog=loc('distanceFog');
  const street=loc('street'),hasStreet=loc('hasStreet');
  const lamps=loc('lampState'),sheet=gl.createTexture();
  gl.activeTexture(gl.TEXTURE2);gl.bindTexture(gl.TEXTURE_2D,sheet);
  gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,gl.RGBA,gl.UNSIGNED_BYTE,coachAtlas());
  gl.generateMipmap(gl.TEXTURE_2D);gl.activeTexture(gl.TEXTURE0);
  const sheetLoc=loc('coachSheet');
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
  function draw(id,{m,key,frame:group},bytes,paint,fog,p,options) {
    matrix.set(m);
    const tyre=id<9&&options.get('tyre'+key);
    if(tyre)for(let j=0;j<4;j++){
      matrix[12+j]-=matrix[j]*tyre.shift;
      matrix[j]*=tyre.size;
    }
    const cfg=id>=100&&id<280?options.get(group):null;
    const info=bodyDetails.get(id);
    const visor=info&&(info.part===92||(info.part===93&&info.side))?options.get('visor'+info.vehicle):0;
    const mesh=model(id,cfg?.roof||0,!!cfg?.wide,visor||0);
    gl.bindVertexArray(mesh.object);gl.useProgram(shader);
    gl.activeTexture(gl.TEXTURE2);gl.bindTexture(gl.TEXTURE_2D,sheet);gl.activeTexture(gl.TEXTURE0);
    gl.uniform1i(sheetLoc,2);
    const scene=options.get('scene');
    gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,scene||sheet);gl.activeTexture(gl.TEXTURE0);
    gl.uniform1i(street,3);gl.uniform1i(hasStreet,!!scene);
    const light=options.get('lamp'+group);
    gl.uniform4f(lamps,...(light||[1,.94,.82,0]));
    gl.uniformMatrix4fv(frame,false,matrix);
    gl.uniform3f(tint,(paint&255)/255,(paint>>8&255)/255,(paint>>16&255)/255);
    gl.uniform3f(haze,(fog&255)/255,(fog>>8&255)/255,(fog>>16&255)/255);
    gl.uniform1f(distanceFog,1-bytes[key*4+27]/255);
    const spill=info?.lens!==undefined?12:0;
    gl.drawArrays(gl.TRIANGLES,0,mesh.count-spill);
    if(spill){
      gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE);gl.depthMask(false);
      gl.drawArrays(gl.TRIANGLES,mesh.count-spill,spill);
      gl.depthMask(true);gl.disable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
    }
    const wheels=id>=100&&id<280&&!info.kit&&options.get(key);
    if(wheels){
      gear ||= gearRenderer(gl);
      gear(bodyDetails.get(id),wheels);
    }
    gl.bindVertexArray(vao);gl.useProgram(p);
  }
  return function submit(frames,bytes,first,count,paint,fog,p,hd,options) {
    let start=first;
    const end=first+count;
    for(let i=first;i<end;){
      const marker=frames.get(i);
      if(!marker){i+=3;continue;}
      if(start<i)gl.drawArrays(gl.TRIANGLES,start,i-start);
      const {id,m,reflected}=marker;
      if(reflected){
        for(const part of reflected)draw(part,marker,bytes,paint,fog,p,options);
      }else if(m&&id<943&&(id<9||bodyDetails.has(id)&&(hd||id<523||id>=823)
          &&(hd||!bodyDetails.get(id).kit||bodyDetails.get(id).vehicle>=27))){
        draw(id,marker,bytes,paint,fog,p,options);
      }
      start=i=marker.end;
    }
    if(start<end)gl.drawArrays(gl.TRIANGLES,start,end-start);
  };
}

// Map the original fitted lens strips (including the wrapped corners)
// onto a raised optical face with a return around each exposed edge.
function fitLights({vehicle,lens,lenses},vertex,quad){
  const rear=lens>=5,dir=rear?-1:1,faces=lenses[+rear],verts=faces.flat();
  const low=Math.min(...verts.map(p=>p[1])),high=Math.max(...verts.map(p=>p[1]));
  const end=Math.max(...verts.map(p=>dir*p[2]));
  const wrap=verts.some(p=>dir*p[2]!==end);
  const levels=new Map(),edges=new Map();
  for(const [x,y,z] of verts){
    if(!levels.has(y))levels.set(y,[]);
    if(z*dir===end)levels.get(y).push(Math.abs(x));
  }
  function face([x,y,z]){
    const around=dir*z!==end;
    return [x+(around?Math.sign(x)*.006:0),y,z+(around?0:dir*.009)];
  }
  const uv=([x,y,z])=>{
    const row=levels.get(y),a=Math.min(...row),b=Math.max(...row);
    return [dir*z===end?(Math.abs(x)-a)/Math.max(.001,b-a):1.22,
      (y-low)/(high-low),(wrap?1:-1)*(b-a)/(high-low)];
  };
  // Factory lenses keep the single, twin and bar layouts in gen_car.py.
  let kind=13+lens;
  if(lens===0){
    if([10,14,16,19,21,23].includes(vehicle))kind=24;
    if([11,13,15,18,20,22,24,25,26,27,29].includes(vehicle))kind=25;
  }
  if(lens===5&&vehicle>=10)kind=[12,13,14,19,21,23,24,25,29].includes(vehicle)?27:26;
  if(lens===5&&cabins[vehicle][0]==='TEMPESTA')kind=30;
  for(const [a,b,c,d] of faces){
    for(const p of [a,b,c,c,b,d])vertex(face(p),uv(p),kind);
    for(const [p,q] of [[a,b],[b,d],[d,c],[c,a]]){
      const key=[p.join(),q.join()].sort().join('/');
      if(edges.has(key))edges.delete(key);else edges.set(key,[p,q]);
    }
  }
  for(const [a,b] of edges.values())quad(a,b,face(b),face(a),[.073,.083,.109]);
  // A soft, depth-tested spill on the same plane as the fitted lens.
  const xs=verts.filter(p=>p[2]*dir===end).map(p=>Math.abs(p[0]));
  const l=Math.min(...xs),r=Math.max(...xs),pad=rear?.15:.24;
  for(const side of [-1,1])for(const [u,v] of [[-1,-1],[1,-1],[1,1],[-1,-1],[1,1],[-1,1]]){
    vertex([side*((l+r)/2+u*((r-l)/2+pad)),(low+high)/2+v*((high-low)/2+pad),dir*(end+.021)],
      [u,v,(r-l)/(r-l+2*pad)],rear?29:28);
  }
}

function nameplate({vehicle,plate,lenses},vertex){
  const [top,z]=plate;
  const tail=lenses[1].flat();
  const across=Math.min(...tail.map(p=>Math.abs(p[0])))<.23;
  // A full-width bar can leave less than a badge height above the plate.
  const space=Math.min(...tail.map(p=>p[1]))-top;
  const base=across&&space<.083?top-.199:top+.014;
  const half=vehicle===9?.165:.219;
  for(const [u,v] of [[0,0],[1,0],[1,1],[0,0],[1,1],[0,1]]){
    const p=[(1-2*u)*half,base+(1-v)*half*.25,z+.003];
    vertex(p,[(vehicle%2*1024+2+1020*u)/2048,(Math.floor(vehicle/2)*128+2+124*v)/3072,0],12);
  }
}

function mirrorGlass(vehicle,style,vertex,quad,solid){
  const rubber=[.036,.043,.063],bevel=[.23,.27,.32];
  for(const side of [-1,1]){
    const {at,X,Y,Z,w,y,big}=mirrorProfile(vehicle,style,side);
    const arm=(z,s)=>[[w-.057,y-.024],[w+.012,y-.023],[X-.009,Y-.024*big],
      [X+.006,Y+.006],[w-.036,y+.049]].map(([x,h])=>[side*x,h,Z+z+s*(X-x)]);
    solid(arm(.023,.22),arm(.069,.37),rubber,style===2?6:0);
    const layers=[[1.04,.14],[1.035,-.04],[.95,-.088],[.855,-.088],[.82,-.02]];
    const colors=[rubber,rubber,bevel,rubber];
    for(let i=0;i<48;i++){
      const t=i*Math.PI/24,u=(i+1)*Math.PI/24;
      for(let j=0;j<4;j++){
        const a=layers[j],b=layers[j+1];
        quad(at(t,...a),at(u,...a),at(u,...b),at(t,...b),colors[j]);
      }
      for(const [angle,r] of [[t,0],[t,1],[u,1]])
        vertex(at(angle,.82*r,r?-.02:-.052),[side*r*Math.cos(angle),r*Math.sin(angle),Number(style===3)],23);
    }
  }
}
