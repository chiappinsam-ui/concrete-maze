# High-poly trees, undergrowth, grass, rocks and stones for the starting field. blender --background --factory-startup --python 42_glade_meshes.py -- [names]
import bpy,bmesh,math,json,os,sys,time,numpy as np
O='C:/Users/Sam/Documents/ConcreteMaze/export/ue/glade/'; os.makedirs(O,exist_ok=True); J=O+'meshes_glade.json'
pi=math.pi; TAU=2*pi; only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
part='_'+only[0].replace('*','') if only else ''; INFO={}
def nz(v): return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-9)
class G:
    """a growing heap of triangles and quads"""
    def __init__(s): s.V=[];s.F=[];s.UV=[];s.C=[];s.M=[];s.N=[];s.n=0
    def add(s,V,F,uv=None,col=(1,1,1),mat=0,nrm=None):
        V=np.asarray(V,'f4').reshape(-1,3); F=np.asarray(F,'i4'); F=F.reshape(-1,F.shape[-1]); 
        if F.shape[1]==4: F=np.concatenate([F[:,[0,1,2]],F[:,[0,2,3]]])
        s.V.append(V); s.F.append(F+s.n); s.n+=len(V); s.UV.append(np.zeros((len(V),2),'f4') if uv is None else np.asarray(uv,'f4')); c=np.asarray(col,'f4'); s.C.append(np.broadcast_to(c,(len(V),3)).copy()); s.M.append(np.full(len(F),mat,'i4')); s.N.append(np.zeros((len(V),3),'f4') if nrm is None else np.asarray(nrm,'f4'))
def rng(seed): return np.random.default_rng(seed)
# ---- smooth noise in space
PT=rng(1).permutation(512); GV=nz(rng(2).standard_normal((512,3)))
def pn(p):
    i=np.floor(p).astype(int); f=p-i; u=f*f*f*(f*(f*6-15)+10); r=0
    for a in(0,1):
        for b in(0,1):
            for c in(0,1):
                h=PT[(PT[(PT[(i[:,0]+a)&511]+i[:,1]+b)&511]+i[:,2]+c)&511]; d=(GV[h]*(f-np.array([a,b,c]))).sum(1); w=(u[:,0] if a else 1-u[:,0])*(u[:,1] if b else 1-u[:,1])*(u[:,2] if c else 1-u[:,2]); r=r+d*w
    return r*1.6
def fb(p,o=4,g=.5): 
    v=0; a=1.
    for k in range(o): v=v+a*pn(p*2.03**k+k*17.3); a*=g
    return v
def save(name,g,mats,boxes=None,hull=0,keepn=False,colour=True):
    t=time.time(); V=np.concatenate(g.V); F=np.concatenate(g.F); UV=np.concatenate(g.UV); C=np.concatenate(g.C); MI=np.concatenate(g.M); N=np.concatenate(g.N)
    me=bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set('co',V.ravel()); me.loops.add(F.size); me.loops.foreach_set('vertex_index',F.ravel().astype('i4')); me.polygons.add(len(F)); me.polygons.foreach_set('loop_start',np.arange(0,F.size,3,dtype='i4')); me.polygons.foreach_set('material_index',MI)
    for m in mats: me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
    u=me.uv_layers.new(name='UVMap'); u.data.foreach_set('uv',UV[F.ravel()].ravel()); 
    me.update(calc_edges=True); me.polygons.foreach_set('use_smooth',np.ones(len(F),bool))
    if colour: ca=me.color_attributes.new('Color','BYTE_COLOR','CORNER'); ca.data.foreach_set('color',np.concatenate([np.clip(C,0,1),np.ones((len(C),1),'f4')],1)[F.ravel()].ravel().astype('f4'))
    if np.abs(N).sum()>0:
        vn=np.zeros(len(V)*3,'f4'); me.vertices.foreach_get('normal',vn); vn=vn.reshape(-1,3); k=np.linalg.norm(N,axis=1)>.1; vn[k]=nz(N[k]); me.normals_split_custom_set_from_vertices(vn)
    o=bpy.data.objects.new(name,me); bpy.context.collection.objects.link(o); [q.select_set(False) for q in bpy.context.selected_objects]; o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=O+name+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False,export_vertex_color='ACTIVE' if colour else 'NONE')
    INFO[name]=dict(min=[float(x) for x in V.min(0)],max=[float(x) for x in V.max(0)],mats=mats,tris=len(F),boxes=boxes or [],hull=hull); bpy.data.objects.remove(o); bpy.data.meshes.remove(me); print('MESH',name,len(F),'%.1fs'%(time.time()-t),flush=True)
def frame(d):
    d=nz(np.asarray(d,float)); a=np.array([0,0,1.]) if abs(d[2])<.9 else np.array([1.,0,0]); x=nz(np.cross(a,d)); return x,np.cross(d,x),d
def tube(g,P,Rr,n,mat=0,uvs=1.2,disp=None,col=(1,1,1),cap=True):
    """a limb: round rings along P, wood grain wrapped round it"""
    P=np.asarray(P,float); Rr=np.asarray(Rr,float); m=len(P); T=nz(np.gradient(P,axis=0)); x,y,_=frame(T[0]); X=[x]
    for i in range(1,m): v=X[-1]-T[i]*X[-1].dot(T[i]); X.append(v/np.linalg.norm(v))
    X=np.array(X); Y=np.cross(T,X); a=np.linspace(0,TAU,n+1); ca,sa=np.cos(a),np.sin(a); D=X[:,None]*ca[None,:,None]+Y[:,None]*sa[None,:,None]; s=np.concatenate([[0],np.cumsum(np.linalg.norm(np.diff(P,axis=0),axis=1))]); R2=np.repeat(Rr[:,None],n+1,1)
    if disp is not None: dd=disp(P,a,s,D,Rr); dd[:,-1]=dd[:,0]; R2=R2+dd
    V=P[:,None]+D*R2[...,None]; turns=max(1,round(TAU*Rr[0]/uvs)) ; uv=np.stack([np.repeat((a/TAU*turns)[None],m,0),np.repeat((s/uvs)[:,None],n+1,1)],-1)
    i,j=np.meshgrid(np.arange(m-1),np.arange(n),indexing='ij'); q=i*(n+1)+j; F=np.stack([q,q+1,q+n+2,q+n+1],-1)
    g.add(V,F,uv.reshape(-1,2),col,mat)
def leaves(g,P,D,S,rg,cen,cols,mat=1,wid=.52,out=.75,droop=.0):
    """real leaves, folded along the middle: P where, D which way, S how long"""
    n=len(P); D=nz(D+np.array([0,0,-droop])); U=nz(rg.standard_normal((n,3))+np.array([0,0,1.1])); X=nz(np.cross(D,U)); Z=np.cross(X,D); S=S[:,None]; f=rg.uniform(.10,.30,(n,1))
    b=P; l=P+D*S*.45-X*S*wid*.5+Z*S*f*.5; r=P+D*S*.45+X*S*wid*.5+Z*S*f*.5; c=P+D*S*.5; t=P+D*S-Z*S*rg.uniform(0,.25,(n,1)); V=np.stack([b,l,c,r,t],1)
    q=np.arange(n)[:,None]*5; F=np.concatenate([q+np.array([[0,2,1]]),q+np.array([[1,2,4]]),q+np.array([[0,3,2]]),q+np.array([[2,3,4]])])
    cl=np.array(cols)[rg.integers(len(cols),size=n)]*rg.uniform(.82,1.16,(n,1)); depth=np.clip(np.linalg.norm((P-cen)/np.array([1,1,1.15]),axis=1)/max(.1,np.percentile(np.linalg.norm(P-cen,axis=1),92)),0,1); cl=cl*(.74+.30*depth)[:,None]
    N=nz(nz(P-cen)*out+Z*.45+np.array([0,0,.25])); g.add(V,F,None,np.repeat(cl[:,None],5,1).reshape(-1,3),mat,np.repeat(N[:,None],5,1).reshape(-1,3))
GREEN=[(.30,.37,.155),(.27,.345,.14),(.335,.40,.165),(.25,.315,.135),(.36,.405,.17)]; DGREEN=[(.235,.30,.15),(.21,.275,.14),(.26,.32,.155),(.225,.27,.145)]
def bark(seed,deep,ridges,flare=0,roots=6):
    def f(P,a,s,D,R):
        m,n=len(P),len(a); A=np.repeat(a[None],m,0); q=np.stack([np.cos(A)*ridges/TAU*2.2,np.sin(A)*ridges/TAU*2.2,np.repeat((s*1.1)[:,None],n,1)],-1).reshape(-1,3)+seed; w=np.abs(pn(q)).reshape(m,n); d=(np.minimum(w*2.6,1)-.6)*deep*np.minimum(1,R[:,None]/.16); d=d+(fb(np.stack([np.cos(A),np.sin(A),np.repeat((s*.55)[:,None],n,1)],-1).reshape(-1,3)*1.1+seed*3,3).reshape(m,n))*R[:,None]*.10
        if flare: h=np.exp(-s/.55)[:,None]; d=d+flare*h*(.35+.65*np.clip(np.cos(A*roots+seed+1.6*np.sin(A*2+seed)),-.2,1))
        return d
    return f
def limb(p,d,L,rg,step=.16,wob=.10,up=.0):
    """a wandering line"""
    n=max(3,int(L/step)); P=[np.array(p,float)]; d=nz(np.array(d,float)); k=rg.standard_normal(3)
    for i in range(n): k=k*.82+rg.standard_normal(3)*.58; d=nz(d+k*wob*step*2.4+np.array([0,0,up])*step); P.append(P[-1]+d*L/n)
    return np.array(P)
def tree(name,seed,H,r0,first,nb,ang,crown,kind,leafn,leaf,cols,mat='M_BarkOak',deep=.018,flare=.16,lean=.03):
    rg=rng(seed); g=G(); T=limb((0,0,-.35),(rg.normal()*lean,rg.normal()*lean,1),H,rg,.07,.016 if kind!='oak' else .055,.42); m=len(T); u=np.linspace(0,1,m); R=r0*(1-u)**(.75 if kind=='oak' else .9)*.97+.012; tube(g,T,R,96,0,disp=bark(seed,deep,26,flare))
    tips=[]; gold=2.39996; az=rg.uniform(0,TAU)
    for b in range(nb):
        f=first+(1-first)*((b+.5)/nb)**.92*.97; i=int(f*(m-1)); az+=gold+rg.normal()*.25; c=crown(f)*rg.uniform(.78,1.16)
        if c<.25: continue
        e=ang(f)+rg.normal()*.09; d=np.array([math.cos(az)*math.cos(e),math.sin(az)*math.cos(e),math.sin(e)]); rb=min(R[i]*.62,.016+c*.019); B=limb(T[i],d,c,rg,.11,.22,.22 if kind!='pine' else -.10); k=np.linspace(0,1,len(B)); tube(g,B,rb*(1-k)**.85+.006,18 if rb>.05 else 10,0,disp=bark(seed+b,deep*.5,11))
        ns=int(4+c*(4.2 if kind!='pine' else 5.5))
        for q in range(ns):
            h=.22+.78*(q+rg.random())/ns; j=min(len(B)-2,int(h*(len(B)-1))); x,y,t=frame(B[j+1]-B[j]); w=rg.uniform(0,TAU) if kind!='pine' else rg.choice((0,pi))+rg.normal()*.35; d2=nz(t*rg.uniform(.55,1.0)+(x*math.cos(w)+y*math.sin(w))*.9+np.array([0,0,.12 if kind!='pine' else 0])); l2=max(.22,c*(1-h*.72)*rg.uniform(.30,.52)); B2=limb(B[j],d2,l2,rg,.10,.34,.12); k2=np.linspace(0,1,len(B2)); tube(g,B2,max(.008,rb*.38*(1-h*.6))*(1-k2)**.8+.0035,6,0)
            nt=int(2+l2*5)
            for z in range(nt):
                v=.25+.75*(z+rg.random())/nt; j2=min(len(B2)-2,int(v*(len(B2)-1))); x,y,t=frame(B2[j2+1]-B2[j2]); w=rg.uniform(0,TAU); d3=nz(t*.9+(x*math.cos(w)+y*math.sin(w))*.8); l3=rg.uniform(.22,.48)*(1 if kind!='pine' else .8); tips.append((B2[j2],d3,l3))
            tips.append((B2[-2],nz(B2[-1]-B2[-2]),.3))
    A=np.array([t[0] for t in tips]); D=np.array([t[1] for t in tips]); Ls=np.array([t[2] for t in tips]); n=len(A); cen=np.array([T[int(m*.6)][0],T[int(m*.6)][1],A[:,2].mean()*.93])
    # twigs: three-sided slivers
    x=nz(np.cross(D,rg.standard_normal((n,3)))); y=np.cross(D,x); E=A+D*Ls[:,None]; rr=.0042; V=np.stack([A+x*rr,A-x*rr*.5+y*rr*.87,A-x*rr*.5-y*rr*.87,E],1); q=np.arange(n)[:,None]*4; g.add(V,np.concatenate([q+np.array([[0,1,3]]),q+np.array([[1,2,3]]),q+np.array([[2,0,3]])]),None,(1,1,1),0)
    if leafn:
        per=max(1,int(round(leafn/n))); I=np.repeat(np.arange(n),per); f=np.clip(rg.random(len(I))**.8*1.05,.08,1.02); P=A[I]+D[I]*(Ls[I]*f)[:,None]
        if kind=='pine':
            th=rg.uniform(0,TAU,len(I))[:,None]; d=nz(D[I]*.75+x[I]*np.cos(th)+y[I]*np.sin(th)+np.array([0,0,.25])); S=rg.uniform(.055,.10,len(I))*leaf; w=nz(np.cross(d,rg.standard_normal((len(I),3))))*.0034; V=np.stack([P-w,P+w,P+d*S[:,None]],1); q=np.arange(len(I))[:,None]*3; cl=np.array(cols)[rg.integers(len(cols),size=len(I))]*rg.uniform(.8,1.15,(len(I),1)); N=nz(nz(P-np.array([cen[0],cen[1],0])*np.array([1,1,0])-np.array([0,0,1])*P[:,2:3]*.9)+d*.5+np.array([0,0,.4])); g.add(V,q+np.array([[0,1,2]]),None,np.repeat(cl[:,None],3,1).reshape(-1,3),1,np.repeat(N[:,None],3,1).reshape(-1,3))
        else:
            d=nz(D[I]*.5+rg.standard_normal((len(I),3))*.75+np.array([0,0,.05])); leaves(g,P,d,rg.uniform(.75,1.25,len(I))*leaf,rg,cen,cols,1,droop=.35)
    save(name,g,[mat,'M_Leaf'] if leafn else [mat],[[[-r0*.92,-r0*.92,-.3],[r0*.92,r0*.92,min(H*.5,7)]]])
def oakcrown(mx): return lambda f:mx*(1-abs((f-.52)/.56)**2.3)**.62 if abs((f-.52)/.56)<1 else .2
def beech(mx,lo): return lambda f:mx*math.sqrt(max(0,min(1,(f-lo+.06)/.22)))*(1-max(0,(f-.5)/.52)**1.7)
def pine(mx,lo): return lambda f:mx*(1-(f-lo)/(1.02-lo))**.72*(.55+.45*min(1,(f-lo)/.12))
def rock(name,seed,sz,cuts,sub=8):
    rg=rng(seed); bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=sub,radius=1); V=np.array([v.co[:] for v in bm.verts]); F=np.array([[v.index for v in f.verts] for f in bm.faces]); bm.free()
    V=V*(1+.20*fb(V*1.1+seed,3))[:,None]
    for _ in range(cuts): n=nz(rg.standard_normal(3)*np.array([1,1,.8])); d=rg.uniform(.60,.88); e=V@n-d; V=V-np.clip(e,0,None)[:,None]*n*.955
    V=V*np.array(sz); nr=nz(V/np.array(sz)**2); st=V@nz(np.array([rg.normal()*.3,rg.normal()*.3,1.])); d=.085*fb(V*1.3+seed*2,4)+.035*np.abs(fb(V*3.1+seed,3))-.03*np.exp(-(np.abs(pn(np.stack([st*3.3,st*0,V[:,0]*.25],-1)+seed))/.05)**2)+.011*fb(V*11.+seed,3)+.004*pn(V*43.)
    V=V+nr*d[:,None]; V[:,2]-=V[:,2].min()+.28*sz[2]
    # every corner gets its own flat mapping so nothing stretches
    a=V[F]; fn=np.cross(a[:,1]-a[:,0],a[:,2]-a[:,0]); ax=np.abs(fn).argmax(1); W=a.reshape(-1,3); k=np.repeat(ax,3); uv=np.stack([np.where(k==0,W[:,1],W[:,0]),np.where(k==2,W[:,1],W[:,2])],-1)/2.6+k[:,None]*.37
    vn=np.zeros_like(V); [np.add.at(vn,F[:,q],fn) for q in range(3)]; g=G(); key=F.ravel()*3+k; _,ix,iv=np.unique(key,return_index=True,return_inverse=True); g.add(W[ix],iv.reshape(-1,3),uv[ix],(1,1,1),0,nz(vn)[F.ravel()][ix]); save(name,g,['M_Rock'],None,hull=1,colour=False)
def stones(name,seed,n,spread):
    rg=rng(seed); bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=4,radius=1); V0=np.array([v.co[:] for v in bm.verts]); F0=np.array([[v.index for v in f.verts] for f in bm.faces]); bm.free(); g=G()
    for i in range(n):
        r=min(.24,.035+abs(rg.normal())*.065) if i else rg.uniform(.17,.27); V=V0*(1+.16*fb(V0*1.3+i*7+seed,2))[:,None]
        for _ in range(7): q=nz(rg.standard_normal(3)); e=V@q-rg.uniform(.66,.92); V=V-np.clip(e,0,None)[:,None]*q*.9
        V=V*np.array([1,rg.uniform(.65,1),rg.uniform(.45,.8)])*r+nz(V)*(.05*r*fb(V0*4+i,3))[:,None]; t=rg.uniform(0,TAU); c,s=math.cos(t),math.sin(t); V=V@np.array([[c,s,0],[-s,c,0],[0,0,1]]); d=spread*math.sqrt(rg.random()); a=rg.uniform(0,TAU); V=V+np.array([d*math.cos(a),d*math.sin(a),r*.22]); nn=np.abs(nz(V-V.mean(0))); k=nn.argmax(1); uv=np.stack([np.where(k==0,V[:,1],V[:,0]),np.where(k==2,V[:,1],V[:,2])],-1)/1.4+i*.13; g.add(V,F0,uv,(1,1,1),0)
    save(name,g,['M_Rock'],colour=False)
def grass(name,seed,n,hi,clump,flowers,seeds,half=6.):
    rg=rng(seed); P=rg.uniform(-half,half,(n,2)); k=fb(np.c_[P*.55,np.full(n,seed*3.1)],3); tuft=fb(np.c_[P*2.3,np.full(n,seed*5.3)],2); keep=rg.random(n)<np.clip(.62+clump*tuft+.25*k,.12,1); P=P[keep]; k=k[keep]; tuft=tuft[keep]; n=len(P)
    h=hi*np.clip(.62+.35*k+.38*tuft+rg.normal(0,.16,n),.22,1.6); a=rg.uniform(0,TAU,n); w=rg.uniform(.0032,.0070,n)*(1+.5*(h>hi*1.0)); bend=rg.uniform(.10,.62,n)*h; W=np.stack([-np.sin(a),np.cos(a)],-1); D=np.stack([np.cos(a),np.sin(a)],-1); rows=[]
    for t,wd in((0,1),(.34,.92),(.68,.62),(1,0)):
        c=np.c_[P+D*(bend*t**2.1)[:,None],h*t*(1-.20*(bend/h)*t)]
        if wd: rows+=[c-np.c_[W*(w*wd)[:,None],np.zeros(n)],c+np.c_[W*(w*wd)[:,None],np.zeros(n)]]
        else: rows+=[c]
    V=np.stack(rows,1); q=np.arange(n)[:,None]*7; F=np.concatenate([q+np.array([t]) for t in([0,1,3],[0,3,2],[2,3,5],[2,5,4],[4,5,6])]); cols=np.array([(.335,.372,.195),(.315,.36,.175),(.36,.385,.20),(.29,.345,.165),(.43,.41,.25),(.37,.39,.19)]); c=cols[rg.choice(6,size=n,p=[.26,.22,.2,.16,.07,.09])]*rg.uniform(.86,1.14,(n,1)); sh=np.array([.62,.62,.84,.84,1.0,1.0,1.08]); C=c[:,None]*sh[None,:,None]; N=np.repeat(nz(np.c_[D*.35,np.ones(n)])[:,None],7,1); g=G(); g.add(V,F,None,C.reshape(-1,3),0,N.reshape(-1,3))
    def stalk(m,lo,hi2,headc,kind):
        for i in range(m):
            p=np.array([*rg.uniform(-half,half,2),0]); H=rg.uniform(lo,hi2); b=rg.uniform(0,TAU); be=rg.uniform(.03,.22)*H; t=np.linspace(0,1,5); L=np.c_[p[0]+math.cos(b)*be*t**2,p[1]+math.sin(b)*be*t**2,H*t]; tube(g,L,np.full(5,.0016),3,0,col=(.40,.41,.23) if kind=='seed' else (.30,.36,.18)); e=L[-1]
            if kind=='seed':
                m2=16; z=np.linspace(-.075,.012,m2); an=rg.uniform(0,TAU,m2); d=np.c_[np.cos(an),np.sin(an),np.full(m2,1.2)]; q0=e+np.c_[np.zeros((m2,2)),z]; X=np.c_[-np.sin(an),np.cos(an),np.zeros(m2)]*.0022; V=np.stack([q0-X,q0+X,q0+nz(d)*.017],1); g.add(V,np.arange(m2)[:,None]*3+np.array([[0,1,2]]),None,(.56,.50,.33),0)
            else:
                m2=9; an=np.arange(m2)/m2*TAU+rg.random(); d=np.c_[np.cos(an),np.sin(an),np.full(m2,.28)]; X=np.c_[-np.sin(an),np.cos(an),np.zeros(m2)]*.0032; r=rg.uniform(.008,.014); V=np.stack([np.repeat(e[None],m2,0),e+d*r*.6-X,e+d*r,e+d*r*.6+X],1); g.add(V,np.arange(m2)[:,None]*4+np.array([[0,1,2,3]]),None,headc[rg.integers(len(headc))],0)
    stalk(seeds,hi*1.1,hi*2.0,None,'seed'); stalk(flowers,hi*.6,hi*1.35,[(.95,.95,.98),(.95,.84,.16),(.66,.50,.86)],'flower'); save(name,g,['M_Grass'])
def fern(name,seed,nf,L0):
    rg=rng(seed); g=G()
    for f in range(nf):
        a=f*2.39996+rg.normal()*.2; L=L0*rg.uniform(.5,1.2); e=rg.uniform(.45,1.35); t=np.linspace(0,1,26); th=e-t**1.3*rg.uniform(.9,2.1); s=np.cumsum(np.cos(th))*L/26; z=np.cumsum(np.sin(th))*L/26; P=np.c_[np.cos(a)*s,np.sin(a)*s,z+.02]; tube(g,P,.0045*(1-t)+.0012,4,0,col=(.33,.30,.17)); X=np.array([-math.sin(a),math.cos(a),0]); T=nz(np.gradient(P,axis=0)); col=np.array((.27,.35,.15))*rg.uniform(.85,1.2)
        for i in range(3,26):
            u=(i-3)/22; w=L*.27*math.sin(pi*min(1,u*.86+.14))**.8*(1-u*.35)+.008
            for sd in(-1,1):
                d=nz(X*sd+T[i]*.42+np.array([0,0,-.18])); m=max(3,int(w/.011)); k=np.arange(m)/m; c=P[i]+d*(k*w)[:,None]; l=(1-k)**.7*w*.24+.004; pn_=nz(T[i]-d*T[i].dot(d)); 
                for z2 in(-1,1): q=nz(pn_*z2+d*.5); V=np.stack([c-d*.0035,c+q*l[:,None]*.55-d*.004,c+q*l[:,None],c+d*.006],1); g.add(V,np.arange(m)[:,None]*4+np.array([[0,1,2,3]]),None,col*(.85+.25*u),0,np.repeat(nz(np.cross(d,T[i])*(sd)+np.array([0,0,1.4]))[None],m*4,0))
    save(name,g,['M_Leaf'])
def bush(name,seed,n,R0,Hh,leafn,leaf,cols):
    rg=rng(seed); g=G(); tips=[]
    for i in range(n):
        a=rg.uniform(0,TAU); e=rg.uniform(.55,1.35); L=rg.uniform(.7,1.1)*math.hypot(R0*math.cos(e),Hh*math.sin(e)); B=limb((rg.normal()*.08,rg.normal()*.08,-.05),(math.cos(a)*math.cos(e),math.sin(a)*math.cos(e),math.sin(e)),L,rg,.07,.35,.15); k=np.linspace(0,1,len(B)); tube(g,B,.016*(1-k)**.8+.003,7,0)
        for q in range(int(6+L*9)): h=.25+.75*rg.random(); j=min(len(B)-2,int(h*(len(B)-1))); d=nz(nz(B[j+1]-B[j])*.6+rg.standard_normal(3)*.6); l=rg.uniform(.12,.34); tips.append((B[j],d,l)); tube(g,np.array([B[j],B[j]+d*l*.5+rg.normal(0,.01,3),B[j]+d*l]),[.004,.003,.0015],4,0)
    A=np.array([t[0] for t in tips]); D=np.array([t[1] for t in tips]); Ls=np.array([t[2] for t in tips]); I=rg.integers(len(A),size=leafn); P=A[I]+D[I]*(Ls[I]*rg.uniform(.1,1.05,leafn))[:,None]; leaves(g,P,nz(D[I]*.5+rg.standard_normal((leafn,3))*.7),rg.uniform(.7,1.3,leafn)*leaf,rg,np.array([0,0,Hh*.35]),cols,1,droop=.2); save(name,g,['M_BarkOak','M_Leaf'])
def log(name,seed,L,r):
    rg=rng(seed); g=G(); P=limb((-L/2,0,r*.72),(1,0,0),L,rg,.045,.06,-.02); P[:,2]=r*.72+(P[:,2]-P[:,2].mean())*.3; m=len(P); k=np.linspace(0,1,m); R=r*(1-.28*k)+.02*np.sin(k*9+seed); tube(g,P,R,110,0,disp=bark(seed,.026,24))
    for end,s in((0,-1),(-1,1)):                         # snapped ends
        c=P[end]; n=90; rr=np.linspace(0,1,14); a=np.linspace(0,TAU,n+1); A,Q=np.meshgrid(a,rr,indexing='ij'); rad=R[end]*1.0; y=np.cos(A)*Q*rad; z=np.sin(A)*Q*rad; sp=np.abs(pn(np.stack([y.ravel()*26,z.ravel()*26,np.full(y.size,seed*1.)],-1))).reshape(y.shape)*.22*(1-Q**4)+.02; x=s*sp; V=np.stack([c[0]+x,c[1]+y*s,c[2]+z],-1); i,j=np.meshgrid(np.arange(n),np.arange(13),indexing='ij'); q=i*14+j; g.add(V,np.stack([q,q+14,q+15,q+1],-1),np.stack([y/1.2,z/1.2+x],-1).reshape(-1,2),(1,1,1),0)
    for q in range(5): j=rg.integers(m//5,m-5); a=rg.uniform(.2,pi-.2); d=np.array([rg.normal()*.4,math.cos(a),math.sin(a)]); B=limb(P[j]+d*R[j]*.7,d,rg.uniform(.15,.8),rg,.06,.2); tube(g,B,np.linspace(.045,.02,len(B)),16,0,disp=bark(seed+q,.006,9))
    save(name,g,['M_BarkOak'],[[[-L/2,-r*.9,0],[L/2,r*.9,r*1.6]]])
def litter(name,seed,n):
    rg=rng(seed); g=G(); d=1.7*np.sqrt(rg.random(n)); a=rg.uniform(0,TAU,n); P=np.c_[d*np.cos(a),d*np.sin(a),rg.uniform(.004,.04,n)]; D=nz(np.c_[rg.standard_normal((n,2)),rg.normal(0,.22,n)]); leaves(g,P,D,rg.uniform(.05,.115,n),rg,np.array([0,0,-3.]),[(.44,.34,.22),(.38,.28,.18),(.50,.39,.25),(.33,.25,.17),(.42,.37,.2)],0)
    for i in range(34): p=np.array([*rg.normal(0,.9,2),.02]); b=rg.uniform(0,TAU); L=rg.uniform(.15,.9); tube(g,limb(p,(math.cos(b),math.sin(b),.03),L,rg,.08,.25),np.full(max(3,int(L/.08))+1,rg.uniform(.003,.011)),6,0,col=(.30,.26,.22))
    save(name,g,['M_Leaf'])
def field():
    n=120; t=np.linspace(-6,6,n+1); X,Y=np.meshgrid(t,t,indexing='ij'); z=np.zeros_like(X); rg=rng(4)
    for k in range(46): a,b=rg.integers(-9,10,2); z+=math.exp(-math.hypot(a,b)*.16)*np.cos(TAU*(a*X+b*Y)/12+rg.uniform(0,TAU))*rg.uniform(.4,1)
    z=z/np.abs(z).max()*.045-.018; V=np.stack([X,Y,z],-1).reshape(-1,3); i,j=np.meshgrid(np.arange(n),np.arange(n),indexing='ij'); q=i*(n+1)+j; g=G(); g.add(V,np.stack([q,q+n+1,q+n+2,q+1],-1),V[:,:2]/5.,(1,1,1),0,None); save('SM_Field',g,['M_Field'],colour=False)
deg=math.radians
JOB={'SM_Oak_0':lambda n:tree(n,3,14.5,.42,.24,30,lambda f:deg(8+52*f),oakcrown(5.9),'oak',150000,.105,GREEN,deep=.024,flare=.24),
'SM_Oak_1':lambda n:tree(n,8,16.5,.47,.27,32,lambda f:deg(5+56*f),oakcrown(6.4),'oak',165000,.11,GREEN,deep=.026,flare=.28),
'SM_Oak_2':lambda n:tree(n,15,11.5,.30,.25,26,lambda f:deg(12+50*f),oakcrown(4.5),'oak',105000,.10,GREEN,deep=.02,flare=.18),
'SM_Beech_0':lambda n:tree(n,21,21,.31,.30,58,lambda f:deg(18+42*f),beech(4.4,.30),'beech',150000,.095,GREEN,deep=.008,flare=.15),
'SM_Beech_1':lambda n:tree(n,27,23.5,.34,.36,58,lambda f:deg(22+40*f),beech(4.7,.36),'beech',160000,.095,GREEN[:4],deep=.008,flare=.17),
'SM_Pine_0':lambda n:tree(n,33,24,.34,.26,110,lambda f:deg(-12+48*(f-.3)),pine(3.9,.26),'pine',560000,1.35,DGREEN,mat='M_BarkPine',deep=.022,flare=.13),
'SM_Pine_1':lambda n:tree(n,39,27,.38,.36,104,lambda f:deg(-10+46*(f-.3)),pine(4.2,.36),'pine',560000,1.35,DGREEN,mat='M_BarkPine',deep=.024,flare=.14),
'SM_DeadTree':lambda n:tree(n,45,12,.30,.30,20,lambda f:deg(10+50*f),oakcrown(3.0),'oak',0,.1,GREEN,deep=.026,flare=.2),
'SM_Sapling_0':lambda n:tree(n,51,3.6,.035,.28,16,lambda f:deg(30+30*f),lambda f:.95*(1-f*.6),'beech',5200,.085,GREEN,deep=.001,flare=.01),
'SM_Sapling_1':lambda n:tree(n,57,5.2,.05,.25,22,lambda f:deg(28+30*f),lambda f:1.25*(1-f*.6),'beech',9000,.085,GREEN,deep=.0015,flare=.015),
'SM_Fern_0':lambda n:fern(n,3,13,.95),'SM_Fern_1':lambda n:fern(n,9,17,1.2),'SM_Bush_0':lambda n:bush(n,4,26,1.15,1.35,17000,.062,DGREEN+GREEN[:2]),'SM_Bush_1':lambda n:bush(n,11,32,1.5,1.1,22000,.058,GREEN),
'SM_Log_0':lambda n:log(n,2,5.2,.31),'SM_Log_1':lambda n:log(n,6,3.6,.22),'SM_Litter_0':lambda n:litter(n,1,620),'SM_Litter_1':lambda n:litter(n,2,520),
'SM_Rock_0':lambda n:rock(n,3,(2.3,1.7,1.5),12),'SM_Rock_1':lambda n:rock(n,7,(1.9,1.8,2.1),14),'SM_Rock_2':lambda n:rock(n,12,(3.0,2.0,1.25),13),'SM_Rock_3':lambda n:rock(n,18,(1.7,1.4,1.2),11),'SM_Rock_4':lambda n:rock(n,24,(2.4,2.2,2.6),16),
'SM_Meadow_0':lambda n:grass(n,1,66000,.25,.55,70,330),'SM_Meadow_1':lambda n:grass(n,2,64000,.21,.60,120,220),'SM_Meadow_2':lambda n:grass(n,3,66000,.28,.50,40,460),'SM_Meadow_3':lambda n:grass(n,4,60000,.20,.70,90,160),
'SM_WoodGrass_0':lambda n:grass(n,5,13000,.19,1.1,20,30),'SM_WoodGrass_1':lambda n:grass(n,6,10000,.22,1.2,10,40),'SM_Field':lambda n:field()}
for i in range(4): JOB['SM_Stones_%d'%i]=lambda n,i=i:stones(n,31+i*7,(14,20,26,11)[i],(.8,1.3,1.6,.55)[i])
for n,f in JOB.items():
    if only and not any(n.startswith(q[:-1]) if q.endswith('*') else n==q for q in only): continue
    f(n)
json.dump(INFO,open(J.replace('.json',part+'.json'),'w'),indent=1); print('ALL DONE')
