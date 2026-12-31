"""Builds the twig hut, the map table and every stone piece. Run: python 12_hut_model.py OUTDIR   (needs bpy, or blender --background --python)
Units are metres, Z up. Origin is where the player stands; the door is towards -Y, the table towards +Y."""
import bpy, numpy as np, math, sys, os, json
OUT=sys.argv[-1]; os.makedirs(OUT,exist_ok=True); R=np.random.default_rng(77); U=R.uniform
CELL=.06; N=31; TY=1.85; TZ=.82		# map scale, table centre, table top
W,Y0,Y1,EAVE,RIDGE=2.2,-1.40,3.50,2.12,3.36; DOOR=.80

class Mesh:
    def __init__(s): s.v=[];s.f=[];s.c=[];s.uv=[];s.m=[];s.n=0;s.mats=[]
    def add(s,v,f,c,uv,mat):
        if mat not in s.mats: s.mats.append(mat)
        v=np.asarray(v,float); f=np.asarray(f,int)
        if not len(f): return
        s.v.append(v); s.f.append(f+s.n); s.c.append(np.broadcast_to(np.asarray(c,float),(len(v),3))); s.uv.append(np.asarray(uv,float)); s.m.append((s.mats.index(mat),len(f))); s.n+=len(v)
    def build(s,name,warp=None):
        v=np.concatenate(s.v); v=warp(v) if warp else v; c=np.concatenate(s.c); uv=np.concatenate(s.uv)
        me=bpy.data.meshes.new(name); me.from_pydata(v.tolist(),[],[q for f in s.f for q in f.tolist()])
        for m in s.mats: me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
        me.polygons.foreach_set('material_index',np.concatenate([np.full(k,i,np.int32) for i,k in s.m])); me.polygons.foreach_set('use_smooth',np.ones(len(me.polygons),bool))
        li=np.empty(len(me.loops),np.int32); me.loops.foreach_get('vertex_index',li); me.uv_layers.new(name='UVMap').data.foreach_set('uv',uv[li].ravel().astype(np.float32))
        a=me.color_attributes.new('Col','FLOAT_COLOR','POINT'); q=np.ones((len(v),4),np.float32); q[:,:3]=np.sqrt(np.clip(c,0,1)); a.data.foreach_set('color',q.ravel()); me.color_attributes.active_color=a
        me.update(); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); return o

BARK=np.array([(.115,.075,.045),(.155,.105,.065),(.085,.060,.042),(.20,.150,.100),(.13,.115,.090),(.17,.095,.055)])
def bark(): return BARK[R.integers(len(BARK))]*U(.75,1.25)
def nrm(v): return v/(np.linalg.norm(v)+1e-9)
def tube(M,p,r,sides=6,col=None,mat='M_HutTwig',rough=.12,cap=True):
    p=np.asarray(p,float); n=len(p); r=np.broadcast_to(np.asarray(r,float),(n,)).copy(); t=np.gradient(p,axis=0); t/=np.linalg.norm(t,axis=1,keepdims=True)+1e-9
    a=np.cross(t[0],[0,0,1.]); a=nrm(np.cross(t[0],[1.,0,0]) if np.linalg.norm(a)<.2 else a); A=[a]
    for i in range(1,n): A.append(nrm(A[-1]-t[i]*(A[-1]@t[i])))
    A=np.array(A); B=np.cross(t,A); col=bark() if col is None else np.asarray(col,float); ang=np.linspace(0,2*np.pi,sides+1)
    rr=r[:,None]*(1+rough*U(-1,1,(n,sides+1))); rr[:,-1]=rr[:,0]; v=p[:,None]+rr[...,None]*(np.cos(ang)[None,:,None]*A[:,None]+np.sin(ang)[None,:,None]*B[:,None])
    s=np.concatenate([[0],np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]); vv=s/(max(r.mean(),.004)*13.8)+U(0,9); uv=np.stack(np.broadcast_arrays(ang[None]/(2*np.pi),vv[:,None]),-1).reshape(-1,2)
    i,j=np.meshgrid(np.arange(n-1),np.arange(sides),indexing='ij'); q=(i*(sides+1)+j).ravel(); f=np.stack([q,q+1,q+sides+2,q+sides+1],1)
    M.add(v.reshape(-1,3),f,np.repeat(col[None]*(1+.18*U(-1,1,(n,1))),sides+1,0),uv,mat)
    if cap:		# pale snapped ends
        k=np.arange(sides)
        for e,o in((0,1),(n-1,-1)):
            c0=p[e]-t[e]*o*r[e]*.35; f3=np.stack([k+1,k,np.full(sides,sides+1)],1); f3=f3 if o==1 else f3[:,[1,0,2]]
            M.add(np.vstack([v[e],c0]),f3,np.array([.34,.25,.15])*U(.7,1.1),np.full((sides+2,2),.5),mat)
def path(a,b,n=8,wob=.03):
    a,b=np.array(a,float),np.array(b,float); t=np.linspace(0,1,n)[:,None]; d=np.cumsum(U(-1,1,(n,3)),0); d-=d[0]+(d[-1]-d[0])*t; return a+(b-a)*t+d*wob*np.linalg.norm(b-a)/3
def stick(M,a,b,r0,r1=None,n=8,wob=.03,sides=7,col=None,twiglets=0,**k):
    p=path(a,b,n,wob); r1=r0*.7 if r1 is None else r1; col=bark() if col is None else col; tube(M,p,np.linspace(r0,r1,n),sides,col,**k)
    for _ in range(twiglets):
        i=R.integers(1,n-1); d=nrm(nrm(p[i+1]-p[i])+U(-1,1,3)*.8); tube(M,path(p[i],p[i]+d*U(.05,.16),4,.05),np.linspace(r0*.4,r0*.16,4),5,col)
CORD=(.30,.235,.14)
def rope(M,c,ax,rad,turns=4,th=.005,col=CORD):
    ax=nrm(np.array(ax,float)); a=nrm(np.cross(ax,[.3,.5,.81])); b=np.cross(ax,a); t=np.linspace(0,turns*2*np.pi,turns*9)
    tube(M,np.array(c,float)+rad*(np.cos(t)[:,None]*a+np.sin(t)[:,None]*b)+ax*((t/(2*np.pi)-turns/2)*th*1.9)[:,None],th,5,col,cap=False)
def snoise(p,f,seed=0):
    g=np.random.default_rng(seed); o=np.zeros(len(p))
    for _ in range(6): k=nrm(g.normal(size=3))*f*g.uniform(.6,1.5); o+=np.sin(p@k+g.uniform(0,6.28))
    return o/3.
def grid(n1,n2):
    i,j=np.meshgrid(np.arange(n1-1),np.arange(n2-1),indexing='ij'); k=(i*n2+j).ravel(); return np.stack([k,k+n2,k+n2+1,k+1],1)
def rock(M,c,s,mat='M_MapStone',col=(.30,.29,.27),sub=2,jag=.16,rot=0.,seed=None,flat=0.):
    """lumpy stone from a subdivided cube. flat 0 round, 1 square"""
    g=2**sub; vs=[];fs=[];idx={}
    def vi(q):
        k=tuple(np.round(q,5))
        if k not in idx: idx[k]=len(vs); vs.append(q)
        return idx[k]
    for ax in range(3):
        for sg in(-1,1):
            for i in range(g):
                for j in range(g):
                    qs=[]
                    for a,b in((i,j),(i+1,j),(i+1,j+1),(i,j+1)): q=np.zeros(3); q[ax]=sg; q[(ax+1)%3]=2*a/g-1; q[(ax+2)%3]=2*b/g-1; qs.append(vi(q))
                    fs.append(qs if sg>0 else qs[::-1])
    v=np.array(vs); seed=int(R.integers(1<<30)) if seed is None else seed; ball=v/np.linalg.norm(v,axis=1,keepdims=True); v=v*flat+ball*(1-flat)*1.1
    v=v*(1+jag*snoise(v,2.3,seed)[:,None]+jag*.45*snoise(v,5.5,seed+1)[:,None])*np.array(s)*.5; cc=np.array(col)*(1+.22*snoise(v/max(s),7,seed+2)[:,None]+.10*np.random.default_rng(seed).uniform(-1,1,(len(v),1)))
    ca,sa=math.cos(rot),math.sin(rot); v=v@np.array([[ca,sa,0],[-sa,ca,0],[0,0,1]])+np.array(c); M.add(v,np.array(fs),cc,np.stack([v[:,0]+v[:,2]*.6,v[:,1]+v[:,2]*.8],1)*6,mat)
LEAF=[(.10,.055,.018),(.16,.085,.022),(.07,.045,.020),(.055,.070,.018),(.13,.10,.03)]
def leaf(M,p,size,n=None):
    p=np.array(p,float); n=nrm(np.array(n if n is not None else [U(-.6,.6),U(-.6,.6),1.])); a=nrm(np.cross(n,U(-1,1,3))); b=np.cross(n,a)
    v=np.array([p-a*size,p+b*size*.38+n*size*.12,p+a*size,p-b*size*.38+n*size*.12,p-n*size*.05]); M.add(v,np.array([[1,0,4],[2,1,4],[3,2,4],[0,3,4]]),np.array(LEAF[R.integers(5)])*U(.6,1.3),np.zeros((5,2)),'M_HutLeaf')

# ------------------------------------------------------------------ hut
def roofz(x): return EAVE+(RIDGE-EAVE)*(1-abs(x)/W)
def wattle(M,a,b,h,top=None,door=None):
    """woven panel between two corners, h high or up to top(x) for a gable. The doorway stays open."""
    a,b=np.array(a,float),np.array(b,float); L=np.linalg.norm(b-a); d=(b-a)/L; nr=np.array([d[1],-d[0]]); k=max(2,round(L/.37)); step=L/k; X=lambda s:a[0]+d[0]*s
    H=(lambda s:top(X(s))) if top else (lambda s:h); shut=lambda s,z:door is not None and abs(X(s))<door and z<2.27
    for i in range(k+1):
        s=i*step; z1=H(s)+U(.02,.09); z0=2.22 if shut(s,1.) else -.12
        if z1-z0>.15: q=a+d*s; stick(M,[*q,z0],[*(q+U(-.02,.02,2)),z1],U(.019,.026),U(.013,.018),9,.012,7)
    z=.03; row=0; hi=max(H(s) for s in np.linspace(0,L,41))
    while z<hi:
        s=-U(0,.8)
        while s<L:
            e=s+U(1.1,2.3); runs=[]
            for t in np.arange(max(s,-.05),min(e,L+.05)+.001,step/4):
                if z<H(np.clip(t,0,L))-.01 and not shut(t,z):
                    if runs and t-runs[-1][-1]<step/3: runs[-1].append(t)
                    else: runs.append([t])
            for q in runs:
                if len(q)<4: continue
                t=np.array(q); off=.027*np.cos(np.pi*t/step+np.pi*(row%2)); P=np.empty((len(t),3)); P[:,:2]=a+np.outer(t,d)+np.outer(off,nr)+U(-.003,.003,(len(t),2)); P[:,2]=z+U(-.006,.006)+.007*np.sin(t*U(1.5,3)+U(0,6)); P[:,2]+=.010*snoise(P,2.1,row%7); r=U(.0095,.0175); tube(M,P,np.linspace(r,r*U(.5,.9),len(t)),6)
                if U()<.35 and not(door and abs(P[-1,0])<1.05): dd=np.array([*(d*U(-.2,1)+nr*U(-1,1)),U(-.3,.6)]); tube(M,path(P[-1],P[-1]+dd*U(.05,.17),4,.04),np.linspace(r*.5,r*.2,4),5)
            s=e-U(.05,.2)
        z+=U(.0225,.030); row+=1
def daub(M,a,b,z1,out,cover,seed,door=None,top=None):
    """mud pushed into the weave from inside, broken away in places, with straw in it"""
    a,b=np.array(a,float),np.array(b,float); L=np.linalg.norm(b-a); d=(b-a)/L; nx,nz=int(L/.035),int(z1/.035); s,z=np.meshgrid(np.linspace(0,L,nx),np.linspace(0,z1,nz),indexing='ij'); s,z=s.ravel(),z.ravel(); q=np.stack([s,z,s*0],1)
    m=snoise(q,3.2,seed)*.6+snoise(q,8,seed+1)*.3+snoise(q,23,seed+4)*.12+cover-z/z1*1.5; X=a[0]+d[0]*s
    if door: m[np.abs(X)<door+.05]=-1
    if top: m[z>np.array([top(x) for x in X])-.06]=-1
    o=np.array(out,float); th=np.clip(m*.09,-.02,.026)+.006*snoise(q,17,seed+2); v=np.empty((len(q),3)); v[:,:2]=a+np.outer(s,d)+np.outer(th-.004,o); v[:,2]=z; f=grid(nx,nz); f=f[(m[f]>-.02).sum(1)>=3]
    if np.cross([*d,0],[0,0,1])@[*o,0]<0: f=f[:,::-1]
    M.add(v,f,np.array([.105,.075,.050])*(1+.25*snoise(q,6,seed+3)[:,None]),np.stack([s,z],1)*1.1,'M_HutMud')
    for _ in range(int(L*z1*26)):
        r=R.integers(len(q))
        if m[r]>.1: p=v[r]+[*(o*.004),0]; e=p+[*(d*U(-.07,.07)),U(-.05,.05)]; tube(M,[p,(p+e)/2+[*(o*.004),0],e],.0014,3,(.42,.32,.15),cap=False)
def hut():
    M=Mesh(); c=[(-W,Y0),(W,Y0),(W,Y1),(-W,Y1)]
    for x,y in c:
        stick(M,[x,y,-.15],[x*.995,y,EAVE+.10],.062,.048,10,.010,10,twiglets=3)
        for s in(-1,1): stick(M,[x,y,EAVE-.02],[x+s*.09,y+U(-.03,.03),EAVE+.17],.034,.022,4,.03,7)		# forked top
    for s in(-1,1): stick(M,[s*(DOOR+.03),Y0,-.15],[s*(DOOR+.04),Y0,2.36],.050,.042,10,.010,9); rope(M,[s*(DOOR+.04),Y0-.01,2.31],[.2,.1,1],.068,6,.006)
    stick(M,[-1.08,Y0-.02,2.30],[1.06,Y0-.02,2.335],.046,.040,9,.010,9,twiglets=2); up=lambda x:roofz(x)-.05
    wattle(M,c[0],c[1],0,up,DOOR); wattle(M,c[3],c[2],0,up); wattle(M,c[0],c[3],EAVE); wattle(M,c[1],c[2],EAVE)
    daub(M,c[3],c[2],1.75,(0,-1),1.0,5,top=roofz); daub(M,c[0],c[3],1.6,(1,0),.85,15); daub(M,c[1],c[2],1.5,(-1,0),.75,25); daub(M,c[0],c[1],1.5,(0,1),.8,35,door=DOOR)
    # frame: plates, ridge, rafters, purlins
    for x in(-W,W): stick(M,[x,Y0-.32,EAVE+.09],[x,Y1+.24,EAVE+.09],.046,.040,14,.006,9,twiglets=3)
    stick(M,[0,Y0-.45,RIDGE],[0,Y1+.28,RIDGE+.02],.056,.048,14,.005,10,twiglets=2)
    for y,z in((Y0+.02,2.32),(Y1-.02,-.1)): stick(M,[0,y,z],[0,y,RIDGE],.045,.036,8,.008,8)
    G=lambda x:EAVE+(RIDGE-EAVE)*(1-x/W); ys=np.linspace(Y0-.12,Y1+.06,9)
    for y in ys:
        for s in(-1,1): stick(M,[s*-.10,y+U(-.03,.03),RIDGE+.14],[s*(W+.34),y+U(-.04,.04),G(W+.34)+.10],.034,.024,11,.008,8)
        rope(M,[0,y,RIDGE+.06],[0,1,.1],.085,4,.006)
    for y in(ys[2],ys[7]):		# tie beams, clear of the map camera
        stick(M,[-W-.12,y,EAVE+.03],[W+.12,y,EAVE+.03],.040,.034,12,.006,9)
        for x in(-W,W): rope(M,[x,y,EAVE+.06],[1,0,.15],.075,6,.006)
    for x in np.arange(.22,W+.3,.24):
        for s in(-1,1): stick(M,[s*x,Y0-.36,G(x)+.125],[s*x,Y1+.24,G(x)+.125],U(.014,.021),U(.011,.016),13,.007,6)
    for s in(-1,1):
        # turf skin so it is dark inside, then brushwood in courses, then leaves and moss
        n1,n2=46,80; u,y=np.meshgrid(np.linspace(-.06,W+.36,n1),np.linspace(Y0-.36,Y1+.25,n2),indexing='ij'); u,y=u.ravel(),y.ravel(); q=np.stack([u*s,y,u*0],1); v=np.stack([u*s,y,G(u)+.165+.022*snoise(q,5,9)+.012*snoise(q,15,8)],1); f=grid(n1,n2); f=f if s>0 else f[:,::-1]; col=np.array([.045,.034,.022])*(1+.3*snoise(q,9,3)[:,None]); uv=np.stack([u,y],1)
        M.add(v,f,col,uv,'M_HutMud'); M.add(v-[0,0,.012],f[:,::-1],col*.8,uv,'M_HutMud')
        for course in range(5):
            for _ in range(255):
                xb=W+.44-course*.52+U(-.10,.09); xa=max(xb-U(.55,.95),-.12); y0=U(Y0-.42,Y1+.30); lift=.19+U(0,.055); r=U(.0045,.0105); P=path([s*xa,y0,G(xa)+lift+.05],[s*xb,y0+U(-.16,.16),G(xb)+lift],6,.035); tube(M,P,np.linspace(r,r*.45,6),5,bark()*U(.6,1.25),cap=U()<.4)
                if U()<.45: tube(M,path(P[3],P[3]+[s*U(.05,.2),U(-.14,.14),U(-.08,.04)],4,.06),np.linspace(r*.5,r*.2,4),4,cap=False)
        for _ in range(900): x=U(0,W+.4); leaf(M,[s*x,U(Y0-.4,Y1+.28),G(x)+U(.19,.27)],U(.022,.05),[s*.5+U(-.5,.5),U(-.5,.5),1.])
        for x in(.32,1.25,2.15): stick(M,[s*x,Y0-.44,G(x)+.275],[s*x,Y1+.30,G(x)+.275],.020,.016,14,.006,7,twiglets=4)	# poles holding it down
    for y in np.arange(Y0-.4,Y1+.3,.055):
        for s in(-1,1): tube(M,path([s*U(.25,.42),y+U(-.05,.05),RIDGE+.02+U(0,.05)],[0,y,RIDGE+.27],4,.03),U(.005,.010),5,cap=False)
    for _ in range(70): x=U(.1,W+.3); rock(M,[R.choice([-1,1])*x,U(Y0-.3,Y1+.2),G(x)+.20],(U(.10,.24),U(.10,.24),U(.05,.09)),'M_HutLeaf',(.040,.062,.016),2,.22)
    # brush banked against the outside foot
    for _ in range(260):
        k=R.integers(3); y=U(Y0,Y1); s=-1 if k==0 else 1
        if k<2: p=[s*(W+U(.05,.30)),y,U(0,.06)]; e=[s*(W+U(.02,.09)),y+U(-.35,.35),U(.25,.85)]
        else: s=R.choice([-1,1]); x=U(1.08,W+.2); p=[s*x,Y0-U(.05,.28),U(0,.06)]; e=[s*max(x+U(-.15,.15),1.04),Y0-U(.03,.08),U(.2,.75)]
        r=U(.005,.012); tube(M,path(p,e,5,.05),np.linspace(r,r*.4,5),5)
    for _ in range(430):
        k=R.integers(4); y=U(Y0+.05,Y1-.05); z=U(.1,EAVE-.15); L=U(.4,1.3); t=U(-.55,.55)
        if k<2: s=-1 if k else 1; o=s*(W+U(.022,.05)); p=[o,np.clip(y-L/2,Y0-.1,Y1),z-L/2*t]; e=[o+U(-.01,.03)*s,np.clip(y+L/2,Y0,Y1+.1),z+L/2*t]
        else:
            x=U(1.0+L*.35,W+.05)*R.choice([-1,1]) if k==2 else U(-W,W); yy=Y0-U(.03,.055) if k==2 else Y1+U(.02,.04); h=L*.35 if k==2 else L/2; p=[x-h,yy,z-h*t]; e=[x+h,yy,z+h*t]
        r=U(.005,.013); p[2]=max(p[2],.02); e[2]=max(e[2],.02); stick(M,p,e,r,r*.45,8,.030,6,twiglets=int(R.integers(0,4)))
    for _ in range(620):		# dead leaves caught in it
        k=R.integers(3); z=U(.05,2.05); leaf(M,[[-W-.03,U(Y0,Y1),z],[W+.03,U(Y0,Y1),z],[R.choice([-1,1])*U(.95,W),Y0-.035,z]][k],U(.018,.040),[[-1,U(-.6,.6),U(-.3,.6)],[1,U(-.6,.6),U(-.3,.6)],[U(-.6,.6),-1,U(-.3,.6)]][k])
    # hanging bundles, a stump to sit on, a basket of spare stones
    for x,y in((1.75,.25),(1.85,.75),(-1.80,2.9)):
        z=roofz(x)-.02; stick(M,[x,y,z+.1],[x,y,z-.35],.0025,.0025,4,.01,4,CORD); rope(M,[x,y,z-.35],[0,0,1],.017,4,.004)
        for _ in range(22): d=U(-1,1,2)*.07; tube(M,path([x,y,z-.33],[x+d[0],y+d[1],z-.33-U(.2,.36)],4,.04),np.linspace(.003,.0015,4),4,np.array([.16,.15,.06])*U(.6,1.2),cap=False)
    for s in(-1,1):		# firewood stacked either side of the table
        for row in range(7):
            for y in np.arange(2.20+.05*(row%2),3.40,.118): h=.06+row*.104; r=U(.044,.058); stick(M,[s*U(1.06,1.12),y+U(-.012,.012),h],[s*U(2.02,2.10),y+U(-.012,.012),h+U(-.01,.01)],r,r*U(.82,.98),5,.010,8,twiglets=int(U()<.15))
    sx,sy=1.62,1.05; stick(M,[sx,sy,-.03],[sx,sy,.40],.17,.155,6,.01,18,(.10,.07,.045),rough=.05); tube(M,[[sx,sy,.40],[sx,sy,.412]],[.150,.140],18,(.30,.215,.13),rough=.03)
    bx,by=-1.60,1.75; t=np.linspace(0,2*np.pi,27)
    for k in range(9): rr=.150+.05*math.sin(k/8*2.2)+.007*np.cos(t*9+np.pi*(k%2)); tube(M,np.stack([bx+rr*np.cos(t),by+rr*np.sin(t),np.full(27,.02+k*.022)],1),.011,6,cap=False)
    for a in np.arange(0,6.28,6.28/18): C,S=math.cos(a),math.sin(a); tube(M,[[bx+.150*C,by+.150*S,0],[bx+.20*C,by+.20*S,.12],[bx+.195*C,by+.195*S,.24]],.007,5)
    for _ in range(60): a,r=U(0,6.28),.17*math.sqrt(U()); rock(M,[bx+r*math.cos(a),by+r*math.sin(a),.15+U(0,.07)*(1-r/.2)],(U(.04,.07),U(.025,.05),U(.02,.04)),col=np.array([.30,.29,.27])*U(.6,1.25),sub=1,jag=.18,rot=U(0,3))
    def warp(v):
        w=v.copy(); k=np.clip(v[:,2]/1.2,0,1); kx=k*np.clip((np.abs(v[:,0])-.6)/.8,.35,1); w[:,0]+=kx*.050*snoise(v,1.3,41)+k*.030*(v[:,2]-1.); w[:,1]+=k*.026*snoise(v,1.1,42); w[:,2]+=k*.034*snoise(v,1.2,43)-.09*np.clip((v[:,2]-2.2)/1.1,0,1)*np.cos((v[:,1]-1.)/2.5*np.pi/2); return w
    return M.build('SM_Hut',warp)
def floor():
    M=Mesh(); n1,n2=70,84; x,y=np.meshgrid(np.linspace(-W-.45,W+.45,n1),np.linspace(Y0-1.15,Y1+.12,n2),indexing='ij'); X,Y=x.ravel(),y.ravel(); q=np.stack([X,Y,X*0],1)
    out=np.maximum.reduce([np.abs(X)-W-.12,Y-Y1,(Y0-.12-Y)*np.where(np.abs(X)<1.0,.42,1.6)]); e=np.clip(-out/.30+.22*snoise(q,3.5,2),-1,1); z=.030*e+.006*snoise(q,4,3)+.004*snoise(q,13,4)+.030*np.clip((e+.2)/1.2,0,1); z=np.where(e<-.5,-.06,z)
    f=grid(n1,n2); f=f[(e[f]>-.6).any(1)]; M.add(np.stack([X,Y,z],1),f,np.array([.082,.060,.041])*(1+.28*snoise(q,3,5)[:,None]+.12*snoise(q,19,6)[:,None]),q[:,:2]*.9,'M_HutMud')
    for _ in range(1500):
        a,b=U(-W+.05,W-.05),U(Y0-.5,Y1-.05)
        if abs(a)<.35 and U()<.7: continue
        t=U(0,6.28); d=np.array([math.cos(t),math.sin(t)])*U(.03,.13); tube(M,[[a,b,.064],[a+d[0]/2,b+d[1]/2,U(.066,.074)],[a+d[0],b+d[1],.064]],U(.0012,.0022),3,np.array([.40,.30,.14])*U(.5,1.1),cap=False)
    for _ in range(170): a,b=U(-W+.1,W-.1),U(Y0-.4,Y1-.1); t=U(0,6.28); L=U(.08,.3); r=U(.003,.007); tube(M,path([a,b,.066],[a+math.cos(t)*L,b+math.sin(t)*L,.069],4,.04),np.linspace(r,r*.4,4),5)
    for _ in range(420): leaf(M,[U(-W,W),U(Y0-.5,Y1-.1),.069],U(.018,.042),[U(-.25,.25),U(-.25,.25),1.])
    return M.build('SM_HutFloor')

# ------------------------------------------------------------------ table. Its own origin is the middle of the map, on the clay
def table():
    M=Mesh(); H=N*CELL/2; E=H+.035
    for x in(-1,1):
        for y in(-1,1):
            a,b=np.array([x*(E-.03),y*(E-.03),-TZ-.05]),np.array([x*(E-.09),y*(E-.09),-.075]); stick(M,a,b,.043,.036,9,.012,9,twiglets=1)
            for s in(-1,1): stick(M,b-[0,0,.05],b+[s*.055,0,.03],.022,.016,4,.03,7)
    for y in(-1,1): stick(M,[-E-.08,y*(E-.09),-.075],[E+.08,y*(E-.09),-.072],.034,.030,10,.006,9,twiglets=2)
    for x in np.linspace(-E+.05,E-.05,27): stick(M,[x,-E-.02+U(-.02,.02),-.040+U(-.003,.003)],[x+U(-.01,.01),E+.02+U(-.02,.02),-.040],U(.021,.027),U(.018,.024),9,.004,7)
    for x in(-1,1): stick(M,[x*(E-.03),-E+.04,-TZ+.22],[x*(E-.03),E-.04,-TZ+.26],.024,.019,8,.01,7); stick(M,[x*(E-.03),-E+.04,-TZ+.12],[x*(E-.06),E-.06,-.13],.020,.015,8,.01,7)
    stick(M,[-E+.05,E-.04,-TZ+.14],[E-.05,E-.06,-.13],.022,.017,9,.01,7)
    n=94; g=np.linspace(-H-.022,H+.022,n); x,y=np.meshgrid(g,g,indexing='ij'); q=np.stack([x.ravel(),y.ravel(),0*x.ravel()],1); z=.0006*snoise(q,9,1)+.0004*snoise(q,40,2)-.0002; z=np.where(np.maximum(np.abs(q[:,0]),np.abs(q[:,1]))>H+.021,-.03,z)
    M.add(np.stack([q[:,0],q[:,1],z],1),grid(n,n),np.array([.26,.185,.125])*(1+.10*snoise(q,4,3)[:,None]),(q[:,:2]+H)/CELL,'M_MapClay')
    for s in(-1,1):		# rim: two sticks a side, crossing and tied at the corners
        for lay,r in((0,.018),(1,.012)):
            o=E-.006+lay*.020; zz=-.004+lay*.018; stick(M,[-E-.07+U(-.02,.02),s*o,zz],[E+.07+U(-.02,.02),s*o,zz],r,r*.85,14,.0018,8); stick(M,[s*o,-E-.07,zz+.006],[s*o,E+.07,zz+.006],r,r*.85,14,.0018,8)
    for x in(-1,1):
        for y in(-1,1): rope(M,[x*(E+.005),y*(E+.005),.004],[1,x*y,0],.034,6,.0045); rope(M,[x*(E+.005),y*(E+.005),.004],[1,-x*y,0],.034,5,.0045); rope(M,[x*(E-.09),y*(E-.09),-.085],[0,0,1],.052,5,.006)
    return M.build('SM_MapTable')

# ------------------------------------------------------------------ pieces. Origin at the foot, walls run along X
STONE=np.array([.44,.425,.395])
def one(name,fn): M=Mesh(); fn(M); return M.build(name)
def wall(k):
    def f(M):
        t=STONE*[[1,1,1],[1.12,1.04,.92],[.80,.83,.88],[.95,.86,.76]][k]; L=.064
        if k%2==0: rock(M,[0,0,.0095],(.0635,.0145,.0215),col=t,sub=3,jag=.06,seed=300+k,flat=.80); return
        a=[.0,.56,.0,.44][k]; rock(M,[-L/2+L*a/2,.0004,.0100],(L*a*1.03,.0148,.0225),col=t,sub=3,jag=.07,seed=310+k,flat=.74); rock(M,[L/2-L*(1-a)/2,-.0004,.0088],(L*(1-a)*1.03,.0138,.0195),col=t*.88,sub=3,jag=.07,seed=320+k,flat=.74)
    return f
def move(M):
    for y,z in((-.0042,.0048),(.0042,.0048),(0,.0118)): stick(M,[-.029,y,z],[.029,y+U(-.0008,.0008),z],.0044,.0040,7,.010,8,(.20,.125,.068))
    for x in(-.016,.016): rope(M,[x,0,.0075],[1,0,0],.0105,5,.0013,(.40,.055,.022))
def crumb(M): rock(M,[0,0,.0050],(.0215,.0180,.0125),col=(.62,.60,.55),sub=2,jag=.07,seed=9)
def danger(M):
    rock(M,[0,0,.004],(.030,.026,.012),col=(.030,.028,.030),sub=2,jag=.12,seed=21); p=np.array([[0,0,0],[.001,0,.016],[0,.001,.032],[-.001,0,.047]]); tube(M,p,[.0125,.0105,.0065,.0008],7,(.028,.026,.030),'M_MapStone',.16); tube(M,p[2:]+[0,0,.0004],[.0074,.0018],7,(.42,.035,.015),'M_MapStone',.10)
def cairn(M):
    for z,s in((.0055,.030),(.0145,.023),(.0220,.0165)): rock(M,[U(-.0008,.0008),U(-.0008,.0008),z],(s,s*.86,.0108),col=STONE*U(.95,1.25),sub=2,jag=.09,seed=int(z*1e5))
    stick(M,[.001,0,.024],[.002,0,.062],.0013,.0010,5,.01,5); v=np.array([[.002,0,.061],[.027,.002,.0535],[.002,0,.046]])
    for s in(1,-1): M.add(v,np.array([[0,1,2]])[:,::s],(.62,.46,.10),np.zeros((3,2)),'M_HutLeaf')
def yard(M):
    """the walled yard in the middle, its four doors, and this hut"""
    C=CELL; h=1.5*C
    for s in(-1,1):
        for k in(-1,1):
            for x,y,r in((k*C,s*h,0.),(s*h,k*C,np.pi/2)): rock(M,[x,y,.0115],(.0625,.0175,.0265),col=STONE*[.62,.63,.66],sub=3,jag=.05,rot=r,flat=.82)
            for x,y in((k*.0285,s*h),(s*h,k*.0285)): rock(M,[x,y,.014],(.0165,.0195,.0325),col=STONE*[.50,.51,.55],sub=2,jag=.07,flat=.6)
    x,y,b=C,C,.0165
    for sx in(-1,1):
        for z in np.arange(.002,.017,.0032): stick(M,[x+sx*b,y-.018,z],[x+sx*b,y+.018,z],.0018,.0016,4,.01,5)
        for t in np.linspace(-.021,.021,12): stick(M,[x-sx*.002,y+t,.0300],[x+sx*.0225,y+t+U(-.001,.001),.0145],.0021,.0014,4,.01,5)
    for z in np.arange(.002,.026,.0032): w=b if z<.016 else b*(1-(z-.016)/.013); stick(M,[x-w,y+.018,z],[x+w,y+.018,z],.0018,.0016,4,.01,5)
def lantern():
    M=Mesh(); ang=np.linspace(0,2*np.pi,25)
    def lathe(p,col,mat):
        p=np.array(p,float); v=np.stack([np.outer(p[:,0],np.cos(ang)),np.outer(p[:,0],np.sin(ang)),np.repeat(p[:,1:],25,1)],-1).reshape(-1,3); M.add(v,grid(len(p),25)[:,::-1],col,np.full((len(v),2),.5),mat)
    lathe([(.001,0),(.044,0),(.048,.006),(.048,.085),(.040,.101),(.036,.106),(.038,.112),(.038,.118),(.034,.118),(.0335,.106),(.045,.084),(.045,.008),(.001,.007)],(.5,.55,.5),'M_HutGlass')
    lathe([(.001,.009),(.020,.009),(.0205,.040),(.019,.044),(.014,.0425),(.001,.041)],(.62,.52,.36),'M_HutWax'); tube(M,[[0,0,.041],[.0006,0,.050]],.0008,4,(.02,.02,.02)); lathe([(.0004,.047),(.0034,.052),(.0040,.056),(.0028,.063),(.0010,.071),(.0002,.077)],(1,.62,.22),'M_HutFlame')
    rope(M,[0,0,.110],[0,0,1],.041,4,.003)
    for t in(0,2.1,4.2): p=np.array([.041*math.cos(t),.041*math.sin(t),.110]); tube(M,[p,p*[.55,.55,1]+[0,0,.05],[0,0,.20]],.0018,4,CORD,cap=False)
    tube(M,[[0,0,.20],[.002,0,.35],[0,0,.62]],.0022,5,CORD,cap=False); return M.build('SM_HutLantern')

for o in list(bpy.data.objects): bpy.data.objects.remove(o)
obs=[hut(),floor(),table(),lantern(),one('SM_MapMove',move),one('SM_MapPath',crumb),one('SM_MapDanger',danger),one('SM_MapExit',cairn),one('SM_MapYard',yard)]+[one('SM_MapWall_%d'%k,wall(k)) for k in range(4)]
info={}
for o in obs:
    me=o.data; co=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); info[o.name]=dict(min=co.min(0).tolist(),max=co.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons))
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=OUT+'/'+o.name+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_vertex_color='ACTIVE',export_active_vertex_color_when_no_material=True,export_animations=False,export_tangents=False)
json.dump(info,open(OUT+'/hut.json','w'),indent=1)
for k,v in info.items(): print('##',k,v['polys'],np.round(v['min'],3).tolist(),np.round(v['max'],3).tolist(),v['mats'])
bpy.ops.wm.save_as_mainfile(filepath=OUT+'/Hut.blend')
