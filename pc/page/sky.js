'use strict';
// One turn of the distant city. Draw at native panorama resolution once,
// with mipmaps for the windows seen at driving speed.
function distantCity(width,random){
  const canvas=document.createElement('canvas');
  canvas.width=width;canvas.height=width/16;
  const g=canvas.getContext('2d');
  g.scale(width/8192,width/8192);
  const pick=a=>a[Math.floor(random()*a.length)];
  const rect=(x,y,w,h,c)=>{g.fillStyle=c;g.fillRect(x,y,w,h);};
  function light(x,y,r,c){
    const h=g.createRadialGradient(x,y,0,x,y,r);
    h.addColorStop(0,c);h.addColorStop(1,c.slice(0,7)+'00');
    rect(x-r,y-r,2*r,2*r,h);
  }
  for(let layer=0;layer<3;layer++){
    const unit=2.6+layer*1.55;
    for(let x=-62;x<8192;){
      const cols=5+Math.floor(random()*10),w=cols*unit;
      const density=.51+.19*Math.cos(x*Math.PI/512)+.14*Math.sin(x*Math.PI/1024)+.12*Math.cos(x*Math.PI/256);
      const floors=Math.floor((8+(random()**2)*[84,44,18][layer]*density)*1.18);
      const h=Math.min(411,floors*unit*1.3),y=512-h;
      const edge=pick(['#55daff','#ffa877','#d4e6ff','#6386ff','#ec608d']);
      const side=x+w*(.16+.30*random()),glass=random()<.54;
      const face=g.createLinearGradient(x,y,x+w,y);
      face.addColorStop(0,glass?'#354566':'#282537');
      face.addColorStop(.72,glass?'#131a30':'#191726');
      face.addColorStop(1,'#282740');
      rect(x,y,w,h,face);
      rect(x,y,side-x,h,'#080b1ca8');
      rect(side,y,1,h,'#b4dfff47');
      rect(x,y,w,1,'#a9b6d588');
      const warm=random()<.53;
      for(let j=0;j<floors;j++){
        const Y=y+unit*(.29+1.3*j),row=random();
        const tint=warm?pick(['#ffe7c1','#ffa970','#ffe0a6']):pick(['#96d7ff','#c0caff','#e5faff']);
        for(let i=0;i<cols;i++){
          const X=x+i*unit+.43;
          const lit=random()<(row>.86?.91:row>.48?.36:.09);
          if(!lit && layer===0)continue;
          g.globalAlpha=lit?(.42+random()*.58)*(X<side?.71:1):.4;
          rect(X,Y,unit*(glass?.87:.64),unit*(glass?.83:.65),lit?tint:'#060919');
          if(lit&&layer>0)rect(X,Y,unit*.7,.68,'#ffffff');
        }
        g.globalAlpha=1;
        if(j%12===1&&glass)rect(x,Y-1.6,w,1.35,'#05081aa6');
      }
      if(h>112&&random()<.55){
        rect(side,y+2,x+w-side,1.8,edge);
        if(random()<.55)rect(side,y+2,1.3,h*.86,edge+'bb');
        light(side,y+2,17,edge+'88');
      }
      for(let j=0;j<4;j++){
        const lift=2+random()*unit*2;
        rect(x+random()*w*.72,y-lift,w*.24,lift,'#191d32');
      }
      if(h>154&&random()<.52){
        const top=y-w*(.2+random()*.33);
        rect(x+w*.21,top,w*.57,y-top,'#1b2136');
        for(let i=0;i<5;i++)rect(x+w*(.23+i*.115),top,1,y-top,edge+'9e');
        rect(x+w*.21,top,w*.57,1.4,edge);
        const tip=top-12-random()*39;
        rect(x+w*.5,tip,1.5,top-tip,'#272538');
        light(x+w*.5,tip,11,'#ff3522be');
        rect(x+w*.5-1,tip,2.6,2.6,'#ff9285');
      }
      rect(x,y,w,h,['#50487693','#3b385946','#221c381c'][layer]);
      x+=w*(.73+random()*.56);
    }
  }
  for(let j=0;j<250;j++){
    const x=random()*8192,y=512-random()*22;
    light(x,y,15+random()*43,pick(['#ff8b5340','#8e8bff47','#fc679637']));
    rect(x,y,4,1.5,'#ffcf8e');
  }
  return canvas;
}

function nightHorizon(gl,compile,quad){
  let seed=783991;
  const rand=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
  const program=compile(quad,skyFragment);
  const loc=name=>gl.getUniformLocation(program,name);
  gl.useProgram(program);
  function texture(unit,name,source){
    gl.activeTexture(gl.TEXTURE0+unit);
    const t=gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D,t);
    if(unit===2)gl.texImage2D(gl.TEXTURE_2D,0,gl.R8,512,512,0,gl.RED,gl.UNSIGNED_BYTE,source);
    else gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA8,gl.RGBA,gl.UNSIGNED_BYTE,source);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
    if(unit===3)gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
    gl.generateMipmap(gl.TEXTURE_2D);
    gl.uniform1i(loc(name),unit);
    return t;
  }
  const field=texture(2,'field',Uint8Array.from({length:512*512},()=>rand()*256));
  const city=texture(3,'city',distantCity(Math.min(8192,gl.getParameter(gl.MAX_TEXTURE_SIZE)),rand));
  const camera=loc('camera'),clock=loc('clock');
  let yaw,moon;
  return (v,i,wide)=>{
    // In render.c each skyline tile spans pi/4 radians, with a 0.4% overlap.
    // Recover the camera pan from its left edge and unwrap alternating tiles.
    const f=(v[i+7]-v[i])*160*wide/(Math.PI*.251);
    const angle=v[i+4]*Math.PI/512-v[i]*160*wide/f;
    const hy=(1-v[i+1])*120+48;
    if(yaw===undefined)moon=angle+.39;
    yaw=angle+Math.round(((yaw??angle)-angle)/(Math.PI/2))*Math.PI/2;
    gl.useProgram(program);
    gl.activeTexture(gl.TEXTURE2);gl.bindTexture(gl.TEXTURE_2D,field);
    gl.activeTexture(gl.TEXTURE3);gl.bindTexture(gl.TEXTURE_2D,city);
    gl.activeTexture(gl.TEXTURE0);
    gl.uniform4f(camera,yaw,hy,f,wide);
    gl.uniform2f(clock,performance.now()*.001,moon);
    gl.drawArrays(gl.TRIANGLES,0,3);
  };
}

const skyFragment=`
in vec2 at;
out vec4 o;
uniform vec4 camera;
uniform vec2 clock;
uniform sampler2D field,city;
const float tau=6.283185307;
float noise2(vec2 p){return texture(field,(p+.5)/512.).r;}
float mist(vec2 p){
  mat2 turn=mat2(1.62,1.23,-1.23,1.62);
  float s=0.,a=.45;
  for(int i=0;i<8;i++){
    s+=a*noise2(p);
    p=turn*p+11.5;
    a*=.55;
  }
  return s;
}
vec3 stars(vec2 p,float scale){
  vec2 t=p*scale;
  vec2 tile=floor(t);
  vec2 hash=textureLod(field,(tile+.5)/512.,0.).rr;
  hash.y=textureLod(field,(tile+45.5)/512.,0.).r;
  float power=textureLod(field,(tile+93.5)/512.,0.).r;
  vec2 d=fract(t)-(.14+.72*hash);
  float pixel=clamp(length(fwidth(t))*.47,.023,.18);
  float r=dot(d,d)/(pixel*pixel);
  float glow=exp(-r)+.087*exp(-.084*r);
  return mix(vec3(.64,.78,1.),vec3(1.,.88,.73),hash.y)*glow*pow(power,19.)*(.86+.14*sin(clock.x*1.7+987.*hash.x));
}
void main(){
  vec2 px=vec2((at.x-.5)*320.*camera.w,camera.y-240.*(1.-at.y));
  float f=camera.z;
  float side=atan(px.x/f),az=camera.x+side;
  float alt=atan(abs(px.y)/length(vec2(f,px.x)));
  vec3 ray=vec3(cos(az)*cos(alt),sin(alt),sin(az)*cos(alt));
  float height=ray.y;
  float haze=exp(-height*5.);
  vec3 sky=mix(vec3(.014,.029,.091),vec3(.224,.256,.48),exp(-height*3.5));
  sky+=vec3(.34,.089,.135)*haze;
  vec2 wind=clock.x*vec2(.047,.017);
  vec2 p=ray.xz/(height+.085);
  float cirrus=mist(p*vec2(1.8,4.6)+wind*.34+34.);
  sky+=vec3(.135,.10,.19)*smoothstep(.48,.78,cirrus)*(1.-haze);
  vec2 dome=ray.xz/(1.+height);
  sky+=(stars(dome,94.)*.98+stars(dome+4.8,178.)*.46)*smoothstep(.04,.32,height);
  float ma=clock.y,el=.32;
  vec3 moon=vec3(cos(ma)*cos(el),sin(el),sin(ma)*cos(el));
  float distanceToMoon=length(ray-moon);
  float halo=exp(-distanceToMoon*5.);
  sky+=vec3(.28,.46,.62)*halo+vec3(.53,.62,.67)*exp(-distanceToMoon*27.);
  vec2 uv;
  vec2 center=vec2(tan(ma-camera.x),tan(el)/max(.001,cos(ma-camera.x)));
  vec2 lunar=(vec2(px.x,abs(px.y))/f-center)/.043;
  float r=dot(ray,moon)>.8?length(lunar):100.;
  uv=lunar;
  float disc=1.-smoothstep(.98,1.02,r);
  if(r<1.03){
    float z=sqrt(max(0.,1.-dot(uv,uv)));
    vec2 q=uv*(1.24-.24*z);
    float maria=mist(q*3.3+57.);
    float rock=noise2(q*49.+12.);
    float light=.86+.19*z-.32*smoothstep(.48,.68,maria)+.15*(rock-.5)+.10*uv.x;
    sky=mix(sky,vec3(.965,.974,1.)*light,disc);
  }
  // Wind shears the cloud layers at different speeds. Probe the field
  // towards the light for bright edges and shaded interiors.
  vec2 pos=p*2.65+wind;
  pos+=vec2(noise2(pos*.65),noise2(pos*.55+8.))*.95;
  float density=mist(pos);
  float toward=mist(pos+normalize(moon.xz/(moon.y+.085)-p+vec2(.0001))*.29);
  float edge=clamp((density-toward)*3.9,0.,1.);
  float cover=smoothstep(.435,.64,density-.145*halo);
  vec3 cloud=mix(vec3(.172,.202,.327),vec3(.038,.046,.108),smoothstep(.46,.76,density));
  cloud+=vec3(.27,.115,.17)*haze;
  cloud+=vec3(.23,.32,.45)*(edge*.54+halo*(1.4+edge*2.));
  sky=mix(sky,cloud,cover*.96);
  sky+=vec3(.19,.089,.074)*exp(-height*12.);
  float a=(camera.x+px.x/f)/tau;
  vec2 town=vec2(a,1.-abs(px.y)/f*2.55);
  vec4 blocks=textureGrad(city,town,dFdx(town),dFdy(town));
  sky=mix(sky,blocks.rgb,blocks.a*smoothstep(-.012,.012,town.y));
  if(px.y<0.)sky*=vec3(.46,.45,.61)*exp(px.y*.007);
  sky+=(fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))))-.5)/255.;
  o=vec4(sky,1.);
}`;
