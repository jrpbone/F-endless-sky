"""the game's own files -> what the builder needs: outfits.txt, ships.txt, world.json, thumbs"""
import glob,re,json,os,math
from PIL import Image
G='/home/claude/f-endless-mobile/';O='/home/claude/builder/web/data/';os.makedirs(O,exist_ok=True)
tk=re.compile(r'`([^`]*)`|"([^"]*)"|(\S+)')
def toks(l):
    r=[]
    for m in tk.finditer(l):
        if m[3] and m[3][0]=='#':break
        r.append(m[1] if m[1] is not None else m[2] if m[2] is not None else m[3])
    return r
B=[]
for f in sorted(glob.glob(G+'data/**/*.txt',recursive=True)):
    if '_deprecated' in f:continue
    cur=None
    for l in open(f,encoding='utf8',errors='ignore'):
        l=l.rstrip()
        if not l.strip() or l.strip().startswith('#'):continue
        if l[0]!='\t':cur=[toks(l),[l],f[len(G)+5:]];B.append(cur)
        elif cur:cur[1].append(l)
def kids(b):return [toks(l) for l in b[1][1:] if not l.startswith('\t\t')]
print(len(B),{k:sum(b[0][0]==k for b in B if b[0]) for k in('outfit','ship','fleet','government','system','planet','shipyard','outfitter','start')})
def alt(p):
    for e in('.png','.jpg','.webp','.avif'):
        if os.path.exists(G+'images/'+p+e):return G+'images/'+p+e
        if os.path.exists(G+'images/'+p+'@2x'+e):return G+'images/'+p+'@2x'+e
    q=sorted(glob.glob(G+'images/'+glob.escape(p)+'[+~=^*-]*'));q=[x for x in q if re.match(r'.*[-+~=^](0+)?(0)?(@2x)?\.\w+$',x)] or q;return q[0] if q else None
def atlas(items,s,name,cols):
    """items: [key,path]"""
    I={};n=len(items);im=Image.new('RGBA',(cols*s,math.ceil(n/cols)*s))
    for i,(k,p) in enumerate(items):
        a=Image.open(p).convert('RGBA');a.thumbnail((s-2,s-2),3);im.paste(a,(i%cols*s+(s-a.width)//2,i//cols*s+(s-a.height)//2));I[k]=i
    im.save(O+name+'.webp',quality=82,method=6);print(name,im.size,os.path.getsize(O+name+'.webp')//1024,'KB');return I
W={}
# outfits, only those with a category that a ship can use
of=[];th={}
for b in B:
    if b[0][0]=='outfit':
        d={k[0]:k for k in kids(b)};c=(d.get('category') or ['',''])[1]
        if c in('Minerals','Licenses','') or b[0][1] in th:continue
        of.append(b);th[b[0][1]]=alt(d['thumbnail'][1]) if 'thumbnail' in d else None
open(O+'outfits.txt','w').write('\n'.join('\n'.join(b[1]) for b in of)+'\n')
W['ot']=atlas([(k,p) for k,p in th.items() if p],72,'outfits',24)
sh=[];st={}
for b in B:
    if b[0][0]=='ship' and len(b[0])==2:
        d={k[0]:k for k in kids(b)}
        if 'sprite' not in d:continue
        c=next((toks(l)[1] for l in b[1] if re.match(r'\t\t"?category',l)),'')
        if c=='Game Mechanics' or b[0][1] in st:continue
        p=alt(d['sprite'][1])
        if not p:continue
        a=Image.open(p);z=.5 if '@2x' in p else 1;st[b[0][1]]=[p,d['sprite'][1],round(a.width*z),round(a.height*z),b[2].split('/')[0]];sh.append(b)
open(O+'ships.txt','w').write('\n'.join('\n'.join(l for l in b[1] if not re.match(r'\t(leak|description)',l)) for b in sh)+'\n')
I=atlas([(k,v[0]) for k,v in st.items()],128,'ships',20);W['st']={k:[I[k],*v[1:]] for k,v in st.items()}
# fleets that really fly around
used=set()
for b in B:
    if b[0][0]=='system':used|={k[1] for k in kids(b) if k[0]=='fleet'}
fl=[]
for b in B:
    if b[0][0]=='fleet' and b[0][1] in used:
        g=next((k[1] for k in kids(b) if k[0]=='government'),'');w=sum(int(float(k[1])) if len(k)>1 else 1 for k in kids(b) if k[0]=='variant');fl.append([b[0][1],g,w])
W['fleets']=fl
gc={}
for b in B:
    if b[0][0]=='government':
        c=next((k for k in kids(b) if k[0]=='color'),None);n=next((k[1] for k in kids(b) if k[0]=='display name'),b[0][1]);v=[min(255,int(float(x)*255)) for x in c[1:4]] if c and len(c)>3 else [150]*3;gc[b[0][1]]=[n,'#%02x%02x%02x'%tuple(v)]
W['gov']={g:gc.get(g,[g,'#999']) for g in sorted({f[1] for f in fl})}
pl={}
for b in B:
    if b[0][0]=='planet':
        K=kids(b);pl.setdefault(b[0][1],[0,0]);pl[b[0][1]][0]|=any(k[0]=='shipyard' for k in K);pl[b[0][1]][1]|=any(k[0]=='spaceport' for k in K)
sy=[]
for b in B:
    if b[0][0]=='system':
        K=kids(b);p=next((k for k in K if k[0]=='pos'),None);g=next((k[1] for k in K if k[0]=='government'),'')
        if not p or any(k[0] in('hidden','inaccessible') for k in K):continue
        P=[]
        for l in b[1]:
            t=toks(l)
            if t and t[0]=='object' and len(t)>1 and t[1] in pl and pl[t[1]][1]:P.append(t[1])
        L=[k[1] for k in K if k[0]=='link']
        sy.append([b[0][1],round(float(p[1])),round(float(p[2])),g,[[n,pl[n][0]] for n in dict.fromkeys(P)],L])
W['sys']=sy;W['cat']=[l.strip().strip('"') for l in open(G+'data/categories.txt') if l.startswith('\t"')][:14]
# metres per picture point, from the ships that have decks
r=[]
for f in glob.glob('/home/claude/pack/*/*.facts.json'):
    F=json.load(open(f))
    if F['name'] in st:r.append(F['length']/st[F['name']][3])
r.sort();print('metres per point',r[0],r[len(r)//2],r[-1]);W['mpp']=round(r[len(r)//2],4)
g=set()
for f in glob.glob('/home/claude/fal/out/*.json'):
    try:j=json.load(open(f));g|=set(j.get('glow') or [])
    except Exception:pass
W['glow']=sorted(g)
json.dump(W,open(O+'world.json','w'),separators=(',',':'));print('govs',len(W['gov']),'fleets',len(fl),'systems',len(sy),'yards',sum(p[1] for s in sy for p in s[4]),'glow',W['glow'][:9],[ (f,os.path.getsize(O+f)//1024) for f in os.listdir(O)])
