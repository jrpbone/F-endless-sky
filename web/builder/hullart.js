/* paints a ship seen from above out of parts and drawn shapes. x: sideways, y: along the ship, 100 is one ship length. the nose is up.
   every part is painted once at full quality and kept. moving it only moves the finished picture, so nothing gets blurry */
const HullArt=(()=>{
 const K=10,PAD=3;/* picture points for one unit, and the empty border */
 /* shapes in a box from -.5 to .5 */
 const R=(x,y,w,h,r=0)=>c=>{x-=0;const a=x-w/2,b=y-h/2;if(!r){c.rect(a,b,w,h);return}c.moveTo(a+r,b);c.lineTo(a+w-r,b);c.quadraticCurveTo(a+w,b,a+w,b+r);c.lineTo(a+w,b+h-r);c.quadraticCurveTo(a+w,b+h,a+w-r,b+h);c.lineTo(a+r,b+h);c.quadraticCurveTo(a,b+h,a,b+h-r);c.lineTo(a,b+r);c.quadraticCurveTo(a,b,a+r,b)},
  E=(x,y,a,b=a)=>c=>c.ellipse(x,y,a,b,0,0,7),P=(...q)=>c=>{c.moveTo(q[0],q[1]);for(let i=2;i<q.length;i+=2)c.lineTo(q[i],q[i+1])},C=f=>f,
  many=(...f)=>c=>{for(const q of f){q(c);c.closePath()}},row=(n,f)=>many(...Array.from({length:n},(_,i)=>f(i,n>1?i/(n-1):.5)));
 /* a layer: shape, height in units, width of the round edge, what it is made of.
    hull: your color with plates, plain: your color, deep: your color but darker, steel, dark, black, glass, glow, lamp, slats, rings, paint, warn */
 const L=(f,z,e,m,o)=>({f,z,e,m,...o});
 const nose=c=>{c.moveTo(0,-.5);c.bezierCurveTo(.32,-.46,.5,-.22,.5,.1);c.lineTo(.42,.5);c.lineTo(-.42,.5);c.lineTo(-.5,.1);c.bezierCurveTo(-.5,-.22,-.32,-.46,0,-.5)};
 const bell=(x,w,y0,y1)=>c=>{c.moveTo(x-w*.32,y0);c.lineTo(x+w*.32,y0);c.bezierCurveTo(x+w*.36,y0+(y1-y0)*.4,x+w*.5,y0+(y1-y0)*.6,x+w*.5,y1);c.lineTo(x-w*.5,y1);c.bezierCurveTo(x-w*.5,y0+(y1-y0)*.6,x-w*.36,y0+(y1-y0)*.4,x-w*.32,y0)};
 const W1=P(-.5,-.36,-.16,-.5,.5,.2,.5,.5,-.5,.36),glassy=c=>{c.moveTo(0,-.5);c.bezierCurveTo(.42,-.45,.5,0,.4,.5);c.lineTo(-.4,.5);c.bezierCurveTo(-.5,0,-.42,-.45,0,-.5)};
 /* name, group, size, on both sides, layers, what it does in the game */
 const D={
  hull:['Nose body','Hull',30,90,0,[L(nose,4,6,'hull')]],
  wedge:['Wedge','Hull',30,85,0,[L(P(-.1,-.5,.1,-.5,.5,.32,.38,.5,-.38,.5,-.5,.32),4,5,'hull')]],
  block:['Block','Hull',28,70,0,[L(P(-.4,-.5,.4,-.5,.5,-.42,.5,.42,.4,.5,-.4,.5,-.5,.42,-.5,-.42),4,3,'hull')]],
  disc:['Disc','Hull',44,44,0,[L(E(0,0,.5),4,7,'hull'),L(E(0,0,.26),1.4,1.5,'deep'),L(E(0,0,.17),.8,1.2,'hull')]],
  spine:['Spine','Hull',10,46,0,[L(P(-.3,-.5,.3,-.5,.5,-.38,.5,.5,-.5,.5,-.5,-.38),2.2,1.6,'hull'),L(row(7,(i,t)=>R(0,-.3+t*.68,.6,.035)),-.5,.3,'dark')]],
  armor:['Armor','Hull',16,26,1,[L(P(-.5,-.3,-.1,-.5,.5,-.34,.5,.36,.1,.5,-.5,.34),2,1.4,'plain'),L(P(-.34,-.2,-.06,-.34,.34,-.22,.34,.24,.06,.34,-.34,.22),1.1,1,'plain'),L(many(E(-.36,-.24,.035,.022),E(.4,-.27,.035,.022),E(.4,.29,.035,.022),E(-.36,.26,.035,.022)),.6,.4,'steel')]],
  neck:['Neck','Hull',9,30,0,[L(P(-.5,-.5,.5,-.5,.3,-.2,.3,.2,.5,.5,-.5,.5,-.3,.2,-.3,-.2),2.6,2,'hull'),L(many(R(0,-.2,.7,.05),R(0,0,.7,.05),R(0,.2,.7,.05)),.7,.6,'steel')]],
  wing:['Wing','Wings',30,34,1,[L(W1,1.8,1.6,'hull'),L(P(-.5,-.2,-.1,-.36,.42,.2,.42,.28,-.5,.12),.5,.6,'plain'),L(P(-.5,.3,.42,.41,.42,.45,-.5,.345),-.7,.3,'dark')]],
  delta:['Delta wing','Wings',28,54,1,[L(P(-.5,-.5,.5,.34,.5,.44,.2,.5,-.5,.42),1.8,1.6,'hull'),L(P(-.5,-.2,.16,.3,.1,.34,-.5,.06),.6,.6,'deep'),L(P(-.36,.36,.16,.43,.16,.47,-.36,.4),-.6,.3,'dark')]],
  swept:['Swept wing','Wings',36,30,1,[L(P(-.5,-.5,-.3,-.5,.5,.3,.5,.5,.34,.5,-.5,0),1.7,1.3,'hull'),L(P(-.5,-.34,-.34,-.38,.36,.36,.3,.4),.6,.5,'deep'),L(R(.46,.38,.08,.3,.03),1.4,.9,'steel')]],
  fin:['Fin','Wings',14,18,1,[L(P(-.5,-.5,-.1,-.42,.5,.4,.3,.5,-.5,.3),1.6,1.2,'plain'),L(P(-.4,-.3,-.16,-.26,.18,.26,-.4,.14),.5,.5,'deep')]],
  claw:['Claw','Wings',22,42,1,[L(c=>{c.moveTo(-.5,.5);c.bezierCurveTo(.9,.4,.6,-.4,.05,-.5);c.bezierCurveTo(.25,-.1,.1,.1,-.5,.16)},2.8,3,'hull'),L(c=>{c.moveTo(-.4,.38);c.bezierCurveTo(.5,.3,.42,-.2,.16,-.34);c.bezierCurveTo(.32,-.05,.24,.18,-.4,.28)},.8,.8,'deep')]],
  stub:['Short wing','Wings',16,22,1,[L(P(-.5,-.42,.3,-.24,.5,-.05,.5,.32,-.5,.5),2,1.5,'hull'),L(R(.36,.12,.16,.6,.06),1,.8,'steel'),L(many(R(-.2,-.02,.4,.05),R(-.2,.12,.4,.05),R(-.2,.26,.4,.05)),-.6,.3,'dark')]],
  strut:['Strut','Wings',20,6,1,[L(P(-.5,-.4,.5,-.24,.5,.24,-.5,.4),1.6,1.2,'steel'),L(row(5,(i,t)=>R(-.36+t*.72,0,.05,.7)),.4,.4,'dark')]],
  engine:['Engine','Engines',10,16,1,[L(R(0,-.32,.72,.36,.1),2.6,1.8,'plain'),L(bell(0,1,-.18,.5),2.2,2.2,'rings'),L(R(0,-.16,.86,.09,.03),1,.6,'steel'),L(R(0,.46,.74,.08,.03),-1,.8,'glow')],'engine'],
  twin:['Twin engine','Engines',18,18,1,[L(R(0,-.28,.96,.44,.1),2.6,1.8,'hull'),L(many(bell(-.25,.46,-.1,.5),bell(.25,.46,-.1,.5)),2,1.8,'rings'),L(R(0,-.08,.98,.08,.02),.8,.5,'steel'),L(many(R(-.25,.46,.34,.07,.03),R(.25,.46,.34,.07,.03)),-1,.7,'glow')],'engine'],
  block3:['Big engine','Engines',30,22,0,[L(R(0,-.24,1,.52,.08),3.2,2.2,'hull'),L(many(bell(-.33,.32,0,.5),bell(0,.32,0,.5),bell(.33,.32,0,.5)),2.2,1.8,'rings'),L(R(0,.02,1,.07,.02),.9,.5,'steel'),L(R(0,-.28,.7,.2,.04),-.6,.5,'slats'),L(many(R(-.33,.465,.22,.06,.02),R(0,.465,.22,.06,.02),R(.33,.465,.22,.06,.02)),-1,.7,'glow')],'engine'],
  ion:['Ion drive','Engines',14,14,1,[L(E(0,0,.5),2.6,2,'plain'),L(E(0,0,.4),-.8,.8,'dark'),L(E(0,0,.33),.4,.6,'glow'),L(E(0,0,.2),1.4,1.2,'steel'),L(many(R(0,-.36,.06,.24),R(0,.36,.06,.24),R(-.36,0,.24,.06),R(.36,0,.24,.06)),1.2,.5,'steel')],'engine'],
  nacelle:['Nacelle','Engines',9,38,1,[L(c=>{c.moveTo(-.5,-.2);c.bezierCurveTo(-.5,-.6,.5,-.6,.5,-.2);c.lineTo(.42,.36);c.lineTo(-.42,.36)},3.4,3,'hull'),L(E(0,-.4,.3,.045),.5,.5,'dark'),L(bell(0,.9,.3,.5),1.8,1.5,'rings'),L(R(0,-.05,.3,.36,.1),.7,.6,'deep'),L(R(0,.485,.6,.025,.01),-.8,.5,'glow')],'engine'],
  jets:['Small jets','Engines',9,7,1,[L(R(0,-.25,1,.5,.1),1.8,1.2,'steel'),L(many(bell(-.3,.32,-.05,.5),bell(.3,.32,-.05,.5)),1.4,1,'rings'),L(many(R(-.3,.42,.22,.12,.04),R(.3,.42,.22,.12,.04)),-.6,.5,'glow')]],
  glass:['Cockpit','Cockpits',7,13,0,[L(c=>{c.save();c.scale(1.24,1.12);glassy(c);c.restore()},1.6,1.2,'deep'),L(glassy,1.8,2.4,'glass'),L(many(R(0,-.12,.86,.035),R(0,.16,.94,.035)),.5,.3,'steel')]],
  canopy:['Long canopy','Cockpits',6,24,0,[L(R(0,0,1.2,1.05,.4),1.5,1.2,'deep'),L(R(0,0,.86,.92,.36),1.8,2,'glass'),L(row(4,(i,t)=>R(0,-.27+t*.54,.9,.02)),.5,.3,'steel')]],
  bridge:['Bridge','Cockpits',18,12,0,[L(P(-.3,-.5,.3,-.5,.5,-.2,.5,.4,.36,.5,-.36,.5,-.5,.4,-.5,-.2),3,1.8,'hull'),L(P(-.28,-.36,.28,-.36,.4,-.14,.4,-.02,.24,-.2,-.24,-.2,-.4,-.02,-.4,-.14),.4,.5,'glass'),L(R(0,.22,.44,.3,.08),1,.8,'plain'),L(many(E(-.1,.22,.04,.06),E(.1,.22,.04,.06)),.4,.4,'lamp')]],
  ports:['Window row','Cockpits',3,22,1,[L(R(0,0,1,1,.3),.8,.6,'deep'),L(row(7,(i,t)=>R(0,-.42+t*.84,.56,.075,.03)),.3,.4,'glass')]],
  dome:['Sensor dome','Cockpits',9,9,0,[L(E(0,0,.5),1.2,.9,'steel'),L(E(0,0,.4),3,3.4,'glass')]],
  turret:['Turret','Weapons',8,12,1,[L(E(0,.12,.5,.36),1.2,.8,'dark'),L(many(R(-.14,-.26,.1,.5),R(.14,-.26,.1,.5)),1.4,.6,'steel'),L(P(-.32,-.1,.32,-.1,.42,.12,.28,.38,-.28,.38,-.42,.12),2.2,1.2,'plain'),L(E(0,.16,.12,.09),.7,.5,'steel')],'turret'],
  turret1:['Heavy turret','Weapons',11,18,1,[L(E(0,.18,.5,.3),1.2,.8,'dark'),L(R(0,-.26,.2,.48,.03),1.8,1,'steel'),L(R(0,-.46,.3,.08,.02),.6,.5,'dark'),L(P(-.26,-.06,.26,-.06,.42,.14,.34,.42,-.34,.42,-.42,.14),2.6,1.6,'hull'),L(R(0,.28,.36,.1,.03),-.5,.4,'slats')],'turret'],
  quad:['Quad turret','Weapons',12,13,1,[L(E(0,.1,.5,.4),1.2,.8,'dark'),L(many(R(-.32,-.28,.08,.44),R(-.16,-.28,.08,.44),R(.16,-.28,.08,.44),R(.32,-.28,.08,.44)),1.2,.5,'steel'),L(R(0,.1,.84,.4,.1),2.2,1.3,'plain'),L(E(0,.12,.12,.1),.7,.6,'glass')],'turret'],
  barrel:['Cannon','Weapons',3,20,1,[L(R(0,.3,1,.4,.12),2.2,1.2,'plain'),L(R(0,-.14,.46,.72,.04),1.7,.8,'steel'),L(R(0,-.46,.7,.08,.03),.7,.4,'dark'),L(many(R(0,.0,.7,.03),R(0,-.14,.7,.03)),.5,.3,'dark')],'gun'],
  gatling:['Gatling','Weapons',5,15,1,[L(R(0,.24,1,.5,.14),2.2,1.4,'plain'),L(many(R(-.22,-.22,.16,.52),R(0,-.24,.16,.52),R(.22,-.22,.16,.52)),1.4,.5,'steel'),L(many(R(0,-.08,.8,.05),R(0,-.34,.8,.05)),.6,.4,'dark')],'gun'],
  rack:['Missile rack','Weapons',9,13,1,[L(R(0,0,1,1,.08),2.2,1.2,'plain'),L(R(0,-.06,.84,.78,.04),-.8,.6,'black'),L(row(4,(i,t)=>c=>{const x=-.3+t*.6;c.moveTo(x,-.42);c.lineTo(x+.065,-.3);c.lineTo(x+.065,.28);c.lineTo(x-.065,.28);c.lineTo(x-.065,-.3)}),1.2,.6,'steel'),L(row(4,(i,t)=>P(-.3+t*.6,-.42,-.3+t*.6+.065,-.3,-.3+t*.6-.065,-.3)),.1,.2,'accent')],'gun'],
  pod:['Pod','Details',10,28,1,[L(c=>{c.moveTo(-.5,-.2);c.bezierCurveTo(-.5,-.6,.5,-.6,.5,-.2);c.lineTo(.5,.3);c.bezierCurveTo(.5,.58,-.5,.58,-.5,.3)},4,4,'hull'),L(many(R(0,-.2,.96,.03),R(0,.24,.96,.03)),.5,.3,'steel')]],
  tank:['Tank','Details',12,12,1,[L(E(0,0,.5),4,5,'plain'),L(many(R(0,0,.98,.05),R(0,0,.05,.98)),.5,.3,'steel'),L(E(0,0,.1),.6,.5,'dark')]],
  cargo:['Container','Details',12,20,1,[L(R(0,0,1,1,.04),2.8,1,'plain'),L(row(8,(i,t)=>R(0,-.42+t*.84,.86,.04)),-.6,.3,'dark'),L(many(R(-.45,-.45,.1,.08),R(.45,-.45,.1,.08),R(-.45,.45,.1,.08),R(.45,.45,.1,.08)),.7,.4,'steel')]],
  vent:['Vent','Details',6,9,1,[L(R(0,0,1,1,.1),.9,.6,'steel'),L(R(0,0,.8,.86,.05),-.6,.4,'slats')]],
  grille:['Grille','Details',12,6,1,[L(R(0,0,1,1,.12),.8,.6,'deep'),L(row(6,(i,t)=>R(-.36+t*.72,0,.07,.7,.02)),-.7,.4,'black')]],
  radiator:['Radiator','Details',14,20,1,[L(R(0,0,1,1,.03),1,.6,'steel'),L(row(12,(i,t)=>R(.03,-.44+t*.88,.86,.045)),.6,.4,'deep'),L(R(-.45,0,.08,1),.9,.5,'dark')]],
  hatch:['Hatch','Details',7,7,0,[L(E(0,0,.5),.8,.6,'steel'),L(E(0,0,.38),.6,.7,'plain'),L(many(R(0,0,.5,.07),R(0,0,.07,.5)),.5,.4,'dark')]],
  ring:['Docking ring','Details',12,12,0,[L(E(0,0,.5),1.6,1,'plain'),L(E(0,0,.36),-1.4,.8,'black'),L(row(8,i=>E(Math.cos(i*Math.PI/4)*.43,Math.sin(i*Math.PI/4)*.43,.035)),.5,.3,'accent'),L(E(0,0,.2),.5,.5,'steel')]],
  dish:['Dish','Details',11,11,0,[L(E(0,0,.5),1.2,.7,'steel'),L(E(0,0,.45),-1.4,4,'plain'),L(many(P(0,0,.3,-.2,.27,-.24),P(0,0,-.3,-.2,-.27,-.24),P(-.02,0,.02,0,.02,.34,-.02,.34)),1.4,.3,'dark'),L(E(0,0,.08),1.6,.6,'steel')]],
  antenna:['Antenna','Details',5,16,1,[L(R(0,.38,.7,.2,.06),1.2,.8,'plain'),L(R(0,-.08,.1,.84),1,.3,'steel'),L(many(R(0,-.34,.7,.03),R(0,-.2,.9,.03),R(0,-.06,.6,.03)),.8,.2,'steel'),L(E(0,-.47,.14,.04),.6,.3,'lamp')]],
  pipe:['Pipes','Details',5,30,1,[L(many(R(-.32,0,.2,1,.08),R(0,0,.2,1,.08),R(.32,0,.2,1,.08)),1.1,.6,'steel'),L(row(5,(i,t)=>R(0,-.4+t*.8,1,.035)),.7,.4,'deep')]],
  panel:['Panel','Details',10,10,1,[L(R(0,0,1,1,.1),.7,.5,'plain'),L(R(-.18,-.14,.44,.5,.04),.5,.4,'deep'),L(many(E(.28,-.26,.07),E(.28,-.04,.07)),.4,.3,'lamp'),L(many(R(.0,.3,.7,.05),R(.0,.2,.7,.05)),-.4,.2,'dark')]],
  lights:['Lights','Details',3,16,1,[L(R(0,0,.7,1,.2),.6,.5,'dark'),L(row(4,(i,t)=>E(0,-.38+t*.76,.24,.05)),.6,.5,'lamp')]],
  stripe:['Stripe','Markings',2.5,34,1,[L(R(0,0,1,1),0,0,'paint')]],
  chevron:['Arrow','Markings',14,8,0,[L(P(0,-.5,.5,.1,.5,.5,0,-.1,-.5,.5,-.5,.1),0,0,'paint')]],
  band:['Band','Markings',24,4,0,[L(R(0,0,1,1),0,0,'paint')]],
  roundel:['Circle','Markings',9,9,1,[L(c=>{c.ellipse(0,0,.5,.5,0,0,7);c.closePath();c.ellipse(0,0,.34,.34,0,7,0,true)},0,0,'paint'),L(E(0,0,.18),0,0,'paint')]],
  warn:['Warning stripes','Markings',14,3,1,[L(R(0,0,1,1),0,0,'warn')]],
  star:['Star','Markings',8,8,0,[L(c=>{for(let i=0;i<10;i++){const a=i*Math.PI/5-Math.PI/2,r=i%2?.2:.5;c[i?'lineTo':'moveTo'](Math.cos(a)*r,Math.sin(a)*r)}},0,0,'paint')]]};
 const SURF={plates:'Plates',big:'Big plates',smooth:'Smooth',ribs:'Ribs',scales:'Armor'};
 const hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16)/255);
 /* squared distance to the edge */
 function edt(m,w,h){const I=1e9,f=new Float32Array(w*h),mx=Math.max(w,h)+1,v=new Int32Array(mx),z=new Float32Array(mx+1),d=new Float32Array(mx),g=new Float32Array(mx);for(let i=0;i<w*h;i++)f[i]=m[i*4+3]>127?I:0;
  const one=n=>{let k=0;v[0]=0;z[0]=-I;z[1]=I;for(let q=1;q<n;q++){let s;do{const r=v[k];s=(g[q]+q*q-g[r]-r*r)/(2*q-2*r)}while(s<=z[k]&&--k>-1);k++;v[k]=q;z[k]=s;z[k+1]=I}k=0;for(let q=0;q<n;q++){while(z[k+1]<q)k++;const r=v[k];d[q]=(q-r)*(q-r)+g[r]}};
  for(let x=0;x<w;x++){let any=0;for(let y=0;y<h;y++){g[y]=f[y*w+x];any|=g[y]>0}if(!any)continue;one(h);for(let y=0;y<h;y++)f[y*w+x]=d[y]}for(let y=0;y<h;y++){let any=0;for(let x=0;x<w;x++){g[x]=f[y*w+x];any|=g[x]>0}if(!any)continue;one(w);for(let x=0;x<w;x++)f[y*w+x]=d[x]}return f}
 const rnd=s=>()=>{s=(s+0x6d2b79f5)|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296};
 /* the outline of a drawn piece. points: x, y, sharp corner. sym: only the right half is stored */
 function outline(p){const a=p.pts;if(!p.sym)return a;const o=a.map(q=>q.slice());for(let i=a.length-1;i>=0;i--)if(Math.abs(a[i][0])>1e-4)o.push([-a[i][0],a[i][1],a[i][2]]);return o}
 /* a smooth line through the points. it never swings out further than a third of the way to the next point, so corners stay clean */
 function trace(c,p,W=1,H=1){const a=outline(p).map(q=>[q[0]*W,q[1]*H,q[2]]),n=a.length,dir=i=>{const u=a[(i+n-1)%n],m=a[i],v=a[(i+1)%n],l1=Math.hypot(m[0]-u[0],m[1]-u[1])||1e-9,l2=Math.hypot(v[0]-m[0],v[1]-m[1])||1e-9;/* the shorter side decides the direction */const x=(m[0]-u[0])/l1/l1+(v[0]-m[0])/l2/l2,y=(m[1]-u[1])/l1/l1+(v[1]-m[1])/l2/l2,l=Math.hypot(x,y)||1e-9;return[x/l,y/l]};for(let i=0;i<n;i++){const q1=a[i],q2=a[(i+1)%n],l=Math.hypot(q2[0]-q1[0],q2[1]-q1[1])/3,s1=q1[2]?[(q2[0]-q1[0])/l/3,(q2[1]-q1[1])/l/3]:dir(i),s2=q2[2]?[(q2[0]-q1[0])/l/3,(q2[1]-q1[1])/l/3]:dir((i+1)%n);if(!i)c.moveTo(q1[0]/W,q1[1]/H);if(l<1e-6)continue;c.bezierCurveTo((q1[0]+s1[0]*l)/W,(q1[1]+s1[1]*l)/H,(q2[0]-s2[0]*l)/W,(q2[1]-s2[1]*l)/H,q2[0]/W,q2[1]/H)}}
 const drawn=p=>c=>trace(c,p,p.w,p.h);
 const layers=p=>p.k==='draw'?[L(drawn(p),4*(p.z||1),5,'hull')]:(D[p.k]||D.block)[5];
 const colorOf=(p,C)=>p.cc||C[p.c||0]||C[0];
 const cache=new Map();
 function key(p,C){return[p.k,p.w.toFixed(1),p.h.toFixed(1),Math.round((p.r||0)/3),colorOf(p,C),C[2],p.s,p.z||1,p.sf||'',p.pl||1,(p.g||[]).join(),p.fx?1:0,p.k==='draw'?p.pts.join()+(p.sym||0):''].join('|')}
 /* the finished picture of one part, with its shadow */
 function sprite(p,C){const id=key(p,C);let s=cache.get(id);if(s){cache.delete(id);cache.set(id,s);return s}s=make(p,C);cache.set(id,s);if(cache.size>260)cache.delete(cache.keys().next().value);return s}
 function make(p,C){const w=Math.max(4,Math.ceil((p.w+2*PAD)*K)),h=Math.max(4,Math.ceil((p.h+2*PAD)*K)),n=w*h,cv=document.createElement('canvas');cv.width=w;cv.height=h;const g=cv.getContext('2d',{willReadFrequently:true}),Z=new Float32Array(n),col=new Float32Array(n*3),A=new Float32Array(n),sp=new Float32Array(n),gl=new Float32Array(n);
  const base=hex(colorOf(p,C)),acc=hex(C[2]||'#c8a03c'),S=rnd((p.s||1)*7919),G=p.g||[Math.max(2,Math.round(p.w/6.5)),Math.max(2,Math.round(p.h/7))],pl=(p.pl||1)*(p.sf==='big'?.5:1),gx=Math.max(1,Math.round(G[0]*pl)),gy=Math.max(1,Math.round(G[1]*pl));
  /* plate lines at uneven places. they belong to the part, so they keep their place when it is stretched */
  const lines=(m,len)=>{const o=[];for(let i=1;i<m;i++)o.push(PAD*K+(i+(S()-.5)*.5)/m*len*K);return o},LX=lines(gx,p.w),LY=lines(gy,p.h);const cX=new Int16Array(w),cY=new Int16Array(h),dX=new Float32Array(w),dY=new Float32Array(h);const near=(a,L,c,d)=>{for(let i=0;i<a;i++){let k=0,b=1e9;for(const q of L){if(q<=i)k++;b=Math.min(b,Math.abs(q-i))}c[i]=k;d[i]=b}};near(w,LX,cX,dX);near(h,LY,cY,dY);const smooth=p.sf==='smooth',ribs=p.sf==='ribs',scales=p.sf==='scales',flat=layers(p).every(l=>l.m==='paint'||l.m==='warn');
  layers(p).forEach((l,li)=>{g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,w,h);g.fillStyle='#fff';g.translate(w/2,h/2);g.scale(p.w*K*(p.fx?-1:1),p.h*K);g.beginPath();l.f(g);g.closePath();g.fill();const m=g.getImageData(0,0,w,h).data;
   const mt=l.m,dist=l.z?edt(m,w,h):null,min=Math.min(p.w,p.h),zf=(p.z&&p.k!=='draw'?p.z:1),th=l.z*K*.55*Math.min(1.25,Math.max(.5,min/12))*zf,bev=Math.max(1.5,l.e*K*Math.min(1,min/10)*.9);
   for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x,a=m[i*4+3]/255;if(!a)continue;let r=base[0],q=base[1],b=base[2],o=.12,z=0,e=0,G1=0;
    if(dist){e=Math.sqrt(dist[i]);const t=Math.min(1,e/bev);z=th*(mt==='glass'||l.e>2.2?Math.sqrt(1-(1-t)*(1-t)):t*(2-t))}
    if(mt==='hull'){if(!smooth){const jx=cX[x],jy=cY[y],off=scales&&jx%2;const hs=Math.sin((jx+1)*127.1+(jy+1)*311.7+(p.s||0)*7.7)*43758.5,f=hs-Math.floor(hs),s=.93+f*.12;r*=s;q*=s;b*=s;let d=Math.min(dX[x],dY[y]);if(ribs)d=dY[y];if(scales){z+=(1-Math.min(1,dY[y]/(K*1.2)))*K*.35}if(d<K*.14&&e>K*.4){z-=K*.16;r*=.62;q*=.62;b*=.62}else if(d<K*.34&&e>K*.4){r*=1.08;q*=1.08;b*=1.08}if(f>.9&&e>K*.6&&d>K*.5){r=r*.6+.1;q=q*.6+.1;b=b*.6+.11}
       /* rivets in the corners of the plates */if(dX[x]<K*.85&&dY[y]<K*.85&&!ribs){const u=dX[x]-K*.55,v=dY[y]-K*.55;if(u*u+v*v<K*K*.022){z+=K*.09;r*=.8;q*=.8;b*=.8}}}}
    else if(mt==='deep'){r=r*.62+.03;q=q*.62+.03;b=b*.62+.035}
    else if(mt==='steel'){r=.56;q=.58;b=.61;o=.5}else if(mt==='dark'){r=.22;q=.235;b=.26;o=.3}else if(mt==='black'){r=.07;q=.075;b=.09;o=.1}
    else if(mt==='accent'){r=acc[0];q=acc[1];b=acc[2];o=.3}
    else if(mt==='glass'){const t=y/h;r=.07+.05*t;q=.17+.1*(1-t);b=.30+.18*(1-t);o=1.1}
    else if(mt==='slats'){const s=((y/(K*.55))|0)%2;r=q=s?.13:.36;b=r+.02;z+=s?-K*.1:K*.06}
    else if(mt==='rings'){const s=Math.sin(y/K*4.4);const t=.5+.5*s;r=.30+.2*t;q=.31+.2*t;b=.34+.2*t;z+=t*K*.12;o=.45}
    else if(mt==='glow'){r=.45;q=.8;b=1;G1=1}else if(mt==='lamp'){r=1;q=.9;b=.62;G1=.9}
    else if(mt==='warn'){const s=((((x+y)/(K*.9))|0)%2);r=s?.92:.1;q=s?.72:.1;b=s?.12:.11}
    if(li===0||!A[i]){col[i*3]=r;col[i*3+1]=q;col[i*3+2]=b;Z[i]=z}else{const k=a;col[i*3]=col[i*3]*(1-k)+r*k;col[i*3+1]=col[i*3+1]*(1-k)+q*k;col[i*3+2]=col[i*3+2]*(1-k)+b*k;Z[i]+=z}
    sp[i]=o;gl[i]=G1*a;A[i]=Math.max(A[i],a)}});
  /* light from the front, the same for both sides, and dark corners between the layers */
  const im=g.createImageData(w,h),O=im.data;if(flat){for(let i=0;i<n;i++){O[i*4]=col[i*3]*255;O[i*4+1]=col[i*3+1]*255;O[i*4+2]=col[i*3+2]*255;O[i*4+3]=A[i]*235}}else{const T=new Float32Array(n),B=new Float32Array(n),Rr=Math.round(K*.9);for(let y=0;y<h;y++){let s=0;for(let x=-Rr;x<w;x++){if(x+Rr<w)s+=Z[y*w+x+Rr];if(x-Rr-1>=0)s-=Z[y*w+x-Rr-1];if(x>=0)T[y*w+x]=s/(2*Rr+1)}}for(let x=0;x<w;x++){let s=0;for(let y=-Rr;y<h;y++){if(y+Rr<h)s+=T[(y+Rr)*w+x];if(y-Rr-1>=0)s-=T[(y-Rr-1)*w+x];if(y>=0)B[y*w+x]=s/(2*Rr+1)}}
   const a=-(p.r||0)*Math.PI/180,l0=-.16,l1=-.6,lx=(l0*Math.cos(a)-l1*Math.sin(a)),ly=l0*Math.sin(a)+l1*Math.cos(a),lz=.75,hz=1/Math.hypot(lx,ly,lz+1);
   for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x;if(!A[i])continue;const zi=Z[i],a1=x&&A[i-1]?Z[i-1]:zi*.6,b1=x<w-1&&A[i+1]?Z[i+1]:zi*.6,c1=y&&A[i-w]?Z[i-w]:zi*.6,d1=y<h-1&&A[i+w]?Z[i+w]:zi*.6;let nx=(a1-b1)*.5,ny=(c1-d1)*.5;const q=1/Math.hypot(nx,ny,1.1);nx*=q;ny*=q;const nz=1.1*q,l=Math.max(0,nx*lx+ny*ly+nz*lz),ao=Math.max(.45,Math.min(1.1,1-(B[i]-zi)/(K*1.5))),s=Math.pow(Math.max(0,(nx*lx+ny*ly+nz*(lz+1))*hz),36)*sp[i],gr=Math.sin(x*12.9898+y*78.233)*43758.5453,ns=.975+(gr-Math.floor(gr))*.05,f=(.28+.92*l)*ao*ns,G2=gl[i];for(let t=0;t<3;t++)O[i*4+t]=Math.min(255,255*((col[i*3+t]*f+s*.7)*(1-G2)+col[i*3+t]*G2*1.05));O[i*4+3]=A[i]*255}}
  g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,w,h);g.putImageData(im,0,0);
  let sh=null;if(!flat){sh=document.createElement('canvas');const q=.25;sh.width=Math.ceil(w*q);sh.height=Math.ceil(h*q);const c=sh.getContext('2d');c.filter='blur('+(K*.9*q).toFixed(1)+'px)';c.drawImage(cv,0,0,sh.width,sh.height);c.filter='none';c.globalCompositeOperation='source-in';c.fillStyle='rgba(0,0,0,.62)';c.fillRect(0,0,sh.width,sh.height)}
  /* the picture as the graphics chip likes it, and which points belong to the part */
  const out=document.createElement('canvas');out.width=w;out.height=h;out.getContext('2d').drawImage(cv,0,0);const hit=new Uint8Array(n);for(let i=0;i<n;i++)hit[i]=A[i]>.16?1:0;return{cv:out,hit,sh,flat,w:p.w,h:p.h,lv:[out]}}
 /* half, quarter... so that a small part on the screen does not need its big picture. always at least as fine as the screen, so it stays sharp */
 function level(s,z){let l=0;while(l<4&&K/(2<<l)>=z*.98)l++;while(s.lv.length<=l){const a=s.lv[s.lv.length-1],b=document.createElement('canvas');b.width=Math.max(1,Math.ceil(a.width/2));b.height=Math.max(1,Math.ceil(a.height/2));const c=b.getContext('2d');c.imageSmoothingQuality='high';c.drawImage(a,0,0,b.width,b.height);s.lv.push(b)}return s.lv[l]}
 /* all parts onto a see-through picture. k: picture points for one unit. held: parts whose old picture is stretched for a moment */
 function compose(g,L,C,held,z){for(const p of L){const s=held&&held.has(p)?held.get(p):sprite(p,C),W=p.w*(s.cv.width/K)/s.w,H=p.h*(s.cv.height/K)/s.h,im=z?level(s,z):s.cv;for(const f of sides(p)){g.save();g.scale(f,1);g.translate(p.x,p.y);if(p.r)g.rotate(p.r*Math.PI/180);if(s.sh){g.globalCompositeOperation='source-atop';g.drawImage(s.sh,-W/2,-H/2+.5,W,H)}g.globalCompositeOperation=s.flat?'source-atop':'source-over';g.drawImage(im,-W/2,-H/2,W,H);g.restore()}}}
 const sides=p=>p.m&&(Math.abs(p.x)>.01||p.r)?[1,-1]:[1];
 function box(L){let x=2,y0=1e9,y1=-1e9;for(const p of L){const r=(p.r||0)*Math.PI/180,c=Math.abs(Math.cos(r)),s=Math.abs(Math.sin(r)),w=p.w*c+p.h*s,h=p.h*c+p.w*s;if(p.k!=='draw'&&D[p.k]&&D[p.k][1]==='Markings')continue;x=Math.max(x,Math.abs(p.x)+w/2);y0=Math.min(y0,p.y-h/2);y1=Math.max(y1,p.y+h/2)}return y1<y0?[20,-50,50]:[x+.3,y0-.3,y1+.3]}
 /* the picture for the game. px: how many points one unit gets */
 function paint(L,C,px){const[bx,y0,y1]=box(L),k=Math.min(px,1400/Math.max(bx*2,y1-y0)),cv=document.createElement('canvas');cv.width=Math.max(8,Math.ceil(bx*k)*2);cv.height=Math.max(8,Math.round((y1-y0)*k));const g=cv.getContext('2d');g.imageSmoothingQuality='high';g.translate(cv.width/2,-y0*k);g.scale(k,k);compose(g,L,C,null,k);return{cv,y0,y1,k}}
 /* a line made with the finger -> a piece with few points */
 function fromStroke(S){let len=0;const Q=[S[0]];for(let i=1;i<S.length;i++){let a=Q[Q.length-1],b=S[i],d=Math.hypot(b[0]-a[0],b[1]-a[1]);while(d>=.7){const t=.7/d,c=[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];Q.push(c);len+=.7;a=c;d=Math.hypot(b[0]-a[0],b[1]-a[1])}}if(Q.length<8)return null;
  /* a shaky hand is fine */const q=Q.map((p,i)=>{if(i<2||i>Q.length-3)return p;let x=0,y=0;for(let j=-2;j<=2;j++){x+=Q[i+j][0];y+=Q[i+j][1]}return[x/5,y/5]});
  const a=q[0],b=q[q.length-1],sym=Math.abs(a[0])<7&&Math.abs(b[0])<7&&Math.hypot(a[0]-b[0],a[1]-b[1])>9;let P0=q;if(sym){const s=q.reduce((u,p)=>u+p[0],0)<0?-1:1;P0=q.map(p=>[Math.max(0,p[0]*s),p[1]]);P0[0][0]=0;P0[P0.length-1][0]=0;if(P0[0][1]>P0[P0.length-1][1])P0.reverse()}
  const n=P0.length,ang=i=>{const u=P0[Math.max(0,i-4)],v=P0[i],w=P0[Math.min(n-1,i+4)],a1=Math.atan2(v[1]-u[1],v[0]-u[0]),a2=Math.atan2(w[1]-v[1],w[0]-v[0]);let d=Math.abs(a2-a1);return d>Math.PI?2*Math.PI-d:d},cor=[0];for(let i=4;i<n-4;i++){const d=ang(i);if(d>.72&&d>=ang(i-1)&&d>ang(i+1)&&i-cor[cor.length-1]>5)cor.push(i)}cor.push(n-1);
  const out=[],rdp=(i,j,e)=>{let m=0,k=-1;const A=P0[i],B=P0[j],l=Math.hypot(B[0]-A[0],B[1]-A[1])||1e-6;for(let t=i+1;t<j;t++){const d=Math.abs((B[0]-A[0])*(P0[t][1]-A[1])-(B[1]-A[1])*(P0[t][0]-A[0]))/l;if(d>m){m=d;k=t}}return m>e?[...rdp(i,k,e),k,...rdp(k,j,e)]:[]};
  for(let c=0;c<cor.length-1;c++){out.push([...P0[cor[c]],1]);for(const t of rdp(cor[c],cor[c+1],.5))out.push([...P0[t],0])}
  if(sym){out.push([...P0[n-1],1]);/* flat ends stay round, pointed ends stay sharp */const f=(p,o)=>{const d=Math.atan2(Math.abs(o[1]-p[1]),Math.abs(o[0]-p[0])||1e-6);p[2]=d>.5?1:0};f(out[0],out[1]);f(out[out.length-1],out[out.length-2])}else if(Math.hypot(a[0]-b[0],a[1]-b[1])<4)out[0][2]=out[0][2]&&cor.length>2?1:0;
  const full=sym?[...out,...out.map(p=>[-p[0],p[1]])]:out,xs=full.map(p=>p[0]),ys=full.map(p=>p[1]),x0=Math.min(...xs),x1=Math.max(...xs),y0=Math.min(...ys),y1=Math.max(...ys),w=x1-x0,h=y1-y0;if(w<2||h<2)return null;const cx=(x0+x1)/2,cy=(y0+y1)/2;
  return{k:'draw',sym:sym?1:0,x:cx,y:cy,w,h,r:0,c:0,m:sym||x0<-2&&x1>2?0:1,s:Math.random()*999|0,g:plates(w,h),pts:out.map(p=>[+((p[0]-cx)/w).toFixed(4),+((p[1]-cy)/h).toFixed(4),p[2]?1:0])}}
 const plates=(w,h)=>[Math.max(2,Math.round(w/6.5)),Math.max(2,Math.round(h/7))];
 /* after points moved: make the box fit again */
 function refit(p){const c=document.createElement('canvas').getContext('2d'),a=outline(p);let x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;for(const q of a){x0=Math.min(x0,q[0]);x1=Math.max(x1,q[0]);y0=Math.min(y0,q[1]);y1=Math.max(y1,q[1])}const w=Math.max(.05,x1-x0),h=Math.max(.05,y1-y0),cx=p.sym?0:(x0+x1)/2,cy=(y0+y1)/2;for(const q of p.pts){q[0]=+((q[0]-cx)/w).toFixed(4);q[1]=+((q[1]-cy)/h).toFixed(4)}const r=(p.r||0)*Math.PI/180,dx=cx*p.w,dy=cy*p.h;p.x+=dx*Math.cos(r)-dy*Math.sin(r);p.y+=dx*Math.sin(r)+dy*Math.cos(r);p.w*=w;p.h*=h}
 const add=(k,o={})=>{const d=D[k];return{k,x:d[4]?({wing:24,delta:24,swept:27,claw:22,strut:16}[k]||12):0,y:d[1]==='Engines'?42:0,w:d[2],h:d[3],r:0,c:d[1]==='Markings'?2:0,m:d[4],s:Math.random()*999|0,g:plates(d[2],d[3]),...o}};
 const pick=a=>a[Math.random()*a.length|0],rr=(a,b)=>a+Math.random()*(b-a),PAL=[['#7d8794','#3b4552','#c8a03c'],['#8b8f94','#2d5f9e','#d8dde2'],['#6f6a62','#8c3b2c','#c9b48a'],['#56616e','#1f8a8c','#cfd8dc'],['#a4a29a','#4a4f58','#b5462f'],['#4c5563','#2a3140','#4aa3ff'],['#b9b3a4','#6b5a44','#2f6f5e'],['#5c5470','#322b44','#c77dff']];
 function random(){const L=[],w=rr(20,32);L.push(add(pick(['wing','delta','swept','claw']),{x:w*.45+rr(9,14),y:rr(2,16),c:pick([0,1])}));if(Math.random()<.5)L.push(add('fin',{x:w*.4+6,y:-rr(12,24),c:1}));L.push(add(pick(['engine','twin','nacelle']),{x:w*.34,y:rr(36,41),c:1}));L.push(add(pick(['hull','wedge','block']),{w,h:rr(78,92)}));if(Math.random()<.6)L.push(add(pick(['pod','armor','cargo']),{x:w*.5+3,y:rr(4,16)}));L.push(add('stripe',{x:w*.28,y:rr(-6,8)}),add('spine',{y:rr(4,14),c:1}),add('vent',{x:w*.2,y:rr(22,30)}),add(pick(['turret','quad']),{x:w*.24,y:-rr(6,14)}),add(pick(['glass','canopy']),{y:-rr(28,34)}));return{parts:L,colors:pick(PAL).slice()}}
 return{trace,D,SURF,K,PAD,PAL,sprite,compose,sides,box,paint,fromStroke,refit,outline,add,random,plates}})();
