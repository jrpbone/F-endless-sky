FACTS={}
def _cr(a,b):return np.array([a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],float)
SPAN=dict(reactor=0)
def deck(plan,facts,W=1024,dens=26.):
    """a plan with furniture and people -> the shapes of the deck, and what the light needs"""
    g=dict(np=np,_cr=_cr,json=json,math=math,struct=struct,io=io,CK_=c,CENTI=CENTI,ALB=ALB,J=plan,FX=facts,W=W,DENS=dens,OUT={},SHIP=plan['id'],__name__='deck')
    exec(compile(GEN,'gen','exec'),g);return g['OUT']
def cutaway(j,b):
    """which machines stay whole when the ship is seen from above, and lids for cut columns"""
    C=2.3;P=np.frombuffer(b,np.float32,j['off']['pos'][1],j['off']['pos'][0]).reshape(-1,3);I=np.frombuffer(b,np.uint32,j['off']['idx'][1],j['off']['idx'][0]);D={}
    for r,m,s,n in j['parts']:D.setdefault(r,[]).append(I[s:s+n].reshape(-1,3))
    keep=np.zeros(len(P)+1,int);caps=[]
    for r,L_ in D.items():
        if r>=len(j['rooms']):continue
        H=j['rooms'][r]['H'];t=np.vstack(L_);q=np.round(P[t.reshape(-1)]*100).astype(np.int64);u,inv=np.unique(q,axis=0,return_inverse=True);inv=inv.reshape(-1,3);par=np.arange(len(u))
        # join corners that share a triangle
        while True:
            m=np.minimum(np.minimum(par[inv[:,0]],par[inv[:,1]]),par[inv[:,2]]);n=par.copy()
            for k in range(3):np.minimum.at(n,inv[:,k],m)
            n=n[n]
            if (n==par).all():break
            par=n
        lt=par[inv[:,0]];cs=[]
        o=np.argsort(lt,kind='stable');ids_,st=np.unique(lt[o],return_index=True)
        for a,w in zip(ids_,np.split(o,st[1:])):v=u[inv[w]].reshape(-1,3)/100;cs.append((w,v.min(0),v.max(0),v))
        big=[k for k in cs if k[1][1]<2.2 and k[2][1]>C and k[2][1]<=min(4,H-.25) and .5<(k[2]-k[1])[[0,2]].min() and (k[2]-k[1])[[0,2]].max()<9];ids={id(k[0]) for k in big};n0=len(big)
        for k in cs:
            if id(k[0]) in ids or k[2][1]>4 or k[2][1]<=C or k[2][1]>H-.25:continue
            if any((B[1][[0,2]]-.25<k[1][[0,2]]).all() and (k[2][[0,2]]<B[2][[0,2]]+.25).all() for B in big[:n0]):big.append(k);ids.add(id(k[0]))
        for k in big:keep[t[k[0]].reshape(-1)]=1
        for k in cs:
            s=(k[2]-k[1])[[0,2]]
            if id(k[0]) not in ids and k[1][1]<.3 and k[2][1]>C+.6 and .15<s.min() and s.max()<2:
                h=hull2(k[3][:,[0,2]])
                if len(h)<3:continue
                m=h.mean(0);R0=np.mean(j['rooms'][r]['P'],0);f=m+(R0-m)/max(1e-6,np.linalg.norm(R0-m))*.7;caps.append([round(float(x),2) for x in np.r_[f,h.reshape(-1)]])
    keep=keep[:-1];d=np.diff(np.r_[0,keep,0]);return dict(whole=[[int(a),int(b)] for a,b in zip(np.where(d==1)[0],np.where(d==-1)[0])],caps=caps)
def hull2(p):
    p=sorted(set(map(tuple,np.round(p,3).tolist())))
    if len(p)<3:return np.array(p)
    def half(q):
        o=[]
        for a in q:
            while len(o)>1 and (o[-1][0]-o[-2][0])*(a[1]-o[-2][1])-(o[-1][1]-o[-2][1])*(a[0]-o[-2][0])<=0:o.pop()
            o.append(a)
        return o[:-1]
    return np.array(half(p)+half(p[::-1]))
def steps(d,off):
    b=bytearray(d)
    for k,n_,w in(('pos',3,4),('uv',2,4),('lm',2,2),('idx',1,4)):
        o,n=off[k];V=np.frombuffer(d[o:o+n*w],{4:'<u4',2:'<u2'}[w]).reshape(-1,n_);D=V.copy();D[1:]=V[1:]-V[:-1];b[o:o+n*w]=np.frombuffer(D.tobytes(),np.uint8).reshape(-1,n_*w).T.tobytes()
    return gzip.compress(bytes(b),6,mtime=0)
def packed(out,probes,lm,ld,glow):
    """the same kind of file as the ships of the game"""
    j=out['json'];j['glow']=[m for m in j['mats'].values() if m in glow];q=np.round(np.sqrt(np.clip(np.frombuffer(probes,np.float32)/6.,0,1))*255).astype(np.uint8).tobytes()
    z=lambda d:gzip.compress(d,6,mtime=0);dump=lambda o:json.dumps(o,separators=(',',':'),default=lambda x:x.item() if hasattr(x,'item') else x.tolist()).encode();L_={};B=b''
    for e,d,f in(('.json',z(dump(j)),[1]),('.bin',steps(out['bin'],j['off']),[1,1]),('_probes.bin',z(q),[1]),('_cut.json',z(dump(cutaway(j,out['bin']))),[1]),('_lm.jpg',lm,[]),('_ld.jpg',ld,[])):
        B+=b'\0'*(-len(B)%8);L_[e]=[len(B),len(d)]+f;B+=d
    h=json.dumps(L_,separators=(',',':')).encode();h+=b' '*(-(len(h)+4)%8);return struct.pack('<I',len(h))+h+B
