"""TRIALS: hangs the overgrowth kit in the maze and lays out the Blades and the Tide beyond the Exit Gate. scene_giant.json -> scene_full.json
python 20_outer_layout.py <folder>"""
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
IN,MID,OUTR,RIM=283.,369.,423.,430.; gate=180.; P=18.; W=440; occ=np.zeros((2*W+1,2*W+1),bool); ex0=18*(Z['exit'][0]-Z['C'])
def box(x0,y0,x1,y1,g=None): g=occ if g is None else g; e=.6; g[max(0,math.ceil(x0-e)+W):math.floor(x1+e)+W+1,max(0,math.ceil(y0-e)+W):math.floor(y1+e)+W+1]=True
far=lambda x,y:max(abs(x),abs(y))
def spot(side,s,r): return {'N':(s,r,0),'S':(-s,-r,180),'W':(-r,s,90),'E':(r,-s,270)}[side]
for i in range(-40,40):                                                                    # ground out to there
    for j in range(-40,40):
        if not(-34<=i<34 and -34<=j<34): put('SM_Ground',12*i+6,12*j+6,0,R.randrange(4)*90,(1,1,.3))
for side in 'NSWE':
    for k in range(-24,25):
        x,y,t=spot(side,k*P,RIM)
        if side=='W' and k*P==gate: continue
        h=1. if side=='W' and abs(k*P-gate)<20 else R.choice((1.,.92,.78,.66,.86)); put('SM_WorksRim_'+'AB'[k%2],x,y,0,t,(1,1,round(h+(.012 if side in 'WE' else 0),3)))
# ---- the Blades: two staggered rings of fins, all leaning the same way round, so the open ground curls about the maze
blades=[]
def blade(m,x,y,t,k,L,rad):
    a=math.radians(t); pts=[(x+k*(math.cos(a)*q-math.sin(a)*q*q/(2*rad)),y+k*(math.sin(a)*q+math.cos(a)*q*q/(2*rad))) for q in np.arange(-L/2,L/2+.1,.5)]
    if any(not IN+5<far(*p)<MID-5 for p in pts) or any(abs(p[0]-ex0)<13 and 0<p[1]<IN+26 for p in pts): return
    if any(math.dist(p,q)<9 for b in blades for p in pts[::6] for q in b[::6]): return
    blades.append(pts); put(m,x,y,0,t,(k,k,round(k*R.uniform(.88,1.1),3)))
    for p in pts: box(p[0]-1.3*k,p[1]-1.3*k,p[0]+1.3*k,p[1]+1.3*k)
for ring_,(r,step,off) in enumerate(((308.,56.,0.),(345.,56.,28.))):
    for side in 'NSWE':
        s=-r+18+off
        while s<r-10:
            x,y,t=spot(side,s,r+R.uniform(-4,4)); blade('SM_Blade_A',x,y,t+(38 if ring_==0 else 24)+R.uniform(-8,8),round(R.uniform(.82,1.),2),46.,58.); s+=step+R.uniform(-5,5)
for _ in range(900):
    if len(blades)>108: break
    side=R.choice('NSWE'); r=R.uniform(296,356); x,y,t=spot(side,R.uniform(-r,r),r); blade('SM_Blade_B',x,y,t+R.uniform(20,70),round(R.uniform(.7,1.),2),30.,-40.)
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
    for x,y in b[::9]: put('SM_Kit_Fern',x+R.uniform(-2.4,2.4),y+R.uniform(-2.4,2.4),0,R.uniform(0,360),u(1.4,2.6)); put('SM_Kit_Moss_Patch_Large',x+R.uniform(-2,2),y+R.uniform(-2,2),.01,R.uniform(0,360),u(1.3,2.2))
# ---- the Tide: squares of the same size as the maze's, with runs of columns between them; a third of the runs move
ring3=lambda c:max(abs(c[0]),abs(c[1])); cells={(i,j) for i in range(-23,24) for j in range(-23,24) if ring3((i,j))>=21}
nb=lambda c:[q for q in((c[0]+1,c[1]),(c[0]-1,c[1]),(c[0],c[1]+1),(c[0],c[1]-1)) if q in cells]; ed=lambda a,b:tuple(sorted((a,b))); allE={ed(c,n) for c in cells for n in nb(c)}
def reach(op,s):
    seen={s}; q=[s]
    for c in q:
        for n in nb(c):
            if n not in seen and ed(c,n) in op: seen.add(n); q.append(n)
    return len(seen)==len(cells)
start=min(cells); A=set(); vis={start}; st=[start]
while st:
    o=[n for n in nb(st[-1]) if n not in vis]
    if not o: st.pop(); continue
    n=R.choice(o); A.add(ed(st[-1],n)); vis.add(n); st.append(n)
shut=sorted(allE-A); R.shuffle(shut); A|=set(shut[:int(len(shut)*.38)]); B=set(A); shut=sorted(allE-A); R.shuffle(shut); mv=[]
for e in shut[:44]: B.add(e); mv.append((e,0,0))                                           # stands, then sinks
for e in shut[44:104]: mv.append((e,0,1))                                                  # sinks for a moment by itself, only ever opening a way
n=0
for e in R.sample(sorted(A),len(A)):                                                       # lies flush, then rises
    if n==44: break
    B.discard(e)
    if e in shut or not reach(B,start): B.add(e); continue
    mv.append((e,1,0)); n+=1
assert reach(A,start) and reach(B,start)
moving={e for e,_,_ in mv}; occA,occB=occ.copy(),occ.copy()
def run(e): (a,b)=e; return (a[0]+b[0])*9.,(a[1]+b[1])*9.,(90 if a[1]==b[1] else 0)
def fill(x,y,t,*gs):
    for g in gs: box(*((x-3.2,y-8.5,x+3.2,y+8.5) if t==90 else (x-8.5,y-3.2,x+8.5,y+3.2)),g)
for e in shut[104:]: x,y,t=run(e); put('SM_Tide_'+R.choice('ABC'),x,y,0,t+R.choice((0,180))); fill(x,y,t,occA,occB)
DEEP=-26.
for i,(e,rise,amb) in enumerate(mv):
    x,y,t=run(e); up,dn=[x,y,0,t],[x,y,DEEP,t]; M.append(dict(name='Tide_%03d'%i,kind='sink',mesh='SM_Tide_'+'ABC'[i%3],steel='',scale=1,amb=amb,a=dn if rise else up,b=up if rise else dn))
    if not rise: fill(x,y,t,occA)
    if rise or amb: fill(x,y,t,occB)
for side in 'NSWE':                                                                        # its near edge, with ways in
    ways={-14,-5,4,13} if side in 'NE' else {-17,-8,1,10,17}
    for k in range(-20,21):
        if k in ways: continue
        x,y,t=spot(side,k*P,MID); put('SM_Tide_'+R.choice('ABC'),x,y,0,t); fill(x,y,t%180,occA,occB)
    for _ in range(150): r=R.uniform(372,421); x,y,_t=spot(side,R.uniform(-r,r),r); put('SM_Rubble_%d'%R.randrange(4),x,y,0,R.uniform(0,360),(1.,1.,1.3))
gx,gy=-RIM,gate
for o in(-9.4,9.4): put('SM_GiantPillar_0A',gx,gy+o)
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
d['works']=dict(wayA=wa[1:],wayB=wb[1:],gate=[gx,gy],lamps=[]); json.dump(d,open(D+'/scene_full.json','w'))
print('maze gate to last gate: %d m before a shift, %d m after; ground you can reach %.1f%% / %.1f%%'%(ln(wa),ln(wb),fa,fb)); print('blades',len(blades),'column runs still',len(shut)-104,'moving',len(mv),'all movers',len(M)); print({k:len(v) for k,v in S.items() if 'Kit' not in k})
