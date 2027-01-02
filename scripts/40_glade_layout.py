"""The big maze: a square maze twice as wide as the first, curved walls round it out to a circle, then rows of turning steel plates.
python 30_big_layout.py <scene_big.json> <out.json> [seed]   metres, y up; the yard is copied from the old maze."""
import json,math,random,sys
from collections import deque,Counter
OLD=json.load(open(sys.argv[1])); R=random.Random(int(sys.argv[3]) if len(sys.argv)>3 else 7); pi=math.pi; TAU=2*pi
N,C,P=123,61,12.0; H=N*P/2; YC=21; YH=(2*YC+1)*P/2; YS=21; YK=2*YH/YS/12.; BS=1.5; LANE=18.0; RAD=[768+LANE*k for k in range(27)]; NN=[336 if r<1010 else 432 for r in RAD]; PL0,PLD,ROWS,SECT=1258.,16.,8,84; RIM=1392.; RN=484   # YC: the starting field is 43 squares across
S={}; M=[]; nodes=[]; links=set()
def put(m,x,y,z=0,r=0,s=(1,1,1)): S.setdefault(m,[]).append([round(x,3),round(y,3),round(z,3),round(r%360,3),*[round(q,4) for q in s]])
WALLS=['SM_Wall_%02d'%i for i in range(6)]; PILL=['SM_Pillar_%02d'%i for i in range(4)]
BARE=True
def dress(x,y,a,s,hl,sides=(-1,1),ivy=.34):
    """grass, rubble and ivy along a wall standing at x,y and running along a"""
    n=(-math.sin(a),math.cos(a))
    for q in sides:
        bx,by=x+n[0]*2.07*s*q,y+n[1]*2.07*s*q; yaw=math.degrees(a)+(180 if q>0 else 0); e=hl/4.07
        if BARE: pass
        elif R.random()<.72: put('SM_GrassStrip_%d'%R.randrange(4),bx,by,0,yaw,(e,1.15 if s>1 else 1,1.1 if s>1 else 1))
        if not BARE and R.random()<.58: put('SM_Rubble_%d'%R.randrange(4),bx,by,0,yaw,(e,s**.5,s**.5))
        if R.random()<ivy: put('SM_Ivy_%d'%R.choice((0,1,2,2,3)),x+n[0]*2.0*s*q,y+n[1]*2.0*s*q,23.98*s,yaw,(min(e,1.5),s,s))
# ================= 1. the square
E={}                                                     # edge -> (x,y,angle)
for i in range(N):
    for j in range(N):
        if i<N-1: E[((i,j),(i+1,j))]=((i-C)*P+6,(j-C)*P,pi/2)
        if j<N-1: E[((i,j),(i,j+1))]=((i-C)*P,(j-C)*P+6,0.)
yard={(i,j) for i in range(C-YC,C+YC+1) for j in range(C-YC,C+YC+1)}; key=lambda a,b:(a,b) if a<b else (b,a)
nb=lambda c:[(c[0]+a,c[1]+b) for a,b in((1,0),(-1,0),(0,1),(0,-1)) if 0<=c[0]+a<N and 0<=c[1]+b<N]
opn=set(); G0,G1=YC,YC+1; door={key((C,C+G0),(C,C+G1)),key((C,C-G0),(C,C-G1)),key((C+G0,C),(C+G1,C)),key((C-G0,C),(C-G1,C))}
fixed={e for e in E if (e[0] in yard)!=(e[1] in yard)}; inner={e for e in E if e[0] in yard and e[1] in yard}; free=[e for e in E if e not in fixed and e not in inner]
seen=set(yard); stack=[]
for c in((C,C+G1),(C,C-G1),(C+G1,C),(C-G1,C)): seen.add(c); stack.append((c,None))
while stack:
    k=len(stack)-1 if R.random()<.90 else R.randrange(len(stack)); c,d=stack[k]; ch=[q for q in nb(c) if q not in seen]
    if not ch: stack.pop(k); continue
    st=(c[0]+d[0],c[1]+d[1]) if d else None; q=st if st in ch and R.random()<.55 else R.choice(ch); seen.add(q); opn.add(key(c,q)); stack.append((q,(q[0]-c[0],q[1]-c[1])))
deg=Counter(c for e in opn for c in e)
for c in [(i,j) for i in range(N) for j in range(N)]:
    if c in yard or deg[c]!=1 or R.random()>.55: continue
    q=[key(c,n) for n in nb(c) if key(c,n) in E and key(c,n) not in opn and n not in yard]
    if q: e=R.choice(q); opn.add(e); deg[e[0]]+=1; deg[e[1]]+=1
for e in free:
    if e not in opn and R.random()<.025: opn.add(e)
for t in(-1,0):                                                                       # the gates are wide: three squares open to each other behind each
    for q in(-G1,G1): opn.add(key((C+t,C+q),(C+t+1,C+q))); opn.add(key((C+q,C+t),(C+q,C+t+1)))
gates=[]
for side in range(4):
    for g in sorted(R.sample(range(5,N-5),5)): gates.append((side,g))
def gatepos(s,g): q=(g-C)*P; return ((q,H),(H,q),(q,-H),(-H,q))[s]
def conn(op,doors=True):
    adj={}
    for a,b in list(op)+list(inner)+(list(door) if doors else []): adj.setdefault(a,[]).append(b); adj.setdefault(b,[]).append(a)
    d={(C,C):0}; Q=deque([(C,C)])
    while Q:
        c=Q.popleft()
        for n in adj.get(c,()):
            if n not in d: d[n]=d[c]+1; Q.append(n)
    return d
assert len(conn(opn))==N*N
used=set(); hollow={}; hp={}; pivots=set(); state_b=set(opn); amb=[]; taken=set()
nodeof=lambda x,y:(round(x,1),round(y,1))
def ends(e): x,y,a=E[e]; return [nodeof(x+math.cos(a)*6*q,y+math.sin(a)*6*q) for q in(-1,1)]
pos2e={(round(v[0],1),round(v[1],1)):k for k,v in E.items()}
nearyard=lambda e:any(max(abs(x),abs(y))<YH+.5 for x,y in ends(e)) or min(math.dist(E[e][:2],q) for q in((0,YH),(0,-YH),(YH,0),(-YH,0)))<27
ok=lambda e:e in E and e not in fixed and e not in inner and e not in used and not nearyard(e)
def mover(kind,mesh,a,b,**k): M.append(dict(name='%s_%03d'%(kind.title(),len(M)),kind=kind,mesh=mesh,steel=k.pop('steel',''),a=[round(q,3) for q in a],b=[round(q,3) for q in b],**k))
SW=lambda:'SM_ShiftWall_%02d'%R.randrange(2)
FL=6-2.32+4.075*.985+.03                                # slid away: its end level with the lips of the slot
def slide(e,am,startopen):
    """a wall that runs into the hollow wall next to it"""
    x,y,a=E[e]; q=R.choice((-1,1)); dx,dy=math.cos(a)*q,math.sin(a)*q; n=pos2e.get((round(x+dx*12,1),round(y+dy*12,1))); nd=nodeof(x+dx*6,y+dy*6)
    if n is None or not ok(n) or n in opn or n in state_b or nd in hp or nd in pivots: return False
    used.update((e,n)); hollow[n]=(a,q); hp[nd]=a; shut=(x,y,0,math.degrees(a)); away=(x+dx*FL,y+dy*FL,0,math.degrees(a)); mover('slide',SW(),away if startopen else shut,shut if startopen else away,amb=am,sx=.985); put('SM_ShiftRail',x,y,0,math.degrees(a)); return True
def sink(e,am,startopen):
    x,y,a=E[e]; used.add(e); up=(x,y,0,math.degrees(a)); dn=(x,y,-23.13,math.degrees(a)); mover('sink',SW(),dn if startopen else up,up if startopen else dn,amb=am); put('SM_SinkCurb',x,y,0,math.degrees(a)); put('SM_SinkGuide',x,y,0,math.degrees(a)); return True
def swing(e1,e2,am):
    """one wall, two gaps: turns a quarter circle about the post they share"""
    s=set(ends(e1))&set(ends(e2)); 
    if len(s)!=1: return False
    p=s.pop()
    if p in hp or p in pivots: return False
    A=math.atan2(E[e1][1]-p[1],E[e1][0]-p[0]); B=math.atan2(E[e2][1]-p[1],E[e2][0]-p[0]); d=(B-A+pi)%TAU-pi
    if abs(abs(d)-pi/2)>.05: return False
    pivots.add(p); used.update((e1,e2)); rc=5.85; da,db=math.degrees(A),math.degrees(A+d)
    mover('swing',SW(),(p[0]+rc*math.cos(A),p[1]+rc*math.sin(A),0,da),(p[0]+rc*math.cos(B),p[1]+rc*math.sin(B),0,db),amb=am,pivot=list(p),reach=rc,sx=.955,steel='SM_SwingStrap'); put('SM_SwingRail',p[0],p[1],0,math.degrees(min(A,A+d)))
    for t,o in((A,-1 if d>0 else 1),(B,1 if d>0 else -1)): put('SM_Jamb_%s'%('L' if o>0 else 'R'),p[0]+9.79*math.cos(t),p[1]+9.79*math.sin(t),0,math.degrees(t))
    return True
F=free[:]; R.shuffle(F); want=dict(sink=70,slide=34,swing=150); got=Counter()
# the shift: some gaps close, others open, and everywhere stays reachable both before and after
closed=[e for e in F if e not in opn]
for e in closed:
    if got['openers']>=170 or not ok(e): continue
    if (sink if R.random()<.62 else slide)(e,0,False): state_b.add(e); got['openers']+=1
for e in [q for q in F if q in opn]:
    if got['swing']>=want['swing'] or not ok(e): continue
    for p in ends(e):
        c=[pos2e.get((round(p[0]+dx,1),round(p[1]+dy,1))) for dx,dy in((6,0),(-6,0),(0,6),(0,-6))]; c=[q for q in c if q and ok(q) and q not in opn and q!=e]
        R.shuffle(c); hit=False
        for q in c:
            t=(state_b-{e})|{q}
            if len(conn(t))==N*N and swing(q,e,0): state_b=t; got['swing']+=1; hit=True; break
        if hit: break
for e in [q for q in F if q in opn]:
    if got['closers']>=110 or not ok(e): continue
    t=state_b-{e}
    if len(conn(t))==N*N and (sink if R.random()<.6 else slide)(e,0,True): state_b=t; got['closers']+=1
for e in closed:                                                                       # shortcuts that come and go
    if got['amb']>=330: break
    if ok(e) and (sink if R.random()<.5 else slide)(e,1,False): got['amb']+=1
assert len(conn(opn))==N*N==len(conn(state_b))
for e in free:
    x,y,a=E[e]
    if e in opn or (e in used and e not in hollow): continue
    if e in hollow: d,q=hollow[e]; put('SM_PocketWall_%d'%R.randrange(2),x,y,0,math.degrees(d)+(0 if q>0 else 180))
    else: put(R.choice(WALLS),x,y,0,math.degrees(a)+180*R.randrange(2))
    dress(x,y,a,1,4.07)
def border(s,g): x,y=gatepos(s,g); return x,y,(0. if s%2==0 else pi/2)
for s in range(4):
    for g in range(N):
        x,y,a=border(s,g)
        if (s,g) not in gates: put(R.choice(WALLS),x,y,0,math.degrees(a)+180*R.randrange(2)); dress(x,y,a,1,4.07)
for i in range(N+1):
    for j in range(N+1):
        x,y=(i-C)*P-6,(j-C)*P-6
        if max(abs(x),abs(y))<YH+.5: continue
        k=nodeof(x,y)
        if k in hp: put('SM_PocketPillar',x,y,0,math.degrees(hp[k]))
        elif k in pivots: put('SM_HingePost',x,y,0,90*R.randrange(4))
        else: put(R.choice(PILL),x,y,0,90*R.randrange(4))
# the wall round the field: twice the height of the maze, with a pair of big doors in the middle of each side
W0=2*YH/YS; doors=[]; DO=5.76
for s_,nm in enumerate(('North','East','South','West')):
    a=(0.,pi/2,0.,pi/2)[s_]; n=((0,1),(1,0),(0,-1),(-1,0))[s_]; u=(math.cos(a),math.sin(a)); deg_=math.degrees(a)
    for i in range(YS):
        t=(i-YS//2)*W0; x,y=n[0]*YH+u[0]*t,n[1]*YH+u[1]*t
        if i==YS//2:
            put('SM_DoorFrame',x,y,0,deg_,(YK,YK*1.25,YK))
            for L_,q in(('L',-1),('R',1)): doors.append(dict(name='Door_%s_Leaf%s'%(nm,L_),kind='door',mesh='SM_DoorLeaf_'+L_,steel=('SM_DoorSteelT_' if nm=='South' else 'SM_DoorSteelB_')+L_,bolts='SM_DoorBolts_'+L_,sy=1.2,a=[round(x+u[0]*2*YK*q,3),round(y+u[1]*2*YK*q,3),0,deg_],b=[round(x+u[0]*DO*YK*q,3),round(y+u[1]*DO*YK*q,3),0,deg_],amb=0,scale=YK,sx=1))
        else: put(R.choice(WALLS),x,y,0,deg_+180*R.randrange(2),(YK,YK,YK)); dress(x,y,a,YK,4.07*YK,ivy=.72)
        if i<YS-1 or s_ in(0,2): pass
    for i in range(YS+1):
        t=(i-YS/2)*W0; x,y=n[0]*YH+u[0]*t,n[1]*YH+u[1]*t
        if i in(0,YS) and s_ in(1,3): continue
        if i in(YS//2,YS//2+1): put('SM_PocketDoor',x,y,0,deg_+(180 if i>YS//2 else 0),(YK,YK,YK))
        else: put(R.choice(PILL),x,y,0,90*R.randrange(4),(YK,YK,YK))
cid=lambda c:c[0]+c[1]*N
for j in range(N):
    for i in range(N): nodes.append(((i-C)*P,(j-C)*P))
for a,b in E: links.add((cid(a),cid(b)))
# ================= 2. curved walls between the square and the circle
LN=len(RAD)-1; pol=lambda r,a:(r*math.cos(a),r*math.sin(a)); out=lambda x,y,m:max(abs(x),abs(y))>H+m
cells=[(k,i) for k in range(LN) for i in range(NN[k]) if out(*pol(RAD[k]+LANE/2,TAU*(i+.5)/NN[k]),7.)]; cs=set(cells); PE={}
for k,i in cells:
    q=(k,(i+1)%NN[k])
    if q in cs: PE[('r',k,(i+1)%NN[k])]=((k,i),q)
    if k+1<LN:
        n,m=NN[k],NN[k+1]
        if n==m: js=[i]
        else: js=[j for j in range(m) if i/n<=j/m+1e-9 and (j+1)/m<=(i+1)/n+1e-9]
        for j in js:
            if (k+1,j) in cs: PE[('s',k+1,j)]=((k,i),(k+1,j))
def sq_in(k,i):                                                                       # first ring squares open to the strip beside the square
    return k==0
po=set(); adj={}
for e,(a,b) in PE.items(): adj.setdefault(a,[]).append((b,e)); adj.setdefault(b,[]).append((a,e))
root=next(c for c in cells if c[0]==9); sn={root}; st=[(root,None)]
while st:
    k=len(st)-1 if R.random()<.88 else R.randrange(len(st)); c,d=st[k]; ch=[(q,e) for q,e in adj[c] if q not in sn]
    if not ch: st.pop(k); continue
    same=[x for x in ch if x[1][0]==d]; q,e=R.choice(same) if same and R.random()<.45 else R.choice(ch); sn.add(q); po.add(e); st.append((q,e[0]))
lost=[c for c in cells if c not in sn]; print('ring squares',len(cells),'cut off',len(lost))
dg=Counter(c for e in po for c in PE[e])
for c in cells:
    if dg[c]==1 and R.random()<.6:
        q=[e for _,e in adj[c] if e not in po]
        if q: e=R.choice(q); po.add(e); dg[PE[e][0]]+=1; dg[PE[e][1]]+=1
for e in PE:
    if e not in po and R.random()<.04: po.add(e)
def pconn(op):
    ad={}
    for e in op: a,b=PE[e]; ad.setdefault(a,[]).append(b); ad.setdefault(b,[]).append(a)
    d={root:0}; Q=deque([root])
    while Q:
        c=Q.popleft()
        for n in ad.get(c,()):
            if n not in d: d[n]=d[c]+1; Q.append(n)
    return d
base=len(pconn(po)); pb=set(po); pused=set(); ppiv=set(); php={}; phol={}
def ppos(e):
    t,k,i=e; n=NN[k]
    if t=='s': a=TAU*(i+.5)/n; r=RAD[k]*math.cos(pi/n); return (*pol(r,a),a+pi/2,2*RAD[k]*math.sin(pi/n))
    a=TAU*i/n; return (*pol(RAD[k]+LANE/2,a),a,LANE)
node=lambda k,i:(k,i%NN[k])
def psink(e,am,so):
    x,y,a,L=ppos(e); sx=(L-4.45*BS+.5)/8.1; pused.add(e); up=(x,y,0,math.degrees(a)); dn=(x,y,-23.13*BS,math.degrees(a)); mover('sink',SW(),dn if so else up,up if so else dn,amb=am,scale=BS,sx=sx/BS); put('SM_SinkCurb',x,y,0,math.degrees(a),(sx,BS,1.2)); put('SM_SinkGuide',x,y,0,math.degrees(a),((L-4.45*BS+.06)/7.55,BS,BS)); return True
def pslide(e,am,so):
    """straight walls across a lane run outwards into the wall across the next one"""
    t,k,i=e
    if t!='r' or k+1>=LN or NN[k]!=NN[k+1]: return False
    f=('r',k+1,i)
    if f not in PE or f in po or f in pb or f in pused or node(k+1,i) in ppiv or node(k+1,i) in php: return False
    x,y,a,L=ppos(e); sx=(L-4.45*BS+.45)/8.1; pused.update((e,f)); php[node(k+1,i)]=a; phol[f]=a; d=L/2-2.32*BS+4.075*sx*.985+.05; up=(x,y,0,math.degrees(a)); aw=(x+d*math.cos(a),y+d*math.sin(a),0,math.degrees(a)); mover('slide',SW(),aw if so else up,up if so else aw,amb=am,scale=BS,sx=sx/BS*.985); put('SM_ShiftRail',x,y,0,math.degrees(a),(1.45,BS,1.3)); return True
def pswing(c_,o_):
    """closed gap c_, open gap o_: one a ring wall, the other straight, sharing a post"""
    for s,t in((c_,o_),(o_,c_)):
        if s[0]!='s' or t[0]!='r' or s[1]!=t[1]: continue
        k,i=s[1],s[2]
        for nd,cen in((node(k,i),1),(node(k,i+1),-1)):
            if nd!=(t[1],t[2]) or nd in ppiv or nd in php: continue
            p=pol(RAD[k],TAU*nd[1]/NN[k]); L=ppos(s)[3]
            if L<16.4: continue
            A,B=[math.atan2(ppos(e)[1]-p[1],ppos(e)[0]-p[0]) for e in(c_,o_)]; d=(B-A+pi)%TAU-pi; full=min(L,LANE)-4.45*BS; rc=3.15+full/2; sx=(full+.05)/8.1/BS
            if not 1.3<abs(d)<1.85: continue
            ppiv.add(nd); pused.update((c_,o_)); mover('swing',SW(),(p[0]+rc*math.cos(A),p[1]+rc*math.sin(A),0,math.degrees(A)),(p[0]+rc*math.cos(B),p[1]+rc*math.sin(B),0,math.degrees(A+d)),amb=0,pivot=[round(p[0],3),round(p[1],3)],reach=rc,scale=BS,sx=sx,steel='SM_SwingStrap'); put('SM_SwingRail',p[0],p[1],0,math.degrees(min(A,A+d)),(BS,BS,1.2)); return True
    return False
PF=list(PE); R.shuffle(PF); g2=Counter()
for e in PF:
    if e in po or e in pused: continue
    if g2['open']<64:
        if (pslide if R.random()<.5 else psink)(e,0,False): pb.add(e); g2['open']+=1
for e in PF:
    if e not in po or e in pused or g2['swing']>=64: continue
    a=[x for c in PE[e] for _,x in adj[c] if x not in po and x not in pused and x!=e]; R.shuffle(a)
    for q in a:
        t=(pb-{e})|{q}
        if len(pconn(t))>=base and pswing(q,e): pb=t; g2['swing']+=1; break
for e in PF:
    if e not in po or e in pused or g2['close']>=40: continue
    t=pb-{e}
    if len(pconn(t))>=base and psink(e,0,True): pb=t; g2['close']+=1
for e in PF:
    if e in po or e in pused or e in pb or g2['amb']>=140: continue
    if (pslide if R.random()<.45 else psink)(e,1,False): g2['amb']+=1
assert len(pconn(po))>=base<=len(pconn(pb))
def big(mesh,x,y,a,L,ivy=.5,flip=True): sx=(L-4.45*BS+.35)/8.15; put(mesh,x,y,0,math.degrees(a)+(180*R.randrange(2) if flip else 0),(sx,BS,BS)); dress(x,y,a,BS,max(.5,L/2-2.2*BS),ivy=ivy)
pins=set(); stub=0
ring_gates=[i for i in range(NN[-1]) if i%24==R.randrange(0,24)] ; ring_gates=sorted(R.sample(range(NN[-1]),18))
for k,r in enumerate(RAD):
    for i in range(NN[k]):
        e=('s',k,i); x,y,a,L=ppos(e); A,B=[pol(r,TAU*(i+q)/NN[k]) for q in(0,1)]; ia,ib=out(*A,3.4),out(*B,3.4)
        if k==0: shut=i%9!=4                                                        # ring one: a way through every ninth wall
        elif k==LN: shut=i not in ring_gates
        else: shut=e not in po and not (e in pused)
        if not(ia or ib): continue
        if not(ia and ib):                                                          # meets the square: a shorter piece closes it off
            if k%4==1: continue
            p,q=(A,B) if ia else (B,A); t=0.
            while t<1 and out(p[0]+(q[0]-p[0])*t,p[1]+(q[1]-p[1])*t,1.2): t+=.01
            l=t*L; pins.add(node(k,i if ia else i+1))
            if l>4.2: m=(l+2.)/2; u=(q[0]-p[0])/L,(q[1]-p[1])/L; put(R.choice(WALLS),p[0]+u[0]*m,p[1]+u[1]*m,0,math.degrees(a),((l-1.9)/8.1,BS,BS)); stub+=1
            continue
        if shut: big(R.choice(WALLS),x,y,a,L); pins.update((node(k,i),node(k,i+1)))
        elif e in pused: pins.update((node(k,i),node(k,i+1)))
for e in PE:
    if e[0]!='r': continue
    _,k,i=e; x,y,a,L=ppos(e)
    if e in phol: put('SM_PocketWall_%d'%R.randrange(2),x,y,0,math.degrees(a),((L-4.45*BS+.35)/8.15,BS,BS)); dress(x,y,a,BS,L/2-3.3); pins.update((node(k,i),))
    elif e not in po and e not in pused: big(R.choice(WALLS),x,y,a,L); pins.add(node(k,i))
    elif e in pused: pins.add(node(k,i))
    if (e not in po or e in pused) and k+1<=LN and NN[k]==NN[min(k+1,LN)]: pins.add(node(k+1,i))
for nd in sorted(pins|ppiv|set(php)):
    k,i=nd; x,y=pol(RAD[k],TAU*i/NN[k]); yaw=360*i/NN[k]
    if not out(x,y,3.0): continue
    m='SM_HingePost' if nd in ppiv else 'SM_PocketPillar' if nd in php else R.choice(PILL); put(m,x,y,0,yaw+(90*R.randrange(4) if 'Pillar_' in m else 0),(BS,BS,BS))
b0=len(nodes); pid={}
for c in cells: pid[c]=len(nodes); nodes.append(pol(RAD[c[0]]+LANE/2,TAU*(c[1]+.5)/NN[c[0]]))
strip0=len(nodes); strip=[]
for s in range(4):
    for g in range(-18,19):
        q=g*11.; x,y=((q,H+9),(H+9,q),(q,-H-9),(-H-9,q))[s]; strip.append((s,g)); nodes.append((x,y))
lane0=len(nodes); PLN=[]                                                                # walkways between the rows of plates: nine of them
for l in range(ROWS+1):
    r=(RAD[-1]+PL0)/2+1.5 if l==0 else (PL0+PLD*(ROWS-1)+RIM)/2-1 if l==ROWS else PL0+PLD*(l-.5)
    for q in range(SECT*8): nodes.append(pol(r,TAU*(q+.5)/(SECT*8))); PLN.append((l,q))
gate0=len(nodes); nodes+=[gatepos(s_,g_) for s_,g_ in gates]; nodes+=[pol(RAD[0],TAU*(i_+.5)/NN[0]) for i_ in range(4,NN[0],9) if out(*pol(RAD[0],TAU*(i_+.5)/NN[0]),3.)]                            # one right in each gateway of the square
import itertools
grid={}
for i,(x,y) in enumerate(nodes): grid.setdefault((int(x//24),int(y//24)),[]).append(i)
for i,(x,y) in enumerate(nodes):
    if i<N*N and max(abs(x),abs(y))<H-10: continue
    for a,b in itertools.product((-1,0,1),repeat=2):
        for j in grid.get((int(x//24)+a,int(y//24)+b),()):
            if j>i and not(i<N*N and j<N*N) and math.dist(nodes[i],nodes[j])<23.: links.add((i,j))
# ================= 3. the plates stand in the game code (AMazePlates); here only the rim and the way out
EXS=[(R.randrange(RN//4)+q*(RN//4))%RN for q in range(4)]; pr=2*RIM*math.sin(pi/RN)
for i in range(RN):
    a=TAU*(i+.5)/RN; x,y=pol(RIM*math.cos(pi/RN),a); n0=pol(RIM,TAU*i/RN)
    if i in EXS or (i-1)%RN in EXS: put('SM_PocketDoor',*n0,0,360*i/RN+90+(0 if i in EXS else 180),(BS,BS,BS))
    else: put(R.choice(PILL),*n0,0,360*i/RN+90*R.randrange(4),(BS,BS,BS))
    if i not in EXS: big(R.choice(WALLS),x,y,a+pi/2,pr,ivy=.55)
zones=[]
for xi,ex in enumerate(EXS):
    a=TAU*(ex+.5)/RN; x,y=pol(RIM*math.cos(pi/RN),a); yaw=math.degrees(a)+90; put('SM_DoorFrame',x,y,0,yaw,(BS,BS*1.25,BS)); u=(-math.sin(a),math.cos(a))
    for nm,q,me in(('L',-1,'L'),('R',1,'R')):
        f=lambda d:(x+u[0]*d*q,y+u[1]*d*q,0,yaw); doors.append(dict(name='Exit_Gate_%d_Leaf'%xi+nm,kind='door',mesh='SM_DoorLeaf_'+me,steel='SM_DoorSteelB_'+me,bolts='SM_DoorBolts_'+me,sy=1.2,a=list(f(2.0*BS)),b=list(f(DO*BS)),amb=0,scale=BS,sx=1))
    zones.append([RIM*math.cos(a)+14*math.cos(a),RIM*math.sin(a)+14*math.sin(a),yaw])
# ---- ground, boulders, the odd patch of grass, vines strung between the walls
for i in range(-127,128):
    for j in range(-127,128):
        if math.hypot(i*12,j*12)<RIM+22 and max(abs(i),abs(j))>YC or any(math.dist((i*12,j*12),z[:2])<95 for z in zones): put('SM_Ground',i*12,j*12,0,90*R.randrange(4))
for i in range(N):
    for j in range(N):
        if (i,j) in yard: continue
        x,y=(i-C)*P,(j-C)*P
        if BARE: continue
        if R.random()<.10: put('SM_Boulder_%d'%R.randrange(3),x+3.2*R.choice((-1,1)),y+3.2*R.choice((-1,1)),0,90*R.randrange(4))
        if R.random()<.12:                                                          # a corridor here has walls on both sides?
            for d in((0,1),(1,0)):
                n1,n2=(i+d[0],j+d[1]),(i-d[0],j-d[1])
                if all(key((i,j),q) in E and key((i,j),q) not in opn and key((i,j),q) not in used for q in(n1,n2)):
                    o=R.uniform(-3,3); put('SM_VineRope_%d'%R.randrange(3),x+o*(d[0]==0),y+o*(d[1]==0),R.uniform(11,22.5),90 if d[1] else 0); break
for c in cells:
    if BARE: break
    x,y=nodes[pid[c]]; k,i=c
    if R.random()<.07: a=TAU*(i+.5)/NN[k]; put('SM_Boulder_%d'%R.randrange(3),x+4.4*math.cos(a)-4.9*math.sin(a),y+4.4*math.sin(a)+4.9*math.cos(a),0,90*R.randrange(4),(1.2,1.2,1.2))
    if k and R.random()<.16 and ('s',k,i) in PE and ('s',k,i) not in po and ('s',k,i) not in pused and (k+1>=LN or (('s',k+1,i) in PE and ('s',k+1,i) not in po and ('s',k+1,i) not in pused)) and (k+1>=LN or NN[k]==NN[k+1]): put('SM_VineRope_%d'%R.randrange(3),x,y,R.uniform(17,34),360*(i+.5)/NN[k],(1.53,1.53,1.53))
for s,g in strip:
    x,y=nodes[strip0+strip.index((s,g))]
    if not BARE and abs(g)<16 and R.random()<.5: put('SM_GrassPatch_%d'%R.randrange(2),x,y,0,90*R.randrange(4))
# ---- two ways out for the test players, before and after the shift
G={}
def lk(a,b): G.setdefault(a,[]).append(b); G.setdefault(b,[]).append(a)
def route(op,pp):
    G.clear()
    for a,b in list(op)+list(inner)+[q for q in door if q!=key((C,C+G0),(C,C+G1))]: lk(cid(a),cid(b))
    for e in pp: a,b=PE[e]; lk(pid[a],pid[b])
    for s,g in gates:
        gx,gy=gatepos(s,g); c=((g,N-1),(N-1,g),(g,0),(0,g))[s]
        near=[i for i in range(strip0,lane0) if math.dist(nodes[i],(gx,gy))<16]+[pid[q] for q in cells if math.dist(nodes[pid[q]],(gx,gy))<15]
        gi=gate0+list(gates).index((s,g)); lk(cid(c),gi)
        for q in near: lk(gi,q)
    for i in range(strip0,lane0-1):
        if math.dist(nodes[i],nodes[i+1])<12: lk(i,i+1)
    for i in range(NN[0]):
        if i%9==4 and (0,i) in cs:
            t=min(range(strip0,lane0),key=lambda q:math.dist(nodes[q],nodes[pid[(0,i)]]))
            if math.dist(nodes[t],nodes[pid[(0,i)]])<34: lk(pid[(0,i)],t)
    for g in ring_gates:
        t=min(range(lane0,lane0+SECT*8),key=lambda q:math.dist(nodes[q],nodes[pid[(LN-1,g)]])); lk(pid[(LN-1,g)],t)
    d={cid((C,C)):None}; Q=deque(d)
    goal=set(range(lane0,lane0+SECT*8)); hit=None
    while Q:
        c=Q.popleft()
        if c in goal: hit=c; break
        for n in G.get(c,()):
            if n not in d: d[n]=c; Q.append(n)
    p=[]
    while hit is not None: p.append(hit); hit=d[hit]
    p=[nodes[i] for i in p[::-1]]; o=[q for q in p if max(abs(q[0]),abs(q[1]))>YH]; g=o[0]; k=0 if abs(g[0])>abs(g[1]) else 1; sg=1 if g[k]>0 else -1     # straight over the field to the gate
    return [(0.,0.)]+[((sg*12.*q,0.) if k==0 else (0.,sg*12.*q)) for q in range(1,YC+1)]+o
rA,rB=route(opn,po),route(state_b,pb)
def plates(p):                                                                         # through the rows, then round the rim to the gate
    r,a=math.hypot(*p[-1]),math.atan2(p[-1][1],p[-1][0]); q=p[:]
    a=(math.floor(a/(TAU/SECT))+.5)*TAU/SECT
    a0=a-.5*TAU/SECT; ak=lambda k:a0+(k+.5)/8*TAU/SECT                              # plates stand in twos, straight then sideways, so the way through zigzags
    for l in range(ROWS+1):
        rl=(RAD[-1]+PL0)/2+1.5 if l==0 else (PL0+PLD*(ROWS-1)+RIM)/2-1 if l==ROWS else PL0+PLD*(l-.5)
        if l: q.append(pol(rl,ak(5-(l-1)%2)))
        if l<ROWS: q.append(pol(rl,ak(5-l%2)))
    a=ak(5-(ROWS-1)%2)
    b=min((TAU*(q_+.5)/RN for q_ in EXS),key=lambda v:abs((v-a+pi)%TAU-pi)); d=(b-a+pi)%TAU-pi; n=max(1,int(abs(d)*RIM/12)); rr=(PL0+PLD*(ROWS-1)+RIM)/2-1
    for t in range(1,n+1): q.append(pol(rr,a+d*t/n))
    q.append(pol(RIM+14,b)); return [[round(x,2),round(y,2)] for x,y in q]
rA,rB=plates(rA),plates(rB); ln=lambda p:sum(math.dist(a,b) for a,b in zip(p,p[1:]))
out_=dict(statics=S,movers=doors+M,routeA=rA,routeB=rB,zones=zones,nodes=[[round(x,2),round(y,2)] for x,y in nodes],links=sorted(links),plates=dict(r0=PL0,step=PLD,rows=ROWS,sect=SECT,rim=RIM),maze=dict(N=N,C=C,YH=YH,YK=YK,YS=YS))
exec(open(__file__.replace('40_glade_layout','41_glade_field')).read())
json.dump(out_,open(sys.argv[2],'w'),separators=(',',':'))
print('square',dict(got),'rings',dict(g2),'stubs',stub); print('movers',Counter((m['kind'],m.get('amb')) for m in out_['movers'])); print({k:len(v) for k,v in S.items()}); print('nodes',len(nodes),'links',len(links),'route A %.0f m B %.0f m'%(ln(rA),ln(rB)),'exits',len(zones))
