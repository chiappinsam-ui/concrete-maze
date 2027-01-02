"""TRIALS: the Plates. Steel frames the shape of a slice of ring, filled with old concrete, with steel walls standing on them, four kinds for each of the eight rows.
python 25_plates_meshes.py <export/ue/giant folder>   (needs bpy). The pattern of walls is the one 24_round_layout.py plans with.
Each comes twice: SM_Plate for the eye, and a plain SM_PlateCol to stand on and bump into."""
import numpy as np
import bpy,bmesh,json,math,random,re,sys,os
from mathutils import Matrix,Vector,noise
OUT=sys.argv[1]; here=os.path.dirname(os.path.abspath(__file__)); src=open(here+'/24_round_layout.py').read()
ns=dict(math=math,random=random); exec(re.search(r"^PR=.*$",src,re.M).group(0),ns); exec(src[src.index('def pat(j,v)'):src.index('PATS=')],ns); PR,PN,PV,PL,CP,pat=[ns[k] for k in('PR','PN','PV','PL','CP','pat')]
bpy.ops.wm.read_factory_settings(use_empty=True); MS,MF,MM=[bpy.data.materials.new(k) for k in('M_SteelOld','M_FloorMove','M_MossTuft')]; info={}; TAU=2*math.pi
HI=True
POOL={}; CR=[(x,y,z) for x in(-1,1) for y in(-1,1) for z in(-1,1)]; BF=[]      # boxes with worn edges, made all at once
for a_ in range(3):
    b_,c_=(a_+1)%3,(a_+2)%3
    for s_ in(-1,1):
        f=lambda p,q:CR.index(tuple(s_ if k==a_ else p if k==b_ else q for k in range(3)))*3+a_; BF.append((f(-1,-1),f(1,-1),f(1,1),f(-1,1)))
    for p_ in(-1,1):
        for q_ in(-1,1): u_,w_=[CR.index(tuple(e if k==a_ else p_ if k==b_ else q_ for k in range(3)))*3 for e in(-1,1)]; BF.append((u_+b_,u_+c_,w_+c_,w_+b_))
BF+=[(3*i,3*i+1,3*i+2) for i in range(8)]
def box(bm,M,c,s,bev=.02):
    e=max(.001,min(bev,min(s)*.2)); h=np.array(s)/2; V=np.array([[q[k]*(h[k]-(0 if k==a else e)) for k in range(3)] for q in CR for a in range(3)])+np.array(c); m=np.array([list(r) for r in M]); POOL.setdefault(id(bm),[]).append(V@m[:3,:3].T+m[:3,3])
def flush(bm):
    L=POOL.pop(id(bm),[])
    if L: me=bpy.data.meshes.new('t'); me.from_pydata(np.concatenate(L).tolist(),[],[tuple(x+24*i for x in f) for i in range(len(L)) for f in BF]); bm.from_mesh(me); bpy.data.meshes.remove(me)
def tile(bm,P,r0,r1,a0,a1,z0,z1,bev):
    n=8 if HI else 2                                                          # a slab bounded by two arcs and two straight sides
    pts=[(r0,a0+(a1-a0)*k/n) for k in range(n+1)]+[(r1,a1-(a1-a0)*k/n) for k in range(n+1)]
    L=[bm.verts.new((*P(*p),z0)) for p in pts]; c=(r0+r1)/2,(a0+a1)/2; T=[]; U=[]
    sh=lambda r,a:(r+(bev if r<c[0] else -bev),a+(bev/r)*(1 if a<c[1]-1e-9 else -1 if a>c[1]+1e-9 else 0))
    T=[bm.verts.new((*P(*p),z1-bev)) for p in pts]; U=[bm.verts.new((*P(*sh(*p)),z1)) for p in pts]; m=len(pts)
    for A,B in((L,T),(T,U)):
        for i in range(m): bm.faces.new((A[i],A[(i+1)%m],B[(i+1)%m],B[i]))
    bm.faces.new(U)
def slab(bm,P,r0,r1,a0,a1,z0,z1,bev):
    """a concrete panel: worn hollow, edges broken away here and there"""
    n=14; g=np.linspace(0,1,n+1); V=[]; sd=r0*7.3+a0*91
    for u in g:
        for v in g:
            x,y=P(r0+(r1-r0)*u,a0+(a1-a0)*v); e=min(u,1-u,v,1-v); V.append((x,y,z1-.012*max(0,noise.fractal(Vector((x*.6+sd,y*.6,0)),1.,2.,4))-(.035*max(0,noise.noise(Vector((x*1.3,y*1.3,sd)))) if e<.08 else 0)-(.012 if e<1e-9 else 0)))
    m=n+1; B=[i for i in range(m)]+[i*m+n for i in range(1,m)]+[n*m+n-i for i in range(1,m)]+[(n-i)*m for i in range(1,n)]; k=len(V); V+=[(V[i][0],V[i][1],z0) for i in B]; q=len(B)
    me=bpy.data.meshes.new('s'); me.from_pydata(V,[],[(i*m+j,(i+1)*m+j,(i+1)*m+j+1,i*m+j+1) for i in range(n) for j in range(n)]+[(B[i],B[(i+1)%q],k+(i+1)%q,k+i) for i in range(q)]); bm.from_mesh(me); bpy.data.meshes.remove(me)
def cushion():
    a=np.arange(10)*TAU/10; c=np.c_[np.cos(a),np.sin(a),0*a]; w=1+.14*np.sin(a*3+1)[:,None]; V=np.r_[c*w,c*w*.86+[0,0,.5],c*.52+[0,0,.86],[[0,0,1.]]]; i=np.arange(10); k=(i+1)%10
    return V,[tuple(int(x) for x in q) for r in(0,10) for q in np.c_[i+r,k+r,k+r+10,i+r+10]]+[(int(x)+20,int(y)+20,30) for x,y in zip(i,k)]
def dome(rad,h):
    a=np.arange(6)*TAU/6; c=np.c_[np.cos(a),np.sin(a),0*a]; V=np.r_[c*[rad,rad,0],c*[rad*.7,rad*.7,0]+[0,0,h*.75],[[0,0,h]]]; i=np.arange(6); k=(i+1)%6
    F=[tuple(int(x) for x in q) for r in(0,) for q in np.c_[i+r,k+r,k+r+6,i+r+6]]+[(int(x)+6,int(y)+6,12) for x,y in zip(i,k)]; return V,F
def lug():
    return np.array([(-.26,0,0),(0,-.065,0),(.26,0,0),(0,.065,0),(-.17,0,.022),(.17,0,.022)]),[(0,1,4),(1,5,4),(1,2,5),(2,3,5),(3,4,5),(3,0,4)]
def strew(bm,shape,Ms):
    """many copies of one small shape, all at once"""
    if not Ms: return
    V,F=shape; m=np.array([[list(r) for r in q] for q in Ms]); W=np.einsum('nij,kj->nki',m[:,:3,:3],V)+m[:,None,:3,3]; n=len(V); me=bpy.data.meshes.new('t'); me.from_pydata(W.reshape(-1,3).tolist(),[],[tuple(x+i*n for x in f) for i in range(len(Ms)) for f in F]); bm.from_mesh(me); bpy.data.meshes.remove(me)
for j,HI in [(j,h) for j in range(PL) for h in(False,True)]:
    r0,r1=PR[j],PR[j+1]; rm=(r0+r1)/2; da=TAU/PN[j]; A=-CP/2*da; WD=CP*da; TC=3*CP
    P=lambda r,a:(r*math.sin(a),rm-r*math.cos(a))                            # X runs round the maze, Y towards the middle
    for v in range(PV):
        R=random.Random(j*10+v); o,c=pat(j,v); bm=bmesh.new(); H0=(16,18,20,19,21,22,20,18)[j]
        g=.05; tile(bm,P,r0+g,r1-g,A+g/r0,-A-g/r0,-.12,.015,.01)              # the frame, then the concrete cast into it
        cb=bmesh.new(); gb=bmesh.new()
        for q in range(TC):
            for w in range(6):
                e=.03; ra,rb=r0+.35+(r1-r0-.7)*w/6,r0+.35+(r1-r0-.7)*(w+1)/6; aa,ab=A+.35/rm+(WD-.7/rm)*q/TC,A+.35/rm+(WD-.7/rm)*(q+1)/TC; (slab if HI else tile)(cb,P,ra+e,rb-e,aa+e/rm,ab-e/rm,.03,.07,.012)
        riv=[]
        if HI:                                                                # bolts round every panel
            for q in range(TC):
                for w in range(6):
                    for u_ in(.012,.988):
                        for v_ in(.06,.35,.65,.94): x,y=P(r0+.35+(r1-r0-.7)*(w+u_)/6,A+.35/rm+(WD-.7/rm)*(q+v_)/TC); riv.append(Matrix.Translation((x,y,.05)))
        def panel(M,L,h,trim=0):
            """one length of steel wall, L long, on a frame that runs along x"""
            L=L-trim; box(bm,M,(0,0,h/2),(L,.16,h-.2),0); box(bm,M,(0,0,.45),(L,.44,.9)); box(bm,M,(0,0,h-.15),(L,.42,.3)); n=max(2,round(h/4.2))
            for k in range(1,n): box(bm,M,(0,0,h*k/n),(L,.34,.24))
            for x in(-L/2+.15,0,L/2-.15): box(bm,M,(x,0,(h-.1)/2),(.30 if x else .18,.50 if x else .36,h-.1))
            for s in(-1,1):
                for k in range(n):
                    for x in(-L/4,L/4):
                        if R.random()<.8:
                            box(bm,M,(x,s*.10,h*(k+.5)/n),(L/2-.62,.05,h/n-.75),.015)
                            if HI:                                            # pressed ribs and a brace across each sheet
                                for g in range(3): box(bm,M,(x+(g-1)*(L/2-.9)/3,s*.125,h*(k+.5)/n),(.09,.05,h/n-1.05),.02)
                                l_=math.hypot(L/2-.7,h/n-.8); t_=math.atan2(h/n-.8,L/2-.7)*(1 if (k+(x>0))%2 else -1); box(bm,M@Matrix.Translation((x,s*.15,h*(k+.5)/n))@Matrix.Rotation(-t_,4,'Y'),(0,0,0),(l_,.05,.14),.015)
            if HI:
                for s in(-1,1):
                    T_=M@Matrix.Rotation(math.pi/2*(-1 if s>0 else 1),4,'X')       # z now points out of this side
                    for x,y_ in((-L/2+.15,.25),(0,.18),(L/2-.15,.25)):
                        for z in np.arange(1.2,h-.4,.8): riv.append(T_@Matrix.Translation((x,-s*float(z),y_)))
                    for z,y_ in[(.25,.22),(.72,.22),(h-.15,.21)]+[(h*k/n,.17) for k in range(1,n)]:
                        for x in np.arange(-L/2+.4,L/2-.3,.8): riv.append(T_@Matrix.Translation((float(x),-s*z,y_)))
        def at(r,a,along): x,y=P(r,a); t=a if along else a-math.pi/2; return Matrix.Translation((x,y,.06))@Matrix.Rotation(t,4,'Z')
        for q in range(CP):
            if o[q]:
                h=H0+R.uniform(-1.5,1.5)
                for s in range(3): panel(at(r1-.6,A+(q+(s+.5)/3)*da,True),r1*da/3,h+(R.uniform(-5,-1) if R.random()<.15 else 0),.14 if (q,s) in((0,0),(CP-1,2)) else 0)
            if c[q]:
                h=H0+R.uniform(-1.5,1.5); L=(r1-r0-.7)/3
                for s in range(3): panel(at(r0+.35+L*(s+.5),A+q*da+(.6/r0 if q==0 else 0),False),L,h)
        flush(bm)
        if HI:
            strew(bm,dome(.055,.03),riv); tuft=[]                              # cushions of moss in the corners and along the joints
            for q in range(CP):
                for _ in range(75):
                    if R.random()<.5 and o[q]: r=r1-.6-abs(R.gauss(0,.35))-.3; f=A+(q+R.random())*da
                    elif R.random()<.5 and c[q]: r=R.uniform(r0+.5,r1-.8); f=A+q*da+(.6/r0 if q==0 else 0)+(.35+abs(R.gauss(0,.35)))*R.choice((-1,1) if q else (1,))/r
                    elif R.random()<.5: r=r0+.35+(r1-r0-.7)*R.randrange(7)/6+R.gauss(0,.08); f=A+(q+R.random())*da
                    else: r=R.uniform(r0+.4,r1-.4); f=A+.35/rm+(WD-.7/rm)*(3*q+R.randrange(3))/TC+R.gauss(0,.08)/r
                    if not(r0+.35<r<r1-.35 and A+.35/r<f<-A-.35/r): continue
                    x,y=P(r,f); z_=R.uniform(.5,1.); h_=R.uniform(1.,2.4)
                    for _k in range(R.randint(4,8)):
                        w_=R.uniform(.035,.10)*h_; xx,yy=x+R.gauss(0,.13)*h_,y+R.gauss(0,.13)*h_; rp=math.hypot(xx,rm-yy); fp=abs(math.atan2(xx,rm-yy))
                        if r0+.1+w_<rp<r1-.1-w_ and fp<-A-(.1+w_)/rp: tuft.append(Matrix.Translation((xx,yy,.05))@Matrix.Rotation(R.uniform(0,6),4,'Z')@Matrix.Diagonal((w_,w_*R.uniform(.6,1),w_*.7*z_,1)))
            strew(gb,cushion(),tuft)
        nA=len(bm.faces)
        for b_ in(cb,gb):
            t_=bpy.data.meshes.new('t'); b_.to_mesh(t_); b_.free(); bm.from_mesh(t_); bpy.data.meshes.remove(t_)
            if b_ is cb: nB=len(bm.faces)
        bm.faces.ensure_lookup_table()
        for f in bm.faces[nA:nB]: f.material_index=1
        for f in bm.faces[nB:]: f.material_index=2
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces); uv=bm.loops.layers.uv.new('UVMap')
        for f in bm.faces:
            n=f.normal; up=abs(n.z)>.7; t=Vector((-n.y,n.x,0)); t=t.normalized() if t.length>.01 else Vector((1,0,0))
            for l in f.loops: p=l.vert.co; l[uv].uv=(p.x/4,p.y/4) if up else (p.dot(t)/4,p.z/4)
        n='SM_Plate%s_%d%d'%('' if HI else 'Col',j,v); me=bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); [me.materials.append(x) for x in(MS,MF,MM)]; me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(50)); ob=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(ob)
        for q in bpy.context.selected_objects: q.select_set(False)
        ob.select_set(True); bpy.context.view_layer.objects.active=ob; bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False)
        V=[x.co for x in me.vertices]; info[n]=dict(min=[min(p[k] for p in V) for k in range(3)],max=[max(p[k] for p in V) for k in range(3)],mats=['M_SteelOld','M_FloorMove','M_MossTuft'][:3 if HI else 2],polys=len(me.polygons),boxes=[]); print(n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',[round(x,1) for x in info[n]['min']+info[n]['max']])
# ---- the way out: a concrete tunnel behind the last gate with daylight at the end, and a sign over the gate that can be seen from across the Plates.
# Built about the middle of the gate; X points back into the maze
from mathutils import noise
HI=True; MATS={k:bpy.data.materials.new(k) for k in('M_SpanB','M_ExitLight','M_ExitSign','M_Floor')}; MATS['M_SteelOld']=MS
def finish(n,parts,boxes):
    bm=bmesh.new(); order=[]; uvl=bm.loops.layers.uv.new('UVMap')
    for k,b in parts.items():
        flush(b); bmesh.ops.recalc_face_normals(b,faces=b.faces); me=bpy.data.meshes.new('q'); b.to_mesh(me); b.free(); c=len(bm.faces); bm.from_mesh(me); bm.faces.ensure_lookup_table()
        for f in bm.faces[c:]: f.material_index=len(order)
        order.append(k)
    sc={'M_SpanB':24.}
    for f in bm.faces:
        q=sc.get(order[f.material_index],4.); i=max(range(3),key=lambda i:abs(f.normal[i])); a_,b_=[(1,2),(0,2),(0,1)][i]
        for l in f.loops: l[uvl].uv=(l.vert.co[a_]/q,l.vert.co[b_]/q)
    me=bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); [me.materials.append(MATS[k]) for k in order]; me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(32)); ob=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(ob)
    for q in bpy.context.selected_objects: q.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active=ob; bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False)
    V=[x.co for x in me.vertices]; info[n]=dict(min=[min(p[k] for p in V) for k in range(3)],max=[max(p[k] for p in V) for k in range(3)],mats=order,polys=len(me.polygons),boxes=boxes); print(n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',order)
def stone(bm,lo,hi,seed):
    """one cast block: worn edges, uneven faces"""
    t=bmesh.new(); vs=bmesh.ops.create_cube(t,size=1)['verts']; sz=[b-a for a,b in zip(lo,hi)]
    for v in vs: v.co=Vector([(v.co[k]+.5)*sz[k]+lo[k] for k in range(3)])
    bmesh.ops.bevel(t,geom=list(t.edges),offset=.06,segments=2,affect='EDGES')
    for k in range(3):
        for c in np.arange(lo[k]+.3,hi[k]-.2,.3): bmesh.ops.bisect_plane(t,geom=list(t.verts)+list(t.edges)+list(t.faces),plane_co=[float(c) if q==k else 0 for q in range(3)],plane_no=[1. if q==k else 0. for q in range(3)])
    t.normal_update()
    for v in t.verts:
        p=v.co+Vector((seed*3.1,seed*1.7,0)); v.co+=v.normal*(-.035*abs(noise.fractal(p*.9,1.,2.,4))-.02*max(0,noise.noise(p*4)))
    me=bpy.data.meshes.new('s'); t.to_mesh(me); t.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
W2,H2,X0,X1=5.5,11.,-5.4,-34.; I=Matrix(); con,ste,lit,flo=bmesh.new(),bmesh.new(),bmesh.new(),bmesh.new(); k=0
for z in range(10):                                                           # the front, closing the tall doorway above and beside the tunnel
    for q in range(6):
        y0,y1=-9.6+3.2*q,-9.6+3.2*(q+1); z0,z1=3.05*z,3.05*(z+1)
        if z<4 and abs((y0+y1)/2)<5: continue
        k+=1; stone(con,(X0,y0,z0),(-4.0,y1,z1),k)
for s in(-1,1):
    for z in range(4): k+=1; stone(con,(X0,min(s*W2,s*6.6),2.75*z),(-4.0,max(s*W2,s*6.6),2.75*(z+1)),k)
k+=1; stone(con,(X0,-6.6,H2),(-4.0,6.6,12.25),k)
for c in range(9):
    a,b=X0-3.2*(c+1),X0-3.2*c
    for s in(-1,1):
        for z in range(4): k+=1; stone(con,(a,min(s*W2,s*(W2+1.5)),2.75*z),(b,max(s*W2,s*(W2+1.5)),2.75*(z+1)),k)
    for q in range(4): k+=1; stone(con,(a,-7+3.5*q,H2),(b,-3.5+3.5*q,H2+1.4),k)
    [stone(flo,(a+.02,-W2+.05+2.72*q,-.2),(b-.02,-W2+.05+2.72*(q+1)-.03,.085),90+c*4+q) for q in range(4)]                             # concrete floor, steel ribs, pipes and lamps
    for s in(-1,1): box(ste,I,(b,s*(W2-.17),H2/2),(.5,.34,H2)); box(ste,I,(b,s*(W2-.38),H2/2),(.16,.12,H2-.2))
    box(ste,I,(b,0,H2-.17),(.5,2*W2,.34))
    for s in(-1,1): box(ste,I,((a+b)/2,s*3.2,H2-.16),(2.3,.5,.22)); box(lit,I,((a+b)/2,s*3.2,H2-.29),(2.1,.28,.06),.01)
for s in(-1,1):
    for z,r in((8.6,.16),(9.1,.10),(1.0,.07)):
        v=bmesh.ops.create_cone(ste,cap_ends=True,segments=20,radius1=r,radius2=r,depth=28.4,matrix=Matrix.Translation(((X0+X1)/2,s*(W2-.55),z))@Matrix.Rotation(math.pi/2,4,'Y'))
strew(ste,dome(.06,.035),[Matrix.Translation((X0-3.2*c+o,s*(W2-.34),float(z)))@Matrix.Rotation(math.pi/2*s,4,'X') for c in range(9) for s in(-1,1) for o in(-.18,.18) for z in np.arange(.3,10.6,.45)])
box(lit,I,(X1,0,H2/2),(.1,2*W2,H2),0)                                          # daylight
finish('SM_ExitTunnel',{'M_SpanB':con,'M_SteelOld':ste,'M_ExitLight':lit,'M_Floor':flo},[[[X0,-9.6,0],[-4.,-W2,30.5]],[[X0,W2,0],[-4.,9.6,30.5]],[[X0,-W2,H2],[-4.,W2,30.5]],[[X1,-7,0],[X0,-W2,12.4]],[[X1,W2,0],[X0,7,12.4]],[[X1,-7,H2],[X0,7,12.4]],[[X1,-W2,-.3],[X0,W2,.085]],[[X1-.5,-7,0],[X1,7,12.4]]])
ste,sig=bmesh.new(),bmesh.new(); Z=36.; box(ste,I,(4.45,0,Z),(.35,16.4,7.4),.06)
for z in(-3.75,3.75): box(ste,I,(4.6,0,Z+z),(.75,17.,.35),.05)
for y in(-8.3,8.3): box(ste,I,(4.6,y,Z),(.75,.35,7.8),.05)
for y in(-6,-2,2,6): box(ste,I,(4.1,y,Z),(.6,.3,6.4))
c=bpy.data.curves.new('x','FONT'); c.body='EXIT'; c.size=7.; c.align_x='CENTER'; c.align_y='CENTER'; c.extrude=.16; c.bevel_depth=.05; c.bevel_resolution=3; c.resolution_u=12; c.offset=.10; o=bpy.data.objects.new('x',c); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.update(); me=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); xs=[v.co for v in me.vertices]; mx,my=(max(v.x for v in xs)+min(v.x for v in xs))/2,(max(v.y for v in xs)+min(v.y for v in xs))/2
me.transform(Matrix(((0,0,1,4.86),(1,0,0,-mx),(0,1,0,Z-my),(0,0,0,1)))); sig.from_mesh(me); bpy.data.objects.remove(o)
strew(ste,dome(.09,.05),[Matrix.Translation((4.975,float(y),Z+z))@Matrix.Rotation(math.pi/2,4,'Y') for y in np.arange(-8,8.1,.8) for z in(-3.75,3.75)])
finish('SM_ExitSign',{'M_SteelOld':ste,'M_ExitSign':sig},[])
json.dump(info,open(OUT+'/meshes_round.json','w'),indent=1)
