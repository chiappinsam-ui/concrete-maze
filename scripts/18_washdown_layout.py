"""TRIALS: hangs the overgrowth kit in the maze and lays out the Washdown beyond the Exit Gate. scene_giant.json -> scene_full.json
python 18_washdown_layout.py <folder>"""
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
# ---- the Washdown: a ring 55 m wide between the maze and its rim
IN,OUTR,RIM=283.,338.,345.; gate=('W',180.)
def spot(side,s,r):
    """side of the maze, metres along it, metres out from the middle -> x, y, and the turn that faces a piece's front at the maze"""
    return {'N':(s,r,0),'S':(-s,-r,180),'W':(-r,s,90),'E':(r,-s,270)}[side]
def P(m,side,s,r,t=0,z=0,k=(1,1,1)): x,y,a=spot(side,s,r); put(m,x,y,z,a+t,k); return x,y,a
solid=[]                                                                       # x0,y0,x1,y1 of everything you bump into
def block(side,s,r,hs,hr): x,y,a=spot(side,s,r); w,h=(hs,hr) if a%180==0 else (hr,hs); solid.append((x-w,y-h,x+w,y+h))
for side in 'NSWE':
    for k in range(-19,20):
        if (side,k*18.)==gate: continue
        P('SM_WorksRim_'+'AB'[k%2],side,k*18.,RIM,0,0,(1,1,1. if side in 'NS' else 1.012)); block(side,k*18.,RIM,9.05,6.5)
    for k in range(-17,17):
        s=k*18.+9
        if side=='W' and 144<s<216: continue
        P('SM_WorksPipe',side,s,OUTR-2.2,0,6.2)
        if R.random()<.55: P('SM_Moss_0'+R.choice('AB'),side,s+R.uniform(-3,3),RIM-4.53,0,34-.02)
weirs=[-225.,-153.,-63.,27.,117.,207.]; route=[]
def weir(side,s,outside):
    segs=((288.6,1.) ,(303.0,.93),(315.,.25),(333.5,.6)) if outside else ((300.5,1.),(315.5,1.),(330.5,1.))
    if outside: segs=((290.5,1.),(305.5,1.),(315.75,.4333),(333.5,.6))
    for r,q in segs: x,y,a=spot(side,s,r); put('SM_WorksWeir',x,y,0,a+90,(q,1,1)); block(side,s,r,1.5,7.55*q)
    g=324. if outside else 288.; P('SM_WorksArch',side,s+(5 if R.random()<.5 else -5),g,90); block(side,s,g-5,4,.6) ; block(side,s,g+5,4,.6) ; return g
gaps={}
for side in 'NSWE':
    for i,s in enumerate(weirs): gaps[side,s]=weir(side,s,(i%2==0)^(side in 'SE'))
lamps=[]
def lamp(side,s,r,t):
    x,y,a=P('SM_WorksLampPost',side,s,r,t); q=math.radians(a+t); lamps.append([round(x+1.5*math.sin(q),2),round(y-1.5*math.cos(q),2),6.7])
KINDS=('tanks','shed','header','stack'); bays=list(zip([-279.]+weirs,weirs+[279.]))
for side in 'NSWE':
    for i,(a,b) in enumerate(x for p,q in bays for x in (((p,(p+q)/2),((p+q)/2,q)) if q-p>60 else ((p,q),))):
        m=(a+b)/2; w=b-a; out=R.random()<.5; clear=side=='N' and abs(m-198)<24
        kind=KINDS[(i+'NSWE'.index(side))%4] if not clear else 'shed'
        if side=='W' and a<180<b: kind='open'
        if kind=='tanks':
            for s in((m-8,m+8) if w>30 else (m,)): P('SM_WorksTank',side,s,315.,R.choice((0,90,180))); block(side,s,315,6.7,6.7)
        elif kind=='shed': P('SM_WorksShed',side,m-12,331.,0); block(side,m-12,331,6.8,3.8); P('SM_WorksSuits',side,m+6,315.,R.uniform(-15,15)); P('SM_WorksSuits',side,m+13,315.5,R.uniform(-15,15)); block(side,m+9.5,315.2,7,1.2)
        elif kind=='header': P('SM_WorksHeader',side,m,313.); block(side,m,313,3.8,3.8); P('SM_WorksSuits',side,m+13,316.,R.uniform(60,120)); block(side,m+13,316,1.2,3)
        elif kind=='stack': P('SM_WorksStack',side,m,315.); block(side,m,315,3.4,3.4); P('SM_WorksTank',side,m-15,315.); block(side,m-15,315,6.7,6.7)
        lamp(side,m-w*.3,296.,0 if R.random()<.5 else 180); lamp(side,m+w*.3,331.,0)
        for _ in range(2): s,r=m+R.uniform(-.38,.38)*w,R.choice((285.2,335.)); P('SM_WorksDrums',side,s,r,R.uniform(0,360)); block(side,s,r,1.1,1.1)
        for _ in range(6): P('SM_WorksPool_%d'%R.randrange(3),side,m+R.uniform(-.4,.4)*w,R.uniform(292,330),R.uniform(0,360),round(.05+.0004*len(solid)%.02,4),u(.6,1.7))
        for _ in range(some(5)): P('SM_Kit_Moss_Patch_Large',side,m+R.uniform(-.45,.45)*w,R.uniform(285,336),R.uniform(0,360),.01,u(1.,1.6))
        for _ in range(some(6)): P('SM_Kit_Grass_Tuft',side,m+R.uniform(-.45,.45)*w,R.choice((283.6,337.))+R.uniform(0,.8),R.uniform(0,360),0,u(1.,1.8))
for sx in(-1,1):
    for sy in(-1,1): put('SM_WorksHeader',sx*320,sy*320); solid.append((sx*320-3.8,sy*320-3.8,sx*320+3.8,sy*320+3.8))
# the last gate, in the west rim
gx,gy=-RIM,gate[1]
for o in(-9.4,9.4): put('SM_GiantPillar_0A',gx,gy+o); solid.append((gx-4.3,gy+o-4.3,gx+4.3,gy+o+4.3))
put('SM_DoorFrame',gx,gy,0,90,(K,K,K)); lamp('W',171.,336.,0); lamp('W',189.,336.,0)
if not any(m['name'].startswith('Works_Gate') for m in M):
    for n,s in(('L',-1),('R',1)): M.append(dict(name='Works_Gate_Leaf'+n,kind='door',mesh='SM_DoorLeaf_'+n,steel='SM_DoorSteel_'+n,scale=K,a=[gx,gy+s*2*K,0,90.],b=[gx,gy+s*6.06*K,0,90.],amb=0))
# ---- can you walk it? half-metre-wide player on a 1 m grid, from the maze's gate to the last one
ex=18*(Z['exit'][0]-Z['C']); N=360
def free(x,y): 
    if max(abs(x),abs(y))<IN+.6: return abs(x-ex)<4 and y>270
    if abs(x-gx)<=9 and abs(y-gy)<4.4: return True
    return max(abs(x),abs(y))<OUTR+.4 and not any(a-.6<x<c+.6 and b-.6<y<e+.6 for a,b,c,e in solid)
ok={(x,y) for x in range(-N,N) for y in range(-N,N) if max(abs(x),abs(y))>=270 and free(x,y)}
st=(ex,275); assert st in ok; pr={st:None}; q=deque([st])
while q:
    c=q.popleft()
    for e in((c[0]+1,c[1]),(c[0]-1,c[1]),(c[0],c[1]+1),(c[0],c[1]-1)):
        if e in ok and e not in pr: pr[e]=c; q.append(e)
end=(-350,180); assert end in pr,'no way through the Washdown'
c=end; w=[]
while c: w.append(c); c=pr[c]
w=w[::-1]
def line(a,b): n=int(math.dist(a,b)*2)+1; return all((round(a[0]+(b[0]-a[0])*t/n),round(a[1]+(b[1]-a[1])*t/n)) in ok for t in range(n+1))
way=[w[0]]; i=0
while i<len(w)-1:
    j=min(len(w)-1,i+90)
    while j>i+1 and not line(w[i],w[j]): j-=1
    way.append(w[j]); i=j
sides=len([1 for x,y in pr if max(abs(x),abs(y))>IN+1]); allw=len([1 for x,y in ok if max(abs(x),abs(y))>IN+1])
d['works']=dict(way=way[1:],gate=[gx,gy],lamps=lamps); json.dump(d,open(D+'/scene_full.json','w'))
print('walk from maze gate to last gate: %d m, %d waypoints; reachable ground %.1f%%'%(sum(math.dist(a,b) for a,b in zip(way,way[1:])),len(way),100*sides/allw)); kit={k:len(v) for k,v in S.items() if 'Kit' in k}; print('kit pieces',sum(kit.values()),kit); print('works',{k:len(v) for k,v in S.items() if 'Works' in k},'lamps',len(lamps))
