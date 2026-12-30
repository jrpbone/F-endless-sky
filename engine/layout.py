# the drawing of the player -> a plan with furniture and people
WORDS=dict(bridge='Bridge',reactor='Reactor',engine='Engine room',turret='Turret',guns='Guns',hall='Hall',crew='Crew quarters',mess='Mess',medical='Medical bay',armory='Armory',cargo='Cargo hold',command='Command room',shields='Shield room',bay='Bay')
KEY=dict(reactor='reactor',engine='engine',turret='turret',guns='gun',hall='hall passage corridor gallery',crew='quarters cabin crew bunk',mess='mess dining kitchen lounge',medical='medic clinic sick',armory='armory armoury weapon',cargo='cargo hold store storage',command='command map chart council',shields='shield battery',bay='bay hangar hall')
SOFT=('the bridge must be at least','things to hide behind','the player also cuts in','outside the hull','people:','ensigns must be','landing: keep')
class Bad(Exception):pass
def plan_of(d):
    """d: the drawing. returns names and the numbers that make() wants"""
    U=d['up'];nf=len(d['floors']);R=[];B={};by={};used=set()
    for r in d['rooms']:
        k=r['kind'];n=(r.get('name') or '').strip() or WORDS[k]
        if k=='bridge':n='Bridge'
        elif not any(w in n.lower() for w in KEY[k].split()):n+=' ('+WORDS[k].lower()+')'
        if k!='bridge' and 'bridge' in n.lower():n=n.lower().replace('bridge','deck').capitalize()
        m=n;i=2
        while n in used:n=f'{m} {i}';i+=1
        used.add(n);by[r['id']]=n;o=U*r['f'];x0,x1,a,b=r['x0']+.4+o,r['x1']-.4+o,r['z0']+.4,r['z1']-.4;t=r.get('taper',0);e,g=a+t,b-t
        R.append((n,k,x0,x1,a,b,e,g));B[r['id']]=dict(f=r['f'],x0=r['x0'],x1=r['x1'],z0=r['z0'],z1=r['z1'],n=n,k=k,t=t)
    S=[]
    for i,t in enumerate(d.get('stairs',[])):
        x0,z0=t['x0']+.4,t['z0']+.8;S.append(dict(k=t['f'],x0=x0,x1=round(x0+9.2,2),z0=round(z0,2),z1=round(z0+3.4,2),top=round(x0+8,2),h=3.2))
        for v,w in((0,'Stairs up' if i==0 else f'Stairs up {i+1}'),(1,'Stairs down' if i==0 else f'Stairs down {i+1}')):
            n=('Lower stairs' if v==0 else 'Upper stairs') if i==0 else (f'Lower stairs {i+1}' if v==0 else f'Upper stairs {i+1}');o=U*(t['f']+v);n=n+' stairs' if not n.endswith('stairs') and 0 else n
            n=(f'{"Second Third Fourth Fifth Sixth Seventh Eighth".split()[i-1]} ' if 0<i<8 else '')+('lower' if v==0 else 'upper')+' stairs';n=n[0].upper()+n[1:]
            R.append((n,'stairs',x0+o,round(x0+9.2+o,2),round(z0,2),round(z0+3.4,2)));B[t['id']+'ab'[v]]=dict(f=t['f']+v,x0=t['x0'],x1=t['x0']+10,z0=t['z0']+.4,z1=t['z0']+4.6,n=n,k='stairs',t=0)
    D=[]
    for q in d['doors']:
        f=q['f'];x,z=q['x'],q['z'];a=b=None
        for i,r in B.items():
            if r['f']!=f:continue
            if q['ax']=='x':
                if r['z0']-.01<=z<=r['z1']+.01:
                    if abs(r['x1']-x)<.05:a=r
                    elif abs(r['x0']-x)<.05:b=r
            elif r['x0']-.01<=x<=r['x1']+.01:
                if abs(r['z1']-z)<(.45 if r['k']=='stairs' else .05):a=r
                elif abs(r['z0']-z)<(.45 if r['k']=='stairs' else .05):b=r
        if not a or not b:continue
        if q['ax']=='x':u,v=max(a['z0']+.4+a['t'],b['z0']+.4)+1.31,min(a['z1']-.4-a['t'],b['z1']-.4)-1.31;p=z
        else:u,v=max(a['x0'],b['x0'])+1.71,min(a['x1'],b['x1'])-1.71;p=x
        if v<u-.02:raise Bad(f'There is no room for the door between {a["n"]} and {b["n"]}. They must share 3.5 metres of wall.')
        D.append((a['n'],b['n'],0 if v-u<.02 else min(1,max(0,(p-u)/(v-u)))))
    Ld=[]
    for l in d.get('ladders',[]):
        q=dict(k=l['f'],x=l['x'],z=round(l['z'],2))
        if l.get('wall',1)<0:q['wall']=-1
        Ld.append(q)
    return U,nf,R,B,by,S,D,Ld
def furnish(d,tries=60,seconds=8,say=None):
    import time
    U,nf,R,B,by,S,D,Ld=plan_of(d);crew=max(1,int(d.get('crew',1)));i=d['id'];area_=lambda r:(r[3]-r[2])*(r[5]-r[4])
    kinds={}
    for r in R:kinds.setdefault(r[1],[]).append(r)
    for k in('bridge','reactor'):
        if len(kinds.get(k,[]))!=1:raise Bad(f'The ship needs exactly one {WORDS[k].lower()} room.')
    live=[r for r in R if r[1] not in('hall','bridge','stairs','reactor')]
    if not live:raise Bad('Draw at least one normal room, for example crew quarters or cargo.')
    rr=kinds['reactor'][0];rad=min(1.6,max(.6,round((min(rr[3]-rr[2],rr[5]-rr[4])-5.1)/2,2)))
    if min(rr[3]-rr[2],rr[5]-rr[4])<6.05:raise Bad('The reactor room must be at least 7 by 7 metres.')
    h=d.get('hatch');top=max(r['f'] for r in B.values())
    if h:
        q=B[h['room']];ld=(q['n'],h['x']+U*q['f'],h['z'])
    else:
        br=kinds['bridge'][0];c=[r for r in live if min(r[3]-r[2],r[5]-r[4])>=3.4 and int((r[2]+1)//U)==int((br[2]+1)//U)] or live
        q=max(c,key=lambda r:math.dist((r[2],r[4]),(br[2],br[4]))+min(area_(r),60)*.4-(30 if r[1] in('turret','engine') else 0));ld=(q[0],round((q[2]+q[3])/2,2),round((q[4]+q[5])/2,2))
    con={r[0]:set() for r in R}
    for a,b,_ in D:con[a].add(b);con[b].add(a)
    for t in d.get('stairs',[]):a,b=B[t['id']+'a']['n'],B[t['id']+'b']['n'];con[a].add(b);con[b].add(a)
    seen={ld[0]};Q=[ld[0]]
    while Q:
        for b in con[Q.pop()]:
            if b not in seen:seen.add(b);Q.append(b)
    lost=[r[0] for r in R if r[0] not in seen]
    if lost:raise Bad('Nobody can walk to: '+', '.join(lost[:6])+(' and more' if len(lost)>6 else '')+'. Add doors or stairs.')
    ens=0 if crew<8 else 1 if crew<40 else 2
    P=[]
    for r in R:
        n,k,x0,x1,a,b=r[:6];w,l=b-a,x1-x0
        if k=='engine' and l>8.6 and w>5.6:
            m=1 if w<12 else 2
            for j in range(m):P.append(('thruster',n,x0+3.6,(a+(b-a)*(j+.5)/m),'tail'))
        if k=='turret' and l>7.4 and w>7.4:P.append(('turretbase',n,(x0+x1)/2,(a+b)/2,'nose'))
        if k=='guns' and l>6.4 and w>5.4:P.append(('gun',n,x1-2.3,(a+b)/2,'nose'))
    seat=d.get('seat');br=kinds['bridge'][0]
    if seat:P.append(('console','Bridge',seat['x']+U*B[seat['room']]['f']+1.0,seat['z'],'tail'))
    bx=[r[0] for r in R if r[1]=='armory'] or [];bx+=[r[0] for r in sorted(live,key=area_,reverse=True) if r[0] not in bx and r[0]!=ld[0]][:max(0,min(5,len(live)//4)+1-len(bx))];bx=bx or [live[0][0]]
    # rooms where men can cut in from the side: an outer wall to the left or right
    side=[]
    for r in live:
        n,k,x0,x1,a,b=r[:6]
        if k in('engine','turret') or a<-.3 and b>.3 or x1-x0<4.6:continue
        o=[q for q in R if q is not r and q[2]<x1 and q[3]>x0 and int((q[2]+1)//U)==int((x0+1)//U) and (q[5]<=a+.01 if b<=.3 else q[4]>=b-.01)]
        if not o:side.append((n,round((x0+x1)/2,1)))
    L[i]=dict(idea=d.get('about','') or 'Built by its own captain.',rad=rad,up=U,floors=d['floors'],stairs=S,ladders=Ld,rooms=R,doors=D,land=ld,side=side[:6],men='auto',ens=[],boxes=bx,props=[(a,b,round(x,2),round(z,2),f) for a,b,x,z,f in P])
    # officers stand in rooms far from the hatch
    far=sorted((r for r in live if r[0]!=ld[0]),key=lambda r:-math.dist((r[2]%U,r[4]),(ld[1]%U,ld[2])));far=far or live
    if ens:L[i]['ens']=[far[0][0]]+([next((r[0] for r in far[1:] if int(r[2]//U)!=int(far[0][2]//U)),far[-1][0])] if ens>1 else [])
    if not S:L[i].pop('stairs')
    hull={str(x):[[-999,999]] for x in range(-5,int(U*nf)+400)}
    FX=dict(id=i,name=d['name'],length=d['length'],crew=min(crew,120),crew_real=crew,ensigns=ens,cargo_tons=d.get('cargo',0),bunks=d.get('bunks',0),guns=d.get('guns',[]),turrets=d.get('turrets',[]),engines=[[0,0]],outfits=d.get('outfits',{}),hull=hull,hai=d.get('style',0),up=U,floors=nf);FACTS[i]=FX
    best=None;why={};t=time.time();s0=int(d.get('seed',0))*1000;glob=globals()
    for s in range(tries*4):
        glob['MORE']={0:.45,1:1,2:1.5}[d.get('stuff',1)]*(1-.12*(s//12) if s<72 else .2)
        p,r=make(i,s0+s)
        if p is None:
            why[r[:160]]=why.get(r[:160],0)+1
            if r=='man' and sum(v for k,v in why.items() if k=='man')%3==0 and FX['crew']>2:FX['crew']=max(1,int(FX['crew']*.85));L[i]['ens']=L[i]['ens'][:0 if FX['crew']<8 else 1 if FX['crew']<30 else 2];FX['ensigns']=len(L[i]['ens'])
        elif not best or r[0]>best[1][0]:best=(p,r)
        if say:say(s)
        if best and (s>=3 or time.time()-t>seconds*.4) or time.time()-t>seconds*(1 if best else 4):break
    if not best:raise Bad(human(max(why,key=why.get)) if why else 'It did not work out')
    lk={by[r['id']]:r['look'] for r in d['rooms'] if r.get('look')}
    for r in best[0]['rooms']:
        if r['name'] in lk:r['look']=lk[r['name']]
    p=best[0];p['name']=d['name'];return p,FX,dict(side=[n for n,_ in side],hatch=ld[0],men=len(p['people']['crew'])+len(p['people']['ensigns'])+1,names=by)
def human(e):
    if e=='box':return 'There is no free place for a weapon box. Make a room bigger.'
    if e=='console':return 'The console does not fit in the bridge. Make the bridge bigger or move the captain\'s seat away from the doors.'
    if e=='man':return 'The crew does not fit in the rooms. Draw more rooms or lower the crew.'
    m=e.split(': tight')
    if len(m)>1:return f'Nobody can reach every corner of {m[0]}. Give it a door, or make it bigger.'
    if e.startswith('landing'):return 'The hatch needs a free place of about 3.5 by 3.5 metres, not in the bridge and not in a hall.'
    return e[0].upper()+e[1:]
