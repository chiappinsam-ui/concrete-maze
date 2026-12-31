
import bpy,sys,math,json,numpy as np,time
from mathutils import Vector,Matrix
n=sys.argv[sys.argv.index('--')+1]; F=n=='female'; W='C:/Users/Sam/Documents/ConcreteMaze/characters/'; t0=time.time()
def log(*a): print('##',round(time.time()-t0,1),*a,flush=True)
sc=bpy.context.scene; vl=bpy.context.view_layer
S=(1.86 if not F else 1.76)/(2.888+.101 if not F else 2.86+.101); off=Vector((0,0,.101))
def sel(o,*r):
    bpy.ops.object.select_all(action='DESELECT')
    for q in(o,)+r: q.select_set(True)
    vl.objects.active=o
parts=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('HZ_','GM_','GasMask','Arms'))]
for o in list(bpy.data.objects):
    if o not in parts: bpy.data.objects.remove(o)
# flatten modifiers and transforms, drop to game scale with soles on the floor
dg=bpy.context.evaluated_depsgraph_get(); new=[]
for o in parts:
    me=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); me.transform(Matrix.Scale(S,4)@Matrix.Translation(off)@o.matrix_world); new.append((o.name[:-2] if o.name.endswith('_F') else o.name,me))
for o in parts: bpy.data.objects.remove(o)
O={}
for k,me in new: k='HZ_Arms' if k=='Arms' else k; O[k]=q=bpy.data.objects.new(k,me); sc.collection.objects.link(q)
log('parts',{k:len(o.data.polygons) for k,o in O.items()})
def dec(o,tris):
    sel(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.00002); bpy.ops.object.mode_set(mode='OBJECT')
    c=sum(len(p.vertices)-2 for p in o.data.polygons)
    if c>tris: m=o.modifiers.new('d','DECIMATE'); m.ratio=tris/c; m.use_collapse_triangulate=True; bpy.ops.object.modifier_apply(modifier='d')
for k,t in dict(HZ_Suit=70000,HZ_Arms=44000,HZ_Boots=16000,GasMask=9000,GM_EyeRims=5000,GM_VoicePanel=6000,GM_Filter=4500).items(): dec(O[k],t)
log('decimated',{k:len(o.data.polygons) for k,o in O.items()})
# ---- joints. +X is the character's right
P=lambda x,y,z:Vector((x,y,z+.101))*S
def co(o): a=np.empty(len(o.data.vertices)*3,np.float32); o.data.vertices.foreach_get('co',a); return a.reshape(-1,3)
A=co(O['HZ_Arms']); A=A[A[:,0]>0]
g=[P(*q) for q in(((.45,0,2.07),(.77,.02,1.625),(.918,.05,1.284),(.995,.08,1.12)) if not F else ((.372,0,2.17),(.69,.03,1.83),(.945,.07,1.55),(1.06,.10,1.43)))]
def center(a,b,t,w=.02):
    d=(b-a); L=d.length; d=np.array(d/L); u=(A-np.array(a))@d; m=abs(u-t*L)<w; q=A[m]; r=np.linalg.norm((q-np.array(a))-((q-np.array(a))@d)[:,None]*d,axis=1); q=q[r<.14]; return Vector((q.min(0)+q.max(0))/2)
sh=g[0]; el=center(g[0],g[1],.98); wr=center(g[1],g[2],.98); tip=center(g[2],g[3],.95,.012); kn=center(g[2],g[3],.45,.012)
# thumb: furthest forward point past the wrist
d=(tip-wr).normalized(); u=(A-np.array(wr))@np.array(d); m=(u>.01)&(u<(tip-wr).length*.75); T=A[m]; th=Vector(T[T[:,1].argmax()])
hx,hz=(.165,1.10) if not F else (.125,1.14); kx,kz=(.185,.64) if not F else (.142,.66); ax=.195 if not F else .148
cl=P(.07,-.01,2.02) if not F else P(.055,0,2.10)
J=dict(root=(None,P(0,0,-.101),P(0,.15,-.101)),pelvis=('root',P(0,-.01,1.16 if not F else 1.22),P(0,-.01,1.32 if not F else 1.40)))
sp=(1.34,1.56,1.80,2.13,2.31,2.88) if not F else (1.44,1.64,1.87,2.18,2.35,2.85)
for i,(k,p) in enumerate((('spine_01','pelvis'),('spine_02','spine_01'),('spine_03','spine_02'),('neck_01','spine_03'),('head','neck_01'))): J[k]=(p,P(0,-.02 if i<3 else .0,sp[i]),P(0,-.02 if i<2 else 0,sp[i+1]))
for s,q in((1,'r'),(-1,'l')):
    X=lambda v:Vector((v.x*s,v.y,v.z))
    J['clavicle_'+q]=('spine_03',X(cl),X(sh)); J['upperarm_'+q]=('clavicle_'+q,X(sh),X(el)); J['lowerarm_'+q]=('upperarm_'+q,X(el),X(wr)); J['hand_'+q]=('lowerarm_'+q,X(wr),X(kn)); J['fingers_01_'+q]=('hand_'+q,X(kn),X(kn.lerp(tip,.5))); J['fingers_02_'+q]=('fingers_01_'+q,X(kn.lerp(tip,.5)),X(tip))
    tb=wr.lerp(th,.35); J['thumb_01_'+q]=('hand_'+q,X(tb),X(th))
    J['thigh_'+q]=('pelvis',P(hx*s,-.01,hz),P(kx*s,.015,kz)); J['calf_'+q]=('thigh_'+q,P(kx*s,.015,kz),P(ax*s,-.03,.10)); J['foot_'+q]=('calf_'+q,P(ax*s,-.03,.10),P(ax*s,.15 if not F else .125,-.05)); J['ball_'+q]=('foot_'+q,P(ax*s,.15 if not F else .125,-.05),P(ax*s,.30 if not F else .25,-.05))
log('arm',[tuple(round(c,3) for c in v) for v in(sh,el,wr,kn,tip,th)],'leg len',round((J['thigh_r'][1]-J['calf_r'][1]).length+(J['calf_r'][1]-J['foot_r'][1]).length,3))
ad=bpy.data.armatures.new('Hazmat'); ar=bpy.data.objects.new('Hazmat_'+n.title(),ad); sc.collection.objects.link(ar); sel(ar); bpy.ops.object.mode_set(mode='EDIT')
for k,(p,h,t) in J.items(): b=ad.edit_bones.new(k); b.head=h; b.tail=t; b.use_deform=k!='root'
for k,(p,h,t) in J.items():
    if p: ad.edit_bones[k].parent=ad.edit_bones[p]
for b in ad.edit_bones: b.align_roll(Vector((0,1,0)) if abs(b.vector.normalized().y)<.8 else Vector((0,0,1)))
bpy.ops.object.mode_set(mode='OBJECT')
from mathutils.bvhtree import BVHTree
import bmesh
suitb=BVHTree.FromPolygons([v.co for v in O['HZ_Suit'].data.vertices],[p.vertices[:] for p in O['HZ_Suit'].data.polygons])
hem={}
def trim():
    o=O['HZ_Arms']; N=[v.normal.copy() for v in o.data.vertices]; C=[v.co.copy() for v in o.data.vertices]; kill=set()
    for s,q in((1,'r'),(-1,'l')):
        a=J['upperarm_'+q][1]; d=(J['upperarm_'+q][2]-a).normalized(); ts=[]; idx=[]
        for i,c in enumerate(C):
            if c.x*s<=0: continue
            t=(c-a).dot(d); idx.append((i,t))
            if t<.22: ts.append((t,suitb.ray_cast(c+N[i]*.0005,N[i],.06)[0] is None))
        h=0; fr=[]
        for i in range(22):
            e=[u for t,u in ts if i*.01<=t<i*.01+.01]; f=sum(e)/max(1,len(e)); fr.append(round(f,2))
        bad=[i for i,f in enumerate(fr) if f<.12]; h=(max(bad)+1)*.01 if bad else 0; log('bare by cm',fr); hem[q]=h
        kill|={i for i,t in idx if t<h-.035}
    log('arm hem',hem,'cut',len(kill),'of',len(C))
    bm=bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); bmesh.ops.delete(bm,geom=[bm.verts[i] for i in kill],context='VERTS'); bm.to_mesh(o.data); bm.free()
    o=O['HZ_Boots']; bm=bmesh.new(); bm.from_mesh(o.data); zc=(.50+.101)*S; k=[v for v in bm.verts if v.co.z>zc]; log('boot cut',len(k),len(bm.verts)); bmesh.ops.delete(bm,geom=k,context='VERTS'); bm.to_mesh(o.data); bm.free()
FULL_ARMS=O['HZ_Arms'].data.copy()
# ---- weights: heat-solve a sealed stand-in body, then copy onto the real pieces
def dup(names):
    r=[]
    for k in names: q=bpy.data.objects.new('px',O[k].data.copy()); sc.collection.objects.link(q); r.append(q)
    sel(*r); bpy.ops.object.join(); return vl.objects.active
def heat(px,bones):
    for b in ad.bones: b.use_deform=b.name in bones
    sel(px,ar); vl.objects.active=ar; r=bpy.ops.object.parent_set(type='ARMATURE_AUTO'); a=weights(px); log('heat',r,'unweighted',int((a.sum(1)<.01).sum()),'of',len(a)); return px
BN=[k for k in J]; BI={k:i for i,k in enumerate(BN)}
def weights(o):
    a=np.zeros((len(o.data.vertices),len(BN)),np.float32); gm={g_.index:BI[g_.name] for g_ in o.vertex_groups if g_.name in BI}
    for v in o.data.vertices:
        for g_ in v.groups:
            if g_.group in gm: a[v.index,gm[g_.group]]=g_.weight
    return a
arm=[k for k in BN if k.startswith(('upperarm','lowerarm','hand','fingers','thumb'))]; core=[k for k in BN if k.startswith(('pelvis','spine','neck','head','clav','upperarm','lowerarm','thigh','calf','foot'))]
def shells(o):   # keep outer skins only
    import bmesh
    bm=bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); seen=set(); comps=[]
    for v in bm.verts:
        if v.index in seen: continue
        st=[v]; seen.add(v.index); c=[]
        while st:
            x=st.pop(); c.append(x)
            for e in x.link_edges:
                y=e.other_vert(x)
                if y.index not in seen: seen.add(y.index); st.append(y)
        comps.append(c)
    comps.sort(key=len,reverse=True); log('shells',[len(c) for c in comps][:8]); bmesh.ops.delete(bm,geom=[v for c in comps[1:] for v in c],context='VERTS'); bm.to_mesh(o.data); bm.free()
for vs in(.016,.013,.019,.011,.022,.0145,.026):
    px=dup(['HZ_Suit','HZ_Arms','HZ_Boots','GasMask','HZ_Belt']); px.data.remesh_voxel_size=vs; m=px.modifiers.new('r','REMESH'); m.mode='VOXEL'; m.voxel_size=vs; bpy.ops.object.modifier_apply(modifier='r'); shells(px); heat(px,core); Wc=weights(px); Vc=co(px)
    if (Wc.sum(1)>.01).mean()>.9: break
    bpy.data.objects.remove(px)
else: raise SystemExit('no heat solution')
pa=dup(['HZ_Arms']); m=pa.modifiers.new('r','REMESH'); m.mode='VOXEL'; m.voxel_size=.0055; bpy.ops.object.modifier_apply(modifier='r'); heat(pa,arm); Wa=weights(pa); Va=co(pa)
from mathutils.kdtree import KDTree
def tree(V,Wt):
    ok=np.where(Wt.sum(1)>.5)[0]; k=KDTree(len(ok))
    for i in ok: k.insert(V[i],int(i))
    k.balance(); return k
def copy(V,k,Wt,K=6):
    o=np.zeros((len(V),len(BN)),np.float32)
    for i,v in enumerate(V):
        r=k.find_n(v,K); d=np.array([1/(q[2]+.002)**2 for q in r]); o[i]=(Wt[[q[1] for q in r]]*d[:,None]).sum(0)/d.sum()
    return o
kc,ka=tree(Vc,Wc),tree(Va,Wa); ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1)); zz=lambda z:(z+.101)*S
def put(o,w):
    w=w/np.maximum(w.sum(1,keepdims=True),1e-6); ix=np.argsort(-w,1)[:,8:]; np.put_along_axis(w,ix,0,1); w[w<.004]=0; w/=np.maximum(w.sum(1,keepdims=True),1e-6)
    o.vertex_groups.clear()
    for j,k in enumerate(BN):
        nz=np.where(w[:,j]>0)[0]
        if len(nz)==0: continue
        vg=o.vertex_groups.new(name=k)
        for i in nz: vg.add([int(i)],float(w[i,j]),'REPLACE')
def smooth(o,w,it):
    e=np.empty(len(o.data.edges)*2,np.int32); o.data.edges.foreach_get('vertices',e); e=e.reshape(-1,2); c=np.bincount(e.ravel(),minlength=len(w))[:,None]+1e-6
    for _ in range(it): s_=np.zeros_like(w); np.add.at(s_,e[:,0],w[e[:,1]]); np.add.at(s_,e[:,1],w[e[:,0]]); w=.5*w+.5*s_/c
    return w
one=lambda k,N:np.eye(len(BN),dtype=np.float32)[BI[k]][None].repeat(N,0); mix=lambda a,b,t:a*(1-t[:,None])+b*t[:,None]
n0,n1=(2.10,2.30) if not F else (2.16,2.34); b0,b1=(1.19,1.40) if not F else (1.30,1.51)
def suit(o,it):
    V=co(o); w=copy(V,kc,Wc); w=smooth(o,w,it) if it else w
    for q in 'lr':   # cloth ends at the cuff: boots own the foot, sleeves own the elbow
        w[:,BI['calf_'+q]]+=w[:,BI['foot_'+q]]; w[:,BI['foot_'+q]]=0; w[:,BI['upperarm_'+q]]+=w[:,BI['lowerarm_'+q]]; w[:,BI['lowerarm_'+q]]=0
    up=ss(zz(n0),zz(n1),V[:,2]); near=ss(.30*S*1.15,.22*S,np.abs(V[:,0])); w=mix(w,one('head',len(V)),up*np.where(V[:,2]>zz(n1),1,near))
    z=V[:,2]; bl=np.minimum(ss(zz(b0-.10),zz(b0),z),ss(zz(b1+.14),zz(b1),z)); w=mix(w,one('pelvis',len(V)),bl*.96); return w
trim()
Vs=co(O['HZ_Suit']); Ws=suit(O['HZ_Suit'],6); put(O['HZ_Suit'],Ws); ks=tree(Vs,Ws); log('suit')
for k in('HZ_Threads','HZ_Trim'): put(O[k],suit(O[k],0))
V=co(O['HZ_Arms']); w=copy(V,ka,Wa); w=smooth(O['HZ_Arms'],w,3); wc=copy(V,ks,Ws)
for s,q in((1,'r'),(-1,'l')):   # under the sleeve the arm moves with the sleeve
    a=np.array(J['upperarm_'+q][1]); d=np.array((J['upperarm_'+q][2]-J['upperarm_'+q][1]).normalized()); t=(V-a)@d; f=np.where(V[:,0]*s>0,1-ss(hem[q]+.0,hem[q]+.07,t),0); w=mix(w,wc,f)
put(O['HZ_Arms'],w); log('arms')
V=co(O['HZ_Boots']); w=np.zeros((len(V),len(BN)),np.float32)
for s,q in((1,'r'),(-1,'l')):
    m=V[:,0]*s>0; f=ss(zz(.36),zz(.16),V[:,2]); by=J['ball_'+q][1].y; b_=ss(by-.02,by+.035,V[:,1])*f; ww=np.zeros((len(V),len(BN)),np.float32); ww[:,BI['calf_'+q]]=1-f; ww[:,BI['foot_'+q]]=f*(1-b_); ww[:,BI['ball_'+q]]=f*b_; w[m]=ww[m]
put(O['HZ_Boots'],w); put(O['HZ_Belt'],one('pelvis',len(O['HZ_Belt'].data.vertices)))
for k,o in O.items():
    if k.startswith(('GM_','GasMask')): put(o,one('head',len(o.data.vertices)))
for q in(px,pa): bpy.data.objects.remove(q)
for b in ad.bones: b.use_deform=b.name!='root'
# ---- one mesh
for o in O.values():
    if not o.data.uv_layers: o.data.uv_layers.new(name='UVMap')
    o.data.uv_layers[0].name='UVMap'; o.data.shade_smooth()
    if o.name.startswith(('GM_','HZ_Belt','HZ_Boots')): o.data.set_sharp_from_angle(angle=math.radians(42))
sel(O['HZ_Suit'],*[o for k,o in O.items() if k!='HZ_Suit']); bpy.ops.object.join(); bd=vl.objects.active; bd.name=bd.data.name='SK_Hazmat_'+n.title(); bd.parent=ar; md=bd.modifiers.new('Armature','ARMATURE'); md.object=ar
# ---- materials to disk
mt={}
for m in bd.data.materials:
    b=next(x for x in m.node_tree.nodes if x.type=='BSDF_PRINCIPLED'); i=b.inputs; tx=next((x.image.name for x in m.node_tree.nodes if x.type=='TEX_IMAGE' and x.image),None)
    mt[m.name]=dict(color=list(i['Base Color'].default_value)[:3],rough=i['Roughness'].default_value,metal=i['Metallic'].default_value,tex=tx,emit=i['Emission Strength'].default_value,alpha=i['Alpha'].default_value,trans=i['Transmission Weight'].default_value,links={k:i[k].is_linked for k in('Base Color','Roughness','Metallic','Normal')})
for im in bpy.data.images:
    if im.name.startswith('HZ_'): im.filepath_raw=W+'work/T_%s_%s.jpg'%(n.title(),'Suit' if 'Suit' in im.name else 'Skin'); im.file_format='JPEG'; im.save(quality=95)
json.dump(dict(S=S,mats=mt,joints={k:[list(h),list(t),p] for k,(p,h,t) in J.items()}),open(W+'work/%s_rig.json'%n,'w'))
v=co(bd); log('done verts',len(v),'tris',sum(len(p.vertices)-2 for p in bd.data.polygons),'height',v[:,2].max(),'floor',v[:,2].min(),'slots',[m.name for m in bd.data.materials])
bpy.ops.wm.save_as_mainfile(filepath=W+'work/%s_rigged.blend'%n)
