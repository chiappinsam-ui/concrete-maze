"""TRIALS: sculpts the Washdown, the flooded decontamination works round the outside, and converts the overgrowth kit.
python 17_washdown_meshes.py <project> <kit folder> <outdir>   (needs bpy)"""
import bpy,bmesh,numpy as np,math,sys,os,json
from mathutils import Matrix,Vector
SRC,KIT,OUT=sys.argv[1:4]; os.makedirs(OUT,exist_ok=True)
s15=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'15_expand_meshes.py')).read(); s15=s15.replace("SRC,OUT=sys.argv[1],sys.argv[2]; ","").replace("bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene","bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene",1)
exec(s15[:s15.index("HT=(30.")])
MAT={}
def M(n):
    if n not in MAT: MAT[n]=bpy.data.materials.get(n) or bpy.data.materials.new(n)
    return MAT[n]
class Build:
    def __init__(s): s.bm=bmesh.new(); s.mats=[]; s.boxes=[]
    def _fin(s,faces,mat,smooth=False):
        if mat not in s.mats: s.mats.append(mat)
        for f in faces: f.material_index=s.mats.index(mat); f.smooth=smooth
    def box(s,c,z,mat,rot=None,bev=.04,solid=False):
        r=bmesh.ops.create_cube(s.bm,size=1); vs=r['verts']
        for v in vs: v.co=Vector((v.co.x*z[0],v.co.y*z[1],v.co.z*z[2]))
        if rot: bmesh.ops.rotate(s.bm,verts=vs,matrix=Matrix.Rotation(rot[1],3,rot[0]))
        bmesh.ops.translate(s.bm,verts=vs,vec=c); fs={f for v in vs for f in v.link_faces}; s._fin(fs,mat)
        if bev: q=bmesh.ops.bevel(s.bm,geom=list({e for v in vs for e in v.link_edges}),offset=min(bev,min(z)*.3),segments=2,affect='EDGES',profile=.5); s._fin(q['faces'],mat)
        if solid: s.boxes.append([[c[k]-z[k]/2 for k in range(3)],[c[k]+z[k]/2 for k in range(3)]])
    def cyl(s,a,b,r,mat,seg=24,r2=None):
        a,b=Vector(a),Vector(b); d=b-a; R=d.to_track_quat('Z','Y').to_matrix().to_4x4(); q=bmesh.ops.create_cone(s.bm,cap_ends=True,segments=seg,radius1=r,radius2=r if r2 is None else r2,depth=d.length,matrix=Matrix.Translation((a+b)/2)@R)
        fs={f for v in q['verts'] for f in v.link_faces}; s._fin([f for f in fs if len(f.verts)>4],mat); s._fin([f for f in fs if len(f.verts)<=4],mat,True)
    def lathe(s,prof,mat,c=(0,0,0),seg=48):
        rows=[[s.bm.verts.new((c[0]+r*math.cos(k*2*math.pi/seg),c[1]+r*math.sin(k*2*math.pi/seg),c[2]+z)) for k in range(seg)] for r,z in prof]; fs=[]
        for p,q in zip(rows,rows[1:]):
            for k in range(seg): fs.append(s.bm.faces.new((p[k],p[(k+1)%seg],q[(k+1)%seg],q[k])))
        fs.append(s.bm.faces.new(rows[-1])); s._fin(fs,mat,True)
    def add(s,me,mat): 
        n=len(s.bm.faces); s.bm.from_mesh(me); s.bm.faces.ensure_lookup_table(); s._fin(s.bm.faces[n:],mat,True)
    def done(s,name,uv=4.):
        s.bm.normal_update(); L=s.bm.loops.layers.uv.active or s.bm.loops.layers.uv.new('UVMap')
        for f in s.bm.faces:
            i,j=[(1,2),(0,2),(0,1)][max(range(3),key=lambda q:abs(f.normal[q]))]
            for l in f.loops: l[L].uv=(l.vert.co[i]/uv,l.vert.co[j]/uv)
        me=bpy.data.meshes.new(name); s.bm.to_mesh(me); s.bm.free()
        for m in s.mats: me.materials.append(M(m))
        me.set_sharp_from_angle(angle=math.radians(40)); BOX[name]=s.boxes; made.append(me); return me
made=[]; BOX={}; YE,TE,ST,LA,OR,CO,BK='M_WorksYellow','M_WorksTeal','M_Steel','M_WorksLamp','M_WorksOrange','M_ConcreteB','M_WorksBlack'; pi=math.pi
# ---- the rim: a stepped retaining wall, lower than the maze so the sky opens up
for v,t,u in(('A','A',3),('B','B',11)):
    H=34.; hi=block('SM_RimHi',18.1,9.,34.,t,u,res=.18,style='rib',chip=.09,seed=1200+ord(v)); H=14.; lo=block('SM_RimLo',18.1,13.,13.,t,u+6,res=.18,style='wall',chip=.10,seed=1210+ord(v))
    bm=bmesh.new(); bm.from_mesh(hi); bm.from_mesh(lo); me=bpy.data.meshes.new('SM_WorksRim_'+v); bm.to_mesh(me); bm.free(); me.materials.append(MA if t=='A' else MB); me.materials.append(MG); me.set_sharp_from_angle(angle=math.radians(38)); made.append(me); BOX[me.name]=[[[-9.05,-4.5,-.4],[9.05,4.5,34]],[[-9.05,-6.5,-.4],[9.05,6.5,13]]]
H=12.; me=block('SM_WorksWeir',15.1,3.,11.,'B',7,res=.14,style='wall',chip=.08,seed=1230); made.append(me); BOX['SM_WorksWeir']=[[[-7.55,-1.5,-.4],[7.55,1.5,11]]]
# ---- copper-green settling tank with a domed lid
b=Build(); b.lathe([(6.7,0),(6.7,1.1),(6.5,1.25)],CO); R=6.; b.lathe([(R,1.2),(R,10.2)]+[(R*math.cos(a),10.2+3.1*math.sin(a)) for a in np.linspace(.1,1.42,12)],TE)
for z in(2.,4.6,7.2,9.8): b.lathe([(R,z-.16),(R+.12,z-.16),(R+.12,z+.16),(R,z+.16)],ST)
b.lathe([(.9,13.1),(.9,14.),(1.2,14.05),(1.2,14.2)],ST,seg=24); b.lathe([(R+.02,5.4),(R+.03,5.4),(R+.03,6.4),(R+.02,6.4)],OR)
for x in(-.3,.3): b.cyl((x,-R-.45,.2),(x,-R-.45,11.2),.045,ST,8)
for z in np.arange(.6,11.2,.38): b.cyl((-.3,-R-.45,z),(.3,-R-.45,z),.025,ST,6)
b.boxes=[[[-6.6,-2.8,0],[6.6,2.8,12]],[[-2.8,-6.6,0],[2.8,6.6,12]],[[-4.8,-4.8,0],[4.8,4.8,12]]]; b.done('SM_WorksTank')
# ---- wash arch: walk through it and it would once have hosed the suit down
b=Build()
for x in(-5,5):
    b.box((x,0,3.6),(.7,2.6,7.2),YE,solid=True); b.box((x,0,.35),(1.1,3.,.7),CO)
    for z in np.arange(1.2,7,1.15): b.cyl((x-.36*np.sign(x),-.9,z),(x-.36*np.sign(x),.9,z),.07,ST,10); [b.cyl((x-.36*np.sign(x),y,z),(x-.72*np.sign(x),y,z-.12),.035,BK,8,.09) for y in(-.8,-.27,.27,.8)]
b.box((0,0,7.45),(10.8,2.6,.8),YE)
for k in range(9): b.box((-4.6+k*1.15,-1.315,7.45),(.42,.05,.84),BK,('Y',.5),0)
for x in np.arange(-3.9,4,1.3): b.cyl((x,0,7.05),(x,0,6.72),.05,ST,8); b.cyl((x,0,6.72),(x,0,6.6),.10,BK,14,.26)
for x in(-2.6,2.6): b.box((x,-1.2,6.95),(1.6,.3,.14),LA)
b.done('SM_WorksArch')
# ---- header tank on legs
b=Build(); 
for x in(-2.6,2.6):
    for y in(-2.6,2.6): b.cyl((x*1.2,y*1.2,0),(x,y,15),.22,ST,12); b.box((x*1.2,y*1.2,.3),(1,1,.6),CO,solid=True)
for z in(4.,8.,12.):
    q=2.6*(1.2-.2*z/15)
    for s_ in(-1,1): b.cyl((-q,s_*q,z),(q,s_*q,z),.10,ST,8); b.cyl((s_*q,-q,z),(s_*q,q,z),.10,ST,8); b.cyl((-q,s_*q,z-4),(q,s_*q,z),.05,ST,6); b.cyl((s_*q,q,z-4),(s_*q,-q,z),.05,ST,6)
b.box((0,0,15.1),(7,7,.25),ST); b.lathe([(3.1,15.2),(3.1,20.4),(2.9,20.8),(.4,21.9)],YE); b.lathe([(3.12,17.2),(3.14,17.2),(3.14,18.3),(3.12,18.3)],BK); b.cyl((0,0,0),(0,0,15),.32,TE,16); b.done('SM_WorksHeader')
# ---- chimney with orange bands
b=Build(); b.lathe([(3.4,0),(3.2,3),(2.0,46),(2.25,46.2),(2.25,47.2),(1.7,47.3)],CO,seg=40)
for z in(36.,40.,44.): r=3.2-1.2*(z-3)/43; b.lathe([(r+.03,z),(r-.01,z+1.6)],OR,seg=40)
b.boxes=[[[-2.6,-2.6,0],[2.6,2.6,46]]]; b.done('SM_WorksStack')
# ---- pipe run on brackets along the rim
b=Build(); b.cyl((-9,0,0),(9,0,0),.85,TE,28); b.cyl((-9,-.1,-1.5),(9,-.1,-1.5),.32,YE,16)
for x in(-8.9,-3,3): b.cyl((x-.12,0,0),(x+.12,0,0),1.06,ST,28); b.box((x,.95,-.9),(.35,2.2,.3),ST); b.box((x,2.,-.6),(.5,.15,3.),ST)
b.done('SM_WorksPipe')
# ---- lamp post, drums, locker block, drying rack
b=Build(); b.cyl((0,0,0),(0,0,7),.10,ST,12,.075); b.box((0,0,.15),(.6,.6,.3),CO); b.cyl((0,0,6.9),(0,-1.5,7.3),.05,ST,8); b.cyl((0,-1.5,7.32),(0,-1.5,7.05),.12,BK,18,.42); b.cyl((0,-1.5,7.04),(0,-1.5,6.98),.30,LA,18); b.boxes=[[[-.2,-.2,0],[.2,.2,7]]]; b.done('SM_WorksLampPost')
b=Build(); rr=np.random.default_rng(5)
for x,y,z,m in((0,0,0,YE),(.64,.1,0,YE),(.28,.6,0,OR),(-.6,.35,0,YE),(.30,.25,.9,YE)):
    b.lathe([(.29,z),(.30,z+.02),(.30,z+.28),(.315,z+.3),(.30,z+.32),(.30,z+.57),(.315,z+.59),(.30,z+.61),(.30,z+.87),(.28,z+.88)],m,(x,y,0),28); b.cyl((x+.14,y,z+.87),(x+.14,y,z+.90),.04,BK,10)
b.boxes=[[[-.9,-.3,0],[.95,.9,.9]]]; b.done('SM_WorksDrums')
b=Build(); H=6.; sh=block('SM_shed',13.,7.,5.4,'B',3,res=.14,style='plain',chip=.05,seed=1250); b.add(sh,CO); b.box((0,0,5.55),(13.6,7.6,.35),ST); b.box((0,-3.56,4.35),(13.05,.06,.55),YE,bev=0)
for x in(-4.6,0,4.6): b.box((x,-3.55,1.35),(1.5,.14,2.6),TE); b.box((x+.5,-3.66,1.3),(.08,.1,.3),ST); b.box((x,-3.75,3.2),(1.1,.35,.14),LA)
b.boxes=[[[-6.6,-3.6,0],[6.6,3.6,5.6]]]; b.done('SM_WorksShed')
b=Build()                                                                                      # a rail of empty suits
for x in(-2.6,2.6): b.cyl((x,0,0),(x,0,2.5),.05,ST,10); b.cyl((x,-.5,.05),(x,.5,.05),.05,ST,8)
b.cyl((-2.7,0,2.5),(2.7,0,2.5),.04,ST,10); b.boxes=[[[-2.7,-.25,0],[2.7,.25,2.5]]]
def ell(c,r,mat,tw=0):
    q=bmesh.ops.create_uvsphere(b.bm,u_segments=20,v_segments=12,radius=1); vs=q['verts']
    for v in vs:
        k=1+.05*math.sin(v.co.z*9+c[0]*7)+.04*math.sin(v.co.x*8+v.co.y*5+c[0]*3); v.co=Vector((v.co.x*r[0]*k,v.co.y*r[1]*k,v.co.z*r[2]))
    bmesh.ops.rotate(b.bm,verts=vs,matrix=Matrix.Rotation(tw,3,'Y')); bmesh.ops.translate(b.bm,verts=vs,vec=c); b._fin({f for v in vs for f in v.link_faces},mat,True)
for i,x in enumerate((-2.05,-1.2,-.1,.85,1.95)):
    d=[0,.05,-.04,.03,-.06][i]; b.cyl((x,0,2.5),(x,0,2.28),.012,ST,6); ell((x,0,2.12),(.13,.12,.18),YE); ell((x,-.1,2.09),(.075,.05,.085),BK); ell((x+d*.4,0,1.55),(.25,.13,.46),YE,d); ell((x+d,0,.98),(.21,.12,.3),YE,d)
    for s_ in(-1,1): ell((x+s_*.29+d*.6,0,1.42),(.075,.07,.42),YE,-s_*.10+d); ell((x+s_*.11+d,0,.55),(.095,.09,.42),YE,d); ell((x+s_*.11+d*1.4,-.03,.17),(.085,.14,.09),BK)
b.done('SM_WorksSuits')
r=np.random.default_rng(9)                                                                       # standing water
for k in range(3):
    n=72; a=np.arange(n)*2*pi/n; rad=1+sum(r.uniform(.05,.2)/m**.5*np.sin(m*a+r.uniform(0,6)) for m in(2,3,5,7)); v=np.c_[rad*np.cos(a)*9,rad*np.sin(a)*6,0*a]; made.append(mk('SM_WorksPool_%d'%k,v,np.arange(n)[None],np.zeros((n,2)),M('M_Water'))); BOX['SM_WorksPool_%d'%k]=[]
# ---- the overgrowth kit, highest detail only: Nanite does the rest
for f in sorted(os.listdir(KIT+'/Models')):
    if 'Leaf_Single' in f: continue
    old=set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=KIT+'/Models/'+f); new=[o for o in bpy.data.objects if o not in old]; o=[q for q in new if q.name.endswith('LOD0')][0]; me=o.data.copy(); me.transform(o.matrix_world); me.name='SM_Kit_'+f[3:-4]; me.materials.clear(); me.materials.append(M('M_Overgrowth')); BOX[me.name]=[]; made.append(me)
    for q in new: bpy.data.objects.remove(q)
info={}
for me in made:
    n=me.name; o=bpy.data.objects.new(n,me); sc.collection.objects.link(o)
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_vertex_color='ACTIVE',export_active_vertex_color_when_no_material=True,export_animations=False,export_tangents=False)
    co=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); info[n]=dict(min=co.min(0).tolist(),max=co.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons),boxes=BOX[n]); print('##',n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',np.round(co.min(0),2),np.round(co.max(0),2),info[n]['mats'],flush=True)
json.dump(info,open(OUT+'/meshes_works.json','w'),indent=1); bpy.ops.wm.save_as_mainfile(filepath=OUT+'/works_parts.blend')
