'use strict';
const $=id=>document.getElementById(id), cv=$('view');
const gl=cv.getContext('webgl',{antialias:true});
if(!gl){$('start').textContent='This game needs WebGL, which this browser has turned off.';throw new Error('no webgl');}
const VS=`attribute vec3 p,n,c;attribute float m;uniform mat4 vp;uniform vec3 off,scl,wind;uniform float yaw,windTime;uniform vec2 rot;
varying vec3 vc,wp,nm;varying float mt;
vec3 turn(vec3 q){float s=sin(rot.x),k=cos(rot.x);q=vec3(q.x,q.y*k-q.z*s,q.y*s+q.z*k);s=sin(rot.y);k=cos(rot.y);q=vec3(q.x*k-q.y*s,q.x*s+q.y*k,q.z);
s=sin(yaw);k=cos(yaw);return vec3(q.x*k+q.z*s,q.y,-q.x*s+q.z*k);}
void main(){
 vec3 local=p*scl;
 // Materials 6 and 7 are foliage and trunks in the static vegetation chunks.
 if(m>5.5&&m<7.5){
  float h=clamp(local.y/9.,0.,1.);
  float phase=windTime*1.45+local.x*.035+local.z*.029;
  float gust=sin(phase)*.65+sin(phase*.47+1.2)*.35;
  float strength=clamp(length(wind.xz)*.075,0.,.55);
  float factor=m<6.5?1.0:.34;
  float bend=h*h*gust*strength*factor;
  local.x+=wind.x*bend*.18;
  local.z+=wind.z*bend*.18;
 }
 wp=turn(local)+off;nm=turn(n);vc=c;mt=m;gl_Position=vp*vec4(wp,1.);
}`;
const FS=`#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec3 vc,wp,nm;varying float mt;uniform vec3 eye,sun,sky;uniform float day,lightning,wetness;
void main(){vec3 N=normalize(nm);float d=max(dot(N,sun),0.);
vec3 light=vec3(.22,.25,.38)+day*(vec3(.30,.30,.30)+.12*N.y+d*vec3(.55,.48,.36))+vec3(lightning*.72);vec3 col=vc*light;float night=1.-day;
if(mt>.5&&mt<1.5&&abs(N.y)<.5){float u=abs(N.x)>.5?wp.z:wp.x;vec2 g=vec2(u/2.4,wp.y/3.2),f=fract(g),id=floor(g);
 if(f.x>.1&&f.x<.9&&f.y>.22&&f.y<.86){float h=fract(sin(dot(id,vec2(12.99,78.23))+vc.r*31.)*4375.85);
  vec3 glass=mix(vec3(.10,.14,.24),sky,.25+.35*f.y)*(.5+.5*day);col=mix(glass,vec3(1.,.85,.5),step(.55,h)*smoothstep(.2,.8,night));}}
if(mt>1.5&&mt<2.5)col=mix(col,vc*1.5,smoothstep(.15,.65,night));
if(mt>4.5&&mt<5.5&&N.y>.5){
 vec3 V=normalize(eye-wp),H=normalize(V+sun);
 float spec=pow(max(dot(N,H),0.),24.);
 col=mix(col,col*.48,clamp(wetness,0.,1.))+vec3(.34,.42,.5)*spec*wetness;
}
if(mt>3.5&&mt<4.5){
 vec3 V=normalize(eye-wp),H=normalize(V+sun);
 float fresnel=pow(1.-max(dot(N,V),0.),3.);
 float spec=pow(max(dot(N,H),0.),42.);
 vec3 water=mix(vc,vec3(.09,.34,.43),.25+fresnel*.42);
 col=water*light+vec3(.72,.86,.94)*spec*.95+vec3(.10,.19,.23)*fresnel;
 gl_FragColor=vec4(col,1.);return;
}
if(mt>2.5&&mt<3.5){gl_FragColor=vec4(vc,1.);return;}
float fog=clamp((distance(wp,eye)-140.)/380.,0.,1.);gl_FragColor=vec4(mix(col,sky,fog),1.);}`;
const prog=gl.createProgram();
for(const [t,src] of [[gl.VERTEX_SHADER,VS],[gl.FRAGMENT_SHADER,FS]]){const s=gl.createShader(t);gl.shaderSource(s,src);gl.compileShader(s);if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))console.error(gl.getShaderInfoLog(s));gl.attachShader(prog,s);}
gl.linkProgram(prog);if(!gl.getProgramParameter(prog,gl.LINK_STATUS))console.error(gl.getProgramInfoLog(prog));gl.useProgram(prog);
const A=['p','n','c','m'].map(a=>gl.getAttribLocation(prog,a));
const U={};for(const u of ['vp','off','scl','yaw','rot','eye','sun','sky','day','lightning','wetness','wind','windTime'])U[u]=gl.getUniformLocation(prog,u);
A.forEach(l=>gl.enableVertexAttribArray(l));
const rgb=h=>[(h>>16&255)/255,(h>>8&255)/255,(h&255)/255];

// ---------- shapes (each pushes triangles into array a) ----------
function tri(a,p,q,r,c,m,o){const u=[q[0]-p[0],q[1]-p[1],q[2]-p[2]],v=[r[0]-p[0],r[1]-p[1],r[2]-p[2]];
 let n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];const l=Math.hypot(...n)||1;n=n.map(x=>x/l);
 if(o&&n[0]*(p[0]-o[0])+n[1]*(p[1]-o[1])+n[2]*(p[2]-o[2])<0)n=n.map(x=>-x);
 for(const s of [p,q,r])a.push(s[0],s[1],s[2],n[0],n[1],n[2],c[0],c[1],c[2],m);}
const quad=(a,p,q,r,s,c,m,o)=>{tri(a,p,q,r,c,m,o);tri(a,p,r,s,c,m,o);};
function box(a,x,y,z,w,h,d,col,m=0){const c=rgb(col),o=[x,y,z],P=(i,j,k)=>[x+i*w/2,y+j*h/2,z+k*d/2];
 for(const s of [-1,1]){quad(a,P(s,-1,-1),P(s,1,-1),P(s,1,1),P(s,-1,1),c,m,o);quad(a,P(-1,s,-1),P(1,s,-1),P(1,s,1),P(-1,s,1),c,m,o);quad(a,P(-1,-1,s),P(1,-1,s),P(1,1,s),P(-1,1,s),c,m,o);}}
// tapered cylinder along an axis (0=x,1=y,2=z); r1 at the low end, r2 at the high end
function cyl(a,x,y,z,r1,r2,h,col,seg=8,axis=1,m=0){const c=rgb(col),o=[x,y,z];
 const P=(t,r,e)=>{const q=[x,y,z];q[axis]+=e*h/2;q[(axis+1)%3]+=Math.cos(t)*r;q[(axis+2)%3]+=Math.sin(t)*r;return q;};
 const cap=e=>{const q=[x,y,z];q[axis]+=e*h/2;return q;};
 for(let i=0;i<seg;i++){const t=i/seg*6.2832,u=(i+1)/seg*6.2832;quad(a,P(t,r1,-1),P(u,r1,-1),P(u,r2,1),P(t,r2,1),c,m,o);
  if(r1)tri(a,cap(-1),P(t,r1,-1),P(u,r1,-1),c,m,o);if(r2)tri(a,cap(1),P(t,r2,1),P(u,r2,1),c,m,o);}}
function ball(a,x,y,z,rx,ry,rz,col,seg=8,m=0){const c=rgb(col),o=[x,y,z],V=Math.max(4,seg*.75|0);
 const P=(i,j)=>{const t=i/seg*6.2832,f=j/V*3.1416;return[x+rx*Math.sin(f)*Math.cos(t),y-ry*Math.cos(f),z+rz*Math.sin(f)*Math.sin(t)];};
 for(let i=0;i<seg;i++)for(let j=0;j<V;j++)quad(a,P(i,j),P(i+1,j),P(i+1,j+1),P(i,j+1),c,m,o);}
// convex side profile [z,y] extruded across width w
function slab(a,x,y,z,pts,w,col,m=0){const c=rgb(col),n=pts.length,P=(i,s)=>[x+s*w/2,y+pts[i][1],z+pts[i][0]];
 const mid=[x,y+pts.reduce((t,p)=>t+p[1],0)/n,z+pts.reduce((t,p)=>t+p[0],0)/n];
 for(let i=0;i<n;i++)quad(a,P(i,-1),P(i,1),P((i+1)%n,1),P((i+1)%n,-1),c,m,mid);
 for(const s of [-1,1])for(let i=1;i<n-1;i++)tri(a,P(0,s),P(i,s),P(i+1,s),c,m,mid);}
function mesh(a){const b=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(a),gl.STATIC_DRAW);return{b,n:a.length/10};}
function dynamicMesh(a){const b=gl.createBuffer(),data=new Float32Array(a);gl.bindBuffer(gl.ARRAY_BUFFER,b);gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW);return{b,n:a.length/10,capacity:data.length,dynamic:true};}
function updateDynamicMesh(me,a){if(!me||!me.dynamic)throw new Error('Expected a dynamic mesh');const data=new Float32Array(a);gl.bindBuffer(gl.ARRAY_BUFFER,me.b);if(data.length!==me.capacity){gl.bufferData(gl.ARRAY_BUFFER,data,gl.DYNAMIC_DRAW);me.capacity=data.length;}else gl.bufferSubData(gl.ARRAY_BUFFER,0,data);me.n=data.length/10;}
function draw(me,x,y,z,yaw=0,pitch=0,roll=0,s=1){gl.bindBuffer(gl.ARRAY_BUFFER,me.b);
 gl.vertexAttribPointer(A[0],3,gl.FLOAT,false,40,0);gl.vertexAttribPointer(A[1],3,gl.FLOAT,false,40,12);gl.vertexAttribPointer(A[2],3,gl.FLOAT,false,40,24);gl.vertexAttribPointer(A[3],1,gl.FLOAT,false,40,36);
 gl.uniform3f(U.off,x,y,z);gl.uniform3f(U.scl,s,s,s);gl.uniform1f(U.yaw,yaw);gl.uniform2f(U.rot,pitch,roll);gl.drawArrays(gl.TRIANGLES,0,me.n);}
// draw a child at local offset (lx,ly,lz) of an object with heading h
function child(me,o,h,lx,ly,lz,pitch,roll,s=1,base=0){const sn=Math.sin(h),k=Math.cos(h);draw(me,o.x+(lx*k+lz*sn)*s,base+ly*s,o.z+(-lx*sn+lz*k)*s,h,pitch,roll,s);}

// a flat unlit blob shadow, meant to be drawn with gl.polygonOffset so it sits just above the ground without z-fighting
const SHADOW_Y=.1;
const shadowMesh=(()=>{const a=[];ball(a,0,0,0,1,.045,1,0x0c0f18,10,3);return mesh(a);})();
function shadow(x,z,r,k=1){draw(shadowMesh,x,SHADOW_Y,z,0,0,0,r*k);}
// static version: bakes a shadow disc straight into a world chunk's geometry array (for buildings/props)
function groundShadow(a,x,z,rx,rz=rx){ball(a,x,.1,z,rx,.04,rz,0x11141c,10,3);}
