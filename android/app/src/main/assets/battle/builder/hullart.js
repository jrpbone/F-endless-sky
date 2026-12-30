/* paints a ship seen from above out of simple parts. x: sideways, y: along the ship, in hundredths of its length. the nose is up */
const HullArt=(()=>{
 const P={ /* name, path in a box of 1 by 1, how high, how round the edge, what it is made of */
  hull:['Hull',c=>{c.moveTo(0,-.5);c.bezierCurveTo(.32,-.46,.5,-.22,.5,.1);c.lineTo(.42,.5);c.lineTo(-.42,.5);c.lineTo(-.5,.1);c.bezierCurveTo(-.5,-.22,-.32,-.46,0,-.5)},2,.55],
  wedge:['Wedge',c=>{c.moveTo(-.1,-.5);c.lineTo(.1,-.5);c.lineTo(.5,.32);c.lineTo(.38,.5);c.lineTo(-.38,.5);c.lineTo(-.5,.32)},2,.45],
  block:['Block',c=>{c.moveTo(-.4,-.5);c.lineTo(.4,-.5);c.lineTo(.5,-.4);c.lineTo(.5,.4);c.lineTo(.4,.5);c.lineTo(-.4,.5);c.lineTo(-.5,.4);c.lineTo(-.5,-.4)},2,.3],
  disc:['Disc',c=>c.ellipse(0,0,.5,.5,0,0,7),2,.6],
  wing:['Wing',c=>{c.moveTo(-.5,-.32);c.lineTo(-.2,-.5);c.lineTo(.5,.22);c.lineTo(.5,.5);c.lineTo(-.5,.38)},1,.18],
  fin:['Fin',c=>{c.moveTo(-.5,-.5);c.lineTo(-.1,-.42);c.lineTo(.5,.4);c.lineTo(.3,.5);c.lineTo(-.5,.3)},1,.15],
  claw:['Claw',c=>{c.moveTo(-.5,.5);c.bezierCurveTo(.9,.4,.6,-.4,.05,-.5);c.bezierCurveTo(.25,-.1,.1,.1,-.5,.16)},1.6,.35],
  pod:['Pod',c=>{c.moveTo(-.5,-.2);c.bezierCurveTo(-.5,-.6,.5,-.6,.5,-.2);c.lineTo(.5,.3);c.bezierCurveTo(.5,.58,-.5,.58,-.5,.3)},2.4,.9],
  engine:['Engine',c=>{c.moveTo(-.32,-.5);c.lineTo(.32,-.5);c.lineTo(.42,.3);c.lineTo(.5,.5);c.lineTo(-.5,.5);c.lineTo(-.42,.3)},2.2,.7,'engine'],
  tank:['Tank',c=>c.ellipse(0,0,.5,.5,0,0,7),2.8,1],
  turret:['Turret base',c=>c.ellipse(0,0,.5,.5,0,0,7),3,.35,'dark'],
  barrel:['Barrel',c=>{c.rect(-.3,-.5,.6,1);c.rect(-.5,-.5,1,.09)},2.6,.8,'dark'],
  glass:['Window',c=>{c.moveTo(0,-.5);c.bezierCurveTo(.4,-.45,.5,0,.4,.5);c.lineTo(-.4,.5);c.bezierCurveTo(-.5,0,-.4,-.45,0,-.5)},3.2,.6,'glass'],
  vent:['Vent',c=>c.rect(-.5,-.5,1,1),2.3,.1,'vent'],
  stripe:['Stripe',c=>c.rect(-.5,-.5,1,1),0,0,'paint'],
  chevron:['Arrow',c=>{c.moveTo(0,-.5);c.lineTo(.5,.1);c.lineTo(.5,.5);c.lineTo(0,-.1);c.lineTo(-.5,.5);c.lineTo(-.5,.1)},0,0,'paint'],
  spine:['Spine',c=>{c.moveTo(-.3,-.5);c.lineTo(.3,-.5);c.lineTo(.5,-.35);c.lineTo(.5,.5);c.lineTo(-.5,.5);c.lineTo(-.5,-.35)},2.8,.5]};
 const hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16)/255);
 /* squared distance to the edge */
 function edt(m,w,h){const I=1e9,f=new Float32Array(w*h),mx=Math.max(w,h),v=new Int32Array(mx),z=new Float32Array(mx+1),d=new Float32Array(mx),g=new Float32Array(mx);for(let i=0;i<w*h;i++)f[i]=m[i]>127?I:0;
  const one=(n)=>{let k=0;v[0]=0;z[0]=-I;z[1]=I;for(let q=1;q<n;q++){let s;do{const r=v[k];s=(g[q]+q*q-g[r]-r*r)/(2*q-2*r)}while(s<=z[k]&&--k>-1);k++;v[k]=q;z[k]=s;z[k+1]=I}k=0;for(let q=0;q<n;q++){while(z[k+1]<q)k++;const r=v[k];d[q]=(q-r)*(q-r)+g[r]}};
  for(let x=0;x<w;x++){for(let y=0;y<h;y++)g[y]=f[y*w+x];one(h);for(let y=0;y<h;y++)f[y*w+x]=d[y]}for(let y=0;y<h;y++){for(let x=0;x<w;x++)g[x]=f[y*w+x];one(w);for(let x=0;x<w;x++)f[y*w+x]=d[x]}return f}
 const rnd=s=>()=>(s=Math.imul(s^s>>>15,2246822519)+0x6d2b79f5|0,((s^s>>>13)>>>0)/4294967296);
 function box(L){let x=6,y0=-50,y1=50;for(const p of L){const r=(p.r||0)*Math.PI/180,w=Math.abs(p.w*Math.cos(r))+Math.abs(p.h*Math.sin(r)),h=Math.abs(p.h*Math.cos(r))+Math.abs(p.w*Math.sin(r));x=Math.max(x,Math.abs(p.x)+w/2);y0=Math.min(y0,p.y-h/2);y1=Math.max(y1,p.y+h/2)}return[x+1,y0-1,y1+1]}
 /* parts, colours, points for the whole length */
 function paint(L,C,H){const[bx,y0,y1]=box(L),k=H/(y1-y0),w=Math.max(8,Math.ceil(bx*2*k/2)*2),h=Math.round(H),cv=document.createElement('canvas');cv.width=w;cv.height=h;const g=cv.getContext('2d',{willReadFrequently:true}),n=w*h,Z=new Float32Array(n),col=new Float32Array(n*3),A=new Float32Array(n),M=new Uint8Array(n),sp=new Float32Array(n);
  const cols=C.map(hex);let base=0;
  L.forEach((p,pi)=>{const D=P[p.k];if(!D)return;g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,w,h);g.fillStyle='#fff';for(const s of p.m&&Math.abs(p.x)>.01||p.m&&p.r?[1,-1]:[1]){g.setTransform(1,0,0,1,0,0);g.translate(w/2,-y0*k);g.scale(s,1);g.translate(p.x*k,p.y*k);g.rotate((p.r||0)*Math.PI/180);g.scale(p.w*k,p.h*k);g.beginPath();D[1](g);g.closePath();g.fill()}
   const d=g.getImageData(0,0,w,h).data,m=new Uint8Array(n);for(let i=0;i<n;i++)m[i]=d[i*4+3];const c=cols[p.c||0]||cols[0],kind=D[4],E=D[2]?edt(m,w,h):null,min=Math.min(p.w,p.h)*k/2,bev=Math.max(1.2,min*D[3]),th=D[2]*k*.9*Math.min(1.6,Math.max(.35,min/(k*7)))*(p.z||1),R=rnd(pi*977+(p.s||7)|0);
   /* plates: lines at uneven places */const px=[],py=[];for(let t=0;t<w;t+=k*(3.2+R()*5))px.push(t|0);for(let t=0;t<h;t+=k*(3.5+R()*6))py.push(t|0);const cx=new Int16Array(w),cy=new Int16Array(h);{let j=0;for(let x=0;x<w;x++){while(px[j+1]<=x)j++;cx[x]=j}j=0;for(let y=0;y<h;y++){while(py[j+1]<=y)j++;cy[y]=j}}
   for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x,a=m[i]/255;if(!a)continue;let r=c[0],q=c[1],b=c[2],o=.12;
     if(kind==='paint'){const s=.93*a;col[i*3]=col[i*3]*(1-s)+r*s;col[i*3+1]=col[i*3+1]*(1-s)+q*s;col[i*3+2]=col[i*3+2]*(1-s)+b*s;continue}
     const e=Math.sqrt(E[i]),t=Math.min(1,e/bev);let z=th*Math.sqrt(1-(1-t)*(1-t));
     const X=Math.abs(x-w/2)+w/2|0,jx=cx[Math.min(w-1,X)],jy=cy[(y+(jx%2)*k*2.2|0)%h],hs=Math.sin(jx*127.1+jy*311.7+pi*74.7)*43758.5,f=hs-Math.floor(hs);
     if(kind==='glass'){r=.10;q=.22;b=.36;o=1;z*=.9}
     else if(kind==='dark'){r=r*.35+.16;q=q*.35+.16;b=b*.35+.17;o=.3}
     else if(kind==='vent'){const l=((y/(k*.9))|0)%2;const s=l?.16:.42;r=r*.3+s*.5;q=q*.3+s*.5;b=b*.3+s*.5;z*=l?.5:1}
     else if(kind==='engine'){const v=y/k;const s=(Math.sin(v*3.4)>.2)?.75:1;r=(r*.45+.2)*s;q=(q*.45+.2)*s;b=(b*.45+.21)*s;o=.35}
     else{const s=.9+f*.17;r*=s;q*=s;b*=s;const line=px.includes(X)||cy[y]!==cy[Math.max(0,y-1)];if(line&&k>1.2&&e>k*.35){z-=k*.16;r*=.72;q*=.72;b*=.72}if(f>.93&&e>k){r=r*.5+.12;q=q*.5+.12;b=b*.5+.13}}
     const nz=(M[i]?Z[i]*.55:0)+z;if(!M[i]||nz>=Z[i]*.9){const s=M[i]?a:1;col[i*3]=col[i*3]*(1-s)+r*s;col[i*3+1]=col[i*3+1]*(1-s)+q*s;col[i*3+2]=col[i*3+2]*(1-s)+b*s;sp[i]=o;Z[i]=Math.max(nz,Z[i]*.55+z)}A[i]=Math.max(A[i],a);M[i]=1}});
  /* light from the upper left, dark corners between the parts */
  const B=new Float32Array(n),R=Math.max(1,Math.round(k*1.3)),T=new Float32Array(n);for(let y=0;y<h;y++){let s=0;for(let x=-R;x<w;x++){if(x+R<w)s+=Z[y*w+x+R];if(x-R-1>=0)s-=Z[y*w+x-R-1];if(x>=0)T[y*w+x]=s/(2*R+1)}}for(let x=0;x<w;x++){let s=0;for(let y=-R;y<h;y++){if(y+R<h)s+=T[(y+R)*w+x];if(y-R-1>=0)s-=T[(y-R-1)*w+x];if(y>=0)B[y*w+x]=s/(2*R+1)}}
  const im=g.createImageData(w,h),O=im.data,lx=-.42,ly=-.55,lz=.72;for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x;if(!A[i])continue;const z=j=>M[j]?Z[j]:0,a=x?z(i-1):0,b=x<w-1?z(i+1):0,c=y?z(i-w):0,d=y<h-1?z(i+w):0;let nx=(a-b)*.5,ny=(c-d)*.5;const q=1/Math.hypot(nx,ny,1.15);nx*=q;ny*=q;const nz=1.15*q,l=Math.max(0,nx*lx+ny*ly+nz*lz),ao=Math.max(.42,Math.min(1.12,1-(B[i]-Z[i])/(k*2.2))),hz=1/Math.hypot(lx,ly,lz+1),s=Math.pow(Math.max(0,(nx*lx+ny*ly+nz*(lz+1))*hz),40)*sp[i],f=(.30+.92*l)*ao;for(let t=0;t<3;t++)O[i*4+t]=Math.min(255,255*(col[i*3+t]*f+s*.75));O[i*4+3]=A[i]*255}
  g.setTransform(1,0,0,1,0,0);g.putImageData(im,0,0);return{cv,y0,y1,k}}
 const V=(k,x,y,w,h,o={})=>({k,x,y,w,h,r:0,c:0,m:x?1:0,s:Math.random()*999|0,...o}),pick=a=>a[Math.random()*a.length|0],rr=(a,b)=>a+Math.random()*(b-a);
 const PAL=[['#7d8794','#3b4552','#c8a03c'],['#8b8f94','#2d5f9e','#d8dde2'],['#6f6a62','#8c3b2c','#c9b48a'],['#56616e','#1f8a8c','#cfd8dc'],['#a4a29a','#4a4f58','#b5462f'],['#4c5563','#2a3140','#4aa3ff'],['#b9b3a4','#6b5a44','#2f6f5e'],['#5c5470','#322b44','#c77dff'],['#8fa0ad','#33475b','#e0793b']];
 function random(){const C=pick(PAL).slice(),L=[],wide=rr(20,34),k=pick(['hull','wedge','block','hull']);const wy=rr(0,16);
  if(Math.random()<.85){const s=pick(['wing','fin','claw']);L.push(V(s,wide*.45+rr(9,16),wy,rr(22,40),rr(26,44),{c:pick([0,1])}))}
  if(Math.random()<.5)L.push(V('wing',wide*.4+rr(4,8),-rr(12,24),rr(12,22),rr(14,22),{c:1}));
  L.push(V('engine',wide*rr(.22,.34),rr(40,43),rr(7,11),rr(13,17),{c:1}));if(Math.random()<.5)L.push(V('engine',0,43,rr(8,12),14,{c:1}));
  L.push(V(k,0,rr(-3,2),wide,rr(78,92)));if(Math.random()<.7)L.push(V('pod',wide*.5+rr(1,5),rr(8,20),rr(8,13),rr(24,40),{c:pick([0,1])}));
  L.push(V('stripe',wide*rr(.24,.32),rr(-6,10),rr(1.4,3),rr(24,44),{c:2}));L.push(V('spine',0,rr(4,14),wide*rr(.28,.4),rr(38,52),{c:1}));if(Math.random()<.6)L.push(V('chevron',0,rr(-22,-14),wide*.5,rr(6,9),{c:2}));
  L.push(V('vent',wide*.2,rr(22,30),rr(3,5),rr(6,10)));L.push(V('turret',wide*rr(.2,.28),rr(-14,-4),rr(6,8),6.6));L[L.length-1].h=L[L.length-1].w;L.push(V('glass',0,rr(-37,-31),rr(5,8),rr(9,14)));return{parts:L,colors:C}}
 return{P,paint,box,random,V,PAL}})();
