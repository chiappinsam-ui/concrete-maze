"""TRIALS, big version: plans the maze and writes export/ue/scene_giant.json.  python 14_expand_layout.py <outdir>"""
import random,json,math,sys
from collections import Counter
OUT=sys.argv[1]
N,C,P,Y=31,15,18.,2                 # cells, middle cell, metres per cell, yard reaches Y cells from the middle
HT=(30.,38.,46.); EDGE=(6,11)      # wall height of the three layers; last cell ring of layers 1 and 2
T,TS,GAP=8.,6.,10.; K=GAP/8         # wall thickness, moving wall thickness, wall length, door scale
ring=lambda c:max(abs(c[0]-C),abs(c[1]-C))
layer=lambda c:0 if ring(c)<=EDGE[0] else 1 if ring(c)<=EDGE[1] else 2
yard={(i,j) for i in range(N) for j in range(N) if ring((i,j))<=Y}
cells=[(i,j) for i in range(N) for j in range(N)]
inside=lambda c:0<=c[0]<N and 0<=c[1]<N
def ed(a,b):
    a,b=sorted((a,b)); return ('v' if a[0]!=b[0] else 'h',a[0],a[1])
def ends(e): return ((e[1],e[2]),(e[1]+1,e[2]) if e[0]=='v' else (e[1],e[2]+1))
def nb(c): return [q for q in((c[0]+1,c[1]),(c[0]-1,c[1]),(c[0],c[1]+1),(c[0],c[1]-1)) if inside(q)]
def bfs(op,s):
    pr={s:None}; q=[s]
    for c in q:
        for n in nb(c):
            if n not in pr and ed(c,n) in op: pr[n]=c; q.append(n)
    return pr
def path(pr,c):
    r=[]
    while c is not None: r.append(c); c=pr[c]
    return r[::-1]
def elayer(e): return max(layer(c) for c in ends(e) if inside(c))
def epos(e):
    x,y=P*(e[1]-C),P*(e[2]-C); return (x+P/2,y,90.) if e[0]=='v' else (x,y+P/2,0.)
alle={ed(c,n) for c in cells for n in nb(c)}
inner={ed(a,b) for a in yard for b in nb(a) if b in yard}
yardwall={ed(a,b) for a in yard for b in nb(a) if b not in yard}
ringwall=[{e for e in alle if e not in yardwall and {layer(c) for c in ends(e)}=={k,k+1}} for k in(0,1)]
doors=[('h',C,C+Y),('h',C,C-Y-1),('v',C-Y-1,C),('v',C+Y,C)]
free=alle-inner-yardwall-ringwall[0]-ringwall[1]
def coll(e,s): return (e[0],e[1]+s*(e[0]=='h'),e[2]+s*(e[0]=='v'))
def touching(e):
    """each pillar at the end of a wall, with the walls square to it there"""
    k,i,j=e
    if k=='v': return [((i,j-1),[('h',i,j-1),('h',i+1,j-1)]),((i,j),[('h',i,j),('h',i+1,j)])]
    return [((i-1,j),[('v',i-1,j),('v',i-1,j+1)]),((i,j),[('v',i,j),('v',i,j+1)])]
def tree(R,zone,start,op):
    st=[start]; vis={start}
    while st:
        c=st[-1]; o=[n for n in nb(c) if n in zone and n not in vis]
        if not o: st.pop(); continue
        n=None
        if len(st)>1:
            f=(2*c[0]-st[-2][0],2*c[1]-st[-2][1])
            if f in o and R.random()<.5: n=f
        n=n or R.choice(o); op.add(ed(c,n)); vis.add(n); st.append(n)
    assert vis==zone
def spread(R,pool,n,far):
    got=[]
    for e in R.sample(sorted(pool),len(pool)):
        x,y,_=epos(e)
        if all(math.hypot(x-epos(g)[0],y-epos(g)[1])>far for g in got): got.append(e)
        if len(got)==n: return got
def plan(seed):
    R=random.Random(seed); A=set(inner)|set(doors)
    for k in range(3):
        z={c for c in cells if layer(c)==k and c not in yard}; tree(R,z,R.choice(sorted(z)),A)
    # six gates in each ring wall, of which four are open at a time; two trade places every shift
    gates=[spread(R,ringwall[k],6,(90,150)[k]) for k in(0,1)]
    if None in gates: return
    closed=sorted(free-A); R.shuffle(closed); A|=set(closed[:34])      # some loops, so a chase has a way round
    for g in gates: A|=set(g[:4])
    B=set(A); used=set(); mv=[]
    static=lambda e:e in free and e not in A and e not in B and e not in used
    def ok(): return len(bfs(B,(C,C)))==N*N
    for g in gates:
        for e in g[:2]: B.discard(e); mv.append(('sink',e,None,1,0))
        for e in g[4:]: B.add(e); mv.append(('sink',e,None,0,0))
        used|=set(g)
    if not ok(): return
    want=Counter(swing=44,sinkup=14,sinkdn=14,slideopen=10,slideshut=6)
    order=[k for k,v in want.items() for _ in range(v)]; R.shuffle(order); pool=sorted(free); fail=0
    for kind in order:
        for _ in range(400):
            e=R.choice(pool)
            if e in used: continue
            if kind=='swing':
                if e in A: continue
                pv,sq=R.choice(touching(e)); f=R.choice(sq)
                if f not in free or f in used or f not in A: continue
                B.add(e); B.discard(f)
                if ok(): used|={e,f}; mv.append(('swing',e,(f,pv),0,0)); break
                B.discard(e); B.add(f)
            elif kind=='sinkup':
                if e not in A: continue
                B.discard(e)
                if ok(): used.add(e); mv.append(('sink',e,None,1,0)); break
                B.add(e)
            elif kind=='sinkdn':
                if e in A: continue
                B.add(e); used.add(e); mv.append(('sink',e,None,0,0)); break
            else:
                s=R.choice((1,-1)); h=coll(e,s)
                if not static(h) or elayer(h)!=elayer(e): continue
                if kind=='slideopen':
                    if e in A: continue
                    B.add(e); used|={e,h}; mv.append(('slide',e,h,0,0)); break
                if e not in A: continue
                B.discard(e)
                if ok(): used|={e,h}; mv.append(('slide',e,h,1,0)); break
                B.add(e)
        else: fail+=1
    # little ones that only ever open a short cut
    for kind,n in(('slide',46),('sink',44)):
        for _ in range(4000):
            if not n: break
            e=R.choice(pool)
            if not static(e): continue
            if kind=='slide':
                h=coll(e,R.choice((1,-1)))
                if not static(h) or elayer(h)!=elayer(e): continue
                used|={e,h}; mv.append(('slide',e,h,0,1))
            else: used.add(e); mv.append(('sink',e,None,0,1))
            n-=1
    pa,pb=bfs(A,(C,C)),bfs(B,(C,C))
    ex=max((c for c in cells if c[1]==N-1 and 1<c[0]<N-2),key=lambda c:min(len(path(pa,c)),len(path(pb,c))))
    a,b=path(pa,ex),path(pb,ex)
    if all(ed(p,q) in B for p,q in zip(a,a[1:])): return     # the first way out must break when it shifts
    score=min(len(a),160)+min(len(b),160)-.5*len(set(a)&set(b))-3*fail
    return score,seed,A,B,mv,ex,a,b,gates
best=max((p for p in map(plan,range(400)) if p),key=lambda p:p[0])
_,seed,A,B,mv,ex,pa,pb,gates=best
R=random.Random(seed+1); exitE=('h',ex[0],N-1)
bound=[('v',-1,j) for j in range(N)]+[('v',N-1,j) for j in range(N)]+[('h',i,-1) for i in range(N)]+[('h',i,N-1) for i in range(N)]
own={e for k,e,o,s,a in mv}|{o[0] for k,e,o,s,a in mv if k=='swing'}
static=sorted((alle-A-B-own-set(doors))|(set(bound)-{exitE}))
S={}; M=[]
def put(mesh,x,y,z=0,r=0,s=(1,1,1)): S.setdefault(mesh,[]).append([round(x,3),round(y,3),round(z,3),r%360,*s])
for n,e in enumerate(static):
    x,y,a=epos(e); k=elayer(e); put('SM_GiantWall_%d%s'%(k,R.choice('ABR')),x,y,0,a+R.choice((0,180)))
    out=e in bound
    for side in(0,180):
        t=math.radians(a+side); d=(math.sin(t),-math.cos(t)); f=lambda q:(x+d[0]*q,y+d[1]*q); c=(round((x+d[0]*P/2)/P)+C,round((y+d[1]*P/2)/P)+C)
        if not inside(c): 
            if R.random()<.8: put('SM_Moss_%d%s'%(k,R.choice('AB')),*f(T/2+.02),HT[k]-.02,a+side)
            continue
        if R.random()<(.94,.88,.80)[k]: put('SM_Moss_%d%s'%(k,R.choice('AB')),*f(T/2+.02),HT[k]-.02,a+side)
        put('SM_GrassStrip_%d'%R.randrange(4),*f(T/2+.05),0,a+side,(1.25,1.25,1.25))
        if R.random()<.6: put('SM_Rubble_%d'%R.randrange(4),*f(T/2+.1),0,a+side,(1.25,1.25,1.25))
for i in range(-1,N):
    for j in range(-1,N):
        if C-Y<=i<C+Y and C-Y<=j<C+Y: continue
        k=max(layer(c) for c in((i,j),(i+1,j),(i,j+1),(i+1,j+1)) if inside(c)); put('SM_GiantPillar_%d%s'%(k,R.choice('AB')),P*(i-C)+P/2,P*(j-C)+P/2,0,R.randrange(4)*90)
# moss on every pillar face that no wall, still or moving, ever touches
busy=set(static)|own|(alle-A)|(alle-B)|set(doors)|{exitE}
for (n,ts) in [(n,list(t)) for n,t in S.items() if 'GiantPillar' in n]:
    for t in ts:
        i,j=round((t[0]-P/2)/P)+C,round((t[1]-P/2)/P)+C; k=int(n[-2])
        for r,e in((0,('v',i,j)),(90,('h',i+1,j)),(180,('v',i,j+1)),(270,('h',i,j))):
            c=((i,j),(i+1,j+1)); q=math.radians(r); d=(math.sin(q),-math.cos(q))
            if e in busy or not (0<=e[1]<N and 0<=e[2]<N): continue
            if R.random()<(.92,.85,.78)[k]: put('SM_Moss_%d%s'%(k,R.choice('AB')),t[0]+d[0]*(T/2+.27),t[1]+d[1]*(T/2+.27),HT[k]+.95,r,(.84,.95,round((HT[k]+.95)/HT[k],3)))
for i in range(-34,34):
    for j in range(-34,34): put('SM_Ground',12*i+6,12*j+6,0,0 if max(abs(i+.5),abs(j+.5))<23 else R.randrange(4)*90,(1,1,.3))
for i in range(-4,4):
    for j in range(-4,4): put('SM_GrassPatch_%d'%R.randrange(2),12*i+6,12*j+6,0,R.randrange(4)*90)
for i in range(-24,24): put('SM_GrassPatch_%d'%R.randrange(2),12*i+6,C*P+P/2+T/2+6,0,R.randrange(4)*90)
for c in cells:
    x,y=P*(c[0]-C),P*(c[1]-C)
    if c not in yard and R.random()<(.10,.17,.22)[layer(c)]: s=round(R.uniform(1.,1.35),2); put('SM_Boulder_%d'%R.randrange(3),x+R.choice((-1,1))*3.5,y+R.choice((-1,1))*3.5,0,0,(s,s,s))
for x,y in((-31,-29),(-34,24),(29,-33),(33,31),(-22,34)): put('SM_Boulder_%d'%R.randrange(3),x,y,0,0,(1.7,1.7,1.7))
for i,(n,e) in enumerate(zip(('Door_North','Door_South','Door_West','Door_East','Exit_Gate'),doors+[exitE])):
    x,y,a=epos(e); t=math.radians(a); put('SM_DoorFrame',x,y,0,a,(K,K,K)); w=lambda q:[round(x+math.cos(t)*q,3),round(y+math.sin(t)*q,3),0,a]
    for side,s in(('L',-1),('R',1)): M.append(dict(name=n+'_Leaf'+side,kind='door',mesh='SM_DoorLeaf_'+side,steel='SM_DoorSteel_'+side,scale=K,a=w(s*2*K),b=w(s*6.06*K),amb=0))
x,y,a=epos(exitE); put('SM_GiantLintel',x,y,0,a)
for i,(k,e,o,s,amb) in enumerate(mv):
    x,y,a=epos(e); l=elayer(e); d=dict(name='%s_%03d'%(k.title(),i),kind=k,mesh='SM_GiantShift_%d%s'%(l,'AB'[i%2]),steel='',scale=1,amb=amb); up=[x,y,0,a]
    if k=='sink': dn=[x,y,-(HT[l]-.6),a]; p,q=(dn,up) if s else (up,dn)
    elif k=='slide': hx,hy,_=epos(o); h=[hx,hy,0,a]; p,q=(h,up) if s else (up,h); put('SM_ShiftRail',x,y,0,a,(1.25,2,1))
    else:
        f,pv=o; px,py=P*(pv[0]-C)+P/2,P*(pv[1]-C)+P/2; fx,fy,_=epos(f); ya=math.degrees(math.atan2(y-py,x-px)); yb=math.degrees(math.atan2(fy-py,fx-px)); yb=ya+((yb-ya+180)%360-180)
        assert abs(abs(yb-ya)-90)<1e-6; p,q=[x,y,0,round(ya)],[fx,fy,0,round(yb)]; d['pivot']=[px,py]
    d['a'],d['b']=p,q; M.append(d)
json.dump(dict(statics=S,movers=M,maze=dict(N=N,C=C,pitch=P,yard=Y,heights=HT,exit=ex,pathA=pa,pathB=pb,openA=sorted(A),openB=sorted(B),gates=gates,seed=seed)),open(OUT+'/scene_giant.json','w'))
# ---- checks
assert len(bfs(A,(C,C)))==len(bfs(B,(C,C)))==N*N
for O in(A,B):
    shut={(round(t[0],2),round(t[1],2)) for n,v in S.items() if 'GiantWall' in n for t in v}
    for m in M:
        if m['kind']!='door':
            t=m['a' if O is A or m['amb'] else 'b']
            if t[2]==0: shut.add((t[0],t[1]))
    for e in alle:
        if e in doors: continue
        assert (epos(e)[:2] in shut)==(e not in O),(e,O is A)
print('seed',seed,'exit',ex,'way out',len(pa),'cells before the shift,',len(pb),'after; metres',(len(pa)-1)*18,(len(pb)-1)*18)
print(Counter((m['kind'],m['amb']) for m in M),'static walls',len(static),{k:len(v) for k,v in S.items()})
