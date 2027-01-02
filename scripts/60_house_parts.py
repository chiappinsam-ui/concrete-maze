"""Models the building pieces for the hammer. blender --background --python house_parts.py -- <out folder> <texture folder> [export|icons|house]
Units are centimetres here and metres in the files. One cell is 300 by 300, a storey is 285. Walls lie along X with the outside to +Y."""
import bpy,bmesh,math,random,sys,os
from mathutils import Vector,Matrix
A=sys.argv[sys.argv.index('--')+1:]; OUT,TEX=A[0],A[1]; DO=A[2:] or ['export']
bpy.ops.wm.read_factory_settings(use_empty=True)
def material(n):
    m=bpy.data.materials.new('M_SP_'+n); m.use_nodes=True; t=m.node_tree; b=next(x for x in t.nodes if x.type=='BSDF_PRINCIPLED')
    def im(k,cs):
        x=t.nodes.new('ShaderNodeTexImage'); x.image=bpy.data.images.load(os.path.join(TEX,'T_SP_%s_%s.png'%(n,k))); x.image.colorspace_settings.name=cs; return x
    if n=='Metal': b.inputs['Base Color'].default_value=(.05,.05,.052,1); b.inputs['Metallic'].default_value=.8; b.inputs['Roughness'].default_value=.55; return m
    c=t.nodes.new('ShaderNodeVertexColor'); c.layer_name='Color'; x=t.nodes.new('ShaderNodeMix'); x.data_type='RGBA'; x.blend_type='MULTIPLY'; x.inputs[0].default_value=1
    t.links.new(im('BC','sRGB').outputs[0],x.inputs[6]); t.links.new(c.outputs[0],x.inputs[7]); t.links.new(x.outputs[2],b.inputs['Base Color'])
    nm=t.nodes.new('ShaderNodeNormalMap'); t.links.new(im('N','Non-Color').outputs[0],nm.inputs[1]); t.links.new(nm.outputs[0],b.inputs['Normal']); s=t.nodes.new('ShaderNodeSeparateColor'); t.links.new(im('ORM','Non-Color').outputs[0],s.inputs[0]); t.links.new(s.outputs[1],b.inputs['Roughness']); return m
MAT=[material('Wood'),material('Metal')]
WOOD=Vector((.58,.385,.205)); DARK=Vector((.40,.27,.155)); GREY=Vector((.40,.335,.25)); IRON=Vector((.09,.088,.085))
class Piece:
    def __init__(s,name,seed): s.name=name; s.bm=bmesh.new(); s.uv=s.bm.loops.layers.uv.new('UVMap'); s.col=s.bm.loops.layers.float_color.new('Color'); s.r=random.Random(seed)
    def prism(s,pts,axis,tone=WOOD,var=.13,mat=0,bev=.5):
        """pts: eight corners, the first four one end, the last four the other. axis is the way the grain runs."""
        b=bmesh.new(); v=[b.verts.new(p) for p in pts]
        for f in ((3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)): b.faces.new([v[i] for i in f])
        bmesh.ops.recalc_face_normals(b,faces=b.faces)
        if bev: bmesh.ops.bevel(b,geom=list(b.edges),offset=bev,segments=1,affect='EDGES',clamp_overlap=True)
        k=1+s.r.uniform(-var,var); c=Vector((tone.x*k,tone.y*k*s.r.uniform(.97,1.03),tone.z*k*s.r.uniform(.92,1.08))); g=axis.normalized(); ou,ov=s.r.random(),s.r.random()*3; M={}
        for x in b.verts: M[x]=s.bm.verts.new(x.co)
        for f in b.faces:
            n=f.normal; a=n.cross(g); end=a.length<.4; a=(a.normalized() if not end else n.orthogonal().normalized()); q=g if not end else n.cross(a)
            h=s.bm.faces.new([M[x] for x in f.verts]); h.material_index=mat; h.smooth=False
            for l,x in zip(h.loops,f.verts): l[s.uv].uv=(ou+x.co.dot(a)*.0227,ov+x.co.dot(q)*.0067); l[s.col]=(*(c*(.72 if end else 1)),1)
        b.free()
    def box(s,lo,hi,axis='x',jit=0.,**k):
        lo,hi=Vector(lo),Vector(hi); c=(lo+hi)/2; R=Matrix.Rotation(math.radians(s.r.uniform(-jit,jit)),3,'xyz'['zxy'.find(axis)].upper()) if jit else Matrix()
        R=R.to_3x3(); P=[Vector((x,y,z)) for x in(lo.x,hi.x) for y,z in((lo.y,lo.z),(hi.y,lo.z),(hi.y,hi.z),(lo.y,hi.z))]; s.prism([R@(p-c)+c for p in P],Vector([float(a==axis) for a in 'xyz']),**k)
    def beam(s,a,b,w,h,up=Vector((0,0,1)),**k):
        a,b=Vector(a),Vector(b); d=(b-a).normalized(); sd=d.cross(up).normalized(); u=sd.cross(d); s.prism([p+sd*x*w/2+u*y*h/2 for p in(a,b) for x,y in((-1,-1),(1,-1),(1,1),(-1,1))],d,**k)
    def nail(s,p,n,r=.75):
        p,n=Vector(p),Vector(n).normalized(); a=n.orthogonal().normalized(); q=n.cross(a); s.prism([p+n*t+(a*x+q*y)*r for t in(-.4,.45) for x,y in((-1,-1),(1,-1),(1,1),(-1,1))],n,tone=IRON,mat=1,bev=0)
    def done(s):
        m=bpy.data.meshes.new('SM_Build_'+s.name); s.bm.normal_update(); s.bm.transform(Matrix.Scale(.01,4)); s.bm.to_mesh(m); s.bm.free()
        col=m.color_attributes['Color']; c2=m.color_attributes.new('C2','BYTE_COLOR','CORNER')
        for i,x in enumerate(col.data): c2.data[i].color=x.color
        m.color_attributes.remove(m.color_attributes['Color']); m.color_attributes['C2'].name='Color'; m.color_attributes.active_color=m.color_attributes['Color']
        for x in MAT: m.materials.append(x)
        used={p.material_index for p in m.polygons}
        if 1 not in used: m.materials.pop(index=1)
        return m
W,H,T=300,270,7
def cladding(p,holes,top=H,step=24.5):
    """Lapped boards outside, leaving out the holes (x0,x1,z0,z1)."""
    n=round((top-4)/step); st=(top-4)/n
    for i in range(n):
        z0,z1=2+i*st,2+(i+1)*st+1.6; cuts=[(-150,150)]
        for a,b,c,d in holes:
            if z1>c+3 and z0<d-3: cuts=[(x,min(y,a)) for x,y in cuts]+[(max(x,b),y) for x,y in cuts]; cuts=[(x,y) for x,y in cuts if y-x>4]
        z1=min(z1,top-1)
        for x,y in cuts:
            o=.9; P=[(X,Y,Z) for X in(x+.2,y-.2) for Y,Z in((3.6+o,z0),(6.9+o*.4,z0),(5.6+o*.3,z1),(3.6,z1))]; p.prism([Vector(q) for q in P],Vector((1,0,0)),var=.16)
            for X in ([x+5,y-5]+[q for q in(-48,48) if x+12<q<y-12]): p.nail((X,6.6,z0+4),(0,1,0))
def frame(p,studs,top=H):
    p.box((-142,-6.5,0),(142,3.6,9),tone=DARK); p.box((-142,-6.5,top-9),(142,3.6,top),tone=DARK)
    for x in studs: p.box((x-4,-6.2,9),(x+4,3.6,top-9),'z',tone=DARK)
    p.box((-158,-8,0),(-142,8,top),'z',tone=DARK,var=.03,bev=1.); p.box((142-.3,-8.3,0),(158.3,8.3,top),'z',tone=DARK,var=.03,bev=1.)
def casing(p,a,b,c,d,sill):
    w=9
    for y0,y1 in((6.2,9.4),(-8.6,-5.8)):
        p.box((a-w,y0,c if sill else 0),(a+1,y1,d+w),'z',tone=GREY); p.box((b-1,y0,c if sill else 0),(b+w,y1,d+w),'z',tone=GREY); p.box((a-w-3,y0-.1,d-1),(b+w+3,y1+.5,d+w+1),tone=GREY)
    p.box((a-1,-6,c if sill else 0),(a+2.5,6.4,d),'z',tone=DARK); p.box((b-2.5,-6,c if sill else 0),(b+1,6.4,d),'z',tone=DARK); p.box((a,-6,d-3),(b,6.4,d+1),tone=DARK)
    if sill: p.box((a-w-5,-12,c-4),(b+w+5,14,c+1),tone=GREY)
def floor():
    p=Piece('Floor',1); n=12; w=W/n
    for i in range(n):
        y=-150+i*w; cut=p.r.choice((-60,0,60,999)); segs=[(-150,150)] if cut==999 else [(-150,cut),(cut,150)]
        for a,b in segs: p.box((a+.15,y+.25,-4),(b-.15,y+w-.25,p.r.uniform(-.25,0)),var=.17)
    for x in(-146,-75,0,75,146): p.box((x-4,-146,-15),(x+4,146,-4),'y',tone=DARK)
    for y in(-1,1): p.box((-150,y*150-(4 if y>0 else 0),-15),(150,y*150+(4 if y<0 else 0),-4.1),tone=DARK)
    return p.done()
def legs():
    p=Piece('Legs',2)
    for x in(-138,138):
        for y in(-138,138): p.box((x-7,y-7,-170),(x+7,y+7,-15),'z',tone=DARK,bev=1.)
    for y in(-138,138): p.beam((-132,y,-34),(132,y,-34),5,11,tone=DARK)
    for x in(-138,138): p.beam((x,-132,-46),(x,132,-46),5,11,tone=DARK)
    return p.done()
def wall():
    p=Piece('Wall',3); cladding(p,[]); frame(p,(-48,48)); p.beam((-138,-2,14),(-54,-2,H-14),5,7,up=Vector((0,1,0)),tone=DARK); p.beam((138,-2,14),(54,-2,H-14),5,7,up=Vector((0,1,0)),tone=DARK); return p.done()
def doorway():
    p=Piece('Doorway',4); cladding(p,[(-55,55,-5,216)]); p.box((-158,-8,0),(-142,8,H),'z',tone=DARK,var=.03,bev=1.); p.box((141.7,-8.3,0),(158.3,8.3,H),'z',tone=DARK,var=.03,bev=1.)
    for a,b in((-142,-55),(55,142)): p.box((a,-6.5,0),(b,3.6,9),tone=DARK)
    p.box((-142,-6.5,H-9),(142,3.6,H),tone=DARK)
    for x in(-61,61,-100,100): p.box((x-4,-6.2,9),(x+4,3.6,H-9),'z',tone=DARK)
    p.box((-57,-6.2,219),(57,3.6,229),tone=DARK); casing(p,-55,55,0,216,False); return p.done()
def window():
    p=Piece('Window',5); cladding(p,[(-55,55,98,196)]); frame(p,(-61,61)); p.box((-57,-6.2,86),(57,3.6,96),tone=DARK); p.box((-57,-6.2,198),(57,3.6,207),tone=DARK); casing(p,-55,55,98,196,True)
    p.box((-2,-2.5,98),(2,2.5,196),'z',tone=GREY); p.box((-54,-2.2,145),(54,2.2,149),tone=GREY); return p.done()
def low():
    p=Piece('LowWall',6); cladding(p,[],96); p.box((-142,-6.5,0),(142,3.6,9),tone=DARK)
    for x in(-48,48): p.box((x-4,-6.2,9),(x+4,3.6,92),'z',tone=DARK)
    p.box((-157,-7.6,0),(-142,7.6,100),'z',tone=DARK,var=.03,bev=1.); p.box((141.7,-8,0),(157.4,8,100),'z',tone=DARK,var=.03,bev=1.); p.box((-142,-11,95),(142,11,100),tone=GREY); return p.done()
def stairs():
    p=Piece('Stairs',7); k=.95
    for i in range(15):
        x=-150+20*i; z=19*(i+.5)+.4; p.box((x-2.5,-67,z-4),(x+20,67,z),'y',var=.16)
        for y in(-60,60): p.nail((x+9,y,z),(0,0,1))
    for y in(-66,66): p.prism([Vector((x,y+a,z+b)) for x,z in((-150,0),(150,285)) for a,b in((-3,-30 if x>0 else -1),(3,-30 if x>0 else -1),(3,8),(-3,8))],Vector((1,0,k)),tone=DARK)
    for y in(-70,70):
        for x in(-138,-43,52,140): z=(x+150)*k; p.box((x-3.5,y-3.5,z-8),(x+3.5,y+3.5,z+92),'z',tone=DARK)
        p.beam((-146,y,4+92),(150,y,285+92),9,5,tone=GREY); p.beam((-140,y,9+46),(144,y,279+46),3.5,7,tone=DARK)
    return p.done()
SL=Vector((2,0,1)).normalized(); NR=Vector((-1,0,2)).normalized(); LEN=math.hypot(300,150)
def roof():
    p=Piece('Roof',8); o=Vector((-150,0,0)); at=lambda s,y,n: o+SL*s+Vector((0,y,0))+NR*n
    for y in(-145.5,-49,49,145.5): p.prism([at(s,y+a,n) for s in(-26,LEN-3) for a,n in((-4.2,.3),(4.2,.3),(4.2,10),(-4.2,10))],SL,tone=DARK)
    p.box((-152,-150,0),(-146,150,11),'y',tone=DARK); p.box((143,-150,137),(149.5,150,150),'y',tone=DARK)
    for i in range(13):
        a=-28+i*28.2; b=min(a+27.6,LEN); p.prism([at(s,y,n) for y in(-150,150) for s,n in((a,10),(b,10),(b,12),(a,12))],Vector((0,1,0)),tone=DARK,bev=0)
    rows=13; st=(LEN+31)/rows
    for i in range(rows):
        y=-150.
        while y<149:
            w=min(p.r.uniform(17,28),150-y); w=w if 150-y-w>9 else 150-y; a=-33+i*st+(p.r.uniform(-1.6,1.6) if i else 0); b=min(a+st*1.45,LEN+2)
            p.prism([at(s,q,n) for s,n0,n1 in((a,14.,16.8),(b,12.1,13.2)) for q,n in((y+.3,n0),(y+w-.3,n0),(y+w-.3,n1),(y+.3,n1))],SL,tone=GREY,var=.2,bev=.35); y+=w
    e=LEN+1; p.prism([at(s,y,n) for y in(-150,150) for s,n in((e-15,15.2),(e+6.5,15.2),(e+6.5,18),(e-15,18))],Vector((0,1,0)),tone=DARK); return p.done()
def gable():
    p=Piece('Gable',9); n=6; st=146/n
    for i in range(n):
        z0,z1=1+i*st,1+(i+1)*st+1.6; z1=min(z1,147); x0,x1=-150+2*z0+1.5,-150+2*z1+1.5; x1=min(x1,149)
        if 149-x0<5: continue
        p.prism([Vector(q) for q in((x0,4.2,z0),(x0,7.2,z0),(x1,5.8,z1),(x1,3.6,z1),(150,4.2,z0),(150,7.2,z0),(150,5.8,z1),(150,3.6,z1))],Vector((1,0,0)),var=.16)
        for X in(x0+9,144): 
            if X<147: p.nail((X,6.8,z0+4),(0,1,0))
    p.box((-132,-6.5,0),(146,3.6,8),tone=DARK); p.beam((-141,-1.4,0.5),(148,-1.4,145),10,8,tone=DARK); p.box((141,-6.4,8),(149.7,3.6,145),'z',tone=DARK); p.box((36,-6.2,8),(44,3.6,90),'z',tone=DARK); return p.done()
def gable2():
    m=gable(); m.name='SM_Build_Gable2'; m.transform(Matrix.Scale(-1,4,Vector((1,0,0)))); m.flip_normals(); return m
def door():
    p=Piece('Door',10); w=106/5
    for i in range(5): p.box((i*w+.2,-2,0),((i+1)*w-.2,2+p.r.uniform(-.2,.2),211),'z',var=.16)
    for z in(24,178): p.box((4,-5,z),(102,-2,z+15),tone=DARK); [p.nail((i*w+w/2,2,z+7),(0,1,0),.9) for i in range(5)]
    p.beam((9,-3.5,40),(97,-3.5,177),3,13,up=Vector((0,1,0)).cross(Vector((88,0,137)).normalized()),tone=DARK)
    for z in(31,185): p.box((-3,2,z-2.5),(58,3,z+2.5),tone=IRON,mat=1,bev=.2); p.box((-3.5,-1.5,z-5),(.5,3.2,z+5),'z',tone=IRON,mat=1,bev=.5)
    for y in(3.,-3.2): p.box((91,y-.5,100),(96,y+.5,118),'z',tone=IRON,mat=1,bev=.2); p.box((92.3,min(y,y*2.2),104),(94.7,max(y,y*2.2),106),tone=IRON,mat=1,bev=.2); p.box((92.3,min(y,y*2.2),112),(94.7,max(y,y*2.2),114),tone=IRON,mat=1,bev=.2); p.box((92.2,y*2.2-.8,102),(94.8,y*2.2+.8,116),'z',tone=IRON,mat=1,bev=.3)
    return p.done()
def steps():
    p=Piece('Steps',11)
    for i in range(3): y=4+i*31; z=-13-18*i; p.box((-62,y,z-4.5),(62,y+30.6,z),var=.16); [p.nail((x,y+15,z),(0,0,1)) for x in(-54,54)]
    for x in(-56,56): p.prism([Vector((x+a,y,z)) for y,z0,z1 in((2,-30,-17.5),(97,-120,-54)) for a,z in((-3.5,z0),(3.5,z0),(3.5,z1),(-3.5,z1))],Vector((0,1,-.4)),tone=DARK); [p.box((x-4,y-4,-120),(x+4,y+4,z),'z',tone=DARK) for y,z in((10,-18),(62,-50))]
    return p.done()
MESH=dict(Floor=floor(),Legs=legs(),Wall=wall(),Doorway=doorway(),Window=window(),LowWall=low(),Stairs=stairs(),Roof=roof(),Gable=gable(),Gable2=gable2(),Door=door(),Steps=steps()); S=bpy.context.scene
def obj(n,M=Matrix(),col=None): o=bpy.data.objects.new(n,MESH[n]); S.collection.objects.link(o); o.matrix_world=Matrix.Translation(M.translation*.01)@M.to_3x3().to_4x4(); return o
for n,m in MESH.items():
    c=[v.co*100 for v in m.vertices]; m.calc_loop_triangles(); print('@@',n,len(m.loop_triangles),[round(min(x[i] for x in c)) for i in range(3)],[round(max(x[i] for x in c)) for i in range(3)])
if 'export' in DO:
    os.makedirs(OUT+'/glb',exist_ok=True)
    for n in MESH:
        o=obj(n); o.name='SM_Build_'+n; bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active=o
        bpy.ops.export_scene.gltf(filepath=OUT+'/glb/SM_Build_%s.glb'%n,export_format='GLB',use_selection=True,export_yup=True,export_animations=False,export_vertex_color='ACTIVE',export_image_format='NONE'); bpy.data.objects.remove(o)
def light(w=.5):
    S.render.engine='CYCLES'; S.cycles.device='CPU'; S.cycles.use_denoising=True; S.view_settings.view_transform='AgX'; x=bpy.data.worlds.new('w'); S.world=x; x.use_nodes=True; x.node_tree.nodes['Background'].inputs[0].default_value=(.60,.68,.78,1); x.node_tree.nodes['Background'].inputs[1].default_value=w
    l=bpy.data.lights.new('s','SUN'); l.energy=4; l.angle=.03; l.color=(1,.93,.82); o=bpy.data.objects.new('s',l); S.collection.objects.link(o); o.rotation_euler=(math.radians(50),0,math.radians(-35)); c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); S.collection.objects.link(c); S.camera=c; return c
def look(c,a,b): c.location=Vector(a)*.01; c.rotation_euler=(Vector(b)*.01-c.location).to_track_quat('-Z','Y').to_euler()
Rz=lambda a: Matrix.Rotation(math.radians(a),4,'Z'); Tr=lambda *v: Matrix.Translation(Vector(v))
if 'icons' in DO:
    c=light(.8); S.cycles.samples=48; S.render.film_transparent=True; S.render.resolution_x=S.render.resolution_y=512; c.data.lens=110
    for n in MESH:
        if n in('Legs','Gable2'): continue
        os_=[obj(n,Rz(28))]+([obj('Legs',Rz(28))] if n=='Floor' else []); bpy.context.view_layer.update(); pts=[o.matrix_world@v.co*100 for o in os_ for v in o.data.vertices if n!='Floor' or v.co.z>-.7]
        lo=Vector([min(p[i] for p in pts) for i in range(3)]); hi=Vector([max(p[i] for p in pts) for i in range(3)]); m=(lo+hi)/2; r=max((p-m).length for p in pts); d=r/math.sin(c.data.angle/2)*.93; el=math.radians(24 if n in('Floor','Roof','Steps','Stairs') else 12)
        front=180 if n in('Wall','Doorway','Window','LowWall','Gable','Door','Steps') else 0
        v=Rz(front)@Vector((0,-d*math.cos(el),d*math.sin(el))); look(c,m+v,m); S.render.filepath=OUT+'/icons/T_Pack_Build_%s.png'%n; S.render.image_settings.file_format='PNG'; S.render.image_settings.color_mode='RGBA'
        sun=bpy.data.objects['s']; sun.rotation_euler=(math.radians(50),0,math.radians(-35+front)); bpy.ops.render.render(write_still=True); [bpy.data.objects.remove(o) for o in os_]
if 'house' in DO:
    c=light(.9); S.cycles.samples=40; S.render.resolution_x,S.render.resolution_y=1280,720
    X=lambda i,j,l,o=0: Tr(i*300,j*300+150*o,l*285); Y=lambda i,j,l,o=0: Tr(i*300+150*o,j*300,l*285)@Rz(-90 if o>0 else 90)
    for i in(0,1):
        for j in(0,1,2): obj('Floor',Tr(i*300,j*300,0)); obj('Legs',Tr(i*300,j*300,0))
    for j in(0,1,2):
        obj('Window' if j==1 else 'Wall',Y(0,j,0,-1)); obj('Wall' if j!=1 else 'Window',Y(1,j,0,1))
    obj('Doorway',X(0,0,0,-1)@Rz(180)); obj('Door',X(0,0,0,-1)@Rz(180)@Tr(-53,0,2)@Rz(70)); obj('Window',X(1,0,0,-1)@Rz(180)); obj('Wall',X(0,2,0,1)); obj('Wall',X(1,2,0,1)); obj('Steps',X(0,0,0,-1)@Rz(180))
    for j in(0,1,2): obj('Roof',Tr(0,j*300,270)); obj('Roof',Tr(300,j*300,270)@Rz(180))
    obj('Gable',X(0,0,0,-1)@Tr(0,0,270)@Matrix.Scale(-1,4,Vector((0,1,0))) if 0 else Tr(0,-150,270)); obj('Gable',Tr(300,-150,270)@Rz(180)); obj('Gable',Tr(0,750,270)); obj('Gable',Tr(300,750,270)@Rz(180))
    for i in(4,5): obj('Floor',Tr(i*300,0,0)); obj('Legs',Tr(i*300,0,0)); obj('LowWall',X(i,0,0,1))
    obj('Stairs',Tr(1200,0,0)); obj('Wall',Y(5,0,0,1)); obj('Floor',Tr(1500,0,285)); obj('LowWall',Y(5,0,1,1))
    g=bpy.data.meshes.new('g'); g.from_pydata([(-60,-60,-.42),(60,-60,-.42),(60,60,-.42),(-60,60,-.42)],[],[(0,1,2,3)]); q=bpy.data.materials.new('g'); q.use_nodes=True; next(x for x in q.node_tree.nodes if x.type=='BSDF_PRINCIPLED').inputs[0].default_value=(.10,.12,.035,1); g.materials.append(q); S.collection.objects.link(bpy.data.objects.new('g',g))
    c.data.lens=30
    for k,(a,b) in enumerate((((-500,-1150,330),(650,200,150)),((250,620,165),(0,-100,130)))): look(c,a,b); S.render.filepath=OUT+'/house%d.png'%k; S.render.image_settings.file_format='PNG'; bpy.ops.render.render(write_still=True)
