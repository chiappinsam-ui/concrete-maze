
import bpy,sys,json,os,bmesh
from mathutils import Matrix
n=sys.argv[sys.argv.index('--')+1]; B='C:/Users/Sam/Documents/ConcreteMaze/characters/'; E=B+'export/'+n+'/'; os.makedirs(E,exist_ok=True); T=n.title()
sc=bpy.context.scene; I=json.load(open(B+'work/%s_anims.json'%n)); ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); bd=next(o for o in bpy.data.objects if o.type=='MESH')
ar.name='Armature'; S=Matrix.Scale(100,4); bd.data.transform(S); ar.data.transform(S); sc.unit_settings.system='METRIC'; sc.unit_settings.scale_length=.01
for a in bpy.data.actions:
    for l in a.layers:
        for st in l.strips:
            for cb in st.channelbags:
                for f in cb.fcurves:
                    if f.data_path.endswith('location'):
                        for k in f.keyframe_points: k.co.y*=100
                        f.update()
for p in ar.pose.bones: p.matrix_basis=Matrix()
def ex(path,obs,anim):
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active=ar
    bpy.ops.export_scene.fbx(filepath=path,use_selection=True,object_types={'ARMATURE','MESH'} if not anim else {'ARMATURE'},add_leaf_bones=False,bake_anim=anim,bake_anim_use_all_bones=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0,mesh_smooth_type='FACE',use_tspace=False,use_mesh_modifiers=False,path_mode='STRIP')
ar.animation_data.action=None
fp=bd.copy(); fp.data=bd.data.copy(); sc.collection.objects.link(fp); fp.name=fp.data.name='SK_Hazmat_%s_FP'%T; gi=fp.vertex_groups['head'].index; ni=fp.vertex_groups['neck_01'].index
from mathutils import Vector
bm=bmesh.new(); bm.from_mesh(fp.data); uv=bm.loops.layers.uv.active; d=bm.verts.layers.deform.active; nk=ar.data.bones['neck_01'].head_local; zt=nk.z+(5.0 if n=='male' else 4.5)
gm={i for i,m in enumerate(fp.data.materials) if m.name.startswith('GM_')}; bmesh.ops.delete(bm,geom=[q for q in bm.faces if q.material_index in gm],context='FACES')
R0=9.0 if n=='male' else 5.0
def fld(c): r=((c.x)**2+(c.y-nk.y)**2)**.5; return c.z-(zt+max(0.0,r-R0)*1.1)
val={v:fld(v.co) for v in bm.verts}; new=set()
for e in [e for e in bm.edges if (val[e.verts[0]]>0)!=(val[e.verts[1]]>0)]:
    a,b=e.verts; t=val[a]/(val[a]-val[b]); t=min(.999,max(.001,t)); _,v=bmesh.utils.edge_split(e,a,t); new.add(v); val[v]=0.0
for q in list(bm.faces):
    c=[v for v in q.verts if v in new]
    if len(c)==2 and not any(set(e.verts)==set(c) for e in q.edges):
        try: bmesh.utils.face_split(q,c[0],c[1])
        except ValueError: pass
bmesh.ops.delete(bm,geom=[v for v in bm.verts if v not in new and val.get(v,0)>0],context='VERTS'); bm.verts.ensure_lookup_table()
ed=[e for e in bm.edges if e.is_boundary and e.verts[0] in new and e.verts[1] in new]
# close each opening with a shallow dome so there is never a view into the empty suit
adj={}
for e in ed:
    for v in e.verts: adj.setdefault(v,[]).append(e)
seen=set(); caps=0
for v0 in list(adj):
    if v0 in seen: continue
    st=[v0]; seen.add(v0); comp=[]; es=set()
    while st:
        v=st.pop(); comp.append(v)
        for e in adj[v]:
            es.add(e); w=e.other_vert(v)
            if w not in seen: seen.add(w); st.append(w)
    if len(comp)<6: continue
    c=sum((v.co for v in comp),Vector())/len(comp); src=comp[0].link_loops[0][uv].uv.copy(); fr=min(comp,key=lambda v:-v.co.y); src=fr.link_loops[0][uv].uv.copy(); mi=fr.link_faces[0].material_index; ctr=bm.verts.new(c+Vector((0,0,-.5)))
    for k,w in comp[0][d].items(): ctr[d][k]=w
    for e in es:
        a,b=e.verts; q=bm.faces.new((a,b,ctr)); q.normal_update()
        if q.normal.z<0: q.normal_flip()
        q.material_index=mi; q.smooth=True
        for l in q.loops: l[uv].uv=src
    caps+=1
bm.to_mesh(fp.data); bm.free(); print('## fp caps',caps,'edges',len(ed))
print('## fp rim z',zt)
ex(E+'SK_Hazmat_%s.fbx'%T,[ar,bd],False); ex(E+'SK_Hazmat_%s_FP.fbx'%T,[ar,fp],False)
for a,i in I.items():
    ar.animation_data.action=bpy.data.actions[a]; sc.frame_start=0; sc.frame_end=i['frames']-1; sc.render.fps=60; ex(E+'A_%s_%s.fbx'%(T,a),[ar],True)
print('## EXPORTED',len(os.listdir(E)),flush=True)
