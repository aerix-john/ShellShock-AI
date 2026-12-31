// ---------- map ----------
const P=60,N=8,MAX=P*N,B={x0:-420,x1:900,z0:-420,z1:598};
let seed=11;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
const pick=a=>a[Math.floor(rnd()*a.length)];
const CH=160,chunks=new Map();
function chunk(x,z){const i=Math.floor(x/CH),j=Math.floor(z/CH),k=i+','+j;let c=chunks.get(k);if(!c)chunks.set(k,c={a:[],x:(i+.5)*CH,z:(j+.5)*CH});return c.a;}
// collision boxes kept in a coarse grid
const grid=new Map(),CELL=30;
function solid(x0,z0,x1,z1){const s=[x0,z0,x1,z1];for(let i=Math.floor(x0/CELL);i<=Math.floor(x1/CELL);i++)for(let j=Math.floor(z0/CELL);j<=Math.floor(z1/CELL);j++){const k=i*1000+j;if(!grid.has(k))grid.set(k,[]);grid.get(k).push(s);}}
const near=(x,z)=>{const out=[],i=Math.floor(x/CELL),j=Math.floor(z/CELL);for(let a=-1;a<=1;a++)for(let b=-1;b<=1;b++){const l=grid.get((i+a)*1000+j+b);if(l)out.push(...l);}return out;};
const blocked=(x,z,pad=0)=>{const l=grid.get(Math.floor(x/CELL)*1000+Math.floor(z/CELL));return !!l&&l.some(s=>x>s[0]-pad&&x<s[2]+pad&&z>s[1]-pad&&z<s[3]+pad);};

// roads are straight, axis-aligned segments; crossings become graph nodes
const SEG=[];
for(let i=0;i<=N;i++){SEG.push([i*P,0,i*P,MAX]);if(i<N)SEG.push([0,i*P,MAX,i*P]);}
SEG.push([-320,MAX,800,MAX],[-320,-320,800,-320],[-320,-320,-320,MAX],[800,-320,800,MAX],
 [240,-320,240,0],[-320,240,0,240],[MAX,240,800,240],
 [-320,-180,-140,-180],[-220,-260,-220,-120],[-260,-120,-140,-120],[-140,-180,-140,-120],
 [620,-150,800,-150]);
const nodes=[],nodeAt=new Map();
function node(x,z){const k=x+','+z;if(!nodeAt.has(k)){nodeAt.set(k,nodes.length);nodes.push({x,z,to:[]});}return nodeAt.get(k);}
for(const s of SEG){const h=s[1]===s[3],pts=[h?s[0]:s[1],h?s[2]:s[3]];
 for(const t of SEG){if((t[1]===t[3])===h)continue;const at=h?t[0]:t[1],line=h?s[1]:s[0],lo=h?t[1]:t[0],hi=h?t[3]:t[2];
  if(at>=pts[0]&&at<=Math.max(pts[0],pts[1])&&line>=lo&&line<=hi)pts.push(at);}
 const u=[...new Set(pts)].sort((a,b)=>a-b);
 for(let i=1;i<u.length;i++){const a=h?node(u[i-1],s[1]):node(s[0],u[i-1]),b=h?node(u[i],s[1]):node(s[0],u[i]);if(!nodes[a].to.includes(b)){nodes[a].to.push(b);nodes[b].to.push(a);}}}
const onRoad=(x,z,pad=9)=>SEG.some(s=>x>s[0]-pad&&x<s[2]+pad&&z>s[1]-pad&&z<s[3]+pad);

// ground
const land=[];
box(land,240,-1.2,89,1800,2,1018,0x6f9a4c);        // grass
box(land,610,-1.15,-170,370,2,290,0xc2a55c);       // savanna
box(land,240,-1.1,550,1800,2,100,0xf2d79b);        // beach
box(land,240,-1.6,1100,2400,2,1000,0x1f86ad);      // sea
box(land,240,-.1,240,MAX+16,.2,MAX+16,0x8d8a96);   // city ground
const LAKE=[-250,70,-90,200],WATER_BASE=.24;
box(land,-170,-.06,135,176,.2,146,0xd9c28a);box(land,-170,0,135,160,.2,130,0x2a93c4);
// The lake surface is a small deforming triangle grid. Its height field combines
// wind-aligned swells, crossing ripples and extra rain impacts.
const isWater=(x,z)=>x>LAKE[0]+.5&&x<LAKE[2]-.5&&z>LAKE[1]+.5&&z<LAKE[3]-.5;
function surfaceAt(x,z,wetness=0){
 const wet=Math.max(0,Math.min(1,wetness));
 if(isWater(x,z))return{kind:'water',grip:.2,drive:.24,maxSpeed:.28,drag:.12,roughness:.015};
 if(onRoad(x,z,7))return{kind:'asphalt',grip:1-wet*.42,drive:1,maxSpeed:1,drag:.055+wet*.16,roughness:.012};
 const sand=z>500||(x>425&&x<800&&z>-315&&z<-25);
 if(sand)return{kind:'sand',grip:.55-wet*.12,drive:.55,maxSpeed:.76,drag:.3+wet*.18,roughness:.12};
 return{kind:'grass',grip:.7-wet*.16,drive:.72,maxSpeed:.82,drag:.2+wet*.16,roughness:.075};
}
function waterHeightAt(x,z,time,wx=0,wz=0,rain=false){
 const speed=Math.hypot(wx,wz),dx=speed>.01?wx/speed:.8,dz=speed>.01?wz/speed:-.6;
 const swell=(x*dx+z*dz)*.105-time*(.95+speed*.07);
 const cross=x*.11-z*.14+time*.68;
 const amp=.03+Math.min(12,speed)*.0045;
 const tide=.075*Math.sin(time*.017)+.035*Math.sin(time*.0068+1.1);
 const rainRipple=rain?Math.sin(x*.31+time*2.2)*Math.sin(z*.29-time*1.7)*.014:0;
 return WATER_BASE+tide+Math.sin(swell)*amp+Math.sin(cross)*.022+rainRipple;
}
function lakeWaterGeometry(time,wx,wz,rain){
 const a=[],cols=24,rows=20,x0=LAKE[0],x1=LAKE[2],z0=LAKE[1],z1=LAKE[3],col=0x247e9b;
 for(let ix=0;ix<cols;ix++)for(let iz=0;iz<rows;iz++){
  const xa=x0+(x1-x0)*ix/cols,xb=x0+(x1-x0)*(ix+1)/cols;
  const za=z0+(z1-z0)*iz/rows,zb=z0+(z1-z0)*(iz+1)/rows;
  const p=[xa,waterHeightAt(xa,za,time,wx,wz,rain),za];
  const q=[xa,waterHeightAt(xa,zb,time,wx,wz,rain),zb];
  const r=[xb,waterHeightAt(xb,zb,time,wx,wz,rain),zb];
  const t=[xb,waterHeightAt(xb,za,time,wx,wz,rain),za];
  tri(a,p,q,r,col,4);tri(a,p,r,t,col,4);
 }
 return a;
}
const WATER_MESH=dynamicMesh(lakeWaterGeometry(0,1.8,-.7,false));
function updateLakeWater(time,wx,wz,rain){updateDynamicMesh(WATER_MESH,lakeWaterGeometry(time,wx,wz,rain));}
// far mountains ringing the north and sides
for(let x=-800;x<1300;x+=170){const h=90+rnd()*90;cyl(land,x,h/2-2,-640-rnd()*120,150,0,h,0x5d7490,7);}
cyl(land,330,150,-800,330,40,300,0x55688a,9);cyl(land,330,318,-800,41,0,38,0xf4f6ff,9);
for(let z=-500;z<400;z+=160){cyl(land,-640,45,z,120,0,95,0x557a58,7);cyl(land,1120,55,z+60,130,0,115,0x557a58,7);}

// roads
for(const s of SEG){const h=s[1]===s[3],len=h?s[2]-s[0]:s[3]-s[1],n=Math.ceil(len/30);
 for(let i=0;i<n;i++){const t=(i+.5)*len/n,x=h?s[0]+t:s[0],z=h?s[1]:s[1]+t,a=chunk(x,z),l=len/n+.1;
  box(a,x,.01+(h?0:.012),z,h?l:14,.12,h?14:l,0x383a46,5);
  for(const e of [-6.3,6.3])box(a,h?x:x+e,.08,h?z+e:z,h?l:.25,.04,h?.25:l,0xdcdcd2);}
 for(let t=3;t<len;t+=7){const x=h?s[0]+t:s[0],z=h?s[1]:s[1]+t;if(nodes.some(q=>Math.abs(q.x-x)<10&&Math.abs(q.z-z)<10))continue;box(chunk(x,z),x,.09,z,h?3:.35,.04,h?.35:3,0xffcf4a);}}
for(const q of nodes){const a=chunk(q.x,q.z);box(a,q.x,.1,q.z,13.9,.03,13.9,0x383a46,5);
 if(q.x>=0&&q.x<=MAX&&q.z>=0&&q.z<=MAX)for(const o of q.to){const dx=Math.sign(nodes[o].x-q.x),dz=Math.sign(nodes[o].z-q.z);for(let k=-5;k<=5;k+=2)box(a,q.x+dx*9+(dz?k:0),.11,q.z+dz*9+(dx?k:0),dx?2.6:1,.03,dz?2.6:1,0xe8e8e0);}}

// props
function tree(x,z,s=1,col){const a=chunk(x,z);groundShadow(a,x,z,1.8*s,1.6*s);cyl(a,x,1.5*s,z,.45*s,.3*s,3*s,0x70482f,6,1,7);const c=col||pick([0x3f8f4d,0x4aa35a,0x2f7a47]);ball(a,x,4*s,z,2.2*s,2*s,2.2*s,c,7,6);ball(a,x+.9*s,5*s,z+.4*s,1.4*s,1.3*s,1.4*s,c,6,6);solid(x-.5,z-.5,x+.5,z+.5);}
function palm(x,z){const a=chunk(x,z);for(let k=0;k<5;k++)cyl(a,x+k*k*.05,.7+k*1.35,z,.42-k*.04,.38-k*.04,1.4,0x9a6b45,6,1,7);
 for(let k=0;k<7;k++){const t=k/7*6.283,c=Math.cos(t),s=Math.sin(t),g=rgb(0x2faa62),o=[x+1,7,z],tip=[o[0]+c*3.6,6.1,o[2]+s*3.6],l=[o[0]+c*1.8-s*.7,7.6,o[2]+s*1.8+c*.7],r=[o[0]+c*1.8+s*.7,7.6,o[2]+s*1.8-c*.7];tri(a,o,l,tip,g,6);tri(a,o,tip,r,g,6);}
 solid(x-.5,z-.5,x+.5,z+.5);}
function acacia(x,z){const a=chunk(x,z);groundShadow(a,x,z+1,3.2,2.8);cyl(a,x,2.6,z,.5,.3,5.2,0x6b4a30,6,1,7);ball(a,x,5.8,z,4.6,1,4.6,0x6f8f3a,9,6);ball(a,x+1.5,6.6,z-1,2.6,.8,2.6,0x7c9a40,7,6);solid(x-.5,z-.5,x+.5,z+.5);}
function lamp(x,z){const a=chunk(x,z);cyl(a,x,3,z,.16,.12,6,0x2c2f3a,5);ball(a,x,6.2,z,.45,.35,.45,0xffe9a8,6,2);solid(x-.2,z-.2,x+.2,z+.2);}
function tower(x,z,w,h){const a=chunk(x,z),col=pick([0x87a3c0,0xc0c7d2,0x76b8ae,0xd2a98d,0x8d84b5,0x5c729a,0xaab0bb,0x93988f]);
 groundShadow(a,x,z+w*.55,w*.72,w*.58);box(a,x,2.5,z,w+2,5,w+2,0x4a4860);box(a,x,3,z,w+2.1,1.6,w+2.1,0xffd38a,2);
 const h1=h*(.6+rnd()*.15);box(a,x,5+h1/2,z,w,h1,w,col,1);box(a,x,5.3+h1,z,w+.6,.6,w+.6,0xeeeae2);
 if(rnd()<.5){box(a,x,5+h1+(h-h1)/2,z,w*.7,h-h1,w*.7,col,1);box(a,x,5.3+h,z,w*.45,.8,w*.45,0x555266);}
 else{cyl(a,x,5+h1+(h-h1)/2,z,w*.42,w*.3,h-h1,col,10,1,1);}
 cyl(a,x,h+10,z,.25,.05,9,0xd0d0d8,5);ball(a,x,h+14.6,z,.5,.5,.5,0xff4455,6,2);solid(x-w/2-1,z-w/2-1,x+w/2+1,z+w/2+1);}
function block(x,z,w,d,h,col){const a=chunk(x,z);groundShadow(a,x,z+d*.42,w*.62,d*.5);box(a,x,h/2,z,w,h,d,col,1);box(a,x,h+.3,z,w+.5,.6,d+.5,0xece6da);box(a,x,1.4,z,w+.2,2.8,d+.2,pick([0x5a4a62,0x3f5566,0x6d4a44]));
 box(a,x,3,z,w+1.2,.25,d+1.2,pick([0xc75f80,0x3a9bbf,0xd9a53c,0x3fa374]));box(a,x+w*.2,h+1.1,z-d*.2,w*.3,1.2,d*.3,0x8b8898);if(rnd()<.4)cyl(a,x-w*.2,h+2,z+d*.2,1.4,1.4,2.6,0xb8865c,8);
 solid(x-w/2,z-d/2,x+w/2,z+d/2);}
function house(x,z,w,d,col,roof){const a=chunk(x,z);groundShadow(a,x,z+d*.45,w*.58,d*.42);box(a,x,2.2,z,w,4.4,d,col);slab(a,x,4.4,z,[[-d/2-.6,0],[d/2+.6,0],[0,3]],w+.8,roof);
 box(a,x,1.3,z+d/2+.05,1.6,2.6,.1,0x6b4330);box(a,x,1.3,z-d/2-.05,1.6,2.6,.1,0x6b4330);
 for(const s of [-1,1])for(const t of [-1,1])box(a,x+s*w*.3,2.4,z+t*(d/2+.04),1.5,1.4,.1,0xffe3a0,2);box(a,x+w*.25,6.4,z-d*.2,.8,2,.8,0x8d5a4a);solid(x-w/2,z-d/2,x+w/2,z+d/2);}

// city blocks
const PARKS=['1,5','6,2','4,6'];
for(let i=0;i<N;i++)for(let j=0;j<N;j++){
 const cx=i*P+P/2,cz=j*P+P/2,a=chunk(cx,cz),S=P-14;
 box(a,cx,.12,cz,S,.24,S,0xc4bfc6);
 const S2=S/2-1.4;for(const sx of [-1,1])for(const sz of [-1,1]){lamp(cx+sx*S2,cz+sz*S2*.55);}
 if(PARKS.includes(i+','+j)){box(a,cx,.26,cz,S-8,.08,S-8,0x58a95a);box(a,cx,.32,cz,S-8,.04,3,0xd8c49a);box(a,cx,.33,cz,3,.04,S-8,0xd8c49a);
  cyl(a,cx,.8,cz,4,4,1.2,0xd5d0c8,12);cyl(a,cx,1.45,cz,3.5,3.5,.2,0x4cc3e6,12);cyl(a,cx,2.6,cz,.6,.3,3,0xd5d0c8,8);ball(a,cx,4.3,cz,.8,.6,.8,0xbfefff,8);solid(cx-4,cz-4,cx+4,cz+4);
  for(let k=0;k<12;k++){const sx=k%2?1:-1,sz=k%4<2?1:-1;tree(cx+sx*(5+rnd()*11),cz+sz*(5+rnd()*11),.8+rnd()*.5,rnd()<.25?0xb06ad0:0);}continue;}
 const down=i>=2&&i<=5&&j>=2&&j<=5;
 if(down){if(rnd()<.45)tower(cx,cz,22+rnd()*6,80+rnd()*70);else for(const d of [-1,1]){tower(cx+d*9,cz+d*9,12+rnd()*3,40+rnd()*55);tree(cx-d*11,cz+d*11,.8);}}
 else if(i===0||j===0||i===N-1){for(const sx of [-1,1])for(const sz of [-1,1]){house(cx+sx*10,cz+sz*10,9+rnd()*2,8+rnd()*2,pick([0xe0bb8d,0xcf9690,0xaecbba,0xeee8dc,0xb6a7cd,0xd7ceb8]),pick([0xb5473c,0x445a7a,0x7a4a3a]));}tree(cx,cz,1.1);tree(cx+2,cz+15,.8);tree(cx-3,cz-15,.8);}
 else{for(const sx of [-1,1])for(const sz of [-1,1])block(cx+sx*9.5,cz+sz*9.5,13+rnd()*3,13+rnd()*3,9+rnd()*18,pick([0xcf8a9c,0x7cb6b0,0xdcb98f,0xa392c4,0xeae4d8,0x7f93ad,0xd1917a,0xaaa89c]));}
}

// landmarks
const PLACE={lighthouse:{x:700,z:540,n:'the lighthouse'},farm:{x:650,z:-170,n:'Green Acres farm'},village:{x:-180,z:-180,n:'Kilima village'},pier:{x:-76,z:135,n:'the lake pier'},
 gate:{x:420,z:-300,n:'the safari gate'},park:{x:90,z:343,n:'Jacaranda park'},tower:{x:240,z:270,n:'the clock tower'},beach:{x:120,z:525,n:'Sunset beach'},mill:{x:-280,z:-60,n:'the old windmill'},market:{x:-60,z:266,n:'the roadside market'}};
{const a=chunk(700,556);for(let k=0;k<6;k++)cyl(a,700,2+k*4,556,4.4-k*.4,4-k*.4,4,k%2?0xe8453c:0xf6f2ea,10);cyl(a,700,25.5,556,2.2,2.2,3,0xffe27a,10,1,2);cyl(a,700,28,556,2.8,0,2.4,0x35354a,10);solid(695,551,705,561);}
{const a=chunk(226,262);box(a,226,11,262,5,22,5,0xc9a27a);for(const s of [-1,1]){cyl(a,226+s*2.6,18,262,1.8,1.8,.2,0xfdf8e8,12,0,2);cyl(a,226,18,262+s*2.6,1.8,1.8,.2,0xfdf8e8,12,2,2);}cyl(a,226,24.5,262,4,0,5,0x7a3b36,4);solid(223,259,229,265);}
for(let k=0;k<12;k++){const x=40+k*38+rnd()*10,z=545+rnd()*20;if(Math.abs(x-120)<14)continue;const a=chunk(x,z),c=pick([0xff4f8b,0x2ec4ff,0xffc43d,0xffffff]);cyl(a,x,1.4,z,.1,.1,2.8,0xe0e0e0,5);cyl(a,x,3,z,2.6,0,.9,c,9);box(a,x+2,.2,z+1,1.2,.15,2.6,0x4be3b0);}
for(let x=-300;x<790;x+=26)if(Math.abs(x-700)>14){palm(x+rnd()*6,494+rnd()*5);}
{const a=chunk(-84,135);box(a,-96,.35,135,22,.3,4,0x9c7450);for(let x=-106;x<-86;x+=4)for(const z of [133,137])cyl(a,x,.3,z,.3,.3,1.2,0x6b4a30,5);}
const floatBoats=[];
for(const [x,z,c] of [[-150,110,0xff6b35],[-200,170,0xf4f4f4]]){
 const b=[];slab(b,x,.1,z,[[-3,.9],[3,.9],[2,0],[-2,0]],2,c);cyl(b,x,2.6,z,.08,.08,3.6,0x6b4a30,5);slab(b,x,1.6,z+.9,[[0,0],[2,0],[0,2.6]],.1,0xffffff);
 floatBoats.push({x,z,m:mesh(b),phase:floatBoats.length*2.1});
}
for(const [x,z] of [[-250,-205],[-192,-205],[-165,-205],[-250,-150],[-190,-150],[-165,-150],[-192,-97],[-245,-97],[-118,-150]])house(x,z,9,8,pick([0xe6b98a,0xf0d9b0,0xd99a7a]),pick([0xb5473c,0x8a6b3a,0x3f7a6a]));
{const a=chunk(650,-190);house(650,-200,16,11,0xc1443a,0x6d2b28);house(615,-195,9,8,0xf0d9b0,0x445a7a);cyl(a,675,7,-200,3.4,3.4,14,0xc9ccd4,10);ball(a,675,14,-200,3.4,2,3.4,0x9aa0ac,10);solid(672,-204,679,-196);
 for(let x=600;x<=760;x+=8)for(const z of [-138,-60])if(z<-60||x<700){const b=chunk(x,z);box(b,x,.8,z,.3,1.6,.3,0x8a6a45);box(b,x+4,1.2,z,8,.15,.12,0x8a6a45);}
 for(let x=505;x<600;x+=6)for(let z=-132;z<-40;z+=5){const b=chunk(x,z);box(b,x,.7,z,1.2,1.4,3.6,(x/6|0)%2?0x6faa3c:0xd9b33c);}}
{const a=chunk(-280,-60);cyl(a,-292,9,-60,3.5,2,18,0xd9cfc0,8);cyl(a,-292,19.5,-60,2.8,0,3,0x7a3b36,8);solid(-296,-64,-288,-56);}
{const a=chunk(420,-300);for(const x of [408,432])box(a,x,4,-308,2,8,2,0x7a5434);box(a,420,8.4,-308,28,1.6,1,0x9c7450);solid(407,-309,409,-307);solid(431,-309,433,-307);}
for(let k=0;k<6;k++){const x=-70+k*7,a=chunk(x,256);box(a,x,.9,256,4,1.8,3,0x9c7450);slab(a,x,3,256,[[-2,0],[2,0],[0,1.2]],4.6,pick([0xff4f8b,0xffc43d,0x2ec4ff,0x4be3b0]));for(const s of [-1.8,1.8])cyl(a,x+s,2.3,257.3,.08,.08,1.6,0x6b4a30,4);for(let j=0;j<5;j++)ball(a,x-1.5+j*.75,2,256.6,.35,.35,.35,pick([0xff8a2a,0xe0342f,0x7ac943,0xffd23a]),6);solid(x-2,254.5,x+2,257.5);}
// wild trees
for(let k=0;k<900;k++){const x=-410+rnd()*1300,z=-410+rnd()*890;
 if((x>-14&&x<MAX+14&&z>-14)||z>476||onRoad(x,z,12)||(x>LAKE[0]-12&&x<LAKE[2]+30&&z>LAKE[1]-12&&z<LAKE[3]+12)||(x>-275&&x<-105&&z>-230&&z<-80)||(x>495&&x<780&&z>-225&&z<-30)||Object.values(PLACE).some(p=>Math.hypot(p.x-x,p.z-z)<18))continue;
 if(x>420&&z<-20){if(rnd()<.35)acacia(x,z);}else tree(x,z,.8+rnd()*.8);}

const landMesh=mesh(land),statics=[...chunks.values()].map(c=>({x:c.x,z:c.z,m:mesh(c.a)}));
