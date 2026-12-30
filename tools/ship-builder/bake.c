// Light baker: direct light from lamps with shadows, plus two bounces. Writes colour and main direction.
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
typedef struct{float x,y,z;}V;
static inline V v(float x,float y,float z){V r={x,y,z};return r;}
static inline V add(V a,V b){return v(a.x+b.x,a.y+b.y,a.z+b.z);} static inline V sub(V a,V b){return v(a.x-b.x,a.y-b.y,a.z-b.z);}
static inline V mul(V a,float s){return v(a.x*s,a.y*s,a.z*s);} static inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V cross(V a,V b){return v(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);} static inline V norm(V a){float l=sqrtf(dot(a,a));return l>1e-12?mul(a,1/l):a;}
typedef struct{int n,x,y,w,h;V nn,a,b;float a0,b0,sa,sb;V alb;float glow;V p[64];}Face;
typedef struct{V c,u,w,n,rgb;float room;}Light;
typedef struct{V a,e1,e2;int f;}Tri;typedef struct{V lo,hi;int l,r,s,n;}Node;
static int W,H,NF,NL,NT;static Face*F;static Light*L;static Tri*T;static int*ord;static Node*N;static int NN;static float*img,*prev,*dir;static char*mask;
static V tmin(int i){Tri*t=T+i;V b=add(t->a,t->e1),c=add(t->a,t->e2);return v(fminf(t->a.x,fminf(b.x,c.x)),fminf(t->a.y,fminf(b.y,c.y)),fminf(t->a.z,fminf(b.z,c.z)));}
static V tmax(int i){Tri*t=T+i;V b=add(t->a,t->e1),c=add(t->a,t->e2);return v(fmaxf(t->a.x,fmaxf(b.x,c.x)),fmaxf(t->a.y,fmaxf(b.y,c.y)),fmaxf(t->a.z,fmaxf(b.z,c.z)));}
static int ax;static int cmp(const void*p,const void*q){V a=add(tmin(*(int*)p),tmax(*(int*)p)),b=add(tmin(*(int*)q),tmax(*(int*)q));float d=((float*)&a)[ax]-((float*)&b)[ax];return d<0?-1:d>0;}
static float half(V a){return a.x*a.y+a.y*a.z+a.z*a.x;}
static int build(int s,int n){int k=NN++;V lo=v(1e9,1e9,1e9),hi=v(-1e9,-1e9,-1e9);for(int i=s;i<s+n;i++){V a=tmin(ord[i]),b=tmax(ord[i]);lo=v(fminf(lo.x,a.x),fminf(lo.y,a.y),fminf(lo.z,a.z));hi=v(fmaxf(hi.x,b.x),fmaxf(hi.y,b.y),fmaxf(hi.z,b.z));}
 N[k].lo=lo;N[k].hi=hi;N[k].s=s;N[k].n=n;N[k].l=0;if(n<=3)return k;float best=1e30f;int ba=-1,bi=0;float*R=malloc(n*4);
 for(int a=0;a<3;a++){ax=a;qsort(ord+s,n,sizeof(int),cmp);V l=v(1e9,1e9,1e9),h=v(-1e9,-1e9,-1e9);for(int i=n-1;i>0;i--){V p=tmin(ord[s+i]),q=tmax(ord[s+i]);l=v(fminf(l.x,p.x),fminf(l.y,p.y),fminf(l.z,p.z));h=v(fmaxf(h.x,q.x),fmaxf(h.y,q.y),fmaxf(h.z,q.z));R[i]=half(sub(h,l))*(n-i);}l=v(1e9,1e9,1e9);h=v(-1e9,-1e9,-1e9);for(int i=1;i<n;i++){V p=tmin(ord[s+i-1]),q=tmax(ord[s+i-1]);l=v(fminf(l.x,p.x),fminf(l.y,p.y),fminf(l.z,p.z));h=v(fmaxf(h.x,q.x),fmaxf(h.y,q.y),fmaxf(h.z,q.z));float c=half(sub(h,l))*i+R[i];if(c<best){best=c;ba=a;bi=i;}}}
 free(R);ax=ba;qsort(ord+s,n,sizeof(int),cmp);int m=bi;int l=build(s,m),r=build(s+m,n-m);N[k].l=l;N[k].r=r;N[k].n=0;return k;}
static inline float slab(Node*n,V o,V id){float a=(n->lo.x-o.x)*id.x,b=(n->hi.x-o.x)*id.x,t0=a<b?a:b,t1=a<b?b:a,p,q;a=(n->lo.y-o.y)*id.y;b=(n->hi.y-o.y)*id.y;p=a<b?a:b;q=a<b?b:a;t0=t0>p?t0:p;t1=t1<q?t1:q;a=(n->lo.z-o.z)*id.z;b=(n->hi.z-o.z)*id.z;p=a<b?a:b;q=a<b?b:a;t0=t0>p?t0:p;t1=t1<q?t1:q;t0=t0>0?t0:0;return t1<t0?1e30f:t0;}
static int hit(V o,V d,float mx,float*tt,float*uu,float*vv,int any){V id=v(1/(fabsf(d.x)<1e-9f?1e-9f:d.x),1/(fabsf(d.y)<1e-9f?1e-9f:d.y),1/(fabsf(d.z)<1e-9f?1e-9f:d.z));struct{int n;float t;}st[96];int sp=0,best=-1;st[0].n=0;st[0].t=slab(N,o,id);sp=1;
 while(sp){sp--;if(st[sp].t>mx)continue;Node*n=N+st[sp].n;
  while(n->l){int l=n->l,r=n->r;float a=slab(N+l,o,id),b=slab(N+r,o,id);if(b<a){int q=l;l=r;r=q;float w=a;a=b;b=w;}if(a>mx){n=0;break;}if(b<=mx){st[sp].n=r;st[sp++].t=b;}n=N+l;}
  if(!n)continue;
  for(int i=n->s;i<n->s+n->n;i++){Tri*t=T+ord[i];V p=cross(d,t->e2);float de=dot(t->e1,p);if(fabsf(de)<1e-10f)continue;float iv=1/de;V s=sub(o,t->a);float u=dot(s,p)*iv;if(u<-1e-5f||u>1.00001f)continue;V q=cross(s,t->e1);float w=dot(d,q)*iv;if(w<-1e-5f||u+w>1.00001f)continue;float r=dot(t->e2,q)*iv;if(r>1e-4f&&r<mx){mx=r;best=ord[i];if(any)return best;*uu=u;*vv=w;}}}*tt=mx;return best;}
static inline float rnd(uint32_t*s){*s^=*s<<13;*s^=*s>>17;*s^=*s<<5;return(*s>>8)*(1.f/16777216.f);}
static int inside(Face*f,V p){for(int i=0;i<f->n;i++){V a=f->p[i],b=f->p[(i+1)%f->n];if(dot(cross(sub(b,a),sub(p,a)),f->nn)<-1e-4f)return 0;}return 1;}
static int pass,NS;
static void shade(V p,V n,uint32_t*s,V*out,V*od,V amb[6]){V c=v(0,0,0),dd=v(0,0,0);
 for(int i=0;i<NL;i++){Light*l=L+i;V d0=sub(l->c,p);float R2=dot(d0,d0);if(R2>400)continue;if(n.x*n.x+n.y*n.y+n.z*n.z>.1f&&dot(d0,n)<-2.5f)continue;if(dot(d0,l->n)>=0)continue;float area=4*sqrtf(dot(l->u,l->u)*dot(l->w,l->w));float us=sqrtf(dot(l->u,l->u))+sqrtf(dot(l->w,l->w));if(pass>=0&&dot(d0,n)<-us)continue;float bd=area*(l->rgb.x+l->rgb.y+l->rgb.z)*-dot(d0,l->n)/(sqrtf(R2)*fmaxf(R2,.05f)*9.42f);if(bd<.0035f)continue;int K=bd>.6f?10:bd>.15f?6:bd>.04f?3:1;
  for(int k=0;k<K;k++){V q=add(l->c,add(mul(l->u,rnd(s)*2-1),mul(l->w,rnd(s)*2-1)));V d=sub(q,p);float r2=dot(d,d),r=sqrtf(r2);d=mul(d,1/r);float cl=-dot(d,l->n);if(cl<=0)continue;float cs=pass<0?1:dot(d,n);if(cs<=0)continue;float t,u,w;if(hit(p,d,r-.04f,&t,&u,&w,1)>=0)continue;
   float g=cs*cl*area/(fmaxf(r2,.05f)*3.14159f*K);V e=mul(l->rgb,g);
   if(pass<0){for(int a=0;a<6;a++){float m=(a<2?d.x:a<4?d.y:d.z)*(a&1?-1:1);if(m>0)amb[a]=add(amb[a],mul(e,m));}}
   else{c=add(c,e);dd=add(dd,mul(d,e.x*.3f+e.y*.59f+e.z*.11f));}}}
 *out=c;*od=dd;}
static V sample(int ti,float u,float w){Tri*t=T+ti;Face*f=F+t->f;V p=add(t->a,add(mul(t->e1,u),mul(t->e2,w)));int x=f->x+(int)fminf(f->w-1,fmaxf(0,(dot(p,f->a)-f->a0)/fmaxf(f->sa,1e-6f)*f->w)),y=f->y+(int)fminf(f->h-1,fmaxf(0,(dot(p,f->b)-f->b0)/fmaxf(f->sb,1e-6f)*f->h));float*q=prev+(y*W+x)*3;return v(q[0]*f->alb.x,q[1]*f->alb.y,q[2]*f->alb.z);}
static void work(int fi){Face*f=F+fi;uint32_t s=fi*7919u+pass*104729u+12345;V ce=v(0,0,0);for(int i=0;i<f->n;i++)ce=add(ce,f->p[i]);ce=mul(ce,1.f/f->n);
  V t1=f->a,t2=f->b;
  for(int j=-1;j<=f->h;j++)for(int i=-1;i<=f->w;i++){int px=f->x+i,py=f->y+j;if(px<0||py<0||px>=W||py>=H)continue;float a=f->a0+fminf(f->sa,fmaxf(0,(i+.5f)/f->w*f->sa)),b=f->b0+fminf(f->sb,fmaxf(0,(j+.5f)/f->h*f->sb));V p=add(add(mul(f->a,a),mul(f->b,b)),mul(f->nn,dot(ce,f->nn)));
   for(int k=0;k<24&&!inside(f,p);k++)p=add(p,mul(sub(ce,p),.08f));p=add(p,mul(sub(ce,p),.004f));p=add(p,mul(f->nn,.006f));
   V c=v(0,0,0),d=v(0,0,0);if(pass==0)shade(p,f->nn,&s,&c,&d,0);
   else{for(int k=0;k<NS;k++){float r1=(k+rnd(&s))/NS,r2=rnd(&s),r=sqrtf(r1),ph=6.2831853f*fmodf(k*.618034f+r2*.2f,1);V w=norm(add(add(mul(t1,r*cosf(ph)),mul(t2,r*sinf(ph))),mul(f->nn,sqrtf(1-r1))));float t,u,q;int h=hit(p,w,60,&t,&u,&q,0);if(h<0){c=add(c,v(.02f,.03f,.05f));continue;}if(dot(F[T[h].f].nn,w)>0)continue;V e=sample(h,u,q);c=add(c,e);d=add(d,mul(w,e.x*.3f+e.y*.59f+e.z*.11f));}c=mul(c,1.f/NS);d=mul(d,1.f/NS);}
   float*o=img+(py*W+px)*3,*q=dir+(py*W+px)*3;o[0]=c.x;o[1]=c.y;o[2]=c.z;q[0]+=d.x;q[1]+=d.y;q[2]+=d.z;mask[py*W+px]=1;}}

#define X(n) __attribute__((export_name(#n)))
static float*tot,*OP;static size_t sz;
X(mem) void*mem(int n){return calloc(1,n);}
X(init) int init(char*b,int ns){int*h=(int*)b;W=h[0];H=h[1];NF=h[2];NL=h[3];NS=ns;b+=16;F=calloc(NF,sizeof(Face));if(!F)return 0;NT=0;for(int i=0;i<NF;i++){Face*q=F+i;memcpy(&q->n,b,20);b+=20;memcpy(&q->nn,b,68);b+=68;memcpy(q->p,b,12*q->n);b+=12*q->n;NT+=q->n-2;}L=malloc(NL*sizeof(Light)+4);memcpy(L,b,NL*sizeof(Light));
 T=malloc(NT*sizeof(Tri));int k=0;for(int i=0;i<NF;i++)for(int j=1;j<F[i].n-1;j++,k++){T[k].a=F[i].p[0];T[k].e1=sub(F[i].p[j],F[i].p[0]);T[k].e2=sub(F[i].p[j+1],F[i].p[0]);T[k].f=i;}
 ord=malloc(NT*4);for(int i=0;i<NT;i++)ord[i]=i;N=malloc(NT*2*sizeof(Node));build(0,NT);sz=(size_t)W*H*3;img=calloc(sz,4);prev=calloc(sz,4);dir=calloc(sz,4);mask=calloc(W*H,1);return img&&prev&&dir&&mask?NF:0;}
X(setpass) void setpass(int p){pass=p;}
X(face) void face_(int i){work(i);}
/* a worker bakes some faces and hands over only their part of the picture */
X(facesize) int facesize(int i){Face*f=F+i;return (f->w+2)*(f->h+2);}
X(rect) int rect(int i,int k){Face*f=F+i;return k==0?f->x-1:k==1?f->y-1:k==2?f->w+2:f->h+2;}
X(at) void*at(int k){return k==0?(void*)img:k==1?(void*)prev:k==2?(void*)dir:k==3?(void*)mask:0;}
X(probe) void probe(float*P,float*O,int i){V p;memcpy(&p,P+i*3,12);pass=-1;uint32_t s=i*977+5;V a[6]={0},c1,d1;shade(p,v(0,0,0),&s,&c1,&d1,a);int K=64;V b[6]={0};for(int k=0;k<K;k++){float z=1-2*(k+.5f)/K,ph=k*2.399963f,r=sqrtf(1-z*z);V w=v(r*cosf(ph),z,r*sinf(ph));float t,u,q;int hh=hit(p,w,60,&t,&u,&q,0);if(hh<0||dot(F[T[hh].f].nn,w)>0)continue;V e=mul(sample(hh,u,q),4.f/K);for(int m=0;m<6;m++){float g=(m<2?w.x:m<4?w.y:w.z)*(m&1?-1:1);if(g>0)b[m]=add(b[m],mul(e,g));}}for(int m=0;m<6;m++){V e=add(a[m],b[m]);memcpy(O+i*18+m*3,&e,12);}}
