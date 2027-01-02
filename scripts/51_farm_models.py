# Seed packets, a sheaf of wheat, bread and stew. blender -b --factory-startup -P 51_farm_models.py
import bpy,bmesh,math,random,os,json
from mathutils import Vector,Matrix,noise as N
H='C:/Users/Sam/Documents/ConcreteMaze/export/farm/'; random.seed(8)
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
S=bpy.context.scene; cat=bpy.data.collections.new('Farm'); S.collection.children.link(cat); info={}
def vcmat():
    m=bpy.data.materials.new('M_Farm'); m.use_nodes=True; t=m.node_tree; b=t.nodes['Principled BSDF']; a=t.nodes.new('ShaderNodeVertexColor'); a.layer_name='Col'; t.links.new(a.outputs[0],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.72; return m
VC=vcmat()
def packmat(n):
    m=bpy.data.materials.new('M_Seeds_'+n); m.use_nodes=True; t=m.node_tree; b=t.nodes['Principled BSDF']; i=t.nodes.new('ShaderNodeTexImage'); i.image=bpy.data.images.load(H+'T_Seeds_%s.png'%n); t.links.new(i.outputs[0],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.8; return m
class G:
    def __init__(s): s.v=[]; s.f=[]; s.c=[]; s.uv=[]
    def add(s,v,f,c,uv=None):
        k=len(s.v); s.v+=[tuple(p) for p in v]
        for i,q in enumerate(f): s.f.append(tuple(k+j for j in q)); s.c+=[(c(v[j]) if callable(c) else c) for j in q]; s.uv+=(uv[i] if uv else [(0,0)]*len(q))
def save(n,g,mat,smooth=True):
    me=bpy.data.meshes.new(n); me.from_pydata(g.v,[],g.f); me.update(); ca=me.color_attributes.new('Col','BYTE_COLOR','CORNER'); ul=me.uv_layers.new(name='UVMap')
    for i,c in enumerate(g.c): ca.data[i].color=(*c,1); ul.data[i].uv=g.uv[i]
    me.materials.append(mat); [setattr(p,'use_smooth',smooth) for p in me.polygons]; bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); bm.free()
    o=bpy.data.objects.new(n,me); c=bpy.data.collections.new('SM_'+n); cat.children.link(c); c.objects.link(o)
    [q.select_set(False) for q in bpy.context.selected_objects]; o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=H+'SM_%s.glb'%n,export_format='GLB',use_selection=True,export_materials='EXPORT',export_image_format='NONE',export_animations=False,export_vertex_color='ACTIVE',export_all_vertex_colors=True,export_active_vertex_color_when_no_material=True)
    xs=[[p[k] for p in g.v] for k in range(3)]; info[n]=dict(size=[round((max(x)-min(x))*100,1) for x in xs],tris=sum(len(f)-2 for f in g.f)); print('@@',n,info[n])
def tube(g,pts,rs,c,n=5,cap=False):
    ring=[]; v=[]
    for i,p in enumerate(pts):
        p=Vector(p); d=(Vector(pts[min(i+1,len(pts)-1)])-Vector(pts[max(i-1,0)])).normalized(); a=d.orthogonal().normalized(); b=d.cross(a); r=rs[i] if hasattr(rs,'__len__') else rs
        v+=[p+(a*math.cos(2*math.pi*k/n)+b*math.sin(2*math.pi*k/n))*r for k in range(n)]
    f=[(i*n+k,i*n+(k+1)%n,(i+1)*n+(k+1)%n,(i+1)*n+k) for i in range(len(pts)-1) for k in range(n)]
    if cap: f+=[tuple(range(n))[::-1],tuple(range((len(pts)-1)*n,len(pts)*n))]
    g.add(v,f,c)
def blob(g,c0,s,rot,c,seg=8,rings=5):
    v=[];f=[]
    for j in range(rings+1):
        t=math.pi*j/rings
        for i in range(seg): a=2*math.pi*i/seg; v.append(Vector(c0)+rot@Vector((math.sin(t)*math.cos(a)*s[0],math.sin(t)*math.sin(a)*s[1],math.cos(t)*s[2])))
    for j in range(rings):
        for i in range(seg): f.append((j*seg+i,(j+1)*seg+i,(j+1)*seg+(i+1)%seg,j*seg+(i+1)%seg))
    g.add(v,f,c)
# ---- packets: two sheets of paper glued at the edges, fat in the middle where the seeds are, the top folded over
for n in('Wheat','Carrot','Cabbage','Tomato','Pumpkin','Corn'):
    g=G(); W,Ht=.090,.120; nx,nz=18,24; v=[];f=[];uv=[]
    for s in(-1,1):
        k0=len(v)
        for j in range(nz+1):
            for i in range(nx+1):
                u,w=i/nx,j/nz; x=(u-.5)*W; z=w*Ht; e=min(u,1-u)*2; puff=(1-(1-e)**2.6)*math.sin(math.pi*min(1,max(0,(1-w)*.95+.03)))**.7*.0075; wr=N.noise(Vector((x*60,s*3,z*55)))*.0011*e; v.append((x,s*(puff+wr*1.2+.0005),z))
        for j in range(nz):
            for i in range(nx):
                q=[k0+j*(nx+1)+i,k0+j*(nx+1)+i+1,k0+(j+1)*(nx+1)+i+1,k0+(j+1)*(nx+1)+i]; t=[(i/nx,j/nz),((i+1)/nx,j/nz),((i+1)/nx,(j+1)/nz),(i/nx,(j+1)/nz)]
                if s>0: q=q[::-1]; t=[(1-a,b) for a,b in t[::-1]]
                f.append(tuple(q)); uv.append(t)
    g.add(v,f,(1,1,1),uv); save('Seeds_'+n,g,packmat(n))
# ---- a sheaf of wheat, tied in the middle
g=G(); straw=lambda:(lambda k:(.62*k,.43*k,.14*k))(random.uniform(.75,1.12)); gold=lambda:(lambda k:(.74*k,.50*k,.15*k))(random.uniform(.78,1.15))
for s in range(64):
    a=random.uniform(0,2*math.pi); q=math.sqrt(random.random()); d=Vector((math.cos(a),math.sin(a),0)); L=random.uniform(.50,.60); tw=random.uniform(-.25,.25); d2=Vector((math.cos(a+tw),math.sin(a+tw),0))
    P=[d*.040*q,d*.026*q+Vector((0,0,.12)),d*.0175*q+Vector((0,0,.215)),d2*.030*q+Vector((0,0,.34)),d2*(.062*q+.004)+Vector((0,0,L-.09))]; tip=d2*(.088*q+.010)+Vector((0,0,L)); P.append(P[-1]*.5+tip*.5); tube(g,P,[.0019,.0018,.0016,.0016,.0014,.0012],straw(),4)
    b=P[-2]; ax=(tip-b).normalized(); o1=ax.orthogonal().normalized(); o2=ax.cross(o1); col=gold()
    for k in range(7):
        c0=b.lerp(tip,k/6); 
        for m in range(3): h=2*math.pi*m/3+k*1.05; out=(o1*math.cos(h)+o2*math.sin(h)); z=(ax+out*.35).normalized(); R=z.to_track_quat('Z','X').to_matrix(); sh=random.uniform(.85,1.1); blob(g,c0+out*.0032,(.0026,.0026,.0066),R,tuple(x*sh for x in col),5,3)
        if k>1:
            h=random.uniform(0,6.28); out=(o1*math.cos(h)+o2*math.sin(h)); tube(g,[c0+out*.003,c0+out*.010+ax*.045],[.0005,.00012],tuple(x*1.1 for x in col),3)
for k in range(5):
    z=.203+k*.0062; n=36; r=.0205+.0008*math.sin(k*2); tube(g,[(math.cos(2*math.pi*i/n)*r,math.sin(2*math.pi*i/n)*r,z+.0012*math.sin(i*.5+k)) for i in range(n+1)],.0032,(.30,.21,.11),6)
save('Wheat',g,VC)
# ---- bread: a round-ended loaf with three cuts across the top
g=G(); seg,rings=96,48; v=[];f=[]; A,B,C=.118,.060,.082
cuts=[(-.055,.5),(-.005,.5),(.045,.5)]
def cutd(x,y): return min((abs((x-cx)-y*k) for cx,k in cuts))
def loaf(a,t):
    x=math.cos(t)*A; r=math.sin(t)**.72; y=r*math.cos(a)*B; z=r*math.sin(a)*C*(1. if math.sin(a)>0 else .34); return x,y,z
for j in range(rings+1):
    t=math.pi*j/rings
    for i in range(seg):
        a=2*math.pi*i/seg; x,y,z=loaf(a,t); p=Vector((x,y,z)); q=p.normalized(); p+=q*(N.noise(p*22)*.0045+N.noise(p*70)*.0012)
        if z>.02: d=cutd(x,y); k=max(0,1-d/.011); k=k*k*(3-2*k)*min(1,(z-.02)/.025); p.z-=k*.008; e=max(0,1-abs(d-.014)/.006); p.z+=e*.0028*min(1,(z-.02)/.03)
        v.append(p)
lo=min(p.z for p in v)
def crust(p):
    x,y,z=p.x,p.y,p.z+lo; h=max(0,min(1,(z+.01)/.075)); n=N.noise(Vector((x*30,y*30,z*30)))*.5+.5; c=Vector((.50,.27,.095)).lerp(Vector((.30,.125,.035)),h*.8*(.55+.6*n)); 
    if z>.018:
        k=max(0,1-cutd(x,y)/.0125)*min(1,(z-.018)/.02); c=c.lerp(Vector((.72,.53,.28)),min(1,k*1.5))
    fl=N.noise(Vector((x*11+4,y*11,z*11))); c=c.lerp(Vector((.80,.72,.58)),max(0,fl-.12)*.55); return tuple(c)
for p in v: p.z-=lo
for j in range(rings):
    for i in range(seg): f.append((j*seg+i,j*seg+(i+1)%seg,(j+1)*seg+(i+1)%seg,(j+1)*seg+i))
g.add(v,f,crust); save('Bread',g,VC)
# ---- stew in a wooden bowl
g=G(); pr=[(.0,.0),(.034,.0),(.036,.006),(.052,.022),(.066,.045),(.072,.064),(.0725,.067),(.070,.068),(.0675,.066),(.064,.055),(.060,.050)]; n=64; v=[(math.cos(2*math.pi*i/n)*r,math.sin(2*math.pi*i/n)*r,z) for r,z in pr for i in range(n)]
wood=lambda p:(lambda k:(.34*k,.185*k,.085*k))(.75+.35*abs(math.sin((math.hypot(p[0],p[1])*260+N.noise(Vector(p)*30)*3))))
g.add(v,[(j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i) for j in range(len(pr)-1) for i in range(n)],wood)
m=24; v=[];f=[]
for j in range(m+1):
    for i in range(n): r=.0625*j/m; a=2*math.pi*i/n; x,y=r*math.cos(a),r*math.sin(a); v.append(Vector((x,y,.0525+N.noise(Vector((x*90,y*90,0)))*.0016)))
g.add(v,[(j*n+i,(j+1)*n+i,(j+1)*n+(i+1)%n,j*n+(i+1)%n) for j in range(m) for i in range(n)],lambda p:(lambda k:(.30+.10*k,.115+.05*k,.03))(N.noise(Vector((p[0]*60,p[1]*60,3)))))
for k in range(34):
    a=random.uniform(0,6.28); r=.053*math.sqrt(random.random()); kind=random.choice('cccppppog'); R=Matrix.Rotation(random.uniform(0,3),3,'Z')@Matrix.Rotation(random.uniform(-.5,.5),3,'X'); c0=(r*math.cos(a),r*math.sin(a),.0535+random.uniform(-.001,.003))
    if kind=='c': blob(g,c0,(.0085,.0085,.0042),R,(.70,.22,.025),14,6)
    elif kind=='p': blob(g,c0,(.0105,.0085,.0070),R,(.70,.52,.20),9,5)
    elif kind=='o': blob(g,c0,(.0095,.0040,.0025),R,(.62,.55,.36),9,4)
    else: blob(g,c0,(.0045,.0030,.0008),R,(.07,.20,.03),6,3)
for k in range(40): a=random.uniform(0,6.28); r=.055*math.sqrt(random.random()); blob(g,(r*math.cos(a),r*math.sin(a),.0565),(.0022,.0012,.0004),Matrix.Rotation(random.uniform(0,3),3,'Z'),(.08,.24,.035),5,2)
save('Stew',g,VC)
json.dump(info,open(H+'farm.json','w'),indent=1); bpy.ops.wm.save_as_mainfile(filepath=H+'farm.blend'); print('@@ SAVED')
