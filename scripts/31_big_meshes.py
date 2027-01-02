# Slots, posts, rails, plates and vines for the big maze. blender --background --factory-startup --python 31_big_meshes.py
import bpy,bmesh,math,random,json,os,numpy as np
from mathutils import Vector,Matrix,noise
O='C:/Users/Sam/Documents/ConcreteMaze/export/ue/'; D=O+'big/'; os.makedirs(D,exist_ok=True); INFO={}; PREV=[]
def mat(n): return bpy.data.materials.get(n) or bpy.data.materials.new(n)
def load(n):
    bpy.ops.import_scene.gltf(filepath=O+n+'.glb'); o=next(q for q in bpy.context.selected_objects if q.type=='MESH'); bpy.context.view_layer.objects.active=o; bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    for m in list(o.data.materials): pass
    want=json.load(open(O+'meshes.json'))[n]['mats']
    for i in range(max(len(o.data.materials),len(want))):
        if i>=len(o.data.materials): o.data.materials.append(None)
        o.data.materials[i]=mat(want[min(i,len(want)-1)])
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
# ---- the pillar a sliding wall runs through
o=load('SM_Pillar_00'); k=cut(o,lambda c,n:abs(c.x)>1.9 and abs(c.y)<SL+.02 and c.z<TOP+.02 and abs(n.x)>.25); mb=MB(); C='M_ConcreteA'
for q in(-1,1): mb.sheet((-2.2*q,q*SL,-.05),(4.4*q,0,0),(0,0,TOP+.05),10,60,C,.03)
mb.sheet((-2.2,SL,TOP),(4.4,0,0),(0,-2*SL,0),10,8,C,.02); mb.sheet((-2.2,-SL,.03),(4.4,0,0),(0,2*SL,0),10,8,'M_Ground',0,12.)
for q in(-1,1): mouth(mb,2.2*q,q,SL,TOP)
for q in(-1,1): mb.box((0,q*.95,.06),(2.25,.05,.05))
H=24.68; save('SM_PocketPillar',mb,o,[[(-2.2,SL,-.4),(2.2,2.2,H)],[(-2.2,-2.2,-.4),(2.2,-SL,H)],[(-2.2,-2.2,TOP),(2.2,2.2,H)]])
# ---- the hollow wall it ends up in
for v,src in((0,'SM_Wall_00'),(1,'SM_Wall_03')):
    o=load(src); C='M_ConcreteA' if v==0 else 'M_ConcreteB'; cut(o,lambda c,n:c.x<-3.8 and abs(c.y)<SL+.02 and c.z<TOP+.02); mb=MB()
    for q in(-1,1): mb.sheet((-4.05*q if q>0 else 3.9,q*SL,-.05),((7.95)*q,0,0),(0,0,TOP+.05),18,60,C,.03) if q<0 else mb.sheet((-4.05,SL,-.05),(7.95,0,0),(0,0,TOP+.05),18,60,C,.03)
    mb.sheet((3.9,SL,-.05),(0,-2*SL,0),(0,0,TOP+.05),8,60,C,.03); mb.sheet((-4.05,SL,TOP),(7.95,0,0),(0,-2*SL,0),18,8,C,.02); mb.sheet((-4.05,-SL,.03),(7.95,0,0),(0,2*SL,0),18,8,'M_Ground',0,12.)
    for q in(-1,1): mb.box((-.05,q*.95,.06),(3.95,.05,.05))
    for z in(1.2,11.5,21.5): mb.box((3.82,0,z),(.10,1.1,.42)); mb.box((3.70,0,z),(.05,.8,.28))
    save('SM_PocketWall_%d'%v,mb,o,[[(-4.07,SL,-.4),(4.07,2.08,23.99)],[(-4.07,-2.08,-.4),(4.07,-SL,23.99)],[(3.9,-2.08,-.4),(4.07,2.08,23.99)],[(-4.07,-2.08,TOP),(4.07,2.08,23.99)]])
# ---- pillar beside a doorway, open on the door's side
o=load('SM_Pillar_02'); sl,top=1.44,22.95; cut(o,lambda c,n:c.x>1.9 and abs(c.y)<sl+.02 and c.z<top+.02); mb=MB(); C='M_ConcreteB'
mb.sheet((-2.1,sl,-.05),(4.3,0,0),(0,0,top+.05),10,58,C,.02); mb.sheet((2.2,-sl,-.05),(-4.3,0,0),(0,0,top+.05),10,58,C,.02); mb.sheet((-2.1,-sl,-.05),(0,2*sl,0),(0,0,top+.05),7,58,C,.02); mb.sheet((-2.1,sl,top),(4.3,0,0),(0,-2*sl,0),10,7,C,.02); mb.sheet((-2.1,-sl,.03),(4.3,0,0),(0,2*sl,0),10,7,'M_Ground',0,12.)
mouth(mb,2.2,1,sl,top); mb.box((-2.02,0,1.2),(.08,.9,.4)); mb.box((-2.02,0,12),(.08,.9,.4))
save('SM_PocketDoor',mb,o,[[(-2.2,sl,-.4),(2.2,2.2,H)],[(-2.2,-2.2,-.4),(2.2,-sl,H)],[(-2.2,-2.2,top),(2.2,2.2,H)],[(-2.24,-2.2,-.4),(-2.12,2.2,H)]])
# ---- round post a swinging wall hangs on
mb=MB(); n=72; rz=2.26; Z=list(np.arange(-.4,24.7,.3))+[24.7]
def rr(i,z): a=2*math.pi*(i%n)/n; return rz+.03*noise.fractal(Vector((math.cos(a)*1.6,math.sin(a)*1.6,z*.7)),1,2,4)-(.05 if min(abs(z-g) for g in(6,12,18))<.16 else 0)
for a,b in zip(Z,Z[1:]):
    for i in range(n):
        q=lambda i,z:(rr(i,z)*math.cos(2*math.pi*i/n),rr(i,z)*math.sin(2*math.pi*i/n),z); w=2*math.pi*rz; mb.quad([q(i,a),q(i+1,a),q(i+1,b),q(i,b)],'M_ConcreteA',uv=[(i/n*w/24,a/24),((i+1)/n*w/24,a/24),((i+1)/n*w/24,b/24),(i/n*w/24,b/24)])
mb.quad([(rr(i,24.7)*math.cos(2*math.pi*i/n),rr(i,24.7)*math.sin(2*math.pi*i/n),24.7) for i in range(n)],'M_ConcreteA')
ZC=[1.6,7.0,12.4,17.8,22.2]
def ring(mb,r0,r1,z0,z1,a0=0,a1=2*math.pi,m='M_Steel',n=64):
    full=a1-a0>6.28; A=[a0+(a1-a0)*i/n for i in range(n+1)]; P=lambda r,a,z:(r*math.cos(a),r*math.sin(a),z)
    for a,b in zip(A,A[1:]):
        mb.quad([P(r1,a,z0),P(r1,b,z0),P(r1,b,z1),P(r1,a,z1)],m,4.); mb.quad([P(r0,b,z0),P(r0,a,z0),P(r0,a,z1),P(r0,b,z1)],m,4.); mb.quad([P(r0,a,z1),P(r1,a,z1),P(r1,b,z1),P(r0,b,z1)],m,4.); mb.quad([P(r1,a,z0),P(r0,a,z0),P(r0,b,z0),P(r1,b,z0)],m,4.)
    if not full:
        for a,s in((a0,1),(a1,-1)): q=[P(r0,a,z0),P(r1,a,z0),P(r1,a,z1),P(r0,a,z1)]; mb.quad(q if s>0 else q[::-1],m,4.)
for z in ZC: ring(mb,2.2,2.38,z-.62,z-.50); ring(mb,2.2,2.38,z+.50,z+.62)
ring(mb,2.2,2.75,-.02,.10)
save('SM_HingePost',mb,None,[[(-2.25,-.95,-.4),(2.25,.95,24.7)],[(-.95,-2.25,-.4),(.95,2.25,24.7)],[(-1.62,-1.62,-.4),(1.62,1.62,24.7)]])
# ---- straps on the swinging wall: its middle is 5.85 m out from the post
mb=MB(); X0=-5.85/.955
for z in ZC:
    A=math.radians(50); ring2=MB(); ring(ring2,2.42,2.60,z-.45,z+.45,-A,A,n=20)
    for f,m in zip(ring2.f,ring2.m): mb.quad([(ring2.v[i][0]+X0,ring2.v[i][1],ring2.v[i][2]) for i in f],'M_Steel',4.)
    for q in(-1,1):
        mb.box((X0+3.2,q*1.70,z),(1.5,.06,.34))
        for x in(2.5,3.3,4.1): mb.box((X0+x,q*1.78,z+.16),(.07,.04,.07)); mb.box((X0+x,q*1.78,z-.16),(.07,.04,.07))
for q in(-1,1): mb.box((3.2,q*.8,.10),(.35,.12,.10))                                  # the shoes that ride the rail
save('SM_SwingStrap',mb)
mb=MB(); ring(mb,8.55,8.70,-.02,.055,0,math.pi/2,n=40); ring(mb,8.95,9.10,-.02,.055,0,math.pi/2,n=40); ring(mb,8.45,9.20,-.04,.02,0,math.pi/2,n=40)
for i in range(13): a=math.pi/2*(i+.5)/13; mb.box((8.825*math.cos(a),8.825*math.sin(a),.03),(.45,.07,.012),rot=Matrix.Rotation(a,3,'Z'))
save('SM_SwingRail',mb)
# ---- steel jamb the wall closes into: plate on the pillar, and a stop on the far side
for nm,sg in(('L',1),('R',-1)):
    mb=MB(); mb.box((.0,0,11.6),(.05,1.95,11.6)); mb.box((-.42,sg*1.80,11.6),(.42,.10,11.6)); mb.box((-.80,sg*1.80,11.6),(.05,.16,11.6))
    for z in np.arange(.8,23,1.4): mb.box((-.07,-sg*1.75,z),(.03,.05,.05)); mb.box((-.4,sg*1.93,z),(.06,.04,.06))
    for z in(3,9,15,21): mb.box((-.10,0,z),(.07,1.2,.22))
    save('SM_Jamb_'+nm,mb)
# ---- curb round a wall that sinks; its top is the lid
mb=MB()
for q in(-1,1):
    mb.box((0,q*1.86,.045),(4.05,.16,.075)); mb.box((3.95*q,0,.045),(.10,1.9,.075))
    for x in np.arange(-3.6,3.7,.6): mb.box((x,q*1.86,.125),(.04,.04,.015),e=.008)
    mb.box((0,q*2.10,.02),(4.05,.10,.05),'M_ConcreteA')
save('SM_SinkCurb',mb)
# ---- the plates: tall thin rolled steel, a fold down each edge that hooks over the next one. 6 m wide, turning about the middle
for v in range(4):
    R=random.Random(v); hh=(33.,39.,45.,36.)[v]; mb=MB(); pr=[(-3.02,.10),(-3.02,-.34),(-2.78,-.34),(-2.70,-.07),(-.95,-.07),(-.80,-.30),(.80,-.30),(.95,-.07),(2.70,-.07),(2.78,-.10),(3.00,-.10),(3.00,.36),(2.76,.36),(2.68,.07),(.95,.07),(.80,.30),(-.80,.30),(-.95,.07),(-2.70,.07),(-2.78,.10)]; n=len(pr); zs=list(np.arange(.12,hh,1.0))+[hh]; tp=[R.uniform(-.5,.25) for _ in pr]
    bow=lambda z:.05*math.sin(z*.13+v)+.02*math.sin(z*.7+v*2)
    def P(i,z): x,y=pr[i%n]; t=z if z<hh else z+tp[i%n]+(1.6*max(0,x/3) if v%2 else -1.1*max(0,x/3)); return (x,y+bow(min(z,hh)),t)
    L=np.cumsum([0]+[math.dist(pr[i],pr[(i+1)%n]) for i in range(n)])
    for a,b in zip(zs,zs[1:]):
        for i in range(n): mb.quad([P(i,a),P(i+1,a),P(i+1,b),P(i,b)],'M_Steel',uv=[(L[i]/4,a/4),(L[i+1]/4,a/4),(L[i+1]/4,b/4),(L[i]/4,b/4)])
    mb.quad([P(i,hh) for i in range(n)],'M_Steel',4.); mb.quad([P(i,.12) for i in range(n)][::-1],'M_Steel',4.)
    for z in np.arange(4.5,hh-2,6.): mb.box((-1.85,-.10+bow(z),z),(.82,.04,.12)); mb.box((1.85,.10+bow(z),z),(.82,.04,.12))
    for z in np.arange(1.5,hh-1,1.5):
        for q in(-1,1): mb.box((q*.62,q*.31+bow(z),z),(.045,.03,.045),e=.01)
    save('SM_Blade_%d'%v,mb,None,[[(-3.,-.34,0),(3.,.34,hh)]])
mb=MB(); ring(mb,.0,1.02,-.05,.035,n=40); ring(mb,1.10,1.34,-.05,.07,n=40); ring(mb,.0,.62,.0,.10,n=32)
for q in(-1,1): mb.box((0,q*.47,.03),(3.0,.09,.05)); 
for q in(-1,1): mb.box((2.05*q,0,.005),(.95,.40,.02))
save('SM_BladeBase',mb)
# ---- vines strung between two walls: rope, leaves, and strands hanging off it. Span 7.9 m
leaf=[(0,0,0),(.45,.34,.05),(.33,.72,.02),(0,1.05,-.07),(-.33,.72,.02),(-.45,.34,.05)]
for v in range(3):
    R=random.Random(40+v); mb=MB(); sp=7.9; sag=(1.5,2.3,1.0)[v]
    def rope(pts,r0,col):
        k=6; rows=[]
        for i,p in enumerate(pts):
            t=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized(); a=t.orthogonal().normalized(); b=t.cross(a); rr_=r0*(1-.5*i/len(pts) if col else 1); rows.append([p+(a*math.cos(6.2832*q/k)+b*math.sin(6.2832*q/k))*rr_ for q in range(k)])
        for A,B in zip(rows,rows[1:]):
            for q in range(k): mb.quad([A[q],A[(q+1)%k],B[(q+1)%k],B[q]],'M_Ivy',col=(.33,.26,.17,1))
    def leafat(p,s):
        M=Matrix.Rotation(R.uniform(0,6.28),3,'Z')@Matrix.Rotation(R.uniform(1.9,2.9),3,'X')@Matrix.Rotation(R.uniform(-.5,.5),3,'Y'); g=R.uniform(.75,1.15); c=(.30*g+R.uniform(0,.08),.47*g,.16*g,1); q=[p+M@(Vector(l)*s) for l in leaf]
        mb.quad([q[0],q[1],q[2],q[3]],'M_Ivy',col=c); mb.quad([q[0],q[3],q[4],q[5]],'M_Ivy',col=tuple(x*.88 for x in c[:3])+(1,))
    main=[Vector((-sp/2+sp*i/60,.10*math.sin(i*.21+v),-sag*4*(i/60)*(1-i/60)+.05*math.sin(i*.9))) for i in range(61)]; rope(main,.045,False); rope([p+Vector((0,.05*math.cos(i*.8),.05*math.sin(i*.8))) for i,p in enumerate(main)],.025,False)
    for p in main:
        for _ in range(9): leafat(p+Vector((R.gauss(0,.07),R.gauss(0,.09),R.gauss(-.03,.07))),R.uniform(.07,.14))
    for i in range(3,58):
        if R.random()<.62:
            ln=R.uniform(.3,1.9)*(1-.45*abs(i-30)/30); q=[main[i]+Vector((R.gauss(0,.02)*t,R.gauss(0,.02)*t,-ln*t/8)) for t in range(9)]; rope(q,.010,True)
            for t in range(int(ln*26)): w=R.random(); leafat(main[i]+Vector((R.gauss(0,.035),R.gauss(0,.035),-ln*w)),R.uniform(.05,.10)*(1.1-.5*w))
    save('SM_VineRope_%d'%v,mb)
json.dump(INFO,open(D+'meshes_big.json','w'),indent=1)
# ---- a look at them
sc=bpy.context.scene; sc.render.engine='BLENDER_WORKBENCH'; sh=sc.display.shading; sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_cavity=True; sh.show_shadows=True; sh.show_backface_culling=True; sc.render.resolution_x=sc.render.resolution_y=480; sc.render.image_settings.file_format='JPEG'
for k,c in(('M_Steel',(.28,.30,.33,1)),('M_ConcreteA',(.62,.60,.56,1)),('M_ConcreteB',(.56,.54,.5,1)),('M_Ground',(.35,.33,.28,1)),('M_Ivy',(.2,.4,.1,1))): mat(k).diffuse_color=c
cd=bpy.data.cameras.new('c'); cam=bpy.data.objects.new('c',cd); sc.collection.objects.link(cam); sc.camera=cam; cd.clip_end=500; cd.lens=32
for o in PREV:
    if o.name[-1] in '123' and 'Blade' not in o.name: continue
    o.hide_render=False; b=INFO[o.name]; low='Pocket' in o.name or 'Hinge' in o.name or 'Jamb' in o.name; c=(Vector(b['min'])+Vector(b['max']))/2; c.z=2.4 if low else c.z; sz=7.5 if low else max(b['max'][k]-b['min'][k] for k in range(3))
    dr=Vector((1 if 'Door' in o.name else -1,-.75,.35)).normalized(); cam.location=c+dr*sz*1.35; cam.rotation_euler=(-dr).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=D+'pv_'+o.name+'.jpg'; bpy.ops.render.render(write_still=True); o.hide_render=True
print('## MESHES DONE')
