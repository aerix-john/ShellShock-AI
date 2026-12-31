// ---------- actors in play ----------
const player={x:2*P+9,z:8*P-9,h:Math.PI/2,y:0,vy:0,vx:0,vz:0,grounded:true,landImpact:0,walk:0,moving:false,m:manMeshes(0xff4f8b,0x2b2745,SKIN[0],HAIR[0],0)};
const cars=[car(2*P+14,8*P-4,Math.PI/2,'sports',0xff4f8b),car(2*P+26,8*P-4,Math.PI/2,'suv',0x2fbf71),car(-176,-176,Math.PI/2,'pickup',0xd63a3a),car(640,-153,-Math.PI/2,'pickup',0x2ec4ff),car(128,8*P+12,Math.PI/2,'matatu',0x8d5bff)];
for(let k=0;k<75;k++)cars.push(trafficCar());
// where each story-teller lives: [index range -> rectangle they pace around]
const people=[];
const loops=[];
for(let k=0;k<39;k++){const i=(k*3+1)%N,j=N-1-(Math.floor(k*3/N)+k)%N;loops.push([i*P+9.5,j*P+9.5,41,41]);}
const HOMES={39:[-206,-200,6,12],40:[55,300,10,12],41:[-215,-172,14,3],42:[628,-182,12,4],43:[-80,139,8,6],44:[405,-300,14,6],45:[-205,-75,20,10],46:[-132,-135,4,10],47:[-288,-52,10,10],48:[-66,260,30,3],49:[300,471,30,3],50:[-55,263,20,3],
 51:[-240,-174,30,3],52:[110,520,20,10],53:[688,538,10,8],54:[705,545,6,5],55:[200,530,30,15],56:[360,-368,18,6],57:[415,-296,8,8],58:[30,522,30,10],59:[84,338,12,3]};
loops[0]=[2*P+9.5,7*P+9.5,41,41];
FOLK.forEach(([name,job,story,more],id)=>{const [x0,z0,w,d]=HOMES[id]||loops[id];
 const p={id,name,job,story,more,x0,z0,w,d,s:id%4,h:0,walk:id,moving:true,down:0,told:0,wave:false,speed:1.6+id%5*.3,
  m:manMeshes(COLORS[(id*3)%COLORS.length],[0x2b2745,0x3b4a6b,0x5a3d2e,0x6b6b76,0x1f5a4a][id%5],SKIN[(id*2)%5],HAIR[(id*7)%5],(id*3+1)%5)};
 const c=corner(p);p.x=c[0];p.z=c[1];p.s++;people.push(p);});
function corner(p){const c=[[0,0],[p.w,0],[p.w,p.d],[0,p.d]][p.s%4];return[p.x0+c[0],p.z0+c[1]];}

let inCar=null,cash=0,wanted=0,calm=0,bust=0,job=null,fav=null,cops=[],playing=false,camOff=0,dragT=0,msgT=0,cool=0,talkT=0,talking=null,clockT=9.5,route=null,routeT=0,bigMap=false,screechT=0,shakeT=0,shakeMag=0;
const heard=new Set(),done=new Set();
let jumpHeld=false;
let weather='clear',weatherT=38,lightningFlash=0,lightningT=8,thunderT=-1,surfaceWetness=0;
// Environmental wind: a slowly shifting prevailing breeze plus layered gusts.
// Values are world-space metres/second and are shared by vehicles, pedestrians,
// wildlife, precipitation and ambience.
const wind={x:1.8,z:-.7,gust:0,target:0,phase:0,speed:2};
function updateWind(dt,time){
 wind.phase+=dt;
 wind.target=2.2+1.15*Math.sin(time*.075)+.65*Math.sin(time*.19+1.7);
 const gustWave=Math.max(0,Math.sin(time*.43+1.1));
 wind.gust+=(gustWave-wind.gust)*Math.min(1,dt*(gustWave>wind.gust?1.7:.55));
 const direction=.16*Math.sin(time*.035)+.07*Math.sin(time*.11);
 const storm=weather==='storm',strength=Math.max(.25,wind.target+wind.gust*(storm?5:3.2)+(weather==='rain'?1.1:storm?3.4:0));
 wind.x=Math.cos(direction)*strength;
 wind.z=Math.sin(direction)*strength-.35;
 wind.speed=Math.hypot(wind.x,wind.z);
}
try{const s=JSON.parse(localStorage.getItem('solharbor2'))||{};cash=s.cash||+localStorage.getItem('solcash')||0;(s.heard||[]).forEach(i=>heard.add(i));(s.done||[]).forEach(i=>done.add(i));}catch(e){}
const save=()=>{try{localStorage.setItem('solharbor2',JSON.stringify({cash,heard:[...heard],done:[...done]}))}catch(e){}};
const shop={x:6*P,z:5*P+30};
const spot=()=>{const n=nodes[ri(nodes.length)],m=nodes[n.to[ri(n.to.length)]],f=.3+Math.random()*.4;return{x:n.x+(m.x-n.x)*f,z:n.z+(m.z-n.z)*f};};
let target={x:2*P+60,z:8*P};
const dist=(a,b)=>Math.hypot(a.x-b.x,a.z-b.z);
const turnTo=(h,t,m)=>{const d=Math.atan2(Math.sin(t-h),Math.cos(t-h));return h+Math.max(-m,Math.min(m,d));};
function say(t){$('msg').textContent=t;$('msg').style.opacity=1;msgT=2.4;}

// ---------- sound (all synthesised) ----------
let ac=null,out,engine,engG,siren,sirG,windG,muted=false,ambT=1,callT=3;
function startSound(){if(ac)return;try{ac=new (window.AudioContext||window.webkitAudioContext)();}catch(e){return;}
 out=ac.createGain();out.gain.value=.6;out.connect(ac.destination);
 const osc=(type,dest,f)=>{const o=ac.createOscillator(),g=ac.createGain();o.type=type;o.frequency.value=f;g.gain.value=0;o.connect(g);g.connect(dest);o.start();return[o,g];};
 const lp=ac.createBiquadFilter();lp.type='lowpass';lp.frequency.value=500;lp.connect(out);
 [engine,engG]=osc('sawtooth',lp,50);[siren,sirG]=osc('triangle',out,700);
 const buf=ac.createBuffer(1,ac.sampleRate*2,ac.sampleRate),d=buf.getChannelData(0);let last=0;for(let i=0;i<d.length;i++){last=(last+(Math.random()*2-1)*.06)*.98;d[i]=last;}
 const n=ac.createBufferSource();n.buffer=buf;n.loop=true;windG=ac.createGain();windG.gain.value=.05;n.connect(windG);windG.connect(out);n.start();}
function tone(f,dur,type='sine',vol=.15,to=f,delay=0){if(!ac)return;const t=ac.currentTime+delay,o=ac.createOscillator(),g=ac.createGain();o.type=type;o.frequency.setValueAtTime(f,t);o.frequency.exponentialRampToValueAtTime(Math.max(20,to),t+dur);
 g.gain.setValueAtTime(0,t);g.gain.linearRampToValueAtTime(vol,t+.02);g.gain.exponentialRampToValueAtTime(.001,t+dur);o.connect(g);g.connect(out);o.start(t);o.stop(t+dur+.05);}
const coin=()=>{tone(880,.12,'square',.08);tone(1320,.25,'square',.08,1320,.1);};
const screech=()=>tone(1500+Math.random()*300,.28,'sawtooth',.045,650);
function thunder(){tone(58,2.1,'sawtooth',.13,26);tone(42,2.8,'triangle',.08,20,.25);tone(95,1.5,'sine',.06,32,.55);}
const CALL={cow:()=>tone(150,1.1,'sawtooth',.12,95),goat:()=>{for(let i=0;i<4;i++)tone(520,.09,'sawtooth',.07,430,i*.1);},dog:()=>{tone(420,.12,'square',.1,200);tone(420,.12,'square',.1,200,.22);},
 elephant:()=>tone(260,1,'sawtooth',.13,640),zebra:()=>{for(let i=0;i<3;i++)tone(700,.14,'square',.05,380,i*.16);},giraffe:()=>tone(90,.8,'sine',.12,80)};
function ambience(dt,me){if(!ac)return;const t=ac.currentTime,day=daylight();
 engG.gain.setTargetAtTime(inCar?.09:0,t,.1);engine.frequency.setTargetAtTime(45+(inCar?Math.abs(inCar.v)%13*7+Math.abs(inCar.v)*1.6:0),t,.08);
 const c=cops.length?Math.min(...cops.map(c=>dist(c,me))):1e9;sirG.gain.setTargetAtTime(c<200?.1*(1-c/200):0,t,.1);siren.frequency.setTargetAtTime(Math.floor(t*2.2)%2?950:700,t,.05);
 windG.gain.setTargetAtTime(.025+wind.speed*.009+(inCar?Math.abs(inCar.v)*.004:0)+(me.z>470?.12+.08*Math.sin(t*.8):0)+(weather==='rain'?.07:weather==='storm'?.15:0),t,.3);
 ambT-=dt;if(ambT<=0){ambT=.6+Math.random()*2.4;const city=me.x>0&&me.x<MAX&&me.z>0&&me.z<MAX;
  if(day>.5){const f=2200+Math.random()*1600;for(let i=0;i<3;i++)tone(f,.08,'sine',city?.02:.05,f*1.3,i*.11);}
  else for(let i=0;i<5;i++)tone(4300,.03,'sine',.03,4300,i*.06);
  if(city&&Math.random()<.2)tone(330,.3,'square',.012,330);}
 callT-=dt;if(callT<=0){callT=2+Math.random()*4;let best=null,bd=60;for(const q of animals){const d=dist(q,me);if(d<bd){bd=d;best=q;}}if(best)CALL[best.k]();}}
function horn(){tone(392,.45,'square',.1);tone(494,.45,'square',.09);const me=inCar||player;
 for(const q of animals)if(dist(q,me)<25){q.run=2.5;q.h=Math.atan2(q.x-me.x,q.z-me.z);}
 for(const p of people)if(!inCar&&dist(p,me)<10)p.wave=1.5;}

function collide(o,r){let hit=false;
 for(const [a,b,c,d] of near(o.x,o.z)){if(o.x<a-r||o.x>c+r||o.z<b-r||o.z>d+r)continue;
  const nx=Math.max(a,Math.min(o.x,c)),nz=Math.max(b,Math.min(o.z,d)),dx=o.x-nx,dz=o.z-nz,l=Math.hypot(dx,dz);
  if(l>=r)continue;hit=true;
  if(l>0){o.x=nx+dx/l*r;o.z=nz+dz/l*r;}else{const e=[o.x-a,c-o.x,o.z-b,d-o.z],m=e.indexOf(Math.min(...e));if(m===0)o.x=a-r;else if(m===1)o.x=c+r;else if(m===2)o.z=b-r;else o.z=d+r;}}
 const x=Math.max(B.x0,Math.min(B.x1,o.x)),z=Math.max(B.z0,Math.min(B.z1,o.z));if(x!==o.x||z!==o.z)hit=true;o.x=x;o.z=z;return hit;}
// Momentum response for vehicle/building impacts. The positional correction from
// collide() points away from the contact, so it provides a stable surface normal.
function collideVehicle(o,r){
 const ox=o.x,oz=o.z,vx=Math.sin(o.h)*o.v,vz=Math.cos(o.h)*o.v;
 if(!collide(o,r))return false;
 const nx=o.x-ox,nz=o.z-oz,n=Math.hypot(nx,nz);
 if(n>1e-5){
  const ux=nx/n,uz=nz/n,vn=vx*ux+vz*uz;
  if(vn<0){
   const tx=vx-vn*ux,tz=vz-vn*uz,rx=tx*.72-vn*.12*ux,rz=tz*.72-vn*.12*uz;
   const speed=Math.hypot(rx,rz);o.v=speed;
   if(speed>.15)o.h=Math.atan2(rx,rz);
   o.suspV-=Math.min(8,Math.abs(vn)*.16);
  }
 }else o.v*=.22;
 return true;
}
const clear=(a,b)=>{const n=Math.ceil(dist(a,b)/3);for(let k=1;k<n;k++)if(blocked(a.x+(b.x-a.x)*k/n,a.z+(b.z-a.z)*k/n,1))return false;return true;};
function heat(n){if(cool>0)return;cool=1.5;wanted=Math.min(5,wanted+n);calm=0;say('Wanted level '+wanted);}
const nearest=o=>{let b=0,bd=1e9;nodes.forEach((n,i)=>{const d=dist(n,o);if(d<bd){bd=d;b=i;}});return b;};
// next hop from every node toward the goal, for police
function paths(goal){const next=new Array(nodes.length).fill(goal),q=[goal],seen=new Set(q);while(q.length){const n=q.shift();for(const m of nodes[n].to)if(!seen.has(m)){seen.add(m);next[m]=n;q.push(m);}}return next;}
const nearPerson=()=>{let best=null,bd=4.5;for(const p of people){const d=dist(p,player);if(d<bd&&p.down<=0){bd=d;best=p;}}return best;};
function speak(p,text){talking=p;talkT=8;$('who').textContent=p.name+', '+p.job;$('said').textContent=text;$('talk').hidden=false;for(let i=0;i<6;i++)tone(220+p.id*7+Math.random()*120,.07,'triangle',.08,undefined,i*.09);}
function talk(){if(inCar){say('Step out of the car to talk');return;}const p=nearPerson();if(!p){say('Nobody close enough');return;}
 p.h=Math.atan2(player.x-p.x,player.z-p.z);player.h=Math.atan2(p.x-player.x,p.z-player.z);const f=FAVOURS[p.id];
 heard.add(p.id);
 if(p.told===0)speak(p,p.story);
 else if(p.told===1)speak(p,p.more);
 else if(f&&!done.has(p.id)){fav={id:p.id,to:PLACE[f[0]]};speak(p,f[1]+' (Favour: go to '+PLACE[f[0]].n+', $'+f[3]+')');}
 else speak(p,p.told%2?p.more:p.story);
 if(f&&!done.has(p.id)&&p.told===1)$('said').textContent+=' ... Talk to me once more, I have a favour to ask.';
 p.told++;save();}
function use(){
 if(inCar){if(Math.abs(inCar.v)>8){say('Slow down to get out');return;}
  const c=inCar;player.x=c.x+Math.cos(c.h)*3;player.z=c.z-Math.sin(c.h)*3;player.h=c.h;collide(player,.6);c.v=0;inCar=null;tone(180,.12,'square',.1,90);return;}
 let best=null,bd=1e9;for(const c of cars){const d=dist(c,player)-c.r;if(d<4&&d<bd){bd=d;best=c;}}
 if(!best){say('No car close enough');return;}
 if(best.ai){best.ai=false;cool=0;heat(1);cars.push(trafficCar());}
 inCar=best;talkT=0;tone(120,.4,'sawtooth',.12,240);}

// ---------- input ----------
const K={},MAP={KeyW:'up',ArrowUp:'up',KeyS:'down',ArrowDown:'down',KeyA:'left',ArrowLeft:'left',KeyD:'right',ArrowRight:'right',Space:'hand',ShiftLeft:'boost',ShiftRight:'boost',KeyE:'use',KeyT:'talk',KeyH:'horn',KeyM:'map'};
const once={use,talk,horn,map:()=>{bigMap=!bigMap;$('map').classList.toggle('big',bigMap);}};
addEventListener('keydown',e=>{const k=MAP[e.code];if(!k||!playing)return;e.preventDefault();if(once[k]){if(!e.repeat)once[k]();}else K[k]=true;});
addEventListener('keyup',e=>{K[MAP[e.code]]=false;});
addEventListener('blur',()=>{for(const k in K)K[k]=false;});
for(const b of document.querySelectorAll('.pad button')){const k=b.dataset.k;
 b.addEventListener('pointerdown',e=>{e.preventDefault();b.setPointerCapture(e.pointerId);if(once[k])once[k]();else K[k]=true;});
 for(const ev of ['pointerup','pointercancel','lostpointercapture'])b.addEventListener(ev,()=>K[k]=false);}
let drag=null;
cv.addEventListener('pointerdown',e=>{drag=e.clientX;cv.setPointerCapture(e.pointerId);});
cv.addEventListener('pointermove',e=>{if(drag===null)return;camOff-=(e.clientX-drag)*.008;drag=e.clientX;dragT=2.5;});
for(const ev of ['pointerup','pointercancel'])cv.addEventListener(ev,()=>drag=null);
if(matchMedia('(pointer:coarse)').matches)document.body.classList.add('touch');
$('bMap').onclick=e=>{once.map();e.target.blur();};
$('bSound').onclick=e=>{muted=!muted;if(out)out.gain.value=muted?0:.6;e.target.textContent=muted?'Sound off':'Sound on';e.target.blur();};
$('go').onclick=()=>{$('start').style.display='none';playing=true;startSound();if(ac)ac.resume();say('Welcome to Sol Harbor');};

// ---------- update ----------
function update(dt){
 const turn=(K.left?1:0)-(K.right?1:0),gas=(K.up?1:0)-(K.down?1:0);
 cool-=dt;msgT-=dt;talkT-=dt;if(msgT<=0)$('msg').style.opacity=0;clockT=(clockT+dt/30)%24;
 // Space jumps on foot and remains the handbrake while driving.
 if(inCar){jumpHeld=!!K.hand;player.y=0;player.vy=0;player.grounded=true;player.vx=0;player.vz=0;player.swimming=false;}
 else{
  player.swimming=isWater(player.x,player.z);
  if(!K.hand)jumpHeld=false;
  if(K.hand&&!jumpHeld&&player.grounded&&!player.swimming){player.vy=7.1;player.grounded=false;jumpHeld=true;tone(240,.08,'triangle',.035,320);}
 }
 // Gravity acts in air; water buoyancy and damping pull the character toward
 // the animated surface instead of treating the lake as ordinary ground.
 if(player.swimming&&!inCar){
  const surface=waterHeightAt(player.x,player.z,wind.phase,wind.x,wind.z,weather!=='clear');
  player.vy+=(surface-player.y)*14*dt-player.vy*4.6*dt;
  player.vy=Math.max(-3,Math.min(3,player.vy));player.y=Math.max(0,player.y+player.vy*dt);
  player.grounded=false;
 }else if(!player.grounded){
  player.vy=Math.max(-38,player.vy-18*dt);player.y+=player.vy*dt;
  if(player.y<=0){const impact=-player.vy;player.y=0;player.vy=0;player.grounded=true;player.landImpact=Math.min(1,impact/13);
   if(impact>10){shakeT=Math.max(shakeT,.12);shakeMag=Math.max(shakeMag,.12);}
  }
 }else{player.y=0;player.vy=0;}
 player.landImpact=Math.max(0,player.landImpact-dt*2.8);updateWind(dt,clockT* Math.PI/12);
 weatherT-=dt;
 if(weatherT<=0){
  weather=weather==='clear'?'rain':weather==='rain'?(Math.random()<.48?'storm':'clear'):'clear';
  weatherT=weather==='clear'?55+Math.random()*75:weather==='rain'?35+Math.random()*45:24+Math.random()*32;
  say(weather==='rain'?'A tropical rain shower is moving in.':weather==='storm'?'A thunderstorm is building over Sol Harbor.':'The storm is clearing over Sol Harbor.');
 }
 lightningFlash=Math.max(0,lightningFlash-dt*3.2);
 lightningT-=dt;
 if(weather==='storm'&&lightningT<=0){
  lightningFlash=1;lightningT=4+Math.random()*10;thunderT=1.1+Math.random()*2.1;
  shakeT=Math.max(shakeT,.16);shakeMag=Math.max(shakeMag,.16);
 }
 if(thunderT>=0){thunderT-=dt;if(thunderT<0)thunder();}
 const wetRate=weather==='storm'?.42:weather==='rain'?.2:-.025;
 surfaceWetness=Math.max(0,Math.min(1,surfaceWetness+wetRate*dt));
 updateDebris(dt,wind.x,wind.z,weather==='storm');
 let me=player;
 if(inCar){const c=me=inCar,heavy=c.type==='bus'||c.type==='matatu',surface=surfaceAt(c.x,c.z,surfaceWetness),wet=surface.kind==='water',top=(c.type==='sports'?40:heavy?24:32)*(K.boost?1.35:1)*surface.maxSpeed,acc=(c.type==='sports'?22:heavy?11:17)*surface.drive;
  const waterLevel=wet?waterHeightAt(c.x,c.z,wind.phase,wind.x,wind.z,weather!=='clear'):0;
  c.waterY+=(waterLevel-c.waterY)*Math.min(1,dt*(wet?4:2.2));
  const speed=Math.abs(c.v),forward=c.v>=0;
  // Crosswind pushes broadside vehicles more than streamlined sports cars.
  const sideWind=wind.x*Math.cos(c.h)-wind.z*Math.sin(c.h);
  const windArea=c.type==='bus'?1.8:c.type==='matatu'?1.45:c.type==='suv'||c.type==='pickup'?1.15:.72;
  const windForce=sideWind*windArea*(.16+speed*.012);
  c.h+=windForce*dt*.018;
  c.v-=Math.sign(c.v)*wind.speed*wind.speed*.0007*dt;
  if(gas>0)c.v+=(forward?acc:40*surface.grip)*dt;
  else if(gas<0)c.v-=(forward?36:12)*surface.grip*dt;
  else c.v-=c.v*(.16+speed*.012+surface.drag)*dt;
  if(K.hand)c.v-=c.v*2.8*surface.grip*dt;
  if(wet)c.v*=Math.exp(-1.45*dt);
  c.v=Math.max(-Math.min(12,top),Math.min(top,c.v));
  const speedFactor=Math.min(1,speed/7);
  const steeringRate=(K.hand?2.75:1.9)*(heavy?.72:1)*(.28+.72*speedFactor)*(.55+.45*surface.grip);
  const reverseSign=c.v<-.5?-1:1;
  c.h+=turn*dt*steeringRate*reverseSign;
  c.x+=Math.sin(c.h)*c.v*dt;c.z+=Math.cos(c.h)*c.v*dt;
  if(collideVehicle(c,c.r)){if(Math.abs(c.v)>18){say('Crunch!');tone(90,.3,'sawtooth',.2,40);shakeT=.35;shakeMag=Math.min(1,Math.abs(c.v)/38);}}
  lean(c,dt);
  if(surface.roughness>0)c.suspV+=Math.sin(c.x*.17+c.z*.13+wind.phase*8)*surface.roughness*Math.min(1,speed/12)*dt*40;
  screechT-=dt;if(K.hand&&Math.abs(c.v)>8&&screechT<=0){screechT=.32;screech();}
  else if(turn&&Math.abs(c.v)>24&&Math.abs(turn)>0&&screechT<=0){screechT=.4;screech();}
  player.x=c.x;player.z=c.z;player.h=c.h;player.moving=false;
 }else{
  player.h+=turn*dt*3;
  const speed=gas*(player.swimming?4.5:(K.boost?15:7.5)*(player.grounded?1:.58));
  const desiredX=Math.sin(player.h)*speed,desiredZ=Math.cos(player.h)*speed;
  const accel=gas?(player.swimming?7:(player.grounded?24:7)):(player.swimming?4.2:(player.grounded?30:2));
  let dx=desiredX-player.vx,dz=desiredZ-player.vz,dl=Math.hypot(dx,dz),step=accel*dt;
  if(dl>step&&dl>0){dx=dx/dl*step;dz=dz/dl*step;}
  player.vx+=dx;player.vz+=dz;
  // Wind gently displaces an exposed pedestrian; buildings provide shelter.
  const shelter=near(player.x,player.z).some(b=>b[2]-b[0]>2);
  const exposure=shelter ? .12 : 1,ox=player.x,oz=player.z;
  player.x+=(player.vx+wind.x*(player.swimming ? .2 : .11*exposure))*dt;
  player.z+=(player.vz+wind.z*(player.swimming ? .2 : .11*exposure))*dt;
  if(collide(player,.6)){
   const nx=player.x-ox,nz=player.z-oz,n=Math.hypot(nx,nz);
   if(n>1e-5){const ux=nx/n,uz=nz/n,vn=player.vx*ux+player.vz*uz;
    if(vn<0){player.vx-=vn*ux;player.vz-=vn*uz;}}
  }
  const actualSpeed=Math.hypot(player.vx,player.vz);
  player.walk+=actualSpeed*dt;player.moving=actualSpeed>.25;
 }
 if(talking&&(talkT<=0||dist(talking,player)>12)){talking=null;$('talk').hidden=true;}
 for(const c of cars){
  if(c!==inCar){
   const afloat=isWater(c.x,c.z),surface=afloat?waterHeightAt(c.x,c.z,wind.phase,wind.x,wind.z,weather!=='clear'):0;
   c.waterY+=(surface-c.waterY)*Math.min(1,dt*(afloat?4:2.2));
  }
  if(c===inCar)continue;
  if(c.ai){
   let q=lane(c);const rx=me.x-c.x,rz=me.z-c.z,ahead=rx*q.fx+rz*q.fz,side=Math.abs(rx*q.fz-rz*q.fx);
   c.v=(ahead>0&&ahead<c.r+8&&side<3)?0:c.sp;c.t+=c.v*dt;
   if(c.t>=q.l){c.t-=q.l;const o=nodes[c.b].to.filter(n=>n!==c.a),from=c.b;c.b=o.length?o[ri(o.length)]:c.a;c.a=from;}
   q=lane(c);const k=Math.min(1,dt*7);c.x+=(q.x-c.x)*k;c.z+=(q.z-c.z)*k;c.h=turnTo(c.h,Math.atan2(q.fx,q.fz),dt*5);lean(c,dt);
  }else if(c.v){if(isWater(c.x,c.z))c.v*=Math.exp(-1.45*dt);c.v*=Math.pow(.2,dt);c.x+=Math.sin(c.h)*c.v*dt;c.z+=Math.cos(c.h)*c.v*dt;collideVehicle(c,c.r);if(Math.abs(c.v)<.3)c.v=0;lean(c,dt);}
  if(inCar){const gap=c.r+inCar.r-.4,d=dist(c,inCar)||1;if(d<gap){inCar.x=c.x+(inCar.x-c.x)/d*gap;inCar.z=c.z+(inCar.z-c.z)/d*gap;if(Math.abs(inCar.v)>14){heat(1);tone(100,.25,'sawtooth',.18,50);}inCar.v*=.7;}}
 }
 for(const p of people){
  if(p.wave)p.wave=Math.max(0,p.wave-dt);
  if(p.down>0){p.down-=dt;continue;}
  if(inCar&&Math.abs(inCar.v)>6&&dist(p,inCar)<inCar.r+.5){p.down=4;heat(1);tone(500,.3,'square',.1,250);continue;}
  if(p===talking||(!inCar&&dist(p,player)<4)){p.moving=false;p.walk+=dt;if(p!==talking)p.h=turnTo(p.h,Math.atan2(player.x-p.x,player.z-p.z),dt*4);continue;}
  const [tx,tz]=corner(p),d=Math.hypot(tx-p.x,tz-p.z);
  if(d<.6)p.s++;else{p.h=turnTo(p.h,Math.atan2(tx-p.x,tz-p.z),dt*8);p.x+=(tx-p.x)/d*p.speed*dt;p.z+=(tz-p.z)/d*p.speed*dt;p.walk+=p.speed*dt;p.moving=true;}
 }
 for(const q of animals){const s=SPEC[q.k];if(dist(q,me)>300)continue;q.t-=dt;
  if(inCar&&dist(q,inCar)<14&&Math.abs(inCar.v)>4){q.run=2;q.h=Math.atan2(q.x-inCar.x,q.z-inCar.z);}
  if(q.run>0){q.run-=dt;q.go=true;}else if(q.t<=0){q.t=2+Math.random()*5;q.go=Math.random()<.5;q.h+=Math.random()*2.4-1.2;if(Math.hypot(q.x-q.cx,q.z-q.cz)>q.r)q.h=Math.atan2(q.cx-q.x,q.cz-q.z);}
  if(q.go){const v=s.v*(q.run>0?4:1);q.x+=Math.sin(q.h)*v*dt;q.z+=Math.cos(q.h)*v*dt;q.walk+=v*dt;collide(q,s.W*.6);}
  if(inCar){const gap=inCar.r+s.L*.3,d=dist(q,inCar)||1;if(d<gap){inCar.x=q.x+(inCar.x-q.x)/d*gap;inCar.z=q.z+(inCar.z-q.z)/d*gap;inCar.v*=.6;}}}
 // Wind alters flock travel speed and gives airborne wildlife a gentle drift.
 for(const b of birds){b.a+=dt*(11+wind.speed*.22)/b.r;b.x+=wind.x*dt*.12;b.z+=wind.z*dt*.12;}
 // police
 while(cops.length<Math.min(wanted,4)){let i=0;const opts=nodes.map((n,i)=>i).filter(i=>{const d=dist(nodes[i],me);return d>70&&d<180;});i=opts.length?opts[ri(opts.length)]:nearest(me);
  cops.push(Object.assign(car(nodes[i].x,nodes[i].z,0,'sedan',0x1b2a6b),{n:i}));}
 if(!wanted)cops=[];else{routeT-=dt;if(!route||routeT<=0){route=paths(nearest(me));routeT=1;}}
 let closest=1e9,touching=false;
 for(const c of cops){
  let tx=me.x,tz=me.z;const d=dist(c,me);closest=Math.min(closest,d);
  if(!(d<60&&clear(c,me))){if(dist(nodes[c.n],c)<5)c.n=route[c.n];tx=nodes[c.n].x;tz=nodes[c.n].z;}else c.n=nearest(c);
  c.h=turnTo(c.h,Math.atan2(tx-c.x,tz-c.z),dt*4.5);
  const sp=d<4.2?0:18+wanted*2.5;c.v=sp;c.x+=Math.sin(c.h)*sp*dt;c.z+=Math.cos(c.h)*sp*dt;collide(c,1.8);lean(c,dt);
  for(const o of cops)if(o!==c&&dist(o,c)<3.6){c.x+=(c.x-o.x)*dt*3;c.z+=(c.z-o.z)*dt*3;}
  if(d<5.2)touching=true;
 }
 if(wanted){
  bust=(touching&&(!inCar||Math.abs(inCar.v)<4))?bust+dt:0;
  if(bust>1.8){const fine=Math.min(cash,150*wanted);cash-=fine;save();say('Busted! Fine $'+fine);wanted=0;cops=[];bust=0;job=null;if(inCar){inCar.v=0;inCar=null;}player.x=2*P+9;player.z=8*P-9;}
  calm=closest>80?calm+dt:0;if(calm>8){wanted=0;cops=[];say('You lost them');}
  if(wanted&&dist(me,shop)<6&&cash>=100){cash-=100;save();wanted=0;cops=[];if(inCar)inCar.col=COLORS[ri(COLORS.length)];say('Fresh paint. Cops fooled.');coin();}
 }
 if(fav&&dist(me,fav.to)<10){const f=FAVOURS[fav.id];done.add(fav.id);cash+=f[3];save();coin();speak(people[fav.id],f[2]+' (+$'+f[3]+')');talking=me;fav=null;}
 if(job){job.t-=dt;if(job.t<=0){job=null;target=spot();say('Too slow. Job lost.');}}
 if(dist(me,target)<7){
  if(job){cash+=job.pay;save();coin();say('Delivered! +$'+job.pay);job=null;do target=spot();while(dist(me,target)<60);}
  else{let t;do t=spot();while(dist(me,t)<150||dist(me,t)>600);const d=Math.abs(t.x-me.x)+Math.abs(t.z-me.z);job={t:25+d/9,pay:Math.round(50+d/2)};target=t;say('Package picked up');tone(600,.2,'triangle',.15,900);}
 }
 dragT-=dt;if(dragT<=0&&drag===null&&(inCar||player.moving))camOff*=Math.pow(.15,dt);
 shakeT=Math.max(0,shakeT-dt);
 ambience(dt,me);
}

// ---------- render ----------
const daylight=()=>Math.max(0,Math.min(1,Math.sin((clockT-6)/12*Math.PI)*2.2+.35));
const mix=(a,b,t)=>a.map((v,i)=>v+(b[i]-v)*t);
const mul=(a,b)=>{const o=new Float32Array(16);for(let i=0;i<4;i++)for(let j=0;j<4;j++)for(let k=0;k<4;k++)o[i*4+j]+=a[k*4+j]*b[i*4+k];return o;};
let eye=null;
function render(time,dt){
 const dpr=Math.min(devicePixelRatio||1,1.5),w=Math.round(cv.clientWidth*dpr),h=Math.round(cv.clientHeight*dpr);
 if(cv.width!==w||cv.height!==h){cv.width=w;cv.height=h;}
 const day=daylight(),dusk=Math.max(0,1-Math.abs(day-.45)*2.2),baseSky=mix(mix([.05,.07,.18],[.55,.78,.95],day),[.98,.58,.45],dusk*.85),sky=mix(baseSky,[.78,.84,1],lightningFlash*.72);
 gl.viewport(0,0,w,h);gl.clearColor(...sky,1);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);gl.enable(gl.DEPTH_TEST);
 const me=inCar||player,yaw=me.h+camOff,back=inCar?12+inCar.r*1.5+Math.abs(inCar.v)*.12:8.5,up=inCar?4.5+inCar.r:4.6-player.landImpact*.35;
 let want=[me.x-Math.sin(yaw)*back,up,me.z-Math.cos(yaw)*back];
 for(let k=1;k<=12;k++){const x=me.x+(want[0]-me.x)*k/12,z=me.z+(want[2]-me.z)*k/12;if(near(x,z).some(s=>s[2]-s[0]>2&&s!==undefined&&x>s[0]-.5&&x<s[2]+.5&&z>s[1]-.5&&z<s[3]+.5&&!(s[0]===LAKE[0]&&s[1]===LAKE[1]))){const f=(k-1)/12;want=[me.x+(want[0]-me.x)*f,up+(12-k)*.7,me.z+(want[2]-me.z)*f];break;}}
 if(!eye||Math.hypot(eye[0]-want[0],eye[2]-want[2])>80)eye=want.slice();eye=mix(eye,want,Math.min(1,dt*8));
 let shakeEye=eye;
 if(shakeT>0){const m=shakeT*shakeMag*1.6;shakeEye=[eye[0]+(Math.random()-.5)*m,eye[1]+(Math.random()-.5)*m*.6,eye[2]+(Math.random()-.5)*m];}
 let f=[me.x-shakeEye[0],2.6-shakeEye[1],me.z-shakeEye[2]];const fl=Math.hypot(...f);f=f.map(v=>v/fl);
 let r=[-f[2],0,f[0]];const rl=Math.hypot(...r);r=r.map(v=>v/rl);
 const u=[r[1]*f[2]-r[2]*f[1],r[2]*f[0]-r[0]*f[2],r[0]*f[1]-r[1]*f[0]],dot=a=>a[0]*shakeEye[0]+a[1]*shakeEye[1]+a[2]*shakeEye[2];
 const view=[r[0],u[0],-f[0],0,r[1],u[1],-f[1],0,r[2],u[2],-f[2],0,-dot(r),-dot(u),dot(f),1];
 const asp=w/h,t=1/Math.tan((asp<1?78:62)*Math.PI/360),nr=1,fr=1800;
 const proj=[t/asp,0,0,0,0,t,0,0,0,0,(fr+nr)/(nr-fr),-1,0,0,2*fr*nr/(nr-fr),0];
 gl.uniformMatrix4fv(U.vp,false,mul(proj,view));gl.uniform3fv(U.eye,shakeEye);
 const ang=(clockT-6)/12*Math.PI,sd=[Math.cos(ang)*.75,Math.sin(ang),-.45],sl=Math.hypot(...sd),sun=sd.map(v=>v/sl);
 gl.uniform3fv(U.sun,sun[1]>0?sun:[.3,.8,.4]);gl.uniform3fv(U.sky,sky);gl.uniform1f(U.day,day);gl.uniform1f(U.lightning,lightningFlash);gl.uniform1f(U.wetness,surfaceWetness);gl.uniform3f(U.wind,wind.x,0,wind.z);gl.uniform1f(U.windTime,wind.phase);
 draw(sun[1]>-.1?SUN:MOON,shakeEye[0]+(sun[1]>-.1?sun[0]:-sun[0])*900,Math.abs(sun[1])*900,shakeEye[2]+(sun[1]>-.1?sun[2]:-.4)*900);
 draw(landMesh,0,0,0);
 updateLakeWater(wind.phase,wind.x,wind.z,weather!=='clear');
 draw(WATER_MESH,0,0,0);
 for(const s of statics)if(Math.hypot(s.x-me.x,s.z-me.z)<520)draw(s.m,0,0,0);
 for(const c of clouds)draw(cloud,((c.x+time*2+700)%1900)-700,c.y,c.z);
 if(weather!=='clear')draw(rainMesh,me.x,0,me.z,Math.atan2(wind.x,wind.z)*.16+Math.sin(time*.32)*.035);
 draw(DEBRIS_MESH,me.x,0,me.z);
 const see=(o,d)=>Math.abs(o.x-me.x)<d&&Math.abs(o.z-me.z)<d;
 // Small lake boats rise and fall with the same computed water surface.
 for(const b of floatBoats)if(see(b,260)){
  const bob=waterHeightAt(b.x,b.z,wind.phase,wind.x,wind.z,weather!=='clear')-WATER_BASE;
  draw(b.m,0,bob+Math.sin(time*.7+b.phase)*.012,0);
 }
 gl.enable(gl.POLYGON_OFFSET_FILL);gl.polygonOffset(-1,-4);
 for(const c of cars)if(see(c,300))shadow(c.x,c.z,c.r,1.1);
 for(const c of cops)shadow(c.x,c.z,2.1);
 for(const p of people)if(see(p,170))shadow(p.x,p.z,.55);
 if(!inCar)shadow(player.x,player.z,.55,1/(1+player.y*.28));
 for(const q of animals)if(see(q,300))shadow(q.x,q.z,SPEC[q.k].L*.4);
 gl.disable(gl.POLYGON_OFFSET_FILL);
 for(const c of cars)if(see(c,300))draw(carMesh(c.type,c.col),c.x,c.susp+c.waterY,c.z,c.h,c.pitch,c.roll);
 const flash=Math.floor(time*6)%2;
 for(const c of cops){draw(carMesh('sedan',c.col),c.x,c.susp+c.waterY,c.z,c.h,c.pitch,c.roll);child(flash?RED:DARK,c,c.h,-.45,2.42,-.4,0,0,1,c.susp);child(flash?DARK:BLUE,c,c.h,.45,2.42,-.4,0,0,1,c.susp);}
 for(const p of people)if(see(p,170))drawMan(p);
 if(!inCar)drawMan(player,player.y);
 for(const q of animals)if(see(q,300))drawAnimal(q,time);
 for(const b of birds){const x=b.x+Math.cos(b.a)*b.r,z=b.z+Math.sin(b.a)*b.r;if(!see({x,z},350))continue;const y=b.y+Math.sin(time+b.p),hd=Math.atan2(-Math.sin(b.a),Math.cos(b.a)),fl=Math.sin(time*9+b.p)*.6,o={x,z};
  draw(birdBody,x,y,z,hd);child(WL,o,hd,0,y,0,0,-fl);child(WR,o,hd,0,y,0,0,fl);}
 const mark=(o,k)=>{draw(MARK[k][0],o.x,0,o.z,time);draw(MARK[k][1],o.x,5+Math.sin(time*3)*.5,o.z,time*2);};
 mark(target,'job');if(wanted)mark(shop,'shop');if(fav)mark(fav.to,'fav');
 // gem over nearby people who still have something to tell
 for(const p of people)if(see(p,50)&&!heard.has(p.id))draw(MARK.fav[1],p.x,4.2+Math.sin(time*3+p.id)*.15,p.z,time*2,0,0,.28);
}
const mc=$('map').getContext('2d');
function hud(){
 const me=inCar||player;mc.setTransform(1,0,0,1,0,0);mc.fillStyle='#5f8a46';mc.fillRect(0,0,600,600);mc.save();
 if(bigMap){mc.translate(300,300);mc.scale(.45,.45);mc.translate(-240,-89);}
 else{mc.translate(300,300);mc.rotate(me.h-Math.PI);mc.scale(3,3);mc.translate(-me.x,-me.z);}
 mc.fillStyle='#e8cf92';mc.fillRect(-600,500,1700,98);mc.fillStyle='#2a86ad';mc.fillRect(-600,598,1700,500);mc.fillRect(LAKE[0],LAKE[1],160,130);
 mc.fillStyle='#b9a35e';mc.fillRect(425,-315,370,290);mc.fillStyle='#8f8a9c';mc.fillRect(0,0,MAX,MAX);
 mc.strokeStyle='#2f3040';mc.lineWidth=14;mc.beginPath();for(const s of SEG){mc.moveTo(s[0],s[1]);mc.lineTo(s[2],s[3]);}mc.stroke();
 const dot=(o,c,r)=>{mc.fillStyle=c;mc.beginPath();mc.arc(o.x,o.z,r,0,7);mc.fill();};
 for(const c of cops)dot(c,'#2e8bff',5);
 const pin=(o,c)=>{if(!bigMap){const d=dist(o,me),m=Math.min(1,82/(d||1));o={x:me.x+(o.x-me.x)*m,z:me.z+(o.z-me.z)*m};}dot(o,c,bigMap?12:5);};
 pin(target,'#ffc43d');if(wanted)pin(shop,'#4be3b0');if(fav)pin(fav.to,'#ff4f8b');
 if(bigMap){mc.fillStyle='#fff';mc.font='bold 26px system-ui';mc.textAlign='center';for(const p of Object.values(PLACE))mc.fillText(p.n.replace('the ',''),p.x,p.z-8);
  mc.save();mc.translate(me.x,me.z);mc.rotate(Math.PI-me.h);mc.fillStyle='#ff4f8b';mc.beginPath();mc.moveTo(0,-24);mc.lineTo(15,15);mc.lineTo(-15,15);mc.fill();mc.restore();}
 mc.restore();if(!bigMap){mc.fillStyle='#ff4f8b';mc.beginPath();mc.moveTo(300,270);mc.lineTo(321,322);mc.lineTo(279,322);mc.fill();}
 $('cash').textContent='$'+cash;$('stars').textContent=wanted?'★'.repeat(wanted)+'☆'.repeat(5-wanted):'';
 $('speed').textContent=inCar?Math.round(Math.abs(inCar.v)*4)+' km/h':'On foot';
 $('clock').textContent=String(clockT|0).padStart(2,'0')+':'+String((clockT%1*6|0)*10).padStart(2,'0');
 $('goal').textContent=(job?'Deliver the package: '+Math.ceil(job.t)+'s, $'+job.pay:wanted?'Escape the police or reach the green paint shop':fav?'Favour: go to '+fav.to.n:'Yellow beacon: a job. People with pink gems have stories.')+' · Stories '+heard.size+'/'+people.length+' · '+weather.toUpperCase()+' · Wind '+wind.speed.toFixed(1)+' m/s';
 const p=!inCar&&!talking&&nearPerson();$('hint').textContent=p?'Press T to talk to '+p.name:'';
}
let last=0;
function loop(ms){const time=ms/1000,dt=Math.min(.05,time-last||.016);last=time;if(playing)update(dt);render(time,dt);hud();requestAnimationFrame(loop);}
requestAnimationFrame(loop);