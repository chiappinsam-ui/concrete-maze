# The hut in the glade, its map table and the little stone pieces.  python hut.py  -> SM_Hut.fbx SM_MapStone_0..2.fbx hut_boxes.json   (metres; door faces +X)
import bpy,bmesh,math,random,json,sys,os
from mathutils import Matrix,Vector
OUT=os.environ.get('HUT_OUT','/root/w/h/'); R=random.Random(5)
bpy.ops.wm.read_factory_settings(use_empty=True)
MATS=['M_Wood','M_Steel','M_ConcreteA','M_MapBoard','M_Lamp','M_WoodDark']; mi={n:i for i,n in enumerate(MATS)}
for n in MATS: bpy.data.materials.new(n)
class Mesh:
    def __init__(s): s.bm=bmesh.new(); s.uv=s.bm.loops.layers.uv.new('UVMap')
    def box(s,size,M,mat,bev=.004,uvs=2.0,grain=0,rough=0.):
        """box of size, bevelled, box-mapped with the grain along axis `grain`, each at its own place in the texture"""
        b=bmesh.new(); bmesh.ops.create_cube(b,size=1); 
        for v in b.verts: v.co=Vector(v.co[i]*size[i] for i in range(3))+Vector([R.uniform(-rough,rough) for _ in range(3)])
        if bev: bmesh.ops.bevel(b,geom=list(b.edges),offset=bev,segments=1,affect='EDGES')
        u=b.loops.layers.uv.new('UVMap'); ou,ov=R.random(),R.random(); a1,a2=[i for i in range(3) if i!=grain]
        b.normal_update()
        for f in b.faces:
            n=[abs(x) for x in f.normal]; k=n.index(max(n))
            for l in f.loops:
                c=l.vert.co; w=c[grain] if k!=grain else c[a1]; h=c[a2] if k==a1 else c[a1] if k==a2 else c[a2]; l[u].uv=((w)/uvs+ou,(h)/uvs+ov+(.31 if k==a2 else 0))
            f.material_index=mi[mat]
        b.transform(M); me=bpy.data.meshes.new('t'); b.to_mesh(me); b.free(); s.bm.from_mesh(me); bpy.data.meshes.remove(me)
    def done(s,name,smooth=False):
        me=bpy.data.meshes.new(name); bmesh.ops.recalc_face_normals(s.bm,faces=s.bm.faces); s.bm.to_mesh(me); s.bm.free(); [me.materials.append(bpy.data.materials[m]) for m in MATS]; o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); return o
T=lambda x,y,z: Matrix.Translation((x,y,z)); Rz=lambda a:Matrix.Rotation(math.radians(a),4,'Z'); Rx=lambda a:Matrix.Rotation(math.radians(a),4,'X'); Ry=lambda a:Matrix.Rotation(math.radians(a),4,'Y')
H=Mesh(); W=2.5; F=.42; TOP=F+2.42; RIDGE=TOP+1.15; DW=.68; DH=2.12      # half width, floor, eaves, ridge, half door, door height
# stone footings and floor frame
for x in(-W+.15,0,W-.15):
    for y in(-W+.15,0,W-.15): H.box((.38,.38,.36),T(x,y,.12)@Rz(R.uniform(-6,6)),'M_ConcreteA',.02,3,0,.012)
for y in(-W+.05,-.85,.85,W-.05): H.box((2*W+.1,.12,.12),T(0,y,F-.10),'M_WoodDark',.006)
for x in(-W,W): H.box((.10,2*W+.1,.14),T(x,0,F-.10),'M_WoodDark',.006,2,1)
y=-W
while y<W-.02:
    w=min(R.uniform(.15,.21),W-y)
    for a,b in((-W,-W+2*W*R.uniform(.3,.7)),):
        H.box((b-a-.006,w-.006,.032),T((a+b)/2,y+w/2,F-.016+R.uniform(-.003,.002)),'M_Wood',.004); H.box((W-b-.006,w-.006,.032),T((b+W)/2,y+w/2,F-.016+R.uniform(-.003,.002)),'M_Wood',.004)
    y+=w
# posts, plates, rafters
P=.11
for x in(-W+.06,W-.06):
    for q in(-W+.06,W-.06): H.box((P,P,TOP-F),T(x,q,(F+TOP)/2),'M_WoodDark',.008,2,2)
for q in(-W+.06,W-.06):
    H.box((2*W,P,P),T(0,q,TOP-.05),'M_WoodDark',.008); [H.box((P,P,TOP-F),T(k,q,(F+TOP)/2),'M_WoodDark',.008,2,2) for k in(-.72,.72)]
for x in(-W+.06,W-.06): H.box((P,2*W,P),T(x,0,TOP-.05),'M_WoodDark',.008,2,1)
for s in(-1,1): H.box((P,P,DH+.05),T(W-.06,s*(DW+.055),F+DH/2),'M_WoodDark',.008,2,2)
H.box((P,2*DW+.33,.13),T(W-.06,0,F+DH+.07),'M_WoodDark',.008,2,1)
sl=math.atan2(RIDGE-TOP,W); Ls=math.hypot(RIDGE-TOP,W)
for x in(-W+.06,-W*.5,0,W*.5,W-.06):
    for s in(-1,1): H.box((.07,Ls+.3,.13),T(x,s*(W/2+.07),(TOP+RIDGE)/2-.02)@Rx(-s*math.degrees(sl)),'M_WoodDark',.006,2,1)
H.box((2*W+.3,.07,.16),T(0,0,RIDGE-.02),'M_WoodDark',.006)
for x in(.05,W*.55): H.box((.07,2*W-.1,.12),T(x,0,TOP-.03),'M_WoodDark',.006,2,1)
# plank walls, upright boards with gaps of a few mm, some short, some patched
WIN=(-.55,.55,F+1.05,F+1.75)
def wall(rot,holes,gable):
    y=-W
    while y<W-.03:
        w=min(R.uniform(.13,.215),W-y); c=y+w/2; z1=TOP+((W-abs(c))/W*(RIDGE-TOP)-.05 if gable else .02); spans=[(F-.20+R.uniform(-.04,.03),z1)]
        for a,b,za,zb in holes:
            if c>a and c<b: spans=[(spans[0][0] if za>F else None,za),(zb,z1)] if za>F else [(zb,z1)]
        for p,q in spans:
            if p is None or q-p<.05: continue
            H.box((.024,w-R.uniform(.003,.009),q-p),Rz(rot)@T(W+.012+R.uniform(-.004,.004),c,(p+q)/2)@Rx(R.uniform(-.25,.25)),'M_Wood',.003,2,2)
        y+=w
    for z in(F+.75,F+1.62):   # rails inside
        segs=[(-W+.1,W-.1)]
        for a,b,za,zb in holes:
            if za<=z<=zb: segs=[(-W+.1,a),(b,W-.1)]
        for a,b in segs: H.box((.045,b-a,.09),Rz(rot)@T(W-.035,(a+b)/2,z),'M_WoodDark',.005,2,1)
wall(0,[(-DW,DW,0,F+DH)],True); wall(180,[],True); wall(90,[WIN],False); wall(270,[WIN],False)
for rot in(90,270):
    a,b,za,zb=WIN; M=Rz(rot)
    for z in(za-.03,zb+.03): H.box((.09,b-a+.18,.06),M@T(W+.01,0,z),'M_WoodDark',.006,2,1)
    for q in(a-.03,b+.03): H.box((.09,.06,zb-za+.1),M@T(W+.01,q,(za+zb)/2),'M_WoodDark',.006,2,2)
    H.box((.04,.035,zb-za),M@T(W+.01,0,(za+zb)/2),'M_WoodDark',.004,2,2); H.box((.04,b-a,.035),M@T(W+.01,0,(za+zb)/2),'M_WoodDark',.004,2,1)
# door, hanging open flat against the wall
D=T(W+.085,-DW-.05,0)@Rz(176); y=0.
for k in range(7): H.box((.028,.184,DH-.05),D@T(0,.095+k*.19,F+DH/2),'M_Wood',.003,2,2)
for z in(F+.35,F+DH-.35): H.box((.03,1.28,.12),D@T(-.03,.67,z),'M_WoodDark',.005,2,1); H.box((.012,.42,.05),D@T(.02,.2,z),'M_Steel',.002,1,1)
H.box((.03,1.62,.11),D@T(-.03,.67,F+DH/2)@Rx(48),'M_WoodDark',.005,2,1); H.box((.05,.03,.16),D@T(.04,1.2,F+1.0),'M_Steel',.006,1,2)
# steps
for k,(z,x) in enumerate(((F-.14,.2),(F-.28,.52))): H.box((.36,1.5-.08*k,z+.05),T(W+.03+x,0,(z-.05)/2),'M_ConcreteA',.018,3,1,.008)
# corrugated roof
def sheet(s,x0,x1):
    n=int((x1-x0)/.0125); L=Ls+.42; rows=5; g=[]; lift=R.uniform(0,.012); ou=R.random()
    for j in range(rows+1):
        r=[]
        for i in range(n+1):
            x=x0+(x1-x0)*i/n; h=.014*math.sin(x*2*math.pi/.076)+.10+lift+.004*math.sin(x*3+j); d=j/rows*L; v=H.bm.verts.new((x,s*(d*math.cos(sl))-s*0,RIDGE+.0-d*math.sin(sl)+h*math.cos(sl))); r.append((v,(x/2+ou,d/2)))
        g.append(r)
    for j in range(rows):
        for i in range(n):
            q=[g[j][i],g[j][i+1],g[j+1][i+1],g[j+1][i]]; q=q if s<0 else q[::-1]; f=H.bm.faces.new([a[0] for a in q]); f.material_index=mi['M_Steel']; f.smooth=True
            for l,a in zip(f.loops,q): l[H.uv].uv=a[1]
for s in(-1,1):
    x=-W-.28
    while x<W+.2: sheet(s,x,min(x+.86,W+.28)); x+=.80
for s in(-1,1): H.box((2*W+.56,.24,.004),T(0,s*.10,RIDGE+.115-.035)@Rx(-s*math.degrees(sl)),'M_Steel',.001,2)
# ---- table with the slate
TX=-1.24; TZ=F+.86; S=2.10
for x in(-1,1):
    for q in(-1,1): H.box((.11,.11,TZ-F-.09),T(TX+x*.93,q*.93,(F+TZ-.09)/2),'M_WoodDark',.008,2,2)
for q in(-1,1): H.box((1.9,.05,.13),T(TX,q*.95,TZ-.13),'M_Wood',.005); H.box((.05,1.9,.13),T(TX+q*.95,0,TZ-.13),'M_Wood',.005,2,1); H.box((1.8,.06,.08),T(TX,q*.93,F+.22),'M_Wood',.005)
for k in range(12): H.box((2.16,.176,.03),T(TX,-1.08+.09+k*.18,TZ-.050),'M_Wood',.003)
b=H.bm; h=S/2; v=[b.verts.new((TX+a*h,c*h,z)) for z in(TZ-.034,TZ) for a,c in((-1,-1),(1,-1),(1,1),(-1,1))]
for q in((4,5,6,7),(0,3,2,1),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)):
    f=b.faces.new([v[i] for i in q]); f.material_index=mi['M_MapBoard']
    for l in f.loops: c=l.vert.co; l[H.uv].uv=((c.y+h)/S,1-(c.x-TX+h)/S)
for q in(-1,1): H.box((S+.12,.045,.062),T(TX,q*(h+.024),TZ-.022),'M_WoodDark',.006); H.box((.045,S,.062),T(TX+q*(h+.024),0,TZ-.022),'M_WoodDark',.006,2,1)
# ---- odds and ends
def crate(x,y,a,s=.46):
    M=T(x,y,F)@Rz(a); hh=.30
    H.box((s,s,.02),M@T(0,0,.015),'M_Wood',.003)
    for q in(-1,1):
        for z in(.075,.215): H.box((s,.018,.125),M@T(0,q*s/2,z),'M_Wood',.003); H.box((.018,s-.03,.125),M@T(q*(s/2-.01),0,z),'M_Wood',.003,2,1)
        for p in(-1,1): H.box((.035,.035,hh),M@T(p*(s/2-.025),q*(s/2-.025),hh/2),'M_WoodDark',.003,2,2)
    for _ in range(46): H.box((.060,.017,.040),M@T(R.uniform(-.17,.17),R.uniform(-.17,.17),R.uniform(.08,.27))@Rz(R.uniform(0,360))@Rx(R.uniform(-80,80))@Ry(R.uniform(-50,50)),'M_ConcreteA',.003,.8,0,.0015)
crate(.62,-2.02,8); crate(1.24,-2.05,-11,.42)
H.box((.42,.42,.045),T(.55,1.75,F+.47)@Rz(14),'M_Wood',.006)
for x in(-1,1):
    for q in(-1,1): H.box((.05,.05,.46),T(.55,1.75,F+.225)@Rz(14)@T(x*.155,q*.155,0)@Rx(q*5)@Ry(-x*5),'M_WoodDark',.004,2,2)
H.box((1.5,.24,.03),T(1.3,2.33,F+1.98),'M_Wood',.004)
for x in(.75,1.85): H.box((.04,.2,.16),T(x,2.36,F+1.89),'M_WoodDark',.004)
for x,w,h2 in((.8,.16,.2),(1.02,.1,.14),(1.55,.2,.11)): H.box((w,.13,h2),T(x,2.33,F+1.995+h2/2)@Rz(R.uniform(-12,12)),'M_Steel' if w<.18 else 'M_WoodDark',.008,1)
# lantern on a hook, off to the side of the table
LX,LY,LZ=-.18,0.,TOP-.20
def cyl(r,h,M,mat,n=20,r2=None):
    c=bmesh.new(); bmesh.ops.create_cone(c,cap_ends=True,segments=n,radius1=r,radius2=r if r2 is None else r2,depth=h); u=c.loops.layers.uv.new('UVMap')
    for f in c.faces:
        f.material_index=mi[mat]; f.smooth=len(f.verts)==4
        for l in f.loops: l[u].uv=(math.atan2(l.vert.co.y,l.vert.co.x)/6.28,l.vert.co.z)
    c.transform(M); me=bpy.data.meshes.new('t'); c.to_mesh(me); c.free(); H.bm.from_mesh(me); bpy.data.meshes.remove(me)
L=T(LX,LY,LZ)
cyl(.075,.035,L@T(0,0,-.13),'M_Steel'); cyl(.052,.17,L@T(0,0,-.02),'M_Lamp'); cyl(.078,.03,L@T(0,0,.085),'M_Steel'); cyl(.062,.06,L@T(0,0,.13),'M_Steel',20,.02)
for a in range(4): cyl(.0045,.22,L@Rz(45+a*90)@T(.066,0,-.02),'M_Steel',8)
cyl(.004,RIDGE-.10-LZ-.15,T(LX,LY,(RIDGE-.10+LZ+.15)/2),'M_Steel',6)
hut=H.done('SM_Hut')
# ---- stone pieces, 6 cm of wall each
st=[]
for k in range(3):
    m=Mesh(); b=bmesh.new(); bmesh.ops.create_cube(b,size=1)
    for v in b.verts: v.co=Vector((v.co.x*.0600,v.co.y*.0150,v.co.z*.040+.020))
    bmesh.ops.subdivide_edges(b,edges=[e for e in b.edges],cuts=3,use_grid_fill=True)
    for v in b.verts:
        c=v.co; e=sum((abs(abs(c.x)-.030)<1e-4,abs(abs(c.y)-.0075)<1e-4,abs(c.z-.040)<1e-4)); j=.0004+.0011*(e>1); v.co=c+Vector((R.uniform(-j,j)-(.0008*math.copysign(1,c.x) if e>1 else 0),R.uniform(-j,j)*.8-(.0009*math.copysign(1,c.y) if e>1 else 0),(-abs(R.uniform(0,.0032)) if c.z>.039 else 0)))
    u=b.loops.layers.uv.new('UVMap'); b.normal_update(); ou=R.random()
    for f in b.faces:
        f.material_index=mi['M_ConcreteA']; n=[abs(x) for x in f.normal]; q=n.index(max(n)); a1,a2=[i for i in range(3) if i!=q]
        for l in f.loops: l[u].uv=(l.vert.co[a1]/.42+ou,l.vert.co[a2]/.42+ou*.7)
    me=bpy.data.meshes.new('t'); b.to_mesh(me); b.free(); m.bm.from_mesh(me); st.append(m.done('SM_MapStone_%d'%k))
# ---- collision, plain boxes: min/max in metres
B=[[(-W,-W,0),(W,W,F)],[(-W-.03,-W-.03,F),(-W+.08,W+.03,TOP)],[(-W,-W-.03,F),(W,-W+.08,TOP)],[(-W,W-.08,F),(W,W+.03,TOP)],[(W-.08,-W,F),(W+.03,-DW,TOP)],[(W-.08,DW,F),(W+.03,W,TOP)],[(W-.08,-DW,F+DH),(W+.03,DW,TOP)],
   [(W,-.75,0),(W+.41,.75,F-.14)],[(W,-.71,0),(W+.73,.71,F-.28)],[(TX-1.1,-1.1,F),(TX+1.1,1.1,TZ+.01)],[(.38,-2.28,F),(1.48,-1.8,F+.3)],[(-W-.3,-W-.3,RIDGE-.12),(W+.3,W+.3,RIDGE+.12)]]
json.dump(dict(boxes=B,table=[TX,0,TZ],lamp=[LX,LY,LZ-.02],cell=.064,floor=F,mats=MATS),open(OUT+'hut_boxes.json','w'))
print('## hut tris',sum(len(p.vertices)-2 for p in hut.data.polygons),'stone',[sum(len(p.vertices)-2 for p in o.data.polygons) for o in st],[round(x,2) for x in hut.dimensions])
if __name__=='__main__' and 'preview' not in sys.argv:
    sc=bpy.context.scene; sc.unit_settings.scale_length=.01
    for o in [hut]+st:
        c=o.copy(); c.data=o.data.copy(); c.data.transform(Matrix.Scale(100,4)); sc.collection.objects.link(c); bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active=c; nm=o.name; o.name='x'; c.name=c.data.name=nm
        used=sorted({p.material_index for p in c.data.polygons}); re={u:i for i,u in enumerate(used)}; keep=[c.data.materials[u] for u in used]; pi=[re[p.material_index] for p in c.data.polygons]; c.data.materials.clear(); [c.data.materials.append(m) for m in keep]; c.data.polygons.foreach_set('material_index',pi)
        bpy.ops.export_scene.fbx(filepath=OUT+nm+'.fbx',use_selection=True,object_types={'MESH'},mesh_smooth_type='FACE',use_mesh_modifiers=False,path_mode='STRIP',bake_anim=False); bpy.data.objects.remove(c)
    print('## EXPORTED')
else: bpy.ops.wm.save_as_mainfile(filepath=OUT+'hut.blend')
