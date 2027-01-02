# Real slots: doors that bolt into each other and stand flush in the wall, guides and a gap for walls that sink.
# blender --background --factory-startup --python 45_slot_meshes.py
import bpy,bmesh,math,random,json,os,numpy as np
from mathutils import Vector,Matrix,noise
O='C:/Users/Sam/Documents/ConcreteMaze/export/ue/'; D=O+'big/'; W=json.load(open(O+'meshes.json')); os.makedirs(D,exist_ok=True); INFO={}; PREV=[]
def mat(n): return bpy.data.materials.get(n) or bpy.data.materials.new(n)
def load(n):
    bpy.ops.import_scene.gltf(filepath=O+n+'.glb'); o=next(q for q in bpy.context.selected_objects if q.type=='MESH'); bpy.context.view_layer.objects.active=o; bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    for m in list(o.data.materials): pass
    for i,m in enumerate(o.data.materials):
        k=W[n]['mats'][i] if not m else m.name.split('.')[0]; o.data.materials[i]=mat(k)
    for k in W[n]['mats'][len(o.data.materials):]: o.data.materials.append(mat(k))
    return o
class MB:
    def __init__(s): s.v=[];s.f=[];s.m=[];s.uv=[];s.col=[];s.names=[]
    def mi(s,n):
        if n not in s.names: s.names.append(n)
        return s.names.index(n)
    def quad(s,P,m,sc=24.,uv=None,col=None):
        b=len(s.v); s.v+=[tuple(p) for p in P]; s.f.append(tuple(range(b,b+len(P)))); s.m.append(s.mi(m))
        if uv is None:
            n=(Vector(P[1])-Vector(P[0])).cross(Vector(P[2])-Vector(P[0])); a=max(range(3),key=lambda k:abs(n[k])); uv=[((p[1],p[2]) if a==0 else (p[0],p[2]) if a==1 else (p[0],p[1])) for p in P]; uv=[(u/sc,v/sc) for u,v in uv]
        s.uv+=uv; s.col+=[col or (1,1,1,1)]*len(P)
    def box(s,c,h,m='M_Steel',e=.015,rot=None):
        """a bevelled box"""
        bm=bmesh.new(); bmesh.ops.create_cube(bm,size=2); [setattr(v,'co',Vector((v.co.x*h[0],v.co.y*h[1],v.co.z*h[2]))) for v in bm.verts]
        e=min(e,min(h)*.45)
        if e>0: bmesh.ops.bevel(bm,geom=list(bm.edges),offset=e,segments=1,affect='EDGES')
        M=(rot or Matrix.Identity(3))
        for f in bm.faces: s.quad([M@v.co+Vector(c) for v in f.verts],m,4.)
        bm.free()
    def sheet(s,o,u,v,nu,nv,m,rough=.0,sc=24.,seed=0):
        """a gridded panel from corner o along u and v"""
        o,u,v=Vector(o),Vector(u),Vector(v); n=u.cross(v).normalized(); G=[[None]*(nv+1) for _ in range(nu+1)]
        for i in range(nu+1):
            for j in range(nv+1):
                p=o+u*(i/nu)+v*(j/nv); d=0 if i in(0,nu) or j in(0,nv) else (noise.fractal(Vector((p.x*.6+seed,p.y*.6,p.z*.6)),1,2,4)*rough); G[i][j]=p+n*d
        for i in range(nu):
            for j in range(nv): s.quad([G[i][j],G[i+1][j],G[i+1][j+1],G[i][j+1]],m,sc)
def save(n,mb=None,ob=None,boxes=None,smooth=40):
    """ob: an existing wall with its faces kept, joined with what mb adds"""
    parts=[]
    if mb and mb.v:
        me=bpy.data.meshes.new(n+'_x'); me.from_pydata(mb.v,[],mb.f); [me.materials.append(mat(k)) for k in mb.names]; me.polygons.foreach_set('material_index',mb.m); L=me.uv_layers.new(name='UVMap'); ix=[v for f in mb.f for v in f]; L.data.foreach_set('uv',[c for i in ix for c in mb.uv[i]])
        if any(c!=(1,1,1,1) for c in mb.col): C=me.color_attributes.new('Color','FLOAT_COLOR','POINT'); C.data.foreach_set('color',[c for q in mb.col for c in q])
        o=bpy.data.objects.new(n+'_x',me); bpy.context.scene.collection.objects.link(o); parts.append(o)
    if ob: parts.insert(0,ob)
    bpy.ops.object.select_all(action='DESELECT'); [p.select_set(True) for p in parts]; bpy.context.view_layer.objects.active=parts[0]
    if ob and len(parts)>1:
        nm=ob.data.uv_layers[0].name
        for p in parts[1:]: p.data.uv_layers[0].name=nm
        bpy.ops.object.join()
    o=parts[0]; o.name=n; o.data.name=n
    if not ob:
        bm=bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-4); bm.to_mesh(o.data); bm.free(); o.data.shade_smooth(); o.data.set_sharp_from_angle(angle=math.radians(smooth))
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=D+n+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False,export_vertex_color='ACTIVE' if o.data.color_attributes else 'NONE')
    c=np.empty(len(o.data.vertices)*3); o.data.vertices.foreach_get('co',c); c=c.reshape(-1,3); INFO[n]=dict(min=c.min(0).tolist(),max=c.max(0).tolist(),mats=[m.name for m in o.data.materials],polys=len(o.data.polygons),boxes=boxes or []); print('##',n,len(o.data.polygons),c.min(0).round(2),c.max(0).round(2),flush=True); o.hide_render=True; PREV.append(o)
def cut(o,test):
    bm=bmesh.new(); bm.from_mesh(o.data); k=[f for f in bm.faces if test(f.calc_center_median(),f.normal)]; bmesh.ops.delete(bm,geom=k,context='FACES'); bm.to_mesh(o.data); bm.free(); return len(k)
SL,TOP=1.74,23.32                                       # half the slot, and how high it goes
def mouth(mb,x,sg,sl,top):
    """steel lips round an opening in a face at x looking along sg"""
    for q in(-1,1):
        mb.box((x+sg*.03,q*(sl+.11),top/2),(.09,.13,top/2)); mb.box((x-sg*.9,q*(sl+.0),1.15),(.85,.03,.14)); mb.box((x-sg*.9,q*(sl+.0),top*.52),(.85,.03,.14))
        for z in np.arange(.7,top,1.3): mb.box((x+sg*.13,q*(sl+.11),z),(.025,.045,.045),e=.01)
    mb.box((x+sg*.03,0,top+.10),(.09,sl+.24,.12))

import sys
D=O+'glade/'                                            # new versions live with the field's models, they win over the old ones
# ---- the pillar beside a doorway: a deeper, wider slot for a thicker door
o=load('SM_Pillar_02'); sl,top=1.74,22.95; H=24.68; cut(o,lambda c,n:c.x>1.9 and abs(c.y)<sl+.02 and c.z<top+.02); mb=MB(); C='M_ConcreteB'
mb.sheet((-2.1,sl,-.05),(4.3,0,0),(0,0,top+.05),10,58,C,.02); mb.sheet((2.2,-sl,-.05),(-4.3,0,0),(0,0,top+.05),10,58,C,.02); mb.sheet((-2.1,-sl,-.05),(0,2*sl,0),(0,0,top+.05),7,58,C,.02); mb.sheet((-2.1,sl,top),(4.3,0,0),(0,-2*sl,0),10,7,C,.02); mb.sheet((-2.1,-sl,.03),(4.3,0,0),(0,2*sl,0),10,7,'M_Ground',0,12.)
mouth(mb,2.2,1,sl,top); mb.box((-2.02,0,1.2),(.08,.9,.4)); mb.box((-2.02,0,12),(.08,.9,.4))
save('SM_PocketDoor',mb,o,[[(-2.2,sl,-.4),(2.2,2.2,H)],[(-2.2,-2.2,-.4),(2.2,-sl,H)],[(-2.2,-2.2,top),(2.2,2.2,H)],[(-2.24,-2.2,-.4),(-2.12,2.2,H)]])
# ---- door steel: the bolts come off as a part of their own, and every bolt gets a socket in the other leaf
def islands(bm):
    seen=set()
    for v in bm.verts:
        if v in seen: continue
        st=[v]; isl=[]; seen.add(v)
        while st:
            q=st.pop(); isl.append(q)
            for e in q.link_edges:
                w=e.other_vert(q)
                if w not in seen: seen.add(w); st.append(w)
        yield isl
BZ={'L':[1.2,5.6,10.,14.4,18.8],'R':[3.4,7.8,12.2,16.6,21.]}
def disc(mb,x,z,r0,r1,sg,m,n=40):
    P=lambda r,i:(x,r*math.cos(6.28319*i/n),z+r*math.sin(6.28319*i/n))
    for i in range(n):
        q=[P(r1,i),P(r1,i+1),P(r0,i+1),P(r0,i)] if r0>0 else [P(r1,i),P(r1,i+1),(x,0,z)]; mb.quad(q if sg>0 else q[::-1],m,4.)
def tube(mb,x0,x1,z,r,out,m,n=40):
    P=lambda x,i:(x,r*math.cos(6.28319*i/n),z+r*math.sin(6.28319*i/n))
    for i in range(n):
        q=[P(x0,i),P(x1,i),P(x1,i+1),P(x0,i+1)]; mb.quad(q if (x1>x0)!=out else q[::-1],m,4.)
for s,sg in(('L',1),('R',-1)):
    for part in('Steel','Bolts'):
        o=load('SM_DoorSteel_'+s); o.data.materials.clear(); o.data.materials.append(mat('M_Steel'))
        for p in o.data.polygons: p.material_index=0
        bm=bmesh.new(); bm.from_mesh(o.data); cp=bm.copy(); bmesh.ops.remove_doubles(cp,verts=cp.verts,dist=1e-4); rng=[]
        for isl in islands(cp):
            xs=[v.co.x*sg for v in isl]
            if max(xs)>3.3: rng.append(([min(v.co[k] for v in isl)-.01 for k in range(3)],[max(v.co[k] for v in isl)+.01 for k in range(3)]))
        cp.free(); isb=lambda f:any(all(all(a[k]<=v.co[k]<=b[k] for k in range(3)) for v in f.verts) and max(abs(v.co.y) for v in f.verts)<=.31 for a,b in rng)
        k=[f for f in bm.faces if isb(f)==(part=='Steel')]; bmesh.ops.delete(bm,geom=k,context='FACES'); bm.to_mesh(o.data); bm.free(); mb=MB()
        if part=='Steel':
            for z in BZ['R' if s=='L' else 'L']: x=2.045*sg; disc(mb,x,z,.345,.46,sg,'M_Steel'); tube(mb,1.98*sg,x,z,.46,True,'M_Steel'); tube(mb,x,1.99*sg,z,.345,False,'M_Steel'); disc(mb,2.034*sg,z,0,.35,sg,'M_Slot')
        save('SM_DoorSteelB_'+s if part=='Steel' else 'SM_DoorBolts_'+s,mb if mb.v else None,o)
# ---- curb round a wall that sinks, with a dark gap the wall drops into
mb=MB()
for q in(-1,1):
    mb.box((0,q*1.87,.045),(4.05,.15,.075))
    for x in np.arange(-3.6,3.7,.6): mb.box((x,q*1.87,.125),(.04,.04,.015),e=.008)
    mb.box((0,q*2.10,.02),(4.05,.10,.05),'M_ConcreteA')
for q in(-1,1): mb.quad([(-4.05,min(q*1.60,q*1.76),.050),(4.05,min(q*1.60,q*1.76),.050),(4.05,max(q*1.60,q*1.76),.050),(-4.05,max(q*1.60,q*1.76),.050)],'M_Slot',4.)
save('SM_SinkCurb',mb)
# ---- upright guides on the posts either side, so the wall runs in a groove
mb=MB()
for e in(-1,1):
    for q in(-1,1):
        mb.box((e*3.80,q*1.80,11.75),(.12,.10,11.75)); mb.box((e*3.74,q*1.98,11.75),(.05,.14,11.75))
        for z in np.arange(.9,23,1.5): mb.box((e*3.68,q*2.02,z),(.025,.045,.045),e=.01)
save('SM_SinkGuide',mb)
json.dump(INFO,open(D+'meshes_glade_slots.json','w'),indent=1)
sc=bpy.context.scene; sc.render.engine='BLENDER_WORKBENCH'; sh=sc.display.shading; sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_cavity=True; sh.show_backface_culling=True; sc.render.resolution_x=sc.render.resolution_y=560; sc.render.image_settings.file_format='JPEG'
for k,c in(('M_Steel',(.28,.30,.33,1)),('M_ConcreteA',(.62,.60,.56,1)),('M_ConcreteB',(.56,.54,.5,1)),('M_Ground',(.35,.33,.28,1)),('M_Slot',(0,0,0,1))): mat(k).diffuse_color=c
cd=bpy.data.cameras.new('c'); cam=bpy.data.objects.new('c',cd); sc.collection.objects.link(cam); sc.camera=cam; cd.clip_end=500; cd.lens=32
for o in PREV:
    o.hide_render=False; c=Vector((0,0,3.2)); dr=Vector((-1 if o.name.endswith('_R') else 1,-.75,.35)).normalized(); cam.location=c+dr*11; cam.rotation_euler=(-dr).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=D+'pv_'+o.name+'.jpg'; bpy.ops.render.render(write_still=True); o.hide_render=True
print('## MESHES DONE')
