// ---------- vehicles ----------
const COLORS=[0xf2f2f2,0xf2f2f2,0x1d1d26,0x1d1d26,0xb9bec7,0xb9bec7,0x6d7686,0x8a2f2f,0x25406b,0x2e7a52,0xd99a2b,0xb34a2e];
const ri=n=>Math.floor(Math.random()*n);
const cache={};
function carMesh(type,col){const k=type+col;if(cache[k])return cache[k];const a=[],glass=0x2b3550;
 let len=4.8,wide=2.3,wz=1.55,wr=.55;
 const lights=(y)=>{for(const s of [-.75,.75]){box(a,s,y,len/2,.5,.25,.12,0xfff3b0,2);box(a,s,y,-len/2,.5,.25,.12,0xff2e4d,2);}};
 if(type==='bus'||type==='matatu'){const big=type==='bus';len=big?9:6;wide=big?2.7:2.4;wz=big?3:1.9;wr=big?.7:.58;const top=big?3.6:3;
  slab(a,0,0,0,[[-len/2,.5],[len/2,.5],[len/2,1.5],[len/2-.6,top],[-len/2,top]],wide,col);
  for(let z=-len/2+1;z<len/2-1.2;z+=1.4)box(a,0,top-.75,z,wide+.04,.85,1.1,glass);
  slab(a,0,0,0,[[len/2-.72,top-.2],[len/2-.62,top-.12],[len/2+.03,1.55],[len/2-.07,1.5]],wide-.3,glass);
  box(a,0,1.45,0,wide+.05,.3,len-.1,big?0xffffff:0xffc43d);box(a,0,1.05,0,wide+.05,.18,len-.1,0x23233a);lights(.95);}
 else{if(type==='sports'){wr=.5;slab(a,0,0,0,[[-2.4,.4],[2.4,.4],[2.5,.75],[1.2,1.05],[-2.1,1.15],[-2.4,.95]],wide,col);
    slab(a,0,0,0,[[-1.4,1.1],[1.1,1.02],[.2,1.65],[-.8,1.68]],1.9,glass);box(a,0,1.72,-.3,1.7,.1,1,col);box(a,0,1.4,-2.2,2.2,.1,.45,col);for(const s of [-.8,.8])box(a,s,1.25,-2.2,.1,.3,.2,col);}
  else{const suv=type==='suv',pk=type==='pickup';if(suv||pk)wr=.66;
    slab(a,0,0,0,[[-2.4,.5],[2.3,.5],[2.45,.85],[2.2,1.15],[1,1.35],[-2.35,1.35]],wide,col);
    const back=suv?-2.3:pk?-.5:-1.55,top=suv?2.45:2.15;
    slab(a,0,0,0,[[back,1.3],[1.15,1.3],[.4,top],[back+(suv?.1:.4),top]],2.05,glass);
    slab(a,0,0,0,[[back+(suv?.1:.4),top],[.4,top],[.3,top+.12],[back+(suv?.2:.5),top+.12]],2.1,col);
    for(const s of [-1.03,1.03])box(a,s,(1.3+top)/2,-.25,.06,top-1.3,.14,col);
    if(pk){for(const s of [-1.05,1.05])box(a,s,1.55,-1.5,.18,.4,1.8,col);box(a,0,1.55,-2.33,2.2,.4,.14,col);box(a,.3,1.6,-1.6,.8,.5,.8,0x9c7450);}
    for(const s of [-1,1])box(a,s*1.27,1.4,.95,.22,.2,.3,col);}
  lights(.95);box(a,0,.6,2.42,1.4,.25,.1,0x23233a);}
 for(const x of [-wide/2,wide/2])for(const z of [-wz,wz]){cyl(a,x,wr,z,wr,wr,.42,0x16161e,10,0);cyl(a,x*1.02,wr,z,wr*.55,wr*.55,.42,0xc8ccd6,8,0);}
 return cache[k]=mesh(a);}
const copLight=c=>{const a=[];box(a,0,0,0,.75,.28,.5,c,3);return mesh(a);};
const RED=copLight(0xff2e4d),BLUE=copLight(0x2e8bff),DARK=copLight(0x2a2a44);
const TYPES=['sedan','sedan','sports','suv','pickup','matatu','bus','sedan','suv'];
const car=(x,z,h,type,col)=>({x,z,h,type,col,v:0,r:type==='bus'?3:type==='matatu'?2.4:2,roll:0,pitch:0,susp:0,suspV:0,waterY:0,ph:h,pv:0});
// smooths heading/speed changes into a body roll (cornering lean) and pitch (brake dive / accel squat)
function lean(c,dt){const dh=Math.atan2(Math.sin(c.h-c.ph),Math.cos(c.h-c.ph))/dt,dv=(c.v-c.pv)/dt,sf=Math.min(1,Math.abs(c.v)/22);
 const rollT=Math.max(-.2,Math.min(.2,dh*.11*sf)),pitchT=Math.max(-.07,Math.min(.1,-dv*.012));
 c.roll+=(rollT-c.roll)*Math.min(1,dt*6);c.pitch+=(pitchT-c.pitch)*Math.min(1,dt*6);c.ph=c.h;c.pv=c.v;
 // A damped spring lets the body settle after collision impulses.
 c.suspV+=(-c.susp*48-c.suspV*12)*dt;c.susp+=c.suspV*dt;}
function lane(c){const a=nodes[c.a],b=nodes[c.b],l=Math.hypot(b.x-a.x,b.z-a.z),fx=(b.x-a.x)/l,fz=(b.z-a.z)/l;return{x:a.x+fx*c.t-fz*3.5,z:a.z+fz*c.t+fx*3.5,fx,fz,l};}
function trafficCar(){const a=ri(nodes.length),b=nodes[a].to[ri(nodes[a].to.length)],c=car(0,0,0,TYPES[ri(TYPES.length)],COLORS[ri(COLORS.length)]);Object.assign(c,{a,b,t:0,ai:true,sp:9+Math.random()*5});const q=lane(c);c.t=Math.random()*q.l;const p=lane(c);c.x=p.x;c.z=p.z;c.h=Math.atan2(p.fx,p.fz);return c;}

// ---------- people ----------
const SKIN=[0x8d5a3b,0x6b4028,0xc98f68,0xe8b894,0xa9714b],HAIR=[0x17120f,0x2b1a10,0x6b3a1c,0xbfbfc4,0xd8a648];
function manMeshes(shirt,pants,skin,hair,style){
 const t=[],arm=[],leg=[],dark=0x25212a,shoe=0x25232b,white=0xe8e5df;
 // Layered torso, waist and neck create a less block-like human silhouette.
 cyl(t,0,1.66,0,.29,.39,.88,shirt,10);
 ball(t,0,2.04,0,.43,.2,.27,shirt,10);
 cyl(t,0,1.2,0,.31,.3,.28,pants,10);
 cyl(t,0,2.28,0,.115,.12,.2,skin,8);
 // Collar, shirt placket and small garment details.
 cyl(t,0,2.18,.015,.16,.13,.12,white,8);
 box(t,0,1.76,.285,.045,.55,.035,dark);
 box(t,-.2,1.83,.255,.19,.22,.035,shirt);
 box(t,.2,1.83,.255,.19,.22,.035,shirt);
 box(t,0,1.32,.02,.68,.09,.34,dark);
 // Head, ears and a projecting nose.
 ball(t,0,2.66,0,.285,.33,.285,skin,12);
 ball(t,-.29,2.65,0,.065,.095,.07,skin,8);
 ball(t,.29,2.65,0,.065,.095,.07,skin,8);
 ball(t,0,2.58,.286,.055,.07,.065,skin,8);
 // Eyes, brows and mouth are oriented toward the character's forward (+Z) side.
 for(const s of [-1,1]){
  ball(t,s*.105,2.72,.255,.052,.045,.025,white,8);
  ball(t,s*.105,2.72,.28,.023,.03,.016,0x211b19,7);
  box(t,s*.105,2.79,.265,.12,.025,.035,hair);
 }
 box(t,0,2.48,.27,.14,.025,.035,0x713d3b);
 // Distinct hair silhouettes; style 3 is a close-cropped cut.
 if(style===0)ball(t,0,2.85,-.04,.31,.21,.31,hair,10);
 else if(style===1){ball(t,0,2.93,-.08,.42,.35,.4,hair,11);ball(t,0,2.83,.18,.28,.13,.16,hair,8);}
 else if(style===2){ball(t,0,2.86,-.05,.32,.23,.33,hair,10);box(t,0,2.47,-.25,.52,.7,.17,hair);}
 else if(style===3){ball(t,0,2.88,0,.31,.19,.31,shirt,10);box(t,0,2.87,.31,.37,.065,.26,shirt);}
 else{ball(t,0,2.85,-.04,.31,.21,.31,hair,10);ball(t,0,3.09,-.15,.18,.18,.18,hair,9);}
 // Arms: short sleeves, forearms and hands, with a slight shoulder cap.
 cyl(arm,0,-.18,0,.145,.17,.42,shirt,8);
 ball(arm,0,-.39,0,.15,.16,.15,shirt,8);
 cyl(arm,0,-.68,0,.085,.105,.48,skin,8);
 ball(arm,0,-.98,0,.105,.12,.105,skin,8);
 // Legs with shaped trousers and shoes.
 cyl(leg,0,-.48,0,.13,.18,.9,pants,8);
 cyl(leg,0,-.91,0,.12,.13,.28,pants,8);
 box(leg,0,-1.2,.13,.29,.17,.55,shoe);
 box(leg,0,-1.105,.29,.23,.035,.12,0x77747a);
 return{t:mesh(t),arm:mesh(arm),leg:mesh(leg)};
}
function drawMan(p,y=0){const m=p.m,walking=p.moving?1:0,s=Math.sin(p.walk*1.9)*.65*walking,h=p.h;
 if(p.down>0){draw(m.t,p.x,y+.4,p.z,h,-1.5);return;}
 const bob=Math.abs(Math.sin(p.walk*1.9))*.065*walking,hip=Math.sin(p.walk*1.9)*.045*walking,hy=1.28;
 child(m.t,p,h,0,y+bob,0,0,hip);child(m.leg,p,h,-.19,y+hy,0,s);child(m.leg,p,h,.19,y+hy,0,-s);
 child(m.arm,p,h,-.52,y+2.07+bob,0,-s,-.08);child(m.arm,p,h,.52,y+2.07+bob,0,p.wave?-2.6:s,p.wave?.3+Math.sin(p.walk*9)*.25:.08);}

// ---------- animals ----------
const SPEC={cow:{n:9,body:0xf1ece2,spot:0x2e2622,L:2.6,W:1.3,H:1.3,leg:1.1,neck:.5,v:1.4},goat:{n:12,body:0xd9cdb8,spot:0x7a5a40,L:1.3,W:.6,H:.7,leg:.7,neck:.45,v:2},
 zebra:{n:10,body:0xf4f4f4,spot:0x1c1c22,L:2.1,W:.9,H:1,leg:1.3,neck:.9,v:2.6,stripe:true},giraffe:{n:5,body:0xe9b54a,spot:0x8a5325,L:2.3,W:1.1,H:1.3,leg:3,neck:3,v:2},
 elephant:{n:4,body:0x8c8a96,spot:0x77757f,L:3.8,W:2.3,H:2.4,leg:1.8,neck:.3,v:1.5},dog:{n:8,body:0xb0773f,spot:0x5a3a20,L:1,W:.4,H:.45,leg:.55,neck:.35,v:3}};
for(const [k,s] of Object.entries(SPEC)){const b=[],leg=[],y=s.leg+s.H/2,hz=s.L/2+s.neck*.35,hy=y+s.H*.3+s.neck*.75,hs=k==='elephant'?.8:k==='giraffe'?.4:s.H*.36;
 ball(b,0,y,0,s.W/2,s.H/2,s.L/2,s.body,10);
 if(s.stripe)for(let z=-.35;z<.4;z+=.17)cyl(b,0,y,z*s.L,s.W/2*Math.sqrt(1-4*z*z)+.02,s.W/2*Math.sqrt(1-4*z*z)+.02,.1,s.spot,10,2);
 else if(k!=='elephant'&&k!=='dog')for(let i=0;i<6;i++){const t=i*2.3;ball(b,Math.sin(t)*s.W*.36,y+Math.cos(t*1.7)*s.H*.3,Math.cos(t)*s.L*.3,s.W*.2,s.H*.2,s.L*.1,s.spot,7);}
 // neck leans forward from the shoulders
 for(let i=0;i<=5;i++){const f=i/5;ball(b,0,y+s.H*.2+(hy-y-s.H*.2)*f,s.L*.38+(hz-s.L*.38)*f,hs*.6,hs*.75,hs*.6,s.body,7);}
 ball(b,0,hy,hz+hs*.3,hs*.75,hs*.75,hs,s.body,9);
 for(const e of [-1,1]){box(b,e*hs*.45,hy+hs*.15,hz+hs*1.12,hs*.18,hs*.18,hs*.1,0x111111);
  if(k==='elephant'){ball(b,e*1.05,hy,hz,.55,.75,.14,s.spot,9);cyl(b,e*.4,hy-.75,hz+.85,.05,.11,.9,0xfff6e0,6,2);}else{ball(b,e*hs*.75,hy+hs*.65,hz,hs*.22,hs*.42,hs*.14,s.spot,6);}
  if(k==='cow'||k==='goat'||k==='giraffe')cyl(b,e*hs*.3,hy+hs*.95,hz,hs*.12,hs*.04,hs*.7,0x4a3a2a,5);}
 if(k==='elephant')for(let i=0;i<7;i++)ball(b,0,hy-.3-i*.33,hz+.95+i*.04,.28-i*.022,.24,.28-i*.022,s.body,7);
 cyl(b,0,y-s.H*.1,-s.L/2-.05,.04,.08,s.H*.8,s.spot,5);
 cyl(leg,0,-s.leg/2-.1,0,s.W*.09,s.W*.15,s.leg+.2,s.body,6);box(leg,0,-s.leg+.06,.02,s.W*.2,.14,s.W*.24,0x2b2420);
 s.bm=mesh(b);s.lm=mesh(leg);}
const animals=[];
const HERDS=[['cow',660,-95,45],['goat',-190,-60,40],['zebra',540,-260,55],['giraffe',700,-265,50],['elephant',350,-370,30],['dog',-180,-180,45]];
for(const [k,x,z,r] of HERDS)for(let i=0;i<SPEC[k].n;i++)animals.push({id:animals.length,k,x:x+(Math.random()-.5)*r*1.6,z:z+(Math.random()-.5)*r,cx:x,cz:z,r,h:Math.random()*6,t:Math.random()*4,walk:0,go:false,run:0,graze:Math.random()*6});
function drawAnimal(q,time){const s=SPEC[q.k],sw=q.go?Math.sin(q.walk*2)*.45:0;
 const idle=q.go?0:(Math.max(0,Math.sin(time*.4+q.graze))*-.16),sway=q.go?0:Math.sin(time*.6+q.graze)*.04;
 draw(s.bm,q.x,idle,q.z,q.h+sway);
 for(const [x,z,d] of [[-1,1,1],[1,1,-1],[-1,-1,-1],[1,-1,1]])child(s.lm,q,q.h,x*s.W*.3,s.leg+.15+idle,z*s.L*.3,sw*d);}
// ---------- birds, clouds ----------
const wing=side=>{const a=[],c=rgb(0xf2f2f6),d=rgb(0x3a3a48);tri(a,[0,0,.35],[side*1.3,0,.05],[0,0,-.35],c,0);tri(a,[side*1.3,0,.05],[side*1.9,0,-.45],[side*.6,0,-.22],d,0);return mesh(a);};
const WL=wing(-1),WR=wing(1),birdBody=(()=>{const a=[];ball(a,0,0,0,.18,.18,.55,0xf2f2f6,7);ball(a,0,.1,.5,.14,.14,.14,0xf2f2f6,6);cyl(a,0,.08,.7,.06,0,.22,0xffb52e,5,2);return mesh(a);})();
const birds=[];for(const [x,z,y] of [[200,540,22],[240,240,70],[-170,135,14],[620,-170,30],[-190,-170,24],[700,555,34]])for(let i=0;i<7;i++)birds.push({x,z,y:y+i%3*1.6,r:14+i*2.4,a:i*.5+x,p:i*1.3});
const cloud=(()=>{const a=[];for(const [x,y,z,r] of [[0,0,0,12],[11,-1,2,9],[-11,-2,-1,8],[4,5,-3,8]])ball(a,x,y,z,r,r*.55,r*.8,0xf6f2f8,9);return mesh(a);})();
const clouds=[];for(let i=0;i<22;i++)clouds.push({x:-700+i*97%1800,z:-600+i*263%1200,y:165+i*13%50});
// A camera-following rain field keeps precipitation dense without simulating
// thousands of world-space particles.
const rainMesh=(()=>{const a=[],c=rgb(0xb8d6e8);for(let i=0;i<420;i++){
 const x=(Math.random()-.5)*150,z=(Math.random()-.5)*150,y=14+Math.random()*48;
 const dx=-.16,dz=.05,dy=-1.9,w=.025;
 tri(a,[x-w,y,z],[x+w,y,z],[x+dx+w,y+dy,z+dz],c,3);
 tri(a,[x-w,y,z],[x+dx+w,y+dy,z+dz],[x+dx-w,y+dy,z+dz],c,3);
 }return mesh(a);})();

const debrisColors=[0x75964d,0xa77c42,0xc3a36a,0x6d7750,0xc8c5b5];
const debrisParts=Array.from({length:52},()=>({x:(Math.random()-.5)*76,z:(Math.random()-.5)*76,y:.12+Math.random()*4,vx:(Math.random()-.5)*1.8,vy:(Math.random()-.5)*.8,vz:(Math.random()-.5)*1.8,size:.09+Math.random()*.13,angle:Math.random()*6.283,col:debrisColors[ri(debrisColors.length)],phase:Math.random()*6}));
const DEBRIS_MESH=dynamicMesh([]);
function updateDebris(dt,wx,wz,storm){
 const a=[],windSpeed=Math.hypot(wx,wz);
 for(const p of debrisParts){
  const gust=.65+.35*Math.sin(p.phase+windSpeed*.4);
  p.vx+=(wx*.42*gust+Math.sin(p.x*.18+p.z*.13)*.18)*dt;
  p.vz+=(wz*.42*gust+Math.cos(p.z*.16-p.x*.12)*.18)*dt;
  const lift=Math.max(0,windSpeed-1)*.34*Math.abs(Math.sin(p.phase+p.x*.1));
  p.vy+=(lift-(storm?3.1:2.25))*dt;
  const damping=Math.exp(-.62*dt);
  p.vx*=damping;p.vz*=damping;p.vy*=Math.exp(-.3*dt);
  p.x+=p.vx*dt;p.y+=p.vy*dt;p.z+=p.vz*dt;p.angle+=dt*(2+windSpeed*.9);
  if(p.y<.13){p.y=.13;if(p.vy<-.8)p.vy=-p.vy*.2;else p.vy=0;p.vx*=Math.exp(-1.4*dt);p.vz*=Math.exp(-1.4*dt);}
  if(Math.abs(p.x)>43||Math.abs(p.z)>43){
   p.x=(Math.random()-.5)*72;p.z=(Math.random()-.5)*72;p.y=.3+Math.random()*5;
   p.vx=wx*.25+(Math.random()-.5);p.vz=wz*.25+(Math.random()-.5);p.vy=.4+Math.random();
  }
  const c=rgb(p.col),cs=Math.cos(p.angle),sn=Math.sin(p.angle),sz=p.size;
  const v0=[p.x-cs*sz*.5,p.y,p.z-sn*sz*.5],v1=[p.x+cs*sz,p.y+sz*.12,p.z+sn*sz],v2=[p.x-sn*sz*.38,p.y+sz*.2,p.z+cs*sz*.38],v3=[p.x+cs*sz*.28,p.y+sz*.04,p.z+sn*sz*.28];
  tri(a,v0,v1,v2,c,3);tri(a,v0,v2,v3,c,3);
 }
 updateDynamicMesh(DEBRIS_MESH,a);
}
const orb=(c,r)=>{const a=[];ball(a,0,0,0,r,r,r,c,12,3);return mesh(a);};
const SUN=orb(0xfff0b8,26),MOON=orb(0xe8ecff,16);
const beam=col=>{const a=[];cyl(a,0,13,0,.45,.45,26,col,8,1,3);cyl(a,0,.3,0,3.5,3.5,.15,col,16,1,3);return mesh(a);},gem=col=>{const a=[];cyl(a,0,.8,0,1.2,0,1.6,col,4,1,3);cyl(a,0,-.8,0,0,1.2,1.6,col,4,1,3);return mesh(a);};
const MARK={job:[beam(0xffc43d),gem(0xffc43d)],fav:[beam(0xff4f8b),gem(0xff4f8b)],shop:[beam(0x4be3b0),gem(0x4be3b0)]};
