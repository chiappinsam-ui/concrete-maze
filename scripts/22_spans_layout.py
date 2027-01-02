"""TRIALS: hangs the overgrowth kit in the maze and lays out the Spans and the Shutters beyond the Exit Gate. scene_giant.json -> scene_full.json
python 22_spans_layout.py <folder>"""
import json,math,random,sys
from collections import deque
D=sys.argv[1]; d=json.load(open(D+'/scene_giant.json')); S,M,Z=d['statics'],d['movers'],d['maze']; HT=Z['heights']; R=random.Random(4242); K=1.25
DENSITY=1.0          # overgrowth kit, 1 is full; turn down if the game runs slowly
def put(m,x,y,z=0,r=0,s=(1,1,1)): S.setdefault(m,[]).append([round(x,3),round(y,3),round(z,3),round(r,2)%360,*s])
def u(a,b): s=round(R.uniform(a,b),2); return (s,s,s)
def some(n): n*=DENSITY; return int(n)+(R.random()<n%1)
# ---- kit on every still wall and pillar face the sculpted growth hangs on, and on the ground in front
faces=[(t[0],t[1],t[3],5.*t[4],HT[int(m[-2])]) for m,l in list(S.items()) if m.startswith('SM_Moss_') for t in l]
hut=lambda x,y:abs(x-18)<6.5 and abs(y-18)<7.5
for x,y,r,half,h in faces:
    a=math.radians(r); ax,ay=math.cos(a),math.sin(a); ox,oy=math.sin(a),-math.cos(a); at=lambda s,o:(x+ax*s+ox*o,y+ay*s+oy*o); side=lambda m:R.uniform(-half+m,half-m)
    outer=max(abs(x),abs(y))>280
    for _ in range(some(.7 if outer else 1.6)): q=u(1.,1.5); put('SM_Kit_Ivy_Wall_Dense_2x2m5',*at(side(1.5),-.02),0,r,q)
    for _ in range(some(.6 if outer else 1.3)): q=u(1.,1.6); put('SM_Kit_Ivy_Wall_Sparse_1x2m',*at(side(1.),-.02),R.choice((0,0,2.2)),r,q)
    for _ in range(some(1.2 if outer else 2.6)): q=u(1.,1.4); put('SM_Kit_Moss_WallBase_1m6',*at(side(1.1),0),0,r,q)
    for _ in range(some(1.1)): put('SM_Kit_Moss_Hanging_1m2',*at(side(1.),.02),R.choice((6.,12.)),r,u(1.1,1.7))
    for _ in range(some(1.3)): put('SM_Kit_Vine_Hanging_'+R.choice(('Long','Long','Short')),*at(side(.4),.10),R.choice((6.,6.,12.)),r,u(1.2,2.2))
    if outer: continue
    for m,n,lo,hi,s0,s1 in(('Moss_Patch_Large',.7,.7,2.6,.9,1.5),('Moss_Patch_Long',.6,.5,1.6,.9,1.4),('Moss_Patch_Medium',.6,.5,3.8,.8,1.4),('Moss_Clump',.8,.3,2.4,.9,1.6),('Fern',.65,.45,1.3,.9,1.7),('Grass_Tuft',1.2,.3,2.2,.9,1.6),('Leaves_Scatter_Large',.6,.5,4.6,.9,1.4),('Leaves_Scatter_Small',.7,.4,4.6,.9,1.4),('Leaves_Pile',.35,.5,1.,.9,1.5)):
        for _ in range(some(n)):
            px,py=at(side(.5),R.uniform(lo,hi))
            if hut(px,py): continue
            put('SM_Kit_'+m,px,py,.01,r+R.uniform(-20,20) if m=='Moss_Patch_Long' else R.uniform(0,360),u(s0,s1))
# ---- beyond the maze.  283-369 m out: the Blades, open ground.  369-423 m: the Tide.  Then the rim.
import numpy as np
IN,MID,OUTR,RIM=283.,369.,424.,430.; gate=180.; P=18.; W=440; occ=np.zeros((2*W+1,2*W+1),bool); ex0=18*(Z['exit'][0]-Z['C'])
def box(x0,y0,x1,y1,g=None): g=occ if g is None else g; e=.6; g[max(0,math.ceil(x0-e)+W):math.floor(x1+e)+W+1,max(0,math.ceil(y0-e)+W):math.floor(y1+e)+W+1]=True
far=lambda x,y:max(abs(x),abs(y))
def spot(side,s,r): return {'N':(s,r,0),'S':(-s,-r,180),'W':(-r,s,90),'E':(r,-s,270)}[side]
for i in range(-40,40):                                                                    # ground out to there
    for j in range(-40,40):
        if not(-34<=i<34 and -34<=j<34): put('SM_Ground',12*i+6,12*j+6,0,R.randrange(4)*90,(1,1,.3))
def dress(x,y,t,h,half,n=1.):                                                            # growth on one face, t turns its front outward
    a=math.radians(t); ax,ay=math.cos(a),math.sin(a)
    for m,c,lo,hi in(('Ivy_Wall_Dense_2x2m5',1.1,1.1,1.8),('Moss_WallBase_1m6',2.,1.1,1.6),('Ivy_Wall_Sparse_1x2m',.8,1.1,1.8)):
        for _ in range(some(c*n)): q=R.uniform(-half+1,half-1); put('SM_Kit_'+m,x+ax*q,y+ay*q,0,t,u(lo,hi))
# the outside boundary is the maze's own tallest wall
for side in 'NSWE':
    for k in range(-24,25):
        x,y,t=spot(side,k*P,RIM); last=side=='W' and k*P==gate; px,py,_t=spot(side,k*P+9,RIM); put('SM_GiantPillar_2'+R.choice('AB'),px,py,0,R.randrange(4)*90)
        if last: put('SM_GiantLintel',x,y,0,t); continue
        put('SM_GiantWall_2'+R.choice('ABR'),x,y,0,t); fx,fy,_t=spot(side,k*P,RIM-4.02)
        if R.random()<.85: put('SM_Moss_2'+R.choice('AB'),fx,fy,45.98,t)
        dress(fx,fy,t,46,5.)
# ---- the Spans: a honeycomb maze, four times as roomy as the square one, of walls that are taller and far thinner
SD=20.; hexc=lambda a,b:(SD*1.5*a,SD*math.sqrt(3)*(b+(a%2)/2)); inring=lambda p:IN+4<far(*p)<MID-3
hc={(a,b):hexc(a,b) for a in range(-14,15) for b in range(-13,14)}; hc={k:p for k,p in hc.items() if IN<far(*p)<MID}
DIR=lambda a:[(1,0 if a%2==0 else 1),(1,-1 if a%2==0 else 0),(0,1)]
he=[(k,(k[0]+q[0],k[1]+q[1])) for k in hc for q in DIR(k[0]) if (k[0]+q[0],k[1]+q[1]) in hc]
hn={k:[] for k in hc}
for a_,b_ in he: hn[a_].append(b_); hn[b_].append(a_)
openE=set(); left=set(hc)
while left:
    s0=min(left); left.discard(s0); st=[s0]
    while st:
        o=[n for n in hn[st[-1]] if n in left]
        if not o: st.pop(); continue
        n=R.choice(o); openE.add(tuple(sorted((st[-1],n)))); left.discard(n); st.append(n)
allh={}                                                                                    # every honeycomb side that fits in the ring
for a in range(-14,15):
    for b in range(-13,14):
        for q in DIR(a): allh[tuple(sorted(((a,b),(a+q[0],b+q[1]))))]=1
blades=[]
for a_,b_ in sorted(allh):
    p,q=hexc(*a_),hexc(*b_); mx,my=(p[0]+q[0])/2,(p[1]+q[1])/2; t=math.degrees(math.atan2(q[1]-p[1],q[0]-p[0]))+90; c=(math.cos(math.radians(t)),math.sin(math.radians(t))); e1,e2=(mx-c[0]*10,my-c[1]*10),(mx+c[0]*10,my+c[1]*10)
    if not(inring(e1) and inring(e2)) or (a_,b_) in openE or R.random()<.20 or any(abs(v[0]-ex0)<9 and 0<v[1]<IN+14 for v in(e1,e2,(mx,my))): continue
    pts=[(mx+c[0]*v,my+c[1]*v) for v in np.arange(-10,10.1,.5)]; blades.append(pts); h=round(R.uniform(.82,1.08),3); m=R.choice('AABBC'); put('SM_Span_'+m,mx,my,0,t+R.choice((0,180)),(1,1,h))
    for v in pts: box(v[0]-.9,v[1]-.9,v[0]+.9,v[1]+.9)
    for f in(0,180):
        w=math.radians(t+f); ox,oy=math.sin(w),-math.cos(w); fx,fy=mx+ox*.86,my+oy*.86; dress(fx,fy,t+f,58*h,10,1.5)
        for g in(-5,5):
            if m!='C' and R.random()<.5: k_=round(1.1*h,3); put('SM_Moss_2'+R.choice('AB'),fx+math.cos(w)*g,fy+math.sin(w)*g,round(52.6*h,2),t+f,(1,1,k_))
have={(t[0],t[1]) for m,l in S.items() if 'GrassPatch' in m for t in l if far(t[0],t[1])>280}
for i in range(-31,31):
    for j in range(-31,31):
        x,y=12*i+6,12*j+6
        if 288<far(x,y)<366 and math.sin(x*.05+1)+math.sin(y*.043)+math.sin((x+y)*.021)+R.uniform(-.6,.6)>.25 and not any(abs(x-p)<7 and abs(y-q)<7 for p,q in have): put('SM_GrassPatch_%d'%R.randrange(2),x,y,0,R.randrange(4)*90)
for side in 'NSWE':
    for n,c in(('Kit_Fern',240),('Kit_Grass_Tuft',420),('Kit_Moss_Patch_Large',220),('Kit_Moss_Clump',160),('Kit_Leaves_Scatter_Large',110),('Kit_Leaves_Pile',50)):
        for _ in range(some(c)): r=R.uniform(285,368); x,y,_t=spot(side,R.uniform(-r,r),r); put('SM_'+n,x,y,.01,R.uniform(0,360),u(1.2,2.3))
    for _ in range(26):
        r=R.uniform(288,364); x,y,_t=spot(side,R.uniform(-r,r),r); z=round(R.uniform(.9,2.),2)
        if occ[round(x)+W,round(y)+W] or (abs(x-ex0)<12 and 0<y<310): continue
        put('SM_Boulder_%d'%R.randrange(3),x,y,0,R.uniform(0,360),(z,z,z)); box(x-1.2*z,y-1.2*z,x+1.2*z,y+1.2*z)
for b in blades:                                                                          # growth gathers along the feet of the fins
    for x,y in b[::14]: put('SM_Kit_Fern',x+R.uniform(-2.4,2.4),y+R.uniform(-2.4,2.4),0,R.uniform(0,360),u(1.4,2.6)); put('SM_Kit_Moss_Patch_Large',x+R.uniform(-2,2),y+R.uniform(-2,2),.01,R.uniform(0,360),u(1.3,2.2))
# ---- the Shutters: squares the size of the maze's with slate plates between, and more than half of the plates move
ring3=lambda c:max(abs(c[0]),abs(c[1])); cells={(i,j) for i in range(-23,24) for j in range(-23,24) if ring3((i,j))>=21}
nb=lambda c:[q for q in((c[0]+1,c[1]),(c[0]-1,c[1]),(c[0],c[1]+1),(c[0],c[1]-1)) if q in cells]; ed=lambda a,b:tuple(sorted((a,b))); allE={ed(c,n) for c in cells for n in nb(c)}
def reach(op,s):
    seen={s}; q=[s]
    for c in q:
        for n in nb(c):
            if n not in seen and ed(c,n) in op: seen.add(n); q.append(n)
    return len(seen)==len(cells)
def corners(e):                                                                            # each end of a plate, and the plates square to it there
    (a,b)=e; o=[]
    for s in(0,1):
        if a[1]==b[1]: c=(a[0],a[1]-1+s); q=[((c[0],c[1]),(c[0]+0,c[1]+1)),((c[0]+1,c[1]),(c[0]+1,c[1]+1))]
        else: c=(a[0]-1+s,a[1]); q=[((c[0],c[1]),(c[0]+1,c[1])),((c[0],c[1]+1),(c[0]+1,c[1]+1))]
        o.append((((c[0]+.5)*P,(c[1]+.5)*P),[x for x in q if x in allE]))
    return o
start=min(cells); A=set(); vis={start}; st=[start]
while st:
    o=[n for n in nb(st[-1]) if n not in vis]
    if not o: st.pop(); continue
    n=R.choice(o); A.add(ed(st[-1],n)); vis.add(n); st.append(n)
shut=sorted(allE-A); R.shuffle(shut); A|=set(shut[:int(len(shut)*.34)]); B=set(A); used=set(); mv=[]; pool=sorted(allE)
def tries(n,f):
    for _ in range(9000):
        if not n: return
        e=R.choice(pool)
        if e not in used and f(e): n-=1
def swing(e):
    if e in A: return False
    pv,sq=R.choice(corners(e)); sq=[f for f in sq if f in A and f not in used]
    if not sq: return False
    f=R.choice(sq); B.add(e); B.discard(f)
    if not reach(B,start): B.discard(e); B.add(f); return False
    used.update((e,f)); mv.append(('swing',e,(f,pv),0,0)); return True
def rise(e):
    if e not in A: return False
    B.discard(e)
    if not reach(B,start): B.add(e); return False
    used.add(e); mv.append(('sink',e,None,1,0)); return True
def fall(amb):
    def g(e):
        if e in A: return False
        if not amb: B.add(e)
        used.add(e); mv.append(('sink',e,None,0,amb)); return True
    return g
def slide(amb):
    def g(e):
        if e in A: return False
        (a,b)=e; s=R.choice((-1,1)); v=(0,s) if a[1]==b[1] else (s,0); h=((a[0]+v[0],a[1]+v[1]),(b[0]+v[0],b[1]+v[1]))
        if h not in allE or h in A or h in B or h in used: return False
        if not amb: B.add(e)
        used.update((e,h)); mv.append(('slide',e,h,0,amb)); return True
    return g
tries(60,swing); tries(18,rise); tries(14,fall(0)); tries(16,slide(0)); tries(22,slide(1)); tries(18,fall(1))
assert reach(A,start) and reach(B,start)
own={q for k,e,o,r_,a in mv for q in((e,o[0]) if k=='swing' else (e,))}; occA,occB=occ.copy(),occ.copy()
def run(e): (a,b)=e; return (a[0]+b[0])*9.,(a[1]+b[1])*9.,(90 if a[1]==b[1] else 0)
def fill(x,y,t,*gs):
    for g in gs: box(*((x-1.,y-8.7,x+1.,y+8.7) if t==90 else (x-8.7,y-1.,x+8.7,y+1.)),g)
still=[e for e in sorted(allE-A-B) if e not in own]
for e in still: x,y,t=run(e); put('SM_Shutter_'+R.choice('AB'),x,y,0,t+R.choice((0,180))); fill(x,y,t,occA,occB)
for i,(k,e,o,r_,amb) in enumerate(mv):
    x,y,t=run(e); up,dn=[x,y,0,t],[x,y,-26.,t]; q=dict(name='Shutter_%s_%03d'%(k,i),kind=k,mesh='SM_Shutter_'+'AB'[i%2],steel='',scale=1,amb=amb)
    if k=='sink': q['a'],q['b']=(dn,up) if r_ else (up,dn)
    elif k=='slide': hx,hy,_t=run(o); q['a'],q['b']=up,[hx,hy,0,t]
    else:
        f,pv=o; fx,fy,_t=run(f); ya=math.degrees(math.atan2(y-pv[1],x-pv[0])); yb=math.degrees(math.atan2(fy-pv[1],fx-pv[0])); yb=ya+((yb-ya+180)%360-180); assert abs(abs(yb-ya)-90)<1e-6 and abs(math.hypot(x-pv[0],y-pv[1])-9)<1e-6
        q.update(a=[x,y,0,round(ya)],b=[fx,fy,0,round(yb)],pivot=list(pv)); fill(fx,fy,_t,occB)
    M.append(q)
    if not r_: fill(x,y,t,occA)
    if r_ or amb: fill(x,y,t,occB)
for side in 'NSWE':                                                                        # its near edge, with ways in
    ways={-14,-5,4,13} if side in 'NE' else {-17,-8,1,10,17}
    for k in range(-20,21):
        if k in ways: continue
        x,y,t=spot(side,k*P,MID); put('SM_Shutter_'+R.choice('AB'),x,y,0,t); fill(x,y,t%180,occA,occB)
    for _ in range(150): r=R.uniform(372,421); x,y,_t=spot(side,R.uniform(-r,r),r); put('SM_Rubble_%d'%R.randrange(4),x,y,0,R.uniform(0,360),(1.,1.,1.3))
gx,gy=-RIM,gate
put('SM_DoorFrame',gx,gy,0,90,(K,K,K))
for n,s in(('L',-1),('R',1)): M.append(dict(name='Last_Gate_Leaf'+n,kind='door',mesh='SM_DoorLeaf_'+n,steel='SM_DoorSteel_'+n,scale=K,a=[gx,gy+s*2*K,0,90.],b=[gx,gy+s*6.06*K,0,90.],amb=0))
# ---- can you walk it, before a shift and after?
X,Y=np.meshgrid(np.arange(-W,W+1),np.arange(-W,W+1),indexing='ij'); F=np.maximum(abs(X),abs(Y)); zone=((F>=IN+1)&(F<=OUTR-.5))|((abs(X-ex0)<4)&(Y>=275)&(Y<=IN+1))|((X<=-OUTR+1)&(X>=-436)&(abs(Y-gate)<4))
def walk(o):
    ok=zone&~o; s=(int(ex0)+W,275+W); t=(-435+W,int(gate)+W); pr=np.full((2*W+1,2*W+1),-1,np.int64); assert ok[s] and ok[t]; pr[s]=s[0]*10000+s[1]; q=deque([s])
    while q:
        c=q.popleft()
        for a,b in((1,0),(-1,0),(0,1),(0,-1)):
            n=(c[0]+a,c[1]+b)
            if 0<=n[0]<=2*W and 0<=n[1]<=2*W and ok[n] and pr[n]<0: pr[n]=c[0]*10000+c[1]; q.append(n)
    assert pr[t]>=0,'no way through'
    w=[t]
    while w[-1]!=s: w.append(tuple(int(v) for v in divmod(pr[w[-1]],10000)))
    w=w[::-1]; line=lambda a,b:all(ok[round(a[0]+(b[0]-a[0])*f),round(a[1]+(b[1]-a[1])*f)] for f in np.linspace(0,1,int(math.dist(a,b)*2)+2)); way=[w[0]]; i=0
    while i<len(w)-1:
        j=min(len(w)-1,i+90)
        while j>i+1 and not line(w[i],w[j]): j-=1
        way.append(w[j]); i=j
    return [(a-W,b-W) for a,b in way],100*(pr>=0).sum()/ok.sum()
wa,fa=walk(occA); wb,fb=walk(occB); ln=lambda w:sum(math.dist(a,b) for a,b in zip(w,w[1:]))
# ---- the floor: one solid sheet of concrete everywhere but the starting yard. No paving, no grass, nothing growing out of it
GONE=('SM_GrassStrip','SM_GrassPatch','SM_Kit_Grass','SM_Kit_Fern','SM_Kit_Moss_Patch','SM_Kit_Moss_Clump','SM_Kit_Leaves')
for m in list(S):
    if m=='SM_Ground': S[m]=[t for t in S[m] if far(t[0],t[1])<48]
    elif m.startswith(GONE): S[m]=[t for t in S[m] if far(t[0],t[1])<(48 if 'Patch_' in m and 'Kit' not in m else 41.5)]
    if not S[m]: del S[m]
S['SM_Floor']=[[90.*i,90.*j,.03,0,1,1,1] for i in range(-5,6) for j in range(-5,6) if i or j]
d['works']=dict(wayA=wa[1:],wayB=wb[1:],gate=[gx,gy],lamps=[]); json.dump(d,open(D+'/scene_full.json','w'))
print('maze gate to last gate: %d m before a shift, %d m after; ground you can reach %.1f%% / %.1f%%'%(ln(wa),ln(wb),fa,fb)); print('span walls',len(blades),'plates still',len(still),'moving',len(mv),'all movers',len(M)); print({k:len(v) for k,v in S.items() if 'Kit' not in k})
