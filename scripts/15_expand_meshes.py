"""Concrete Maze, big version: sculpts the giant walls and the moss.  python 15_expand_meshes.py <project> <outdir>   (needs Blender's bpy)"""
import bpy,bmesh,numpy as np,math,sys,os,json
SRC,OUT=sys.argv[1],sys.argv[2]; os.makedirs(OUT,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
# the sculpting helpers are the ones the maze has always used
src=open(SRC+'/scripts/2_build.py').read(); a=src.index('# ---------- mesh helpers'); b=src.index('def steelmesh'); code=src[a:b].replace("B+'/textures/","SRC+'/textures/")
# ... with the 24 m wall height made a setting, so tall walls get grooves all the way up and evenly scaled concrete
def sub(x,y,n=1):
    global code
    assert code.count(x)==n,(x,code.count(x)); code=code.replace(x,y)
sub("g=[6,12,18]","g=[q for q in range(6,int(h)-2,6)]")
sub("v=np.clip(np.abs(zs)/max(h,1),0,.9999) if voff is None else np.clip((zs+voff)/24,0,.9999)","v=np.clip(np.abs(zs)/H,0,.9999)")
sub("dp=samp(tag,(u0+S)[None]%24,v[:,None]*24,24.)","dp=1.25*samp(tag,((u0+S)*24/H)[None]%24,v[:,None]*24,24.)")
sub("u=(u0+S)/24; u1=np.r_[u[1:],(u0+s0)/24]","u=(u0+S)/H; u1=np.r_[u[1:],(u0+s0)/H]")
class Mt:
    pass
MA=bpy.data.materials.new('M_ConcreteA'); MB=bpy.data.materials.new('M_ConcreteB'); MG=bpy.data.materials.new('M_Ground'); MI=bpy.data.materials.new('M_Ivy')
exec(code)
a=src.index('# foliage'); b=src.index('def ivy('); exec(src[a:b])
HT=(30.,38.,46.); T,TS,GAP=8.,6.,10.; made=[]
def moss(name,seed,h,cover):
    """A wall face grown over: thick mats spilling off the top and climbing from the ground, thin or bare between, with strands hanging free."""
    r=np.random.default_rng(seed); w=GAP; gx,gz=.25,.25; nx,nz=int(w/gx)+1,int(h/gz)+1
    def field(sx,sz):
        c=r.normal(size=(int(h/sz)+4,int(w/sx)+4)); z=np.arange(nz)*gz/sz; x=np.arange(nx)*gx/sx; i,j=z.astype(int),x.astype(int); fz,fx=[(t*t*(3-2*t)) for t in((z-i)[:,None],(x-j)[None])]
        return (c[i][:,j]*(1-fx)+c[i][:,j+1]*fx)*(1-fz)+(c[i+1][:,j]*(1-fx)+c[i+1][:,j+1]*fx)*fz
    f=field(2.6,6.)+.55*field(1.,2.2)+.3*field(.45,.7); d=np.arange(nz)[:,None]*gz                 # d = metres down from the top
    f=f+1.7*np.exp(-d/(h*.16))+1.5*np.exp(-(h-d)/(h*.10))+cover; dens=np.clip(f,0,1.6)
    n=r.poisson(dens*gx*gz*62); k=np.repeat(np.arange(n.size),n.ravel()); m=len(k); th=dens.ravel()[k]
    p=np.c_[(k%nx)*gx-w/2+r.uniform(-.5,.5,m)*gx,-(.02+.20*th*r.random(m)**.6),-(k//nx)*gz-r.random(m)*gz]
    top=r.random((int(w*T*26*.5),2)); q=np.c_[(top[:,0]-.5)*w,top[:,1]**1.6*T*.5,r.uniform(.03,.13,len(top))]; p=np.r_[p,q]
    sv=[];sf=[];bb=0
    for _ in range(26):                                                                             # strands
        x=r.uniform(-w/2,w/2); L=r.uniform(.10,.42)*h; t=np.arange(0,L,.08); o=r.uniform(.12,.34); xx=x+.10*np.sin(t*r.uniform(.3,.8)+r.uniform(0,6)); s=np.c_[xx,-o-.03*np.sin(t),-t]
        p=np.r_[p,s[r.random(len(s))<.9]+r.normal(0,.05,(1,3))]; c=s[::6]; c_=len(c); rad=np.linspace(.014,.004,c_)
        for a in range(3): sv.append(c+np.c_[np.cos(a*2.09)*rad,np.sin(a*2.09)*rad,np.zeros(c_)])
        i=np.arange(c_-1)
        for a in range(3): e=(a+1)%3; sf.append(np.c_[bb+a*c_+i,bb+e*c_+i,bb+e*c_+i+1,bb+a*c_+i+1])
        bb+=3*c_
    p[:,0]=np.clip(p[:,0],-w/2,w/2); p=p[p[:,2]>-h+.05]; n=len(p); up=p[:,2]>0; s=r.uniform(.10,.21,n)
    X,Tn,Nn=orient(n,r,.42); a=r.uniform(0,6.283,up.sum()); Nn[up]=np.array([0,0,1.]); Tn[up]=np.c_[np.cos(a),np.sin(a),0*a]; X[up]=np.cross(Tn[up],Nn[up])
    V=p[:,None]+s[:,None,None]*(LV[None,:,0,None]*X[:,None]+LV[None,:,1,None]*Tn[:,None]+LV[None,:,2,None]*Nn[:,None])
    g=r.random(n)[:,None]; c=np.array([.024,.055,.012])*(1-g)+np.array([.085,.135,.030])*g; old=r.random(n)<.06; c[old]=np.array([.15,.11,.035])
    sv=np.concatenate(sv); F=LF[None]+(np.arange(n)*9)[:,None,None]
    return mk(name,np.r_[V.reshape(-1,3),sv],[F.reshape(-1,3),np.concatenate(sf)+n*9],None,MI,np.r_[np.repeat(c,9,0),np.tile([.07,.05,.032],(len(sv),1))])
def close_bottom(me):
    bm=bmesh.new(); bm.from_mesh(me); e=[q for q in bm.edges if q.is_boundary]; bmesh.ops.holes_fill(bm,edges=e,sides=0); uv=bm.loops.layers.uv.active; bm.faces.ensure_lookup_table()
    for l in bm.faces[-1].loops: l[uv].uv=(l.vert.co.x/H,l.vert.co.y/H+.4)
    bm.to_mesh(me); bm.free()
for k,H in enumerate(HT):
    for v,t,u,st in(('A','A',0,'wall'),('B','B',5,'wall'),('R','AB'[k%2],9,'rib')): made.append(block('SM_GiantWall_%d%s'%(k,v),GAP,T,H,t,u,res=.16,style=st,chip=.07,seed=700+k*10+ord(v)))
    for v,t,u in(('A','A',3),('B','B',12)): made.append(block('SM_GiantPillar_%d%s'%(k,v),T+.5,T+.5,H+1.,t,u,res=.16,style='pillar',chip=.10,seed=800+k*10+ord(v)))
    for v,t,u in(('A','A',7),('B','B',2)): made.append(block('SM_GiantShift_%d%s'%(k,v),GAP,TS,H-.8,t,u,res=.16,style='rib',chip=.06,seed=900+k*10+ord(v)))
    for v,c in(('A',.30),('B',-.15)): made.append(moss('SM_Moss_%d%s'%(k,v),1000+k*10+ord(v),H,c-.12*k))
H=HT[2]; l=block('SM_GiantLintel',GAP+.1,T-.3,H,'A',4,z0=28.6,res=.16,style='plain',chip=.06,seed=990); close_bottom(l); made.append(l)
info={}
for me in made:
    n=me.name; o=bpy.data.objects.new(n,me); sc.collection.objects.link(o)
    if 'Col' in me.color_attributes:
        c=me.color_attributes['Col']; q=np.empty(len(c.data)*4,np.float32); c.data.foreach_get('color',q); q=np.sqrt(np.clip(q,0,1)); c.data.foreach_set('color',q); me.color_attributes.active_color=c
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_vertex_color='ACTIVE',export_active_vertex_color_when_no_material=True,export_animations=False,export_tangents=False)
    co=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); info[n]=dict(min=co.min(0).tolist(),max=co.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons)); print('##',n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',np.round(co.min(0),2),np.round(co.max(0),2),flush=True)
json.dump(info,open(OUT+'/meshes_giant.json','w'),indent=1)
bpy.ops.wm.save_as_mainfile(filepath=OUT+'/giant_parts.blend')
