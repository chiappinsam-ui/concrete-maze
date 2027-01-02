"""TRIALS: the round maze. Rings of giant walls round the square yard, then the Spans (thin, very tall), then the Plates (steel decks that
carry walls and turn about the maze in four rows). Replaces what 14 and 22 laid out.   python 24_round_layout.py <export/ue folder>
Reads scene_full.json once for the yard's ground, writes scene_round.json."""
import json,math,random,sys
import numpy as np
from collections import deque,Counter
from PIL import Image,ImageDraw
from scipy import ndimage
from skimage.graph import MCP_Geometric
D=sys.argv[1]; OLD=json.load(open(D+'/scene_full.json')); SEED=int(sys.argv[2]) if len(sys.argv)>2 else 13; R=random.Random(SEED)
pi=math.pi; TAU=2*pi; HT=(30.,38.,46.); K=1.25; DENSITY=0.8          # DENSITY: overgrowth, 1 is full; turn down if the game runs slowly
# ---- the rings. MazeTable.h has the same numbers, for the map table
P=18.; R0=72.; SEG=(24,32,36,44,52,56,64,68,76,80,88,96,100,108,112,120,124,132,140,144,152,156); RAD=[R0+P*k for k in range(len(SEG))]; LANES=len(SEG)-1
SR=(450.0,470.0,490.0,510.0,530.0,550.0,570.0,590.0,610.0); SN=(142,148,154,160,166,172,180,186,192); SL=8                   # Spans: eight lanes, rings 1..8 are walls, SN[k] squares in lane k
PR=[611.4+22.95*k for k in range(9)]; PN=(168,174,180,186,198,204,210,216); PV=4; PL=8; CP=6        # Plates: eight rows, squares per row, kinds, rows, squares to a plate
RIM,RIMN=800.,280; DIRS=(1,-1)*4
lay=lambda k:0 if k<=7 else 1 if k<=14 else 2
pol=lambda r,a:(r*math.cos(a),r*math.sin(a)); deg=math.degrees; wrap=lambda a:(a+pi)%TAU-pi
S={}; M=[]
def put(m,x,y,z=0,r=0,s=(1,1,1)): S.setdefault(m,[]).append([round(x,3),round(y,3),round(z,3),round(r,2)%360,*[round(q,3) for q in s]])
def u(a,b): s=round(R.uniform(a,b),2); return (s,s,s)
def some(n): n*=DENSITY; return int(n)+(R.random()<n%1)
# ---- main maze as a graph. ('c',lane,i) squares, ('f',q) the four forecourts between yard and first ring
def seg(k,i): n=SEG[k]; a=TAU*(i+.5)/n; r=RAD[k]*math.cos(pi/n); return (*pol(r,a),deg(a)+90)          # middle of a ring wall, and which way it runs
def rad_(k,i): a=TAU*i/SEG[k]; return (*pol(RAD[k]+P/2,a),deg(a))                                      # a wall across lane k
def node(k,i): a=TAU*i/SEG[k]; return (*pol(RAD[k],a),deg(a))
def epos(e): return seg(e[1],e[2]) if e[0]=='s' else rad_(e[1],e[2])
E={}                                                                                                   # wall -> the two squares it parts
for k in range(LANES):
    for i in range(SEG[k]): E[('r',k,i)]=(('c',k,(i-1)%SEG[k]),('c',k,i))
for i in range(SEG[0]):
    a=TAU*(i+.5)/SEG[0]; q=round(a/(pi/2))%4
    if abs(wrap(a-q*pi/2))<math.radians(30): E[('s',0,i)]=(('f',q),('c',0,i))
for k in range(1,LANES):
    for i in range(SEG[k]):
        a=TAU*(i+.5)/SEG[k]; n=SEG[k-1]; j=int(a/TAU*n)%n
        if abs(wrap(a-TAU*(j+.5)/n))*RAD[k]<4.6: E[('s',k,i)]=(('c',k-1,j),('c',k,i))                 # only where the gap opens cleanly into one square
V={v for e in E.values() for v in e}|{('y',)}
def reach(op,far=False):
    adj={v:[] for v in V}
    for q in range(4): adj[('y',)].append(('f',q)); adj[('f',q)].append(('y',))
    for e in op: a,b=E[e]; adj[a].append(b); adj[b].append(a)
    d={('y',):0}; Q=deque([('y',)])
    while Q:
        c=Q.popleft()
        for n in adj[c]:
            if n not in d: d[n]=d[c]+1; Q.append(n)
    return d
ends=lambda e:[(e[1],e[2])] if e[0]=='r' else [(e[1],e[2]),(e[1],(e[2]+1)%SEG[e[1]])]
def square(n): k,i=n; return ([('r',k,i)] if k<LANES else [])+[('s',k,i),('s',k,(i-1)%SEG[k])]           # walls that meet at a pillar
GATES={}                                                                                               # squares of the last lane with a wall of the last ring square in front
for i in range(SEG[-1]):
    a=TAU*(i+.5)/SEG[-1]; j=int(a/TAU*SEG[-2])%SEG[-2]
    if abs(wrap(a-TAU*(j+.5)/SEG[-2]))*RAD[-1]<2.5: GATES[j]=i
def room(k,i):
    """how far out from a pillar a wall across lane k can reach before it meets the next ring"""
    a=TAU*i/SEG[k]; n=SEG[k+1]; u_=a/TAU*n; off=(u_-math.floor(u_)-.5)*TAU/n; side=(.5-abs(off)/(TAU/n))*2*RAD[k+1]*math.sin(pi/n); return RAD[k+1]*math.cos(pi/n)/math.cos(off)-RAD[k]-4.15-3.1*math.sin(abs(off))-(.15 if side<7.5 else 0)
def swing_reach(k,i):
    """length of a wall that can turn about this pillar without touching anything, or None if it would leave a gap to squeeze through"""
    rf=room(k,i); gap=2*RAD[k]*math.sin(pi/SEG[k])-4.25; r=math.sqrt(min(gap,rf)**2-9.7)-.05; return r if gap-r<.66 and rf-r<.66 else None
def plan(seed):
    R=random.Random(seed); nb={v:[] for v in V}
    for e,(a,b) in E.items(): nb[a].append((b,e)); nb[b].append((a,e))
    A=set(); vis={('y',)}|{('f',q) for q in range(4)}; roots=[]
    for q in range(4): e=R.choice([e for e in E if e[0]=='s' and e[1]==0 and E[e][0]==('f',q)]); roots.append(E[e][1]); A.add(e)
    st=[roots[0]]; vis.add(roots[0])
    while st:                                                                                           # long runs round the rings, few walls across
        o=[(n,e) for n,e in nb[st[-1]] if n not in vis]
        if not o: st.pop(); continue
        w=[3.4 if e[0]=='r' else 1. for _,e in o]; n,e=R.choices(o,w)[0]; A.add(e); vis.add(n); st.append(n)
    if vis!=V: return
    shut=sorted(set(E)-A); R.shuffle(shut); A|=set(shut[:90]); B=set(A); used=set(); mv=[]; hinge=set(); pocket=set(); swept=set(); pool=sorted(E); ok=lambda:len(reach(B))==len(V)
    want=Counter(swing=76,sinkup=32,sinkdn=28,slide=28); order=[k for k,v in want.items() for _ in range(v)]; R.shuffle(order); miss=0
    def slot(e):
        """the wall next door, if it can be hollowed out to take this one"""
        if e[0]!='s' or e[1]<8: return
        k=e[1]; d=R.choice((1,-1)); h=('s',k,(e[2]+d)%SEG[k]); nd_=(k,(e[2]+1)%SEG[k] if d>0 else e[2])
        if h in A or h in B or h in used or nd_ in hinge or nd_ in pocket: return
        return h,nd_,d
    for kind in order:
        for _ in range(500):
            e=R.choice(pool)
            if e in used: continue
            if kind=='swing':
                if e in A: continue
                pv=R.choice(ends(e)); f=R.choice([q for q in square(pv) if q[0]!=e[0]] or [e])
                cell=('c',pv[0],pv[1] if ('s',pv[0],pv[1]) in(e,f) else (pv[1]-1)%SEG[pv[0]])
                if f==e or f not in A or f in used or pv in hinge or pv in pocket or cell in swept or swing_reach(*pv) is None: continue
                B.add(e); B.discard(f)
                if ok(): used|={e,f}; hinge.add(pv); swept.add(cell); mv.append(('swing',e,(f,pv),0,0)); break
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
                h=slot(e)
                if e in A or not h: continue
                B.add(e); used|={e,h[0]}; pocket.add(h[1]); mv.append(('slide',e,h,0,0)); break
        else: miss+=1
    for kind,n in(('slide',46),('sink',54)):                                                            # little ones that only ever open a short cut
        for _ in range(4000):
            if not n: break
            e=R.choice(pool)
            if e in used or e in A or e in B: continue
            if kind=='slide':
                h=slot(e)
                if not h: continue
                used|={e,h[0]}; pocket.add(h[1]); mv.append(('slide',e,h,0,1))
            else: used.add(e); mv.append(('sink',e,None,0,1))
            n-=1
    a,b=reach(A),reach(B); ex=max(((LANES-1,i) for i in GATES),key=lambda c:min(a[('c',*c)],b[('c',*c)])); s=min(a[('c',*ex)],b[('c',*ex)])
    return s-3*miss,seed,A,B,mv,ex
best=max((p for p in(plan(SEED*1000+q) for q in range(100)) if p),key=lambda p:p[0]); _,mseed,A,B,mv,ex=best; R=random.Random(mseed+1)
# ---- the way out of the rings: the wall of the last ring nearest the square furthest from the yard
xa=TAU*(ex[1]+.5)/SEG[-2]; xi=GATES[ex[1]]; EXIT=('s',LANES,xi)
B=set(B); own={e for _,e,_,_,_ in mv}|{o[0] for k,e,o,_,_ in mv if k=='swing'}
allw=[('s',k,i) for k in range(LANES+1) for i in range(SEG[k])]+[('r',k,i) for k in range(LANES) for i in range(SEG[k])]
ever=lambda e:e!=EXIT and not(e in A and e in B and e not in own); still=[e for e in allw if e not in A and e not in B and e not in own and e!=EXIT]
wl=lambda e:lay(e[1]) if e[0]=='s' else lay(e[1]+1)
# ---- solid shapes, drawn twice: before a shift and after one
W=840; Q=2; gA=Image.new('L',(2*W*Q,2*W*Q)); gB=gA.copy(); dA,dB=ImageDraw.Draw(gA),ImageDraw.Draw(gB); px=lambda x,y:((x+W)*Q,(y+W)*Q)
def block(x,y,t,hx,hy,*ds):
    a=math.radians(t); c,s=math.cos(a),math.sin(a); p=[px(x+c*i*hx-s*j*hy,y+s*i*hx+c*j*hy) for i,j in((-1,-1),(1,-1),(1,1),(-1,1))]
    for d in ds: d.polygon(p,fill=255)
both=(dA,dB); faces=[]
rc=lambda x,y:(min(2*W*Q-1,max(0,round((y+W)*Q))),min(2*W*Q-1,max(0,round((x+W)*Q))))
def wall(x,y,t,k,c):
    """a still giant wall with its growth on both sides; c is how far it is from pillar to pillar"""
    sx=(c-7.8)/10.2; SOLIDS.append(rect(x,y,t,5.0*sx,4.0)); put('SM_GiantWall_%d%s'%(k,R.choice('ABR')),x,y,0,t+R.choice((0,180)),(sx,1,1)); block(x,y,t,5.1*sx,4.1,*both)
    for f in(0,180):
        w=math.radians(t+f); d=(math.sin(w),-math.cos(w)); at=lambda q:(x+d[0]*q,y+d[1]*q)
        if math.hypot(*at(8))>RIM: continue
        al_=(math.cos(math.radians(t)),math.sin(math.radians(t)))
        if any(SLOT[rc(*(at(v)[z]+al_[z]*g_ for z in(0,1)))] for g_ in(-4.5,-2,0,2,4.5) for v in(4.6,)): continue
        if R.random()<(.94,.88,.80)[k]: put('SM_Moss_%d%s'%(k,R.choice('AB')),*at(4.02),HT[k]-.02,t+f,(sx,1,1)); faces.append((*at(4.02),t+f,5*sx,HT[k]))
        if R.random()<.6: put('SM_Rubble_%d'%R.randrange(4),*at(4.1),0,t+f,(1.25,1.25,1.25))
def pillar(x,y,t,k,free=(),kind=None):
    if kind:                                                                                            # a hinge post, or a pillar hollowed out for a wall or a door to slide into
        n_,kx,ky,kt=kind; put(n_,kx,ky,0,kt)
        if 'Hinge' in n_: SOLIDS.append([(kx+4.3*math.cos(v),ky+4.3*math.sin(v)) for v in np.linspace(0,TAU,33)[:-1]]); block(kx,ky,kt,3.9,3.9,*both); return
        L_,w_,sl,ce=(7.0,4.1,3.25,6.75) if 'Slide' in n_ else (4.25,4.25,2.2,1.4); a=math.radians(kt); f=lambda u,v:(kx+math.cos(a)*u-math.sin(a)*v,ky+math.sin(a)*u+math.cos(a)*v)
        for sg in(1,-1): SOLIDS.append([f(-4.25,sg*sl),f(L_,sg*sl),f(L_,sg*w_),f(-4.25,sg*w_)])
        SOLIDS.append([f(ce,-w_),f(L_,-w_),f(L_,w_),f(ce,w_)]); mx_=(L_-4.25)/2; block(*f(mx_,0),kt,(L_+4.25)/2,4.2,*both); return
    SOLIDS.append(rect(x,y,t,4.15,4.15))
    put('SM_GiantPillar_%d%s'%(k,R.choice('AB')),x,y,0,t+R.randrange(4)*90); block(x,y,t,4.25,4.25,*both)
    for f in free:
        w=math.radians(t+f); d=(math.sin(w),-math.cos(w))
        if SLOT[rc(x+d[0]*5,y+d[1]*5)]: continue
        if R.random()<(.92,.85,.78)[k]: q=(x+d[0]*4.27,y+d[1]*4.27); put('SM_Moss_%d%s'%(k,R.choice('AB')),*q,HT[k]+.95,t+f,(.84,.95,(HT[k]+.95)/HT[k])); faces.append((*q,t+f,4.2,HT[k]))
chord=lambda k:2*RAD[k]*math.sin(pi/SEG[k]); YARD=45.
# doors
def door(nm,x,y,t):
    put('SM_DoorFrame',x,y,0,t,(K,K,K)); a=math.radians(t); w=lambda q:[round(x+math.cos(a)*q,3),round(y+math.sin(a)*q,3),0,round(t,3)]
    for n,s in(('L',-1),('R',1)): M.append(dict(name=nm+'_Leaf'+n,kind='door',mesh='SM_DoorLeaf_'+n,steel='SM_DoorSteel_'+n,scale=K,a=w(s*2*K),b=w(s*6.06*K),amb=0))
for nm,x,y,t in(('Door_North',0,YARD,0),('Door_South',0,-YARD,0),('Door_West',-YARD,0,90),('Door_East',YARD,0,90)): door(nm,x,y,t)
ex_,ey_,et=seg(LANES,xi); door('Exit_Gate',ex_,ey_,et); put('SM_GiantLintel',ex_,ey_,0,et)
# moving walls of the rings. Each has somewhere real to go: SLOT is the ground and air they pass through, kept clear of everything that grows
mask=Image.new('L',(2*W*Q,2*W*Q)); dM=ImageDraw.Draw(mask); SOLIDS=[]; SWEPT=[]; HOLES=[]; KIND={}; SHORT={}
def rect(x,y,t,hx,hy): a=math.radians(t); c,s_=math.cos(a),math.sin(a); return [(x+c*i*hx-s_*j*hy,y+s_*i*hx+c*j*hy) for i,j in((-1,-1),(1,-1),(1,1),(-1,1))]
def keep(pts): dM.polygon([px(*q) for q in pts],fill=255)
for i,(k,e,o,up,amb) in enumerate(mv):
    x,y,t=epos(e); l=wl(e); a=math.radians(t); u1=(math.cos(a),math.sin(a)); q=dict(name='%s_%03d'%(k.title(),i),kind=k,mesh='SM_GiantShift_%d%s'%(l,'AB'[i%2]),steel='',scale=1,amb=amb); top=HT[l]-.8
    if k=='sink':                                                                                      # down through a hole cut in the floor
        if e[0]=='s': c=chord(e[1]); mid,half=0.,c/2-4.31-3.1*math.tan(pi/SEG[e[1]]); ox,oy=x,y
        else: ox,oy=node(e[1],e[2])[:2]; rf=room(e[1],e[2]); mid,half=(4.31+rf)/2,(rf-4.31)/2
        cx,cy=ox+u1[0]*mid,oy+u1[1]*mid; q['sx']=round(half/5.1,4); u_,d_=[cx,cy,0,t],[cx,cy,-(top-.02),t]; q['a'],q['b']=(d_,u_) if up else (u_,d_); at=[None if up else (cx,cy,t),(cx,cy,t) if up or amb else None]; hx=half
        HOLES.append([cx,cy,t,half+.06,3.28]); put('SM_SinkPit',cx,cy,0,t,((half+.06)/5.,1,1)); keep(rect(cx,cy,t,half+.3,3.9)); SWEPT.append((i,[(cx,cy,t)],half))
    elif k=='slide':                                                                                   # into the hollow pillar and wall next door
        h,nd_,d=o; c=chord(e[1]); hx=5.1; m0=(9.41-c/2)*d; m1=m0+(c-8.16)*d; z=.56; p0,p1=[(x+u1[0]*m,y+u1[1]*m) for m in(m0,m1)]; q['a'],q['b']=[*p0,z,t],[*p1,z,t]; at=[(*p0,t),(*p0,t) if amb else None]
        nx,ny=x+u1[0]*d*c/2,y+u1[1]*d*c/2; KIND[nd_]=('SM_SlidePocket_%d'%l,nx,ny,t+(0 if d>0 else 180)); SHORT[h]=d; put('SM_SlideTrack',x+u1[0]*d*5.3,y+u1[1]*d*5.3,0,t); keep(rect(x+u1[0]*d*2,y+u1[1]*d*2,t,c/2+.5,3.9)); SWEPT.append((i,[(p0[0]+(p1[0]-p0[0])*f,p0[1]+(p1[1]-p0[1])*f,t) for f in np.linspace(0,1,24)],5.1))
    else:                                                                                              # round a hinge post, with clear air all the way
        f,pv=o; p=node(*pv)[:2]; fx,fy,_=epos(f); ya=deg(math.atan2(y-p[1],x-p[0])); yb=deg(math.atan2(fy-p[1],fx-p[0])); yb=ya+((yb-ya+180)%360-180); assert 80<abs(yb-ya)<100
        ro=swing_reach(*pv); rm_,hx=(4.45+ro)/2,(ro-4.45)/2; g=lambda w:(p[0]+rm_*math.cos(math.radians(w)),p[1]+rm_*math.sin(math.radians(w))); z=.48; q.update(a=[*g(ya),z,ya],b=[*g(yb),z,yb],pivot=list(p),sx=round(hx/5.1,4),steel='SM_SwingHinge_%d'%l,steelx=round(-rm_,4)); at=[(*g(ya),ya),(*g(yb),yb)]; KIND[tuple(pv)]=('SM_HingePost_%d'%l,*p,node(*pv)[2])
        arc=np.linspace(ya,yb,12); ss=1 if yb>ya else -1; keep([p]+[(p[0]+14.4*math.cos(math.radians(w)),p[1]+14.4*math.sin(math.radians(w))) for w in np.linspace(ya-15*ss,yb+15*ss,16)]); SWEPT.append((i,[(*g(w),w) for w in np.linspace(ya,yb,40)],hx))
    for p_,dd in zip(at,both):
        if p_: block(*p_,hx,3.1,dd)
    for zz in 'ab': q[zz]=[round(v,3) for v in q[zz]]
    M.append(q)
SLOT=np.asarray(mask)>0
# the yard is exactly where and what it was
for i in range(5):
    for side in range(4):
        s=(i-2)*P
        if i==2: continue
        x,y=((s,YARD),(s,-YARD),(-YARD,s),(YARD,s))[side]; wall(x,y,0 if side<2 else 90,0,P)
for i in range(6):
    for j in range(6):
        if i in(0,5) or j in(0,5):
            qx,qy=P*(i-2.5),P*(j-2.5); dk=None
            if j in(0,5) and i in(2,3): dk=('SM_DoorPocket_0',qx,qy,0 if i==3 else 180)
            if i in(0,5) and j in(2,3): dk=('SM_DoorPocket_0',qx,qy,90 if j==3 else 270)
            pillar(qx,qy,0,0,([0,180] if j in(0,5) else [])+([90,270] if i in(0,5) else []),dk)
for e in still:
    x,y,t=epos(e); c=chord(e[1]) if e[0]=='s' else P
    if e in SHORT:                                                                                      # the rest of a wall whose near end is a housing
        d=SHORT[e]; a=math.radians(t); m=((6.8+c-3.9)/2-c/2)*d; wall(x+math.cos(a)*m,y+math.sin(a)*m,t,wl(e),c-3.9-6.8+7.8)
    else: wall(x,y,t,wl(e),c)
KIND[(LANES,xi)]=('SM_DoorPocket_2',*node(LANES,xi)[:2],et+180); KIND[(LANES,(xi+1)%SEG[LANES])]=('SM_DoorPocket_2',*node(LANES,(xi+1)%SEG[LANES])[:2],et)
live=set(still)|own|{e for e in E if e not in A or e not in B}|{EXIT}
for k in range(LANES+1):
    for i in range(SEG[k]):
        x,y,t=node(k,i); free=[270]                                                                     # t points outward: 90 is its outer face, 0 and 180 look along the ring
        if k<LANES and ('r',k,i) not in live: free.append(90)
        if ('s',k,i) not in live: free.append(180)
        if ('s',k,(i-1)%SEG[k]) not in live: free.append(0)
        pillar(x,y,t,lay(k),free if k<LANES else [270],KIND.get((k,i)))
# ---- the Spans: squares of 20 m between walls 1.7 m thick and up to 62 m tall
sn=lambda k,i:('p',k,i%SN[k]); SE={}; A4=TAU/4
for k in range(SL):
    for i in range(SN[k]): SE[('r',k,i)]=[(sn(k,i-1),sn(k,i))]
    n=SN[k+1]
    for i in range(n):
        a0,a1=TAU*i/n,TAU*(i+1)/n; js=range(int(a0/TAU*SN[k]),int(a1/TAU*SN[k])+1); g=[]
        for j in js:
            over=(min(a1,TAU*(j+1)/SN[k])-max(a0,TAU*j/SN[k]))*SR[k+1]
            if over>6.: g.append((sn(k,j),('x',i) if k==SL-1 else sn(k+1,i)))
        SE[('s',k+1,i)]=g
open_=set(); left={sn(k,i) for k in range(SL) for i in range(SN[k])}; snb={v:[] for v in left}
for e,g in SE.items():
    for a,b in g:
        if a in snb and b in snb: snb[a].append((b,e)); snb[b].append((a,e))
c0=sn(0,int((math.atan2(ey_,ex_)%TAU)/TAU*SN[0])); st=[c0]; left.discard(c0)
while st:
    o=[(n,e) for n,e in snb[st[-1]] if n in left]
    if not o: st.pop(); continue
    n,e=R.choice(o); open_.add(e); left.discard(n); st.append(n)
inner=[e for e in SE if not(e[0]=='s' and e[1]==SL)]
for e in inner:
    if e not in open_ and R.random()<.17: open_.add(e)
off=R.randrange(8)
for q in range(SN[SL]//8): open_.add(('s',SL,(off+q*8)%SN[SL]))                                                 # ways on to the Plates
def span_at(e):
    kind,k,i=e
    if kind=='s': n=SN[k]; a=TAU*(i+.5)/n; c=2*SR[k]*math.sin(pi/n); return (*pol(SR[k]*math.cos(pi/n),a),deg(a)+90,c)
    a=TAU*i/SN[k]; lo=SR[0]+3.9 if k==0 else SR[k]; return (*pol((lo+SR[k+1])/2,a),deg(a),SR[k+1]-lo)
spans=[]; gf=(SR[0]+9)/SR[0]; gate_far=lambda x,y:math.hypot(x-ex_*gf,y-ey_*gf)
def dress(x,y,t,half,n=1.):                                                                            # growth on one face
    a=math.radians(t); ax,ay=math.cos(a),math.sin(a)
    for m,c,lo,hi in(('Ivy_Wall_Dense_2x2m5',1.1,1.1,1.8),('Moss_WallBase_1m6',2.,1.1,1.6),('Ivy_Wall_Sparse_1x2m',.8,1.1,1.8)):
        for _ in range(some(c*n)): q=R.uniform(-half+1,half-1); put('SM_Kit_'+m,x+ax*q,y+ay*q,0,t,u(lo,hi))
for e in SE:
    if e in open_: continue
    x,y,t,c=span_at(e)
    if gate_far(x,y)<12: continue                                                                      # room to step out of the gate
    h=round(R.uniform(.86,1.08),3); m=R.choice('AABBC'); put('SM_Span_'+m,x,y,0,t+R.choice((0,180)),((c+.2)/20.4,1,h)); block(x,y,t,c/2+.1,.85,*both); spans.append(e)
    for f in(0,180):
        w=math.radians(t+f); fx,fy=x+math.sin(w)*.86,y-math.cos(w)*.86; dress(fx,fy,t+f,c/2,1.2)
        for g in(-5,5):
            if m!='C' and R.random()<.4: put('SM_Moss_2'+R.choice('AB'),fx+math.cos(w)*g*c/21,fy+math.sin(w)*g*c/21,52.6*h,t+f,(1,1,1.1*h))
# ---- the Plates
def pat(j,v):
    """walls one kind of plate carries: along the outer edge of each of its six squares, and across at its left edge and the joints"""
    o=[[1,1,0,1,1,1],[1,0,1,1,1,0],[0,1,1,1,0,1],[1,1,1,0,0,1]][v] if j<7 else [0]*6; c=[[1,0,0,0,1,0],[0,0,1,0,0,0],[0,1,0,0,0,1],[0,0,0,1,0,0]][v] if j<7 else [[1,0,0,0,0,0],[0]*6,[0,0,0,1,0,0],[0]*6][v]; return o,c
PATS=[[pat(j,v) for v in range(PV)] for j in range(PL)]; rows=[]
def plate_draw(d,j,i,v,turn):
    n=PN[j]; da=TAU/n; a0=(CP*i+turn)*da; r0,r1=PR[j],PR[j+1]; o,c=PATS[j][v]
    for q in range(CP):
        if o[q]:
            for s in range(3): a=a0+(q+(s+.5)/3)*da; block(*pol(r1-.6,a),deg(a)+90,r1*da/6+.1,.3,d)
        if c[q]: a=a0+q*da+(.6/r0 if q==0 else 0); block(*pol((r0+r1)/2,a),deg(a),(r1-r0)/2-.35,.3,d)
def boundary():
    global gate; gate=None
    for i in range(RIMN):
        a=TAU*i/RIMN; x,y=pol(RIM*math.cos(pi/RIMN),a); nx,ny=pol(RIM,a+pi/RIMN); pillar(nx,ny,deg(a+pi/RIMN),2,(),('SM_DoorPocket_2',nx,ny,270) if i==RIMN//2 else ('SM_DoorPocket_2',nx,ny,90) if i==RIMN//2-1 else None)
        if i==RIMN//2: gate=(x,y); put('SM_GiantLintel',x,y,0,90); door('Last_Gate',x,y,90); continue
        wall(x,y,deg(a)+90,2,2*RIM*math.sin(pi/RIMN))
boundary()
def free_map(img): return ~ndimage.binary_dilation(np.asarray(img)>0,iterations=2)                      # a metre off every wall
X,Y=np.meshgrid((np.arange(2*W*Q)+.5)/Q-W,(np.arange(2*W*Q)+.5)/Q-W); within=np.hypot(X,Y)<RIM+6
GOAL=(gate[0]-3.5,gate[1]); base=(gA.copy(),gB.copy()); need=7
# tried out unrolled, rings as rows and angle as columns, which is quick; the finished plan is checked on the real ground below
RR=np.hypot(X,Y); ON=(RR>PR[0]+1)&(RR<PR[PL]-1); rp=random.Random(SEED*77); NT=10080; RS=.5; NR=int((PR[PL]-PR[0])/RS); H0=6
col=lambda a:int(round(a/TAU*NT)); ring_in=np.ones(NT,bool)
for i in range(SN[SL]):
    if ('s',SL,i) in open_: ring_in[col(TAU*i/SN[SL]):col(TAU*(i+1)/SN[SL])]=False
def unroll(rows,turn):
    g=np.zeros((H0+NR,NT),bool); g[H0-3:H0]=ring_in
    for j in range(PL):
        n=PN[j]; r0=H0+int((PR[j]-PR[0])/RS); r1=H0+int((PR[j+1]-PR[0])/RS); h=g[r0:r1]; t=np.zeros_like(h)
        for i,v in enumerate(rows[j]):
            o,c=PATS[j][v]
            for q in range(CP):
                x0,x1=col(TAU*(CP*i+q)/n),col(TAU*(CP*i+q+1)/n)
                if o[q]: t[-3:-1,x0:x1]=True
                if c[q]: t[:,x0:x0+2]=True
        h|=np.roll(t,col(TAU*turn*DIRS[j]/n),1)
    return g
def judge(rows):
    res=[]
    for turn in(0,1):
        g=unroll(rows,turn); g=ndimage.binary_dilation(np.concatenate([g,g[:,:NT//4]],1),iterations=2); g[0:2]=False; lab,_=ndimage.label(~g); r=lab==lab[0,0]; k=NT//4; r[:,:k]|=r[:,NT:]; r=r[:,:NT]; z=~g[:,:NT]; z[:H0]=False; res.append((bool(r[-4,NT//2]),float(r[z].mean()),z&~r))
    return res,sum(q[1]+.05*q[0] for q in res)
rows=[[rp.randrange(PV) for _ in range(PN[j]//CP)] for j in range(PL)]; res,score=judge(rows)
for tri in range(1500):                                                                                 # open up every pocket somebody could be shut in
    if all(q[0] and q[1]>.9995 for q in res): break
    t=rp.randrange(2); t=t if res[t][2].any() else 1-t; c=np.argwhere(res[t][2]); new=[list(r) for r in rows]
    if len(c): r_,c_=c[rp.randrange(len(c))]; j=min(PL-1,int((r_-H0)*RS/22.95)); j=max(0,j-(rp.random()<.35)); th=c_/NT*TAU
    else: j,th=rp.randrange(PL),pi
    n=PN[j]; i=(int(th/TAU*n)-t*DIRS[j])%n//CP; i=(i+rp.choice((0,0,0,1,-1)))%(n//CP); new[j][i]=rp.choice([v for v in range(PV) if v!=new[j][i]]); r2,s2=judge(new)
    if s2>=score: rows,res,score=new,r2,s2
else: raise SystemExit('the Plates never came out right: %s'%[q[:2] for q in res])
res=[]
for g,turn in zip(base,(0,1)):
    g=g.copy(); d=ImageDraw.Draw(g)
    for j in range(PL):
        for i,v in enumerate(rows[j]): plate_draw(d,j,i,v,turn*DIRS[j])
    ok=free_map(g)&within; lab,_=ndimage.label(ok); l=lab[rc(0,0)]; z=ok&ON; res.append((g,ok,bool(l and l==lab[rc(*GOAL)]),float((lab[z]==l).mean()))); print('plan',turn,res[-1][2:],flush=True); assert res[-1][2] and res[-1][3]>.998
for j in range(PL):
    n=PN[j]; da=TAU/n; rm=(PR[j]+PR[j+1])/2
    for i,v in enumerate(rows[j]):
        a=(CP*i+CP/2)*da; b=a+DIRS[j]*da; M.append(dict(name='Plate_%d_%02d'%(j,i),kind='plate',mesh='SM_Plate_%d%d'%(j,v),steel='',scale=1,amb=0,row=j,lead=i%3==0,
            a=[*[round(q,3) for q in pol(rm,a)],0,round(deg(a)+90,4)],b=[*[round(q,3) for q in pol(rm,b)],0,round(deg(b)+90,4)]))
# ---- the way out, walked on the finished plan
def walk(ok):
    dist=ndimage.distance_transform_edt(ok)/Q; cost=np.where(ok,1+6/np.maximum(dist,.3)**2,-1); m=MCP_Geometric(cost); m.find_costs([rc(0,0)],[rc(*GOAL)]); p=m.traceback(rc(*GOAL)); p=[(c/Q-W,r/Q-W) for r,c in p]
    line=lambda a,b:all(ok[rc(a[0]+(b[0]-a[0])*f,a[1]+(b[1]-a[1])*f)] and dist[rc(a[0]+(b[0]-a[0])*f,a[1]+(b[1]-a[1])*f)]>min(1.2,dist[rc(*a)],dist[rc(*b)]) for f in np.linspace(0,1,int(math.dist(a,b)*2)+2))
    w=[p[0]]; i=0
    while i<len(p)-1:
        j=min(len(p)-1,i+44)
        while j>i+1 and not line(p[i],p[j]): j-=1
        w.append(p[j]); i=j
    return [(round(a,2),round(b,2)) for a,b in w]
wa,wb=walk(res[0][1]),walk(res[1][1]); ln=lambda w:sum(math.dist(a,b) for a,b in zip(w,w[1:]))
# ---- overgrowth on every still wall of the rings and the rim
for x,y,r,half,h in faces:
    a=math.radians(r); ax,ay=math.cos(a),math.sin(a); ox,oy=math.sin(a),-math.cos(a); at=lambda s,o:(x+ax*s+ox*o,y+ay*s+oy*o); side=lambda m:R.uniform(-half+m,half-m); outer=math.hypot(x,y)>RIM-30
    for _ in range(some(.7 if outer else 1.6)): put('SM_Kit_Ivy_Wall_Dense_2x2m5',*at(side(1.5),-.02),0,r,u(1.,1.5))
    for _ in range(some(.6 if outer else 1.3)): put('SM_Kit_Ivy_Wall_Sparse_1x2m',*at(side(1.),-.02),R.choice((0,0,2.2)),r,u(1.,1.6))
    for _ in range(some(1.2 if outer else 2.6)): put('SM_Kit_Moss_WallBase_1m6',*at(side(1.1),0),0,r,u(1.,1.4))
    for _ in range(some(1.1)): put('SM_Kit_Moss_Hanging_1m2',*at(side(1.),.02),R.choice((6.,12.)),r,u(1.1,1.7))
    for _ in range(some(1.3)): put('SM_Kit_Vine_Hanging_'+R.choice(('Long','Long','Short')),*at(side(.4),.10),R.choice((6.,6.,12.)),r,u(1.2,2.2))
# ---- ground: concrete everywhere, old and grown over. Nothing lies where something moves, or on the track the Plates run in
track=lambda x,y:PR[0]-1.5<math.hypot(x,y)<PR[PL]+1.5; hut=lambda x,y:abs(x-18)<6.5 and abs(y-18)<7.5
def strewn(m,x,y,r,s_):
    if not track(x,y) and not hut(x,y) and not SLOT[rc(x,y)]: put('SM_Kit_'+m,x,y,.03,r,s_)
for x,y,r,half,h in faces:
    if math.hypot(x,y)>RIM-30: continue
    a=math.radians(r); ax,ay=math.cos(a),math.sin(a); ox,oy=math.sin(a),-math.cos(a)
    for m,n,lo,hi,s0,s1 in(('Moss_Patch_Large',.5,.5,2.2,1.,1.8),('Moss_Patch_Long',.5,.4,1.3,1.,1.6),('Moss_Patch_Medium',.6,.5,4.2,.9,1.7),('Moss_Clump',.7,.3,3.,1.,2.),('Fern',.18,.4,1.1,.9,1.7),('Leaves_Scatter_Large',.4,.5,4.6,.9,1.5),('Leaves_Scatter_Small',.4,.4,4.6,.9,1.4),('Leaves_Pile',.2,.5,1.1,.9,1.6)):
        for _ in range(some(n)): v,o_=R.uniform(-half+.5,half-.5),R.uniform(lo,hi); strewn(m,x+ax*v+ox*o_,y+ay*v+oy*o_,r+R.uniform(-20,20) if m=='Moss_Patch_Long' else R.uniform(0,360),u(s0,s1))
for e in spans:
    x,y,t,c=span_at(e); a=math.radians(t)
    for m,n in(('Moss_Patch_Large',1.2),('Moss_Patch_Medium',1.),('Moss_Clump',1.),('Leaves_Scatter_Large',.5),('Fern',.25)):
        for _ in range(some(n)): v,o_=R.uniform(-9,9),R.choice((-1,1))*R.uniform(1.3,4.); strewn(m,x+math.cos(a)*v-math.sin(a)*o_,y+math.sin(a)*v+math.cos(a)*o_,R.uniform(0,360),u(1.,2.))
for x,y in((-31,-29),(-34,24),(29,-33),(33,31),(-22,34)): put('SM_Boulder_%d'%R.randrange(3),x,y,0,0,(1.7,1.7,1.7))
for i in range(36): put('SM_PlateTrack',0,0,0,10*i)
both_ok=res[0][1]&res[1][1]; ways=np.ones_like(both_ok)
for w in(wa,wb):
    im=Image.new('L',(2*W*Q,2*W*Q)); ImageDraw.Draw(im).line([px(*q) for q in w],fill=255,width=9); ways&=~(np.asarray(im)>0)
for k in range(LANES):
    for i in range(SEG[k]):
        a=TAU*(i+.5)/SEG[k]; x,y=pol(RAD[k]+P/2+R.choice((-1,1))*3.3,a+R.uniform(-.2,.2)*TAU/SEG[k])
        if R.random()<(.10,.15,.18)[lay(k)] and not SLOT[rc(x,y)] and both_ok[rc(x,y)] and ways[rc(x,y)]: put('SM_Boulder_%d'%R.randrange(3),x,y,0,R.uniform(0,360),u(1.,1.35))
# broken, heaved places in the concrete
room_=ndimage.distance_transform_edt(both_ok&~SLOT)/Q; nb_=0
for _ in range(9000):
    r,a=math.sqrt(R.random())*604,R.uniform(0,TAU); x,y=pol(r,a)
    if nb_<1000 and room_[rc(x,y)]>2.2 and not hut(x,y): nb_+=1; put('SM_Broken_%d'%R.randrange(3),x,y,.03,R.uniform(0,360),u(.7,1.25)); strewn('Moss_Patch_Large',x,y,R.uniform(0,360),u(1.2,2.2)); strewn('Moss_Clump',x+R.uniform(-1,1),y+R.uniform(-1,1),R.uniform(0,360),u(1.2,2.2))
# ---- does any moving wall or door touch anything solid anywhere along its way?
from shapely.geometry import Polygon; from shapely.strtree import STRtree
PG=[Polygon(q) for q in SOLIDS]; TR=STRtree(PG); worst=0; bad=0
for m in M:
    if m['kind']=='door': SWEPT.append((m['name'],[(m['a'][0]+(m['b'][0]-m['a'][0])*f,m['a'][1]+(m['b'][1]-m['a'][1])*f,m['a'][3]) for f in np.linspace(0,1,20)],2.53))
for nme,ps,hx in SWEPT:
    hy=1.7 if isinstance(nme,str) else 3.0; w_=0
    for x,y,t in ps:
        g=Polygon(rect(x,y,t,hx-.02,hy))
        for z in TR.query(g): w_=max(w_,PG[z].intersection(g).area)
    worst=max(worst,w_)
    if w_>.01: bad+=1; print('TOUCHES',nme,round(w_,3))
print('moving walls and doors swept',len(SWEPT),'touching something',bad,'worst overlap %.3f m2'%worst); assert not bad
json.dump(dict(holes=HOLES,track=[PR[0]-.12,PR[PL]+.12],rim=845.),open(D+'/floor_plan.json','w'))
# ---- the way out: tunnel and sign, lamps, and how far down the tunnel you have to get
put('SM_ExitTunnel',*gate,0,0); put('SM_ExitSign',*gate,0,0); LAMPS=[[gate[0]-x,gate[1],8.5] for x in(9,18,27)]+[[gate[0]+9,gate[1],34.]]; OUTAT=[gate[0]-25.,gate[1]]
# ---- squares and which touch which, for the Janitor: what stands between them he sees for himself
N=[]; ix={}; L=set()
def nd(key,x,y): ix[key]=len(N); N.append([round(x,2),round(y,2)])
def ln_(a,b):
    if a!=b: L.add((min(ix[a],ix[b]),max(ix[a],ix[b])))
for i in range(5):
    for j in range(5): nd(('y',i,j),P*(i-2),P*(j-2))
for q in range(4): nd(('f',q),*pol(57.,q*pi/2))
bands=[(RAD[k],RAD[k+1],SEG[k]) for k in range(LANES)]+[(SR[k]+(4 if k==0 else 0),SR[k+1],SN[k]) for k in range(SL)]+[(PR[j],PR[j+1],PN[j]) for j in range(PL)]
for b,(r0,r1,n) in enumerate(bands):
    for i in range(n): nd((b,i),*pol((r0+r1)/2,TAU*(i+.5)/n))
for i in range(5):
    for j in range(5):
        if i<4: ln_(('y',i,j),('y',i+1,j))
        if j<4: ln_(('y',i,j),('y',i,j+1))
for q,c in enumerate(((4,2),(2,4),(0,2),(2,0))): ln_(('f',q),('y',*c))
for i in range(SEG[0]):
    a=TAU*(i+.5)/SEG[0]; q=round(a/(pi/2))%4
    if abs(wrap(a-q*pi/2))<math.radians(38): ln_(('f',q),(0,i))
for b,(r0,r1,n) in enumerate(bands):
    for i in range(n):
        ln_((b,i),(b,(i+1)%n))
        if b+1<len(bands):
            m=bands[b+1][2]
            for j in range(int(i/n*m)-1,int((i+1)/n*m)+2):
                over=min((i+1)/n,(j+1)/m)-max(i/n,j/m)
                if over*TAU*r1>3.: ln_((b,i),(b+1,j%m))
# five long straight looks down a corridor, for the frame-rate and picture runs
spots=[]
for w in(wa,wb):
    for a,b in zip(w,w[1:]):
        if math.hypot(*a)>70: spots.append((math.dist(a,b),a,deg(math.atan2(b[1]-a[1],b[0]-a[0]))))
spots.sort(key=lambda q:-q[0]); spots=[[*a,t] for _,a,t in spots[:5]]
json.dump(dict(statics=S,movers=M,routeA=wa[1:],routeB=wb[1:],gate=list(gate),lamps=LAMPS,outat=OUTAT,spots=spots,nodes=N,links=sorted(L),maze=dict(round=1,seed=mseed)),open(D+'/scene_round.json','w'))
# ---- checks
for g,ok,_,fr in res:
    lab,_n=ndimage.label(ok); assert lab[rc(0,0)]==lab[rc(*GOAL)]!=0; z=np.hypot(X,Y); c=ok&(z<RIM-5); print('ground you can reach %.1f%%, of the Plates %.1f%%'%(100*(lab[c]==lab[rc(0,0)]).mean(),100*fr))
print('way out %d m before the shift, %d m after; points %d/%d'%(ln(wa),ln(wb),len(wa),len(wb)),'seed',mseed,'exit',deg(xa),'try',tri)
print('ring walls still',len(still),'moving',len(mv),'spans',len(spans),'plates',sum(map(len,rows)),'movers',len(M),'nodes',len(N),'links',len(L)); print({k:len(v) for k,v in S.items() if 'Kit' not in k},'kit',sum(len(v) for k,v in S.items() if 'Kit' in k))
if len(sys.argv)>3:
    for (g,*_),n,w in zip(res,'AB',(wa,wb)):
        im=Image.merge('RGB',[g.transpose(Image.FLIP_TOP_BOTTOM)]*3); d=ImageDraw.Draw(im); d.line([((x+W)*Q,(W-y)*Q) for x,y in w],fill=(255,80,60),width=3); im.save(sys.argv[3]+'/plan_%s.png'%n)
