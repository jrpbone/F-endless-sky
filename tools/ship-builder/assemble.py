# puts the tools that made the 253 ships together into one file that runs in a web page
import json,re,os
import numpy as np
from PIL import Image
chk=open('/home/claude/pack/floorkit/check.py').read();chk=chk[:chk.index('def draw(plan')]
bld=open('/home/claude/pack/floorkit/build.py').read();bld=bld[bld.index('L={}'):bld.index('FACTS={}')]
gen=open('/home/claude/fal/gen.py').read();gen=gen[gen.index('import numpy'):]
top,rest=gen.split("exec(open('plan_'+SHIP+'.py').read())\n")
fj=open('/home/claude/pack/fromjson.py').read();fj=fj[fj.index('STY=dict('):]
def one(s,a,b,n=1):
    assert s.count(a)>=1,a[:80];return s.replace(a,b)
fj=one(fj,"open('/home/claude/fal/plan_centipede.py').read()","CENTI")
fj=one(fj,"CK.E.clear();CK.check(J,FX);assert not CK.E,CK.E\n","")
fj=one(fj,"raise SystemExit('prop? '+t)","raise ValueError('prop? '+t)")
# what comes after the rooms: no files, sizes that can be chosen
i=rest.index('LS=5.');rest=rest[:i]+"LS=5.;d=DENS\n"+rest[rest.index('while pack(W,d)'):]
rest=re.sub(r"print\('density'.*\n","",rest)
rest=one(rest,"json.dump({k:M[k] for k in mats},open('mats.json','w'))","pass")
a=rest.index('alb={}');b=rest.index('# faces for the baker');rest=rest[:a]+"alb={m:np.array(ALB.get(M[m].replace('/','_'),[.3,.3,.3])) for m in mats}\n"+rest[b:]
rest=one(rest,"with open(SHIP+'.in','wb') as o:","o=io.BytesIO()\nif 1:")
rest=one(rest,"with open(SHIP+'.pts','wb') as o: o.write","OUT['in']=o.getvalue();o=io.BytesIO()\nif 1: o.write")
rest=one(rest,"open('out/'+SHIP+'.bin','wb').write(B)\n","OUT['pts']=o.getvalue();OUT['bin']=bytes(B)\n")
i=rest.index("json.dump(dict(off=off");j=rest.index("open('out/'+SHIP+'.json','w')",i);k=rest.index('\n',j)
line=rest[i:k];print(line[-200:])
line="OUT['json']="+line[len('json.dump('):line.index(",open('out/'")]
rest=rest[:i]+line+"\n"+re.sub(r"print\('verts'.*","OUT['n']=[len(pos),len(idx)//3,len(F),len(L)]",rest[k+1:])

# --- the slow parts, done with whole arrays
i=chk.index('def walk(R,DW');j=chk.index('def flood(');chk=chk[:i]+'''def walk(R,DW,S,cell=.25,body=.32):
    import numpy as np
    X=[p[0] for q in R for p in q['poly']];Z=[p[1] for q in R for p in q['poly']];x0,z0=min(X)-1,min(Z)-1;nx=int((max(X)+1-x0)/cell)+1;nz=int((max(Z)+1-z0)/cell)+1;G={}
    xs=x0+np.arange(nx+3)*cell;zs=z0+np.arange(nz+3)*cell;full=np.zeros((nx+3,nz+3),bool);g=np.full((nx+3,nz+3),-9)
    for s in S:
        if s[5]>.5:
            a,b=np.searchsorted(xs,s[1]-body,'right'),np.searchsorted(xs,s[3]+body,'left');c_,d=np.searchsorted(zs,s[2]-body,'right'),np.searchsorted(zs,s[4]+body,'left');full[a:b,c_:d]=1
    for k,q in enumerate(R):
        p=q['poly'];a,b=min(v[0] for v in p),max(v[0] for v in p);c_,d=min(v[1] for v in p),max(v[1] for v in p);i0,i1,j0,j1=int((a-x0)/cell),int((b-x0)/cell)+2,int((c_-z0)/cell),int((d-z0)/cell)+2
        XX,ZZ=np.meshgrid(xs[i0:i1],zs[j0:j1],indexing='ij');ok=np.ones(XX.shape,bool);sg=1 if area(p)>0 else -1
        for t in range(len(p)):
            u,w=p[t],p[(t+1)%len(p)];l=math.dist(u,w);ok&=sg*((w[0]-u[0])*(ZZ-u[1])-(w[1]-u[1])*(XX-u[0]))/l>=body-1e-6
        v=g[i0:i1,j0:j1];v[ok&~full[i0:i1,j0:j1]]=k
    for ax,g0,g1,x,z in DW:
        U,V,c_=(xs,zs,z) if ax=='x' else (zs,xs,x);a=(U>=g0-.5)&(U<=g1+.5);b=np.abs(V-c_)<.95-body;m=np.outer(a,b) if ax=='x' else np.outer(b,a);g[m&(g==-9)&~full]=-1
    for i,j in zip(*np.nonzero(g>-9)):G[int(i),int(j)]=int(g[i,j])
    return G,x0,z0
'''+chk[j:]
i=rest.index('LS=5.');j=rest.index("mats=sorted(");rest=rest[:0]+'''LS=5.;d=DENS
for f in F:
    P=f['p']=np.array(f['p']);_a,_b=P@f['a'],P@f['b'];f['a0'],f['b0']=_a.min(),_b.min();f['sz']=(float(_a.max()-_a.min()),float(_b.max()-_b.min()))
_Sz=np.array([f['sz'] for f in F]);_D=np.array([f['dens'] or 1e9 for f in F])
def pack(W,dens,put=False):
    d=np.minimum(_D,dens);w=np.maximum(2,np.ceil(_Sz[:,0]*d)).astype(int)+2;h=np.maximum(2,np.ceil(_Sz[:,1]*d)).astype(int)+2;x=y=sh=0;w=np.minimum(w,W)
    for i in np.argsort(-h,kind='stable').tolist():
        a,b=int(w[i]),int(h[i])
        if x+a>W:x=0;y+=sh;sh=0
        if put:F[i]['rect']=(x+1,y+1,a-2,b-2)
        x+=a;sh=max(sh,b)
    return y+sh
while pack(W,d)>W:d*=.96
pack(W,d,True)
OUT['dens']=d
'''+rest[j:]
i=rest.index('pts=[];pid=[]');j=rest.index("if 1: o.write(struct.pack('<i',len(pts)))");k=rest.rindex('OUT[',0,j)
rest=rest[:i]+'''_x=PG[0]+np.arange(PG[2])[None,:];_z=PG[1]+np.arange(PG[3])[:,None];_X,_Z=np.broadcast_arrays(_x,_z);_ok=np.zeros(_X.shape,bool)
for r in R:
    P=r['P'];m=np.ones(_X.shape,bool)
    for k in range(len(P)):
        p,q=P[k],P[(k+1)%len(P)];m&=(q[0]-p[0])*(_Z-p[1])-(q[1]-p[1])*(_X-p[0])>-.15*math.hypot(q[0]-p[0],q[1]-p[1])
    _ok|=m
for D in DOORS:
    a,b=sorted((D['g0'],D['g1']));h=D['w']/2+.1;_ok|=(a-.2<=_X)&(_X<=b+.2)&(abs(_Z-D['c'])<h) if D['axis']=='x' else (a-.2<=_Z)&(_Z<=b+.2)&(abs(_X-D['c'])<h)
for c_ in COL:
    if c_[5]<1.2<c_[6]:ca,sa=math.cos(c_[4]),math.sin(c_[4]);dx,dz=_X-c_[0],_Z-c_[1];_ok&=~((abs(dx*ca-dz*sa)<c_[2]+.05)&(abs(dx*sa+dz*ca)<c_[3]+.05))
pts=[];pid=[]
for j in range(PG[3]):
    for i in range(PG[2]):
        pid.append(len(pts) if _ok[j,i] else -1)
        if _ok[j,i]:x,z=PG[0]+i,PG[1]+j;pts.append((x,1.2+RAMP(x,z),z))
'''+rest[k:]
# every room can have its own walls, floor, colours and lamps
top=one(top,"tint=tint or TINT.get(mat)))","tint=_rt(mat,tint or TINT.get(mat))))\nROOMT={}\n_FL={'floor','floorD','floorW','efloor','efloor5','plate','tread','clang','xcarpet','grate'};_WA={'wallB','wallA','wallC','wallBig','wallQ','wallO','dark','ewall','ewall2','ewall4','panel','panel2','xpanel','xnavy','xivory'}\ndef _rt(m,t):\n    q=ROOMT.get(cur[0])\n    if not q:return t\n    x=q[0] if m in _WA else q[1] if m in _FL else None\n    if not x:return t\n    if m.startswith('x'):t=None\n    return tuple(min(1.59,a*b) for a,b in zip(t or (1,1,1),x))")
fj=one(fj,"for q in J['rooms']:\n    if q['kind']=='stairs'",'''for _n,_v in dict(xpanel='x_panel',xnavy='x_navy',xcarpet='x_carpet',xceil='x_ceil',xwood='x_wood',xbrass='x_brass',xivory='x_ivory').items():M.setdefault(_n,_v)
_hx=lambda h:[(int(h[i:i+2],16)/255)**2.2 for i in(1,3,5)]
_tn=lambda h:[c/.19 for c in _hx(h)] if h else None
WT=dict(plates='wallB',big='wallBig',ribs='wallQ',stripes='wallO',dark='dark',steel='ewall',machine='ewall2',heavy='ewall4',wood='xpanel',navy='xnavy',ivory='xivory');FT=dict(metal='floor',dark='floorD',machine='efloor',heavy='efloor5',plate='plate',grip='tread',clean='clang',carpet='xcarpet')
for _i,_q in enumerate(J['rooms']):
    _l=_q.get('look')
    if _l:ROOMT[_i]=(_tn(_l.get('wc')),_tn(_l.get('fc')))
for q in J['rooms']:
    if q['kind']=='stairs\'''')
fj=one(fj,"H,w,f,c,k=STY[q['kind']];","H,w,f,c,k=STY[q['kind']];_l=q.get('look') or {};w=WT.get(_l.get('w'),w);f=FT.get(_l.get('f'),f);k=dict(k,kick='xwood',covemat='xivory') if _l.get('w') in('wood','navy','ivory') else k;c='xceil' if _l.get('w') in('wood','navy','ivory') else c;")
fj=one(fj,"m,rgb=LK[k];rgb=tuple(a*b for a,b in zip(rgb,LMUL));","m,rgb=LK[k];rgb=tuple(a*b for a,b in zip(rgb,LMUL));_l=next((q.get('look') for q in J['rooms'] if q['name']==r['name']),None) or {};_c=_hx(_l['lc']) if _l.get('lc') else None;_b=float(_l.get('lb') or 1);rgb=tuple((max(rgb)*(.06+.94*a/max(max(_c),.01)) if _c else v)*_b for v,a in zip(rgb,_c or rgb));")
bld=one(bld,"en=[man(n) for n in ens];cr=[man(n) for n in crew]","en=[q for q in(man(n) for n in ens) if q];cr=[q for q in(man(n) for n in crew) if q]")
centi=open('/home/claude/fal/plan_centipede.py').read()
# mean colour of every wall picture, for the light that bounces off it
alb={}
for l in open('/home/claude/art/lv.txt'):
    p=l.strip();n=os.path.basename(p)[:-4]
    try:im=np.asarray(Image.open('/home/claude/art/maps/'+p).convert('RGB').resize((16,16),3)).astype(float)/255
    except Exception:continue
    alb[n]=[round(float(v),4) for v in (im**2.2).mean((0,1))*1.5]
extra=open('cut.py').read()+open('layout.py').read()
bld=one(bld,"if not put(t,n,200,(x,z),f):return None,'no place for '+t+' in '+n","put(t,n,200,(x,z),f)")
bld=one(bld,"w=max(3 if A>=40 else 2,round(A/DEN.get(k,15)))","w=max(1,round(max(3 if A>=40 else 2,A/DEN.get(k,15))*MORE))")
bld=one(bld,"if k=='hall':w=3 if A>=40 else 1","if k=='hall':w=round(2*MORE) if A>=40 else 0")
bld=one(bld,"    if c.E:return None,c.E[0]\n","    c.E[:]=[e for e in c.E if not any(q in e for q in SOFT)]\n    if c.E:return None,c.E[0]\n")
bld=one(bld,"if b<a*.9:","if b<a*.7:")
bld='MORE=1\n'+bld
src=f'''# made by assemble.py
import json,math,struct,io,random,sys,gzip,types,contextlib
import numpy as np
from collections import deque
ALB=json.loads({json.dumps(json.dumps(alb))})
CENTI={centi!r}
CHK={chk!r}
c=types.ModuleType('check');exec(compile(CHK,'check','exec'),c.__dict__);sys.modules['check']=c
{bld}
GEN={(top.replace('np.cross(','_cr(').replace('import numpy as np, json, math, struct','')+chr(10)+'CK=CK_'+chr(10)+fj+chr(10)+rest).replace('np.cross(','_cr(')!r}
{extra}
'''
open('../app/deck.py','w').write(src);print(len(src)//1024,'KB',len(alb),'colours')
