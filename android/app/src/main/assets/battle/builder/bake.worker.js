/* light: every worker bakes a part of the walls */
let X=null,W=0,buf=()=>X.memory.buffer,P0=0,probes=null;
const f32=(p,n)=>new Float32Array(buf(),p,n);
self.onmessage=async e=>{const m=e.data;try{let r={},T=[];
  if(m.k==='init'){const mod=await WebAssembly.compile(m.wasm),im={};for(const i of WebAssembly.Module.imports(mod))(im[i.module]=im[i.module]||{})[i.name]=()=>0;X=(await WebAssembly.instantiate(mod,im)).exports;X._initialize&&X._initialize();
    const b=new Uint8Array(m.in),p=X.mem(b.length);new Uint8Array(buf(),p,b.length).set(b);W=new Int32Array(m.in,0,2)[0];const n=X.init(p,m.ns);if(!n)throw Error('not enough memory for the light');r.n=n;const z=new Int32Array(n);for(let i=0;i<n;i++)z[i]=X.facesize(i);r.size=z.buffer;T.push(z.buffer)}
  else if(m.k==='prev')f32(X.at(1),W*W*3).set(new Float32Array(m.img));
  else if(m.k==='bake'){X.setpass(m.pass);let n=0;for(let i=m.a;i<m.b;i++)n+=X.facesize(i);const o=new Float32Array(n*6);let q=0;
    for(let i=m.a;i<m.b;i++){const x=X.rect(i,0),y=X.rect(i,1),w=X.rect(i,2),h=X.rect(i,3);let I=f32(X.at(0),W*W*3),D=f32(X.at(2),W*W*3);const x0=Math.max(0,x),x1=Math.min(W,x+w);for(let j=0;j<h;j++){const Y=y+j;if(Y<0||Y>=W)continue;D.fill(0,(Y*W+x0)*3,(Y*W+x1)*3)}X.face(i);
      for(let j=0;j<h;j++)for(let k=0;k<w;k++,q+=6){const a=x+k,b=y+j;if(a<0||b<0||a>=W||b>=W)continue;const t=(b*W+a)*3;o[q]=I[t];o[q+1]=I[t+1];o[q+2]=I[t+2];o[q+3]=D[t];o[q+4]=D[t+1];o[q+5]=D[t+2]}}
    r.o=o.buffer;T.push(o.buffer)}
  else if(m.k==='rects'){const n=m.n,o=new Int32Array(n*4);for(let i=0;i<n;i++)for(let k=0;k<4;k++)o[i*4+k]=X.rect(i,k);r.o=o.buffer;T.push(o.buffer)}
  else if(m.k==='probe'){const q=new Float32Array(m.pts),n=q.length/3,a=X.mem(n*12+4),b=X.mem(n*72+4);f32(a,n*3).set(q);for(let i=0;i<n;i++)X.probe(a,b,i);r.o=f32(b,n*18).slice().buffer;T.push(r.o)}
  else if(m.k==='tex'){const o=await tex(new Float32Array(m.c),new Float32Array(m.d),new Uint8Array(m.mask),m.W);r=o;T.push(o.lm,o.ld)}
  self.postMessage({id:m.id,r},T)}catch(x){self.postMessage({id:m.id,err:String(x&&x.message||x)})}};
/* the pictures of the light: grain away, edges kept, empty borders filled */
async function tex(c,d,mask,W){const n=W*W;let l=new Float32Array(n*3);for(let i=0;i<n*3;i++)l[i]=Math.log1p(c[i]);
  const o=new Float32Array(n*3),R=2;const G=[];for(let j=-R;j<=R;j++)for(let i=-R;i<=R;i++)if(i*i+j*j<=5)G.push([i,j,Math.exp(-(i*i+j*j)/(2*2.56))]);
  /* twice: once to find the grain, once to smooth it */for(const sg of[.06,.035]){for(let y=0;y<W;y++)for(let x=0;x<W;x++){const t=y*W+x;if(!mask[t])continue;let a=0,b=0,e=0,s=0;const p=l[t*3],q=l[t*3+1],r=l[t*3+2];for(const[i,j,g]of G){const X=x+i,Y=y+j;if(X<0||Y<0||X>=W||Y>=W)continue;const u=Y*W+X;if(!mask[u])continue;const u3=u*3,df=Math.abs(l[u3]-p)+Math.abs(l[u3+1]-q)+Math.abs(l[u3+2]-r),w=g*Math.exp(-df*df/(2*sg));a+=l[u3]*w;b+=l[u3+1]*w;e+=l[u3+2]*w;s+=w}o[t*3]=a/s;o[t*3+1]=b/s;o[t*3+2]=e/s}
  l.set(o)}
  const enc=new Float32Array(n*3);for(let i=0;i<n*3;i++)enc[i]=Math.sqrt(Math.min(1,Math.max(0,Math.expm1(o[i])/6)))*255;
  /* direction of the light */const u=new Float32Array(n*3);for(let i=0;i<n;i++){const t=i*3,L=Math.max(1e-6,Math.hypot(d[t],d[t+1],d[t+2]));u[t]=d[t]/L;u[t+1]=d[t+1]/L;u[t+2]=d[t+2]/L}
  const K=[.0045,.054,.2415,.4,.2415,.054,.0045],v=new Float32Array(n*3);const blur=(s,t,dx)=>{for(let y=0;y<W;y++)for(let x=0;x<W;x++){const q=(y*W+x)*3;let a=0,b=0,c=0;for(let k=-3;k<=3;k++){const X=dx?Math.min(W-1,Math.max(0,x+k)):x,Y=dx?y:Math.min(W-1,Math.max(0,y+k)),i=(Y*W+X)*3,w=K[k+3];a+=s[i]*w;b+=s[i+1]*w;c+=s[i+2]*w}t[q]=a;t[q+1]=b;t[q+2]=c}};blur(u,v,1);blur(v,u,0);for(let i=0;i<n*3;i++)u[i]=(u[i]*.5+.5)*255;
  const fill=s=>{const m=mask.slice();for(let k=0;k<3;k++){const add=[];for(let y=0;y<W;y++)for(let x=0;x<W;x++){const t=y*W+x;if(m[t])continue;let a=0,b=0,c=0,w=0;for(let j=-1;j<=1;j++)for(let i=-1;i<=1;i++){const X=x+i,Y=y+j;if(X<0||Y<0||X>=W||Y>=W)continue;const q=Y*W+X;if(m[q]){a+=s[q*3];b+=s[q*3+1];c+=s[q*3+2];w++}}if(w)add.push([t,a/w,b/w,c/w])}for(const[t,a,b,c]of add){m[t]=1;s[t*3]=a;s[t*3+1]=b;s[t*3+2]=c}}return s};
  const pic=async(s,w2,q)=>{const im=new ImageData(W,W),D=im.data;for(let i=0;i<n;i++){D[i*4]=s[i*3];D[i*4+1]=s[i*3+1];D[i*4+2]=s[i*3+2];D[i*4+3]=255}let cv=new OffscreenCanvas(W,W);cv.getContext('2d').putImageData(im,0,0);if(w2!==W){const b=new OffscreenCanvas(w2,w2),g=b.getContext('2d');g.imageSmoothingQuality='medium';g.drawImage(cv,0,0,w2,w2);cv=b}return(await cv.convertToBlob({type:'image/jpeg',quality:q})).arrayBuffer()};
  return{lm:await pic(fill(enc),W,.93),ld:await pic(fill(u),W>>1,.9)}}
