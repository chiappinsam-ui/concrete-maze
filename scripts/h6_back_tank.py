# Gives both hazmat characters a proper curved back and an oxygen tank on a harness.
#   blender -b FILE --python h6_back_tank.py -- male|female  src|rig  OUT.blend
import bpy,bmesh,sys,math,numpy as np
from mathutils import Vector as V, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
A=sys.argv[sys.argv.index('--')+1:]; F=A[0]=='female'; RIG=A[1]=='rig'; OUT=A[2]
S=(1.76/2.961 if F else 1.86/2.989) if RIG else 1.; OFF=.101 if RIG else 0.                 # rigged file is in metres with the soles on the floor
sc=bpy.context.scene; vl=bpy.context.view_layer; pi=math.pi
def get(me): a=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',a); a=a.reshape(-1,3)/S; a[:,2]-=OFF; return a.astype(np.float64)
def put(me,a): a=a.copy(); a[:,2]+=OFF; me.vertices.foreach_set('co',(a*S).astype(np.float32).ravel()); me.update()
if not RIG and bpy.data.collections.get("Sam's version"): KEEP=set(bpy.data.collections["Sam's version"].objects)
else: KEEP=set()
bodies=[o for o in bpy.data.objects if o.type=='MESH' and o not in KEEP and o.name.startswith(('HZ_','GM_','GasMask','Arms','SK_'))]
if any(o.name.startswith('OX_') for o in bpy.data.objects) or bpy.data.materials.get('OX_Green'): raise SystemExit('already has a tank')
# ---------------- 1. the arch
ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
KEY=[(.60,0),(.82,-.018),(1.03,-.062),(1.18,-.030),(1.32,.040),(1.47,.086),(1.62,.060),(1.78,-.004),(1.95,-.052),(2.08,-.044),(2.20,.010),(2.31,.050),(2.45,.030),(2.62,0)] if not F else [(.72,0),(.95,-.014),(1.18,-.026),(1.31,-.014),(1.43,.028),(1.56,.062),(1.70,.040),(1.85,-.012),(2.00,-.050),(2.12,-.036),(2.23,.012),(2.33,.046),(2.46,.022),(2.60,0)]
def pch(K,z):                                                                             # smooth curve through the keys, no overshoot
    x=np.array([k[0] for k in K]); y=np.array([k[1] for k in K]); h=np.diff(x); d=np.diff(y)/h; m=np.zeros(len(x)); 
    for i in range(1,len(x)-1): m[i]=0 if d[i-1]*d[i]<=0 else 2*d[i-1]*d[i]/(d[i-1]+d[i])
    i=np.clip(np.searchsorted(x,z)-1,0,len(h)-1); t=np.clip((z-x[i])/h[i],0,1); return y[i]*(2*t**3-3*t*t+1)+m[i]*h[i]*(t**3-2*t*t+t)+y[i+1]*(-2*t**3+3*t*t)+m[i+1]*h[i]*(t**3-t*t)
AMT=1. if F else .5                                                                      # how much arch: his is half of the first version
def arch(P):
    x,y,z=P[:,0],P[:,1],P[:,2]; ax=np.abs(x); d=pch(KEY,z); up=ss(2.10,2.24,z); wf=.34*(1-up); y1=.13*(1-up)-.02*up
    w=1+(wf-1)*ss(-.13,y1,y); r=.34 if not F else .27; fx=1-ss(r,r+.20,ax); g=lambda u,s:np.exp(-(u/s)**2); bk=1-ss(-.12,-.03,y); k=1 if not F else .8; z0=1.92 if not F else 1.98; zl=1.30 if not F else 1.40
    e=bk*k*(.020*g(ax,.040)*ss(zl,zl+.12,z)*(1-ss(z0+.12,z0+.24,z))-.022*g(ax-.155*k,.060)*g(z-z0,.13)-.008*g(ax-.075*k,.035)*ss(zl,zl+.1,z)*(1-ss(z0-.25,z0-.08,z)))
    Q=P.copy(); Q[:,1]+=(d*w+e)*fx*AMT; return Q
for me in {o.data for o in bodies}: 
    o=next(q for q in bodies if q.data==me); assert (o.matrix_world-Matrix.Identity(4)).to_4x4().median_scale<1e-5 or not RIG
    M=np.array(o.matrix_world); I=np.linalg.inv(M); P=get(me); P=P@M[:3,:3].T+M[:3,3]; P=arch(P); put(me,(P-M[:3,3])@I[:3,:3].T)
# ---------------- 2. the suit surface to hang things on (outer skin only)
if RIG: body=bodies[0]; me=body.data; si=[i for i,m in enumerate(me.materials) if m.name=='HZ_SuitYellow'][0]; PV=get(me); PF=[tuple(p.vertices) for p in me.polygons if p.material_index==si]
else: body=next(o for o in bodies if o.name.startswith('HZ_Suit')); me=body.data; PV=get(me); PF=[tuple(p.vertices) for p in me.polygons]
keep=[]
for f in PF:
    q=PV[list(f)]; c=q.mean(0); n=np.cross(q[1]-q[0],q[2]-q[0]); a=np.array((np.clip(c[0],-.2,.2)*.7,0,min(c[2],1.98)))
    if n@(c-a)>0: keep.append(f)
BV=BVHTree.FromPolygons([V(p) for p in PV],keep)
def near(p): r=BV.find_nearest(p); return r[0],r[1]
def out(p,off):                                                                           # keep a point at least this far off the cloth
    c,n=near(p); d=(p-c).dot(n); return p if d>off or (p-c).length>.12 else c+n*off
def back(x,z): r=BV.ray_cast(V((x,-2,z)),V((0,1,0))); return r[0].y if r[0] else None
K=1. if not F else .88
# ---------------- geometry collector. every point also remembers how it should follow the skeleton
MN=['OX_Green','OX_White','OX_Brass','OX_Red','GM_Hose','HZ_Metal','HZ_Belt','HZ_Rubber']; MI={k:i for i,k in enumerate(MN)}
v_=[];f_=[];m_=[];w_=[]                                                                   # w: 0..1 along tank->head for the hose, -1 = follows the cloth
def add(P,m,close=True,w=0.,ends=(False,False),flip=False):
    b=len(v_); n=len(P[0])
    for i,r in enumerate(P): v_.extend(tuple(p) for p in r); w_.extend([w[i] if isinstance(w,list) else w]*n)
    q=[]
    for k in range(len(P)-1):
        for i in range(n if close else n-1): j=(i+1)%n; q.append((b+k*n+i,b+k*n+j,b+k*n+n+j,b+k*n+n+i))
    if ends[0]: q.append(tuple(range(b+n-1,b-1,-1)))
    if ends[1]: q.append(tuple(range(b+(len(P)-1)*n,b+len(P)*n)))
    f_.extend(q); m_.extend([MI[m]]*len(q))
def basis(d): d=d.normalized(); a=V((0,0,1)) if abs(d.z)<.9 else V((1,0,0)); x=d.cross(a).normalized(); return x,d.cross(x)
def lathe(c,d,pr,m,seg=48,w=0.,caps=(True,True)): d=d.normalized(); x,y=basis(d); add([[c+d*h+(x*math.cos(2*pi*i/seg)+y*math.sin(2*pi*i/seg))*r for i in range(seg)] for h,r in pr],m,True,w,caps)
def rnd(pr,b,n=3):
    P=[np.array(p,float) for p in pr]; o=[P[0]]
    for a,c,d in zip(P,P[1:],P[2:]):
        u,q=a-c,d-c; lu,lv=np.linalg.norm(u),np.linalg.norm(q); k=min(b,lu*.45,lv*.45); p0,p1=c+u/lu*k,c+q/lv*k
        for i in range(n+1): t=i/n; o.append((1-t)**2*p0+2*t*(1-t)*c+t*t*p1)
    o.append(P[-1]); return [tuple(p) for p in o]
def box(c,X,Y,Z,hx,hy,hz,m,b=.004,w=0.):                                                  # bevelled block
    def ring(s,z): 
        o=[]
        for cx,cy,a in((1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)):
            for i in range(4): t=math.radians(a+30*i); o.append(c+X*(cx*(hx-b)+math.cos(t)*b*s if s else cx*(hx-b))+Y*(cy*(hy-b)+math.sin(t)*b*s if s else cy*(hy-b))+Z*z)
        return o
    add([ring(.3,-hz),ring(1,-hz+b*.8),ring(1,hz-b*.8),ring(.3,hz)],m,True,w,(True,True))
def spl(P,n):
    P=[V(p) for p in P]; Q=[P[0]*2-P[1]]+P+[P[-1]*2-P[-2]]; o=[]
    for i in range(1,len(Q)-2):
        a,b,c,d=Q[i-1:i+3]
        for k in range(n): t=k/n; o.append(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return o+[P[-1]]
def even(P,step):
    L=[0]; 
    for a,b in zip(P,P[1:]): L.append(L[-1]+(b-a).length)
    n=max(4,int(L[-1]/step)); o=[]; j=0
    for i in range(n+1):
        t=L[-1]*i/n
        while j<len(P)-2 and L[j+1]<t: j+=1
        o.append(P[j].lerp(P[j+1],(t-L[j])/max(1e-9,L[j+1]-L[j])))
    return o
def tube(P,rad,m,seg=16,w=0.):
    T=[(P[min(i+1,len(P)-1)]-P[max(i-1,0)]).normalized() for i in range(len(P))]; x,_=basis(T[0]); R=[]
    for i,(p,t) in enumerate(zip(P,T)): x=(x-t*x.dot(t)).normalized(); y=t.cross(x); r=rad[i] if isinstance(rad,list) else rad; R.append([p+(x*math.cos(2*pi*k/seg)+y*math.sin(2*pi*k/seg))*r for k in range(seg)])
    add(R,m,True,w,(True,True))
# ---------------- 3. tank, sitting against the upper back
r=.080*K; H=.46*K; zc=1.87 if not F else 1.90; tilt=math.radians(11.5 if not F else 10.5); X=V((1,0,0)); U=V((0,-math.sin(tilt),math.cos(tilt))); N=V((0,-math.cos(tilt),-math.sin(tilt)))  # U up the tank, N away from the back
# slide the plate in until it just touches the furthest-out part of the back
hw,hh=.092*K,.215*K; best=-9
for i in range(-6,7):
    for j in range(-10,11):
        x=hw*i/6; o=V((x,0,zc))+U*(hh*j/10); y=back(x,o.z)
        if y is not None: best=max(best,(V((x,y,o.z))-V((0,0,zc))).dot(N))
PL=V((0,0,zc))+N*(best+.012)                                                              # centre of the plate's inner face
pt_=.016; C=PL+N*(pt_+.012+r)                                                             # middle of the tank
P=[]                                                                                      # cushion: hugs the cloth on one side, flat plate on the other
nx,nz=14,28
def cpt(i,j,t):
    x=hw*(2*i/nx-1); u=hh*(2*j/nz-1); f=PL+X*x+U*u; y=back(f.x,f.z); g=V((f.x,(y if y is not None else f.y)+.012,f.z)); return f if t else g
for t,wt in((0,-1.),(1,0.)): add([[cpt(i,j,t) for i in range(nx+1)] for j in range(nz+1)],'HZ_Belt',False,wt)
edge=[(i,0) for i in range(nx)]+[(nx,j) for j in range(nz)]+[(i,nz) for i in range(nx,0,-1)]+[(0,j) for j in range(nz,0,-1)]
b=len(v_); 
for t in range(5): 
    q=t/4; add_=[]
    for i,j in edge: a_,b2=cpt(i,j,0),cpt(i,j,1); p=a_.lerp(b2,q); o=X*(2*i/nx-1)+U*(2*j/nz-1); add_.append(p+o*(.010*math.sin(pi*q)))
    v_.extend(tuple(p) for p in add_); w_.extend([-(1-q) if q<1 else 0.]*len(add_))
n=len(edge); q=[(b+k*n+i,b+k*n+(i+1)%n,b+k*n+n+(i+1)%n,b+k*n+n+i) for k in range(4) for i in range(n)]; f_+=q; m_+=[MI['HZ_Belt']]*len(q)
box(PL+N*pt_*.5,X,U,N,hw+.004,hh+.004,pt_*.5+.002,'HZ_Metal',.006)                          # steel backplate
for sx in(-1,1):                                                                          # bolts
    for su in(-1,1): lathe(PL+X*sx*(hw-.014)+U*su*(hh-.016)+N*pt_,N,rnd([(0,.007),(.006,.007),(.006,.001)],.002),'HZ_Metal',6)
Z0=-H/2; dome=lambda a,b,h,k:[(a+(h)*math.sin(pi/2*i/k),b*math.cos(pi/2*i/k)) for i in range(k+1)]
foot=rnd([(Z0-.012,r*.60),(Z0-.012,r*.72),(Z0+.012,r*.80)],.004)
lathe(C,U,foot,'HZ_Rubber',64)
bot=[(Z0+.035-.035*math.sin(pi/2*i/9),r*math.cos(pi/2*i/9)*.999+.0005) for i in range(9,-1,-1)]; z1=H/2-.075*K; body_=bot+[(Z0+.06,r),(z1-.052,r)]
lathe(C,U,body_,'OX_Green',72)
lathe(C,U,rnd([(z1-.054,r-.002),(z1-.054,r+.0012),(z1-.016,r+.0012),(z1-.016,r-.002)],.0008,2),'OX_White',72,caps=(False,False))   # painted ring
sh=[(z1-.018,r)]+[(z1+(.075*K)*math.sin(pi/2*i/12),.026*K+(r-.026*K)*math.cos(pi/2*i/12)**.85) for i in range(13)]
lathe(C,U,sh,'OX_Green',72)
for u in(-.115*K,.060*K):                                                                  # clamp bands, with ears bolted to the plate
    lathe(C+U*u,U,rnd([(-.013,r-.003),(-.013,r+.0045),(-.010,r+.0060),(.010,r+.0060),(.013,r+.0045),(.013,r-.003)],.0015,2),'HZ_Metal',72,caps=(False,False))
    for sx in(-1,1): box(C+U*u+X*sx*(r+.001)-N*(r*.5+.004),X,U,N,.006,.013,r*.5+.008,'HZ_Metal',.002)
    box(C+U*u+N*(r+.011),X,U,N,.013,.009,.008,'HZ_Metal',.002); lathe(C+U*u+N*(r+.012)-X*.024,X,rnd([(0,.0045),(.048,.0045)],.001),'OX_Brass',12)
top=C+U*(H/2)                                                                             # valve
lathe(top,U,rnd([(-.012,.027*K),(.004,.027*K),(.004,.022*K),(.016,.022*K),(.016,.017*K),(.034*K,.017*K)],.002),'OX_Brass',32)
vb=top+U*.050*K; box(vb,X,N,U,.026*K,.020*K,.021*K,'OX_Brass',.005); lathe(vb+U*.02*K,U,rnd([(0,.013*K),(.014*K,.013*K),(.014*K,.006*K),(.020*K,.006*K)],.002),'HZ_Metal',6)
lathe(vb-X*.024*K,-X,rnd([(0,.012*K),(.012*K,.012*K),(.012*K,.007*K),(.022*K,.007*K)],.002),'OX_Brass',20)       # handwheel
hwc=vb-X*.052*K; seg=96; wr=.027*K
pr=rnd([(-.008*K,.004),(-.008*K,.80),(-.008*K,1),(.008*K,1),(.008*K,.80),(.008*K,.004)],.002); x_,y_=basis(-X)
add([[hwc-X*h+(x_*math.cos(2*pi*i/seg)+y_*math.sin(2*pi*i/seg))*(wr*rr*(1+(.075*math.cos(8*2*pi*i/seg) if rr>.7 else 0))) for i in range(seg)] for h,rr in pr],'OX_Red',True,0.,(True,True))
rg=vb+N*.030*K; lathe(rg-N*.012*K,N,rnd([(0,.012*K),(.016*K,.012*K),(.016*K,.024*K),(.020*K,.026*K),(.040*K,.026*K),(.044*K,.022*K),(.050*K,.012*K),(.052*K,.001)],.0025),'HZ_Metal',40)  # regulator
gd=(N*.55+U*.62-X*.55).normalized(); gc=vb+U*.012*K-X*.012*K+N*.018*K; lathe(gc,gd,[(0,.005*K),(.030*K,.005*K)],'OX_Brass',12); g0=gc+gd*.030*K   # pressure gauge
lathe(g0,gd,rnd([(0,.010*K),(.002,.0225*K),(.014*K,.0235*K),(.017*K,.0235*K),(.017*K,.0195*K),(.0145*K,.0190*K)],.0015),'HZ_Metal',40); lathe(g0+gd*.0146*K,gd,[(0,.0195*K),(.0004,.0193*K)],'OX_White',40)
gx,gy=basis(gd); face=g0+gd*.0156*K
for i in range(9): a=math.radians(-40+i*32.5); d=gx*math.cos(a)+gy*math.sin(a); box(face+d*.0155*K,d,gd.cross(d),gd,.0022*K,.0006*K,.0003*K,'HZ_Rubber' if i<7 else 'OX_Red',.0002)
a=math.radians(118); d=gx*math.cos(a)+gy*math.sin(a); box(face+d*.005*K+gd*.0006,d,gd.cross(d),gd,.0085*K,.0008*K,.0004*K,'OX_Red',.0002); lathe(face,gd,[(0,.002*K),(.0014,.002*K)],'HZ_Rubber',12)
# "O2" and a small label wrapped round the tank
def wrap(P2,Q,u0,m,lift=.0010):                                                          # P2: across, up
    b=len(v_); 
    for a,h in P2: t=a/r; v_.append(tuple(C+U*(u0+h)+(X*math.sin(t)+N*math.cos(t))*(r+lift))); w_.append(0.)
    f_.extend(tuple(b+i for i in q) for q in Q); m_.extend([MI[m]]*len(Q))
def text(s,size):
    cu=bpy.data.curves.new('t','FONT'); cu.body=s; cu.size=size; cu.align_x='CENTER'; cu.align_y='CENTER'; cu.resolution_u=8; o=bpy.data.objects.new('t',cu); sc.collection.objects.link(o); vl.update(); me=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); bpy.data.objects.remove(o); bm=bmesh.new(); bm.from_mesh(me)
    for _ in range(6):
        bmesh.ops.triangulate(bm,faces=bm.faces); E=[e for e in bm.edges if e.calc_length()>.016]
        if not E: break
        bmesh.ops.subdivide_edges(bm,edges=E,cuts=1)
    bmesh.ops.triangulate(bm,faces=bm.faces); bm.verts.index_update(); o=[(v.co.x,v.co.y) for v in bm.verts],[tuple(v.index for v in f.verts) for f in bm.faces]; bm.free(); return o
P1,Q1=text('O',.085*K); P2,Q2=text('2',.050*K); wrap([(a-.014*K,h) for a,h in P1],Q1,-.020*K,'OX_White'); wrap([(a+.034*K,h-.026*K) for a,h in P2],Q2,-.020*K,'OX_White')
P3,Q3=text('OXYGEN',.024*K); wrap(P3,Q3,-.168*K,'OX_White')
# ---------------- 4. hose, over the right shoulder to the port on the mask
src=next((o for o in bodies if o.name.startswith('GM_Ports')),None)
if src: M=np.array(src.matrix_world); q=get(src.data)@M[:3,:3].T+M[:3,3]; q=q[q[:,0]>.06]; port=V(q.mean(0)); 
else: port=V((.118,.128,2.452)) if not F else V((.105,.118,2.488))
print('## port',tuple(round(c,3) for c in port)); PORT=port
pn=V((.80,.42,-.42)).normalized(); e=port+pn*.055
hs=rg+X*.022*K+N*.012*K
sx,sz=(.205,2.24) if not F else (.150,2.27)
G=[hs,hs+X*.045*K+U*.004,V((sx*.82,hs.y*.80,sz-.03)),V((sx,-.13,sz+.02)),V((sx*1.10,.02,sz+.035)),V((sx*1.12,.135,sz+.035)),V((e.x+.06,e.y+.045,(e.z+sz)/2+.01)),e+pn*.03,port+pn*.012]
hr=.0165*K; H_=even(spl(G,14),.006)
for _ in range(260):
    Q=H_[:]
    for i in range(3,len(H_)-6): Q[i]=H_[i]*.5+(H_[i-1]+H_[i+1])*.25; Q[i]=out(Q[i],hr*1.25+.006)
    H_=Q
H_=even(H_,.0026); n=len(H_); L=n-1; hw_=[float(ss(.40,.93,i/L)) for i in range(n)]
rad=[hr*(1+.13*(.5+.5*math.cos(2*pi*i/4.0))) if 8<i<L-10 else hr*1.18 for i in range(n)]
tube(H_,rad,'GM_Hose',18,hw_)
t0=(H_[1]-H_[0]).normalized(); lathe(H_[0]-t0*.012,t0,rnd([(0,.012*K),(.004,.0235*K),(.026,.0235*K),(.030,.019*K)],.002),'HZ_Metal',24)
t1=(H_[-2]-H_[-1]).normalized(); lathe(H_[-1]-t1*.012,t1,rnd([(0,.020*K),(.002,.0265*K),(.030,.0265*K),(.034,.021*K)],.002),'GM_Hose',28,1.)
# ---------------- 5. harness straps, laid on the cloth and pulled snug
def strap(G,hwid=.021,th=.0085,m='HZ_Belt',it=70,fix=2,step=.013,wt=-1.):
    P=even(spl(G,12),step)
    for _ in range(it):
        Q=P[:]
        for i in range(fix,len(P)-fix): Q[i]=out(P[i]*.4+(P[i-1]+P[i+1])*.3,.006)
        P=Q
    NN=[near(p)[1] for p in P]
    for _ in range(12): NN=[((NN[max(i-1,0)]+NN[i]*2+NN[min(i+1,len(P)-1)])/4).normalized() for i in range(len(P))]
    R=[]
    for i,p in enumerate(P):
        t=(P[min(i+1,len(P)-1)]-P[max(i-1,0)]).normalized(); nn=(NN[i]-t*NN[i].dot(t)).normalized(); s=t.cross(nn); bt=[out(p+s*hwid*k,.004) for k in(-1,-.5,0,.5,1)]
        # keep the band itself smooth across its width
        R.append([bt[0]-nn*.004]+[bt[0]+nn*th*.75]+[q+nn*th for q in(bt[0].lerp(bt[1],.35),bt[1],bt[2],bt[3],bt[4].lerp(bt[3],.35))]+[bt[4]+nn*th*.75]+[bt[4]-nn*.004,bt[2]-nn*.004])
    for _ in range(2): R=[R[0]]+[[(a+b*2+c)/4 for a,b,c in zip(*R[i-1:i+2])] for i in range(1,len(R)-1)]+[R[-1]]
    add(R,m,True,wt,(True,True)); return P,NN
def buckle(P,N_,i,w=.030,h=.022):
    p=P[i]; t=(P[i+1]-P[i-1]).normalized(); n=(N_[i]-t*N_[i].dot(t)).normalized(); s=t.cross(n); c=p+n*.013
    for a,b_,hx,hy in((s*(w-.003),0,.0035,h),(s*-(w-.003),0,.0035,h),(t*(h-.003),0,w,.0035),(t*-(h-.003),0,w,.0035),(t*0,0,w,.003)): box(c+a,s,t,n,hx,hy,.0042,'HZ_Metal',.0018,-1.)
kx=1 if not F else .74
for s in(-1,1):
    tp=PL+U*(hh-.02)+X*s*.060*K-N*.002; bt=PL-U*(hh-.035)+X*s*(hw-.01)-N*.002
    zt_,zf,zs=(2.17,1.97,1.62) if not F else (2.20,2.03,1.70)
    G=[tp,V((s*.125*kx,-.24 if not F else -.20,zt_-.03)),V((s*.190*kx,-.08,zt_+.09)),V((s*.215*kx,.06,zt_+.05)),V((s*.215*kx,.20,zf)),V((s*.250*kx,.19,zf-.18)),V((s*.310*kx,.09,zs+.02)),V((s*.330*kx,-.03,zs-.03)),V((s*.240*kx,-.17 if not F else -.13,zs-.02)),bt]
    P,Nn=strap(G,.021*(.9 if F else 1)); n=len(P); zi=min(range(n//4,3*n//4),key=lambda i:abs(P[i].z-(zf-.10))+(0 if P[i].y>0 else 9)); buckle(P,Nn,zi)
    if s>0: SA=(P,Nn)
    else: SB=(P,Nn)
zz=2.045 if not F else 2.135                                                               # chest strap between them
f=lambda S_: min((p for p in S_[0] if p.y>0),key=lambda p:abs(p.z-zz))
a,b=f(SA),f(SB); P,Nn=strap([a,a.lerp(b,.25)+V((0,.05,0)),a.lerp(b,.5)+V((0,.06,0)),a.lerp(b,.75)+V((0,.05,0)),b],.013,.0085,it=90,fix=1); buckle(P,Nn,len(P)//2,.021,.022)
# ---------------- 6. build the mesh
def mat(n,c,ro,me=0.):
    m=bpy.data.materials.get(n)
    if m: return m
    m=bpy.data.materials.new(n); m.use_nodes=True; b=next(x for x in m.node_tree.nodes if x.type=='BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value=(*c,1); b.inputs['Roughness'].default_value=ro; b.inputs['Metallic'].default_value=me; m.diffuse_color=(*c,1); return m
MATS=dict(OX_Green=((.018,.105,.050),.36,0.),OX_White=((.62,.62,.58),.45,0.),OX_Brass=((.46,.30,.10),.32,.9),OX_Red=((.42,.018,.014),.42,0.),GM_Hose=((.012,.012,.0125),.5,0.),HZ_Metal=((.1,.1,.1),.35,.8),HZ_Belt=((.011,.011,.0115),.62,0.),HZ_Rubber=((.012,.0115,.012),.36,0.))
me=bpy.data.meshes.new('OX_Tank'); a=np.array(v_); a[:,2]+=OFF; me.from_pydata([tuple(p) for p in a*S],[],f_)
for k in MN: me.materials.append(mat(k,*MATS[k]))
me.polygons.foreach_set('material_index',m_); at=me.attributes.new('w','FLOAT','POINT'); at.data.foreach_set('value',w_)
bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.dissolve_degenerate(bm,dist=1e-7,edges=bm.edges)
# each closed piece faces outwards; open sheets were made the right way round below
bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4]); bm.to_mesh(me); bm.free()
me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(38)); uv=me.uv_layers.new(name='UVMap'); 
co=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); li=np.empty(len(me.loops),np.int32); me.loops.foreach_get('vertex_index',li); uv.data.foreach_set('uv',(co[li][:,[0,2]]%1.).astype(np.float32).ravel())
o=bpy.data.objects.new('OX_Tank'+('_F' if F else ''),me); assert not np.isnan(co).any()
print('## tank tris',sum(len(p.vertices)-2 for p in me.polygons),'plate gap',round(best,3),'hose pts',n)
if not RIG:
    body.users_collection[0].objects.link(o); o.parent=body; o.matrix_parent_inverse=body.matrix_world.inverted()
else:
    sc.collection.objects.link(o); ar=next(q for q in bpy.data.objects if q.type=='ARMATURE'); bd=body; W=np.empty(len(me.vertices),np.float32); me.attributes['w'].data.foreach_get('value',W); bn=[g.name for g in bd.vertex_groups]
    idx=sorted({i for f in keep for i in f}); kd=KDTree(len(idx)); sv=bd.data.vertices
    for i in idx: kd.insert(sv[i].co,i)
    kd.balance(); vg={k:o.vertex_groups.new(name=k) for k in bn}
    for i,v in enumerate(me.vertices):
        t=float(W[i]); d={}
        if t<0:
            r_=kd.find_n(v.co,6); s=sum(1/(q[2]+.002)**2 for q in r_)
            for q in r_:
                for g in sv[q[1]].groups: k=bn[g.group]; d[k]=d.get(k,0)+g.weight/(q[2]+.002)**2/s*(-t)
            d['spine_03']=d.get('spine_03',0)+(1+t)
        elif t==0: d['spine_03']=1.
        else: d['spine_03']=(1-t)**2; d['neck_01']=2*t*(1-t); d['head']=t*t
        d=dict(sorted(d.items(),key=lambda x:-x[1])[:8]); s=sum(d.values())
        for k,x in d.items():
            if x/s>.003: vg[k].add([i],x/s,'REPLACE')
    me.attributes.remove(me.attributes['w']); bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bd.select_set(True); vl.objects.active=bd; bpy.ops.object.join(); print('## joined',len(bd.data.vertices),'tris',sum(len(p.vertices)-2 for p in bd.data.polygons),[m.name for m in bd.data.materials])
if not RIG and 'w' in me.attributes: me.attributes.remove(me.attributes['w'])
bpy.ops.wm.save_as_mainfile(filepath=OUT,compress=True)
print('## SAVED',OUT,flush=True)
