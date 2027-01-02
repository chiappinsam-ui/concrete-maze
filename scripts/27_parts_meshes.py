"""TRIALS: somewhere for every moving wall to go. Hollow housings for sliding walls, pocketed pillars for the doors, round hinge posts and their
steel straps, shafts for the walls that sink, rails, the bed the Plates run in, broken concrete, and the floor itself with the holes cut out of it.
python 27_parts_meshes.py <export/ue/giant folder> <export/ue/floor_plan.json>   (needs bpy, shapely, mapbox_earcut; run after 24 and 25)"""
import bpy,bmesh,numpy as np,math,json,sys,os,random
from mathutils import noise,Vector,Matrix
from shapely.geometry import Polygon,box as Box,Point
from shapely.affinity import rotate,translate
import mapbox_earcut as earcut
OUT,PLAN=sys.argv[1:3]; plan=json.load(open(PLAN)); HT=(30.,38.,46.); TAU=2*math.pi; bpy.ops.wm.read_factory_settings(use_empty=True); MT={}
info=json.load(open(OUT+'/meshes_round.json')); info={k:v for k,v in info.items() if k.startswith(('SM_Plate_','SM_PlateCol','SM_Exit'))}
def mat(n): return MT.setdefault(n,bpy.data.materials.get(n) or bpy.data.materials.new(n))
def save(n,V,F,M,mats,boxes=(),uv=36.,sharp=38):
    me=bpy.data.meshes.new(n); me.from_pydata(np.asarray(V,float).tolist(),[],[tuple(int(i) for i in f) for f in F]); [me.materials.append(mat(k)) for k in mats]; me.polygons.foreach_set('material_index',np.asarray(M,np.int32)); bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5); bm.to_mesh(me); bm.free()
    L=me.uv_layers.new(name='UVMap'); me.update(); co=np.empty(len(me.vertices)*3); me.vertices.foreach_get('co',co); co=co.reshape(-1,3); vi=np.empty(len(me.loops),np.int32); me.loops.foreach_get('vertex_index',vi); tot=np.empty(len(me.polygons),np.int32); me.polygons.foreach_get('loop_total',tot); nr=np.empty(len(me.polygons)*3); me.polygons.foreach_get('normal',nr); ax=np.abs(nr.reshape(-1,3)).argmax(1).repeat(tot); mi=np.empty(len(me.polygons),np.int32); me.polygons.foreach_get('material_index',mi); st=np.array([4. if 'Steel' in k else uv for k in mats])[mi].repeat(tot); p=co[vi]; U=np.c_[np.where(ax==0,p[:,1],p[:,0])/st,np.where(ax==2,p[:,1],p[:,2])/st]; L.data.foreach_set('uv',U.ravel())
    me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(sharp)); o=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(o)
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False)
    info[n]=dict(min=co.min(0).tolist(),max=co.max(0).tolist(),mats=list(mats),polys=len(me.polygons),boxes=[[list(a),list(b)] for a,b in boxes]); print(n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',co.min(0).round(1),co.max(0).round(1),flush=True); bpy.data.objects.remove(o); bpy.data.meshes.remove(me)
class Mesh:
    def __init__(s): s.V=[];s.F=[];s.M=[];s.n=0
    def add(s,V,F,m): s.V.append(np.asarray(V,float)); s.F+=[tuple(int(i)+s.n for i in f) for f in F]; s.M+=[m]*len(F); s.n+=len(V)
    def box(s,c,h,m,e=.02,R=None):
        V=[];F=[];CR=[(x,y,z) for x in(-1,1) for y in(-1,1) for z in(-1,1)]; e=min(e,min(h)*.4)
        for q in CR:
            for a in range(3): V.append([q[k]*(h[k]-(0 if k==a else e)) for k in range(3)])
        ix=lambda a,sg,p,q:CR.index(tuple(sg if k==a else p if k==(a+1)%3 else q for k in range(3)))*3
        for a in range(3):
            for sg in(-1,1): f=[ix(a,sg,-1,-1)+a,ix(a,sg,1,-1)+a,ix(a,sg,1,1)+a,ix(a,sg,-1,1)+a]; F.append(f if sg>0 else f[::-1])
            b,c_=(a+1)%3,(a+2)%3
            for p in(-1,1):
                for q in(-1,1): u,w=ix(a,-1,p,q),ix(a,1,p,q); f=[u+b,w+b,w+c_,u+c_]; F.append(f if p*q>0 else f[::-1])
        for i,q in enumerate(CR): F.append((3*i,3*i+1,3*i+2) if q[0]*q[1]*q[2]>0 else (3*i,3*i+2,3*i+1))
        V=np.array(V); V=V@np.array(R).T if R is not None else V; s.add(V+np.array(c),F,m)
def outline(P,st=.25):
    o=[]                                                                       # corners worn round, then points every st metres
    P=[np.array(p,float) for p in P]; n=len(P)
    for i in range(n):
        a,b,c=P[i-1],P[i],P[(i+1)%n]; u=(a-b)/np.linalg.norm(a-b); v=(c-b)/np.linalg.norm(c-b); o+=[b+u*.10,b+(u+v)*.035,b+v*.10]
    r=[]
    for a,b in zip(o,o[1:]+o[:1]): k=max(1,int(round(np.linalg.norm(b-a)/st))); r+=[a+(b-a)*t/k for t in range(k)]
    return np.array(r)
def fbm(p): return noise.fractal(Vector(p),1.,2.,4)
def wallskin(ms,ring,z0,z1,m,inner=None,seed=0,lid=False,floor=False,grooves=True):
    """a concrete skin round an outline, cast in six-metre lifts, chipped and uneven"""
    n=len(ring); Z=[z0]+[z for z in np.arange(math.ceil(z0/.25)*.25,z1,.25) if z>z0+.05 and z<z1-.05]+[z1]
    if grooves: Z=sorted(set(Z)|{float(g+d) for g in range(6,int(z1),6) if z0+.3<g<z1-.3 for d in(-.06,-.04,.04,.06)})
    d=np.roll(ring,-1,0)-np.roll(ring,1,0); d/=np.linalg.norm(d,axis=1)[:,None]; nr=np.c_[d[:,1],-d[:,0]]; V=[]
    for z in Z:
        gr=.07 if grooves and any(abs(z-g)<.045 for g in range(6,int(z1),6)) else 0
        for i in range(n):
            x,y=ring[i]; k=inner(x,y) if inner else 1.; w=(.05*max(0,fbm((x*.45+seed,y*.45,z*.45)))+.05*max(0,fbm((x*1.9,y*1.9+seed,z*1.9))-.35)+gr)*k; V.append((x-nr[i,0]*w,y-nr[i,1]*w,z))
    F=[(r*n+i,r*n+(i+1)%n,(r+1)*n+(i+1)%n,(r+1)*n+i) for r in range(len(Z)-1) for i in range(n)]; ms.add(V,F,m); V=np.array(V)
    for on,row,up in((lid,len(Z)-1,1),(floor,0,0)):
        if on is False: continue
        P=V[row*n:(row+1)*n,:2]; t=earcut.triangulate_float64(P,np.array([n])).reshape(-1,3); ms.add(np.c_[P,np.full(n,Z[row])],[tuple(q) if up else tuple(q[::-1]) for q in t],on)
ccw=lambda P:P if sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(P,P[1:]+P[:1]))>0 else P[::-1]
# ---- housings: pillar and wall hollowed out, open towards the thing that slides in (which comes from -X)
def housing(n,k,L,w,sl,ce,zt,H1,ab):
    ms=Mesh(); full=[(-4.25,-4.25),(4.25,-4.25),(4.25,-w),(L,-w),(L,w),(4.25,w),(4.25,4.25),(-4.25,4.25)] if L>4.3 else [(-4.25,-4.25),(4.25,-4.25),(4.25,4.25),(-4.25,4.25)]
    i0=-4.25; U=full+[(i0,sl),(ce,sl),(ce,-sl),(i0,-sl)]; ins=lambda x,y:.12 if (abs(y)<=sl+.02 and x<ce+.02) else 1.
    wallskin(ms,outline(ccw(U)),-.4,zt,0,ins,k*3+(7 if L>4.3 else 0)); wallskin(ms,outline(ccw(full)),zt,H1,0,None,k*3+(7 if L>4.3 else 0),lid=1,floor=0)
    for sg in(-1,1):                                                           # steel lips and guide strips, so the slot reads as made for it
        ms.box((i0-.05,sg*(sl+.16),zt/2),(.10,.16,zt/2),2); ms.box(((i0+ce)/2,sg*(sl+.005),1.2),((ce-i0)/2-.1,.035,.16),2); ms.box(((i0+ce)/2,sg*(sl+.005),zt*.55),((ce-i0)/2-.1,.035,.16),2)
        for z in np.arange(.8,zt,1.1): ms.box((i0-.16,sg*(sl+.16),z),(.03,.05,.05),2)
    ms.box((i0-.05,0,zt+.16),(.10,sl+.32,.16),2); ms.box((ce-.08,0,1.1),(.10,sl*.7,.5),2); ms.box((ce-.08,0,zt*.5),(.10,sl*.7,.5),2)
    save(n,np.concatenate(ms.V),ms.F,ms.M,['M_Concrete'+ab,'M_Floor','M_Steel'],[[(-4.25,sl,-.4),(4.25,4.25,H1)],[(-4.25,-4.25,-.4),(4.25,-sl,H1)],[(ce,-w,-.4),(L,w,H1)],[(-4.25,-4.25,zt),(L,4.25,H1)]]+([[(4.2,sl,-.4),(L,w,H1)],[(4.2,-w,-.4),(L,-sl,H1)]] if L>4.3 else []))
for k,H in enumerate(HT): housing('SM_SlidePocket_%d'%k,k,7.,4.1,3.25,6.75,H+.1,H+1.,'AB'[k%2])
for k in(0,2): housing('SM_DoorPocket_%d'%k,k,4.25,4.25,2.2,1.4,29.35,HT[k]+1.,'BA'[k//2])
# ---- hinge posts and the straps that hold a wall to them
for k,H in enumerate(HT):
    ms=Mesh(); a=np.linspace(0,TAU,108,endpoint=False); wallskin(ms,np.c_[np.cos(a),np.sin(a)]*4.25,-.4,H+1.,0,None,20+k,lid=1); N=5
    for j in range(N):
        z=2.2+(H-5)*j/(N-1); R0=4.22; n=72; b=np.linspace(0,TAU,n,endpoint=False)
        for dz in(-1.25,1.25): Q=[(R0,z+dz-.2),(4.36,z+dz-.16),(4.36,z+dz+.16),(R0,z+dz+.2)]; V=[(r*math.cos(t),r*math.sin(t),zz) for r,zz in Q for t in b]; ms.add(V,[(q*n+i,q*n+(i+1)%n,(q+1)*n+(i+1)%n,(q+1)*n+i) for q in range(3) for i in range(n)],2)
    save('SM_HingePost_%d'%k,np.concatenate(ms.V),ms.F,ms.M,['M_Concrete'+'AB'[k%2],'M_Floor','M_Steel'],[[(-4.25,-1.75,-.4),(4.25,1.75,H+1)],[(-1.75,-4.25,-.4),(1.75,4.25,H+1)],[(-3.05,-3.05,-.4),(3.05,3.05,H+1)]])
    ms=Mesh(); n=24; t=np.linspace(-math.pi/4,math.pi/4,n)
    for j in range(N):
        z=2.2+(H-5)*j/(N-1)-.48
        V=[(r*math.cos(q),r*math.sin(q),z+d) for r,d in((4.30,-.85),(4.30,.85),(4.55,.85),(4.55,-.85)) for q in t]; ms.add(V,[(c*n+i,((c+1)%4)*n+i,((c+1)%4)*n+i+1,c*n+i+1) for c in range(4) for i in range(n-1)]+[(0,3*n,2*n,n),(n-1,2*n-1,3*n-1,4*n-1)],0)
        for sg in(-1,1):
            ms.box((5.0,sg*3.22,z),(1.95,.13,.62),0,.04)
            for x in(4.0,4.8,5.6,6.4):
                for d in(-.35,.35): ms.box((x,sg*3.38,z+d),(.09,.05,.09),0,.03)
    save('SM_SwingHinge_%d'%k,np.concatenate(ms.V),ms.F,ms.M,['M_Steel'])
# ---- the shaft a wall sinks into, 10 m long here and stretched to fit: sleeve below the floor, steel curb round the edge
ms=Mesh(); Lh,wh=5.,3.28
for x0,y0,x1,y1 in((-Lh,-wh,Lh,-wh),(Lh,-wh,Lh,wh),(Lh,wh,-Lh,wh),(-Lh,wh,-Lh,-wh)):
    n=40; P=[(x0+(x1-x0)*i/n,y0+(y1-y0)*i/n) for i in range(n+1)]; Z=np.linspace(.03,-4.,17); V=[(x+(0 if y0==y1 else -math.copysign(1,x0)*0),y,z) for z in Z for x,y in P]; ms.add(V,[(r*(n+1)+i,r*(n+1)+i+1,(r+1)*(n+1)+i+1,(r+1)*(n+1)+i) for r in range(16) for i in range(n)],0)
for sg in(-1,1):
    ms.box((0,sg*(wh+.14),.035),(Lh,.14,.03),1,.012); ms.box((0,sg*(wh+.01),-.35),(Lh,.03,.33),1,.01)
    for x in np.arange(-4.6,4.7,.46): ms.box((x,sg*(wh+.14),.07),(.035,.035,.012),1,.01)
save('SM_SinkPit',np.concatenate(ms.V),ms.F,ms.M,['M_ConcreteB','M_Steel'])
# ---- rails under a sliding wall, out of the gap and into its housing
ms=Mesh()
for sg in(-1,1):
    ms.box((0,sg*2.1,.085),(10.,.09,.055),0,.02); ms.box((0,sg*2.1,.04),(10.,.24,.014),0,.008)
    for x in np.arange(-9.6,9.7,.8): ms.box((x,sg*2.1+.17,.065),(.04,.04,.02),0,.012); ms.box((x,sg*2.1-.17,.065),(.04,.04,.02),0,.012)
for x in np.arange(-9.5,9.6,1.9): ms.box((x,0,.037),(.16,2.1,.012),0,.008)
save('SM_SlideTrack',np.concatenate(ms.V),ms.F,ms.M,['M_Steel'])
# ---- broken, heaved slabs
for v in range(3):
    R=random.Random(50+v); ms=Mesh(); from scipy.spatial import Voronoi
    pts=np.array([(R.gauss(0,1.25),R.gauss(0,1.0)) for _ in range(26)]); vo=Voronoi(np.r_[pts,[(40,40),(-40,40),(40,-40),(-40,-40)]]); rim=Point(0,0).buffer(1).simplify(.01); rim=Polygon([(math.cos(t)*(1.9+.35*R.random()),math.sin(t)*(1.5+.3*R.random())) for t in np.linspace(0,TAU,26)[:-1]])
    for i in range(26):
        rg=vo.regions[vo.point_region[i]]
        if -1 in rg or not rg: continue
        g=Polygon(vo.vertices[rg]).intersection(rim).buffer(-.025)
        if g.is_empty or g.geom_type!='Polygon' or g.area<.02: continue
        c=np.array(g.centroid.coords[0]); far=min(1,np.hypot(*c)/1.8); up=R.uniform(.01,.07)*(1-far*.6); tx,ty=R.uniform(-.07,.07),R.uniform(-.07,.07)
        P=outline([tuple(p) for p in ccw(list(g.exterior.coords)[:-1])],.07) if min(np.hypot(*(np.subtract(a,b))) for a,b in zip(list(g.exterior.coords)[:-1],list(g.exterior.coords)[1:]))>.22 else np.array(ccw(list(g.exterior.coords)[:-1])); n=len(P); top=lambda p:up+(p[0]-c[0])*tx+(p[1]-c[1])*ty
        rows=[]; 
        for s_,dz in((1.,-.10),(1.,-.02),(.97,.0)): rows+=[(*(c+(p-c)*s_),top(p)+dz+(.006*fbm((p[0]*5,p[1]*5,v)) if dz>-.05 else 0)) for p in P]
        for s_ in(.8,.55,.3): rows+=[(*(c+(p-c)*s_),top(c+(p-c)*s_)+.008*fbm((p[0]*4*s_,p[1]*4*s_,v))) for p in P]
        rows.append((*c,top(c))); ms.add(rows,[(r*n+i_,r*n+(i_+1)%n,(r+1)*n+(i_+1)%n,(r+1)*n+i_) for r in range(5) for i_ in range(n)]+[(5*n+i_,5*n+(i_+1)%n,6*n) for i_ in range(n)],0)
    save('SM_Broken_%d'%v,np.concatenate(ms.V),ms.F,ms.M,['M_Floor'])
# ---- the sunken bed the Plates run in, a tenth of a right angle... ten degrees at a time, with the rails they ride on
r0,r1=plan['track']; ms=Mesh(); n=40; A=np.linspace(0,math.radians(10),n+1); pol=lambda r,a,z:(r*math.cos(a),r*math.sin(a),z); RR=np.linspace(r0,r1,62)
ms.add([pol(r,a,-.50) for r in RR for a in A],[(i*(n+1)+j,(i+1)*(n+1)+j,(i+1)*(n+1)+j+1,i*(n+1)+j+1) for i in range(61) for j in range(n)],0)
for r,fl in((r0,0),(r1,1)): ms.add([pol(r,a,z) for z in(-.50,-.3,-.1,.03) for a in A],[((i*(n+1)+j,i*(n+1)+j+1,(i+1)*(n+1)+j+1,(i+1)*(n+1)+j) if fl else (i*(n+1)+j,(i+1)*(n+1)+j,(i+1)*(n+1)+j+1,i*(n+1)+j+1))[::-1] for i in range(3) for j in range(n)],0)
for w in range(8):
    for f in(4.,11.5,19.):
        r=611.4+22.95*w+f; Q=[(r-.12,-.5),(r-.08,-.16),(r+.08,-.16),(r+.12,-.5)]; ms.add([pol(q,a,z) for q,z in Q for a in A],[((i+1)*(n+1)+j,(i+1)*(n+1)+j+1,i*(n+1)+j+1,i*(n+1)+j)[::-1] for i in range(3) for j in range(n)],1)
save('SM_PlateTrack',np.concatenate(ms.V),ms.F,ms.M,['M_Floor','M_Steel'])
# ---- the floor, in squares of 270 m, with the shafts and the Plates' bed cut out of it. What it is made of is in M_Floor
from shapely.ops import unary_union
holes=[translate(rotate(Box(-h,-w,h,w),t,origin=(0,0)),x,y) for x,y,t,h,w in plan['holes']]; ring=Point(0,0).buffer(r1,quad_segs=9*40).difference(Point(0,0).buffer(r0,quad_segs=9*40)); disc=Point(0,0).buffer(plan['rim'],quad_segs=180); from shapely.strtree import STRtree; HT_=STRtree(holes); S_=270.; area=0; G=15.
for ci in range(-3,4):
    for cj in range(-3,4):
        V=[];F=[]; x0,y0=ci*S_-S_/2,cj*S_-S_/2
        for gi in range(int(S_/G)):
            for gj in range(int(S_/G)):
                b=Box(x0+gi*G,y0+gj*G,x0+(gi+1)*G,y0+(gj+1)*G)
                if not b.intersects(disc): continue
                hs=[holes[h] for h in HT_.query(b)]; g=b
                if hs: g=g.difference(unary_union(hs))
                if b.intersects(ring): g=g.difference(ring)
                for p in(g.geoms if hasattr(g,'geoms') else [g]):
                    if p.is_empty or p.geom_type!='Polygon' or p.area<1e-4: continue
                    rs=[np.array(r.coords)[:-1] for r in [p.exterior,*p.interiors]]; P=np.concatenate(rs); t=earcut.triangulate_float64(P,np.cumsum([len(r) for r in rs]).astype(np.uint32)).reshape(-1,3); b0=len(V); V+=[(x-ci*S_,y-cj*S_,0.) for x,y in P]; area+=p.area
                    for q in t: a_,b_,c_=P[q[0]],P[q[1]],P[q[2]]; F.append(tuple(int(i)+b0 for i in (q if (b_[0]-a_[0])*(c_[1]-a_[1])-(b_[1]-a_[1])*(c_[0]-a_[0])>0 else q[::-1])))
        if F: save('SM_Floor_%d%d'%(ci+3,cj+3),V,F,[0]*len(F),['M_Floor'],uv=4.)
print('floor area %.0f, holes cut %d'%(area,len(holes))); json.dump(info,open(OUT+'/meshes_round.json','w'),indent=1)
