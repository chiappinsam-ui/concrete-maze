
import bpy, bmesh, numpy as np, math, random, json, time
from mathutils import Vector, Matrix
B='C:/Users/Sam/Documents/ConcreteMaze'; t0=time.time()
def log(*a): print('##',round(time.time()-t0,1),*a,flush=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene; sc.name='ConcreteMaze'
N=11; P=12.; H=24.; C=5
# ---------- layout ----------
yard={(i,j) for i in range(4,7) for j in range(4,7)}
cells=[(i,j) for i in range(N) for j in range(N)]
def ed(a,b):
    (i,j),(k,l)=sorted((a,b)); return ('v',i,j) if k!=i else ('h',i,j)
def nb(c):
    for d in ((1,0),(-1,0),(0,1),(0,-1)):
        q=(c[0]+d[0],c[1]+d[1])
        if 0<=q[0]<N and 0<=q[1]<N: yield q
def bfs(opened,src):
    pr={src:None}; q=[src]
    for c in q:
        for n in nb(c):
            if n not in pr and ed(c,n) in opened: pr[n]=c; q.append(n)
    return pr
def path(pr,c):
    r=[]
    while c is not None: r.append(c); c=pr[c]
    return r[::-1]
alledges=sorted({ed(c,n) for c in cells for n in nb(c)})
inner={ed(a,b) for a in yard for b in nb(a) if b in yard}
doors=[('h',5,6),('h',5,3),('v',3,5),('v',6,5)]
yardwall={ed(a,b) for a in yard for b in nb(a) if b not in yard}
def coll(e,s): return (e[0],e[1]+(s if e[0]=='h' else 0),e[2]+(s if e[0]=='v' else 0))
best=None
for seed in range(600):
    R=random.Random(seed); op=set(inner)|set(doors)
    st=[(5,7)]; vis={(5,7)}|yard
    while st:
        c=st[-1]; o=[n for n in nb(c) if n not in vis]
        if not o: st.pop(); continue
        # favour long straight corridors
        if len(st)>1:
            d=(c[0]-st[-2][0],c[1]-st[-2][1]); f=(c[0]+d[0],c[1]+d[1])
            n=f if f in o and R.random()<.55 else R.choice(o)
        else: n=R.choice(o)
        op.add(ed(c,n)); vis.add(n); st.append(n)
    free=set(alledges)-inner-yardwall
    closed=[e for e in sorted(free) if e not in op]; R.shuffle(closed); used=set(); shift=[]
    cand=[(e,1) for e in closed]+[(e,0) for e in sorted(op) if e in free]; R.shuffle(cand); cnt=[0,0]
    for e,k in cand:
        if cnt[k]>=9 or e in used: continue
        for s in R.sample((1,-1),2):
            h=coll(e,s)
            if h in free and h not in op and h not in used and h!=e:
                used|={e,h}; shift.append((e,s,k)); cnt[k]+=1; break
    opB=(op|{e for e,s,k in shift if k==1})-{e for e,s,k in shift if k==0}
    pa,pb=bfs(op,(5,5)),bfs(opB,(5,5))
    if len(pa)<N*N or len(pb)<N*N-2 or min(cnt)<8: continue
    ex=max([c for c in cells if c[1]==N-1],key=lambda c:len(path(pa,c)))
    if ex not in pb: continue
    A_,B_=path(pa,ex),path(pb,ex)
    changed=any(ed(a,b) not in opB for a,b in zip(A_,A_[1:]))
    if not changed: continue
    score=len(A_)+len(B_)-1.2*len(set(A_)&set(B_))
    if best is None or score>best[0]: best=(score,seed,op,opB,shift,ex,A_,B_)
score,seed,op,opB,shift,ex,A_,B_=best
log('seed',seed,'pathA',len(A_),'pathB',len(B_),'exit',ex,'shifters',len(shift))
shE={e for e,_,_ in shift}
exitE=('h',ex[0],N-1)
def isstraight(c):
    f=lambda O:{(n[0]-c[0],n[1]-c[1]) for n in nb(c) if ed(c,n) in O}
    a,b=f(op),f(opB)
    if any(ed(c,n) in shE for n in nb(c)): return None
    if a==b=={(1,0),(-1,0)}: return 'x'
    if a==b=={(0,1),(0,-1)}: return 'y'
pits=[]
for c in A_[2:-2]+[c for c in cells if c not in A_]:
    if c in yard: continue
    o=isstraight(c)
    if o and all(abs(c[0]-q[0])+abs(c[1]-q[1])>2 for q,_ in pits) and all(ed(c,n) not in doors for n in nb(c)): pits.append((c,o))
    if len(pits)==4: break
log('pits',pits)
pitc={c for c,_ in pits}
def cx(c): return (P*(c[0]-C),P*(c[1]-C))
def epos(e):
    x,y=P*(e[1]-C),P*(e[2]-C); return (x+6,y,math.pi/2) if e[0]=='v' else (x,y+6,0.)
# ---------- materials ----------
def img(n,cs):
    ext='png' if n.endswith('_N') else 'jpg'; i=bpy.data.images.load(B+'/textures/%s.%s'%(n,ext),check_existing=True); i.colorspace_settings.name=cs; return i
def pbr(name,tex,metal=False,ns=1.):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']
    def T(s,cs,y):
        n=nt.nodes.new('ShaderNodeTexImage'); n.image=img(tex+s,cs); n.location=(-700,y); return n
    nt.links.new(T('_BC','sRGB',400).outputs[0],b.inputs['Base Color'])
    nt.links.new(T('_R','Non-Color',100).outputs[0],b.inputs['Roughness'])
    if metal: nt.links.new(T('_M','Non-Color',-200).outputs[0],b.inputs['Metallic'])
    nm=nt.nodes.new('ShaderNodeNormalMap'); nm.location=(-350,-500); nm.inputs[0].default_value=ns
    nt.links.new(T('_N','Non-Color',-500).outputs[0],nm.inputs[1]); nt.links.new(nm.outputs[0],b.inputs['Normal'])
    return m
MA=pbr('M_ConcreteA','T_ConcreteA'); MB=pbr('M_ConcreteB','T_ConcreteB'); MG=pbr('M_Ground','T_Ground'); MS=pbr('M_Steel','T_Steel',True)
def leafmat(name,tr):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']
    a=nt.nodes.new('ShaderNodeVertexColor'); a.layer_name='Col'; nt.links.new(a.outputs[0],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.55
    t=nt.nodes.new('ShaderNodeBsdfTranslucent'); nt.links.new(a.outputs[0],t.inputs[0]); x=nt.nodes.new('ShaderNodeMixShader'); x.inputs[0].default_value=tr
    nt.links.new(b.outputs[0],x.inputs[1]); nt.links.new(t.outputs[0],x.inputs[2]); nt.links.new(x.outputs[0],nt.nodes['Material Output'].inputs[0]); return m
MI=leafmat('M_Ivy',.35); MGR=leafmat('M_Grass',.4)
MW=bpy.data.materials.new('M_Water'); MW.use_nodes=True; b=MW.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(.008,.011,.009,1); b.inputs['Roughness'].default_value=.04
# ---------- mesh helpers ----------
def mk(name,v,f,uv=None,mat=None,col=None,sharp=None):
    me=bpy.data.meshes.new(name); v=np.asarray(v,np.float32); me.vertices.add(len(v)); me.vertices.foreach_set('co',v.ravel())
    if isinstance(f,np.ndarray): f=[f]
    li=[];st=[];p=0
    for a in f:
        a=np.asarray(a,np.int32)
        li.append(a.ravel()); k=a.shape[1]; st.append(p+np.arange(len(a))*k); p+=a.size
    li=np.concatenate(li); st=np.concatenate(st).astype(np.int32)
    me.loops.add(len(li)); me.loops.foreach_set('vertex_index',li); me.polygons.add(len(st)); me.polygons.foreach_set('loop_start',st)
    me.update(calc_edges=True)
    if uv is not None: l=me.uv_layers.new(name='UVMap'); l.data.foreach_set('uv',np.asarray(uv,np.float32).ravel())
    if col is not None:
        c=me.color_attributes.new('Col','FLOAT_COLOR','POINT'); c.data.foreach_set('color',np.c_[col,np.ones(len(col))].astype(np.float32).ravel())
    if mat: me.materials.append(mat)
    me.validate()
    if sharp: me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(sharp))
    return me
geo={t:np.load(B+'/textures/geo%s.npy'%t) for t in 'ABG'}
def samp(t,u,v,L):
    g=geo[t]; n=g.shape[0]; return g[(v/L*n).astype(int)%n,(u/L*n).astype(int)%n]
def ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def block(name,w,d,h,tag='A',u0=0,res=.1,z0=-.4,style='wall',chip=.05,voff=None,seed=0):
    r=np.random.default_rng(seed+int(w*10+d*7+h*3)); lens=[w,d,w,d]
    cor=np.array([(-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2)]); dr=np.array([(1,0),(0,1),(-1,0),(0,-1)]); nr=np.array([(0,-1),(1,0),(0,1),(-1,0)])
    Pp=[];Nn=[];S=[];D=[];K=[];X=[];LL=[];s0=0
    for k in range(4):
        L=lens[k]; m=max(3,round(L/res)); t=np.arange(m)/m
        Pp.append(cor[k]+dr[k]*(t*L)[:,None]); n=np.repeat(nr[k][None].astype(float),m,0); n[0]+=nr[k-1]; Nn.append(n)
        S.append(s0+t*L); D.append(np.minimum(t,1-t)*L); K.append(np.where(t<.5,k,(k+1)%4)); X.append(t*L-L/2); LL.append(np.full(m,L)); s0+=L
    Pp=np.concatenate(Pp);Nn=np.concatenate(Nn);S=np.concatenate(S);D=np.concatenate(D);K=np.concatenate(K);X=np.concatenate(X);LL=np.concatenate(LL)
    zs=np.linspace(z0,h-.07,max(2,round((h-z0)/res))); g=[]
    if style in('wall','rib'): g=[6,12,18]
    for q in g: zs=np.r_[zs[np.abs(zs-q)>.3],q-.24,q-.2,q-.1,q,q+.1,q+.2,q+.24]
    zs=np.sort(zs); zs=np.r_[zs,h]
    Z=zs[:,None]; v=np.clip(np.abs(zs)/max(h,1),0,.9999) if voff is None else np.clip((zs+voff)/24,0,.9999)
    dp=samp(tag,(u0+S)[None]%24,v[:,None]*24,24.)*(1-np.exp(-D/.15))[None]
    for q in g: dp=dp-.13*(np.abs(Z-q)<.21)
    if style in('wall','rib','pillar') : dp=dp+.07*(Z<1.25)
    if style=='rib':
        for q in (-2.,0.,2.): dp=dp-.2*((np.abs(X-q)<.24)&(LL>5))[None]*((Z>1.3)&(Z<h-1.2)&(np.abs((Z%6)-3)<2.5))
    if style=='door':
        a=(np.abs(X)<LL/2-.45)[None]&(np.abs((Z%4.4)-2.2)<1.75)&(LL>3)[None]; dp=dp-.22*a
        dp=dp+.10*((np.abs(X)<.35)[None]&(LL>3)[None]&(Z>.3))
    ch=[]
    for k in range(4):
        kz=np.cumsum(r.lognormal(-1.1,.8,600))+z0-1; a=np.interp(zs,kz,r.random(600)); kb=np.cumsum(r.lognormal(-2.6,.6,1500))+z0-1; b=np.interp(zs,kb,r.random(1500)); lo=np.interp(zs,np.arange(z0-3,h+6,2.7),r.random(len(np.arange(z0-3,h+6,2.7))))
        ch.append(.25+.45*b+.8*ss(.45,.8,a)*b+2.4*ss(.86,.99,a)*ss(.45,.8,lo)*(.5+.7*b))
    ch=np.array(ch)[K].T*chip
    dp=dp-ch*np.exp(-(D/ (.05+ch*.9))**1.5)
    tn=np.interp(S,np.arange(0,s0+1,.13),r.random(len(np.arange(0,s0+1,.13)))); tb=np.interp(S,np.arange(0,s0+2,.9),r.random(len(np.arange(0,s0+2,.9))))
    te=(.3+tn+3*ss(.7,.95,tb))*chip*1.2
    dp=dp-te[None]*np.exp(-np.clip(h-Z,0,None)/.12); dp[-1]-=.04
    zv=np.repeat(Z,len(S),1); zv[-1]-=te*.6; zv[-2]-=te*.6
    V=np.stack([Pp[:,0][None]+Nn[:,0][None]*dp,Pp[:,1][None]+Nn[:,1][None]*dp,zv],-1).reshape(-1,3)
    n=len(S); R=len(zs); c=np.arange(n); c1=(c+1)%n; rr=np.arange(R-1)[:,None]*n
    Q=np.stack([rr+c,rr+c1,rr+n+c1,rr+n+c],-1).reshape(-1,4)
    u=(u0+S)/24; u1=np.r_[u[1:],(u0+s0)/24]; o=np.ones((R-1,1)); 
    U=np.stack([np.stack([o*u,o*u1,o*u1,o*u],-1),np.stack([v[:-1,None]*np.ones(n)]*2+[v[1:,None]*np.ones(n)]*2,-1)],-1).reshape(-1,2)
    top=((R-1)*n+c)[None]; tv=V[top[0]]; U=np.r_[U,np.c_[tv[:,0]/12+u0/9,tv[:,1]/12+u0/7]]
    big=h>4
    if not big: U[-n:]=np.c_[tv[:,0]/24+.3,tv[:,1]/24+.35]
    me=mk(name,V,[Q,top],U,MA if tag=='A' else MB,sharp=38)
    if big: me.materials.append(MG); me.polygons[len(me.polygons)-1].material_index=1
    return me
def steelmesh(name,parts):
    bm=bmesh.new()
    for p in parts:
        k=p[0]
        if k=='box':
            _,c,s=p; r=bmesh.ops.create_cube(bm,size=1); vs=r['verts']
            for q in vs: q.co=Vector((q.co.x*s[0]+c[0],q.co.y*s[1]+c[1],q.co.z*s[2]+c[2]))
            es=list({e for q in vs for e in q.link_edges}); bmesh.ops.bevel(bm,geom=es,offset=min(.02,min(s)*.2),segments=2,affect='EDGES',profile=.5)
        else:
            _,c,rad,ln,ax=p; M=Matrix.Translation(c)@{'x':Matrix.Rotation(math.pi/2,4,'Y'),'y':Matrix.Rotation(math.pi/2,4,'X'),'z':Matrix()}[ax]
            r=bmesh.ops.create_cone(bm,cap_ends=True,segments=32 if rad>.1 else 6,radius1=rad,radius2=rad,depth=ln,matrix=M)
            es=[e for e in {e for q in r['verts'] for e in q.link_edges} if any(len(f.verts)>4 for f in e.link_faces)]
            bmesh.ops.bevel(bm,geom=es,offset=rad*.12,segments=2,affect='EDGES',profile=.5)
    uv=bm.loops.layers.uv.new('UVMap')
    for f in bm.faces:
        n=[abs(q) for q in f.normal]; a=n.index(max(n)); i,j=[(1,2),(0,2),(0,1)][a]
        for l in f.loops: l[uv].uv=(l.vert.co[i]/4,l.vert.co[j]/4)
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(MS); me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(35)); return me
# foliage
def orient(n,rng,tilt,base=(0,-1,0)):
    nn=np.array(base)+rng.normal(0,tilt,(n,3)); nn/=np.linalg.norm(nn,axis=1)[:,None]
    dn=np.array([0,0,-1.])+rng.normal(0,.45,(n,3)); t=dn-(dn*nn).sum(1)[:,None]*nn; t/=np.linalg.norm(t,axis=1)[:,None]; return np.cross(t,nn),t,nn
LV=np.array([(0,0,0),(-.42,.02,-.05),(-.52,.38,-.08),(-.24,.55,-.02),(0,1,-.1),(.24,.55,-.02),(.52,.38,-.08),(.42,.02,-.05),(0,.4,.06)])
LF=np.array([(8,0,1),(8,1,2),(8,2,3),(8,3,4),(8,4,5),(8,5,6),(8,6,7),(8,7,0)])
def ivy(name,seed,ns,lmin,lmax,wd=7.6):
    r=np.random.default_rng(seed); pos=[];sv=[];sf=[];sc_=[];b=0; cl=r.uniform(-wd/2,wd/2,5); cl_l=r.uniform(.35,1,5)
    for _ in range(ns):
        k=r.integers(5); x=np.clip(cl[k]+r.normal(0,.75),-wd/2,wd/2); L=r.uniform(lmin,lmax)*cl_l[k]*r.uniform(.5,1); t=np.arange(-1.4*r.random(),L,.05); n=len(t)
        w=np.cumsum(r.normal(0,.012,n)); w=np.convolve(np.pad(w,4,'edge'),np.ones(9)/9,'valid'); xx=np.clip(x+w+.12*np.sin(t*r.uniform(.4,1.2)+r.uniform(0,6)),-wd/2,wd/2)
        y=np.where(t<0,-t,-r.uniform(.03,.16)); z=np.where(t<0,.05,-t); p=np.c_[xx,y,z]
        m=r.random(n)<np.clip(1.25-.6*np.clip(t,0,None)/L,.4,1); pos.append(p[m]+r.normal(0,(.06,.035,.03),(m.sum(),3)))
        q=p[::4]; n=len(q)
        if n<2: continue
        rad=np.linspace(.011,.003,n); 
        for a in range(3): sv.append(q+np.c_[np.cos(a*2.09)*rad,np.sin(a*2.09)*rad-.0,np.zeros(n)])
        i=np.arange(n-1)
        for a in range(3): e=(a+1)%3; sf.append(np.c_[b+a*n+i,b+e*n+i,b+e*n+i+1,b+a*n+i+1])
        b+=3*n
    pos=np.concatenate(pos); pos[:,1]=np.where(pos[:,2]<0,np.minimum(pos[:,1],-.03),pos[:,1]); n=len(pos); s=r.uniform(.07,.15,n)
    X,T,Nn=orient(n,r,.38); up=pos[:,2]>0; Nn[up]=np.array([0,0,1.]); T[up]=np.c_[r.normal(0,1,(up.sum(),2)),np.zeros(up.sum())]; T[up]/=np.linalg.norm(T[up],axis=1)[:,None]; X[up]=np.cross(T[up],Nn[up])
    V=pos[:,None]+s[:,None,None]*(LV[None,:,0,None]*X[:,None]+LV[None,:,1,None]*T[:,None]+LV[None,:,2,None]*Nn[:,None])
    g=r.random(n)[:,None]; c=np.array([.028,.062,.012])*(1-g)+np.array([.085,.14,.028])*g; old=r.random(n)<.05; c[old]=np.array([.16,.10,.03]); 
    sv=np.concatenate(sv); F=LF[None]+(np.arange(n)*9)[:,None,None]
    return mk(name,np.r_[V.reshape(-1,3),sv],[F.reshape(-1,3),np.concatenate(sf)+n*9],None,MI,np.r_[np.repeat(c,9,0),np.tile([.07,.05,.032],(len(sv),1))])
def grass(r,pts,nb_,hmin,hmax,spread):
    n=len(pts)*nb_; o=np.repeat(pts,nb_,0)+np.c_[r.normal(0,spread,(n,2)),np.zeros(n)]; h=r.uniform(hmin,hmax,n)*np.repeat(r.uniform(.6,1.2,len(pts)),nb_)
    a=r.uniform(0,6.283,n); w=r.uniform(.003,.0065,n)*(1+h); be=r.uniform(.15,.9,n)*h; d=np.c_[np.cos(a),np.sin(a),0*a]; q=np.c_[-np.sin(a),np.cos(a),0*a]; V=[]
    for t in (0,.35,.7): c=o+d*(be*t*t)[:,None]+np.c_[0*a,0*a,h*t*(1-.25*t)]; k=(w*(1-t*.6))[:,None]*q; V+=[c-k,c+k]
    V.append(o+d*be[:,None]+np.c_[0*a,0*a,h*.75]); V=np.stack(V,1).reshape(-1,3); b=(np.arange(n)*7)[:,None]
    g=r.random(n)[:,None]; c=np.array([.05,.085,.018])*(1-g)+np.array([.13,.165,.045])*g; dry=r.random(n)<.22; c[dry]=np.array([.27,.21,.09])*r.uniform(.6,1.1,(dry.sum(),1))
    return V,[(b+np.array([[0,1,3,2]])),(b+np.array([[2,3,5,4]])),(b+np.array([[4,5,6]]))],np.repeat(c,7,0)
def gmesh(name,r,pts,*a):
    V,F,c=grass(r,pts,*a); return mk(name,V,[np.r_[F[0],F[1]],F[2]],None,MGR,c)
bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=3,radius=1); IV=np.array([v.co[:] for v in bm.verts]); IF=np.array([[v.index for v in f.verts] for f in bm.faces]); bm.free()
def chunks(name,r,pts,sizes,mat):
    V=[];F=[];U=[]
    for i,(p,s) in enumerate(zip(pts,sizes)):
        k=r.integers(9,15); n=r.normal(size=(k,3)); n/=np.linalg.norm(n,axis=1)[:,None]; d=r.uniform(.55,1,k); dt=IV@n.T
        rad=np.min(np.where(dt>.05,d/np.maximum(dt,.05),9),1); rad=np.minimum(rad,1.25)*(1+.02*r.normal(size=len(IV)))
        v=IV*rad[:,None]*np.array([1,r.uniform(.6,1),r.uniform(.4,.75)])*s; a=r.uniform(0,6.28); v=np.c_[v[:,0]*np.cos(a)-v[:,1]*np.sin(a),v[:,0]*np.sin(a)+v[:,1]*np.cos(a),v[:,2]+s*.22]+p
        V.append(v); F.append(IF+i*len(IV)); f=v[IF]; nn=np.abs(np.cross(f[:,1]-f[:,0],f[:,2]-f[:,0])).argmax(1); o=np.array([(1,2),(0,2),(0,1)])[nn]
        U.append(np.stack([np.take_along_axis(f,np.repeat(o[:,None,j:j+1],3,1),2)[...,0] for j in(0,1)],-1)/24+np.array([r.random(),.42]))
    return mk(name,np.concatenate(V),np.concatenate(F),np.concatenate(U).reshape(-1,2),mat,sharp=28)
log('building modules')
WALL=[block('SM_Wall_%02d'%i,8,4,H,t,u,style=s,seed=i) for i,(t,u,s) in enumerate([('A',0,'wall'),('A',8,'wall'),('B',0,'wall'),('B',8,'wall'),('A',4,'rib'),('B',4,'rib')])]
PIL=[block('SM_Pillar_%02d'%i,4.3,4.3,H+.7,t,u,style='pillar',chip=.075,seed=20+i) for i,(t,u) in enumerate([('A',0),('A',14),('B',2),('B',16)])]
SHF=[block('SM_ShiftWall_%02d'%i,8,3.1,H-.8,t,u,style='rib',seed=40+i) for i,(t,u) in enumerate([('A',2),('B',10)])]
LEAF=[block('SM_DoorLeaf_%s'%n,4,2.3,H-1.2,t,u,style='door',z0=.06,seed=50+i) for i,(n,t,u) in enumerate([('L','A',10),('R','B',6)])]
PLAT=block('SM_Platform',4.6,4.6,1.3,'A',3,style='plain',z0=0,chip=.028,voff=9,seed=60)
LINS=block('SM_PitSide',12,2,0.0,'B',0,style='plain',z0=-14,voff=14,res=.14,chip=.03,seed=61); LINE=block('SM_PitEnd',8.2,1,.14,'A',4,style='plain',z0=-14,voff=14,res=.12,chip=.018,seed=62)
g=121; q=np.linspace(-6,6,g); X,Y=np.meshgrid(q,q); Z=samp('G',(X+6)%12,(Y+6)%12,12.); i=np.arange((g-1))[:,None]*g+np.arange(g-1); F=np.stack([i,i+1,i+g+1,i+g],-1).reshape(-1,4); V=np.c_[X.ravel(),Y.ravel(),Z.ravel()]
GRD=mk('SM_Ground',V,F,(V[F.ravel()][:,:2]+6)/12,MG,sharp=80)
hs=[1.2,3.4,5.6,7.8,10,12.2,14.4,16.6,18.8,21]
def leafsteel(s,o):
    p=[]
    for k,z in enumerate(hs):
        if k%2==o: p.append(('cyl',(s*2.45,0,z),.3,1.9,'x')); p.append(('cyl',(s*1.98,0,z),.46,.12,'x'))
    for z in (.45,4.4,8.8,13.2,17.6,22.2):
        for y in (-1.27,1.27):
            p.append(('box',(0,y,z),(3.96,.09,.42)))
            for x in np.linspace(-1.75,1.75,8): p.append(('cyl',(x,y*1.045,z),.055,.07,'y'))
    p.append(('box',(s*1.98,0,11.4),(.1,1.9,22.4))); return p
LS=[steelmesh('SM_DoorSteel_L',leafsteel(1,0)),steelmesh('SM_DoorSteel_R',leafsteel(-1,1))]
fr=[('box',(0,y,.03),(16.2,.16,.12)) for y in(-.75,.75)]
for x in(-3.86,3.86):
    for y in(-1.5,1.5): fr.append(('box',(x,y,11.6),(.3,.34,23.2))); fr+= [('cyl',(x*.957,y,z),.05,.08,'x') for z in np.arange(.8,23,1.1)]
FRAME=steelmesh('SM_DoorFrame',fr)
RAIL=steelmesh('SM_ShiftRail',[('box',(0,y,.02),(8,.14,.12)) for y in(-1.0,1.0)])
ps=[('box',(0,y,.95),(4.72,.08,.34)) for y in(-2.32,2.32)]+[('box',(x,0,.95),(.08,4.72,.34)) for x in(-2.32,2.32)]+[('cyl',(0,0,-7),.85,14,'z'),('cyl',(0,0,-.35),1.35,.7,'z')]
ps+=[('cyl',(x,y*1.02,.95),.05,.08,'y') for x in np.linspace(-2,2,6) for y in(-2.34,2.34)]+[('cyl',(x*1.02,y,.95),.05,.08,'x') for y in np.linspace(-2,2,6) for x in(-2.34,2.34)]
PST=steelmesh('SM_PlatformSteel',ps)
IVY=[ivy('SM_Ivy_%d'%i,200+i,n,a,b) for i,(n,a,b) in enumerate([(130,5,13),(80,3,9),(170,9,20),(60,4,15)])]
log('ivy',[len(m.polygons) for m in IVY])
STR=[];RUB=[]
for k in range(4):
    r=np.random.default_rng(300+k); n=85; p=np.c_[r.uniform(-3.9,3.9,n),-np.abs(r.normal(0,.35,n))-.02,np.zeros(n)]; p=p[np.sin(p[:,0]*1.9+k*2)+r.normal(0,.5,n)>-.4]
    STR.append(gmesh('SM_GrassStrip_%d'%k,r,p,26,.12,.48,.05))
    n=55; RUB.append(chunks('SM_Rubble_%d'%k,r,np.c_[r.uniform(-3.9,3.9,n),-np.abs(r.normal(0,.55,n))-.05,np.zeros(n)],np.clip(r.lognormal(-2.9,.65,n),.02,.3),MA))
YG=[]
for k in range(2):
    r=np.random.default_rng(400+k); p=np.c_[r.uniform(-6,6,(3400,2)),np.zeros(3400)]; m=np.sin(p[:,0]*.52+1.0)+np.sin(p[:,1]*.52*2+k)+r.normal(0,.6,3400)>-.9; YG.append(gmesh('SM_GrassPatch_%d'%k,r,p[m],20,.10,.42,.08))
r=np.random.default_rng(500); BIG=[chunks('SM_Boulder_%d'%k,r,np.c_[r.normal(0,.9,(9,2)),np.zeros(9)],np.r_[r.uniform(.6,1.1,2),r.uniform(.12,.4,7)],[MA,MB][k%2]) for k in range(3)]
log('modules done')
# ---------- assembly ----------
def coll_(n):
    c=bpy.data.collections.new(n); sc.collection.children.link(c); return c
K={n:coll_(n) for n in('Walls','Doors','ShiftingWalls','Platforms','Ground','Foliage','Lighting')}
def put(n,me,loc,rot=0,c='Walls',par=None,sca=None):
    o=bpy.data.objects.new(n,me); K[c].objects.link(o); o.location=loc; o.rotation_euler=(0,0,rot) if not isinstance(rot,tuple) else rot
    if par: o.parent=par
    if sca: o.scale=sca
    return o
R=random.Random(77); pi=math.pi
bound=[('v',-1,j) for j in range(N)]+[('v',N-1,j) for j in range(N)]+[('h',i,-1) for i in range(N)]+[('h',i,N-1) for i in range(N)]
static=[e for e in sorted(set(alledges)-op)+bound if e not in shE and e not in doors and e!=exitE]
def faces(e):
    x,y,a=epos(e)
    for s in(0,1): yield x,y,a+pi*s
for e in static:
    x,y,a=epos(e); put('Wall_%s_%d_%d'%e,R.choice(WALL),(x,y,0),a+R.choice((0,pi)))
    c1,c2=((e[1],e[2]),(e[1]+1,e[2])) if e[0]=='v' else ((e[1],e[2]),(e[1],e[2]+1))
    for (x,y,a) in faces(e):
        out=(math.sin(a),-math.cos(a)); cc=(round((x+out[0]*6)/P)+C,round((y+out[1]*6)/P)+C); f=lambda d:(x+out[0]*d,y+out[1]*d)
        if R.random()<.42: put('Ivy',R.choice(IVY),(*f(2.02),H-.02),a,'Foliage')
        if cc in pitc: continue
        put('GrassStrip',R.choice(STR),(*f(2.05),.0),a,'Foliage')
        if R.random()<.75: put('Rubble',R.choice(RUB),(*f(2.1),0),a,'Foliage')
for i in range(-1,N):
    for j in range(-1,N):
        if i in(4,5) and j in(4,5): continue
        put('Pillar_%d_%d'%(i,j),R.choice(PIL),(P*(i-C)+6,P*(j-C)+6,0),R.randrange(4)*pi/2)
for i in range(-4,N+4):
    for j in range(-4,N+4):
        if (i,j) in pitc: continue
        x,y=cx((i,j)); ins=0<=i<N and 0<=j<N; put('Ground_%d_%d'%(i,j),GRD,(x,y,0),0 if ins else R.randrange(4)*pi/2,'Ground')
        if not ins: put('OuterGrass',R.choice(YG),(x,y,0),R.randrange(4)*pi/2,'Foliage')
        if (i,j) in yard: put('YardGrass',R.choice(YG),(x,y,0),R.randrange(4)*pi/2,'Foliage')
        elif 0<=i<N and 0<=j<N and R.random()<.14: put('Boulders',R.choice(BIG),(x+R.choice((-1,1))*2.6,y+R.choice((-1,1))*2.6,0),R.uniform(0,6),'Foliage')
def key(o,path,fr,vals):
    for f,v in zip(fr,vals): setattr(o,path,v); o.keyframe_insert(path,frame=f)
sc.frame_start=1; sc.frame_end=480; sc.render.fps=24
def door(n,e,t):
    x,y,a=epos(e); root=put(n,None,(x,y,0),a,'Doors'); root.empty_display_size=2; put(n+'_Frame',FRAME,(0,0,0),0,'Doors',root)
    for k,s in((0,-1),(1,1)):
        l=put(n+'_Leaf'+'LR'[k],LEAF[k],(s*2,0,0),0,'Doors',root); put(n+'_Steel'+'LR'[k],LS[k],(0,0,0),0,'Doors',l)
        key(l,'location',(1,t,t+130,375,470,480),[(s*2,0,0)]*2+[(s*6.06,0,0)]*2+[(s*2,0,0)]*2)
for i,(n,e) in enumerate(zip(('Door_North','Door_South','Door_West','Door_East'),doors)): door(n,e,20+i*6)
door('Exit_Gate',exitE,150)
for i,(e,s,k) in enumerate(shift):
    x,y,a=epos(e); hx,hy,_=epos(coll(e,s)); p=(x,y,0); q=(hx,hy,0); s0,s1=(p,q) if k else (q,p); t=60+(i*37)%110
    o=put('ShiftWall_%02d_%s'%(i,'opens' if k else 'closes'),SHF[i%2],s0,a,'ShiftingWalls'); key(o,'location',(1,t,t+120,345,465,480),[s0,s0,s1,s1,s0,s0]); put('ShiftRail_%02d'%i,RAIL,p,a,'ShiftingWalls')
    hh=coll(e,s); 
WP=mk('SM_PitWater',[(-6,-6,0),(6,-6,0),(6,6,0),(-6,6,0)],np.array([[0,1,2,3]]),[(0,0),(1,0),(1,1),(0,1)],MW)
for i,(c,o) in enumerate(pits):
    x,y=cx(c); a=0 if o=='x' else pi/2; root=put('Pit_%d'%i,None,(x,y,0),a,'Platforms')
    for s in(-1,1): put('PitSide',LINS,(0,s*5,0),0 if s>0 else pi,'Platforms',root); put('PitEnd',LINE,(s*6.45,0,0),pi/2,'Platforms',root)
    put('PitWater',WP,(0,0,-11.5),0,'Platforms',root)
    for k,s in enumerate((-1,1)):
        p=put('Platform_%d_%d'%(i,k),PLAT,(s*2.75,0,-1.3),0,'Platforms',root); put('PlatformSteel',PST,(0,0,0),0,'Platforms',p)
        lo,hi=-6.2,-1.3; z=[hi,lo,hi,lo,hi] if k==0 else [lo,hi,lo,hi,lo]; key(p,'location',(1,121,241,361,481),[(s*2.75,0,q) for q in z])
json.dump(dict(seed=seed,N=N,pitch=P,height=H,exit=ex,pathA=A_,pathB=B_,pits=pits,shift=shift,openA=sorted(op),openB=sorted(opB),exitE=exitE),open(B+'/export/layout.json','w'))
# ---------- light ----------
w=bpy.data.worlds.new('Sky'); sc.world=w; w.use_nodes=True; nt=w.node_tree; sk=nt.nodes.new('ShaderNodeTexSky'); bg=nt.nodes.get('Background') or nt.nodes.new('ShaderNodeBackground')
types=[i.identifier for i in sk.bl_rna.properties['sky_type'].enum_items]; log('sky',types)
sk.sky_type='MULTIPLE_SCATTERING' if 'MULTIPLE_SCATTERING' in types else types[0]
sk.sun_disc=False; sk.sun_elevation=math.radians(43); sk.sun_rotation=math.radians(0)
hs_=nt.nodes.new('ShaderNodeHueSaturation'); hs_.inputs['Saturation'].default_value=.62; nt.links.new(sk.outputs[0],hs_.inputs['Color']); nt.links.new(hs_.outputs[0],bg.inputs[0]); bg.inputs[1].default_value=.72
sun=bpy.data.lights.new('Sun','SUN'); sun.energy=11; sun.angle=math.radians(.6); sun.color=(1,.9,.76); so=bpy.data.objects.new('Sun',sun); K['Lighting'].objects.link(so); so.rotation_euler=(math.radians(47),0,math.radians(180+19))
bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1); me=bpy.data.meshes.new('Haze'); bm.to_mesh(me); bm.free(); hz=put('Haze',me,(0,0,18),0,'Lighting',None,(330,330,66)); hm=bpy.data.materials.new('M_Haze'); hm.use_nodes=True; hn=hm.node_tree; hn.nodes.remove(hn.nodes['Principled BSDF']); vs=hn.nodes.new('ShaderNodeVolumeScatter'); vs.inputs['Density'].default_value=.0026; vs.inputs['Anisotropy'].default_value=.55; hn.links.new(vs.outputs[0],hn.nodes['Material Output'].inputs['Volume']); me.materials.append(hm); hz.display_type='WIRE'
# ---------- cameras ----------
def cam(n,loc,tgt,lens):
    c=bpy.data.cameras.new(n); c.lens=lens; c.clip_end=1500; o=bpy.data.objects.new(n,c); K['Lighting'].objects.link(o); o.location=loc; o.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); return o
runs=[]
for c in cells:
    if c in yard or c in pitc: continue
    for d in((1,0),(-1,0),(0,1),(0,-1)):
        k=[c]
        while True:
            n=(k[-1][0]+d[0],k[-1][1]+d[1])
            if n in cells and n not in yard and ed(k[-1],n) in op and n not in pitc: k.append(n)
            else: break
        runs.append((len(k),c,d))
runs.sort(key=lambda q:(q[2][0]!=0,-q[0],-q[2][1])); log('runs',runs[:6])
L,c,d=runs[0]; x,y=cx(c); cam('Cam_Corridor',(x-d[0]*3+d[1]*1.6,y-d[1]*3+d[0]*1.6,1.75),(x+d[0]*40,y+d[1]*40,6.5),20)
cam('Cam_Doors',(-3.4,14.2,1.7),(.6,-20,8.8),19)
cam('Cam_Aerial',(-95,-120,88),(0,-4,0),30)
c,o=sorted(pits,key=lambda q:q[1]!='y')[0]; x,y=cx(c); dd=(1,0) if o=='x' else (0,1); cam('Cam_Platforms',(x+dd[0]*9.6+dd[1]*2.2,y+dd[1]*9.6+dd[0]*2.2,2.7),(x-dd[0]*3,y-dd[1]*3,-.6),19)
e,s,k=[q for q in shift if q[2]==1 and q[0][0]=='h'][0]; x,y,a=epos(e); n=(0,1); cam('Cam_ShiftWall',(x+n[0]*7.4+math.cos(a)*3,y+n[1]*7.4+math.sin(a)*3,1.7),(x,y,5),17)
sc.camera=bpy.data.objects['Cam_Doors']
# ---------- render settings ----------
sc.render.engine='CYCLES'; cy=sc.cycles; pr=bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type='OPTIX'; pr.get_devices()
for d in pr.devices: d.use=(d.type=='OPTIX')
cy.device='GPU'; cy.samples=128; cy.use_adaptive_sampling=True; cy.adaptive_threshold=.02; cy.use_denoising=True; cy.denoiser='OPTIX' if True else 'OPENIMAGEDENOISE'; cy.max_bounces=12; cy.diffuse_bounces=6; cy.volume_bounces=1; cy.sample_clamp_indirect=6
sc.view_settings.view_transform='AgX'; sc.view_settings.exposure=-.7; sc.view_settings.look='AgX - Medium High Contrast'
sc.render.resolution_x=1920; sc.render.resolution_y=1080
bpy.ops.wm.save_as_mainfile(filepath=B+'/ConcreteMaze.blend',compress=True); log('routes: all reachable A',len(bfs(op,(5,5))),'B',len(bfs(opB,(5,5))),'of',N*N,'| pathA cut in B:',sum(ed(a,b) not in opB for a,b in zip(A_,A_[1:])),'| pits on A',[c for c,_ in pits if c in A_],'on B',[c for c,_ in pits if c in B_]); log('SAVED objects',len(bpy.data.objects))
